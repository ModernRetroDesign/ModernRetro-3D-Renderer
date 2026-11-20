#pragma once

#include <ModernRetro3dRenderer/DemoPresentation.hpp>

#include <deque>

namespace mrr {

class ProfilePresentation;
struct ArenaVisualSettings {
    CharacterMode mode = CharacterMode::sprites;
    std::map<ObjectId, bool> spriteOverrides;
    bool shadows = true;
    float shadowSize = 1, shadowOpacity = 0.55F;
    bool collisionGuides{};
};
struct ArenaCameraSettings {
    float yaw{}, pitch = 0.48F, distance = 7.1F, smoothing = 13;
    bool avoidWalls = true;
    bool cameraRelativeMovement{};
    std::optional<ObjectId> followTarget;
    Vec2 pitchLimits{0.06F, 1.35F};
    std::optional<Vec2> yawLimits;
};

class ArenaCamera {
public:
    void advance(const FrameState& frame, const ArenaCameraSettings& settings, float dt);
    void clear() noexcept { target_.reset(); }
    CameraState resolve(const CameraRig& rig, const CameraSettings& camera, const ArenaCameraSettings& settings,
                        const FrameState& previous, const FrameState& current, float alpha) const;
private:
    std::optional<Vec3> target_;
    std::optional<ObjectId> targetId_;
    Vec3 previousTarget_;
    unsigned revision_{};
};
Vec3 resolveWorldInput(float x, float z, const CameraState& camera, bool cameraRelative);

class ArenaPresentation {
public:
    explicit ArenaPresentation(const SpriteAtlas* atlas, TextureId texture);
    void advance(const FrameState& frame, const CameraState& camera, const ProfilePresentation* profile = nullptr);
    void reset() noexcept;
    const RenderScene& compose(const FrameState& previous, const FrameState& current, float alpha, const CameraState& camera,
                               const PresentationSettings& settings, const ArenaVisualSettings& visuals,
                               const ProfilePresentation* profile = nullptr);
    const std::deque<GameplayEvent>& recentEvents() const noexcept { return recentEvents_; }
    std::size_t effectCount() const noexcept { return effects_.size(); }
private:
    struct Effect { GameplayEvent event; double start; };
    const SpriteAtlas* atlas_;
    TextureId texture_;
    SpriteUV shadowUv_;
    std::array<SpriteBinding, 4> bindings_{};
    SpriteAnimator animator_;
    std::uint64_t lastEvent_{};
    std::deque<GameplayEvent> recentEvents_;
    std::vector<Effect> effects_;
    std::shared_ptr<const std::vector<TerrainSolid>> terrain_;
    std::vector<MeshInstance> staticMeshes_;
    RenderScene scene_;
};

}  // namespace mrr
