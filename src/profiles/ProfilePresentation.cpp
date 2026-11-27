#include <ModernRetro3dRenderer/ProfilePresentation.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

namespace mrr {
namespace {
Vec3 scaled(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }

Transform adjusted(Transform pose, const Transform& adjustment) {
    pose.position = pose.position + adjustment.position;
    pose.rotation = pose.rotation + adjustment.rotation;
    pose.scale = scaled(pose.scale, adjustment.scale);
    return pose;
}

bool keepsOriginal(const Resolution& decision) {
    if (decision.appearance) {
        return decision.appearance->visible &&
            (decision.appearance->kind == AppearanceKind::original || decision.appearance->kind == AppearanceKind::material);
    }
    // A rejected asset prevents activation. An unmatched source has no promised replacement.
    return decision.fallback == Fallback::original || decision.fallback == Fallback::reject;
}
} // namespace

ProfilePresentation::ProfilePresentation(std::shared_ptr<const PreparedProfile> profile, ProfileHandles handles,
                                         const SpriteAtlas* genericAtlas, TextureId genericTexture)
    : profile_(std::move(profile)), handles_(std::move(handles)), genericAtlas_(genericAtlas), genericTexture_(genericTexture) {
    art_.activate(profile_->artDirection);
    if(profile_->ui){auto resources=std::make_shared<UIResources>();
        for(const auto& [id,asset]:profile_->assets){auto handle=handles_.find(id);if(handle==handles_.end()||!handle->second.texture)continue;
            std::shared_ptr<const SpriteAtlas> atlas;if(asset->atlas)atlas=std::shared_ptr<const SpriteAtlas>(asset,&*asset->atlas);
            resources->textures.emplace(id,UITextureSource{handle->second.texture,asset->image.width,asset->image.height,atlas});
            if(atlas&&atlas->font)resources->fonts.push_back({id,atlas,handle->second.texture});}
        interfaceResources_=std::move(resources);
    }
}

bool ProfilePresentation::ready(const Appearance& look) const {
    if (!look.asset.empty() && !handles_.contains(look.asset)) { return false; }
    if (!look.material.empty()) {
        const auto& texture = profile_->materials.at(look.material).texture;
        if (!texture.empty() && !handles_.contains(texture)) { return false; }
    }
    return true;
}

Resolution ProfilePresentation::inspect(const SourceKeys& keys) const {
    auto result = profile_->resolve(keys, true);
    if (result.appearance && !ready(*result.appearance)) {
        result.trace.emplace_back("Selected asset unavailable. Fallback: " + std::string(fallbackName(result.fallback)));
        result.appearance = nullptr;
    }
    if (result.appearance) {
        const auto& appearance = *result.appearance;
        result.trace.emplace_back("Appearance: " +
            std::string(std::array{"original", "sprite", "mesh", "material", "hide"}[static_cast<unsigned>(appearance.kind)]) +
            (appearance.asset.empty() ? "" : " / " + appearance.asset) +
            (appearance.variant.empty() ? "" : " / " + appearance.variant));
    }
    return result;
}

const EffectProfile& ProfilePresentation::effect(GameplayEventType event) const {
    static const EffectProfile defaults;
    const auto match = profile_->effects.find(event);
    return match == profile_->effects.end() ? defaults : match->second;
}

SpriteSelection ProfilePresentation::spriteSelection(const Resolution& decision, const SourceKeys& keys,std::optional<ObjectId> object) const {
    const auto* look = decision.appearance;
    if (!look || look->kind != AppearanceKind::sprite || !look->visible || !ready(*look)) { return {}; }
    const auto& definition = profile_->assets.at(look->asset)->atlas->actors.at(look->actor);
    std::string_view clip = look->fallbackClip;
    if (const auto key = keys.find("animation"); key != keys.end()) {
        const auto alias = look->aliases.find(key->second.value);
        if (alias != look->aliases.end()) { clip = alias->second; }
        else if (const auto named = definition.clips.find(key->second.value); named != definition.clips.end()) { clip = named->first; }
    }
    if(look->character&&object&&characters_->tracks.contains(*object)) {
        const auto &playing=characters_->tracks.at(*object).playback.diagnostics().current;
        if(const auto alias=look->aliases.find(playing);alias!=look->aliases.end())clip=alias->second;
        else if(const auto named=definition.clips.find(playing);named!=definition.clips.end())clip=named->first;
        else clip=look->fallbackClip;
    }
    return {&definition, clip, look->directions, look->animationRate,look->character?look->adjustment.rotation.y:0.F};
}

void ProfilePresentation::advance(const FrameState& frame, const CameraState& camera) {
    if(profile_->artDirection){art::Context c;c.source.frame=frame.sourceFrame.value_or(frame.number);c.source.generation=frame.timelineGeneration;
        c.source.sceneId=frame.sceneId;c.source.camera=camera.eye;c.source.worldAvailable=frame.world.has_value();c.sourceSeconds=frame.simulationSeconds;
        if(frame.player&&frame.player->object)for(const auto &o:frame.objects)if(o.id==*frame.player->object)c.source.player=o.transform.position;
        c.source.positionConfidence=environment::Confidence::verified;art_.advance(c);}
    const auto characterStart=std::chrono::steady_clock::now();
    if((characters_->frame&&frame.number<*characters_->frame)||characters_->scene!=frame.sceneId)
        *characters_=CharacterTimeline{};
    characters_->scene=frame.sceneId;
    characters_->retargetMs=0;characters_->attachmentMs=0;
    const auto characterFrame=frame.sourceFrame.value_or(frame.number);
    constexpr std::array eventNames{"collectiblePickedUp","healthPickedUp","melee","projectileFired","damage","death","switchActivated","gateOpened","checkpointReached","respawned"};
    for(const auto &event:frame.events) {
        if(!event.object||!characters_->ledger.consume(characterFrame,event.id))continue;
        characters_->tracks[*event.object].events[eventNames.at(unsigned(event.type))]=frame.simulationSeconds;
        characters_->tracks[*event.object].eventIds[eventNames.at(unsigned(event.type))]=event.id;
    }
    std::set<ObjectId> live;
    for(const auto &object:frame.objects) {
        if(!object.id||!*object.id||std::ranges::count(frame.objects,object.id,&ObjectState::id)!=1)continue;
        live.insert(*object.id);
        const auto keys=profile_->identify(frame,object);const auto resolution=profile_->resolve(keys);
        if(!resolution.appearance||!resolution.appearance->character)continue;
        const auto &settings=*resolution.appearance->character;
        const auto asset=profile_->assets.find(settings.rig);
        if(asset==profile_->assets.end()||!asset->second->skeleton)continue;
        auto &track=characters_->tracks[*object.id];const auto &rig=*asset->second->skeleton;
        auto sourceAsset=asset->second;
        if(!settings.retargetSource.empty())sourceAsset=profile_->assets.at(settings.retargetSource);
        auto sourceModel=sourceAsset->skeleton;
        const auto *source=sourceModel.get();
        if(track.model!=sourceModel){
            const bool unchanged=track.sourceAsset&&!sourceAsset->dependencies.empty()&&track.sourceAsset->dependencies==sourceAsset->dependencies;
            if(!unchanged)track.playback.reset();track.model=std::move(sourceModel);
        }
        track.sourceAsset=std::move(sourceAsset);
        std::string state=settings.fallback;track.confidence="fallback; local phase";
        const auto observed=keys.find("animation");
        if(observed!=keys.end()&&observed->second.status==SourceStatus::verified&&!observed->second.value.empty()) {
            state=observed->second.value;track.confidence="verified source/profile state";
        } else if(observed!=keys.end()&&observed->second.status==SourceStatus::inferred&&settings.reviewedInference) {
            state=observed->second.value;track.confidence="reviewed graphics/presentation inference";
        } else if(settings.reviewedInference&&object.velocity) {
            if(object.actor&&!object.actor->grounded)state=object.velocity->y>0?"jump":"fall";
            else state=dot(*object.velocity,*object.velocity)>.05F?"walk":"idle";
            track.confidence="reviewed velocity inference; local phase";
        }
        character::PlaybackRequest request;request.clip=settings.fallback;
        if(auto it=settings.states.find(state);it!=settings.states.end())request=it->second;
        else if(std::ranges::any_of(source->clips,[&](auto &c){return c.name==state;}))request.clip=state;
        else track.confidence+="; fallback clip "+settings.fallback+" for unmapped source state "+state;
        request.rate*=resolution.appearance->animationRate;
        request.revision=object.poseRevision;
        if(observed!=keys.end()&&observed->second.status==SourceStatus::verified&&object.actor) {
            std::array<std::string,2> causes;
            if(object.actor->action==ActorAction::attack)causes={"melee","projectileFired"};
            else if(object.actor->action==ActorAction::hurt)causes={"damage",""};
            else if(object.actor->action==ActorAction::death)causes={"death",""};
            for(const auto &cause:causes)if(!cause.empty()&&track.eventIds.contains(cause))
                request.revision^=track.eventIds.at(cause)*0x9e3779b97f4a7c15ULL;
        }
        if(object.animation&&object.animation->observedClock&&observed!=keys.end()&&observed->second.status==SourceStatus::verified) {
            request.observedSeconds=object.animation->seconds;track.confidence+="; source phase observed";
        }
        track.state=state;
        try {
        track.pose=track.playback.update(*source,request,characterFrame,frame.simulationSeconds,settings.root);
        if(source!=&rig){const auto start=std::chrono::steady_clock::now();track.pose=character::retarget(*source,track.pose,rig,settings.retarget);
            characters_->retargetMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();}
        character::constrainRoot(rig,track.pose,settings.root);
        track.globals=character::globals(rig,track.pose);
        track.palette=std::make_shared<const std::vector<Matrix>>(character::skinPaletteFromGlobals(rig,track.globals));
        } catch(const std::exception &error) {
            track.pose.clear();track.globals.clear();track.palette.reset();track.playback.reset();
            track.confidence="unavailable presentation pose; native fallback: "+std::string(error.what());
        }
    }
    std::erase_if(characters_->tracks,[&](const auto &entry){return !live.contains(entry.first);});
    characters_->frame=frame.number;
    characters_->evaluationMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-characterStart).count()-characters_->retargetMs;
    if (profile_->graphics.enabled&&(!profile_->ui||!profile_->ui->reducedFlashing)) { particles_.observe(frame); }
    animation_.advance(frame, camera, [&](const ObjectState& object) {
        const auto keys = profile_->identify(frame, object);
        return spriteSelection(profile_->resolve(keys), keys,object.id);
    });
}

