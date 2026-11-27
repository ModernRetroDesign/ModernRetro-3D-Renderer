#pragma once

#include <ModernRetro3dRenderer/Camera.hpp>
#include <ModernRetro3dRenderer/EnhancedSprite.hpp>
#include <ModernRetro3dRenderer/Text.hpp>
#include <ModernRetro3dRenderer/EnvironmentData.hpp>

#include <filesystem>
#include <functional>
#include <istream>
#include <map>
#include <span>

namespace mrr {

using TextureId = std::uint32_t; // Zero is invalid.
enum class Billboard { screenFacing, upright, fixed };
enum class SpriteSpace { world, screen };
enum class SpriteFilter { nearest, linear };
enum class SpriteBlend { cutout, alpha };
enum class SpriteLighting { unlit, ambient, directional, emissive };
enum class SpriteShadow { none, contact, billboard, proxy };
enum class ShadowProxy { box, crystal };

struct FrameRect { unsigned x, y, width, height; };
struct SpriteUV { float u0{}, v0{}, u1{1}, v1{1}; };
struct SpriteFrame { unsigned index, durationMs; };
struct SpriteTrack { std::vector<SpriteFrame> frames; bool flipX{}, flipY{}; };
struct SpriteClip { bool loop = true; double speed = 1; std::vector<SpriteTrack> directions; Vec2 offset{}; };
struct SpriteDefinition {
    Vec2 size{1, 1}, pivot{0.5F, 1};
    Billboard billboard = Billboard::upright;
    float hysteresisRadians{};
    std::string defaultClip;
    std::map<std::string, SpriteClip, std::less<>> clips;
    float directionOffsetRadians{};
    std::optional<SpriteSizing> sizing;
    std::map<unsigned, SpriteSizing> frameSizing;
};
struct SpriteAtlas {
    std::filesystem::path texture;
    unsigned width{}, height{};
    std::vector<FrameRect> frames;
    std::map<std::string, SpriteDefinition, std::less<>> actors;
    std::optional<BitmapFont> font;
    SpriteUV uv(unsigned index, bool flipX = false, bool flipY = false) const;
};
SpriteAtlas readSpriteAtlas(std::istream& input);
SpriteAtlas loadSpriteAtlas(const std::filesystem::path& path);
unsigned animationFrame(const SpriteClip& clip, unsigned direction, double seconds, std::optional<bool> loop = {});
std::optional<float> viewAngle(const CameraState& camera, Vec3 actor, float yaw);
unsigned selectDirection(float angle, unsigned count, float hysteresis,
                         std::optional<unsigned> previous = {});

struct SpriteStyle {
    SpriteFilter filter = SpriteFilter::nearest;
    SpriteBlend blend = SpriteBlend::cutout;
    bool depthWrite = true;
    float alphaCutoff = 0.5F;
    bool depthTest = true;
    SpriteLighting lighting = SpriteLighting::unlit;
    SpriteShadow shadow = SpriteShadow::none;
    Vec3 proxyScale{.65F, 1.5F, .65F};
    ShadowProxy proxyShape = ShadowProxy::box;
    float shadowGround = 0, shadowSize = 1;
    float emission = 1, shadowOpacity = .35F;
    bool fog = true;
};
struct SpriteInstance {
    TextureId texture{};
    SpriteUV uv;
    Vec3 position;
    Vec2 size{1, 1}, pivot{0.5F, 1}; // Pivot measured from the top left of the frame.
    float yaw{}, pitch{}, roll{};
    Billboard billboard = Billboard::upright;
    SpriteSpace space = SpriteSpace::world;
    SpriteStyle style;
    std::array<float, 4> tint{1, 1, 1, 1}; // Linear RGB and straight alpha.
    bool visible = true;
    std::optional<ObjectId> source;
    std::string_view clip;
    unsigned direction{}, directionCount{1}, frame{};
    bool particle{};
    std::optional<double> animationSeconds, animationDuration;
    std::optional<bool> animationLoop;
    unsigned animationTerminalFrame{};
    float directionHysteresis{};
    Vec2 sourceSize{}, logicalSize{}; // Diagnostic metadata; never collision bounds.
    std::optional<Rect2D> clipRect;
    int layer{};
    EnvironmentMaterial environment;
    std::string artAsset;
};
struct SpritePlane { Vec3 origin, right, down; };
SpritePlane spritePlane(const SpriteInstance& sprite, const CameraState& camera, bool snap);
Matrix spriteTransform(const SpritePlane& plane);
Matrix screenProjection(const PixelSettings& pixels, Viewport viewport, unsigned width, unsigned height);

struct SpriteBinding { ObjectType type; const SpriteDefinition* definition; std::optional<ActorKind> kind{}; };
const SpriteDefinition* spriteDefinitionFor(const ObjectState& object, std::span<const SpriteBinding> bindings);

struct SpriteSelection {
    const SpriteDefinition* definition{};
    std::string_view clip;
    unsigned directions{};
    float rate = 1;
    float facingOffset{};
};
class SpriteAnimator {
public:
    // Advance on the fixed presentation clock. Preparing a display frame never changes the track.
    void advance(const FrameState& frame, const CameraState& camera, std::span<const SpriteBinding> bindings);
    void advance(const FrameState& frame, const CameraState& camera,
                 const std::function<SpriteSelection(const ObjectState&)>& select);
    void reset() noexcept;
    SpriteInstance sample(const ObjectState& object, const SpriteDefinition& definition, const SpriteAtlas& atlas,
                          TextureId texture, const CameraState& camera, double time, SpriteSelection choice = {}) const;

private:
    struct Track {
        const SpriteDefinition* definition{};
        const SpriteClip* clip{};
        double startTime{};
        unsigned direction{};
        unsigned directionCount{};
        unsigned poseRevision{};
    };
    std::map<ObjectId, Track> tracks_;
    std::optional<std::uint64_t> lastFrame_;
};

}  // namespace mrr
