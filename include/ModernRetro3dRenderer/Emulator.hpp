#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

namespace mrr {

enum class EmulatorError {
    unsupported, wrongState, unknownGame, invalidAddress, unreadableFile, invalidContent, backendFailure, ambiguousContent
};
template<class T = std::monostate>
using EmulatorResult = std::variant<T, EmulatorError>;

enum class Capability : std::uint32_t {
    none = 0, input = 1, memory = 2, video = 4, audio = 8, pause = 16, singleStep = 32,
    workRam = 64, videoRam = 128, spriteMemory = 256, ioRegisters = 512, cartridgeRam = 1024, batteryData = 2048,
    paletteMemory = 4096, saveStates = 8192
};
constexpr Capability operator|(Capability left, Capability right) {
    return static_cast<Capability>(static_cast<std::uint32_t>(left) | static_cast<std::uint32_t>(right));
}
constexpr bool supports(Capability available, Capability feature) {
    const auto requested = static_cast<std::uint32_t>(feature);
    return (static_cast<std::uint32_t>(available) & requested) == requested;
}

struct InputState {
    bool left{}, right{}, jumpPressed{}; // Digital controls used by the platformer.
    float moveX{}, moveZ{};              // Resolved world-space axes for the 3D backend.
    bool run{}, attackPressed{}, shootPressed{}, interactPressed{}, spawnEnemyPressed{};
    bool up{}, down{}, primary{}, secondary{}, select{}, start{};
    bool tertiary{}, faceX{}, faceY{}, shoulderL{}, shoulderR{};
    float analogX{}, analogY{};
    bool triggerZ{}, cameraUp{}, cameraDown{}, cameraLeft{}, cameraRight{};
    bool triggerL2{}, triggerR2{};
};
enum class StepMode { running, singleFrame };
enum class ControllerLayout { unavailable, gameBoy, nes, masterSystem, megaDriveThreeButton, snes, gba, n64, playStation };
struct SystemInformation {
    std::string_view systemId;
    unsigned frameRateNumerator;
    unsigned frameRateDenominator;
    Capability capabilities;
    ControllerLayout controller = ControllerLayout::unavailable;
};
enum class MemoryView { physical, cpuAddressSpace };
enum class MemoryAddressSpace { unspecified, cpu, ppu };
struct MemoryRegion {
    std::string_view id;
    std::uint64_t base; // CPU window when applicable. readMemory offsets are relative to the region.
    std::size_t size;
    std::size_t bankSize{};
    unsigned selectedBank{};
    MemoryView view = MemoryView::physical;
    MemoryAddressSpace addressSpace = MemoryAddressSpace::unspecified;
};
enum class VideoBoundary { unavailable, rendered, blank, repeated };
struct VideoFrame {
    unsigned width, height, rowBytes;
    std::span<const std::byte> rgba8;
    std::uint64_t frame{};
    VideoBoundary boundary = VideoBoundary::unavailable;
};
struct AudioSamples { unsigned sampleRate, channels; std::span<const float> interleaved; };

// Borrowed data remains valid until the next mutating operation on the backend.
class IEmulatorBackend {
public:
    virtual ~IEmulatorBackend() = default;
    virtual EmulatorResult<> initialize() = 0;
    virtual void shutdown() noexcept = 0;
    virtual EmulatorResult<> loadGame(std::string_view game) = 0;
    virtual EmulatorResult<> unloadGame() = 0;
    virtual EmulatorResult<> reset() = 0;
    virtual EmulatorResult<> stepFrame(StepMode mode = StepMode::running) = 0;
    virtual EmulatorResult<> setInput(InputState input) = 0;
    virtual EmulatorResult<> readMemory(std::string_view, std::uint64_t, std::span<std::byte>) const {
        return EmulatorError::unsupported;
    }
    virtual EmulatorResult<std::span<const MemoryRegion>> memoryRegions() const {
        return EmulatorError::unsupported;
    }
    virtual EmulatorResult<VideoFrame> videoFrame() const { return EmulatorError::unsupported; }
    virtual EmulatorResult<AudioSamples> audioSamples() const { return EmulatorError::unsupported; }
    virtual EmulatorResult<std::vector<std::byte>> exportBattery() const { return EmulatorError::unsupported; }
    virtual EmulatorResult<> importBattery(std::span<const std::byte>) { return EmulatorError::unsupported; }
    virtual SystemInformation systemInformation() const noexcept = 0;
    virtual EmulatorResult<std::uint64_t> frameNumber() const noexcept = 0;
    virtual EmulatorResult<> pause() { return EmulatorError::unsupported; }
    virtual EmulatorResult<> resume() { return EmulatorError::unsupported; }
};

}  // namespace mrr