Material ProfilePresentation::material(const Appearance& look, Material value) const {
    if (!look.material.empty()) {
        const auto& selected = profile_->materials.at(look.material);
        value = selected.value;
        if (!selected.texture.empty()) { value.texture = handles_.at(selected.texture).texture; }
        const auto texture = [&](const std::string& name) {
            const auto handle = handles_.find(name);
            return handle == handles_.end() ? TextureId{} : handle->second.texture;
        };
        value.normalTexture = texture(selected.normalTexture);
        value.ormTexture = texture(selected.ormTexture);
        value.emissiveTexture = texture(selected.emissiveTexture);
    }
    if (look.filter) { value.filter = *look.filter; }
    return value;
}

void ProfilePresentation::decorate(MeshInstance& mesh, const Appearance& look) const {
    mesh.transform = adjusted(mesh.transform, look.adjustment);
    mesh.material = material(look, mesh.material);
    if(!look.asset.empty())mesh.artAsset=look.asset;
    else if(!look.material.empty()){const auto material=profile_->materials.find(look.material);if(material!=profile_->materials.end()&&!material->second.texture.empty())mesh.artAsset=material->second.texture;}
    else if(look.character&&!look.character->rig.empty())mesh.artAsset=look.character->rig;
    if (look.repeat != std::array<unsigned, 2>{1, 1}) {
        mesh.uvRepeat = look.repeat;
    }
}

