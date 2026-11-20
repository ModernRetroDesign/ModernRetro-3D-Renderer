#pragma once

#include <ModernRetro3dRenderer/Emulator.hpp>
#include <ModernRetro3dRenderer/FrameState.hpp>

#include <memory>

namespace mrr {

inline constexpr std::string_view mock3DGame = "mock:arena";
inline constexpr unsigned mock3DHz = 60;

struct CharacterShape { float radius = 0.28F, height = 1.2F; };
struct RoamingTuning {
    float speed = 3.8F, runMultiplier = 1.6F;
    float jumpImpulse = 8.4F, gravity = 21.0F;
    float acceleration = 23, deceleration = 28, airControl = 0.38F;
    CharacterShape playerShape;
    float patrolDetection = 5.8F, rangedDetection = 9.0F, flyingDetection = 8.0F;
};
struct EnemySpawn { ActorKind kind; Vec3 position; };
struct ArenaLayout {
    std::vector<TerrainSolid> terrain;
    Vec3 start{0, 0, 8.5F};
    std::vector<EnemySpawn> enemies;
    std::vector<Vec3> collectibles, healthPickups;
    std::optional<Vec3> checkpoint, controlSwitch;
    std::optional<Bounds> gate;
};
ArenaLayout demoArena();

// Decodes a value snapshot of the independent fixed-step gameplay state.
class Mock3D final : public IEmulatorBackend, public IStateDecoder {
public:
    explicit Mock3D(ArenaLayout layout = demoArena(), RoamingTuning tuning = {});
    ~Mock3D() override;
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
    std::optional<FrameState> decode() const override;

private:
    enum class Lifecycle { stopped, ready, running, paused };
    bool loaded() const noexcept;
    struct State;
    std::unique_ptr<State> state_;
    Lifecycle lifecycle_ = Lifecycle::stopped;
};

}  // namespace mrr
