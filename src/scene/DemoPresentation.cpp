#include <ModernRetro3dRenderer/DemoPresentation.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mrr {
namespace {
constexpr float pi = std::numbers::pi_v<float>;
constexpr Vec3 labTarget{-0.4F, 0.55F, 0};
constexpr Vec3 labEye{6.7F, 5.5F, 9.7F};

float labPhase(double seconds) { return static_cast<float>(std::fmod(seconds * 0.78, 2.0 * pi)); }
Vec3 labPosition(float phase) { return {4.0F * std::sin(phase), 0, 3.35F * std::cos(phase)}; }

SpriteInstance flatRect(TextureId texture, SpriteUV solid, Vec2 position, Vec2 size, std::array<float, 4> tint) {
    SpriteInstance sprite;
    sprite.texture = texture;
    sprite.uv = solid;
    sprite.position = {position.x, position.y, 0};
    sprite.size = size;
    sprite.pivot = {0, 0};
    sprite.space = SpriteSpace::screen;
    sprite.tint = tint;
    return sprite;
}
}  // namespace

Vec3 CameraRig::direction() const {
    const float pitchScale = std::cos(pitch_);
    return {std::sin(yaw_) * pitchScale, std::sin(pitch_), -std::cos(yaw_) * pitchScale};
}

void CameraRig::seedFree(const CameraState& current) {
    position_ = current.eye;
    const auto f = cameraBasis(current).forward;
    yaw_ = std::atan2(f.x, -f.z);
    pitch_ = std::asin(std::clamp(f.y, -1.0F, 1.0F));
}

void CameraRig::moveFree(Vec3 local, Vec2 turn, float seconds) {
    yaw_ = std::remainder(yaw_ + turn.x * seconds * 1.25F, 2 * pi);
    pitch_ = std::clamp(pitch_ + turn.y * seconds * 1.25F, -1.54F, 1.54F);
    const auto forward = direction();
    const auto right = normalized(cross(forward, {0, 1, 0}), {1, 0, 0});
    const auto up = Vec3{0, 1, 0};
    const auto motion = right * local.x + up * local.y + forward * local.z;
    position_ = position_ + motion * (seconds * 4.0F);
}

CameraState CameraRig::resolve(const CameraSettings& settings, CameraState camera, bool roaming) const {
    switch (settings.mode) {
    case CameraMode::follow:
        camera.eye = camera.eye + settings.followOffset;
        break;
    case CameraMode::side:
        camera.target = roaming ? labTarget : Vec3{4.3F, 1.1F, 0};
        camera.eye = camera.target + Vec3{0, 0, roaming ? 12.0F : 10.5F} + settings.followOffset;
        break;
    case CameraMode::fixed:
        camera.eye = roaming ? Vec3{-8, 6.1F, 9} : Vec3{8, 5, 11};
        camera.target = roaming ? labTarget : Vec3{6, 1, 0};
        break;
    case CameraMode::free:
        camera.eye = position_;
        camera.target = position_ + direction();
        break;
    }
    camera.projection = settings.projection;
    camera.verticalFov = settings.verticalFov;
    camera.orthoHeight = settings.orthoHeight;
    camera.nearPlane = settings.nearPlane;
    camera.farPlane = settings.farPlane;
    return camera;
}

FrameState scriptedRoamingFrame(std::uint64_t number, double seconds) {
    FrameState frame;
    frame.number = number;
    frame.simulationSeconds = seconds;
    const float phase = labPhase(seconds);
    const Vec3 feet = labPosition(phase);
    const Vec3 pace{3.12F * std::cos(phase), 0, -2.613F * std::sin(phase)};
    const float heading = std::atan2(pace.x, pace.z);
    frame.objects.push_back({501, ObjectType::player, {feet, {0, heading, 0}}, pace,
                             AnimationState{"walk", seconds}, true, {}, {}});
    return frame;
}

