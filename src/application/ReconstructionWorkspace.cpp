// SPDX-License-Identifier: MIT
#include "ReconstructionWorkspace.hpp"
#include "AuthoringUiScale.hpp"
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <imgui.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <regex>
#include <sstream>
#include <stdexcept>

namespace mrr {
namespace {
using namespace reconstruction;
using Json = nlohmann::json;
bool text(const char *label, std::string &value, std::size_t limit = 512) {
    std::array<char, 2048> buffer{};
    std::snprintf(buffer.data(), buffer.size(), "%s", value.c_str());
    if (ImGui::InputText(label, buffer.data(), std::min(limit + 1, buffer.size()))) {
        value = buffer.data();
        return true;
    }
    return false;
}
void number(const char *label, unsigned &value, unsigned low, unsigned high) {
    int n = int(value);
    if (ImGui::InputInt(label, &n))
        value = unsigned(std::clamp(n, int(low), int(high)));
}
void require(bool condition, std::string_view error) {
    if (!condition)
        throw std::runtime_error(std::string(error));
}
const char* coverageName(SpriteSignatureCoverage coverage) {
    switch(coverage) {
    case SpriteSignatureCoverage::complete: return "complete source image";
    case SpriteSignatureCoverage::firstTile: return "first tile only";
    default: return "address only";
    }
}
MatchSource objectSource(const ObjectState &object, const Observation &observation) {
    MatchSource source;
    source.key = "object/" + std::to_string(object.id.value_or(0));
    source.verifiedType = object.type;
    source.desired = AssetKind::sprite;
    source.tags = {object.type == ObjectType::player  ? "player"
                   : object.type == ObjectType::enemy ? "enemy"
                                                      : "environment"};
    source.signature.dimensions =
        object.actor ? object.actor->bounds.max - object.actor->bounds.min : object.transform.scale;
    if (object.actor)
        source.anchorOffset.y = object.actor->bounds.min.y - object.transform.position.y;
    source.evidence.context = observation.context;
    source.evidence.first = source.evidence.last = observation.frame;
    source.evidence.method = "existing decoded object identity; replacement still requires review";
    source.evidence.graphics = {object.mesh     ? object.mesh->asset
                                : object.sprite ? object.sprite->atlas
                                                : "decoded object"};
    if (object.animation)
        source.animations = {object.animation->clip};
    return source;
}
} // namespace
ReconstructionWorkspace::ReconstructionWorkspace(IRenderer &renderer, std::filesystem::path root)
    : renderer_(renderer), root_(std::move(root)) {
    model = reconstruction::originalRobotModel();
    project.rules.author = author_;
}
ReconstructionWorkspace::~ReconstructionWorkspace() {
    cancel();
    if (bakeTexture_)
        renderer_.releaseSpriteTexture(bakeTexture_);
}
void ReconstructionWorkspace::cancel() {
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
    running_ = false;
    progress_ = 0;
    {
        std::lock_guard lock(mutex_);
        pending_.reset();
    }
}
void ReconstructionWorkspace::bind(analysis::Context context) {
    cancel();
    {
        std::lock_guard lock(mutex_);
        pending_.reset();
    }
    history_.clear();
    historyBytes_ = 0;
    mergeGroups_.clear();
    results_ = {};
    project = reconstruction::Project();
    project.context = std::move(context);
    project.rules.author = author_;
    tracker_.clear();
    trackedFrame_ = 0;
    previewEngine_.clear();
    previewEnabled = false;
    message = "Capture observations; automated results remain suggestions until reviewed.";
}
void ReconstructionWorkspace::discontinuity() {
    cancel();history_.clear();historyBytes_=0;tracker_.clear();trackedFrame_=0;
    previewEngine_.clear();animator_.reset();previewEnabled=characterViewer_=false;characterTime_=0;
    captureRequested_=analyzeRequested_=false;
    message="Native timeline restored: transient tracking/previews cleared; authored project and assets retained";
}
void ReconstructionWorkspace::observe(reconstruction::Observation observation) {
    if (!history_.empty() && observation.frame == history_.back().frame)
        return;
    require(observation.context == project.context, "Reconstruction observation context changed");
    if (!history_.empty() && observation.frame < history_.back().frame) {
        history_.clear();
        tracker_.clear();
    }
    require(observation.sprites.size() <= 512 && observation.maps.size() <= 16, "Observation budget exceeded");
    const auto bytes = observationBytes(observation);
    require(bytes <= budget_.bytes, "Single observation exceeds history budget; narrow capture scope");
    history_.push_back(std::move(observation));
    historyBytes_ = 0;
    for (const auto &o : history_)
        historyBytes_ += observationBytes(o);
    while (history_.size() > budget_.history || historyBytes_ > budget_.bytes) {
        historyBytes_ -= observationBytes(history_.front());
        history_.erase(history_.begin());
    }
}
void ReconstructionWorkspace::analyze() {
    using namespace reconstruction;
    require(!history_.empty(), "Capture emulator graphics first");
    cancel();
    while (history_.size() > budget_.history) {
        historyBytes_ -= observationBytes(history_.front());
        history_.erase(history_.begin());
    }
    const auto history = history_;
    const auto library = project.library;
    const auto review = project.review;
    const auto grouping = grouping_;
    const auto budget = budget_;
    running_ = true;
    progress_ = 0;
    worker_ = std::jthread([this, history, library, review, grouping, budget](std::stop_token stop) {
        Results output;
        const auto begin = std::chrono::steady_clock::now();
        try {
            output.frame = history.back().frame;
            output.observation = history.back();
            auto groups = groupSprites(history, grouping, budget, stop, &progress_);
            if (stop.stop_requested()) {
                running_ = false;
                return;
            }
            output.groups = correctGroups(history.back(), groups, review);
            progress_ = .35F;
            output.clusters = clusterGeometry(history, budget, stop);
            if (stop.stop_requested()) {
                running_ = false;
                return;
            }
            output.tiles = classifyTiles(history.back(), budget);
            progress_ = .6F;
            for (const auto &group : output.groups) {
                MatchSource s;
                s.key = group.key;
                s.signature = group.signature;
                s.desired = AssetKind::sprite;
                s.evidence = group.evidence;
                output.sources.push_back(std::move(s));
            }
            for (const auto &cluster : output.clusters) {
                MatchSource s;
                s.key = cluster.key;
                s.signature = cluster.signature;
                s.desired = AssetKind::mesh;
                s.tags = {cluster.staticObserved ? "environment" : "moving"};
                s.evidence = cluster.evidence;
                output.sources.push_back(std::move(s));
            }
            for (const auto &tile : output.tiles) {
                MatchSource s;
                s.key = "tile/" + std::to_string(tile.layer) + "/" + std::to_string(tile.tile);
                s.desired = AssetKind::environment;
                s.tags = {std::string(categoryName(tile.category)), "environment"};
                s.evidence = tile.evidence;
                output.sources.push_back(std::move(s));
            }
            for (const auto &object : history.back().verifiedObjects)
                if (object.id) {
                    auto source = objectSource(object, history.back());
                    if (const auto *binding = review.find("binding/" + source.key);
                        binding && accepted(binding->status)) {
                        source.evidence.reasons.push_back(binding->notes);
                        source.evidence.author = binding->author;
                        source.evidence.graphics.push_back(binding->category);
                    }
                    output.sources.push_back(std::move(source));
                }
            for (const auto &s : output.sources) {
                if (stop.stop_requested()) {
                    running_ = false;
                    return;
                }
                auto matches = matchAssets(s, library);
                output.suggestions.insert(output.suggestions.end(), matches.begin(), matches.end());
            }
            for (const auto &object : history.back().verifiedObjects) {
                if (stop.stop_requested() || output.animations.size() >= 1024)
                    break;
                const auto matches = matchAssets(objectSource(object, history.back()), library, 3);
                for (const auto &match : matches) {
                    const auto asset = std::ranges::find(library.assets(), match.asset, &AssetMetadata::id);
                    if (asset == library.assets().end())
                        continue;
                    auto animations = suggestAnimations(object, *asset, objectSource(object, history.back()).evidence);
                    for (auto &animation : animations) {
                        if (output.animations.size() >= 1024)
                            break;
                        output.animations.push_back(std::move(animation));
                    }
                }
            }
            output.milliseconds =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        } catch (const std::exception &e) {
            output.error = e.what();
        }
        if (!stop.stop_requested()) {
            std::lock_guard lock(mutex_);
            pending_ = std::move(output);
        }
        progress_ = 1;
        running_ = false;
    });
}
void ReconstructionWorkspace::bake() {
    cancel();
    const auto source = model;
    require(allClips_ || !bakeSettings.clips.empty(), "Select at least one source clip");
    auto settings = bakeSettings;
    if (allClips_)
        settings.clips.clear();
    running_ = true;
    progress_ = 0;
    worker_ = std::jthread([this, source, settings](std::stop_token stop) {
        Results result;
        try {
            auto baked = bakeCache_.get(source, settings, stop, &progress_);
            if (!baked->cancelled)
                result.baked = *baked;
        } catch (const std::exception &e) {
            result.error = e.what();
        }
        if (!stop.stop_requested()) {
            std::lock_guard lock(mutex_);
            pending_ = std::move(result);
        }
        running_ = false;
    });
}
void ReconstructionWorkspace::publish() {
    std::optional<Results> result;
    {
        std::lock_guard lock(mutex_);
        result = std::move(pending_);
        pending_.reset();
    }
    if (!result)
        return;
    if (!result->error.empty()) {
        message = result->error;
        return;
    }
    if (result->baked) {
        auto texture = renderer_.uploadSpriteTexture(result->baked->image);
        if (bakeTexture_)
            renderer_.releaseSpriteTexture(bakeTexture_);
        bakeTexture_ = texture;
        baked_ = std::move(result->baked);
        SignatureRecord bakedRecord;
        bakedRecord.id = "bake-" + std::to_string(baked_->digest);
        bakedRecord.kind = "animation-atlas";
        bakedRecord.signature = imageSignature(baked_->image);
        bakedRecord.evidence.context = project.context;
        bakedRecord.evidence.method = "authorized mesh-pose bake; atlas pixels and clip metadata";
        bakedRecord.evidence.graphics = {
            std::to_string(analysis::contentDigest(std::as_bytes(std::span(baked_->atlasJson))))};
        project.signatures.insert(std::move(bakedRecord));
        message = "Baked " + std::to_string(baked_->atlas.frames.size()) + " frames; " +
                  std::to_string(baked_->milliseconds) + " ms. Preview before exporting.";
        return;
    }
    results_ = std::move(*result);
    source_ = 0;
    suggestion_ = 0;
    tile_ = 0;
    group_ = 0;
    mergeGroups_.clear();
    if (results_.frame > trackedFrame_) {
        tracker_.update(results_.observation, results_.groups);
        trackedFrame_ = results_.frame;
        for (const auto &group : results_.groups) {
            SignatureRecord record;
            record.id = "signature-" + std::to_string(project.signatures.records().size());
            record.kind = "composite";
            record.signature = group.signature;
            record.evidence = group.evidence;
            project.signatures.insert(std::move(record));
        }
        const auto addSignature = [&](std::string kind, const Signature &signature, Evidence evidence) {
            SignatureRecord r;
            r.id = "signature-" + std::to_string(project.signatures.records().size());
            r.kind = std::move(kind);
            r.signature = signature;
            r.evidence = std::move(evidence);
            project.signatures.insert(std::move(r));
        };
        for (const auto &c : results_.clusters)
            addSignature("geometry", c.signature, c.evidence);
        for (const auto &s : results_.observation.sprites) {
            Evidence e;
            e.context = project.context;
            e.first = e.last = results_.frame;
            e.graphics = {s.source};
            e.method = "hardware sprite descriptor";
            addSignature("sprite", s.signature, e);
        }
        for (const auto &m : results_.observation.maps) {
            Signature s;
            s.exact = analysis::contentDigest(std::as_bytes(std::span(m.tiles)));
            s.dimensions = {float(m.columns), float(m.rows), 0};
            s.bytes = m.tiles.size() * sizeof(std::uint32_t);
            Evidence e;
            e.context = project.context;
            e.first = e.last = results_.frame;
            e.method = "tile pattern layout";
            addSignature("tile-pattern", s, e);
        }
        if (results_.observation.geometry && results_.observation.geometry->texture.width) {
            Evidence e;
            e.context = project.context;
            e.first = e.last = results_.frame;
            e.method = "verified captured texture";
            addSignature("texture", imageSignature(results_.observation.geometry->texture), e);
        }
    }
    message = "Analysis produced suggestions from frame " + std::to_string(results_.frame) + " in " +
              std::to_string(results_.milliseconds) + " ms; gameplay was untouched.";
}
void ReconstructionWorkspace::index(ProfileRuntime &runtime) {
    using namespace reconstruction;
    auto profile = baseVisual_.empty() ? (runtime.active() ? runtime.manager().prepare(runtime.active()->profile().id)
                                                           : std::shared_ptr<const PreparedProfile>{})
                                       : runtime.manager().prepare(baseVisual_);
    require(bool(profile), "Select a visual profile to index its validated assets");
    baseVisual_ = profile->id;
    const auto json = Json::parse(profile->sourceJson);
    AssetLibrary library;
    for (const auto &definition : json.at("assets")) {
        const auto id = definition.at("id").get<std::string>();
        const auto ready = profile->assets.find(id);
        if (ready == profile->assets.end())
            continue;
        AssetMetadata a;
        a.id = id;
        a.file = definition.value("file", std::string{});
        a.kind = ready->second->kind == "atlas"  ? AssetKind::atlas
                 : ready->second->kind == "mesh" ? AssetKind::mesh
                                                 : AssetKind::texture;
        a.author = "Profile asset author (review source metadata)";
        a.license = "Unspecified - verify redistribution rights";
        a.source = profile->path.string();
        a.tags = {"profile", profile->system};
        if (!definition.value("builtin", std::string{}).empty()) {
            a.author = "ModernRetro3dRenderer contributors";
            a.license = "MIT";
            a.source = "builtin:demo-robots";
            a.tags.push_back("robot");
        }
        if (ready->second->atlas) {
            for (const auto &[actor, sprite] : ready->second->atlas->actors) {
                if (actor.starts_with("arena") && actor != "arenaPlayer")
                    continue;
                a.actor = actor;
                for (const auto &[name, clip] : sprite.clips) {
                    a.animations.push_back(name);
                    a.directions = unsigned(clip.directions.size());
                }
                break;
            }
        }
        if (ready->second->image.width)
            a.dimensions = {float(ready->second->image.width), float(ready->second->image.height), 0};
        if (!ready->second->mesh.vertices.empty())
            a.signature = geometrySignature(ready->second->mesh);
        library.add(std::move(a), root_);
    }
    project.library = std::move(library);
    message = "Indexed " + std::to_string(project.library.assets().size()) +
              " validated assets. Imported attribution remains an explicit review task.";
}
void ReconstructionWorkspace::reviewSelected(reconstruction::Status status, bool lock) {
    require(source_ < results_.sources.size() && suggestion_ < results_.suggestions.size(),
            "Select a source and replacement suggestion");
    const auto &source = results_.sources[source_];
    const auto &suggestion = results_.suggestions[suggestion_];
    require(suggestion.source == source.key, "Choose an alternative for the selected source");
    require(!notes_.empty(), "Enter concrete review evidence");
    reconstruction::Correction correction;
    correction.key = source.key;
    correction.asset = suggestion.asset;
    correction.author = author_;
    correction.notes = notes_;
    correction.status = status;
    correction.priority = reconstruction::Priority::verifiedUser;
    correction.locked = lock;
    correction.animation = clip_;
    correction.animationRate = animationRate_;
    correction.directions = reviewDirections_;
    correction.fallbackClip = fallbackClip_;
    project.review.set(std::move(correction), true);
    message = "Saved explicit " + std::string(reconstruction::statusName(status)) +
              " mapping; rerunning suggestions cannot overwrite it.";
}
bool ReconstructionWorkspace::update(ProfileRuntime &runtime, const FrameState *frame,
                                     const std::function<reconstruction::Observation()> &capture,
                                     const std::function<bool(std::string_view)> &activate) {
    using namespace reconstruction;
    const bool dirty = visible || previewEnabled || running_ || captureRequested_ || exportRequested_ || bakeRequested_;
    try {
        publish();
        if (captureRequested_) {
            captureRequested_ = false;
            observe(capture());
        }
        if (indexRequested_) {
            indexRequested_ = false;
            index(runtime);
        }
        if (analyzeRequested_) {
            analyzeRequested_ = false;
            analyze();
        }
        if (autoAnalyze_ && visible && !running_) {
            publish();
            if (!history_.empty() && history_.back().frame > results_.frame + 8)
                analyze();
        }
        if (bakeRequested_) {
            bakeRequested_ = false;
            bake();
        }
        if (importModel_) {
            importModel_ = false;
            const std::filesystem::path path=modelPath_;
            if(path.extension()==".gltf"||path.extension()==".glb") {
                const auto read=[](const std::filesystem::path &p){
                    require(std::filesystem::is_regular_file(p)&&std::filesystem::file_size(p)<=8*1024*1024,"Skeletal source file exceeds budget or is missing");
                    std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});
                };
                const auto dir=std::filesystem::weakly_canonical(path.parent_path());
                auto rig=character::readSkeletalGltf(read(path),[&](auto uri){
                    const auto p=std::filesystem::weakly_canonical(dir/std::string(uri));
                    const auto rel=p.lexically_relative(dir);require(!rel.empty()&&*rel.begin()!="..","Skeletal buffer link escapes selected folder");return read(p);
                });
                model=skeletalModel(rig,"local-character","User review required","UNVERIFIED","local user-selected glTF/GLB; redistribution rights unverified",16);
                message="Loaded validated skeletal clips for local baking. Set author/license and verify source rights before sharing.";
            } else {
                model = parseModel(analysis::readLocalJson(path, 4 * 1024 * 1024));
                message = "Loaded supplied mesh-pose clips.";
            }
        }
        if(characterBake_) {
            characterBake_=false;require(runtime.active()&&runtime.active()->profile().assets.contains(characterRig_),"Select a loaded rig");
            auto rig=*runtime.active()->profile().assets.at(characterRig_)->skeleton;
            model=skeletalModel(rig,"local-character","User review required","UNVERIFIED","local profile skeletal asset; rights require review",16);
            message="Sent skeletal clips to Sprite Baker; select clips and pixel style there.";
        }
        if(characterSave_) {
            characterSave_=false;require(runtime.active(),"Load a profile first");
            const auto settings=character::parseSettings(characterJson_);static_cast<void>(settings);
            auto source=Json::parse(runtime.active()->profile().sourceJson);
            require(characterRule_<source.at("rules").size(),"Select a character rule");
            source["rules"][characterRule_]["appearance"]["character"]=Json::parse(characterJson_);
            source["id"]=characterProfileId_;source["name"]="Local character draft";
            require(std::regex_match(characterProfileId_,std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}")),"Choose a simple private draft ID");
            const auto path="generated/characters/visuals/"+characterProfileId_+".json";
            require(!std::filesystem::exists(root_/path),"Choose a new draft ID; existing drafts are preserved");
            analysis::writeLocalJson(root_,path,source.dump(2));
            static_cast<void>(runtime.manager().prepare(characterProfileId_));
            require(activate(characterProfileId_),"Character draft failed activation; previous profile retained");
            message="Saved, validated and activated private character draft. Release packages exclude it.";
        }
        if (saveRequested_) {
            saveRequested_ = false;
            project.rules.author = author_;
            analysis::writeLocalJson(root_, projectPath_, serializeProject(project));
            message = "Saved ROM-scoped reconstruction project and authored corrections.";
        }
        if (loadRequested_) {
            loadRequested_ = false;
            auto loaded =
                parseProject(analysis::readLocalJson(std::filesystem::path(importPath_)), project.context, root_);
            cancel();
            project = std::move(loaded);
            previewEngine_.clear();
            message = "Loaded matching reconstruction project.";
        }
        if (savePack_) {
            savePack_ = false;
            project.rules.author = author_;
            const auto source = serializeRulePack(project.rules);
            parseRulePack(source);
            analysis::writeLocalJson(root_, packPath_, source);
            message = "Saved portable, versioned environment rule pack.";
        }
        if (loadPack_) {
            loadPack_ = false;
            project.rules = parseRulePack(analysis::readLocalJson(std::filesystem::path(importPath_), 1024 * 1024));
            previewEngine_.clear();
            message = "Loaded portable rule pack; review target-game tile meanings before activation.";
        }
        if (exportBaked_) {
            exportBaked_ = false;
            require(baked_.has_value(), "Bake and inspect an atlas first");
            exportSprites(root_, bakeStem_, *baked_);
            AssetMetadata metadata;
            const auto bakeMetadata = Json::parse(baked_->metadataJson);
            const auto bakedActor = baked_->atlas.actors.begin()->first;
            metadata.id = bakedActor;
            metadata.kind = AssetKind::atlas;
            metadata.file = bakeStem_ + ".json";
            metadata.actor = bakedActor;
            metadata.author = bakeMetadata.at("author");
            metadata.license = bakeMetadata.at("license");
            metadata.source = bakeMetadata.at("source");
            metadata.tags = {"robot", "player", "enemy"};
            metadata.directions = unsigned(baked_->atlas.actors.at(bakedActor).clips.begin()->second.directions.size());
            metadata.dimensions = {baked_->atlas.actors.at(bakedActor).size.x,
                                   baked_->atlas.actors.at(bakedActor).size.y, 0};
            for (const auto &[clip, definition] : baked_->atlas.actors.at(bakedActor).clips) {
                static_cast<void>(definition);
                metadata.animations.push_back(clip);
            }
            AssetLibrary updated;
            for (const auto &a : project.library.assets())
                if (a.id != metadata.id)
                    updated.add(a, root_);
            updated.add(metadata, root_);
            project.library = std::move(updated);
            message = "Exported native RGBA/atlas metadata and transparent TGA. Redistribution remains subject to "
                      "source-asset rights.";
        }
        if (exportRequested_) {
            exportRequested_ = false;
            require(runtime.active() && frame, "A decoded current game and profile are required for runtime export");
            auto base = baseVisual_.empty() ? runtime.manager().prepare(runtime.active()->profile().id)
                                            : runtime.manager().prepare(baseVisual_);
            require(base->game == runtime.active()->profile().game && base->system == project.context.console,
                    "Base visual profile belongs to a different running game");
            const auto pack = serializeRulePack(project.rules);
            parseRulePack(pack);
            const auto reference = project.rules.rules.empty()
                                       ? std::string{}
                                       : "assets/reconstruction/" + profileId_ + "-" +
                                             std::to_string(analysis::contentDigest(std::as_bytes(std::span(pack)))) +
                                             ".rules.json";
            if (!reference.empty())
                analysis::writeLocalJson(root_, reference, pack);
            auto generated = generateProfile(base->sourceJson, profileId_, results_.sources, project.library,
                                             project.review, reference);
            unresolved_ = generated.unresolved;
            const auto games = runtime.manager().discover();
            const auto game =
                std::ranges::find_if(games, [&](const auto &e) { return e.type == "game" && e.id == base->game; });
            require(game != games.end(), "Base game profile unavailable");
            auto gameJson = Json::parse(analysis::readLocalJson(game->path));
            gameJson["defaultVisual"] = profileId_;
            analysis::AuthoringBundle bundle{gameJson.dump(2), generated.json, base->game};
            analysis::exportProfile(root_, bundle);
            if (activateExport_)
                require(activate(profileId_),
                        "Profile exported but live activation was rejected; previous scene retained");
            message = "Validated and exported " + profileId_ + "; accepted mappings only, " +
                      std::to_string(unresolved_.size()) + " unresolved sources.";
        }
    } catch (const std::exception &e) {
        message = e.what();
    }
    return dirty;
}
void ReconstructionWorkspace::preview(RenderScene &scene, const FrameState &frame, const ProfilePresentation *active) {
    if(characterViewer_&&active&&active->profile().assets.contains(characterRig_)) {
        const auto &asset=*active->profile().assets.at(characterRig_);
        if(asset.skeleton&&active->handles().contains(characterRig_))try {
            const auto &rig=*asset.skeleton;const auto clip=std::ranges::find(rig.clips,characterClip_,&character::Clip::name);
            if(clip!=rig.clips.end()) {
                auto pose=character::sample(rig,*clip,characterTime_+frame.simulationSeconds*characterRate_,true);
                character::constrainRoot(rig,pose,{characterRootLimit_,true});
                if(!characterJson_.empty()) {
                    const auto settings=character::parseSettings(characterJson_);
                    if(!settings.retargetSource.empty()&&active->profile().assets.contains(settings.retargetSource)&&active->profile().assets.at(settings.retargetSource)->skeleton) {
                        const auto &source=*active->profile().assets.at(settings.retargetSource)->skeleton;
                        const auto sourceClip=std::ranges::find(source.clips,characterClip_,&character::Clip::name);
                        if(sourceClip!=source.clips.end())pose=character::retarget(source,character::sample(source,*sourceClip,characterTime_+frame.simulationSeconds*characterRate_,true),rig,settings.retarget);
                        character::constrainRoot(rig,pose,settings.root);
                    }
                }
                auto palette=std::make_shared<const std::vector<Matrix>>(character::skinPalette(rig,pose));
                scene.meshes.clear();scene.sprites.clear();scene.backgrounds.clear();scene.sourceView.reset();
                scene.camera={{2,1.5F,4},{0,.8F,0},Projection::perspective,.7F};
                for(unsigned i=0;i<rig.primitives.size();++i) {
                    scene.meshes.push_back({Primitive::box,{},rig.primitives[i].material,{},active->handles().at(characterRig_).primitives.at(i)});
                    scene.meshes.back().skin=palette;
                }
                if(characterBones_)for(const auto &g:character::globals(rig,pose))
                    scene.meshes.push_back({Primitive::box,{{g[12],g[13],g[14]},{},{.045F,.045F,.045F}},{{1,.1F,.1F},0,1},{}});
                if(!characterJson_.empty()) {
                    const auto settings=character::parseSettings(characterJson_);
                    for(const auto &a:settings.attachments)if(active->handles().contains(a.asset)) {
                        auto local=character::attachmentTransform(rig,pose,a.anchor,characterClip_);
                        if(local&&active->handles().at(a.asset).mesh) {
                            scene.meshes.push_back({Primitive::box,{},{{.7F,.7F,.8F}},{},active->handles().at(a.asset).mesh});scene.meshes.back().local=*local;
                        }
                    }
                }
            }
        }catch(const std::exception &e){message=e.what();}
        return;
    }
    if (!previewEnabled)
        return;
    using namespace reconstruction;
    if (frame.graphics && !project.rules.rules.empty()) {
        Observation observation;
        observation.context = project.context;
        observation.frame = frame.number;
        observation.scene = frame.sceneId.value_or("");
        observation.maps = frame.graphics->tilemaps;
        observation.camera = frame.camera;
        try {
            const auto &result = previewEngine_.update(observation, project.rules);
            if (!result.modules.empty()) {
                std::erase_if(scene.meshes, [](const auto &m) { return !m.source; });
                for (const auto &module : result.modules) {
                    MeshId mesh{};
                    if (!module.asset.empty()) {
                        if (!active)
                            continue;
                        const auto handle = active->handles().find(module.asset);
                        if (handle == active->handles().end())
                            continue;
                        mesh = handle->second.mesh;
                    }
                    scene.meshes.push_back(
                        {module.primitive, module.transform, module.material, {}, mesh, {}, module.repeat});
                }
            }
        } catch (const std::exception &e) {
            message = e.what();
        }
    }
    if (baked_ && bakeTexture_ && targetObject_ < frame.objects.size()) {
        const auto &object = frame.objects[targetObject_];
        if (!object.id)
            return;
        const auto &definition = baked_->atlas.actors.begin()->second;
        animator_.advance(frame, scene.camera, [&](const auto &o) {
            return SpriteSelection{o.id == object.id ? &definition : nullptr, {}, 0, 1};
        });
        std::erase_if(scene.meshes, [&](const auto &m) { return m.source == object.id; });
        std::erase_if(scene.sprites, [&](const auto &s) { return s.source == object.id; });
        scene.sprites.push_back(animator_.sample(object, definition, baked_->atlas, bakeTexture_, scene.camera,
                                                 frame.simulationSeconds, {&definition, {}, 0, 1}));
    }
}
void ReconstructionWorkspace::draw(ProfileRuntime &runtime, const FrameState *frame, TextureId original, unsigned width,
                                   unsigned height) {
    using namespace reconstruction;
    if (!visible)
        return;
    const float uiScale = authoringUiScale();
    ImGui::SetNextWindowPos({16*uiScale, 16*uiScale}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({std::min(960 * uiScale, ImGui::GetIO().DisplaySize.x * .92F),
                              std::min(680 * uiScale, ImGui::GetIO().DisplaySize.y * .9F)}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(.98F);
    if (!ImGui::Begin("Reconstruction and asset authoring", &visible)) {
        ImGui::End();
        return;
    }
    ImGui::SetWindowFontScale(authoringUiFontScale());
    ImGui::TextWrapped("%s / %s / ROM %s", project.context.backend.c_str(), project.context.console.c_str(),
                       project.context.romHash.c_str());
    ImGui::TextWrapped("%s", message.c_str());
    ImGui::ProgressBar(progress_);
    if (ImGui::Button("Cancel background work")) {
        cancel();
        message = "Cancelled owned-snapshot job; accepted mappings retained.";
    }
    ImGui::SameLine();
    ImGui::Checkbox("Preview accepted presentation only", &previewEnabled);
    ImGui::TextDisabled(
        "Scores are support values, not probabilities. No reconstructed mesh controls gameplay/collision.");
    if (const auto* active=runtime.active(); active && ImGui::CollapsingHeader("Last source / replacement decisions")) {
        ImGui::TextWrapped("Profile %s. Retain keeps source graphics; replace/hide applies only to one decoded "
                           "instance. Semantic confidence comes from the reviewed profile evidence.",
                           active->profile().id.c_str());
        for (const auto& decision : active->replacementDecisions()) {
            const auto source=decision.source?std::to_string(*decision.source):"unavailable";
            ImGui::BulletText("Source %s | %s | rule %s | asset %s",source.c_str(),decision.action.c_str(),
                             decision.rule.empty()?"fallback":decision.rule.c_str(),
                             decision.asset.empty()?"none / builtin":decision.asset.c_str());
            ImGui::TextWrapped("%s",decision.reason.c_str());
        }
    }
    if (ImGui::BeginTabBar("Reconstruction panels")) {
        if (ImGui::BeginTabItem("Source Graphics", nullptr, requestedTab_ == 0 ? ImGuiTabItemFlags_SetSelected : 0)) {
            if (original && width && height)
                ImGui::Image(ImTextureID(renderer_.atlasPreview(original)), {320 * uiScale, 320.F * uiScale * height / width});
            ImGui::Checkbox("Collect bounded observations", &capture_);
            number("History frame budget", budget_.history, 1, 8);
            number("Sprite analysis budget", budget_.sprites, 1, 512);
            number("Candidate group budget", budget_.groups, 1, 512);
            number("Geometry draw budget", budget_.draws, 1, 256);
            number("Tile cell budget", budget_.tiles, 1, 16384);
            ImGui::SameLine();
            if (ImGui::Button("Capture current frame"))
                captureRequested_ = true;
            ImGui::Checkbox("Analyze after new observations", &autoAnalyze_);
            if (ImGui::Button("Analyze immutable snapshots"))
                analyzeRequested_ = true;
            ImGui::Text("%zu / 8 observations | %.2f / 32 MiB retained", history_.size(),
                        double(historyBytes_) / (1024 * 1024));
            if (!history_.empty()) {
                historyFrame_ = std::clamp(historyFrame_, 0, int(history_.size() - 1));
                ImGui::SliderInt("Frame timeline", &historyFrame_, 0, int(history_.size() - 1));
                const auto &o = history_[historyFrame_];
                ImGui::Text("Frame %llu | %zu sprites | %zu tilemaps | %zu geometry draws | camera %s",
                            static_cast<unsigned long long>(o.frame), o.sprites.size(), o.maps.size(),
                            o.geometry ? o.geometry->draws.size() : 0, o.camera ? "decoded" : "unavailable");
                const auto complete = std::ranges::count(o.sprites, SpriteSignatureCoverage::complete,
                                                         &SpriteSample::signatureCoverage);
                const auto partial = std::ranges::count(o.sprites, SpriteSignatureCoverage::firstTile,
                                                        &SpriteSample::signatureCoverage);
                ImGui::TextWrapped("Sprite descriptors: %zu complete / %zu first tile only / %zu address only",
                                   std::size_t(complete), std::size_t(partial), o.sprites.size() - complete - partial);
                ImGui::TextDisabled("Source coverage does not verify object identity.");
                ImGui::Text("%u fully transparent primitives omitted from recognition",o.transparentSprites);
                for (const auto &map : o.maps)
                    ImGui::BulletText("Tilemap %u x %u | cell %.2f %.2f | scroll %.2f %.2f", map.columns, map.rows,
                                      map.cellSize.x, map.cellSize.y, map.scrollOffset.x, map.scrollOffset.y);
                for (const auto &s : o.sprites)
                    ImGui::BulletText("%s: %.1f %.1f / %s / %s", s.source.c_str(), s.bounds.min.x, s.bounds.min.y,
                                      s.graphicsAddress.c_str(), coverageName(s.signatureCoverage));
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Detected Objects", nullptr, requestedTab_ == 1 ? ImGuiTabItemFlags_SetSelected : 0)) {
            ImGui::SliderFloat("Grouping gap pixels", &grouping_.gap, 0, 16);
            ImGui::SliderFloat("Motion coherence error", &grouping_.motionTolerance, 0, 8);
            ImGui::Checkbox("Palette affinity", &grouping_.paletteAffinity);
            if (ImGui::Button("Re-run recognition"))
                analyzeRequested_ = true;
            ImGui::Text("%zu sprite groups / %zu geometry clusters / %zu tracks", results_.groups.size(),
                        results_.clusters.size(), tracker_.tracks().size());
            ImGui::Text("Analysis frame %llu | %.3f ms", static_cast<unsigned long long>(results_.frame),
                        results_.milliseconds);
            for (unsigned i = 0; i < results_.groups.size(); ++i) {
                const auto &g = results_.groups[i];
                bool merge = mergeGroups_.contains(g.key);
                ImGui::PushID(int(i));
                if (ImGui::Checkbox("Merge selection", &merge)) {
                    if (merge)
                        mergeGroups_.insert(g.key);
                    else
                        mergeGroups_.erase(g.key);
                }
                ImGui::PopID();
                ImGui::SameLine();
                if (ImGui::Selectable((g.key + " | " + std::string(statusName(g.evidence.status)) +
                                       (g.ambiguous ? " | AMBIGUOUS" : ""))
                                          .c_str(),
                                      group_ == i))
                    group_ = i;
            }
            text("Author", author_, 128);
            text("Correction evidence", notes_, 1024);
            text("Composition name", groupName_, 64);
            if (group_ < results_.groups.size()) {
                const auto &group = results_.groups[group_];
                for (const auto &reason : group.evidence.reasons)
                    ImGui::BulletText("%s", reason.c_str());
                if (ImGui::Button("Split selected group into primitives")) {
                    try {
                        require(!notes_.empty(), "Enter review evidence");
                        for (const auto &member : group.members)
                            project.review.set({member, "", "group/" + member, "", "", notes_, author_,
                                                Status::accepted, Priority::verifiedUser, true},
                                               true);
                        analyzeRequested_ = true;
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
                if (ImGui::Button("Author selected composition")) {
                    try {
                        require(!notes_.empty(), "Enter review evidence");
                        std::set<std::string> members(group.members.begin(), group.members.end());
                        for (const auto &other : results_.groups)
                            if (mergeGroups_.contains(other.key))
                                members.insert(other.members.begin(), other.members.end());
                        for (const auto &member : members)
                            project.review.set({member, "", "group/" + groupName_, "", "", notes_, author_,
                                                Status::accepted, Priority::verifiedUser, true},
                                               true);
                        analyzeRequested_ = true;
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
                if (ImGui::Button("Reject grouping")) {
                    try {
                        project.review.set({group.key, "", "", "", "", notes_, author_, Status::rejected,
                                            Priority::verifiedUser, false},
                                           true);
                        analyzeRequested_ = true;
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
            }
            for (const auto &c : results_.clusters)
                ImGui::BulletText("%s | space %u | static %d moving %d | score %.2f | %s", c.key.c_str(),
                                  unsigned(c.space), c.staticObserved, c.movingObserved, c.evidence.score,
                                  std::string(statusName(c.evidence.status)).c_str());
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Replacement Suggestions", nullptr,
                                requestedTab_ == 2 ? ImGuiTabItemFlags_SetSelected : 0)) {
            if (runtime.active() && baseVisual_.empty())
                baseVisual_ = runtime.active()->profile().id;
            if (ImGui::BeginCombo("Base visual profile", baseVisual_.c_str())) {
                for (const auto &entry : runtime.manager().discover())
                    if (entry.type == "visual" && entry.error.empty() &&
                        ImGui::Selectable(entry.id.c_str(), entry.id == baseVisual_))
                        baseVisual_ = entry.id;
                ImGui::EndCombo();
            }
            if (ImGui::Button("Index validated profile assets"))
                indexRequested_ = true;
            text("Asset tag filter", assetFilter_, 64);
            text("License filter", licenseFilter_, 128);
            AssetQuery query;
            if (!assetFilter_.empty())
                query.tags = {assetFilter_};
            query.license = licenseFilter_;
            text("Required animation", animationFilter_, 64);
            text("Presentation mode", modeFilter_, 64);
            ImGui::Combo("Asset kind", &kindFilter_,
                         "All\0Sprite\0Atlas\0Mesh\0Animated mesh\0Texture\0Material\0Environment\0Particle\0");
            if (kindFilter_ > 0)
                query.kind = AssetKind(kindFilter_ - 1);
            number("Minimum directions", directionFilter_, 0, 16);
            query.directions = directionFilter_;
            if (!animationFilter_.empty())
                query.animations = {animationFilter_};
            query.mode = modeFilter_;
            const auto filtered = project.library.search(query);
            ImGui::Text("%zu library assets / %zu filtered", project.library.assets().size(),
                        project.library.search(query).size());
            if (ImGui::BeginCombo("Source candidate",
                                  source_ < results_.sources.size() ? results_.sources[source_].key.c_str() : "none")) {
                for (unsigned i = 0; i < results_.sources.size(); ++i)
                    if (ImGui::Selectable(results_.sources[i].key.c_str(), source_ == i))
                        source_ = i;
                ImGui::EndCombo();
            }
            if (source_ < results_.sources.size()) {
                const auto &source = results_.sources[source_];
                for (unsigned i = 0; i < results_.suggestions.size(); ++i) {
                    const auto &suggestion = results_.suggestions[i];
                    if (suggestion.source != source.key ||
                        std::ranges::none_of(filtered, [&](const auto *a) { return a->id == suggestion.asset; }))
                        continue;
                    if (ImGui::Selectable((suggestion.asset + " | " + std::to_string(suggestion.evidence.score) +
                                           (suggestion.ambiguous ? " | alternative tie" : ""))
                                              .c_str(),
                                          suggestion_ == i))
                        suggestion_ = i;
                }
                if (suggestion_ < results_.suggestions.size()) {
                    const auto &s = results_.suggestions[suggestion_];
                    for (const auto &why : s.evidence.reasons)
                        ImGui::BulletText("%s", why.c_str());
                    for (const auto &missing : s.missing)
                        ImGui::TextWrapped("Missing: %s", missing.c_str());
                }
                if (suggestion_ < results_.suggestions.size()) {
                    const auto asset = std::ranges::find(project.library.assets(),
                                                         results_.suggestions[suggestion_].asset, &AssetMetadata::id);
                    if (asset != project.library.assets().end() &&
                        (asset->kind == AssetKind::sprite || asset->kind == AssetKind::atlas)) {
                        const auto choose = [&](const char *label, std::string &value) {
                            if (ImGui::BeginCombo(label, value.empty() ? "Keep decoded/default" : value.c_str())) {
                                if (ImGui::Selectable("Keep decoded/default", value.empty()))
                                    value.clear();
                                for (const auto &c : asset->animations)
                                    if (ImGui::Selectable(c.c_str(), value == c))
                                        value = c;
                                ImGui::EndCombo();
                            }
                        };
                        choose("Accepted clip override", clip_);
                        choose("Missing-state fallback", fallbackClip_);
                        ImGui::SliderFloat("Animation timing multiplier", &animationRate_, .1F, 8);
                        number("Reviewed directions (0=asset)", reviewDirections_, 0, asset->directions);
                    }
                }
                text("Review author", author_, 128);
                text("Acceptance/rejection evidence", notes_, 1024);
                if (ImGui::Button("Accept suggestion")) {
                    try {
                        reviewSelected(Status::accepted);
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Accept and lock mapping")) {
                    try {
                        reviewSelected(Status::accepted, true);
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
                if (ImGui::Button("Reject suggestion")) {
                    try {
                        reviewSelected(Status::rejected);
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Restore previous mapping"))
                    project.review.restore(source.key);
                if (!source.key.starts_with("object/"))
                    ImGui::TextWrapped(
                        "This is an unbound graphics candidate. Runtime export requires an explicit decoded object "
                        "selector; select an object/ entry or verify/link identity first.");
            }
            if (frame && !frame->objects.empty()) {
                number("Preview decoded object index", targetObject_, 0, unsigned(frame->objects.size() - 1));
                const auto &o = frame->objects[targetObject_];
                if (source_ < results_.sources.size() && o.id &&
                    ImGui::Button("Bind candidate evidence to selected decoded object")) {
                    auto linked = objectSource(o, results_.observation);
                    linked.evidence = results_.sources[source_].evidence;
                    linked.evidence.reasons.push_back("Explicit user binding to decoded object " +
                                                      std::to_string(*o.id));
                    linked.evidence.author = author_;
                    linked.evidence.notes = notes_;
                    try {
                        project.review.set({"binding/" + linked.key, "", results_.sources[source_].key.substr(0, 64),
                                            "", "explicit-source-binding", notes_, author_, Status::accepted,
                                            Priority::verifiedUser, true},
                                           true);
                    } catch (const std::exception &e) {
                        message = e.what();
                        ImGui::EndTabItem();
                        ImGui::EndTabBar();
                        ImGui::End();
                        return;
                    }
                    const auto existing = std::ranges::find(results_.sources, linked.key, &MatchSource::key);
                    const auto matches = matchAssets(linked, project.library);
                    if (existing == results_.sources.end()) {
                        source_ = unsigned(results_.sources.size());
                        results_.sources.push_back(linked);
                    } else {
                        source_ = unsigned(existing - results_.sources.begin());
                        *existing = linked;
                    }
                    std::erase_if(results_.suggestions, [&](const auto &s) { return s.source == linked.key; });
                    results_.suggestions.insert(results_.suggestions.end(), matches.begin(), matches.end());
                    analyzeRequested_ = false;
                    message = "Bound source evidence. Re-run matching to compare compatible assets, then review the "
                              "object mapping.";
                }
            }
            unsigned animationIndex{};
            for (const auto &animation : results_.animations) {
                ImGui::PushID(int(animationIndex++));
                const auto key = "animation/object/" + animation.source + "/" + animation.clip;
                const auto *decision = project.review.find(key);
                if (ImGui::Selectable(
                        ("Object " + animation.source + " -> " + animation.clip +
                         (decision && decision->status == Status::rejected ? " | rejected" : " | suggested"))
                            .c_str())) {
                    const auto source =
                        std::ranges::find(results_.sources, "object/" + animation.source, &MatchSource::key);
                    if (source != results_.sources.end())
                        source_ = unsigned(source - results_.sources.begin());
                    clip_ = animation.clip;
                    if (!animation.evidence.dependencies.empty())
                        for (unsigned i = 0; i < results_.suggestions.size(); ++i)
                            if (results_.suggestions[i].source == "object/" + animation.source &&
                                results_.suggestions[i].asset == animation.evidence.dependencies[0])
                                suggestion_ = i;
                    message = "Selected available animation candidate. Use Accept suggestion to persist this mapping "
                              "and timing.";
                }
                if (ImGui::SmallButton("Reject animation candidate")) {
                    try {
                        project.review.set({key, "", "", animation.clip, "", notes_, author_, Status::rejected,
                                            Priority::verifiedUser, true},
                                           true);
                    } catch (const std::exception &e) {
                        message = e.what();
                    }
                }
                ImGui::PopID();
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Scene Reconstruction", nullptr,
                                requestedTab_ == 3 ? ImGuiTabItemFlags_SetSelected : 0)) {
            text("Rule pack ID", project.rules.id, 64);
            text("Rule author", project.rules.author, 128);
            text("Rule license", project.rules.license, 128);
            number("Deterministic seed", project.rules.seed, 0, 1000000);
            for (unsigned i = 0; i < results_.tiles.size(); ++i) {
                const auto &t = results_.tiles[i];
                if (ImGui::Selectable(("Layer " + std::to_string(t.layer) + " tile " + std::to_string(t.tile) + " -> " +
                                       std::string(categoryName(t.category)) + " | suggested " +
                                       std::to_string(t.evidence.score))
                                          .c_str(),
                                      tile_ == i))
                    tile_ = i;
            }
            if (tile_ < results_.tiles.size() && ImGui::Button("Create editable rule from selected tile suggestion")) {
                const auto &t = results_.tiles[tile_];
                EnvironmentRule rule;
                rule.id = "tile-" + std::to_string(t.layer) + "-" + std::to_string(t.tile);
                rule.tiles = {t.tile};
                rule.layer = t.layer;
                rule.category = t.category;
                rule.evidence = t.evidence;
                if (std::ranges::none_of(project.rules.rules, [&](const auto &r) { return r.id == rule.id; }))
                    project.rules.rules.push_back(std::move(rule));
                else
                    message = "Rule already exists; edit its selectors below.";
            }
            for (unsigned i = 0; i < project.rules.rules.size(); ++i) {
                ImGui::PushID(int(i));
                auto &r = project.rules.rules[i];
                if (ImGui::TreeNode(r.id.c_str())) {
                    text("Rule ID", r.id, 64);
                    int layer = r.layer ? int(*r.layer) : -1;
                    if (ImGui::InputInt("Layer (-1=all)", &layer))
                        r.layer = layer < 0 ? std::nullopt : std::optional<unsigned>(std::min(layer, 15));
                    for (unsigned ti = 0; ti < r.tiles.size(); ++ti) {
                        ImGui::PushID(int(ti));
                        number("Tile selector", r.tiles[ti], 0, 65535);
                        ImGui::PopID();
                    }
                    if (r.tiles.size() < 256 && ImGui::Button("Add tile selector"))
                        r.tiles.push_back(0);
                    ImGui::SameLine();
                    if (r.tiles.size() > 1 && ImGui::Button("Remove tile selector"))
                        r.tiles.pop_back();
                    int category = int(r.category);
                    if (ImGui::Combo("Category", &category,
                                     "Ground\0Wall\0Platform\0Ceiling\0Background\0Foreground\0Water\0Door\0Ladder\0Haz"
                                     "ard\0Decoration\0Unknown\0Verified slope\0"))
                        r.category = TileCategory(category);
                    ImGui::DragFloat("Authored depth", &r.depth, .05F, .01F, 128);
                    ImGui::DragFloat("Layer Z", &r.z, .05F, -100, 100);
                    ImGui::DragFloat("Platform thickness", &r.thickness, .025F, .01F, 16);
                    ImGui::DragFloat("Verified slope rise", &r.slopeRise, .025F, 0, 16);
                    ImGui::ColorEdit3("Material color", &r.color.x);
                    number("UV repeats", r.uvRepeat, 1, 256);
                    text("Module asset ID", r.module, 128);
                    text("Edge module", r.edgeModule, 128);
                    text("Corner module", r.cornerModule, 128);
                    ImGui::Checkbox("Merge connected rectangles", &r.merge);
                    ImGui::Checkbox("Require verified collision", &r.requireCollision);
                    text("Rule evidence", r.evidence.notes, 1024);
                    text("Rule reviewer", r.evidence.author, 128);
                    bool reviewed = accepted(r.evidence.status);
                    if (ImGui::Checkbox("Accept authored visual classification", &reviewed))
                        r.evidence.status = reviewed ? Status::accepted : Status::suggested;
                    text("Collision/contact evidence reference", collisionReference_, 512);
                    if (ImGui::Button("Verify collision evidence for this rule")) {
                        if (!collisionReference_.empty() && !r.evidence.author.empty() && !r.evidence.notes.empty()) {
                            r.evidence.memory = {collisionReference_};
                            r.evidence.status = Status::verified;
                        } else
                            message = "Enter contact/memory reference, reviewer and concrete evidence first.";
                    }
                    ImGui::TextWrapped("Visual appearance does not verify collision. Slopes/collision-required rules "
                                       "need explicit validated memory/contact evidence.");
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            if (!project.rules.rules.empty() && ImGui::Button("Remove last rule"))
                project.rules.rules.pop_back();
            const auto &preview = previewEngine_.result();
            ImGui::Text("Preview %zu modules | rebuilt %u reused %u | %.3f ms", preview.modules.size(), preview.rebuilt,
                        preview.reused, preview.milliseconds);
            for (const auto &issue : preview.issues)
                ImGui::TextWrapped("%s", issue.c_str());
            text("Rule-pack relative JSON", packPath_, 240);
            if (ImGui::Button("Save reusable rule pack"))
                savePack_ = true;
            text("Import rule-pack path", importPath_, 1024);
            if (ImGui::Button("Load reusable rule pack"))
                loadPack_ = true;
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Sprite Baker", nullptr, requestedTab_ == 4 ? ImGuiTabItemFlags_SetSelected : 0)) {
            ImGui::TextWrapped(
                "Static meshes and explicitly supplied mesh-pose clips are supported. Skeletal glTF animation is "
                "unavailable. Use assets you are authorized to process; exported sprites retain source attribution.");
            if (ImGui::Button("Use original MIT robot model"))
                model = originalRobotModel();
            if (runtime.active() && ImGui::BeginCombo("Import validated mesh asset", "Choose static model")) {
                for (const auto &[id, asset] : runtime.active()->profile().assets)
                    if (asset->kind == "mesh" && ImGui::Selectable(id.c_str()))
                        model =
                            staticModel(id, asset->mesh, asset->meshMaterial.value_or(Material{{1, 1, 1}}), author_,
                                        "User-specified - verify rights", runtime.active()->profile().path.string());
                ImGui::EndCombo();
            }
            text("Skeletal glTF/GLB or mesh-pose JSON path", modelPath_, 1024);
            if (ImGui::Button("Load authorized model clips"))
                importModel_ = true;
            text("Model author", model.author, 128);
            text("Model license", model.license, 128);
            int directions = bakeSettings.directions == 4 ? 0 : bakeSettings.directions == 8 ? 1 : 2;
            if (ImGui::Combo("Directions", &directions,
                             "4\0"
                             "8\0"
                             "16\0")) {
                constexpr unsigned count[]{4, 8, 16};
                bakeSettings.directions = count[directions];
            }
            number("Resolution per frame", bakeSettings.resolution, 8, 256);
            number("Samples per clip", bakeSettings.frames, 1, 64);
            ImGui::InputDouble("Skeletal samples per second (0 = count)",&bakeSettings.sampleFps,.5,1,"%.2f");
            ImGui::InputDouble("Skeletal range start seconds",&bakeSettings.startSeconds,.05,.1,"%.3f");
            ImGui::InputDouble("Skeletal range end (0 = clip end)",&bakeSettings.endSeconds,.05,.1,"%.3f");
            ImGui::Checkbox("Sample skeletal keyframe times",&bakeSettings.keyframeAligned);
            number("Transparent padding pixels",bakeSettings.padding,0,8);
            number("Clip duration ms", bakeSettings.durationMs, 1, 60000);
            ImGui::SliderFloat("Camera elevation", &bakeSettings.elevation, -.8F, .8F);
            ImGui::SliderAngle("Starting view angle",&bakeSettings.startAngle,-180,180);
            number("Shading bands (0 = smooth)",bakeSettings.shadingBands,0,32);
            if(ImGui::Button("8-bit style"))bakeSettings.pixels=pixelPreset("8bit");ImGui::SameLine();
            if(ImGui::Button("16-bit style"))bakeSettings.pixels=pixelPreset("16bit");ImGui::SameLine();
            if(ImGui::Button("32-bit style"))bakeSettings.pixels=pixelPreset("32bit");ImGui::SameLine();
            if(ImGui::Button("HD style"))bakeSettings.pixels=pixelPreset("hd");
            ImGui::Checkbox("One-pixel silhouette outline",&bakeSettings.pixels.outline);
            ImGui::SliderFloat("Framing margin", &bakeSettings.margin, .02F, .8F);
            ImGui::SliderFloat("Baking ambient light", &bakeSettings.ambient, 0, 1);
            ImGui::DragFloat3("Baking light direction", &bakeSettings.light.x, .05F, -8, 8);
            number("Quantization levels", bakeSettings.pixels.levels, 2, 256);
            number("Nearest upscale", bakeSettings.pixels.upscale, 1, 8);
            number("Alpha threshold", bakeSettings.pixels.alphaThreshold, 0, 255);
            ImGui::Checkbox("Ordered dithering", &bakeSettings.pixels.dither);
            ImGui::Checkbox("Clean isolated edge pixels", &bakeSettings.pixels.cleanEdges);
            if (bakeSettings.pixels.palette.size() < 256 && ImGui::Button("Add target palette color"))
                bakeSettings.pixels.palette.push_back({255, 255, 255});
            ImGui::SameLine();
            if (!bakeSettings.pixels.palette.empty() && ImGui::Button("Remove palette color"))
                bakeSettings.pixels.palette.pop_back();
            for (unsigned i = 0; i < bakeSettings.pixels.palette.size(); ++i) {
                ImGui::PushID(int(i));
                auto &c = bakeSettings.pixels.palette[i];
                float color[]{c[0] / 255.F, c[1] / 255.F, c[2] / 255.F};
                if (ImGui::ColorEdit3("Target palette", color))
                    for (unsigned k = 0; k < 3; ++k)
                        c[k] = std::uint8_t(std::clamp(color[k], 0.F, 1.F) * 255);
                ImGui::PopID();
            }
            ImGui::Checkbox("Bake all available source clips", &allClips_);
            ImGui::TextUnformatted("Available source clips:");
            for (auto &clip : model.clips) {
                bool selected =
                    allClips_ || std::ranges::find(bakeSettings.clips, clip.name) != bakeSettings.clips.end();
                ImGui::BeginDisabled(allClips_);
                if (ImGui::Checkbox(clip.name.c_str(), &selected)) {
                    if (selected)
                        bakeSettings.clips.push_back(clip.name);
                    else
                        std::erase(bakeSettings.clips, clip.name);
                }
                ImGui::EndDisabled();
                ImGui::SameLine();ImGui::PushID(clip.name.c_str());ImGui::Checkbox("Loop clip",&clip.loop);ImGui::PopID();
            }
            if (ImGui::Button("Bake authorized model to directional frames"))
                bakeRequested_ = true;
            if (baked_ && bakeTexture_) {
                ImGui::Image(ImTextureID(renderer_.atlasPreview(bakeTexture_)),
                             {400, 400.F * baked_->image.height / baked_->image.width});
                ImGui::Text("%u x %u | %zu frames | %.2f ms", baked_->image.width, baked_->image.height,
                            baked_->atlas.frames.size(), baked_->milliseconds);
                text("Relative output stem", bakeStem_, 240);
                if (ImGui::Button("Export PNG, RGBA, native atlas, metadata and TGA"))
                    exportBaked_ = true;
            }
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Profile Export", nullptr, requestedTab_ == 5 ? ImGuiTabItemFlags_SetSelected : 0)) {
            text("Export visual profile ID", profileId_, 56);
            text("Base visual ID", baseVisual_, 64);
            ImGui::Checkbox("Activate after validated export", &activateExport_);
            ImGui::TextWrapped(
                "Only explicitly accepted, runtime-bound mappings are exported. Rejected and locked decisions survive "
                "re-analysis. Full native video remains available for unresolved graphics.");
            for (const auto &[key, entry] : project.review.entries())
                ImGui::BulletText("%s -> %s | %s%s", key.c_str(), entry.asset.c_str(),
                                  std::string(statusName(entry.status)).c_str(), entry.locked ? " | locked" : "");
            if (ImGui::Button("Validate, export and reload profile"))
                exportRequested_ = true;
            for (const auto &issue : unresolved_)
                ImGui::TextWrapped("Unresolved: %s", issue.c_str());
            text("Workspace relative JSON", projectPath_, 240);
            if (ImGui::Button("Save ROM-scoped workspace"))
                saveRequested_ = true;
            text("Load workspace path", importPath_, 1024);
            if (ImGui::Button("Load matching workspace"))
                loadRequested_ = true;
            ImGui::Text("Signature database: %zu records | no source ROM/image payload exported in project",
                        project.signatures.records().size());
            ImGui::EndTabItem();
        }
        if(ImGui::BeginTabItem("Character",nullptr,requestedTab_==6?ImGuiTabItemFlags_SetSelected:0)) {
            ImGui::TextWrapped("Character viewer and profile editor. Playback, retargeting and attachments affect presentation only.");
            if(auto *p=runtime.active()) {
                if(ImGui::BeginCombo("Loaded skeletal rig",characterRig_.c_str())) {
                    for(const auto &[name,asset]:p->profile().assets)if(asset->skeleton&&ImGui::Selectable(name.c_str(),name==characterRig_))characterRig_=name;
                    ImGui::EndCombo();
                }
                if(p->profile().assets.contains(characterRig_)&&p->profile().assets.at(characterRig_)->skeleton) {
                    const auto &rig=*p->profile().assets.at(characterRig_)->skeleton;
                    if(ImGui::BeginCombo("Preview clip",characterClip_.c_str())) {
                        for(const auto &c:rig.clips)if(ImGui::Selectable(c.name.c_str(),c.name==characterClip_))characterClip_=c.name;ImGui::EndCombo();
                    }
                    ImGui::Checkbox("Show character viewer",&characterViewer_);ImGui::Checkbox("Show joint markers",&characterBones_);
                    ImGui::SliderFloat("Preview playback rate",&characterRate_,0,4);ImGui::SliderFloat("Preview offset seconds",&characterTime_,0,10);
                    ImGui::SliderFloat("Preview local root offset limit",&characterRootLimit_,0,2);
                    if(ImGui::Button("Send skeletal clips to Sprite Baker"))characterBake_=true;
                    if(ImGui::TreeNode("Skeleton hierarchy")) {
                        for(unsigned i=0;i<rig.nodes.size();++i)ImGui::Text("%u: %s | parent %d",i,rig.nodes[i].name.c_str(),rig.nodes[i].parent);ImGui::TreePop();
                    }
                }
                for(const auto &[id,track]:p->characters().tracks) {
                    const auto &d=track.playback.diagnostics();ImGui::Text("Object %llu: %s -> %s | phase %.3f blend %.3f rate %.2f",static_cast<unsigned long long>(id),d.previous.c_str(),d.current.c_str(),d.phase,d.blendWeight,d.rate);
                    ImGui::TextWrapped("%s | %s | removed root %.3f %.3f %.3f",track.confidence.c_str(),d.reason.c_str(),d.removedRoot.x,d.removedRoot.y,d.removedRoot.z);
                    ImGui::TextUnformatted(d.observedPhase?"Current clip uses observed source phase":"Current clip uses local snapshot-clock phase");
                }
                const auto document=Json::parse(p->profile().sourceJson);
                if(ImGui::BeginCombo("Character mapping rule",std::to_string(characterRule_).c_str())) {
                    for(unsigned i=0;i<document.at("rules").size();++i)if(document["rules"][i]["appearance"].contains("character")) {
                        const auto label=document["rules"][i]["id"].get<std::string>();if(ImGui::Selectable(label.c_str(),i==characterRule_)){characterRule_=i;characterJson_=document["rules"][i]["appearance"]["character"].dump(2);}
                    }ImGui::EndCombo();
                }
                ImGui::TextWrapped("Edit clip mappings (rate/fade/priority/loop), root policy, retarget joint maps/aliases/orientation/scale and named-joint attachment offsets/states/events below.");
                std::array<char,32768> buffer{};std::snprintf(buffer.data(),buffer.size(),"%s",characterJson_.c_str());
                if(ImGui::InputTextMultiline("Character settings",buffer.data(),buffer.size(),{-1,240}))characterJson_=buffer.data();
                if(ImGui::Button("Validate character settings"))try{static_cast<void>(character::parseSettings(characterJson_));message="Character fields valid; saving also validates asset/clip/joint references.";}catch(const std::exception &e){message=e.what();}
                text("Private draft ID",characterProfileId_,64);
                if(ImGui::Button("Save, validate and activate private character draft"))characterSave_=true;
            }
            ImGui::EndTabItem();
        }
        requestedTab_.reset();
        ImGui::EndTabBar();
    }
    ImGui::End();
}
} // namespace mrr
