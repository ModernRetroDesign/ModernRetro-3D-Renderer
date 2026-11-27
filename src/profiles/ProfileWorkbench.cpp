// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileWorkbench.hpp>
#include <ModernRetro3dRenderer/Reconstruction.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <tuple>
#include "../analysis/AnalysisJson.hpp"

namespace mrr::authoring {
namespace {
void require(bool v,std::string_view reason){if(!v)throw std::runtime_error(std::string(reason));}
std::string read(const std::filesystem::path& p) {
    require(std::filesystem::is_regular_file(p)&&std::filesystem::file_size(p)<=8*1024*1024,"Missing/oversized profile dependency");
    std::ifstream f(p,std::ios::binary);std::string s(std::size_t(std::filesystem::file_size(p)),'\0');
    require(bool(f.read(s.data(),std::streamsize(s.size())))&&f.peek()==EOF,"Profile dependency changed during read");return s;
}
bool reviewed(analysis::Review r){return r==analysis::Review::userVerified||r==analysis::Review::automaticallyValidated;}
Capability mapped(std::string key,const analysis::Mapping& m,std::string next) {
    return {std::move(key),m.evidence,std::move(next),m.constant?EvidenceState::inferred:
        reviewed(m.review)&&!m.evidence.empty()?EvidenceState::reviewed:EvidenceState::observed};
}
void set(Inspection& i,Capability c) {
    const auto p=std::ranges::find(i.capabilities,c.key,&Capability::key);
    if(p==i.capabilities.end())i.capabilities.push_back(std::move(c));else *p=std::move(c);
}
Capability get(const Inspection& i,std::string_view key) {
    const auto p=std::ranges::find(i.capabilities,key,&Capability::key);
    return p==i.capabilities.end()?Capability{std::string(key),"No applicable evidence","Open F9/F10 and verify this capability",EvidenceState::missing}:*p;
}
bool exactReport(const compatibility::Report& r,const compatibility::Game& g,const Inspection& i) {
    return !g.sha256.empty()&&!g.backend.commit.empty()&&!g.backend.binaryDigest.empty()&&
        r.outcome==compatibility::Outcome::passed&&r.executed&&r.executed==r.planned&&
        r.system==g.system&&r.sha256==g.sha256&&r.backend.id==g.backend.id&&
        r.backend.version==g.backend.version&&r.backend.commit==g.backend.commit&&r.backend.binaryDigest==g.backend.binaryDigest&&
        r.gameProfile==i.profile&&r.visualProfile==i.visual&&r.gameRevision==i.gameRevision&&r.visualRevision==i.visualRevision;
}
constexpr std::array modes{"enhanced2d","spritesIn3d","meshesIn3d","roamingSprites","retro3d","enhanced3d"};
}
std::string_view name(EvidenceState s) {
    constexpr std::array names{"missing","unsupported","inferred","observed","reviewed","verified","conflict"};
    return names.at(std::size_t(s));
}
bool Requirement::satisfied() const noexcept {
    return capability.state==EvidenceState::verified||(!semantic&&
        (capability.state==EvidenceState::observed||capability.state==EvidenceState::reviewed));
}
std::string revisionChecksum(std::string_view bytes) {
    return "fnv64:"+std::to_string(analysis::contentDigest(std::as_bytes(std::span(bytes))));
}
std::string visualRevision(const PreparedProfile& p) {
    std::string value=p.sourceJson;
    for(const auto& [file,stamp]:p.dependencies){(void)stamp;value+=revisionChecksum(read(file));}
    return revisionChecksum(value);
}
Inspection inspectProfile(ProfileManager& manager,const compatibility::Game& game,std::span<const compatibility::Report> reports,std::string_view requestedVisual) {
    require(reports.size()<=4096,"Profile report budget exceeded");
    Inspection out;
    if(game.sha256.empty()) {out.limitations.push_back("Content identity unavailable; catalog label is not an exact revision");return out;}
    const auto match=manager.matchRom(game.system,game.backend.id,game.sha256,game.gameProfile);
    if(!match)return out;
    out.profile=match->id;out.decoder=match->decoder.id;
    const auto entries=manager.discover();const auto entry=std::ranges::find(entries,match->id,&ProfileEntry::id);
    require(entry!=entries.end()&&entry->error.empty(),"Matched game profile is invalid");
    out.gameRevision=revisionChecksum(analysis::readLocalJson(entry->path));
    out.visual=requestedVisual.empty()?match->defaultVisual:std::string(requestedVisual);
    out.visuals=game.visuals;
    if(!out.visual.empty()&&std::ranges::find(out.visuals,out.visual)==out.visuals.end())out.visuals.push_back(out.visual);
    std::shared_ptr<const PreparedProfile> visual;
    if(!out.visual.empty()) {
        visual=manager.prepare(out.visual);out.visualRevision=visualRevision(*visual);
        require(visual->game==match->id&&visual->system==game.system&&visual->appliesTo(game.backend.id,match->content,game.sha256),
            "Visual profile does not apply to this exact game/backend");
        set(out,{"rules","Existing profile precedence applies; no conflicting rule claim is made","Review competing rules before activation",EvidenceState::observed});
        if(std::ranges::any_of(visual->warnings,[](const auto& w){return w.starts_with("Ambiguous rules ");}))
            set(out,{"rules","Competing matching rules are reported by the existing resolver","Resolve ambiguity or add an explicit reviewed override",EvidenceState::conflict});
        set(out,{"assets","Referenced assets passed the existing loader; semantic matching is separate","Review asset assignment against observed objects",EvidenceState::observed});
        if(visual->assets.empty())set(out,{"assets","No replacement assets are declared","Assign an original or appropriately licensed asset",EvidenceState::missing});
        if(std::ranges::any_of(visual->warnings,[](const auto& w){return w.starts_with("Asset ");}))
            set(out,{"assets","At least one asset failed validation; original fallback does not prove replacement availability","Repair the missing or malformed asset before activation",EvidenceState::missing});
        if(visual->reconstruction) {
            const bool missingModule=std::ranges::any_of(visual->warnings,[](const auto& warning){return warning.find("module unavailable")!=std::string::npos;});
            set(out,{"environment",missingModule?"A required environment module is unavailable":"Reconstruction rule pack is configured, not scenario-verified",
                missingModule?"Provide and validate the missing module":"Verify tile/geometry rules and scene alignment",missingModule?EvidenceState::missing:EvidenceState::reviewed});
        }
        const bool suppression=std::ranges::any_of(visual->rules,[](const auto& r){return r.appearance.kind==AppearanceKind::mesh||r.appearance.kind==AppearanceKind::sprite||r.appearance.kind==AppearanceKind::hide;});
        if(suppression)set(out,{"suppression","Source replacement rules are configured","Run per-instance suppression and unrelated-source preservation checks",EvidenceState::reviewed});
        for(const auto& [key,value]:visual->capabilities) {
            std::string capability=key=="geometry"?"geometry":key=="texture"?"textures":key=="animation"?"animation":"";
            if(capability.empty())continue;
            set(out,{capability,"System/profile source declaration; not a game-specific runtime proof",
                "Capture the actual source and run a revision-scoped scenario",
                value==SourceStatus::unsupported?EvidenceState::unsupported:EvidenceState::inferred});
        }
    }
    if(match->decoder.id==analysis::declarativeDecoderId) {
        const auto program=analysis::parseProgram(match->decoder.rules);out.draft=!program.complete;out.modelOnly=program.projectionModel.has_value();
        set(out,{"decoder",out.draft?"Declarative program is deliberately incomplete and cannot drive normal replacement":"Reviewed declarative program; capability verification remains scenario-scoped",
            out.draft?"Review and validate candidate fields before enabling the program":"Run an exact-revision gameplay scenario",out.draft?EvidenceState::observed:EvidenceState::reviewed});
        for(const auto& object:program.objects) {
            if(object.fields.contains("x")&&object.fields.contains("y")) {
                auto c=mapped("positions",object.fields.at("x"),"Verify coordinates against independent original-video or known-state references");
                const auto y=mapped("positions",object.fields.at("y"),"");
                if(y.state!=c.state)c.state=EvidenceState::inferred;
                if(get(out,"positions").state==EvidenceState::missing)set(out,c);
            }
            if(object.fields.contains("id"))set(out,mapped("identity",object.fields.at("id"),"Verify object lifetime and slot reuse; do not infer persistent identity from an address"));
            else if(get(out,"identity").state==EvidenceState::missing)
                set(out,{"identity","Object ID is an authored alias, not an observed persistent gameplay identity","Map and verify identity or explicitly retain source-group scope",EvidenceState::inferred});
            if(!object.animations.empty())set(out,{"animation","Authored condition/clip mappings exist","Verify state values, timing, directions and transitions",EvidenceState::reviewed});
        }
        if(program.camera.existing)set(out,{"camera","Camera depends on qualified current source observations","Verify camera in the declared coordinate frame",EvidenceState::reviewed});
        else if(!program.camera.fields.empty()) {
            const auto dynamic=std::ranges::find_if(program.camera.fields,[](const auto& p){return !p.second.constant;});
            set(out,{"camera",dynamic==program.camera.fields.end()?"Authored presentation camera; no native camera recovery":"Camera mappings are configured",
                "Verify scrolling/projection with independent references",dynamic==program.camera.fields.end()?EvidenceState::inferred:EvidenceState::reviewed});
        }
        if(program.existingGeometry)set(out,{"geometry",out.modelOnly?"Selected-model contract; game-world placement and entity identity unavailable":"Existing qualified geometry is required at runtime",
            "Run geometry coverage, camera and source-ownership checks",EvidenceState::reviewed});
        if(out.modelOnly)out.limitations.push_back("Selected model only: world, gameplay actor, health/AI and animation clips are not established");
    } else if(!out.decoder.empty()) {
        set(out,{"decoder","Registered native decoder contract; fields are not inferred from its name","Inspect actual decoder output and attach exact scenario evidence",EvidenceState::observed});
        out.limitations.push_back("Native decoder field-level completeness requires actual observations; system capability declarations are insufficient");
    }
    for(const auto& r:reports)if(exactReport(r,game,out)&&r.stages[3].status==compatibility::Status::verified) {
        out.scenarioVerified=true;out.replacementVerified|=r.stages[4].status==compatibility::Status::verified;
        out.scenarios.push_back(r.scenario);
        set(out,{"regression","Passing exact content/backend/native/game/visual revision scenario: "+r.scenario,"Expand verification to additional scenes and transitions",EvidenceState::verified});
    }
    std::ranges::sort(out.scenarios);out.scenarios.erase(std::unique(out.scenarios.begin(),out.scenarios.end()),out.scenarios.end());
    out.limitations.push_back("Mapping reviews and JSON validity do not independently verify runtime semantics; a passing scene test does not verify every capability");
    return out;
}
Readiness readiness(const Inspection& i,std::string_view mode,std::string_view scope) {
    require(std::ranges::find(modes,mode)!=modes.end(),"Unknown target rendering mode");
    require(scope=="gameplay"||scope=="selected-model","Unknown target verification scope");
    Readiness out;out.mode=mode;out.scope=scope;
    const auto add=[&](const char* key,bool semantic=true,bool required=true) {
        auto c=get(i,key);
        if(scope=="gameplay"&&i.modelOnly&&(c.key=="geometry"||c.key=="camera"||c.key=="positions")) {
            c.state=EvidenceState::unsupported;c.evidence="Selected-model evidence cannot establish gameplay-world data";c.nextAction="Obtain independently verified gameplay-world observations";
        }
        out.requirements.push_back({std::move(c),required,semantic});
    };
    add("decoder",false);
    add("rules",false);
    if(mode=="enhanced2d") {add("sprites",false);add("backgrounds",false);add("positions");add("animation");add("assets",false);}
    else if(mode=="retro3d") {add("geometry");add("camera");add("textures",false);}
    else if(mode=="enhanced3d") {add("geometry");add("camera");add("assets",false);if(scope=="gameplay"){add("identity");add("animation");}}
    else {add("positions");add("identity");add("camera");add("environment");add("assets",false);add("animation");add("suppression");if(mode=="roamingSprites"){add("directions");add("depth");}}
    add("regression");
    if(mode=="retro3d")add("assets",false,false);
    out.configured=true;out.verified=true;
    for(const auto& r:out.requirements)if(r.required) {
        const auto s=r.capability.state;
        out.configured&=s!=EvidenceState::missing&&s!=EvidenceState::unsupported&&s!=EvidenceState::conflict;
        out.verified&=r.satisfied();
    }
    if(i.draft)out.verified=false;
    return out;
}
std::vector<DraftLocation> discoverDrafts(const std::filesystem::path& root,unsigned maximum) {
    require(maximum&&maximum<=4096,"Draft catalog limit exceeded");std::vector<DraftLocation> drafts;
    if(!std::filesystem::exists(root))return drafts;
    require(std::filesystem::is_directory(root)&&!std::filesystem::is_symlink(root),"Invalid generated-profile root");
    unsigned entries{};
    for(auto it=std::filesystem::recursive_directory_iterator(root);it!=std::filesystem::recursive_directory_iterator();++it) {
        require(++entries<=16384,"Generated-profile directory entry budget exceeded");
        if(it->is_symlink()){it.disable_recursion_pending();continue;}
        if(it.depth()>3){it.disable_recursion_pending();continue;}
        if(!it->is_regular_file()||it->path().filename()!="draft.json")continue;
        require(drafts.size()<maximum,"Generated-profile record budget exceeded");DraftLocation entry;entry.root=it->path().parent_path();
        try {
            const auto j=analysis::detail::parseJson(analysis::readLocalJson(it->path(),4*1024*1024),4*1024*1024);
            require(j.at("format")=="mrr-profile-draft"&&j.at("version")==1&&j.at("automaticActivation")==false,"Unsupported or active generated-profile metadata");
            entry.id=analysis::detail::text(j,"id",64);entry.context=analysis::detail::context(j.at("context"));entry.mode=analysis::detail::text(j,"targetMode",32);
            static_cast<void>(readiness({},entry.mode));
        }catch(const std::exception& error){entry.error=error.what();}
        drafts.push_back(std::move(entry));it.disable_recursion_pending();
    }
    std::ranges::sort(drafts,{},[](const auto& entry){return std::tuple{entry.id,entry.root.generic_string()};});return drafts;
}
std::vector<CoverageRow> inventory(const compatibility::Database& database,ProfileManager& manager,
                                 std::span<const compatibility::Report> reports,unsigned maximum,
                                 const std::function<bool()>& cancelled,const std::function<void(unsigned,unsigned)>& progress,std::span<const DraftLocation> drafts) {
    return inventory(database.games(),manager,reports,maximum,cancelled,progress,drafts);
}
std::vector<CoverageRow> inventory(std::span<const compatibility::Game> games,ProfileManager& manager,
                                 std::span<const compatibility::Report> reports,unsigned maximum,
                                 const std::function<bool()>& cancelled,const std::function<void(unsigned,unsigned)>& progress,std::span<const DraftLocation> drafts) {
    require(maximum&&maximum<=4096&&games.size()<=maximum,"Profile inventory budget exceeded");
    const auto localDrafts=drafts.empty()?discoverDrafts(manager.root()/"generated"):std::vector<DraftLocation>{};
    if(drafts.empty())drafts=localDrafts;
    require(drafts.size()<=4096,"Draft catalog limit exceeded");
    std::vector<CoverageRow> rows;
    if(progress)progress(0,unsigned(games.size()));
    for(const auto& game:games) {
        if(cancelled&&cancelled())break;
        CoverageRow row;row.game=game;row.identified=!game.sha256.empty();
        row.tested=std::ranges::any_of(game.stages,[](const auto& stage){return !stage.evidence.empty()&&stage.status!=compatibility::Status::notTested;});
        try {
            row.inspection=inspectProfile(manager,game,reports);
            for(const auto& draft:drafts)if(draft.context.romHash==game.sha256&&draft.context.console==game.system&&draft.context.backend==game.backend.id) {
                row.availableDrafts.push_back(draft.id+" / "+draft.context.revision+" / "+draft.context.configuration);
                if(row.inspection.profile.empty()&&draft.error.empty()) {
                    ProfileManager draftManager(draft.root);auto identity=game;identity.gameProfile=draft.id;
                    auto inspection=inspectProfile(draftManager,identity);
                    require(inspection.draft,"Generated profile is no longer inactive; select a reviewed profile root explicitly");
                    inspection.limitations.push_back("Inactive generated root only; no automatic activation or imported semantic verification");
                    row.inspection=std::move(inspection);
                }
            }
            // Alternative tested visuals retain their own fingerprints. A
            // successful material/sprite variant is not hidden by the default.
            for(const auto& visual:game.visuals)if(visual!=row.inspection.visual) {
                try {
                    auto alternative=inspectProfile(manager,game,reports,visual);
                    if(alternative.scenarioVerified&&(!row.inspection.scenarioVerified||
                       (alternative.replacementVerified&&!row.inspection.replacementVerified)))row.inspection=std::move(alternative);
                }catch(const std::exception& e){row.inspection.limitations.push_back("Unavailable visual "+visual+": "+e.what());}
            }
            if(!row.inspection.profile.empty()) {
                row.classification=row.inspection.draft?"draft-profile":row.inspection.scenarioVerified?"verified-selected-scenarios":"partially-mapped";
                if(row.inspection.replacementVerified)row.classification="replacement-capable-selected-scenarios";
            } else if(game.stages[0].status==compatibility::Status::blocked)row.classification="blocked-native-execution";
            for(auto mode:modes)row.modes.push_back(readiness(row.inspection,mode));
        }catch(const std::exception& e){row.error=e.what();row.classification="invalid-profile";}
        rows.push_back(std::move(row));
        if(progress)progress(unsigned(rows.size()),unsigned(games.size()));
    }
    std::ranges::sort(rows,{},[](const auto& r){return std::tuple{r.game.system,r.game.title,r.game.sha256,r.game.id};});return rows;
}
std::string serializeInventory(std::span<const CoverageRow> rows,unsigned plannedRecords) {
    require(rows.size()<=4096,"Profile inventory budget exceeded");
    if(!plannedRecords)plannedRecords=unsigned(rows.size());
    require(plannedRecords>=rows.size()&&plannedRecords<=4096,"Invalid inventory plan count");
    using J=nlohmann::json;J result=J::array();unsigned identified{},tested{},drafts{},verified{},replacements{},manual{},blocked{};
    for(const auto& r:rows) {
        identified+=r.identified;tested+=r.tested;drafts+=r.inspection.draft;verified+=r.inspection.scenarioVerified;
        replacements+=r.inspection.replacementVerified;manual+=!r.inspection.scenarioVerified;
        blocked+=r.classification=="blocked-native-execution";
        J modesJson=J::array();
        for(const auto& mode:r.modes) {
            J requirements=J::array();for(const auto& q:mode.requirements)requirements.push_back({{"key",q.capability.key},{"required",q.required},
                {"state",name(q.capability.state)},{"satisfied",q.satisfied()},{"evidence",q.capability.evidence},{"nextAction",q.capability.nextAction}});
            modesJson.push_back({{"mode",mode.mode},{"scope",mode.scope},{"configured",mode.configured},{"verified",mode.verified},{"requirements",requirements}});
        }
        result.push_back({{"id",r.game.id},{"system",r.game.system},{"title",r.game.title},{"region",r.game.region},{"revision",r.game.revision},
            {"sha256",r.game.sha256},{"backend",r.game.backend.id},{"backendVersion",r.game.backend.version},{"backendCommit",r.game.backend.commit},
            {"backendBinaryDigest",r.game.backend.binaryDigest},{"classification",r.classification},{"identified",r.identified},{"tested",r.tested},
            {"gameProfile",r.inspection.profile},{"visualProfile",r.inspection.visual},{"visualProfiles",r.inspection.visuals},{"decoder",r.inspection.decoder},
            {"gameRevision",r.inspection.gameRevision},{"visualRevision",r.inspection.visualRevision},{"scenarios",r.inspection.scenarios},
            {"limitations",r.inspection.limitations},{"availableInactiveDrafts",r.availableDrafts},{"error",r.error},{"modes",modesJson}});
    }
    return J{{"format","mrr-profile-inventory"},{"version",1},{"complete",rows.size()==plannedRecords},{"plannedRecords",plannedRecords},{"records",result},{"summary",{{"records",rows.size()},{"identifiedRecords",identified},
        {"testedRecords",tested},{"draftProfiles",drafts},{"scenarioVerifiedProfiles",verified},{"replacementProfiles",replacements},{"manualAuthoringRecords",manual},{"blockedRecords",blocked}}},
        {"note","Counts are catalog records, not unique titles or whole-game support. No single completeness percentage is computed."}}.dump(2);
}
} // namespace mrr::authoring
