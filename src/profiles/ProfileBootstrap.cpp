// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileBootstrap.hpp>
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
#include <ModernRetro3dRenderer/ProfileWizard.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <algorithm>
#include <cmath>
#include <regex>

namespace mrr::authoring {
using namespace analysis::detail;
DraftProfile bootstrap(ProfileManager& manager,analysis::Context context,std::string id,std::string title,
                       std::string_view targetMode,std::span<const analysis::Candidate> candidates) {
    static_cast<void>(readiness({},targetMode));
    demand(candidates.size()<=4096,"Draft candidate budget exceeded");
    const auto entries=manager.discover();
    const auto system=std::ranges::find_if(entries,[&](const auto& e){return e.type=="system"&&e.id==context.console&&e.error.empty();});
    demand(system!=entries.end(),"No compatible system profile for this draft");
    auto systemJson=parseJson(analysis::readLocalJson(system->path));
    demand(systemJson.at("backend")==context.backend,"Draft system/backend mismatch");
    const auto& regions=systemJson.at("memoryRegions");
    demand(!regions.empty(),"No declared memory descriptor; retain an analysis project instead of inventing a decoder region");
    DraftProfile draft;draft.context=std::move(context);draft.program.scene=id;
    if(const auto existing=manager.matchRom(draft.context.console,draft.context.backend,draft.context.romHash);
       existing&&existing->decoder.id==analysis::declarativeDecoderId) {
        draft.program=analysis::parseProgram(existing->decoder.rules);
    } else {
        // This selects the requested authoring presentation contract only. An
        // empty volume draft supplies no world coordinates, camera or geometry.
        draft.program.volume=targetMode=="retro3d"||targetMode=="enhanced3d";
    }
    draft.program.complete=false; // Even copied reviewed mappings require a new explicit validation/activation.
    draft.bundle=analysis::authorProfile(draft.program,draft.context,std::move(id),std::move(title),"original",
        systemJson.at("nativeResolution")[0].get<unsigned>(),systemJson.at("nativeResolution")[1].get<unsigned>(),
        regions[0].at("id").get<std::string>());
    auto visual=parseJson(draft.bundle.visualJson);
    visual["rendering"]["mode"]=targetMode;
    draft.bundle.visualJson=visual.dump(2);
    for(auto& cap:systemJson.at("capabilities")) {
        if(cap.at("status")!="unsupported")cap["status"]="inferred";
        cap["evidence"]="Inherited system declaration only; actual game/source capabilities require observation and verification.";
    }
    draft.systemJson=systemJson.dump(2);
    for(const auto& candidate:candidates) {
        demand(candidate.context==draft.context,"Candidate belongs to a different game/backend/revision/configuration");
        demand(std::isfinite(candidate.score),"Nonfinite candidate ranking");
        demand(candidate.meaning.size()<=128&&candidate.notes.size()<=1024&&candidate.evidence.size()<=64&&
            candidate.contradictions.size()<=64,"Candidate evidence budget exceeded");
        for(const auto& evidence:candidate.evidence)demand(evidence.size()<=1024,"Candidate evidence entry limit");
        for(const auto& contradiction:candidate.contradictions)demand(contradiction.size()<=1024,"Candidate contradiction entry limit");
        demand(unsigned(candidate.review)<=unsigned(analysis::Review::unsupported),"Invalid candidate review state");
        analysis::validate(candidate.encoding);
        const auto r=std::ranges::find_if(regions,[&](const auto& x){return x.at("id")==candidate.region.id;});
        demand(r!=regions.end(),"Candidate memory domain is absent from the system profile");
        const auto size=r->at("size").get<std::uint64_t>();
        demand(candidate.region.extent&&candidate.offset<=candidate.region.extent&&candidate.encoding.width<=candidate.region.extent-candidate.offset,"Candidate exceeds its captured memory descriptor");
        demand(candidate.offset<=size&&candidate.encoding.width<=size-candidate.offset,"Candidate exceeds the declared memory domain");
        MappingProposal proposal;proposal.role=candidate.meaning.empty()?"unclassified-memory":candidate.meaning;
        proposal.source=candidate.region.id+"/"+std::to_string(candidate.offset);
        proposal.evidence="Copied memory candidate; semantic object/role assignment is still required. "+candidate.notes;
        proposal.candidate=candidate;proposal.candidate.history.clear(); // No raw memory samples in an ordinary draft.
        draft.proposals.push_back(std::move(proposal));
    }
    for(auto& p:draft.proposals)p.ambiguous=std::ranges::count(draft.proposals,p.role,&MappingProposal::role)>1;
    std::ranges::sort(draft.proposals,[](const auto& a,const auto& b){
        if(a.candidate.score!=b.candidate.score)return a.candidate.score>b.candidate.score;
        return a.source<b.source;
    });
    Json proposals=Json::array();
    for(const auto& p:draft.proposals)proposals.push_back({{"role",p.role},{"source",p.source},{"state",analysis::reviewName(p.candidate.review)},
        {"score",p.candidate.score},{"ambiguous",p.ambiguous},{"evidence",p.evidence},{"encoding",encodingJson(p.candidate.encoding)},
        {"region",p.candidate.region.id},{"offset",p.candidate.offset},{"bank",p.candidate.region.bank},
        {"references",p.candidate.evidence},{"contradictions",p.candidate.contradictions}});
    draft.metadataJson=Json{{"format","mrr-profile-draft"},{"version",1},{"id",draft.bundle.gameId},
        {"context",contextJson(draft.context)},{"targetMode",targetMode},{"quality","draft"},{"automaticActivation",false},
        {"proposals",proposals},{"missingDataPolicy","Unavailable fields remain absent; proposals and requested presentation dimensions are not verified semantic mappings."}}.dump(2);
    return draft;
}
void saveDraft(const std::filesystem::path& outputRoot,const DraftProfile& draft) {
    const std::regex identifier("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}");
    demand(std::regex_match(draft.bundle.gameId,identifier)&&std::regex_match(draft.context.console,identifier),"Invalid draft/system identifier");
    const auto game=parseJson(draft.bundle.gameJson);
    demand(game.at("id")==draft.bundle.gameId&&game.at("system")==draft.context.console&&
        game.at("decoder").at("rules").at("complete")==false,"Only inactive, consistently identified drafts may be published here");
    demand(game.at("romHashes")==Json::array({draft.context.romHash})&&game.at("backends")==Json::array({draft.context.backend}),"Draft content/backend identity mismatch");
    demand(analysis::serializeProgram(analysis::parseProgram(game.at("decoder").at("rules").dump()))==analysis::serializeProgram(draft.program),"Draft program differs from its profile snapshot");
    const auto metadata=parseJson(draft.metadataJson,4*1024*1024);
    demand(context(metadata.at("context"))==draft.context&&metadata.at("id")==draft.bundle.gameId&&metadata.at("automaticActivation")==false,"Draft provenance/context mismatch");
    demand(!std::filesystem::exists(outputRoot),"Draft destination already exists; save a new revision instead of overwriting it");
    demand(!std::filesystem::is_symlink(outputRoot.parent_path()),"Linked draft destination is not accepted");
    const auto parent=std::filesystem::canonical(outputRoot.parent_path());
    demand(!std::filesystem::is_symlink(parent),"Linked draft destination is not accepted");
    const auto destination=parent/outputRoot.filename();
    demand(destination.filename()!="."&&destination.filename()!=".."&&!destination.filename().empty(),"Invalid draft directory");
    // Publishing a new root is staged so failed whole-profile validation cannot
    // leave a half-written game/visual pair for normal profile discovery.
    const auto stage=parent/(".draft-stage-"+draft.bundle.gameId);
    demand(!std::filesystem::exists(stage),"Another draft with this ID is being staged");
    demand(std::filesystem::create_directory(stage),"Draft staging directory was claimed concurrently");
    struct Cleanup {std::filesystem::path path;bool published{};~Cleanup(){if(!published){std::error_code ec;std::filesystem::remove_all(path,ec);}}} cleanup{stage};
    std::filesystem::create_directory(stage/"systems");
    analysis::writeLocalJson(stage,std::filesystem::path("systems")/(draft.context.console+".json"),draft.systemJson);
    demand(draft.supplementaryJson.size()<=128,"Draft supplementary file limit");std::size_t total{};
    for(const auto& [file,bytes]:draft.supplementaryJson) {
        demand(file.starts_with("assets/templates/")&&std::filesystem::path(file).extension()==".json"&&bytes.size()<=4*1024*1024&&bytes.size()<=16*1024*1024-total,"Invalid/oversized template data file");
        total+=bytes.size();analysis::writeLocalJson(stage,file,bytes);
    }
    analysis::exportProfile(stage,draft.bundle);
    analysis::writeLocalJson(stage,"draft.json",draft.metadataJson);
    analysis::writeLocalJson(stage,"program.json",analysis::serializeProgram(draft.program));
    authoring::WizardProgress wizard;wizard.context=draft.context;wizard.id=draft.bundle.gameId;
    wizard.name=game.at("name").get<std::string>();wizard.program=draft.program;wizard.replacement=2;
    wizard.notes[0]="Generated inactive draft. Review separate candidates.json and draft.json; no semantic field assignment or automatic activation.";
    analysis::writeLocalJson(stage,"wizard.json",serializeWizard(wizard));
    std::vector<analysis::Candidate> candidates;for(const auto& proposal:draft.proposals)candidates.push_back(proposal.candidate);
    analysis::writeLocalJson(stage,"candidates.json",analysis::serializeCandidates(candidates));
    demand(!std::filesystem::exists(destination),"Draft destination changed during validation");
    publishNewRoot(stage,destination);cleanup.published=true;
}
} // namespace mrr::authoring
