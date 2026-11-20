#pragma once

#include <ModernRetro3dRenderer/CartridgeBackend.hpp>

#include <filesystem>
#include <memory>
#include <string>

namespace mrr {

// Native execution and borrowed views are confined to one owner thread.
class SameBoyAdapter final : public ICartridgeBackend {
public:
    SameBoyAdapter();
    ~SameBoyAdapter() override;
    SameBoyAdapter(const SameBoyAdapter&) = delete;
    SameBoyAdapter& operator=(const SameBoyAdapter&) = delete;
    EmulatorResult<> initialize() override;
    void shutdown() noexcept override;
    EmulatorResult<> loadGame(std::string_view game) override;
    EmulatorResult<> loadRom(const std::filesystem::path& rom) override;
    EmulatorResult<> unloadGame() override;
    EmulatorResult<> reset() override;
    EmulatorResult<> stepFrame(StepMode mode = StepMode::running) override;
    EmulatorResult<> setInput(InputState input) override;
    EmulatorResult<> readMemory(std::string_view id, std::uint64_t offset, std::span<std::byte> output) const override;
    EmulatorResult<std::span<const MemoryRegion>> memoryRegions() const override;
    EmulatorResult<VideoFrame> videoFrame() const override;
    EmulatorResult<AudioSamples> audioSamples() const override;
    EmulatorResult<std::vector<std::byte>> exportBattery() const override;
    EmulatorResult<> importBattery(std::span<const std::byte> bytes) override;
    SystemInformation systemInformation() const noexcept override;
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override;
    EmulatorResult<> pause() override;
    EmulatorResult<> resume() override;

    const CartridgeInfo* cartridge() const noexcept override;
    bool paused() const noexcept override;
    bool selectSystem(std::string_view system) noexcept override;
    bool graphicsCapture(bool enabled) override;
    static std::string_view version() noexcept;
private:
    struct State;
    std::unique_ptr<State> state_;
    bool initialized_{};
    std::optional<bool> selectedColor_;
};

inline constexpr unsigned gbWidth = 160, gbHeight = 144;
inline constexpr unsigned gbRateNumerator = 262'144, gbRateDenominator = 4'389;

} // namespace mrr
