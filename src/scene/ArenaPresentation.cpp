#include <ModernRetro3dRenderer/ArenaPresentation.hpp>
#include <ModernRetro3dRenderer/ProfilePresentation.hpp>
#include <ModernRetro3dRenderer/Spatial.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mrr {
namespace {
constexpr float pi = std::numbers::pi_v<float>;
constexpr Vec3 blue{0.095F, 0.31F, 0.48F}, green{0.39F, 0.56F, 0.12F},
    purple{0.38F, 0.15F, 0.48F}, amber{0.93F, 0.32F, 0.066F};

void box(std::vector<MeshInstance>& meshes, Vec3 center, Vec3 size, Material material,
         std::optional<ObjectId> id = {}, float yaw = 0) {
    meshes.push_back({Primitive::box, {center, {0, yaw, 0}, size}, material, id});
}

Bounds gateBounds(const ObjectState& object) { return centeredBounds(object.transform.position, object.transform.scale * 0.5F); }

Vec3 avoidObstacles(Vec3 target, Vec3 eye, const FrameState& frame) {
    if (!frame.world || !frame.world->terrain) { return eye; }
    float fraction = 1;
    const auto check = [&](const Bounds& bounds) {
        if (const auto hit = segmentImpact(target, eye, expanded(bounds, 0.12F))) { fraction = std::min(fraction, *hit); }
    };
    for (const auto& solid : *frame.world->terrain) { check(solid.bounds); }
    for (const auto& object : frame.objects) { if (object.type == ObjectType::gate && object.visible) { check(gateBounds(object)); } }
    return target + (eye - target) * std::max(0.015F, fraction - (fraction < 1 ? 0.025F : 0));
}

void buildTerrain(std::vector<MeshInstance>& meshes, const std::vector<TerrainSolid>& terrain) {
    for (std::size_t index = 0; index < terrain.size(); ++index) {
        const auto& solid = terrain[index];
        const auto center = (solid.bounds.min + solid.bounds.max) * 0.5F;
        const auto size = solid.bounds.max - solid.bounds.min;
        const bool corridor = center.x > 4.7F;
        const bool raised = solid.kind == TerrainKind::platform;
        const Vec3 base = raised ? Vec3{0.24F, 0.19F, 0.10F} : corridor ? Vec3{0.15F, 0.17F, 0.27F} : Vec3{0.095F, 0.19F, 0.23F};
        box(meshes, center, size, {base, 0.12F});
        meshes.back().terrainSlot = index;
        if (solid.kind == TerrainKind::floor) { continue; }
        const auto trim = raised ? Vec3{0.85F, 0.48F, 0.13F} : corridor ? Vec3{0.40F, 0.31F, 0.65F} : Vec3{0.18F, 0.52F, 0.51F};
        box(meshes, {center.x, solid.bounds.max.y - 0.045F, center.z}, {size.x + 0.025F, 0.09F, size.z + 0.025F}, {trim, 0, 0.15F});
        meshes.back().terrainSlot = index;
    }
    constexpr Material grid{{0.14F, 0.22F, 0.255F}, 0, 0.22F};
    for (int x = -12; x <= 12; x += 2) { box(meshes, {static_cast<float>(x), 0.004F, 0}, {0.017F, 0.007F, 22}, grid); }
    for (int z = -10; z <= 10; z += 2) { box(meshes, {0, 0.004F, static_cast<float>(z)}, {26, 0.007F, 0.017F}, grid); }
    // Embedded strips mark the courtyard, the stair approach, and the gate lane.
    const std::array<Vec3, 5> points{{{-4.55F, 0.012F, 7.4F}, {-4.55F, 0.012F, 6.35F},
        {5.68F, 0.012F, 3.4F}, {7.6F, 0.012F, 3.4F}, {9.47F, 0.012F, 3.4F}}};
    for (std::size_t i = 0; i < points.size(); ++i) {
        box(meshes, points[i], {0.19F, 0.022F, 0.65F}, {i < 2 ? amber : Vec3{0.23F, 0.56F, 0.95F}, 0, 0.85F});
    }
}

void actorMesh(std::vector<MeshInstance>& meshes, const ObjectState& object, Vec3 feet, double time) {
    const auto& actor = *object.actor;
    const bool fallen = actor.action == ActorAction::death;
    const bool moving = actor.action == ActorAction::walk || actor.action == ActorAction::run;
    const float sine = moving ? 0.14F * std::sin(static_cast<float>(time) * (actor.action == ActorAction::run ? 24 : 17)) : 0;
    const auto yaw = object.transform.rotation.y;
    const auto s = std::sin(yaw), c = std::cos(yaw);
    const auto tint = actor.action == ActorAction::hurt ? Vec3{0.84F, 0.13F, 0.17F} :
        std::array{amber, purple, green, blue}[static_cast<unsigned>(actor.kind)];
    const auto part = [&](Vec3 local, Vec3 size, Material material) {
        if (fallen) { local.y *= 0.30F; size.y *= 0.31F; }
        box(meshes, feet + Vec3{c * local.x + s * local.z, local.y, -s * local.x + c * local.z}, size, material, object.id, yaw);
    };
    constexpr Material dark{{0.038F, 0.063F, 0.103F}};
    const Material lamp{actor.action == ActorAction::attack ? Vec3{1, 0.25F, 0.09F} : Vec3{0.25F, 0.85F, 0.78F}, 0, 0.8F};
    const bool player = actor.kind == ActorKind::player, flying = actor.kind == ActorKind::flying;
    const float head = player ? 0.85F : flying ? 0.37F : 0.58F;
    part({0, head, 0}, {player ? 0.51F : 0.68F, 0.41F, 0.44F}, {tint, 0.06F});
    part({0, head + 0.02F, 0.237F}, {0.35F, 0.09F, 0.025F}, lamp);
    if (flying) {
        part({0.44F, head - 0.06F, 0}, {0.28F, 0.12F, 0.31F}, dark);
        part({-0.44F, head - 0.06F, 0}, {0.28F, 0.12F, 0.31F}, dark);
    } else {
        part({0, head * 0.53F, 0}, {0.46F, 0.30F, 0.31F}, {tint});
        part({-0.16F, 0.10F + std::max(0.0F, sine), sine}, {0.20F, 0.19F, 0.24F}, dark);
        part({0.16F, 0.10F - std::min(0.0F, sine), -sine}, {0.20F, 0.19F, 0.24F}, dark);
    }
}

Vec3 eventColor(GameplayEventType type) {
    switch (type) {
    case GameplayEventType::melee: case GameplayEventType::projectileFired: return {1, 0.63F, 0.16F};
    case GameplayEventType::damage: case GameplayEventType::death: return {1, 0.16F, 0.12F};
    case GameplayEventType::collectiblePickedUp: return {1, 0.84F, 0.17F};
    case GameplayEventType::healthPickedUp: return {0.17F, 1, 0.43F};
    default: return {0.19F, 0.84F, 1};
    }
}

const ObjectState* followObject(const FrameState& frame, const ArenaCameraSettings& settings) {
    if (frame.objects.empty()) { return nullptr; }
    const auto find = [&](std::optional<ObjectId> id) -> const ObjectState* {
        if (!id) { return nullptr; }
        const auto object = std::ranges::find(frame.objects, id, &ObjectState::id);
        return object == frame.objects.end() || std::ranges::count(frame.objects, id, &ObjectState::id) != 1 ? nullptr : &*object;
    };
    if (const auto* object = find(settings.followTarget)) { return object; }
    if (const auto* player = find(frame.player ? frame.player->object : std::nullopt)) { return player; }
    return &frame.objects.front();
}
}  // namespace

