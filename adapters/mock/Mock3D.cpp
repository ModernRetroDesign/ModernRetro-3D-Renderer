#include "ArenaState.hpp"

#include <algorithm>
#include <array>
#include <numbers>
#include <stdexcept>

namespace mrr {
using namespace arena;
namespace {
constexpr ObjectId playerId = 1, checkpointId = 2, switchId = 3, gateId = 4;
constexpr unsigned playerHealth = 6;

void tickTimers(Actor& actor) {
    for (const auto timer : {&Actor::cooldown, &Actor::invulnerable, &Actor::hurt, &Actor::attack, &Actor::land}) {
        if (actor.*timer) { --(actor.*timer); }
    }
    if (!actor.attack) { actor.attackBounds.reset(); }
    if (!actor.health) { ++actor.deadAge; }
}

ActorAction actionOf(const Actor& actor) {
    if (!actor.health) { return ActorAction::death; }
    if (actor.hurt) { return ActorAction::hurt; }
    if (actor.attack) { return ActorAction::attack; }
    if (actor.kind != ActorKind::flying && !actor.grounded) { return actor.velocity.y > 0 ? ActorAction::jump : ActorAction::fall; }
    if (actor.land) { return ActorAction::land; }
    if (dot(horizontal(actor.velocity), horizontal(actor.velocity)) > 0.06F) {
        return actor.running ? ActorAction::run : ActorAction::walk;
    }
    return ActorAction::idle;
}

constexpr std::array clipNames{"idle", "walk", "run", "jump", "fall", "land", "attack", "hurt", "death"};

ObjectState item(ObjectId id, ObjectType type, Vec3 position) {
    return {id, type, {position}, {}, {}, true, {}, {}};
}
}  // namespace

Mock3D::State::State(ArenaLayout definition, RoamingTuning parameters) : layout(std::move(definition)), tuning(parameters),
    terrain(std::make_shared<const std::vector<TerrainSolid>>(std::move(layout.terrain))) {
    for (const auto value : {tuning.speed, tuning.runMultiplier, tuning.jumpImpulse, tuning.gravity, tuning.acceleration,
         tuning.deceleration, tuning.airControl, tuning.playerShape.radius, tuning.playerShape.height,
         tuning.patrolDetection, tuning.rangedDetection, tuning.flyingDetection}) {
        if (!std::isfinite(value) || value <= 0) { throw std::invalid_argument("Invalid 3D mock tuning"); }
    }
}

void Mock3D::State::reset() {
    frame = 0;
    nextObject = 10;
    contacts = collected = spawned = 0;
    checkpointReached = gateOpen = false;
    input = {};
    events.clear();
    enemies.clear();
    pickups.clear();
    shots.clear();
    player = {};
    respawn();
    player.poseRevision = 0;
    events.clear();
    for (const auto& enemy : layout.enemies) { spawn(enemy.kind, enemy.position); }
    for (const auto& position : layout.collectibles) { pickups.push_back({nextObject++, position, false}); }
    for (const auto& position : layout.healthPickups) { pickups.push_back({nextObject++, position, true}); }
}

void Mock3D::State::spawn(ActorKind kind, Vec3 position) {
    Actor enemy;
    enemy.id = nextObject++;
    enemy.kind = kind;
    enemy.feet = enemy.home = position;
    enemy.maxHealth = enemy.health = kind == ActorKind::patrol ? 3 : 2;
    enemy.shape = kind == ActorKind::flying ? CharacterShape{0.31F, 0.76F} : CharacterShape{0.31F, 1.05F};
    enemy.grounded = kind != ActorKind::flying && groundBelow(solids(), position) == position.y;
    enemies.push_back(enemy);
}

void Mock3D::State::respawn() {
    const auto revision = player.poseRevision + 1;
    player = {};
    player.id = playerId;
    player.feet = checkpointReached ? *layout.checkpoint : layout.start;
    player.home = player.feet;
    player.shape = tuning.playerShape;
    player.health = player.maxHealth = playerHealth;
    player.yaw = std::numbers::pi_v<float>;
    player.grounded = groundBelow(solids(), player.feet) == player.feet.y;
    player.poseRevision = revision;
    if (frame) {
        player.invulnerable = 75;
        emit(GameplayEventType::respawned, playerId, player.feet);
    }
}

void Mock3D::State::movePlayer() {
    if (!player.health) {
        if (player.deadAge >= 60) { respawn(); }
        return;
    }
    Vec3 axis{input.moveX, 0, input.moveZ};
    if (dot(axis, axis) > 1) { axis = unit(axis); }
    const bool inputMoving = dot(axis, axis) > 0.001F;
    player.running = inputMoving && input.run;
    const float speed = tuning.speed * (player.running ? tuning.runMultiplier : 1);
    const auto desired = axis * speed;
    const float response = (inputMoving ? tuning.acceleration : tuning.deceleration) * (player.grounded ? 1 : tuning.airControl);
    const auto movement = toward(horizontal(player.velocity), desired, response * dt);
    player.velocity.x = movement.x;
    player.velocity.z = movement.z;
    if (inputMoving) { face(player, axis); }
    if (input.jumpPressed && player.grounded) { player.velocity.y = tuning.jumpImpulse; }
    player.velocity.y -= tuning.gravity * dt;
    const bool wasGrounded = player.grounded;
    player.grounded = move(solids(), player.shape, player.feet, player.velocity, dt, contacts);
    if (!wasGrounded && player.grounded) { player.land = 10; }
    if (player.feet.y < -7) {
        player.health = 0;
        player.velocity = {};
        emit(GameplayEventType::death, player.id, player.feet);
        return;
    }
    if (input.attackPressed && !player.cooldown) { melee(player, false); }
    else if (input.shootPressed && !player.cooldown) { fire(player, false, player.feet + facing(player) * 10 + Vec3{0, 0.78F, 0}); }
}

void Mock3D::State::processInteractions() {
    if (!player.health) { return; }
    const auto body = player.bounds();
    for (auto& pickup : pickups) {
        if (pickup.consumed || !overlaps(body, trigger(pickup.position, 0.38F))) { continue; }
        if (pickup.health) {
            if (player.health == player.maxHealth) { continue; }
            player.health = std::min(player.health + 3, player.maxHealth);
        } else { ++collected; }
        pickup.consumed = true;
        emit(pickup.health ? GameplayEventType::healthPickedUp : GameplayEventType::collectiblePickedUp,
             pickup.id, pickup.position, player.id);
    }
    if (!checkpointReached && layout.checkpoint && overlaps(body, trigger(*layout.checkpoint, 0.63F))) {
        checkpointReached = true;
        emit(GameplayEventType::checkpointReached, checkpointId, *layout.checkpoint, player.id);
    }
    if (input.interactPressed && !gateOpen && layout.controlSwitch && layout.gate &&
        overlaps(body, trigger(*layout.controlSwitch, 1.2F))) {
        gateOpen = true;
        emit(GameplayEventType::switchActivated, switchId, *layout.controlSwitch, player.id);
        emit(GameplayEventType::gateOpened, gateId, (layout.gate->min + layout.gate->max) * 0.5F);
    }
}

void Mock3D::State::step() {
    ++frame;
    contacts = 0;
    events.clear();
    tickTimers(player);
    for (auto& enemy : enemies) { tickTimers(enemy); }
    movePlayer();
    for (auto& enemy : enemies) { if (enemy.health) { moveEnemy(enemy); } }
    processProjectiles();
    processInteractions();
    std::erase_if(enemies, [](const Actor& actor) { return !actor.health && actor.deadAge >= 42; });
    if (input.spawnEnemyPressed && enemies.size() < 12) {
        const auto index = spawned++ % 3;
        const auto position = std::array{Vec3{-2, 0, -3}, Vec3{4.2F, 0, -1.5F}, Vec3{-4.1F, 1.8F, 0}}[index];
        spawn(static_cast<ActorKind>(index + 1), position);
    }
    input.jumpPressed = input.attackPressed = input.shootPressed = input.interactPressed = input.spawnEnemyPressed = false;
}

FrameState Mock3D::State::snapshot() const {
    FrameState result;
    result.number = frame;
    result.simulationSeconds = static_cast<double>(frame) / mock3DHz;
    result.player = PlayerState{playerId, player.grounded, collected};
    result.world = WorldState{terrain, contacts, static_cast<unsigned>(shots.size()), gateOpen, checkpointReached};
    result.events = events;
    result.objects.reserve(4 + enemies.size() + pickups.size() + shots.size());
    const auto addActor = [&](const Actor& actor, ObjectType type) {
        const auto action = actionOf(actor);
        auto object = item(actor.id, type, actor.feet);
        object.transform.rotation.y = actor.yaw;
        object.velocity = actor.velocity;
        object.animation = AnimationState{clipNames[static_cast<unsigned>(action)], result.simulationSeconds};
        object.actor = ActorState{actor.kind, action, actor.ai, actor.health, actor.maxHealth, actor.grounded,
                                  groundBelow(solids(), actor.feet), actor.bounds(), actor.attackBounds};
        object.poseRevision = actor.poseRevision;
        result.objects.push_back(std::move(object));
    };
    addActor(player, ObjectType::player);
    for (const auto& enemy : enemies) { addActor(enemy, ObjectType::enemy); }
    for (const auto& pickup : pickups) {
        if (pickup.consumed) { continue; }
        auto object = item(pickup.id, pickup.health ? ObjectType::healthPickup : ObjectType::collectible, pickup.position);
        object.trigger = trigger(pickup.position, 0.38F);
        result.objects.push_back(std::move(object));
    }
    for (const auto& shot : shots) {
        auto object = item(shot.id, ObjectType::projectile, shot.position);
        object.velocity = shot.velocity;
        result.objects.push_back(std::move(object));
    }
    if (layout.checkpoint) {
        auto object = item(checkpointId, ObjectType::checkpoint, *layout.checkpoint);
        object.trigger = trigger(*layout.checkpoint, 0.63F);
        result.objects.push_back(std::move(object));
    }
    if (layout.controlSwitch) {
        auto object = item(switchId, ObjectType::controlSwitch, *layout.controlSwitch);
        object.trigger = trigger(*layout.controlSwitch, 1.2F);
        result.objects.push_back(std::move(object));
    }
    if (layout.gate && !gateOpen) {
        auto object = item(gateId, ObjectType::gate, (layout.gate->min + layout.gate->max) * 0.5F);
        object.transform.scale = layout.gate->max - layout.gate->min;
        result.objects.push_back(std::move(object));
    }
    return result;
}

Mock3D::Mock3D(ArenaLayout layout, RoamingTuning tuning) : state_(std::make_unique<State>(std::move(layout), tuning)) {}
Mock3D::~Mock3D() = default;
bool Mock3D::loaded() const noexcept { return lifecycle_ == Lifecycle::running || lifecycle_ == Lifecycle::paused; }

EmulatorResult<> Mock3D::initialize() {
    if (lifecycle_ != Lifecycle::stopped) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::ready;
    return {};
}
void Mock3D::shutdown() noexcept { lifecycle_ = Lifecycle::stopped; }
EmulatorResult<> Mock3D::loadGame(std::string_view game) {
    if (lifecycle_ != Lifecycle::ready) { return EmulatorError::wrongState; }
    if (game != mock3DGame) { return EmulatorError::unknownGame; }
    lifecycle_ = Lifecycle::running;
    return reset();
}
EmulatorResult<> Mock3D::unloadGame() {
    if (!loaded()) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::ready;
    return {};
}
EmulatorResult<> Mock3D::reset() {
    if (!loaded()) { return EmulatorError::wrongState; }
    state_->reset();
    return {};
}
EmulatorResult<> Mock3D::stepFrame(StepMode mode) {
    if (lifecycle_ != (mode == StepMode::running ? Lifecycle::running : Lifecycle::paused)) { return EmulatorError::wrongState; }
    state_->step();
    return {};
}
EmulatorResult<> Mock3D::setInput(InputState input) {
    if (!loaded()) { return EmulatorError::wrongState; }
    input.moveX = std::isfinite(input.moveX) ? std::clamp(input.moveX, -1.0F, 1.0F) : 0;
    input.moveZ = std::isfinite(input.moveZ) ? std::clamp(input.moveZ, -1.0F, 1.0F) : 0;
    state_->input = input;
    return {};
}
SystemInformation Mock3D::systemInformation() const noexcept {
    return {"mock-arena", mock3DHz, 1, Capability::input | Capability::pause | Capability::singleStep};
}
EmulatorResult<std::uint64_t> Mock3D::frameNumber() const noexcept {
    if (!loaded()) { return EmulatorError::wrongState; }
    return state_->frame;
}
EmulatorResult<> Mock3D::pause() {
    if (lifecycle_ != Lifecycle::running) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::paused;
    return {};
}
EmulatorResult<> Mock3D::resume() {
    if (lifecycle_ != Lifecycle::paused) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::running;
    return {};
}
std::optional<FrameState> Mock3D::decode() const {
    if (!loaded()) { return {}; }
    return state_->snapshot();
}

}  // namespace mrr