void ProfilePresentation::appendAttachments(RenderScene &scene,const Appearance &look,const ObjectState &object,Transform pose,double time) const {
    const auto started=std::chrono::steady_clock::now();
    if(!look.character||!object.id)return;
    const auto &settings=*look.character;
    auto track=characters_->tracks.find(*object.id);if(track==characters_->tracks.end())return;
    const auto &rig=*profile_->assets.at(settings.rig)->skeleton;
    if(track->second.globals.size()!=rig.nodes.size())return;
                for(const auto &attachment:settings.attachments) {
                    if(attachment.event) {
                        auto e=track->second.events.find(*attachment.event);
                        if(e==track->second.events.end()||time<e->second||time-e->second>attachment.duration)continue;
                    }
                    const auto local=character::attachmentFromGlobals(rig,track->second.globals,attachment.anchor,track->second.state);
                    if(!local||!handles_.contains(attachment.asset)||!profile_->assets.contains(attachment.asset))continue;
                    const auto &asset=*profile_->assets.at(attachment.asset);
                    if(asset.kind=="mesh") {
                        MeshInstance instance{Primitive::box,pose,asset.meshMaterial.value_or(Material{{1,1,1}}),object.id,handles_.at(attachment.asset).mesh};
                        instance.local=*local;decorate(instance,look);instance.artAsset=attachment.asset;scene.meshes.push_back(std::move(instance));
                    } else if(asset.atlas) {
                        SpriteInstance sprite;sprite.source=object.id;sprite.texture=handles_.at(attachment.asset).texture;sprite.artAsset=attachment.asset;
                        const auto localPosition=character::transformPoint(*local,{});
                        const auto adjustedPose=adjusted(pose,look.adjustment);
                        // Use the renderer's Y-X-Z world convention, with translation kept source-local.
                        const auto euler=adjustedPose.rotation;const float hx=euler.x/2,hy=euler.y/2,hz=euler.z/2;
                        const character::Quaternion q{std::cos(hy)*std::sin(hx)*std::cos(hz)+std::sin(hy)*std::cos(hx)*std::sin(hz),
                            std::sin(hy)*std::cos(hx)*std::cos(hz)-std::cos(hy)*std::sin(hx)*std::sin(hz),
                            std::cos(hy)*std::cos(hx)*std::sin(hz)-std::sin(hy)*std::sin(hx)*std::cos(hz),
                            std::cos(hy)*std::cos(hx)*std::cos(hz)+std::sin(hy)*std::sin(hx)*std::sin(hz)};
                        sprite.position=character::transformPoint(character::matrix({adjustedPose.position,q,adjustedPose.scale}),localPosition);
                        sprite.size={attachment.anchor.offset.scale.x,attachment.anchor.offset.scale.y};sprite.uv=asset.atlas->uv(0);
                        scene.sprites.push_back(sprite);
                    }
                }
    characters_->attachmentMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
}

