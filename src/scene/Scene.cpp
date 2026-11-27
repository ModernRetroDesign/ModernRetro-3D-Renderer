#include <ModernRetro3dRenderer/Scene.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>

namespace mrr {
void validateMaterial(const Material& material) {
    validateEnvironment(material.environment);
    const auto range=[](float v,float lo,float hi) { return std::isfinite(v) && v>=lo && v<=hi; };
    for(const auto color:{material.color,material.emissiveColor}) {
        if(!range(color.x,0,8) || !range(color.y,0,8) || !range(color.z,0,8)) {
            throw std::invalid_argument("Invalid material color");
        }
    }
    if(!range(material.metallic,0,1) || !range(material.roughness,0,1) || !range(material.occlusion,0,1) ||
        !range(material.normalScale,0,4) || !range(material.opacity,0,1) || !range(material.alphaCutoff,0,1) ||
        !range(material.emission,0,50) || !range(material.emissionPulse,0,20) || static_cast<unsigned>(material.alpha)>2 ||
        !range(material.uvScale.x,.01F,64) || !range(material.uvScale.y,.01F,64) ||
        !range(material.uvOffset.x,-64,64) || !range(material.uvOffset.y,-64,64)) {
        throw std::invalid_argument("Invalid material parameters");
    }
}
namespace {

constexpr Vec3 sky{0.048F, 0.075F, 0.14F};
constexpr Material ground{{0.065F, 0.16F, 0.18F}, 0.15F};
constexpr Material platformTop{{0.11F, 0.40F, 0.35F}, 0.13F};
constexpr Material frame{{0.045F, 0.095F, 0.12F}};
constexpr Material signal{{0.27F, 0.80F, 0.61F}, 0, 0.85F};
constexpr Material orange{{0.90F, 0.28F, 0.055F}, 0.07F};
constexpr Material visor{{0.027F, 0.055F, 0.09F}};
constexpr Material eye{{0.52F, 0.93F, 0.93F}, 0, 1};

Vec3 mix(Vec3 a, Vec3 b, float t) {
    return {std::lerp(a.x, b.x, t), std::lerp(a.y, b.y, t), std::lerp(a.z, b.z, t)};
}

void box(RenderScene& scene, Vec3 at, Vec3 size, Material material,
         std::optional<ObjectId> source = {}, float yaw = 0) {
    scene.meshes.push_back({Primitive::box, {at, {0, yaw, 0}, size}, material, source});
}

void addPlatform(RenderScene& scene, const ObjectState& object, Vec3 center) {
    const auto size = object.transform.scale;
    const float top = center.y + size.y * 0.5F;
    box(scene, center, size, ground, object.id);
    box(scene, {center.x, top - 0.055F, center.z}, {size.x, 0.11F, size.z + 0.04F},
        platformTop, object.id);

    const float front = center.z + size.z * 0.5F + 0.012F;
    const auto panels = std::max(1, static_cast<int>(size.x / 1.4F));
    const float spacing = size.x / static_cast<float>(panels);
    for (int i = 0; i < panels; ++i) {
        const float x = center.x - size.x * 0.5F + (static_cast<float>(i) + 0.5F) * spacing;
        box(scene, {x, top - 0.20F, front}, {spacing * 0.8F, 0.12F, 0.04F}, frame);
        box(scene, {x + spacing * 0.26F, top - 0.20F, front + 0.026F}, {0.12F, 0.028F, 0.03F}, signal);
    }
}

void addPlayer(RenderScene& scene, const ObjectState& object, Vec3 feet, double seconds) {
    const float yaw = std::copysign(0.36F, object.transform.rotation.y);
    const float swing = object.animation && object.animation->clip == "walk"
        ? 0.14F * std::sin(static_cast<float>(seconds) * 20.0F) : 0;
    const auto part = [&](Vec3 offset, Vec3 size, Material color) {
        const float c = std::cos(yaw), s = std::sin(yaw);
        box(scene, {feet.x + c * offset.x + s * offset.z, feet.y + offset.y,
                    feet.z - s * offset.x + c * offset.z}, size, color, object.id, yaw);
    };
    part({0, 0.42F, 0}, {0.44F, 0.42F, 0.30F}, orange);
    part({0, 0.84F, 0}, {0.50F, 0.40F, 0.39F}, orange);
    part({0, 0.86F, 0.195F}, {0.41F, 0.17F, 0.032F}, visor);
    part({-0.095F, 0.87F, 0.214F}, {0.055F, 0.067F, 0.018F}, eye);
    part({0.095F, 0.87F, 0.214F}, {0.055F, 0.067F, 0.018F}, eye);
    part({-0.12F, 0.105F + std::max(swing, 0.0F), swing}, {0.16F, 0.21F, 0.29F}, frame);
    part({0.12F, 0.105F - std::min(swing, 0.0F), -swing}, {0.16F, 0.21F, 0.29F}, frame);
    part({-0.29F, 0.44F, -swing}, {0.12F, 0.27F, 0.20F}, orange);
    part({0.29F, 0.44F, swing}, {0.12F, 0.27F, 0.20F}, orange);
    part({0.15F, 1.10F, 0}, {0.045F, 0.20F, 0.045F}, frame);
    part({0.15F, 1.22F, 0}, {0.083F, 0.075F, 0.076F}, eye);
}

void addEnemy(RenderScene& scene, const ObjectState& object, Vec3 feet, double seconds) {
    constexpr Material shell{{0.34F, 0.15F, 0.38F}, 0.10F};
    constexpr Material lamp{{1.0F, 0.13F, 0.32F}, 0, 0.95F};
    const float bounce = 0.06F * std::abs(std::sin(static_cast<float>(seconds) * 12.0F));
    const float y = feet.y + bounce + 0.43F;
    box(scene, {feet.x, y, feet.z}, {0.77F, 0.48F, 0.58F}, shell, object.id);
    box(scene, {feet.x, y + 0.01F, feet.z + 0.31F}, {0.51F, 0.18F, 0.06F}, visor, object.id);
    box(scene, {feet.x + 0.08F, y + 0.02F, feet.z + 0.35F}, {0.24F, 0.052F, 0.025F}, lamp, object.id);
    box(scene, {feet.x - 0.28F, y - 0.31F, feet.z}, {0.24F, 0.23F, 0.62F}, frame, object.id);
    box(scene, {feet.x + 0.28F, y - 0.31F, feet.z}, {0.24F, 0.23F, 0.62F}, frame, object.id);
}

void addBackdrop(RenderScene& scene) {
    constexpr Material terrain{{0.044F, 0.080F, 0.12F}, 0.08F};
    constexpr Material ridge{{0.105F, 0.16F, 0.25F}};
    constexpr Material moon{{0.65F, 0.43F, 0.23F}, 0, 0.85F};
    box(scene, {14, -1.12F, -2}, {85, 0.12F, 32}, terrain);
    for (int i = 0; i < 13; ++i) {
        const float x = -13.0F + static_cast<float>(i) * 4.6F;
        const float height = 0.95F + 0.31F * static_cast<float>((i * 17) % 9);
        const float z = -7.0F - static_cast<float>(i % 3) * 2.6F;
        box(scene, {x, height * 0.5F - 1, z}, {4.1F, height, 2.8F}, ridge, {}, 0.16F);
        box(scene, {x, height - 0.94F, z}, {2.35F, 0.12F, 1.8F}, terrain, {}, 0.16F);
    }
    scene.meshes.push_back({Primitive::crystal, {{14, 8.0F, -24}, {}, {4.8F, 4.8F, 4.8F}}, moon, {}});
}

}  // namespace

float presentationAlpha(const FrameState& previous, const FrameState& current, float alpha) {
    // A reset or skipped stream frame breaks interpolation continuity.
    const bool consecutive = current.number > previous.number && current.number - previous.number == 1;
    return consecutive ? std::clamp(alpha, 0.0F, 1.0F) : 1;
}

Vec3 interpolatePosition(const FrameState& previous, const FrameState& current, const ObjectState& object, float alpha) {
    const auto position = object.transform.position;
    if (alpha >= 1 || !object.id) { return position; }
    const auto sameId = [&](const ObjectState& candidate) { return candidate.id == object.id; };
    const auto match = std::ranges::find_if(previous.objects, sameId);
    if (match != previous.objects.end() && match->visible && match->type == object.type && match->poseRevision == object.poseRevision &&
        std::none_of(std::next(match), previous.objects.end(), sameId) &&
        std::ranges::count_if(current.objects, sameId) == 1) {
        return mix(match->transform.position, position, alpha);
    }
    return position;
}

CameraState interpolateCamera(const FrameState& previous, const FrameState& current, float alpha) {
    auto camera = current.camera.value_or(CameraState{{2, 4, 9}, {0, 1, 0}});
    if (current.camera && previous.camera && current.camera->projection == previous.camera->projection) {
        const auto blend = presentationAlpha(previous, current, alpha);
        camera.eye = mix(previous.camera->eye, camera.eye, blend);
        camera.target = mix(previous.camera->target, camera.target, blend);
    }
    return camera;
}

RenderScene reconstructPlatformer(const FrameState& previous, const FrameState& current, float alpha, bool meshCharacters) {
    alpha = presentationAlpha(previous, current, alpha);
    RenderScene scene{interpolateCamera(previous, current, alpha), sky, {}, {}, {}};
    const double seconds = std::lerp(previous.simulationSeconds, current.simulationSeconds, static_cast<double>(alpha));
    scene.meshes.reserve(130);
    addBackdrop(scene);
    for (const auto& object : current.objects) {
        if (!object.visible) { continue; }
        Vec3 position = interpolatePosition(previous, current, object, alpha);
        switch (object.type) {
        case ObjectType::platform: addPlatform(scene, object, position); break;
        case ObjectType::player: if (meshCharacters) { addPlayer(scene, object, position, seconds); } break;
        case ObjectType::enemy: if (meshCharacters) { addEnemy(scene, object, position, seconds); } break;
        case ObjectType::collectible:
            position.y += 0.08F * std::sin(static_cast<float>(seconds) * 4.5F);
            scene.meshes.push_back({Primitive::crystal,
                {position, {0, static_cast<float>(seconds) * 1.8F, 0}, {0.48F, 0.64F, 0.48F}},
                {{1, 0.69F, 0.10F}, 0, 0.45F}, object.id});
            break;
        default: break;
        }
    }
    return scene;
}

}  // namespace mrr