void ArenaCamera::advance(const FrameState& frame, const ArenaCameraSettings& settings, float dt) {
    const auto* follow = followObject(frame, settings);
    if (!follow) { clear(); return; }
    const auto& actor = *follow;
    const auto desired = actor.transform.position + Vec3{0, 0.95F, 0};
    if (!target_ || targetId_ != actor.id || revision_ != actor.poseRevision || settings.smoothing <= 0) {
        previousTarget_ = desired;
        target_ = desired;
    } else if (dt > 0) {
        previousTarget_ = *target_;
        *target_ = *target_ + (desired - *target_) * (1 - std::exp(-settings.smoothing * dt));
    }
    revision_ = actor.poseRevision;
    targetId_ = actor.id;
}

CameraState ArenaCamera::resolve(const CameraRig& rig, const CameraSettings& camera, const ArenaCameraSettings& settings,
                                const FrameState& previous, const FrameState& current, float alpha) const {
    const auto* follow = followObject(current, settings);
    const auto raw = !follow ? Vec3{} : interpolatePosition(previous, current, *follow,
        presentationAlpha(previous, current, alpha));
    auto target = raw + Vec3{0, 0.95F, 0};
    auto mode = camera;
    Vec3 offset;
    switch (camera.mode) {
    case CameraMode::follow: {
        if (target_) { target = previousTarget_ + (*target_ - previousTarget_) * alpha; }
        const float pitch = std::clamp(settings.pitch, settings.pitchLimits.x, settings.pitchLimits.y);
        const float distance = std::clamp(settings.distance, 2.5F, 16.0F);
        const float yaw = settings.yawLimits ? std::clamp(settings.yaw, settings.yawLimits->x, settings.yawLimits->y) : settings.yaw;
        offset = Vec3{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)} * distance;
        break;
    }
    case CameraMode::side: offset = {7.8F, 1.0F, 0}; break;
    case CameraMode::fixed: offset = {-6.1F, 5.1F, 7}; break;
    case CameraMode::free: return rig.resolve(camera, {}, false);
    }
    auto eye = target + offset + camera.followOffset;
    if (camera.mode == CameraMode::follow && settings.avoidWalls) { eye = avoidObstacles(target, eye, current); }
    mode.mode = CameraMode::follow; // Apply the shared lens to the selected 3D pose.
    mode.followOffset = {};
    return rig.resolve(mode, {eye, target}, false);
}

