#include "Mock3D.hpp"

#include <ModernRetro3dRenderer/ArenaPresentation.hpp>

#include <doctest/doctest.h>
#include <algorithm>
#include <cmath>

namespace mrr {
namespace {

ArenaLayout sandbox() {
    ArenaLayout layout;
    layout.start = {};
    layout.terrain.push_back({{{-30, -1, -30}, {30, 0, 30}}, TerrainKind::floor});
    return layout;
}

void start(Mock3D& simulation) {
    REQUIRE(simulation.initialize() == EmulatorResult<>{});
    REQUIRE(simulation.loadGame(mock3DGame) == EmulatorResult<>{});
}

FrameState tick(Mock3D& simulation, InputState input = {}) {
    REQUIRE(simulation.setInput(input) == EmulatorResult<>{});
    REQUIRE(simulation.stepFrame() == EmulatorResult<>{});
    return simulation.decode().value();
}

bool happened(const FrameState& frame, GameplayEventType type) {
    return std::ranges::any_of(frame.events, [=](const GameplayEvent& e) { return e.type == type; });
}

TEST_CASE("3D movement normalizes diagonals and supports running, reversal and air control") {
    Mock3D cardinal(sandbox()), diagonal(sandbox()), runner(sandbox());
    start(cardinal); start(diagonal); start(runner);
    FrameState a, b, c;
    for (int i = 0; i < 50; ++i) {
        a = tick(cardinal, {.moveX = 1});
        b = tick(diagonal, {.moveX = 1, .moveZ = -1});
        c = tick(runner, {.moveZ = -1, .run = true});
    }
    const auto ap = a.objects.front().transform.position, bp = b.objects.front().transform.position;
    CHECK(bp.x > 1);
    CHECK(bp.z < -1);
    CHECK(std::sqrt(dot(bp, bp)) == doctest::Approx(ap.x));
    CHECK(c.objects.front().transform.position.z < -ap.x);
    CHECK(c.objects.front().actor->action == ActorAction::run);
    b = tick(diagonal, {.jumpPressed = true, .moveZ = 1});
    CHECK(b.objects.front().transform.position.y > 0);
    CHECK_FALSE(b.player->grounded);
    for (int i = 0; i < 100; ++i) { b = tick(diagonal, {.moveZ = 1}); }
    CHECK(b.objects.front().velocity->z > 0);
    CHECK(b.player->grounded);
}

TEST_CASE("Swept collision stops at a wall, slides and reports actual platform and floor surfaces") {
    auto layout = sandbox();
    layout.terrain.push_back({{{2, 0, -8}, {2.16F, 3, 8}}, TerrainKind::wall});
    Mock3D wall(layout);
    start(wall);
    FrameState s;
    for (int i = 0; i < 95; ++i) { s = tick(wall, {.moveX = 1, .moveZ = 0.45F}); }
    CHECK(s.objects.front().transform.position.x == doctest::Approx(1.72));
    CHECK(s.objects.front().transform.position.z > 1);
    CHECK(s.world->collisionContacts >= 2);

    layout = sandbox();
    layout.terrain.push_back({{{0.8F, 0, -2}, {4.5F, 0.75F, 2}}, TerrainKind::platform});
    Mock3D platform(layout);
    start(platform);
    tick(platform, {.jumpPressed = true, .moveX = 1});
    float peak = 0;
    bool sawFall = false, landed = false, platformShadow = false;
    for (int i = 0; i < 110; ++i) {
        s = tick(platform, {.moveX = 1});
        const auto& p = s.objects.front();
        peak = std::max(peak, p.transform.position.y);
        sawFall |= p.actor->action == ActorAction::fall;
        landed |= p.actor->grounded && p.transform.position.y == 0.75F;
        platformShadow |= !p.actor->grounded && p.actor->surfaceBelow == 0.75F;
    }
    CHECK(peak > 1.5F);
    CHECK(sawFall);
    CHECK(landed);
    CHECK(platformShadow);
    CHECK(s.player->grounded);
    CHECK(s.objects.front().actor->surfaceBelow == 0);
}

TEST_CASE("Patrol detection, ranged retreat and flying attacks use authoritative positions") {
    auto layout = sandbox();
    layout.enemies = {{ActorKind::patrol, {8, 0, 1}}, {ActorKind::ranged, {2.6F, 0, -0.35F}},
                      {ActorKind::flying, {0, 2.2F, -3}}};
    Mock3D simulation(layout);
    start(simulation);
    const auto first = tick(simulation);
    CHECK(first.objects[1].actor->ai == AiState::patrol);
    CHECK(first.objects[1].velocity->x > 0);
    CHECK(first.objects[2].velocity->x > 0);
    CHECK(happened(first, GameplayEventType::projectileFired));
    const auto airborneShot = std::ranges::find_if(first.objects, [](const ObjectState& o) {
        return o.type == ObjectType::projectile && o.velocity->y < -0.5F;
    });
    REQUIRE(airborneShot != first.objects.end());
    const auto next = tick(simulation);
    const auto sameShot = std::ranges::find(next.objects, airborneShot->id, &ObjectState::id);
    REQUIRE(sameShot != next.objects.end());
    CHECK(sameShot->transform.position.y < airborneShot->transform.position.y);
    CHECK(sameShot->transform.position.z > airborneShot->transform.position.z);
    CHECK(next.objects[3].transform.position.y != first.objects[3].transform.position.y);
    FrameState end;
    for (int i = 0; i < 72; ++i) { end = tick(simulation, {.moveX = 1, .run = true}); }
    CHECK(end.objects[1].actor->ai != AiState::patrol);
}

TEST_CASE("Combat respects cooldowns, damages enemies and retires defeated actors") {
    auto layout = sandbox();
    layout.enemies = {{ActorKind::patrol, {0, 0, -1.15F}}};
    // Walls to either side hold the patrol near its starting lane.
    layout.terrain.push_back({{{0.37F, 0, -1.9F}, {0.75F, 2, -0.60F}}, TerrainKind::wall});
    layout.terrain.push_back({{{-0.75F, 0, -1.9F}, {-0.37F, 2, -0.60F}}, TerrainKind::wall});
    Mock3D simulation(layout);
    start(simulation);
    auto frame = tick(simulation, {.attackPressed = true});
    CHECK(happened(frame, GameplayEventType::melee));
    CHECK(frame.objects.front().actor->attackBounds.has_value());
    CHECK(frame.objects[1].actor->health == 2);
    CHECK_FALSE(happened(tick(simulation, {.shootPressed = true}), GameplayEventType::projectileFired));
    unsigned melee = 1, deaths = 0;
    for (int i = 0; i < 94; ++i) {
        frame = tick(simulation, {.attackPressed = true});
        melee += happened(frame, GameplayEventType::melee);
        deaths += happened(frame, GameplayEventType::death);
    }
    CHECK(melee == 4);
    CHECK(deaths == 1);
    CHECK(frame.objects.size() == 1);
}

TEST_CASE("Player projectiles damage enemies and solid terrain stops the shot") {
    for (const bool wall : {false, true}) {
        CAPTURE(wall);
        auto layout = sandbox();
        layout.enemies = {{ActorKind::ranged, {0, 0, -5}}};
        if (wall) { layout.terrain.push_back({{{-1, 0, -2.8F}, {1, 2, -2.5F}}, TerrainKind::wall}); }
        Mock3D simulation(layout);
        start(simulation);
        auto frame = tick(simulation, {.shootPressed = true});
        REQUIRE(happened(frame, GameplayEventType::projectileFired));
        bool hit = false;
        for (int i = 0; i < 38; ++i) {
            frame = tick(simulation);
            hit |= std::ranges::any_of(frame.events, [](const GameplayEvent& event) {
                return event.type == GameplayEventType::damage && event.object == 1 && event.target == 10;
            });
        }
        CHECK(hit == !wall);
        CHECK(frame.objects[1].actor->health == (wall ? 2 : 1));
    }
}

TEST_CASE("The closed gate blocks movement until the player activates its switch") {
    auto layout = sandbox();
    layout.gate = Bounds{{-2, 0, -2.22F}, {2, 2.4F, -2}};
    layout.controlSwitch = Vec3{0, 0, -0.95F};
    Mock3D simulation(layout);
    start(simulation);
    FrameState frame;
    for (int i = 0; i < 60; ++i) { frame = tick(simulation, {.moveZ = -1}); }
    CHECK(frame.objects.front().transform.position.z == doctest::Approx(-1.72));
    CHECK_FALSE(frame.world->gateOpen);
    frame = tick(simulation, {.moveZ = -1, .interactPressed = true});
    CHECK(happened(frame, GameplayEventType::gateOpened));
    CHECK(std::ranges::none_of(frame.objects, [](const ObjectState& object) { return object.type == ObjectType::gate; }));
    for (int i = 0; i < 25; ++i) { frame = tick(simulation, {.moveZ = -1}); }
    CHECK(frame.objects.front().transform.position.z < -2.8F);
}

TEST_CASE("Pickups, checkpoint, gate, damage and respawn produce unique authoritative events") {
    auto layout = sandbox();
    layout.checkpoint = Vec3{0.30F, 0, 0};
    layout.controlSwitch = Vec3{};
    layout.gate = Bounds{{-2, 0, 2}, {2, 2, 2.25F}};
    layout.collectibles = {{0, 0, 0}};
    layout.healthPickups = {{0, 0, 0}};
    layout.enemies = {{ActorKind::ranged, {0, 0, -5}}};
    Mock3D simulation(layout);
    start(simulation);
    auto frame = tick(simulation, {.interactPressed = true});
    CHECK(frame.world->gateOpen);
    CHECK(happened(frame, GameplayEventType::gateOpened));
    CHECK(happened(frame, GameplayEventType::switchActivated));
    CHECK(happened(frame, GameplayEventType::checkpointReached));
    CHECK(happened(frame, GameplayEventType::collectiblePickedUp));
    CHECK(frame.player->collectibles == 1);
    std::uint64_t last = 0;
    const auto validate = [&](const FrameState& snapshot) {
        for (const auto& event : snapshot.events) { CHECK(event.id > last); last = event.id; }
    };
    validate(frame);
    bool healed = false, respawned = false, damaged = false;
    for (int i = 0; i < 740 && !respawned; ++i) {
        frame = tick(simulation, {.interactPressed = true});
        validate(frame);
        healed |= happened(frame, GameplayEventType::healthPickedUp);
        damaged |= frame.objects[0].actor->health < 6;
        respawned |= happened(frame, GameplayEventType::respawned);
        CHECK_FALSE(happened(frame, GameplayEventType::gateOpened));
    }
    CHECK(healed);
    CHECK(damaged);
    REQUIRE(respawned);
    CHECK(frame.objects[0].actor->health == 6);
    CHECK(frame.objects[0].poseRevision == 1);
    CHECK(frame.objects[0].transform.position == *layout.checkpoint);
    REQUIRE(simulation.reset() == EmulatorResult<>{});
    CHECK(simulation.decode()->number == 0);
    CHECK_FALSE(simulation.decode()->world->gateOpen);
    CHECK(simulation.decode()->player->collectibles == 0);
    validate(tick(simulation, {.interactPressed = true}));
}

TEST_CASE("3D emulator lifecycle and replay are deterministic across independent instances") {
    Mock3D a, b;
    CHECK_FALSE(a.decode());
    CHECK(a.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    start(a); start(b);
    CHECK(a.pause() == EmulatorResult<>{});
    CHECK(a.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    CHECK(a.stepFrame(StepMode::singleFrame) == EmulatorResult<>{});
    CHECK(a.resume() == EmulatorResult<>{});
    CHECK(a.reset() == EmulatorResult<>{});
    const auto saved = a.decode().value();
    for (unsigned i = 0; i < 220; ++i) {
        const InputState input{.jumpPressed = i == 45, .moveX = i < 70 ? -0.4F : 0.7F,
            .moveZ = -0.8F, .run = i < 120, .attackPressed = i % 24 == 0, .shootPressed = i % 13 == 1};
        const auto x = tick(a, input), y = tick(b, input);
        CHECK(x.number == y.number);
        REQUIRE(x.events.size() == y.events.size());
        REQUIRE(x.objects.size() == y.objects.size());
        for (std::size_t j = 0; j < x.objects.size(); ++j) {
            CHECK(x.objects[j].id == y.objects[j].id);
            CHECK(x.objects[j].transform.position == y.objects[j].transform.position);
            CHECK(x.objects[j].velocity == y.objects[j].velocity);
            if (x.objects[j].actor) {
                REQUIRE(y.objects[j].actor);
                CHECK(x.objects[j].actor->health == y.objects[j].actor->health);
                CHECK(x.objects[j].actor->action == y.objects[j].actor->action);
            }
        }
    }
    CHECK(saved.number == 0);
    CHECK(saved.objects.front().transform.position == demoArena().start);
    CHECK(a.unloadGame() == EmulatorResult<>{});
    CHECK_FALSE(a.decode());
}

TEST_CASE("The arena spawn gives the player time to explore before enemies engage") {
    Mock3D simulation;
    start(simulation);
    FrameState frame;
    for (int i = 0; i < 180; ++i) { frame = tick(simulation); }
    CHECK(frame.objects.front().actor->health == frame.objects.front().actor->maxHealth);
    CHECK(frame.objects.front().transform.position == demoArena().start);
    CHECK(frame.objects[1].actor->ai == AiState::patrol);
}

TEST_CASE("Arena cameras follow independently and movement can explicitly opt into camera-relative axes") {
    auto layout = sandbox();
    layout.terrain.push_back({{{-4, 0, 2}, {4, 6, 2.30F}}, TerrainKind::wall});
    Mock3D simulation(layout);
    start(simulation);
    auto frame = simulation.decode().value();
    ArenaCamera tracking;
    CameraRig rig;
    ArenaCameraSettings settings;
    CameraSettings camera;
    tracking.advance(frame, settings, 0);
    const auto blocked = tracking.resolve(rig, camera, settings, frame, frame, 1);
    settings.avoidWalls = false;
    const auto clear = tracking.resolve(rig, camera, settings, frame, frame, 1);
    CHECK(blocked.eye.z < 2);
    CHECK(clear.eye.z > 5);
    camera.mode = CameraMode::side;
    const auto side = tracking.resolve(rig, camera, settings, frame, frame, 1);
    CHECK(resolveWorldInput(0, -1, side, false) == Vec3{0, 0, -1});
    CHECK(resolveWorldInput(0, -1, side, true).x == doctest::Approx(-1));
    const auto diagonal = resolveWorldInput(1, -1, side, true);
    CHECK(dot(diagonal, diagonal) == doctest::Approx(1));
    for (int i = 0; i < 30; ++i) { frame = tick(simulation, {.moveZ = -1}); }
    const auto moved = tracking.resolve(rig, camera, settings, frame, frame, 1);
    CHECK(moved.target.z < side.target.z - 0.5F);
}

TEST_CASE("Camera and per-actor representation changes preserve gameplay while event flashes consume each ID once") {
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    ArenaPresentation view(&atlas, 4);
    ArenaCamera tracking;
    ArenaCameraSettings orbit;
    CameraSettings camera;
    CameraRig rig;
    ArenaVisualSettings visuals;
    Mock3D live, reference;
    start(live); start(reference);
    auto previous = live.decode().value();
    bool mixed = false, farSide = false, eventObserved = false, shadow = false;
    std::optional<unsigned> priorDirection;
    std::optional<std::uint64_t> eventDuringSkippedRender;
    for (unsigned i = 0; i < 120; ++i) {
        const InputState input{.jumpPressed = i == 30, .moveX = i > 50 ? 0.8F : 0,
            .moveZ = i < 70 ? -0.8F : 0, .attackPressed = i == 48, .shootPressed = i == 12};
        const auto actual = tick(live, input), expected = tick(reference, input);
        camera.mode = static_cast<CameraMode>((i / 25) % 4);
        orbit.yaw = static_cast<float>(i) * 0.06F;
        tracking.advance(actual, orbit, 1.0F / 60);
        const auto pose = tracking.resolve(rig, camera, orbit, previous, actual, 0.5F);
        view.advance(actual, pose);
        const auto effects = view.effectCount();
        const auto history = view.recentEvents().size();
        view.advance(actual, pose);
        CHECK(view.effectCount() == effects);
        CHECK(view.recentEvents().size() == history);
        eventObserved |= history != 0;
        if (i == 12) {
            const auto fired = std::ranges::find(actual.events, GameplayEventType::projectileFired, &GameplayEvent::type);
            REQUIRE(fired != actual.events.end());
            eventDuringSkippedRender = fired->id;
            previous = actual;
            continue;
        }
        if (i == 13) { CHECK(std::ranges::count(view.recentEvents(), *eventDuringSkippedRender, &GameplayEvent::id) == 1); }
        visuals.mode = i % 3 == 0 ? CharacterMode::sprites : i % 3 == 1 ? CharacterMode::meshes : CharacterMode::mixed;
        if (i == 25) { visuals.spriteOverrides.insert_or_assign(10, true); }
        if (i == 35) { visuals.spriteOverrides.clear(); }
        const auto& scene = view.compose(previous, actual, 0.5F, pose, {}, visuals);
        const auto player = std::ranges::find(scene.sprites, std::optional<ObjectId>(1), &SpriteInstance::source);
        if (player != scene.sprites.end()) {
            if (priorDirection) { farSide |= *priorDirection != player->direction; }
            CHECK(player->directionCount == 16);
            priorDirection = player->direction;
        }
        if (visuals.mode == CharacterMode::mixed && player != scene.sprites.end()) {
            mixed |= std::ranges::any_of(scene.meshes, [](const MeshInstance& mesh) { return mesh.source == 11; });
        }
        if (i == 25) { CHECK(std::ranges::any_of(scene.sprites, [](const SpriteInstance& sprite) { return sprite.source == 10; })); }
        const auto& state = actual.objects.front();
        if (state.transform.position.y > 0.6F) {
            const auto feet = interpolatePosition(previous, actual, state, 0.5F);
            shadow |= std::ranges::any_of(scene.sprites, [&](const SpriteInstance& s) {
                return !s.source && s.billboard == Billboard::fixed && s.position.x == feet.x && s.position.z == feet.z &&
                    s.position.y < feet.y - 0.30F;
            });
        }
        CHECK(state.transform.position == expected.objects.front().transform.position);
        CHECK(state.velocity == expected.objects.front().velocity);
        CHECK(state.actor->health == expected.objects.front().actor->health);
        CHECK(state.transform.rotation == expected.objects.front().transform.rotation);
        CHECK(state.actor->action == expected.objects.front().actor->action);
        CHECK(actual.world->activeProjectiles == expected.world->activeProjectiles);
        previous = actual;
    }
    CHECK(mixed);
    CHECK(farSide);
    CHECK(eventObserved);
    CHECK(shadow);
    view.reset();
    CHECK(view.effectCount() == 0);
    CHECK(view.recentEvents().empty());
}

}  // namespace
}  // namespace mrr
