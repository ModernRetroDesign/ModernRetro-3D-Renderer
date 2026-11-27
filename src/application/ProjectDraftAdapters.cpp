// SPDX-License-Identifier: MIT
#include "ConsoleArt.hpp"
#include "ConsoleAudio.hpp"
#include "ConsoleCinematic.hpp"
#include "ConsoleEnvironment.hpp"
#include "GameAnalysisUi.hpp"
#include "ProfileUi.hpp"
#include "ReconstructionWorkspace.hpp"
#include <ModernRetro3dRenderer/EnhancedSprite.hpp>
#include <ModernRetro3dRenderer/UI.hpp>
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

namespace mrr {
namespace {
using J = nlohmann::json;
void requireDraft(bool b) {
    if (!b)
        throw std::runtime_error("Project editor draft is incompatible or exceeds its bounds");
}
template <class Buffer> void bufferDraft(Buffer &b, std::string_view s) {
    requireDraft(s.size() < b.size());
    std::fill(b.begin(), b.end(), 0);
    std::copy(s.begin(), s.end(), b.begin());
}
J parse(std::string_view s) {
    requireDraft(s.size() <= 1024 * 1024);
    return J::parse(s);
}
} // namespace
std::string ProfileUi::projectDraft() const {
    const auto &e = edit_;
    return J{{"version", 1},
             {"active", lastActive_},
             {"id", newId_.data()},
             {"background", background_},
             {"useBackground", useBackground_},
             {"instance", editInstance_},
             {"object", e.object},
             {"kind", unsigned(e.kind)},
             {"asset", e.asset},
             {"actor", e.actor},
             {"offset", {e.offset.x, e.offset.y, e.offset.z}},
             {"scale", e.scale},
             {"material", e.material},
             {"classification", e.classification},
             {"nativeFeet", e.nativeFeet ? J(*e.nativeFeet) : J()},
             {"sizing", e.sizing ? J::parse(serializeSpriteSizing(*e.sizing)) : J()},
             {"editUI", editUI_},
             {"ui", uiEdit_ ? J::parse(serializeUIProfile(*uiEdit_)) : J()}}
        .dump();
}
void ProfileUi::restoreProjectDraft(std::string_view s) {
    auto j = parse(s);
    requireDraft(j.at("version") == 1);
    auto e = edit_;
    const auto kind = j.at("kind").get<unsigned>();
    requireDraft(kind <= unsigned(AppearanceKind::hide));
    e.kind = AppearanceKind(kind);
    e.object = j.at("object");
    e.asset = j.at("asset");
    e.actor = j.at("actor");
    e.scale = j.at("scale");
    requireDraft(std::isfinite(e.scale) && e.scale > 0 && e.scale <= 1000);
    auto off = j.at("offset").get<std::array<float, 3>>();
    for (float v : off)
        requireDraft(std::isfinite(v));
    e.offset = {off[0], off[1], off[2]};
    e.material = j.at("material");
    e.classification = j.at("classification");
    e.nativeFeet =
        j.at("nativeFeet").is_null() ? std::nullopt : std::optional(j.at("nativeFeet").get<bool>());
    e.sizing =
        j.at("sizing").is_null() ? std::nullopt : std::optional(parseSpriteSizing(j.at("sizing").dump()));
    auto ui = j.at("ui").is_null() ? std::nullopt : std::optional(parseUIProfile(j.at("ui").dump()));
    auto bg = j.at("background").get<std::array<float, 3>>();
    for (float v : bg)
        requireDraft(std::isfinite(v));
    auto id = j.at("id").get<std::string>();
    requireDraft(id.size() < newId_.size());
    edit_ = std::move(e);
    uiEdit_ = std::move(ui);
    background_ = bg;
    useBackground_ = j.at("useBackground");
    editInstance_ = j.at("instance");
    editUI_ = j.at("editUI");
    lastActive_ = j.at("active");
    bufferDraft(newId_, id);
    previewText_.clear();
}
#ifdef MRR_HAS_CONSOLES
std::string GameAnalysisUi::projectDraft() const {
    auto w = wizard_;
    w.context = context_;
    w.program = draft;
    w.assets = assets_;
    w.id = id_;
    w.name = name_;
    w.replacement = replacement_;
    return authoring::serializeWizard(w);
}
void GameAnalysisUi::restoreProjectDraft(std::string_view s) {
    auto w = authoring::parseWizard(s, context_);
    wizard_ = w;
    draft = w.program;
    assets_ = w.assets;
    id_ = w.id;
    name_ = w.name;
    replacement_ = w.replacement;
    undo_.clear();
    redo_.clear();
}
std::string ReconstructionWorkspace::projectDraft() const {
    return J{{"version", 1},
             {"project", J::parse(reconstruction::serializeProject(project))},
             {"rig", characterRig_},
             {"clip", characterClip_},
             {"character", characterJson_},
             {"preview", previewEnabled},
             {"characterViewer", characterViewer_}}
        .dump();
}
void ReconstructionWorkspace::restoreProjectDraft(std::string_view s, const std::filesystem::path &assets) {
    auto j = parse(s);
    requireDraft(j.at("version") == 1 && !running());
    auto p = reconstruction::parseProject(j.at("project").dump(), project.context,
                                          assets.empty() ? root_ : assets);
    const auto settings = j.at("character").get<std::string>();
    requireDraft(settings.size() <= 32768);
    project = std::move(p);
    characterRig_ = j.at("rig");
    characterClip_ = j.at("clip");
    characterJson_ = settings;
    previewEnabled = j.at("preview");
    characterViewer_ = j.at("characterViewer");
}
std::string ConsoleArt::projectDraft() const {
    return J{{"version", 1},
             {"editor", editor_.data()},
             {"palette", paletteEditor_.data()},
             {"selected", selected_ ? J::parse(art::profileJson(*selected_)) : J()},
             {"preview", previewEnabled_},
             {"maps", makeMaps_},
             {"textureOptions", J::parse(art::textureOptionsJson(options_))},
             {"mapOptions", J::parse(art::mapOptionsJson(mapOptions_))},
             {"height", height_},
             {"roughness", roughness_},
             {"metallic", metallic_},
             {"ao", ao_},
             {"emissive", emissive_}}
        .dump();
}
void ConsoleArt::restoreProjectDraft(std::string_view s) {
    auto j = parse(s);
    requireDraft(j.at("version") == 1 && !preparing());
    auto editor = j.at("editor").get<std::string>(), palette = j.at("palette").get<std::string>();
    requireDraft(editor.size() < editor_.size() && palette.size() < paletteEditor_.size());
    auto selected = j.at("selected").is_null() ? std::shared_ptr<const art::Profile>{}
                                               : art::parseProfile(j.at("selected").dump());
    auto options = art::parseTextureOptions(j.at("textureOptions").dump());
    auto maps = art::parseMapOptions(j.at("mapOptions").dump());
    edit(editor);
    bufferDraft(paletteEditor_, palette);
    if (selected)
        choose(selected);
    else
        followProfile();
    previewEnabled_ = j.at("preview");
    makeMaps_ = j.at("maps");
    options_ = std::move(options);
    mapOptions_ = std::move(maps);
    height_ = j.at("height");
    roughness_ = j.at("roughness");
    metallic_ = j.at("metallic");
    ao_ = j.at("ao");
    emissive_ = j.at("emissive");
}
std::string ConsoleAudio::projectDraft() const {
    return J{{"version", 1}, {"editor", editor_.data()}, {"id", copyId_.data()}}.dump();
}
void ConsoleAudio::restoreProjectDraft(std::string_view s) {
    auto j = parse(s);
    requireDraft(j.at("version") == 1);
    auto text = j.at("editor").get<std::string>(), id = j.at("id").get<std::string>();
    requireDraft(text.size() < editor_.size() && id.size() < copyId_.size());
    edit(text);
    bufferDraft(copyId_, id);
}
std::string ConsoleCinematic::projectDraft() const {
    return J{{"version", 1}, {"editor", editor_.data()}, {"id", copyId_.data()}}.dump();
}
void ConsoleCinematic::restoreProjectDraft(std::string_view s) {
    auto j = parse(s);
    requireDraft(j.at("version") == 1);
    auto text = j.at("editor").get<std::string>(), id = j.at("id").get<std::string>();
    requireDraft(text.size() < editor_.size() && id.size() < copyId_.size());
    edit(text);
    bufferDraft(copyId_, id);
}
std::string ConsoleEnvironment::projectDraft() const {
    return J{{"version", 1}, {"editor", editor_.data()}, {"id", copyId_.data()}, {"enabled", enabled_}}
        .dump();
}
void ConsoleEnvironment::restoreProjectDraft(std::string_view s) {
    auto j = parse(s);
    requireDraft(j.at("version") == 1);
    auto text = j.at("editor").get<std::string>(), id = j.at("id").get<std::string>();
    requireDraft(text.size() < editor_.size() && id.size() < copyId_.size());
    edit(text);
    bufferDraft(copyId_, id);
    enabled(j.at("enabled"));
}
#endif
} // namespace mrr
