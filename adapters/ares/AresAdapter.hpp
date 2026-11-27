#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/SaveState.hpp>
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <array>
#include <memory>
#include <thread>
#include "AresBridge.h"

namespace mrr {
inline constexpr std::array<std::string_view, 3> nesSystems{"nes-ntsc", "famicom", "nes-pal"};

class AresAdapter final : public ICartridgeBackend, public IEmulatorSaveState, public IGameProgressMedia, public media::IGameDiscMedia {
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
    EmulatorResult<> setPortInput(unsigned port, InputState input) override;
    unsigned controllerMask() const noexcept override;
    EmulatorResult<> setControllerMask(unsigned) override;
    std::string inputDiagnostic() const override { return inputFailure_; }
    bool configurePeripherals(const PeripheralConfiguration&) override;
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
    std::string loadDiagnostic()const override{return loadFailure_;}
    void configureSaveRoot(const std::filesystem::path& root)override{saveRoot_=root;}
    EmulatorResult<> flushSaveData()override;
    bool saveFilesActive()const noexcept override;
    std::vector<ProgressDevice> progressDevices() const override;
    ProgressMediaCapabilities progressMediaCapabilities() const override;
    EmulatorResult<std::string> backupProgressDevice(std::string_view) override;
    EmulatorResult<> attachProgressDevice(const ProgressAttachment&) override;
    EmulatorResult<> detachProgressDevice(std::string_view) override;
    std::string saveDiagnostic()const override;
    media::DiscStatus discStatus()const override;
    EmulatorResult<> ejectDisc()override;
    EmulatorResult<> insertDisc(unsigned,const std::function<bool()>&cancelled={})override;
    std::string discDiagnostic()const override{return discFailure_;}
    EmulatorResult<std::vector<std::byte>> exportBattery()const override;
    std::optional<EmulatorFrameCosts> frameCosts() const noexcept override;
    bool graphicsCapture(bool enabled) noexcept override;
    // Explicit diagnostic reads; optional native observation is off by default.
    bool observePresentation(bool enabled);
    EmulatorResult<MrrAresPresentationInfo> presentationObservation() const;
    EmulatorResult<std::vector<uint32_t>> upstreamVideoObservation() const;
    static constexpr std::string_view version() { return "v148"; }
    static std::span<const std::string_view> availableSystems() noexcept;
    savestate::Capabilities stateCapabilities() const override;
    savestate::Result<savestate::Image> saveState() override;
    savestate::Result<> loadState(const savestate::Image &) override;
private:
    struct State;
    std::unique_ptr<State> state_;
    bool initialized_{};
    std::optional<unsigned> system_;
    std::filesystem::path firmwareRoot_;
    std::string loadFailure_;
    std::filesystem::path saveRoot_;
    std::string saveFailure_;
    std::thread::id owner_;
    PeripheralConfiguration peripherals_;
    std::string inputFailure_;
    std::string discFailure_;
};
} // namespace mrr
