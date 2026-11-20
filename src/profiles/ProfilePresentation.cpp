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
    : profile_(std::move(profile)), handles_(std::move(handles)), genericAtlas_(genericAtlas), genericTexture_(genericTexture) {}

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

SpriteSelection ProfilePresentation::spriteSelection(const Resolution& decision, const SourceKeys& keys) const {
    const auto* look = decision.appearance;
    if (!look || look->kind != AppearanceKind::sprite || !look->visible || !ready(*look)) { return {}; }
    const auto& definition = profile_->assets.at(look->asset)->atlas->actors.at(look->actor);
    std::string_view clip = look->fallbackClip;
    if (const auto key = keys.find("animation"); key != keys.end()) {
        const auto alias = look->aliases.find(key->second.value);
        if (alias != look->aliases.end()) { clip = alias->second; }
        else if (const auto named = definition.clips.find(key->second.value); named != definition.clips.end()) { clip = named->first; }
    }
    return {&definition, clip, look->directions, look->animationRate};
}

void ProfilePresentation::advance(const FrameState& frame, const CameraState& camera) {
    if (profile_->graphics.enabled) { particles_.observe(frame); }
    animation_.advance(frame, camera, [&](const ObjectState& object) {
        const auto keys = profile_->identify(frame, object);
        return spriteSelection(profile_->resolve(keys), keys);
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
    if (look.repeat != std::array<unsigned, 2>{1, 1}) {
        mesh.uvRepeat = look.repeat;
    }
}

void ProfilePresentation::appendReplacement(RenderScene& scene, const Resolution& decision, const SourceKeys& keys,
                                            const ObjectState& object, Transform pose, double time) const {
    if (const auto* look = decision.appearance) {
        if (!look->visible || look->kind == AppearanceKind::hide) { return; }
        if (look->kind == AppearanceKind::mesh) {
            MeshInstance instance{look->primitive, pose, {{look->tint[0], look->tint[1], look->tint[2]}}, object.id};
            if (!look->asset.empty()) {
                instance.mesh = handles_.at(look->asset).mesh;
                if (const auto& imported = profile_->assets.at(look->asset)->meshMaterial) { instance.material = *imported; }
            }
            decorate(instance, *look);
            scene.meshes.push_back(instance);
        } else if (const auto choice = spriteSelection(decision, keys); choice.definition) {
            if (look->nativeFeet && object.actor) {
                pose.position.y += object.actor->bounds.min.y - object.transform.position.y;
            }
            pose = adjusted(pose, look->adjustment);
            const auto& atlas = *profile_->assets.at(look->asset)->atlas;
            auto sprite = animation_.sample(object, *choice.definition, atlas, handles_.at(look->asset).texture, scene.camera, time, choice);
            sprite.position = pose.position;
            sprite.pitch = pose.rotation.x;
            sprite.yaw = pose.rotation.y;
            sprite.roll = pose.rotation.z;
            sprite.size = {sprite.size.x * look->adjustment.scale.x, sprite.size.y * look->adjustment.scale.y};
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
    RenderScene replacements;
    replacements.camera = scene.camera;
    for (const auto& object : current.objects) {
        if (!object.visible || (object.id && overrides.contains(*object.id))) { continue; }
        const auto keys = profile_->identify(current, object);
        auto decision = profile_->resolve(keys);
        if (decision.appearance && !ready(*decision.appearance)) { decision.appearance = nullptr; }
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
    if (costs) { costs->mapping = std::chrono::duration<double, std::milli>(Clock::now() - start).count() - costs->world; }
}
} // namespace mrr