Vec3 resolveWorldInput(float x, float z, const CameraState& camera, bool cameraRelative) {
    if (!cameraRelative) { return {x, 0, z}; }
    const float length = std::hypot(x, z);
    if (length > 1) { x /= length; z /= length; }
    auto forward = camera.target - camera.eye;
    forward.y = 0;
    forward = normalized(forward, {0, 0, -1});
    const auto right = cross(forward, {0, 1, 0});
    return right * x - forward * z;
}

ArenaPresentation::ArenaPresentation(const SpriteAtlas* atlas, TextureId texture) : atlas_(atlas), texture_(texture) {
    if (!atlas) { return; }
    bindings_ = {{{ObjectType::player, &atlas->actors.at("arenaPlayer"), ActorKind::player},
                  {ObjectType::enemy, &atlas->actors.at("arenaPatrol"), ActorKind::patrol},
                  {ObjectType::enemy, &atlas->actors.at("arenaRanged"), ActorKind::ranged},
                  {ObjectType::enemy, &atlas->actors.at("arenaFlying"), ActorKind::flying}}};
    shadowUv_ = atlas->uv(animationFrame(atlas->actors.at("groundShadow").clips.at("shadow"), 0, 0));
}

void ArenaPresentation::advance(const FrameState& frame, const CameraState& camera, const ProfilePresentation* profile) {
    if (atlas_) { animator_.advance(frame, camera, bindings_); }
    std::erase_if(effects_, [&](const Effect& effect) {
        return frame.simulationSeconds - effect.start >= (profile ? profile->effect(effect.event.type).duration : .36);
    });
    for (const auto& event : frame.events) {
        if (!event.id || event.id <= lastEvent_) { continue; }
        lastEvent_ = event.id;
        recentEvents_.push_front(event);
        if (recentEvents_.size() > 12) { recentEvents_.pop_back(); }
        effects_.push_back({event, frame.simulationSeconds});
    }
}

void ArenaPresentation::reset() noexcept {
    animator_.reset();
    lastEvent_ = 0;
    recentEvents_.clear();
    effects_.clear();
}