void ProfilePresentation::appendReplacement(RenderScene& scene, const Resolution& decision, const SourceKeys& keys,
                                            const ObjectState& object, Transform pose, double time) const {
    if (const auto* look = decision.appearance) {
        if (!look->visible || look->kind == AppearanceKind::hide) { return; }
        if (look->kind == AppearanceKind::mesh) {
            if(look->character) {
                const auto &settings=*look->character;
                const auto track=object.id?characters_->tracks.find(*object.id):characters_->tracks.end();
                if(track==characters_->tracks.end()||!track->second.palette)return;
                const auto &rig=*profile_->assets.at(settings.rig)->skeleton;
                if(look->nativeFeet&&object.actor)pose.position.y+=object.actor->bounds.min.y-object.transform.position.y;
                for(unsigned i=0;i<rig.primitives.size();++i) {
                    MeshInstance instance{Primitive::box,pose,rig.primitives[i].material,object.id,handles_.at(settings.rig).primitives.at(i)};
                    instance.skin=track->second.palette;decorate(instance,*look);scene.meshes.push_back(std::move(instance));
                }
                appendAttachments(scene,*look,object,pose,time);
                return;
            }
            MeshInstance instance{look->primitive, pose, {{look->tint[0], look->tint[1], look->tint[2]}}, object.id};
            if (!look->asset.empty()) {
                instance.mesh = handles_.at(look->asset).mesh;
                if (const auto& imported = profile_->assets.at(look->asset)->meshMaterial) { instance.material = *imported; }
            }
            decorate(instance, *look);
            scene.meshes.push_back(instance);
        } else if (const auto choice = spriteSelection(decision, keys,object.id); choice.definition) {
            if (look->nativeFeet && object.actor) {
                pose.position.y += object.actor->bounds.min.y - object.transform.position.y;
            }
            appendAttachments(scene,*look,object,pose,time);
            pose = adjusted(pose, look->adjustment);
            const auto& atlas = *profile_->assets.at(look->asset)->atlas;
            auto sampledObject=object;auto spriteChoice=choice;
            if(look->character&&object.id&&characters_->tracks.contains(*object.id)) {
                const auto &d=characters_->tracks.at(*object.id).playback.diagnostics();
                const auto clipName=choice.definition->clips.contains(std::string(choice.clip))?std::string(choice.clip):choice.definition->defaultClip;
                const auto &clip=choice.definition->clips.at(clipName);double ms{};
                for(const auto &f:clip.directions.front().frames)ms+=f.durationMs;
                sampledObject.animation=AnimationState{clipName,d.phase*ms/(1000*clip.speed),true,0,d.looping};spriteChoice.rate=1;
            }
            auto sprite = animation_.sample(sampledObject, *choice.definition, atlas, handles_.at(look->asset).texture, scene.camera, time, spriteChoice);
            sprite.artAsset=look->asset;
            if(look->sizing){const auto& frame=atlas.frames.at(sprite.frame);const bool flipX=sprite.uv.u1<sprite.uv.u0,flipY=sprite.uv.v1<sprite.uv.v0;sprite.uv=atlas.uv(sprite.frame,flipX,flipY);auto sizing=*look->sizing;if(sizing.pixelPivot){const auto scale=profile_->assets.at(look->asset)->textureScale;sizing.pixelPivot->x*=scale;sizing.pixelPivot->y*=scale;}sizeSprite(sprite,sizing,frame.width,frame.height,flipX,flipY,choice.definition->clips.at(std::string(sprite.clip)).offset);}
            sprite.position = pose.position;
            sprite.pitch = pose.rotation.x;
            sprite.yaw = pose.rotation.y;
            sprite.roll = pose.rotation.z;
            sprite.size = {sprite.size.x * look->adjustment.scale.x, sprite.size.y * look->adjustment.scale.y};
            if(look->character) {sprite.size.x*=object.transform.scale.x;sprite.size.y*=object.transform.scale.y;}
            sprite.billboard = look->billboard.value_or(sprite.billboard);
            sprite.style = profile_->presentation.style;
            sprite.style.filter = look->filter.value_or(sprite.style.filter);
            sprite.style.blend = look->blend.value_or(sprite.style.blend);
            sprite.style.depthWrite = sprite.style.blend == SpriteBlend::cutout;
            sprite.style.alphaCutoff = look->cutoff.value_or(sprite.style.alphaCutoff);
            sprite.style.lighting = look->spriteLighting.value_or(sprite.style.lighting);
            sprite.style.shadow = look->spriteShadow.value_or(sprite.style.shadow);
            sprite.style.proxyScale = look->proxyScale.value_or(sprite.style.proxyScale);
            sprite.style.proxyShape = look->proxyShape.value_or(sprite.style.proxyShape);
            sprite.style.shadowGround = look->shadowGround.value_or(object.actor && object.actor->surfaceBelow ?
                *object.actor->surfaceBelow : sprite.style.shadowGround);
            sprite.style.shadowSize = look->shadowSize.value_or(sprite.style.shadowSize);
            sprite.tint = look->tint;
            if (look->lighting) {
                const float light = std::clamp(1.F - .30F * profile_->lighting, 0.F, 1.F);
                for (unsigned i = 0; i < 3; ++i) { sprite.tint[i] *= light; }
            }
            scene.sprites.push_back(sprite);
        }
        return;
    }
    switch (decision.fallback) {
    case Fallback::genericMesh:
        scene.meshes.push_back({Primitive::box, {pose.position + Vec3{0, .45F, 0}, pose.rotation, {.62F, .9F, .62F}},
                                {{.74F, .22F, .58F}, .2F}, object.id});
        break;
    case Fallback::genericSprite:
        if (genericTexture_) {
            SpriteInstance sprite;
            sprite.texture = genericTexture_;
            if (genericAtlas_) { sprite.uv = genericAtlas_->uv(static_cast<unsigned>(genericAtlas_->frames.size() - 1)); }
            sprite.position = pose.position;
            sprite.size = {.62F, .9F};
            sprite.tint = {.74F, .22F, .58F, 1};
            sprite.source = object.id;
            scene.sprites.push_back(sprite);
        }
        break;
    default: break;
    }
}

