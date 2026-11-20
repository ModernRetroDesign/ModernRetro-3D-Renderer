#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "MockEmulator.hpp"
#include <ModernRetro3dRenderer/FixedStep.hpp>
#include <ModernRetro3dRenderer/Scene.hpp>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

namespace mrr {
namespace {

void start(MockEmulator& emulator) {
    REQUIRE(std::holds_alternative<std::monostate>(emulator.initialize()));
    REQUIRE(std::holds_alternative<std::monostate>(emulator.loadGame(mockGame)));
}

auto actor(const RenderScene& scene, ObjectId id) {
    return std::ranges::find_if(scene.meshes, [id](const MeshInstance& mesh) { return mesh.source == id; });
}

TEST_CASE("Fixed-step sampling preserves frame counts across render cadences") {
    FixedStep steady(60, 1), variable(60, 1), ntsc(60'000, 1'001);
    unsigned framesA = 0, framesB = 0, framesC = 0;
    for (int i = 0; i < 100; ++i) { framesA += steady.advance(10ms); }
    for (int i = 0; i < 25; ++i) {
        framesB += variable.advance(13ms);
        framesB += variable.advance(27ms);
    }
    for (int i = 0; i < 1'001; ++i) { framesC += ntsc.advance(1ms); }
    CHECK(framesA == 60);
    CHECK(framesB == framesA);
    CHECK(framesC == 60);
    CHECK(variable.alpha() == 0);
    CHECK(variable.advance(10s) == 15);
    CHECK(variable.advance(-1s) == 0);
    CHECK(variable.advance(8ms) == 0);
    CHECK(variable.alpha() == doctest::Approx(0.48));
    variable.clear();
    CHECK(variable.alpha() == 0);
    CHECK_THROWS_AS(FixedStep(60, 0), std::invalid_argument);
}

TEST_CASE("Mock lifecycle publishes data only while a game is loaded") {
    MockEmulator emulator;
    MockDecoder decoder(emulator);
    IEmulatorBackend& backend = emulator;
    CHECK_FALSE(decoder.decode());
    CHECK(backend.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    CHECK(backend.loadGame(mockGame) == EmulatorResult<>(EmulatorError::wrongState));
    CHECK(backend.initialize() == EmulatorResult<>{});
    CHECK(backend.loadGame("unknown") == EmulatorResult<>(EmulatorError::unknownGame));
    CHECK(backend.loadGame(mockGame) == EmulatorResult<>{});
    CHECK(supports(backend.systemInformation().capabilities, Capability::input | Capability::singleStep));
    CHECK_FALSE(supports(backend.systemInformation().capabilities, Capability::video));
    CHECK(std::get<EmulatorError>(backend.videoFrame()) == EmulatorError::unsupported);
    CHECK(std::get<EmulatorError>(backend.memoryRegions()) == EmulatorError::unsupported);
    CHECK(backend.stepFrame(StepMode::singleFrame) == EmulatorResult<>(EmulatorError::wrongState));
    CHECK(backend.pause() == EmulatorResult<>{});
    CHECK(backend.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    CHECK(backend.stepFrame(StepMode::singleFrame) == EmulatorResult<>{});
    REQUIRE(decoder.decode());
    CHECK(decoder.decode()->number == 1);
    CHECK(backend.reset() == EmulatorResult<>{});
    CHECK(std::get<std::uint64_t>(backend.frameNumber()) == 0);
    CHECK(backend.stepFrame() == EmulatorResult<>(EmulatorError::wrongState));
    CHECK(backend.resume() == EmulatorResult<>{});
    CHECK(backend.unloadGame() == EmulatorResult<>{});
    CHECK_FALSE(decoder.decode());
    backend.shutdown();
    backend.shutdown();
    CHECK(backend.loadGame(mockGame) == EmulatorResult<>(EmulatorError::wrongState));
}

TEST_CASE("Walking, jumping onto a platform and collecting replay deterministically") {
    MockEmulator first, second;
    start(first);
    start(second);
    MockDecoder decoder(first);
    const auto initial = decoder.decode().value();
    int pickups = 0;
    float peak = 0;
    bool landedOnPlatform = false;
    for (int frame = 0; frame < 105; ++frame) {
        const InputState input{false, frame < 70, frame == 34};
        REQUIRE(first.setInput(input) == EmulatorResult<>{});
        REQUIRE(second.setInput(input) == EmulatorResult<>{});
        REQUIRE(first.stepFrame() == EmulatorResult<>{});
        REQUIRE(second.stepFrame() == EmulatorResult<>{});
        const auto native = first.snapshot().value();
        const auto replay = second.snapshot().value();
        const auto frameState = decoder.decode().value();
        CHECK(native.x == replay.x);
        CHECK(native.y == replay.y);
        CHECK(native.enemyX == replay.enemyX);
        CHECK(native.collected == replay.collected);
        CHECK(frameState.number == static_cast<std::uint64_t>(frame + 1));
        CHECK(frameState.simulationSeconds == doctest::Approx((frame + 1) / 60.0));
        peak = std::max(peak, native.y);
        landedOnPlatform |= native.grounded && native.y == 0.85F;
        pickups += static_cast<int>(frameState.events.size());
    }
    const auto last = decoder.decode().value();
    CHECK(peak > 1.5F);
    CHECK(landedOnPlatform);
    CHECK(last.player->collectibles == 1);
    CHECK(pickups == 1);
    CHECK(last.objects.size() + 1 == initial.objects.size());
    CHECK(last.objects[0].transform.position.x > initial.objects[0].transform.position.x);
    CHECK(last.objects[1].transform.position.x != initial.objects[1].transform.position.x);
    CHECK(last.camera->target.x > initial.camera->target.x);
    const auto scene = reconstructPlatformer(last, last, 1);
    CHECK(actor(scene, 3) == scene.meshes.end());
}

TEST_CASE("Reconstruction maps feet to platform surfaces and blends only continuous snapshots") {
    MockEmulator emulator;
    start(emulator);
    MockDecoder decoder(emulator);
    const auto previous = decoder.decode().value();
    REQUIRE(emulator.setInput({false, true, true}) == EmulatorResult<>{});
    REQUIRE(emulator.stepFrame() == EmulatorResult<>{});
    auto current = decoder.decode().value();
    auto scene = reconstructPlatformer(previous, current, 0.5F);
    auto body = actor(scene, 1);
    auto platform = actor(scene, 100);
    REQUIRE(body != scene.meshes.end());
    REQUIRE(platform != scene.meshes.end());
    const auto before = previous.objects[0].transform.position;
    const auto after = current.objects[0].transform.position;
    CHECK(body->transform.position.x == doctest::Approx((before.x + after.x) / 2));
    CHECK(body->transform.position.y - 0.42F == doctest::Approx(after.y / 2));
    CHECK(platform->transform.position.y + platform->transform.scale.y / 2 == 0);
    CHECK(current.objects[0].transform.position == after);
    current.number += 2;
    scene = reconstructPlatformer(previous, current, 0);
    CHECK(actor(scene, 1)->transform.position.x == after.x);
}

TEST_CASE("Reconstruction uses current positions for ambiguous or missing identity") {
    MockEmulator emulator;
    start(emulator);
    MockDecoder decoder(emulator);
    auto previous = decoder.decode().value();
    REQUIRE(emulator.setInput({false, true, false}) == EmulatorResult<>{});
    REQUIRE(emulator.stepFrame() == EmulatorResult<>{});
    auto current = decoder.decode().value();
    const float x = current.objects[0].transform.position.x;

    auto duplicate = previous.objects[0];
    duplicate.transform.position.x = 5;
    previous.objects.push_back(duplicate);
    const auto scene = reconstructPlatformer(previous, current, 0);
    REQUIRE(actor(scene, 1) != scene.meshes.end());
    CHECK(actor(scene, 1)->transform.position.x == x);

    previous.objects[0].id.reset();
    current.objects[0].id.reset();
    const auto anonymous = reconstructPlatformer(previous, current, 0);
    CHECK(actor(anonymous, 1) == anonymous.meshes.end());
    CHECK(std::ranges::any_of(anonymous.meshes, [x](const MeshInstance& mesh) {
        return !mesh.source && mesh.transform.position.x == x && mesh.transform.position.y == 0.42F;
    }));
}

}  // namespace
}  // namespace mrr
