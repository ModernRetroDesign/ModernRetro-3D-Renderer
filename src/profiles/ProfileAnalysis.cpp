// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProfileAnalysis.hpp>
#include "../analysis/AnalysisJson.hpp"
#include <chrono>

namespace mrr::authoring {
using namespace analysis::detail;
ProfileAnalysis analyzeRecording(ProfileManager& manager,const analysis::Recording& recording,std::string id,std::string title,
    std::string_view mode,const AnalysisBudget& budget,const reconstruction::AssetLibrary* assets,
    const std::function<bool()>& cancelled,const std::function<void(unsigned,unsigned)>& progress) {
    using Clock=std::chrono::steady_clock;const auto begin=Clock::now();
    demand(budget.frames>=2&&budget.frames<=128&&budget.memoryBytes<=4096&&budget.candidates>=1&&budget.candidates<=128&&
        budget.graphics>=1&&budget.graphics<=512&&budget.objects>=1&&budget.objects<=256&&budget.bytes>=1024&&budget.bytes<=64*1024*1024,"Invalid profile analysis budget");
    demand(!recording.frames.empty()&&recording.frames.size()<=4096,"No bounded executed observations are available");
    const unsigned planned=unsigned(std::min<std::size_t>(recording.frames.size(),budget.frames));
    unsigned width{},height{};
    for(const auto& entry:manager.discover())if(entry.type=="system"&&entry.id==recording.context.console&&entry.error.empty()) {
        const auto system=parseJson(analysis::readLocalJson(entry.path));width=u32(system.at("nativeResolution")[0]);height=u32(system.at("nativeResolution")[1]);break;
    }
    analysis::Limits limits;limits.history=budget.frames;limits.historyBytes=budget.bytes;limits.candidates=budget.memoryBytes;
    analysis::Experiment experiment(limits);std::vector<analysis::Observation> selected;
    selected.reserve(planned);std::size_t bytes{};std::uint64_t last{};
    if(progress)progress(0,planned);
    for(unsigned n=0;n<planned;++n) {
        if(cancelled&&cancelled())throw std::runtime_error("Profile analysis cancelled; no draft published");
        const auto index=planned==1?0:std::size_t(n)*(recording.frames.size()-1)/(planned-1);
        auto sample=recording.frames[index];demand(sample.snapshot&&sample.snapshot->context==recording.context,"Observation context mismatch");
        demand(n==0||sample.snapshot->frame>last,"Analysis requires one monotonically increasing recorded timeline");last=sample.snapshot->frame;
        // Keep the selected immutable snapshot; bound memory before accumulation.
        const auto cost=sample.snapshot->byteSize()+sample.graphics.size()*sizeof(analysis::GraphicsReference);
        demand(cost<=budget.bytes-bytes,"Selected observations exceed analysis memory budget");bytes+=cost;
        if(sample.graphics.size()>budget.graphics)sample.graphics.resize(budget.graphics);
        if(sample.decoded&&sample.decoded->objects.size()>budget.objects)sample.decoded->objects.resize(budget.objects);
        experiment.append(sample);selected.push_back(std::move(sample));if(progress)progress(n+1,planned);
    }
    Json associations=Json::array(),cameras=Json::array(),animations=Json::array(),assetMatches=Json::array();
    std::vector<analysis::Candidate> candidates;const auto memoryStart=Clock::now();
    if(selected.size()>=3&&budget.memoryBytes) {
        unsigned remaining=budget.memoryBytes;
        for(const auto& region:selected.front().snapshot->regions) {
            if(!remaining)break;
            if(region.bytes.empty())continue;
            const auto size=std::min<std::size_t>(remaining,region.bytes.size());remaining-=unsigned(size);
            analysis::MemorySearch search(limits);analysis::SearchSpec spec{region.identity.id,region.offset,size,1,{},region.identity.bank};
            search.begin(selected.front().snapshot,spec);
            while(!search.advance(128))if(cancelled&&cancelled())throw std::runtime_error("Profile analysis cancelled");
            for(std::size_t n=1;n<selected.size();++n) {
                search.refine(selected[n].snapshot,{});while(!search.advance(128))if(cancelled&&cancelled())throw std::runtime_error("Profile analysis cancelled");
            }
            for(unsigned meaning=0;meaning<6;++meaning) {
                const auto ranked=analysis::rank(search,experiment,analysis::Meaning(meaning),{},budget.candidates);
                for(auto candidate:ranked) {
                    if(candidates.size()>=768)break;
                    candidate.review=analysis::Review::inferred;candidate.notes="Bounded observed correlation only; object role and gameplay access require independent verification.";
                    candidate.history.clear();candidates.push_back(std::move(candidate));
                }
            }
        }
    }
    const auto memoryEnd=Clock::now();analysis::ObjectTracker tracker;
    std::map<std::string,std::vector<analysis::AnimationTransition>> transitions;
    std::set<std::string> ambiguousAnimationSources;
    unsigned decodedObjects{},graphicsCount{};
    for(const auto& sample:selected) {
        if(cancelled&&cancelled())throw std::runtime_error("Profile analysis cancelled");
        graphicsCount+=unsigned(sample.graphics.size());std::vector<analysis::ObjectObservation> objects;
        if(sample.decoded) {
            decodedObjects+=unsigned(sample.decoded->objects.size());
            for(const auto& object:sample.decoded->objects) {
                if(objects.size()>=256)break;
                analysis::ObjectObservation observed;observed.source="decoded/"+(object.id?std::to_string(*object.id):"unidentified");
                observed.position=object.transform.position;observed.space=CoordinateSpace::world;observed.review=analysis::Review::observed;observed.active=object.visible;
                objects.push_back(observed);
                if(width&&height&&sample.decoded->camera&&objects.size()<256) {
                    const auto ndc=projectToNdc(clipFromWorld(*sample.decoded->camera,float(width)/height),object.transform.position);
                    if(ndc) {
                        auto projected=observed;projected.source+="/projected";projected.space=CoordinateSpace::screen;
                        projected.position={(ndc->x+1)*.5F*width,(ndc->y+1)*.5F*height,0};objects.push_back(std::move(projected));
                    }
                }
                if(assets&&assetMatches.size()<256) {
                    reconstruction::MatchSource source;source.key=observed.source;
                    source.desired=(mode=="enhanced2d"||mode=="spritesIn3d"||mode=="roamingSprites")?reconstruction::AssetKind::sprite:reconstruction::AssetKind::mesh;
                    // Decoded type is observed, not upgraded to verified here.
                    source.evidence.context=recording.context;source.evidence.status=reconstruction::Status::suggested;
                    source.evidence.reasons={"Existing decoder observation; semantic type requires independent review"};
                    if(object.animation)source.animations={object.animation->clip};
                    for(const auto& match:reconstruction::matchAssets(source,*assets,8))assetMatches.push_back({{"object",source.key},{"asset",match.asset},
                        {"score",match.evidence.score},{"evidence",match.evidence.reasons},{"missing",match.missing},{"ambiguous",match.ambiguous},{"state","suggested"}});
                }
            }
            if(sample.decoded->camera&&cameras.size()<128) {
                const auto& c=*sample.decoded->camera;cameras.push_back({{"frame",sample.snapshot->frame},{"eye",vectorJson(c.eye)},{"target",vectorJson(c.target)},
                    {"projection",unsigned(c.projection)},{"state","observed"},{"evidence","Existing decoded camera; screen/model/world scope and native source still require verification"}});
            }
        }
        tracker.update(sample.snapshot->frame,objects,32,3);
        for(const auto space:{CoordinateSpace::screen,CoordinateSpace::world}) {
            for(const auto& a:analysis::associate(tracker.tracks(),sample.graphics,space,16)) {
                if(associations.size()>=256)break;
                associations.push_back({{"frame",sample.snapshot->frame},{"targetTrack",a.track},{"sources",a.graphics},
                    {"score",a.score},{"error",a.error},{"ambiguous",a.ambiguous},{"evidence",a.evidence},{"state","inferred"}});
            }
        }
        std::set<std::string> frameSources;
        for(const auto& g:sample.graphics) {
            const auto source=std::to_string(unsigned(g.kind))+"/"+g.identity+"/"+g.source;
            if(!frameSources.insert(source).second){ambiguousAnimationSources.insert(source);continue;}
            if(transitions.size()>=budget.graphics&&!transitions.contains(source))continue;
            transitions[source].push_back({sample.snapshot->frame,std::to_string(g.shapeSignature),std::to_string(g.appearanceSignature),std::string(analysis::actionName(sample.action))});
        }
    }
    const auto associationEnd=Clock::now();
    for(const auto& [source,samples]:transitions) {
        if(ambiguousAnimationSources.contains(source))continue;
        const auto pattern=analysis::analyzeAnimation(samples);
        if(pattern.transitions.size()<2)continue;
        animations.push_back({{"source",source},{"transitions",pattern.transitions.size()},{"period",pattern.period?Json(*pattern.period):Json()},
            {"oneShotCandidate",pattern.oneShot},{"state","candidate"},{"evidence","Observed source appearance/shape transitions; clip semantics and directional variants remain unassigned"}});
    }
    ProfileAnalysis result;result.analyzedFrames=planned;
    result.draft=bootstrap(manager,recording.context,std::move(id),std::move(title),mode,candidates);
    auto metadata=parseJson(result.draft.metadataJson);metadata["graphicsAssociations"]=associations;metadata["cameraObservations"]=cameras;
    metadata["animationSuggestions"]=animations;metadata["assetSuggestions"]=assetMatches;
    metadata["sourceRecording"]=recording.id;metadata["gameplayAccess"]="unverified unless separately documented by an independent scenario";
    result.draft.metadataJson=metadata.dump(2);
    result.suggestions=unsigned(candidates.size()+associations.size()+animations.size()+assetMatches.size());
    const auto elapsed=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
    result.reportJson=Json{{"format","mrr-profile-analysis"},{"version",1},{"context",contextJson(recording.context)},{"recording",recording.id},
        {"analyzedFrames",planned},{"recordedFrames",recording.frames.size()},{"sampled",planned<recording.frames.size()},
        {"decodedObjectObservations",decodedObjects},{"graphicsObservations",graphicsCount},{"memoryCandidates",candidates.size()},
        {"graphicsAssociations",associations},{"cameraObservations",cameras},{"animationSuggestions",animations},{"ambiguousAnimationSources",ambiguousAnimationSources},{"assetSuggestions",assetMatches},
        {"metrics",{{"memoryAnalysisMs",elapsed(memoryStart,memoryEnd)},{"graphicsAssociationMs",elapsed(memoryEnd,associationEnd)},
            {"draftGenerationMs",elapsed(associationEnd,Clock::now())},{"totalMs",elapsed(begin,Clock::now())},{"selectedObservationBytes",bytes},
            {"suggestions",result.suggestions},{"accepted",0},{"rejected",0},{"newVerifiedMappings",0}}},
        {"limitations",{"Relative ranks are not probabilities or verified semantic identities","Title/menu/gameplay access is not inferred from inputs or filenames",
            "Only explicitly captured memory windows are scanned; no arbitrary RAM reads","No emulator or gameplay state is modified"}}}.dump(2);
    return result;
}
} // namespace mrr::authoring