void ProfilePresentation::world(RenderScene& scene, const FrameState& current, double time) const {
    if(profile_->reconstruction&&current.graphics){
        reconstruction::Observation observation;observation.frame=current.number;observation.scene=current.sceneId.value_or("");observation.maps=current.graphics->tilemaps;observation.camera=current.camera;
        const auto& generated=reconstruction_.update(observation,*profile_->reconstruction);
        if(!generated.modules.empty()){
            for(const auto& module:generated.modules){MeshId mesh{};if(!module.asset.empty()){const auto handle=handles_.find(module.asset);if(handle==handles_.end()||!handle->second.mesh)continue;mesh=handle->second.mesh;}scene.meshes.push_back({module.primitive,module.transform,module.material,{},mesh,{},module.repeat});}
            return;
        }
    }

    if (profile_->world == ProfileWorld::original) { return; }
    if (profile_->world == ProfileWorld::hidden) {
        const auto scenery = [&](std::optional<ObjectId> id) {
            if (!id) { return true; }
            const auto object = std::ranges::find(current.objects, id, &ObjectState::id);
            return object != current.objects.end() && object->type == ObjectType::platform;
        };
        std::erase_if(scene.meshes, [&](const MeshInstance& mesh) { return scenery(mesh.source); });
        std::erase_if(scene.sprites, [&](const SpriteInstance& sprite) {
            return sprite.space == SpriteSpace::screen && scenery(sprite.source);
        });
        return;
    }
    if (current.world && current.world->terrain) {
        const auto& terrain = *current.world->terrain;
        std::vector<bool> replaced(terrain.size());
        RenderScene mapped;
        mapped.camera = scene.camera;
        for (auto& mesh : scene.meshes) {
            if (!mesh.terrainSlot || *mesh.terrainSlot >= terrain.size()) { continue; }
            const auto slot = *mesh.terrainSlot;
            const auto keys = profile_->identify(terrain[slot].kind);
            auto decision = profile_->resolve(keys);
            if (decision.appearance && !ready(*decision.appearance)) { decision.appearance = nullptr; }
            if (keepsOriginal(decision)) {
                if (decision.appearance) { decorate(mesh, *decision.appearance); }
                continue;
            }
            if (replaced[slot]) { continue; }
            replaced[slot] = true;
            const auto& bounds = terrain[slot].bounds;
            const auto position = (bounds.min + bounds.max) * .5F;
            const Transform pose{position, {}, bounds.max - bounds.min};
            ObjectState tile{{}, ObjectType::platform, pose, {}, {}, true, {}, {}};
            appendReplacement(mapped, decision, keys, tile, pose, time);
        }
        std::erase_if(scene.meshes, [&](const MeshInstance& mesh) {
            return mesh.terrainSlot && *mesh.terrainSlot < replaced.size() && replaced[*mesh.terrainSlot];
        });
        scene.meshes.insert(scene.meshes.end(), mapped.meshes.begin(), mapped.meshes.end());
        scene.sprites.insert(scene.sprites.end(), mapped.sprites.begin(), mapped.sprites.end());
    }
    if (current.graphics) {
        const auto& maps = current.graphics->tilemaps;
        tileMeshes_.resize(maps.size());
        for (unsigned layer = 0; layer < maps.size(); ++layer) {
            const auto& map = maps[layer];
            auto& cache = tileMeshes_[layer];
            const auto firstMesh = scene.meshes.size(), firstSprite = scene.sprites.size();
            if (cache && cache->scene == current.sceneId && cache->map.columns == map.columns && cache->map.rows == map.rows &&
                cache->map.origin == map.origin && cache->map.cellSize == map.cellSize && cache->map.tiles == map.tiles) {
                scene.meshes.insert(scene.meshes.end(), cache->meshes.begin(), cache->meshes.end());
            } else {
                if (map.columns && map.rows && map.tiles.size() == std::size_t(map.columns) * map.rows && map.tiles.size() <= 4096) {
                    for (std::size_t cell = 0; cell < map.tiles.size(); ++cell) {
                        const auto tile = map.tiles[cell];
                        if (!tile) { continue; }
                        const auto keys = profile_->identifyTile(tile, layer, current.sceneId ? std::string_view(*current.sceneId) : std::string_view{});
                        auto decision = profile_->resolve(keys);
                        if (decision.appearance && !ready(*decision.appearance)) { decision.appearance = nullptr; }
                        if (keepsOriginal(decision)) { continue; }
                        const Transform pose{map.origin + Vec3{static_cast<float>(cell % map.columns) * map.cellSize.x,
                            static_cast<float>(cell / map.columns) * map.cellSize.y, map.cellSize.z * static_cast<float>(layer)},
                            {}, {map.cellSize.x, map.cellSize.y, std::max(.02F, map.cellSize.z)}};
                        ObjectState source{{}, ObjectType::platform, pose, {}, {}, true, {}, {}};
                        appendReplacement(scene, decision, keys, source, pose, time);
                    }
                }
                // Animated tile sprites sample the current presentation clock.
                if (scene.sprites.size() == firstSprite) {
                    cache = TileMeshes{current.sceneId, map,
                        {scene.meshes.begin() + static_cast<std::ptrdiff_t>(firstMesh), scene.meshes.end()}};
                } else { cache.reset(); }
            }
            if (map.scrollOffset != Vec3{}) {
                for (size_t i = firstMesh; i < scene.meshes.size(); ++i) {
                    scene.meshes[i].transform.position = scene.meshes[i].transform.position + map.scrollOffset;
                }
                for (size_t i = firstSprite; i < scene.sprites.size(); ++i) {
                    scene.sprites[i].position = scene.sprites[i].position + map.scrollOffset;
                }
            }
        }
    }
}

