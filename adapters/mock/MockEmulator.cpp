#include "MockEmulator.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mrr {
namespace {
constexpr float dt = 1.0F / mockFrameRate;
constexpr float gemX = 6.15F, gemY = 1.58F;
constexpr ObjectId playerId = 1, enemyId = 2, gemId = 3;
}

EmulatorResult<> MockEmulator::initialize() {
    if (lifecycle_ != Lifecycle::stopped) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::ready;
    return {};
}

void MockEmulator::shutdown() noexcept {
    lifecycle_ = Lifecycle::stopped;
    input_ = {};
}

EmulatorResult<> MockEmulator::loadGame(std::string_view game) {
    if (lifecycle_ != Lifecycle::ready) { return EmulatorError::wrongState; }
    if (game != mockGame) { return EmulatorError::unknownGame; }
    lifecycle_ = Lifecycle::running;
    return reset();
}

EmulatorResult<> MockEmulator::unloadGame() {
    if (!loaded()) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::ready;
    input_ = {};
    return {};
}

EmulatorResult<> MockEmulator::reset() {
    if (!loaded()) { return EmulatorError::wrongState; }
    state_ = {};
    input_ = {};
    return {};
}

EmulatorResult<> MockEmulator::setInput(InputState input) {
    if (!loaded()) { return EmulatorError::wrongState; }
    input_ = input;
    return {};
}

EmulatorResult<> MockEmulator::stepFrame(StepMode mode) {
    const auto required = mode == StepMode::running ? Lifecycle::running : Lifecycle::paused;
    if (lifecycle_ != required) { return EmulatorError::wrongState; }

    const float oldX = state_.x;
    const float oldY = state_.y;
    const int move = static_cast<int>(input_.right) - static_cast<int>(input_.left);
    state_.x = std::clamp(oldX + static_cast<float>(move) * 5.0F * dt, 0.35F, 27.65F);
    state_.vx = (state_.x - oldX) / dt;
    if (move != 0) { state_.facingRight = move > 0; }
    if (input_.jumpPressed && state_.grounded) { state_.vy = 8.2F; }
    input_.jumpPressed = false;

    state_.vy -= 19.0F * dt;
    state_.y += state_.vy * dt;
    state_.grounded = false;
    // Surfaces are one-way. Select the highest surface crossed by the feet this frame.
    for (const auto& platform : platforms) {
        if (state_.x + 0.23F > platform.left && state_.x - 0.23F < platform.right &&
            oldY >= platform.top && state_.y <= platform.top && state_.vy <= 0) {
            state_.y = platform.top;
            state_.grounded = true;
        }
    }
    if (state_.grounded) { state_.vy = 0; }

    state_.enemyX += state_.enemyVelocity * dt;
    if (state_.enemyX < 10.8F || state_.enemyX > 14.0F) {
        state_.enemyX = std::clamp(state_.enemyX, 10.8F, 14.0F);
        state_.enemyVelocity = -state_.enemyVelocity;
    }

    state_.collectedThisFrame = !state_.collected && std::abs(state_.x - gemX) < 0.56F &&
        gemY > state_.y - 0.16F && gemY < state_.y + 1.25F;
    state_.collected |= state_.collectedThisFrame;
    state_.cameraX = std::clamp(state_.x + 0.8F, 2.5F, 25.0F);
    ++state_.number;
    return {};
}

SystemInformation MockEmulator::systemInformation() const noexcept {
    return {"mock-2d", mockFrameRate, 1, Capability::input | Capability::pause | Capability::singleStep};
}

EmulatorResult<std::uint64_t> MockEmulator::frameNumber() const noexcept {
    if (!loaded()) { return EmulatorError::wrongState; }
    return state_.number;
}

EmulatorResult<> MockEmulator::pause() {
    if (lifecycle_ != Lifecycle::running) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::paused;
    return {};
}

EmulatorResult<> MockEmulator::resume() {
    if (lifecycle_ != Lifecycle::paused) { return EmulatorError::wrongState; }
    lifecycle_ = Lifecycle::running;
    return {};
}

std::optional<MockFrame> MockEmulator::snapshot() const {
    if (!loaded()) { return std::nullopt; }
    return state_;
}

std::optional<FrameState> MockDecoder::decode() const {
    const auto source = backend_.snapshot();
    if (!source) { return std::nullopt; }
    const auto& state = *source;
    FrameState frame;
    frame.number = state.number;
    frame.simulationSeconds = static_cast<double>(state.number) / mockFrameRate;
    frame.player = PlayerState{playerId, state.grounded, state.collected ? 1U : 0U};
    frame.camera = CameraState{{state.cameraX + 2.3F, 3.9F, 9.1F}, {state.cameraX, 1.15F, 0}};

    frame.objects.reserve(3 + MockEmulator::platforms.size());
    frame.objects.push_back({playerId, ObjectType::player,
        {{state.x, state.y, 0}, {0, std::copysign(std::numbers::pi_v<float> / 2, state.facingRight ? 1.0F : -1.0F), 0}},
        Vec3{state.vx, state.vy, 0},
        AnimationState{!state.grounded ? "jump" : state.vx != 0 ? "walk" : "idle", frame.simulationSeconds},
        true, {}, {}});
    frame.objects.push_back({enemyId, ObjectType::enemy,
        {{state.enemyX, 0, 0}, {0, std::copysign(std::numbers::pi_v<float> / 2, state.enemyVelocity), 0}},
        Vec3{state.enemyVelocity, 0, 0}, AnimationState{"patrol", frame.simulationSeconds}, true, {}, {}});
    if (!state.collected) {
        frame.objects.push_back({gemId, ObjectType::collectible, {{gemX, gemY, 0}}, {}, {}, true, {}, {}});
    }
    if (state.collectedThisFrame) { frame.events.push_back({GameplayEventType::collectiblePickedUp, gemId}); }

    ObjectId platformId = 100;
    for (const auto& platform : MockEmulator::platforms) {
        const float height = platform.top == 0 ? 1.1F : 0.37F;
        frame.objects.push_back({platformId++, ObjectType::platform,
            {{(platform.left + platform.right) * 0.5F, platform.top - height * 0.5F, 0},
                {}, {platform.right - platform.left, height, platform.top == 0 ? 3.0F : 1.9F}},
            {}, {}, true, {}, {}});
    }
    return frame;
}

}  // namespace mrr
