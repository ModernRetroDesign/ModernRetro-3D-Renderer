#include "ArenaState.hpp"

#include <algorithm>

namespace mrr {
using namespace arena;
namespace {
constexpr float shotRadius = 0.10F;
Vec3 chest(const Actor& actor) { return actor.feet + Vec3{0, actor.shape.height * 0.64F, 0}; }
}

void Mock3D::State::emit(GameplayEventType type, ObjectId actor, Vec3 position, std::optional<ObjectId> target) {
    events.push_back({type, actor, nextEvent++, target, position});
}

void Mock3D::State::damage(Actor& target, ObjectId source) {
    if (!target.health || target.invulnerable) { return; }
    --target.health;
    target.hurt = 14;
    target.invulnerable = target.kind == ActorKind::player ? 44 : 12;
    emit(GameplayEventType::damage, source, chest(target), target.id);
    if (!target.health) {
        target.ai = AiState::dead;
        target.velocity = {};
        target.attackBounds.reset();
        emit(GameplayEventType::death, target.id, chest(target), source);
    }
}

bool Mock3D::State::lineOfSight(Vec3 from, Vec3 to) const {
    bool clear = true;
    solids().visit([&](const Bounds& bounds) { if (clear && segmentImpact(from, to, bounds)) { clear = false; } });
    return clear;
}

void Mock3D::State::melee(Actor& actor, bool hostile) {
    actor.cooldown = hostile ? 66 : 24;
    actor.attack = 15;
    const auto front = facing(actor);
    const auto impact = chest(actor) + front * (hostile ? 0.66F : 0.83F);
    actor.attackBounds = centeredBounds(impact, {0.63F, 0.62F, 0.63F});
    emit(GameplayEventType::melee, actor.id, impact);
    const auto hit = [&](Actor& target) {
        if (target.health && overlaps(*actor.attackBounds, target.bounds()) &&
            dot(front, horizontal(target.feet - actor.feet)) >= -0.05F && lineOfSight(chest(actor), chest(target))) {
            damage(target, actor.id);
        }
    };
    if (hostile) { hit(player); }
    else { for (auto& enemy : enemies) { hit(enemy); } }
}

void Mock3D::State::fire(Actor& actor, bool hostile, Vec3 target) {
    actor.cooldown = hostile ? (actor.kind == ActorKind::flying ? 98 : 84) : 22;
    actor.attack = 13;
    actor.attackBounds.reset();
    const auto origin = chest(actor);
    const auto direction = unit(target - origin);
    if (dot(direction, direction) == 0) { return; }
    const auto id = nextObject++;
    shots.push_back({id, actor.id, hostile, origin, direction * (hostile ? 7.6F : 15.2F)});
    emit(GameplayEventType::projectileFired, actor.id, origin, id);
}

void Mock3D::State::processProjectiles() {
    for (auto& shot : shots) {
        const auto end = shot.position + shot.velocity * dt;
        std::optional<float> nearest;
        Actor* struck = nullptr;
        solids().visit([&](const Bounds& box) {
            if (const auto hit = segmentImpact(shot.position, end, expanded(box, shotRadius));
                hit && (!nearest || *hit < *nearest)) { nearest = hit; }
        });
        const auto testActor = [&](Actor& actor) {
            if (!actor.health) { return; }
            if (const auto hit = segmentImpact(shot.position, end, expanded(actor.bounds(), shotRadius));
                hit && (!nearest || *hit < *nearest)) {
                nearest = hit;
                struck = &actor;
            }
        };
        if (shot.hostile) { testActor(player); }
        else { for (auto& enemy : enemies) { testActor(enemy); } }
        if (struck) { damage(*struck, shot.owner); }
        shot.ttl = nearest ? 0 : shot.ttl - 1;
        shot.position = end;
    }
    std::erase_if(shots, [](const Projectile& shot) { return !shot.ttl; });
}

void Mock3D::State::moveEnemy(Actor& enemy) {
    const auto toPlayer = player.feet - enemy.feet;
    const auto flat = horizontal(toPlayer);
    const auto distance = std::sqrt(dot(flat, flat));
    const bool flying = enemy.kind == ActorKind::flying;
    const bool ranged = enemy.kind == ActorKind::ranged;
    const float range = flying ? tuning.flyingDetection : ranged ? tuning.rangedDetection : tuning.patrolDetection;
    const bool detects = player.health && distance <= range && std::abs(toPlayer.y) < (flying ? 4.0F : 2.8F);
    enemy.ai = AiState::patrol;
    Vec3 drive;
    if (detects) {
        const auto direction = unit(flat);
        face(enemy, direction);
        if (flying) {
            const auto tangent = Vec3{-direction.z, 0, direction.x};
            drive = tangent * 1.72F + direction * std::clamp((distance - 3.0F) * 0.7F, -1.5F, 1.5F);
            enemy.ai = AiState::circle;
        } else if (ranged) {
            if (distance < 3.2F) { drive = direction * -1.9F; enemy.ai = AiState::retreat; }
            else if (distance > 5.8F) { drive = direction * 1.9F; enemy.ai = AiState::approach; }
            else { enemy.ai = AiState::attack; }
        } else if (distance > 1.06F) {
            drive = direction * 2.1F;
            enemy.ai = AiState::approach;
        }

        if (!enemy.cooldown && (flying || ranged) && distance < (flying ? 5.6F : 8.0F) &&
            lineOfSight(chest(enemy), chest(player))) {
            fire(enemy, true, chest(player));
        }
        if (!enemy.cooldown && !flying && !ranged && distance < 1.24F && std::abs(toPlayer.y) < 0.75F &&
            lineOfSight(chest(enemy), chest(player))) { melee(enemy, true); }
        if (enemy.attack) { enemy.ai = AiState::attack; }
    } else {
        auto waypoint = enemy.home + Vec3{enemy.returning ? -1.25F : 1.25F, 0, 0};
        if (dot(horizontal(waypoint - enemy.feet), horizontal(waypoint - enemy.feet)) < 0.09F) {
            enemy.returning = !enemy.returning;
            waypoint.x = enemy.home.x + (enemy.returning ? -1.25F : 1.25F);
        }
        drive = unit(horizontal(waypoint - enemy.feet)) * 1.26F;
        face(enemy, drive);
    }
    const auto horizontalVelocity = toward(horizontal(enemy.velocity), drive, 16.0F * dt);
    enemy.velocity.x = horizontalVelocity.x;
    enemy.velocity.z = horizontalVelocity.z;
    if (flying) {
        const auto phase = static_cast<float>(frame % 240) * (6.2831853F / 240);
        const float altitude = enemy.home.y + 0.58F * std::sin(phase) + (detects ? std::min(0.65F, player.feet.y * 0.4F) : 0);
        enemy.velocity.y = std::clamp((altitude - enemy.feet.y) * 2.6F, -2.0F, 2.0F);
    } else { enemy.velocity.y -= tuning.gravity * dt; }
    enemy.grounded = move(solids(), enemy.shape, enemy.feet, enemy.velocity, dt, contacts);
    if (enemy.feet.y < -7) {
        enemy.health = 0;
        enemy.ai = AiState::dead;
        enemy.velocity = {};
        emit(GameplayEventType::death, enemy.id, enemy.feet);
    }
}

}  // namespace mrr
