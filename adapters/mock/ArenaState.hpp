#pragma once

#include "ArenaCollision.hpp"

#include <cmath>

namespace mrr::arena {

inline constexpr float dt = 1.0F / mock3DHz;
struct Actor {
    ObjectId id{};
    ActorKind kind{};
    Vec3 feet{}, home{}, velocity{};
    CharacterShape shape;
    float yaw{};
    unsigned health{}, maxHealth{}, cooldown{}, invulnerable{}, hurt{}, attack{}, land{}, deadAge{}, poseRevision{};
    bool grounded{}, running{}, returning{};
    AiState ai = AiState::patrol;
    std::optional<Bounds> attackBounds;
    Bounds bounds() const { return body(feet, shape); }
};
struct Pickup { ObjectId id; Vec3 position; bool health, consumed{}; };
struct Projectile { ObjectId id, owner; bool hostile; Vec3 position, velocity; unsigned ttl = 144; };

inline Vec3 horizontal(Vec3 v) { return {v.x, 0, v.z}; }
inline Vec3 unit(Vec3 v) { const float squared = dot(v, v); return squared > 1e-8F ? v * (1.0F / std::sqrt(squared)) : Vec3{}; }
inline Vec3 facing(const Actor& actor) { return {std::sin(actor.yaw), 0, std::cos(actor.yaw)}; }
inline void face(Actor& actor, Vec3 direction) {
    if (dot(horizontal(direction), horizontal(direction)) > 1e-6F) { actor.yaw = std::atan2(direction.x, direction.z); }
}
inline Vec3 toward(Vec3 value, Vec3 target, float amount) {
    const auto delta = target - value;
    return dot(delta, delta) <= amount * amount ? target : value + unit(delta) * amount;
}
inline Bounds trigger(Vec3 point, float radius) {
    return {point - Vec3{radius, 0.1F, radius}, point + Vec3{radius, 1.2F, radius}};
}

}  // namespace mrr::arena

namespace mrr {

struct Mock3D::State {
    ArenaLayout layout;
    RoamingTuning tuning;
    std::shared_ptr<const std::vector<TerrainSolid>> terrain;
    arena::Actor player;
    std::vector<arena::Actor> enemies;
    std::vector<arena::Pickup> pickups;
    std::vector<arena::Projectile> shots;
    std::vector<GameplayEvent> events;
    InputState input;
    std::uint64_t frame{}, nextEvent = 1;
    ObjectId nextObject = 10;
    unsigned contacts{}, collected{}, spawned{};
    bool checkpointReached{}, gateOpen{};

    State(ArenaLayout definition, RoamingTuning parameters);
    void reset();
    void step();
    void spawn(ActorKind kind, Vec3 position);
    void movePlayer();
    void moveEnemy(arena::Actor& enemy);
    void processInteractions();
    void processProjectiles();
    void respawn();
    void emit(GameplayEventType type, ObjectId actor, Vec3 position, std::optional<ObjectId> target = {});
    void damage(arena::Actor& actor, ObjectId source);
    void melee(arena::Actor& actor, bool hostile);
    void fire(arena::Actor& actor, bool hostile, Vec3 target);
    bool lineOfSight(Vec3 from, Vec3 to) const;
    arena::Solids solids() const { return {*terrain, !gateOpen && layout.gate ? &*layout.gate : nullptr}; }
    FrameState snapshot() const;
};

}  // namespace mrr
