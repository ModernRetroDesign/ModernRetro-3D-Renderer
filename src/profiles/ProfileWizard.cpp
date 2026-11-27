// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileWizard.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <regex>

namespace mrr::authoring {
using namespace analysis::detail;
std::string serializeWizard(const WizardProgress& w) {
    demand(w.stage<6&&w.replacement<3&&w.assets.size()<=256,"Wizard resource/stage limit");
    demand(std::regex_match(w.id,std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,55}"))&&!w.name.empty()&&w.name.size()<=140,"Invalid wizard profile identity");
    for(const auto& note:w.notes)demand(note.size()<=1024,"Wizard note limit");
    Json assets=Json::array();std::set<ObjectId> ids;
    for(const auto& a:w.assets) {
        demand(ids.insert(a.object).second&&(a.kind=="sprite"||a.kind=="mesh"||a.kind=="original")&&
            a.file.size()<=240&&a.actor.size()<=64&&std::isfinite(a.scale)&&a.scale>0&&a.scale<=1000,"Invalid wizard asset assignment");
        const std::filesystem::path p(a.file);demand(!p.is_absolute()&&!p.has_root_path()&&a.file.find(':')==a.file.npos,"Wizard asset reference must be relative");
        for(const auto& part:p)demand(part!="..","Wizard asset reference escapes profile root");
        assets.push_back({{"object",a.object},{"kind",a.kind},{"file",a.file},{"actor",a.actor},{"scale",a.scale},{"offset",vectorJson(a.offset)}});
        if(a.rotation!=Vec3{})assets.back()["rotation"]=vectorJson(a.rotation);
    }
    const auto program=analysis::serializeProgram(w.program);analysis::validateProgram(program);
    return Json{{"format","mrr-profile-wizard"},{"version",1},{"context",contextJson(w.context)},
        {"id",w.id},{"name",w.name},{"stage",w.stage},{"replacement",w.replacement},{"notes",w.notes},
        {"skipped",w.skipped},{"program",parseJson(program)},{"assets",assets},{"automaticActivation",false}}.dump(2);
}
WizardProgress parseWizard(std::string_view source,const analysis::Context& expected) {
    const auto j=parseJson(source,1024*1024);fields(j,{"format","version","context","id","name","stage","replacement","notes","skipped","program","assets","automaticActivation"});
    demand(j.at("format")=="mrr-profile-wizard"&&j.at("version")==1&&j.at("automaticActivation")==false,"Unsupported wizard project");
    WizardProgress w;w.context=context(j.at("context"));demand(w.context==expected,"Wizard belongs to another content/backend/revision/configuration");
    w.id=text(j,"id",56);w.name=text(j,"name",140);w.stage=u32(j.at("stage"));w.replacement=u32(j.at("replacement"));
    demand(j.at("notes").is_array()&&j.at("notes").size()==6&&j.at("skipped").is_array()&&j.at("skipped").size()==6,"Wizard stage count mismatch");
    w.notes=j.at("notes").get<std::array<std::string,6>>();w.skipped=j.at("skipped").get<std::array<bool,6>>();
    w.program=analysis::parseProgram(j.at("program").dump());demand(j.at("assets").is_array()&&j.at("assets").size()<=256,"Wizard asset count limit");
    for(const auto& asset:j.at("assets")) {
        fields(asset,{"object","kind","file","actor","scale","offset","rotation"});analysis::AssetAssignment a;
        a.object=unsignedValue(asset.at("object"));a.kind=text(asset,"kind",16);a.file=text(asset,"file",240);a.actor=text(asset,"actor",64);a.scale=asset.at("scale").get<float>();a.offset=vector(asset.at("offset"));w.assets.push_back(std::move(a));
        if(asset.contains("rotation"))w.assets.back().rotation=vector(asset.at("rotation"));
    }
    static_cast<void>(serializeWizard(w));return w;
}
} // namespace mrr::authoring
