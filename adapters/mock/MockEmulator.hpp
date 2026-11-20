#pragma once

#include <ModernRetro3dRenderer/Emulator.hpp>
#include <ModernRetro3dRenderer/FrameState.hpp>

#include <array>

namespace mrr {

inline constexpr std::string_view mockGame = "mock:platformer";
inline constexpr unsigned mockFrameRate = 60;

struct MockPlatform { float left, right, top; };
struct MockFrame {
    std::uint64_t number{};
    float x = 1.25F, y = 0, vx = 0, vy = 0;
    bool facingRight = true, grounded = true;
    float enemyX = 11, enemyVelocity = 2.4F, cameraX = 2.5F;
    bool collected{}, collectedThisFrame{};
};

class MockEmulator final : public IEmulatorBackend {
public:
    EmulatorResult<> initialize() override;
    void shutdown() noexcept override;
    EmulatorResult<> loadGame(std::string_view game) override;
    EmulatorResult<> unloadGame() override;
    EmulatorResult<> reset() override;
    EmulatorResult<> stepFrame(StepMode mode = StepMode::running) override;
    EmulatorResult<> setInput(InputState input) override;
    SystemInformation systemInformation() const noexcept override;
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override;
    EmulatorResult<> pause() override;
    EmulatorResult<> resume() override;
    std::optional<MockFrame> snapshot() const;

    static constexpr std::array platforms{
        MockPlatform{0, 28, 0}, MockPlatform{4.8F, 8.4F, 0.85F}, MockPlatform{8.1F, 11.7F, 1.65F},
        MockPlatform{14.4F, 17.8F, 0.9F}, MockPlatform{17.6F, 22.1F, 1.68F},
        MockPlatform{21.8F, 25.2F, 2.46F}
    };

private:
    enum class Lifecycle { stopped, ready, running, paused };
    bool loaded() const noexcept { return lifecycle_ == Lifecycle::running || lifecycle_ == Lifecycle::paused; }
    Lifecycle lifecycle_ = Lifecycle::stopped;
    MockFrame state_;
    InputState input_;
};

class MockDecoder final : public IStateDecoder {
public:
    explicit MockDecoder(const MockEmulator& backend) : backend_(backend) {}
    std::optional<FrameState> decode() const override;

private:
    const MockEmulator& backend_;
};

}  // namespace mrr