void ProfilePresentation::apply(RenderScene& scene, const FrameState& previous, const FrameState& current, float alpha,
                                bool flat, const std::map<ObjectId, bool>& overrides, ProfileApplyCosts* costs) const {
    using Clock = std::chrono::steady_clock;
    const auto start = costs ? Clock::now() : Clock::time_point{};
    alpha = presentationAlpha(previous, current, alpha);
    const double time = std::lerp(previous.simulationSeconds, current.simulationSeconds, static_cast<double>(alpha));
    scene.graphics = profile_->graphics;
    scene.display=profile_->display;
    scene.displayContext=profile_->system+"/"+profile_->game+"/"+profile_->id;
    scene.preserveWorldAspect=profile_->ui&&profile_->mode=="enhanced2d";
    scene.lights = profile_->lights;
    scene.presentationSeconds = time;
    if (const auto environment = handles_.find(profile_->environment); environment != handles_.end()) {
        scene.environment = environment->second.texture;
    }
    if (profile_->background) { scene.clearColor = *profile_->background; }
    const float canvasWidth = static_cast<float>(scene.pixels.width), canvasHeight = static_cast<float>(scene.pixels.height);
    for (const auto& layer : profile_->backgroundLayers) {
        const auto texture = handles_.find(layer.texture);
        if (texture == handles_.end()) { continue; }
        SpriteInstance sprite;
        sprite.texture = texture->second.texture;
        sprite.artAsset=layer.texture;
        sprite.space = SpriteSpace::screen;
        sprite.pivot = {};
        sprite.position = {canvasWidth * (layer.origin.x - scene.camera.target.x * layer.parallax), canvasHeight * layer.origin.y, 0};
        sprite.size = {canvasWidth * layer.size.x, canvasHeight * layer.size.y};
        sprite.tint = layer.tint;
        sprite.style = {layer.filter, SpriteBlend::alpha, false, 0, false};
        scene.backgrounds.push_back(sprite);
    }
    const auto worldStart = costs ? Clock::now() : Clock::time_point{};
    world(scene, current, time);
    if (costs) { costs->world = std::chrono::duration<double, std::milli>(Clock::now() - worldStart).count(); }
    std::map<ObjectId, Resolution> decisions;
    decisions_.clear();
    RenderScene replacements;
    replacements.camera = scene.camera;
    for (const auto& object : current.objects) {
        if (!object.visible || (object.id && overrides.contains(*object.id))) { continue; }
        // Replacement and source suppression require one valid instance. An
        // ambiguous/missing ID keeps source graphics rather than adding extra
        // actors while leaving their originals visible.
        if (!object.id || !*object.id || std::ranges::count(current.objects, object.id, &ObjectState::id)!=1) {
            decisions_.push_back({object.id,{},{},"retain",
                "Missing, zero or duplicate decoded instance identity; preserve source and emit no replacement"});
            continue;
        }
        if(current.observedSprites&&std::ranges::none_of(scene.sprites,[&](const auto& sprite){return sprite.source==object.id;})){
            decisions_.push_back({object.id,{},{},"retain","No unambiguous verified source component membership; preserve components and emit no replacement"});continue;
        }
        const auto keys = profile_->identify(current, object);
        auto decision = profile_->resolve(keys);
        if(decision.appearance&&decision.appearance->character) {
            const auto instance=keys.find("instance");
            const auto &rig=decision.appearance->character->rig;
            if(!ready(*decision.appearance)||instance==keys.end()||instance->second.status!=SourceStatus::verified||!profile_->assets.contains(rig)||
                !object.id||!characters_->tracks.contains(*object.id)||!characters_->tracks.at(*object.id).palette) {
                decisions_.push_back({object.id,{},rig,"retain","Character identity/pose unavailable or unverified; preserve source"});
                continue;
            }
        }
        if (decision.appearance && !ready(*decision.appearance)) { decision.appearance = nullptr; }
        const auto* look=decision.appearance;
        decisions_.push_back({object.id,decision.rule?decision.rule->id:"",look?look->asset:"",
            keepsOriginal(decision)?"retain":
                (look && (look->kind==AppearanceKind::hide || !look->visible)) ||
                    (!look && decision.fallback==Fallback::hide)?"hide":"replace",
            keepsOriginal(decision)?"Source fallback or original/material rule":
                "Profile rule on one decoded instance; semantic verification depends on profile evidence"});
        if (object.id && std::ranges::count(current.objects, object.id, &ObjectState::id) == 1) {
            decisions.emplace(*object.id, decision);
        }
        if (keepsOriginal(decision)) { continue; }
        auto pose = object.transform;
        pose.position = interpolatePosition(previous, current, object, alpha);
        appendReplacement(replacements, decision, keys, object, pose, time);
    }
    const auto find = [&](std::optional<ObjectId> id) -> const Resolution* {
        if (!id) { return nullptr; }
        const auto entry = decisions.find(*id);
        return entry == decisions.end() ? nullptr : &entry->second;
    };
    std::erase_if(scene.meshes, [&](MeshInstance& mesh) {
        const auto* decision = find(mesh.source);
        if (!decision) { return false; }
        if (!keepsOriginal(*decision)) { return true; }
        if (decision->appearance) { decorate(mesh, *decision->appearance); }
        return false;
    });
    std::erase_if(scene.sprites, [&](SpriteInstance& sprite) {
        const auto* decision = find(sprite.source);
        if (!decision) { return false; }
        if (!keepsOriginal(*decision)) { return true; }
        if (decision->appearance) {
            const auto& adjustment = decision->appearance->adjustment;
            sprite.position = sprite.position + adjustment.position;
            sprite.size.x *= adjustment.scale.x;
            sprite.size.y *= adjustment.scale.y;
            sprite.roll += adjustment.rotation.z;
        }
        return false;
    });
    if (flat) {
        const float h = static_cast<float>(scene.pixels.height), w = static_cast<float>(scene.pixels.width);
        const float x = interpolateCamera(previous, current, alpha).target.x, scale = h / 7.4F;
        for (auto& sprite : replacements.sprites) {
            sprite.space = SpriteSpace::screen;
            sprite.position = {w * .43F + (sprite.position.x - x) * scale, h * .76F - sprite.position.y * scale, 0};
            sprite.size = {sprite.size.x * scale, sprite.size.y * scale};
        }
    }
    scene.meshes.insert(scene.meshes.end(), replacements.meshes.begin(), replacements.meshes.end());
    scene.sprites.insert(scene.sprites.end(), replacements.sprites.begin(), replacements.sprites.end());
    if (profile_->graphics.enabled) {
        const auto texture=handles_.find("$particles");
        if (texture!=handles_.end()) { particles_.append(scene,texture->second.texture,profile_->graphics.particleBudget); }
    }
    const auto scale = profile_->coordinateScale;
    const auto point = [&](Vec3 position) { return position * scale + profile_->coordinateOffset; };
    for (auto& mesh : scene.meshes) {
        mesh.material.lighting *= profile_->lighting;
        mesh.transform.position = point(mesh.transform.position);
        mesh.transform.scale = mesh.transform.scale * scale;
    }
    for (auto& sprite : scene.sprites) {
        if (sprite.space != SpriteSpace::world) { continue; }
        sprite.position = point(sprite.position);
        sprite.size = {sprite.size.x * scale, sprite.size.y * scale};
    }
    scene.camera.eye = point(scene.camera.eye);
    scene.camera.target = point(scene.camera.target);
    scene.camera.nearPlane *= scale;
    scene.camera.farPlane *= scale;
    scene.camera.orthoHeight *= scale;
    if(profile_->ui){auto ui=std::make_shared<UIPresentation>();ui->profile=profile_->ui;ui->state=current.ui;ui->sourceFrame=current.number;ui->resources=interfaceResources_;scene.ui=std::move(ui);
        if(profile_->ui->reducedBloom)scene.graphics.bloom=false;}
    if(profile_->artDirection){auto p=std::make_shared<art::Presentation>();p->global=art_.style();
        for(const auto &[id,h]:handles_){if(h.texture)p->textures[h.texture]=art_.forAsset(id);if(h.mesh)p->meshes[h.mesh]=art_.forAsset(id);for(auto mesh:h.primitives)p->meshes[mesh]=art_.forAsset(id);}
        for(const auto &[id,asset]:profile_->assets){(void)asset;p->assets[id]=art_.forAsset(id);}
        scene.art=std::move(p);}else scene.art.reset();
    if (costs) { costs->mapping = std::chrono::duration<double, std::milli>(Clock::now() - start).count() - costs->world; }
}
} // namespace mrr