const RenderScene& ArenaPresentation::compose(const FrameState& previous, const FrameState& current, float alpha,
                                              const CameraState& camera, const PresentationSettings& settings,
                                              const ArenaVisualSettings& visuals, const ProfilePresentation* profile) {
    alpha = presentationAlpha(previous, current, alpha);
    if (current.world && terrain_ != current.world->terrain) {
        terrain_ = current.world->terrain;
        staticMeshes_.clear();
        if (terrain_) { buildTerrain(staticMeshes_, *terrain_); }
    }
    scene_.camera = camera;
    scene_.clearColor = {0.027F, 0.056F, 0.099F};
    scene_.pixels = settings.pixels;
    scene_.meshes.assign(staticMeshes_.begin(), staticMeshes_.end());
    scene_.sprites.clear();
    scene_.backgrounds.clear();
    scene_.graphics = {};
    scene_.lights.clear();
    scene_.environment = {};
    const double time = std::lerp(previous.simulationSeconds, current.simulationSeconds, static_cast<double>(alpha));
    auto& meshes = scene_.meshes;
    const auto effectSprite = [&](Vec3 pos, Vec2 size, Vec3 tint, float opacity, Billboard billboard, float pitch) {
        SpriteInstance sprite;
        sprite.texture = texture_;
        sprite.uv = shadowUv_;
        sprite.position = pos;
        sprite.size = size;
        sprite.pivot = {0.5F, 0.5F};
        sprite.billboard = billboard;
        sprite.pitch = pitch;
        sprite.style = {SpriteFilter::linear, SpriteBlend::alpha, false, 0};
        sprite.tint = {tint.x, tint.y, tint.z, opacity};
        scene_.sprites.push_back(sprite);
    };
    for (const auto& object : current.objects) {
        if (!object.visible) { continue; }
        auto point = interpolatePosition(previous, current, object, alpha);
        if (object.actor) {
            const auto& actor = *object.actor;
            bool useSprite = visuals.mode == CharacterMode::sprites || (visuals.mode == CharacterMode::mixed && object.type == ObjectType::player);
            if (object.id) {
                if (const auto override = visuals.spriteOverrides.find(*object.id); override != visuals.spriteOverrides.end()) { useSprite = override->second; }
            }
            if (atlas_ && visuals.shadows && actor.surfaceBelow) {
                auto shadowPoint = point;
                if (alpha < 1 && object.id) {
                    const auto prior = std::ranges::find(previous.objects, object.id, &ObjectState::id);
                    if (prior != previous.objects.end() && prior->actor && prior->actor->surfaceBelow != actor.surfaceBelow) {
                        shadowPoint = object.transform.position;
                    }
                }
                const float gap = std::max(0.0F, shadowPoint.y - *actor.surfaceBelow);
                const float diameter = (actor.bounds.max.x - actor.bounds.min.x) * 1.85F * visuals.shadowSize * (1 + gap * 0.14F);
                effectSprite({shadowPoint.x, *actor.surfaceBelow + 0.024F, shadowPoint.z}, {diameter, diameter}, {0.006F, 0.014F, 0.025F},
                             visuals.shadowOpacity / (1 + gap * 0.44F), Billboard::fixed, pi / 2);
            }
            const auto* def = useSprite && atlas_ ? spriteDefinitionFor(object, bindings_) : nullptr;
            if (def) {
                auto sprite = animator_.sample(object, *def, *atlas_, texture_, camera, time);
                sprite.position = point;
                sprite.style = settings.style;
                sprite.billboard = settings.billboard.value_or(sprite.billboard);
                scene_.sprites.push_back(sprite);
            } else { actorMesh(meshes, object, point, time); }
            continue;
        }
        switch (object.type) {
        case ObjectType::projectile:
            meshes.push_back({Primitive::crystal, {point, {}, {0.24F, 0.25F, 0.24F}}, {{1, 0.54F, 0.13F}, 0, 1}, object.id});
            break;
        case ObjectType::collectible:
            point.y += 0.56F + 0.075F * std::sin(static_cast<float>(time) * 4);
            meshes.push_back({Primitive::crystal, {point, {0, static_cast<float>(time) * 1.6F, 0}, {0.46F, 0.65F, 0.46F}},
                              {{1, 0.73F, 0.15F}, 0, 0.7F}, object.id});
            break;
        case ObjectType::healthPickup:
            box(meshes, point + Vec3{0, 0.35F, 0}, {0.19F, 0.52F, 0.18F}, {{0.24F, 0.95F, 0.52F}, 0, 0.8F}, object.id);
            box(meshes, point + Vec3{0, 0.35F, 0}, {0.48F, 0.17F, 0.19F}, {{0.24F, 0.95F, 0.52F}, 0, 0.8F}, object.id);
            break;
        case ObjectType::gate:
            box(meshes, point, object.transform.scale, {{0.31F, 0.12F, 0.21F}, 0.19F}, object.id);
            box(meshes, point + Vec3{0, 0.55F, 0}, {object.transform.scale.x, 0.10F, object.transform.scale.z + 0.07F},
                {{0.91F, 0.23F, 0.22F}, 0, 0.71F}, object.id);
            break;
        case ObjectType::checkpoint:
            box(meshes, point + Vec3{0, 0.023F, 0}, {1.28F, 0.046F, 1.28F},
                {current.world && current.world->checkpointReached ? Vec3{0.16F, 0.83F, 0.65F} : Vec3{0.16F, 0.46F, 0.91F}, 0.08F, 0.7F}, object.id);
            break;
        case ObjectType::controlSwitch:
            box(meshes, point + Vec3{0, 0.38F, 0}, {0.25F, 0.76F, 0.25F}, {{0.15F, 0.27F, 0.36F}}, object.id);
            box(meshes, point + Vec3{0, 0.82F, 0}, {0.51F, 0.20F, 0.43F},
                {current.world && current.world->gateOpen ? Vec3{0.2F, 0.9F, 0.47F} : amber, 0, 0.9F}, object.id);
            break;
        default: break;
        }
    }
    if (atlas_) {
        for (const auto& effect : effects_) {
            const auto age = static_cast<float>(std::max(0.0, time - effect.start));
            const auto style = profile ? profile->effect(effect.event.type) : EffectProfile{};
            if (!style.enabled || age >= style.duration) { continue; }
            const auto phase = age * .36F / style.duration;
            const float size = (0.36F + phase * 3.2F) * style.size;
            effectSprite(effect.event.position + Vec3{0, 0.12F + phase * 0.95F, 0}, {size, size},
                         style.color.value_or(eventColor(effect.event.type)),
                         std::max(0.0F, 0.82F - phase * 2.2F), Billboard::screenFacing, 0);
        }
    }
    if (profile) { profile->apply(scene_, previous, current, alpha, false, visuals.spriteOverrides); }
    return scene_;
}

}  // namespace mrr