CameraState scriptedRoamingCamera(double seconds) {
    const auto follow = labPosition(labPhase(seconds)) * 0.18F;
    return {labEye + follow, labTarget + follow};
}

DemoPresentation::DemoPresentation(const SpriteAtlas& atlas, TextureId texture) :
    atlas_(atlas), texture_(texture), solid_(atlas.uv(static_cast<unsigned>(atlas.frames.size() - 1))),
    sideActors_{{{ObjectType::player, &atlas.actors.at("player")}, {ObjectType::enemy, &atlas.actors.at("patrol")}}},
    roamingActors_{{{ObjectType::player, &atlas.actors.at("roamer")}}} {}

void DemoPresentation::advance(const FrameState& platformer, const CameraState& sideCamera, const CameraState& roamingCamera) {
    sideAnimation_.advance(platformer, sideCamera, sideActors_);
    roamingAnimation_.advance(scriptedRoamingFrame(platformer.number, platformer.simulationSeconds), roamingCamera, roamingActors_);
}

void DemoPresentation::reset() noexcept {
    sideAnimation_.reset();
    roamingAnimation_.reset();
}

void DemoPresentation::actors(RenderScene& scene, const FrameState& previous, const FrameState& current, float alpha,
                              const PresentationSettings& settings, bool lab, bool includeEnemies) const {
    const auto bindings = lab ? std::span<const SpriteBinding>(roamingActors_) : std::span<const SpriteBinding>(sideActors_);
    const auto& animator = lab ? roamingAnimation_ : sideAnimation_;
    const double time = std::lerp(previous.simulationSeconds, current.simulationSeconds, static_cast<double>(alpha));
    for (const auto& object : current.objects) {
        const auto binding = std::ranges::find(bindings, object.type, &SpriteBinding::type);
        if (!object.visible || binding == bindings.end() || (!includeEnemies && object.type == ObjectType::enemy)) { continue; }
        auto sprite = animator.sample(object, *binding->definition, atlas_, texture_, scene.camera, time);
        sprite.position = interpolatePosition(previous, current, object, alpha);
        sprite.billboard = settings.billboard.value_or(sprite.billboard);
        sprite.style = settings.style;
        scene.sprites.push_back(sprite);
    }
}

RenderScene DemoPresentation::compose(const FrameState& previous, const FrameState& current, float alpha,
                                      const PresentationSettings& settings, const CameraState& camera,
                                      std::optional<CharacterMode> characters) const {
    alpha = presentationAlpha(previous, current, alpha);
    const auto mode = characters.value_or(settings.mode == PresentationMode::meshes ? CharacterMode::meshes : CharacterMode::sprites);
    const auto wantMesh = [&](const MeshInstance& mesh) {
        if (!mesh.source || mode == CharacterMode::sprites) { return false; }
        const auto object = std::ranges::find(current.objects, mesh.source, &ObjectState::id);
        if (object == current.objects.end()) { return false; }
        return (object->type == ObjectType::player && mode == CharacterMode::meshes) || object->type == ObjectType::enemy;
    };
    if (settings.mode == PresentationMode::roaming) {
        return roaming(scriptedRoamingFrame(previous.number, previous.simulationSeconds),
                       scriptedRoamingFrame(current.number, current.simulationSeconds), alpha, settings, camera, mode);
    }
    if (settings.mode == PresentationMode::flat) {
        auto scene = flat(previous, current, alpha, settings.pixels);
        scene.camera = camera;
        const std::size_t first = scene.sprites.size();
        if (mode != CharacterMode::meshes) { actors(scene, previous, current, alpha, settings, false, mode == CharacterMode::sprites); }
        if (mode != CharacterMode::sprites) {
            const auto built = reconstructPlatformer(previous, current, alpha);
            std::ranges::copy_if(built.meshes, std::back_inserter(scene.meshes), wantMesh);
        }
        const float xCamera = current.camera ? std::lerp(previous.camera.value_or(*current.camera).target.x,
            current.camera->target.x, alpha) : 0;
        const float h = static_cast<float>(scene.pixels.height), w = static_cast<float>(scene.pixels.width);
        const float scale = h / 7.4F;
        for (auto i = first; i < scene.sprites.size(); ++i) {
            auto& sprite = scene.sprites[i];
            sprite.space = SpriteSpace::screen;
            sprite.position = {w * 0.43F + (sprite.position.x - xCamera) * scale, h * 0.76F - sprite.position.y * scale, 0};
            sprite.size = {sprite.size.x * scale, sprite.size.y * scale};
        }
        return scene;
    }
    auto scene = reconstructPlatformer(previous, current, alpha, mode != CharacterMode::sprites);
    if (mode == CharacterMode::mixed && current.player && current.player->object) {
        std::erase_if(scene.meshes, [&](const auto& mesh) { return mesh.source == current.player->object; });
    }
    scene.camera = camera;
    scene.pixels = settings.pixels;
    if (mode != CharacterMode::meshes) { actors(scene, previous, current, alpha, settings, false, mode == CharacterMode::sprites); }
    if (settings.mode == PresentationMode::hybrid) {
        // An upright signal post in front of the traversal plane demonstrates partial depth occlusion.
        scene.meshes.push_back({Primitive::box, {{7.48F, 0.82F, 0.68F}, {}, {0.22F, 1.64F, 0.22F}},
                               {{0.05F, 0.13F, 0.15F}}, {}});
        scene.meshes.push_back({Primitive::box, {{7.48F, 1.68F, 0.70F}, {}, {0.32F, 0.20F, 0.31F}},
                               {{0.31F, 0.88F, 0.64F}, 0, 0.8F}, {}});
    }
    return scene;
}

