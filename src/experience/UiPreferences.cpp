// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/UiPreferences.hpp>
#include "../project/ProjectIo.hpp"
#include "UiJson.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace mrr::ui {
using detail::need;
void validate(const Preferences& p) {
    need(p.version==1,"unsupported preferences version");
    need(std::isfinite(p.scale)&&p.scale>=.75F&&p.scale<=3.F,"UI scale outside 75..300 percent");
    need(unsigned(p.theme)<=unsigned(Theme::highContrastLight),"unknown theme");
    need(p.locale=="en"||p.locale=="es","unsupported UI language");
    need(p.setupStep<=9,"unsupported setup stage");
    for(const auto* value:{&p.libraryDirectory,&p.projectDirectory}) {
        need(value->size()<=2048,"private path length bound");
        need(std::ranges::none_of(*value,[](unsigned char c){return c<32||c==127;}),"invalid private path text");
        // JSON validates UTF-8 without lossy replacement. The path is stored, never opened here.
        static_cast<void>(nlohmann::json(*value).dump());
    }
}
std::string serialize(const Preferences& p) {
    validate(p);
    return nlohmann::json{{"format","mrr-ui-preferences"},{"version",p.version},{"scale",p.scale},
        {"theme",unsigned(p.theme)},{"locale",p.locale},{"largeTargets",p.largeTargets},
        {"reducedMotion",p.reducedMotion},{"gamepadMenu",p.gamepadMenu},{"setupComplete",p.setupComplete},{"setupStep",p.setupStep},
        {"localDiagnostics",p.localDiagnostics},{"libraryDirectory",p.libraryDirectory},{"projectDirectory",p.projectDirectory}}.dump();
}
Preferences parsePreferences(std::string_view bytes) {
    const auto j=detail::parse(bytes,16384);
    need(j.is_object()&&(j.size()==12||(j.size()==13&&j.contains("gamepadMenu")))&&j.at("format")=="mrr-ui-preferences","unsupported preference fields");
    Preferences p;
    need(j.at("version").is_number_unsigned()&&j.at("version")==1&&j.at("theme").is_number_unsigned()&&j.at("setupStep").is_number_unsigned(),"unsigned supported preference value required");
    p.version=j.at("version").get<unsigned>();
    const auto theme=j.at("theme").get<std::uint64_t>();need(theme<=2,"unknown theme");p.theme=Theme(theme);
    p.scale=j.at("scale").get<float>();p.locale=j.at("locale").get<std::string>();
    p.largeTargets=j.at("largeTargets").get<bool>();p.reducedMotion=j.at("reducedMotion").get<bool>();
    if(j.contains("gamepadMenu"))p.gamepadMenu=j.at("gamepadMenu").get<bool>();
    p.setupComplete=j.at("setupComplete").get<bool>();
    const auto step=j.at("setupStep").get<std::uint64_t>();need(step<=9,"unsupported setup stage");p.setupStep=unsigned(step);
    p.localDiagnostics=j.at("localDiagnostics").get<bool>();
    p.libraryDirectory=j.at("libraryDirectory").get<std::string>();p.projectDirectory=j.at("projectDirectory").get<std::string>();
    validate(p);return p;
}
struct PreferenceStore::State {
    std::filesystem::path root;
    std::optional<std::string> head;
    bool loaded{};
};
PreferenceStore::PreferenceStore(std::filesystem::path root):state_(std::make_unique<State>()) {
    need(!root.empty(),"private settings root required");root=std::filesystem::absolute(root);
    project::safeRoot(root.parent_path());
    if(!std::filesystem::exists(root))need(std::filesystem::create_directory(root),"cannot create private settings directory");
    project::safeRoot(root);state_->root=std::filesystem::canonical(root);
}
PreferenceStore::~PreferenceStore()=default;
const std::filesystem::path& PreferenceStore::root()const noexcept{return state_->root;}
Preferences PreferenceStore::load() {
    state_->loaded=false;
    project::Lease lease(project::confined(state_->root,"ui.lock"));
    auto file=project::confined(state_->root,"ui.json");
    Preferences p;std::optional<std::string> head;
    if(std::filesystem::exists(file)) {
        const auto bytes=project::readFile(file,16384);p=parsePreferences(bytes);head=project::sha256(bytes);
    }
    state_->head=head;state_->loaded=true;return p;
}
void PreferenceStore::save(const Preferences& p) {
    const auto bytes=serialize(p);need(state_->loaded,"reload settings before saving");
    project::Lease lease(project::confined(state_->root,"ui.lock"));
    const auto file=project::confined(state_->root,"ui.json");std::optional<std::string> head;
    if(std::filesystem::exists(file))head=project::sha256(project::readFile(file,16384));
    need(head==state_->head,"settings changed in another window; reload first");
    if(head&&*head==project::sha256(bytes))return;
    project::atomicJson(state_->root,"ui.json",nlohmann::json::parse(bytes));
    state_->head=project::sha256(project::readFile(file,16384));
}
ContrastPalette palette(Theme theme) {
    need(unsigned(theme)<=2,"unknown theme");
    if(theme==Theme::highContrastLight)return {{.96F,.96F,.96F},{.90F,.90F,.90F},{.75F,.75F,.75F},{.04F,.04F,.04F},{.08F,.08F,.08F},{.08F,.20F,.60F}};
    return {{.025F,.025F,.025F},{.07F,.07F,.07F},{.12F,.12F,.12F},{.96F,.96F,.96F},{.80F,.80F,.80F},{1.F,.90F,.20F}};
}
float contrast(Color a,Color b) {
    const auto luminance=[](Color c) {
        const auto f=[](float n){need(std::isfinite(n)&&n>=0&&n<=1,"invalid contrast component");return n<=.04045F?n/12.92F:std::pow((n+.055F)/1.055F,2.4F);};
        return .2126F*f(c.r)+.7152F*f(c.g)+.0722F*f(c.b);
    };
    const auto x=luminance(a),y=luminance(b);return (std::max(x,y)+.05F)/(std::min(x,y)+.05F);
}
float effectiveScale(float preference,float displayScale) {
    need(std::isfinite(preference)&&preference>=.75F&&preference<=3.F,"invalid UI scale");
    if(!std::isfinite(displayScale)||displayScale<=0)displayScale=1;
    // Keep common application scales proportional on high-DPI desktops. The
    // final bound still prevents unbounded font/style sizes from a bad OS value.
    return std::clamp(preference*displayScale,.75F,12.F);
}
}
