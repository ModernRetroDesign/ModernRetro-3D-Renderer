#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <array>
#include <memory>

namespace mrr {
inline constexpr std::array<std::string_view, 3> nesSystems{"nes-ntsc", "famicom", "nes-pal"};

class AresAdapter final : public ICartridgeBackend {
public:
    AresAdapter();
    ~AresAdapter() override;
    EmulatorResult<> initialize() override;
    void shutdown() noexcept override;
    EmulatorResult<> loadGame(std::string_view game) override;
    EmulatorResult<> loadRom(const std::filesystem::path& rom) override;
    EmulatorResult<> unloadGame() override;
    EmulatorResult<> reset() override;
    EmulatorResult<> stepFrame(StepMode mode = StepMode::running) override;
    EmulatorResult<> setInput(InputState input) override;
    EmulatorResult<> pause() override;
    EmulatorResult<> resume() override;
    EmulatorResult<> readMemory(std::string_view id, std::uint64_t offset, std::span<std::byte> output) const override;
    EmulatorResult<std::span<const MemoryRegion>> memoryRegions() const override;
    EmulatorResult<VideoFrame> videoFrame() const override;
    EmulatorResult<AudioSamples> audioSamples() const override;
    SystemInformation systemInformation() const noexcept override;
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override;
    const CartridgeInfo* cartridge() const noexcept override;
    bool paused() const noexcept override;
    bool selectSystem(std::string_view system) noexcept override;
    bool configureFirmware(const std::filesystem::path &root) override;
    std::string configurationIdentity() const override;
    std::optional<EmulatorFrameCosts> frameCosts() const noexcept override;
    bool graphicsCapture(bool enabled) noexcept override;
    static constexpr std::string_view version() { return "v148"; }
    static std::span<const std::string_view> availableSystems() noexcept;
private:
    struct State;
    std::unique_ptr<State> state_;
    bool initialized_{};
    std::optional<unsigned> system_;
    std::filesystem::path firmwareRoot_;
};
} // namespace mrr
