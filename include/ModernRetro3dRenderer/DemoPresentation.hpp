#pragma once

#include <ModernRetro3dRenderer/Scene.hpp>

namespace mrr {

enum class PresentationMode { hybrid, meshes, flat, roaming, arena };
enum class CameraMode { follow, side, fixed, free };
enum class CharacterMode { sprites, meshes, mixed };

struct PresentationSettings {
    PresentationMode mode = PresentationMode::hybrid;
    PixelSettings pixels;
    SpriteStyle style;
    std::optional<Billboard> billboard;
};

struct CameraSettings {
    CameraMode mode = CameraMode::follow;
    Projection projection = Projection::perspective;
    Vec3 followOffset{};
    float verticalFov = 0.72F, orthoHeight = 8.0F, nearPlane = 0.08F, farPlane = 100.0F;
};

class CameraRig {
public:
    CameraState resolve(const CameraSettings& settings, CameraState decoded, bool roaming) const;
    void seedFree(const CameraState& current);
    void moveFree(Vec3 local, Vec2 turn, float seconds);

private:
    Vec3 direction() const;
    Vec3 position_{0, 4, 9};
    float yaw_{}, pitch_{};
};

FrameState scriptedRoamingFrame(std::uint64_t number, double seconds);
CameraState scriptedRoamingCamera(double seconds);

class DemoPresentation {
public:
    DemoPresentation(const SpriteAtlas& atlas, TextureId texture);
    void advance(const FrameState& platformer, const CameraState& sideCamera, const CameraState& roamingCamera);
    RenderScene compose(const FrameState& previous, const FrameState& current, float alpha,
                        const PresentationSettings& settings, const CameraState& camera,
                        std::optional<CharacterMode> characters = {}) const;
    void reset() noexcept;

private:
    void actors(RenderScene& scene, const FrameState& previous, const FrameState& current, float alpha,
                const PresentationSettings& settings, bool roaming, bool includeEnemies = true) const;
    RenderScene flat(const FrameState& previous, const FrameState& current, float alpha, PixelSettings pixels) const;
    RenderScene roaming(const FrameState& previous, const FrameState& current, float alpha,
                        const PresentationSettings& settings, const CameraState& camera, CharacterMode characters) const;
    const SpriteAtlas& atlas_;
    TextureId texture_;
    SpriteUV solid_;
    std::array<SpriteBinding, 2> sideActors_;
    std::array<SpriteBinding, 1> roamingActors_;
    SpriteAnimator sideAnimation_, roamingAnimation_;
};

}  // namespace mrr
