#include "ArenaCollision.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace mrr {

std::optional<float> segmentImpact(Vec3 start, Vec3 end, const Bounds& box) {
    float entry = 0, exit = 1;
    for (const auto axis : {&Vec3::x, &Vec3::y, &Vec3::z}) {
        const float ray = end.*axis - start.*axis;
        if (std::abs(ray) < 1e-6F) {
            if (start.*axis < box.min.*axis || start.*axis > box.max.*axis) { return {}; }
            continue;
        }
        const float a = (box.min.*axis - start.*axis) / ray, b = (box.max.*axis - start.*axis) / ray;
        entry = std::max(entry, std::min(a, b));
        exit = std::min(exit, std::max(a, b));
        if (entry > exit) { return {}; }
    }
    return entry;
}

namespace arena {
namespace {
constexpr float epsilon = 0.0001F;

bool sweep(const Solids& solids, CharacterShape shape, Vec3& feet, Vec3& velocity, float dt, float Vec3::* axis) {
    const float requested = velocity.*axis * dt;
    if (requested == 0) { return false; }
    const auto actor = body(feet, shape);
    float movement = requested;
    bool collided = false;
    solids.visit([&](const Bounds& box) {
        for (const auto other : {&Vec3::x, &Vec3::y, &Vec3::z}) {
            if (other == axis) { continue; }
            if (actor.max.*other <= box.min.*other + epsilon || actor.min.*other >= box.max.*other - epsilon) { return; }
        }
        if (requested > 0 && actor.max.*axis <= box.min.*axis + epsilon) {
            const float gap = std::max(0.0F, box.min.*axis - actor.max.*axis);
            if (gap <= movement) { movement = gap; collided = true; }
        } else if (requested < 0 && actor.min.*axis >= box.max.*axis - epsilon) {
            const float gap = std::min(0.0F, box.max.*axis - actor.min.*axis);
            if (gap >= movement) { movement = gap; collided = true; }
        }
    });
    feet.*axis += movement;
    if (collided) { velocity.*axis = 0; }
    return collided;
}
}  // namespace

bool move(const Solids& solids, CharacterShape shape, Vec3& feet, Vec3& velocity, float dt, unsigned& contacts) {
    contacts += sweep(solids, shape, feet, velocity, dt, &Vec3::x);
    contacts += sweep(solids, shape, feet, velocity, dt, &Vec3::z);
    const bool downward = velocity.y < 0;
    const bool hit = sweep(solids, shape, feet, velocity, dt, &Vec3::y);
    contacts += hit;
    return hit && downward;
}

std::optional<float> groundBelow(const Solids& solids, Vec3 feet) {
    std::optional<float> height;
    solids.visit([&](const Bounds& box) {
        if (feet.x >= box.min.x && feet.x <= box.max.x && feet.z >= box.min.z && feet.z <= box.max.z &&
            box.max.y <= feet.y + epsilon && (!height || box.max.y > *height)) { height = box.max.y; }
    });
    return height;
}

}  // namespace arena
}  // namespace mrr