RenderScene DemoPresentation::flat(const FrameState& previous, const FrameState& current, float alpha, PixelSettings pixels) const {
    RenderScene scene;
    scene.pixels = pixels;
    scene.clearColor = {0.033F, 0.060F, 0.11F};
    const float w = static_cast<float>(pixels.width), h = static_cast<float>(pixels.height);
    const float scale = h / 7.4F;
    const float cameraX = current.camera ? std::lerp(previous.camera.value_or(*current.camera).target.x,
        current.camera->target.x, alpha) : 0;
    const auto x = [=](float world) { return w * 0.43F + (world - cameraX) * scale; };
    const auto y = [=](float world) { return h * 0.76F - world * scale; };
    const auto rect = [&](Vec2 pos, Vec2 size, std::array<float, 4> tint, std::optional<ObjectId> source = {}) {
        auto sprite = flatRect(texture_, solid_, pos, size, tint);
        sprite.source = source;
        scene.sprites.push_back(sprite);
    };
    rect({0, h * 0.53F}, {w, h * 0.47F}, {0.044F, 0.095F, 0.14F, 1});
    for (int i = 0; i < 16; ++i) {
        const float bx = (static_cast<float>(i) - 4) * w * 0.12F - cameraX * 3.0F;
        const float bh = h * (0.07F + 0.02F * static_cast<float>((i * 11) % 7));
        rect({bx, h * 0.61F - bh}, {w * 0.13F, bh}, {0.067F, 0.123F, 0.18F, 1});
    }
    for (const auto& object : current.objects) {
        if (!object.visible) { continue; }
        const auto point = interpolatePosition(previous, current, object, alpha);
        if (object.type == ObjectType::platform) {
            const auto size = object.transform.scale;
            const float top = y(point.y + size.y * 0.5F), left = x(point.x - size.x * 0.5F);
            rect({left, top}, {size.x * scale, size.y * scale}, {0.055F, 0.19F, 0.19F, 1}, object.id);
            rect({left, top}, {size.x * scale, std::max(2.0F, scale * 0.09F)}, {0.18F, 0.55F, 0.44F, 1}, object.id);
        } else if (object.type == ObjectType::collectible) {
            auto crystal = flatRect(texture_, solid_, {x(point.x), y(point.y)}, {scale * 0.33F, scale * 0.33F}, {1, 0.73F, 0.1F, 1});
            crystal.pivot = {0.5F, 0.5F};
            crystal.roll = pi * 0.25F;
            crystal.source = object.id;
            scene.sprites.push_back(crystal);
        }
    }
    return scene;
}

