#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mrr {
struct Graphics3DFrame;
struct UIFrameState;
struct ObservedSpriteFrame;

struct Vec3 {
    float x{}, y{}, z{};
    constexpr bool operator==(const Vec3&) const = default;
};
constexpr Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator*(Vec3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
constexpr float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
struct Transform { Vec3 position; Vec3 rotation; Vec3 scale{1, 1, 1}; };
using ObjectId = std::uint64_t;
enum class ObjectType { player, enemy, collectible, platform, other, projectile, healthPickup, gate, checkpoint, controlSwitch };
enum class ActorKind { player, patrol, ranged, flying };
enum class ActorAction { idle, walk, run, jump, fall, land, attack, hurt, death };
enum class AiState { patrol, approach, retreat, circle, attack, dead };
struct Bounds { Vec3 min, max; constexpr bool operator==(const Bounds&) const = default; };
enum class TerrainKind { floor, wall, platform, obstacle };
struct TerrainSolid { Bounds bounds; TerrainKind kind; };
struct ActorState {
    ActorKind kind{};
    ActorAction action{};
    AiState ai{};
    unsigned health{}, maxHealth{};
    bool grounded{};
    std::optional<float> surfaceBelow;
    Bounds bounds;
    std::optional<Bounds> attackBounds;
};
struct AnimationState { std::string clip; double seconds; bool observedClock{}; unsigned directions{}; std::optional<bool> loop; };
struct SpriteState { std::string atlas; unsigned cell; };
struct MeshState { std::string asset; std::optional<std::string> texture = {}; };
struct ObjectState {
    std::optional<ObjectId> id;
    ObjectType type;
    Transform transform;
    std::optional<Vec3> velocity;
    std::optional<AnimationState> animation;
    bool visible = true;
    std::optional<SpriteState> sprite;
    std::optional<MeshState> mesh;
    std::optional<ActorState> actor = {};
    std::optional<Bounds> trigger = {};
    unsigned poseRevision{};
};
struct PlayerState { std::optional<ObjectId> object; bool grounded; unsigned collectibles; };
enum class Projection { perspective, orthographic };
struct CameraState {
    Vec3 eye, target;
    Projection projection = Projection::perspective;
    float verticalFov = 0.72F;
    float orthoHeight = 8.0F;
    float nearPlane = 0.08F;
    float farPlane = 100.0F;
    Vec3 up{0, 1, 0};
};
struct TilemapState {
    Vec3 origin;
    Vec3 cellSize;
    unsigned columns, rows;
    std::vector<std::uint32_t> tiles; // Row-major visual tile IDs.
    Vec3 scrollOffset{}; // Presentation translation for an independently scrolled plane.
    bool operator==(const TilemapState&) const = default;
};
struct GraphicsState { std::vector<TilemapState> tilemaps; };
enum class GameplayEventType {
    collectiblePickedUp, healthPickedUp, melee, projectileFired, damage, death, switchActivated,
    gateOpened, checkpointReached, respawned
};
struct GameplayEvent {
    GameplayEventType type;
    std::optional<ObjectId> object;
    std::uint64_t id{};
    std::optional<ObjectId> target = {};
    Vec3 position{};
};
struct WorldState {
    std::shared_ptr<const std::vector<TerrainSolid>> terrain;
    unsigned collisionContacts{};
    unsigned activeProjectiles{};
    bool gateOpen{}, checkpointReached{};
};
struct FrameState {
    std::uint64_t number{};
    double simulationSeconds{};
    std::vector<ObjectState> objects;
    std::optional<PlayerState> player;
    std::optional<CameraState> camera;
    std::optional<GraphicsState> graphics;
    std::vector<GameplayEvent> events;
    std::optional<WorldState> world = {};
    std::optional<std::uint64_t> sourceFrame{};
    std::optional<std::string> sceneId{};
    std::shared_ptr<const Graphics3DFrame> geometry;
    std::shared_ptr<const UIFrameState> ui;
    std::shared_ptr<const ObservedSpriteFrame> observedSprites;
    std::uint64_t timelineGeneration{}; // Frontend publication epoch; never a native core field.
};

class IStateDecoder {
public:
    virtual ~IStateDecoder() = default;
    virtual std::optional<FrameState> decode() const = 0;
};

}  // namespace mrr
