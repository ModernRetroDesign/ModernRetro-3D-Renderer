// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileTemplates.hpp>
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <regex>

namespace mrr::authoring {
using namespace analysis::detail;
namespace {
void list(const std::vector<std::string>& strings,unsigned limit=64) {
    demand(strings.size()<=limit,"Template list limit");std::set<std::string> distinct;
    for(const auto& s:strings)demand(!s.empty()&&s.size()<=256&&distinct.insert(s).second,"Invalid/duplicate template list entry");
}
void addressFree(const Json& j) {
    if(j.is_object())for(const auto& [key,value]:j.items()) {
        demand(key!="offset"&&key!="location"&&key!="address"&&key!="pointers"&&key!="bank"&&key!="region"&&
            key!="romHashes"&&key!="content"&&key!="decoder"&&key!="objectId"&&key!="graphicsSource"&&key!="frameDelay",
            "Templates cannot carry game-specific memory, content or source identity");addressFree(value);
    }
    else if(j.is_array())for(const auto& value:j)addressFree(value);
}
void validate(const ProfileTemplate& t) {
    demand(std::regex_match(t.id,std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}")),"Invalid template ID");
    demand(t.kind=="console-defaults"||t.kind=="graphics-architecture"||t.kind=="camera-behavior"||t.kind=="object-structure"||
        t.kind=="animation"||t.kind=="environment"||t.kind=="visual-style","Unknown template kind");
    demand(!t.author.empty()&&t.author.size()<=256&&!t.license.empty()&&t.license.size()<=256&&t.limitations.size()<=8192,"Template provenance limit");
    list(t.systems,32);demand(!t.systems.empty()&&!t.rules.empty()&&t.rules.size()<=128,"Template applicability/rule limit");
    std::set<std::string> ids;
    for(const auto& r:t.rules) {
        demand(std::regex_match(r.id,std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}"))&&ids.insert(r.id).second,"Invalid/duplicate template rule ID");
        list(r.capabilities);list(r.observations);list(r.verification);demand(!r.verification.empty(),"Template requires a verification plan");
        const auto v=parseJson(r.valueJson,128*1024);addressFree(v);
        if(t.kind=="object-structure") {
            demand(r.target=="object-slots","Object templates only declare unbound slots");
            fields(v,{"name","roles","strideHint","maximumCount"});demand(text(v,"name",64).size()>0,"Empty object slot");
            const auto roles=v.at("roles").get<std::vector<std::string>>();list(roles,32);
            for(const auto& role:roles)demand(role=="x"||role=="y"||role=="z"||role=="yaw"||role=="pitch"||role=="roll"||role=="vx"||role=="vy"||role=="vz"||role=="health"||role=="maxHealth"||role=="id"||role=="type"||role=="active"||role=="action"||role=="sprite","Unknown object role");
            demand(u32(v.at("strideHint"))<=4096&&u32(v.at("maximumCount"))>0&&u32(v.at("maximumCount"))<=256,"Object layout hint limit");
        }else if(t.kind=="animation") {
            demand(r.target=="animation-slots","Animation templates declare unbound conditions");
            fields(v,{"clip","action","rate","directions","loop","oneShot","when"});
            // Validate using the actual declarative animation parser. No memory
            // locations are present: conditions refer only to role names.
            analysis::DecoderProgram program;analysis::ObjectRule object;
            for(const auto& c:v.at("when"))object.fields[c.at("field").get<std::string>()]=analysis::constant(0);
            program.objects.push_back(object);auto encoded=parseJson(analysis::serializeProgram(program));
            encoded["objects"][0]["animations"]=Json::array({v});static_cast<void>(analysis::parseProgram(encoded.dump()));
        }else {
            const bool camera=r.target=="camera"&&(t.kind=="camera-behavior"||t.kind=="visual-style");
            const bool rendering=r.target=="rendering"&&(t.kind=="console-defaults"||t.kind=="graphics-architecture"||t.kind=="visual-style");
            const bool pixels=r.target=="pixels"&&(t.kind=="console-defaults"||t.kind=="visual-style");
            const bool environment=r.target=="reconstruction"&&(t.kind=="environment"||t.kind=="graphics-architecture");
            demand(camera||rendering||pixels||environment,"Template target is incompatible with its kind");
            if(camera)fields(v,{"mode","projection","fov","orthoHeight","distance","height","yaw","pitch","targetHeight","follow"});
            if(rendering)fields(v,{"mode","characters","world","background","lighting","shadows","filter","spriteLighting","spriteShadow"});
            if(pixels)fields(v,{"lowResolution","resolution","preserveAspect","integerScale"});
            if(environment)static_cast<void>(reconstruction::parseRulePack(v.dump()));
        }
    }
}
}
std::string serializeTemplate(const ProfileTemplate& t) {
    validate(t);Json rules=Json::array();for(const auto& r:t.rules)rules.push_back({{"id",r.id},{"target",r.target},{"value",parseJson(r.valueJson)},
        {"capabilities",r.capabilities},{"observations",r.observations},{"verification",r.verification}});
    return Json{{"format","mrr-profile-template"},{"version",1},{"id",t.id},{"kind",t.kind},{"author",t.author},{"license",t.license},
        {"systems",t.systems},{"limitations",t.limitations},{"rules",rules}}.dump(2);
}
ProfileTemplate parseTemplate(std::string_view encoded) {
    const auto j=parseJson(encoded);fields(j,{"format","version","id","kind","author","license","systems","limitations","rules"});
    demand(j.at("format")=="mrr-profile-template"&&j.at("version")==1,"Unsupported profile template version");
    ProfileTemplate t;t.id=text(j,"id",64);t.kind=text(j,"kind",64);t.author=text(j,"author");t.license=text(j,"license");
    t.limitations=text(j,"limitations",8192);demand(j.at("systems").size()<=32&&j.at("rules").is_array()&&j.at("rules").size()<=128,"Template list limit");
    t.systems=j.at("systems").get<std::vector<std::string>>();
    for(const auto& r:j.at("rules")) {
        fields(r,{"id","target","value","capabilities","observations","verification"});
        TemplateRule rule;rule.id=text(r,"id",64);rule.target=text(r,"target",64);rule.valueJson=r.at("value").dump();
        for(const auto key:{"capabilities","observations","verification"})demand(r.at(key).is_array()&&r.at(key).size()<=64,"Template requirement limit");
        rule.capabilities=r.at("capabilities").get<std::vector<std::string>>();rule.observations=r.at("observations").get<std::vector<std::string>>();rule.verification=r.at("verification").get<std::vector<std::string>>();t.rules.push_back(std::move(rule));
    }
    validate(t);return t;
}
TemplateResult applyTemplate(const DraftProfile& draft,const ProfileTemplate& t,std::span<const std::string> selected,
    const std::set<std::string>& capabilities,const std::set<std::string>& observations,const std::set<std::string>& replaceTargets) {
    validate(t);demand(!draft.program.complete,"Apply templates to an inactive draft revision");
    demand(std::ranges::find(t.systems,draft.context.console)!=t.systems.end(),"Template system is not applicable");
    demand(selected.size()<=128,"Template selection limit");std::set<std::string> selection(selected.begin(),selected.end());demand(selection.size()==selected.size(),"Duplicate template selection");
    for(const auto& id:selection)demand(std::ranges::find(t.rules,id,&TemplateRule::id)!=t.rules.end(),"Unknown selected template rule");
    TemplateResult result;result.draft=draft;auto visual=parseJson(draft.bundle.visualJson);auto metadata=parseJson(draft.metadataJson);
    Json pending=metadata.value("templateProposals",Json::array());demand(pending.size()+selected.size()<=256,"Template proposal limit");std::set<std::string> targets;
    for(const auto& r:t.rules)if(selection.contains(r.id)) {
        bool applicable=true;for(const auto& c:r.capabilities)if(!capabilities.contains(c))applicable=false;
        for(const auto& o:r.observations)if(!observations.contains(o))applicable=false;
        if(!applicable){result.skipped.push_back(r.id+": missing capability or observation");continue;}
        if(r.target=="object-slots"||r.target=="animation-slots") {
            pending.push_back({{"template",t.id},{"rule",r.id},{"kind",t.kind},{"value",parseJson(r.valueJson)},{"verification",r.verification},
                {"state","unbound"},{"evidence","Reusable recipe only; bind and verify source fields for this exact game."}});result.applied.push_back(r.id);continue;
        }
        if(!targets.insert(r.target).second){result.conflicts.push_back(r.id+": two selected rules claim "+r.target);continue;}
        const auto value=parseJson(r.valueJson);
        if(visual.contains(r.target)&&visual.at(r.target)!=value&&!replaceTargets.contains(r.target)) {
            result.conflicts.push_back(r.id+": existing "+r.target+" requires explicit replacement review");continue;
        }
        if(r.target=="reconstruction") {
            auto pack=reconstruction::parseRulePack(value.dump());
            for(auto& rule:pack.rules) {
                rule.evidence.context=draft.context;rule.evidence.status=reconstruction::Status::suggested;
                rule.evidence.memory.clear();rule.evidence.graphics.clear();rule.evidence.first=rule.evidence.last=0;
                rule.evidence.notes="Template "+t.id+" / "+r.id+": target-game classification and alignment require explicit review. "+rule.evidence.notes;
                if(rule.evidence.notes.size()>1024)rule.evidence.notes.resize(1024);
            }
            const auto file="assets/templates/"+t.id+"/"+r.id+".rules.json";
            result.draft.supplementaryJson[file]=reconstruction::serializeRulePack(pack);
            visual[r.target]={{"version",1},{"rulePack",file},{"mappings",Json::array()}};
        }else visual[r.target]=value;
        result.applied.push_back(r.id);
        pending.push_back({{"template",t.id},{"rule",r.id},{"state","presentation-draft"},{"verification",r.verification}});
    }
    metadata["templateProposals"]=pending;metadata["automaticActivation"]=false;result.draft.metadataJson=metadata.dump(2);result.draft.bundle.visualJson=visual.dump(2);return result;
}
} // namespace mrr::authoring