RenderScene DemoPresentation::roaming(const FrameState& previous, const FrameState& current, float alpha,
                                      const PresentationSettings& settings, const CameraState& camera, CharacterMode characters) const {
    RenderScene scene{camera, {0.041F, 0.077F, 0.127F}, {}, {}, settings.pixels};
    const auto box = [&](Vec3 center, Vec3 dimensions, Material material) {
        scene.meshes.push_back({Primitive::box, {center, {}, dimensions}, material, {}});
    };
    constexpr Material floor{{0.076F, 0.14F, 0.19F}, 0.18F};
    constexpr Material grid{{0.14F, 0.25F, 0.29F}};
    constexpr Material wall{{0.17F, 0.28F, 0.34F}, 0.12F};
    constexpr Material cap{{0.18F, 0.47F, 0.43F}};
    constexpr Material lamp{{0.23F, 0.83F, 0.70F}, 0, 0.85F};
    box({0, -0.3F, 0}, {12.4F, 0.60F, 10.4F}, floor);
    for (int i = -5; i <= 5; ++i) {
        const auto p = static_cast<float>(i);
        box({p, 0.005F, 0}, {0.016F, 0.01F, 10.0F}, grid);
        if (i != 5 && i != -5) { box({0, 0.005F, p}, {12.0F, 0.01F, 0.016F}, grid); }
    }
    for (const auto& [center, dimensions] : std::array<std::pair<Vec3, Vec3>, 5>{{
        {{-2.7F, 0.72F, -0.30F}, {0.43F, 1.44F, 4.0F}},
        {{0.76F, 0.81F, -2.14F}, {3.75F, 1.62F, 0.42F}},
        {{2.75F, 0.59F, 1.08F}, {0.44F, 1.18F, 2.60F}},
        {{-0.65F, 0.48F, 1.35F}, {2.1F, 0.96F, 0.38F}},
        {{0.4F, 0.43F, 4.72F}, {9.7F, 0.86F, 0.41F}},
    }}) {
        box(center, dimensions, wall);
        box({center.x, center.y * 2 + 0.04F, center.z}, {dimensions.x + 0.08F, 0.12F, dimensions.z + 0.07F}, cap);
    }
    for (const float sx : {-1.0F, 1.0F}) {
        for (const float sz : {-1.0F, 1.0F}) {
            box({sx * 5.56F, 0.53F, sz * 4.38F}, {0.22F, 1.06F, 0.22F}, wall);
            box({sx * 5.56F, 1.10F, sz * 4.38F}, {0.37F, 0.12F, 0.37F}, lamp);
        }
    }
    if (characters != CharacterMode::meshes) { actors(scene, previous, current, alpha, settings, true); }
    else {
        const auto built = reconstructPlatformer(previous, current, alpha);
        std::ranges::copy_if(built.meshes, std::back_inserter(scene.meshes), [](const auto& mesh) { return mesh.source.has_value(); });
    }
    // Small screen-facing beacons exercise transparent world sprites alongside the upright actor.
    for (const float z : {-3.5F, 2.7F}) {
        SpriteInstance beacon;
        beacon.texture = texture_;
        beacon.uv = solid_;
        beacon.position = {5.1F, 0.8F, z};
        beacon.pivot = {0.5F, 0.5F};
        beacon.size = {0.24F, 0.24F};
        beacon.roll = pi / 4;
        beacon.billboard = Billboard::screenFacing;
        beacon.style = {settings.style.filter, SpriteBlend::alpha, false, 0};
        beacon.tint = {0.25F, 0.95F, 0.78F, 0.64F};
        scene.sprites.push_back(beacon);
    }
    return scene;
}

}  // namespace mrr
