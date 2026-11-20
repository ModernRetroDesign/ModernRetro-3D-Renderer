#pragma once

#include <ModernRetro3dRenderer/Emulator.hpp>
#include <filesystem>
#include <optional>
#include <string>

namespace mrr {
struct CartridgeInfo {
    std::filesystem::path path;
    std::string title, sha256;
    unsigned cartridgeType{}, colorFlag{};
    std::size_t bytes{};
};
struct EmulatorFrameCosts {
    double core{}, snapshot{}, pixels{}, audio{}; // milliseconds
    double captureRsp{},captureRdp{};
    double captureGpu{},captureGte{},captureVram{};
};

class ICartridgeBackend : public IEmulatorBackend {
public:
    virtual EmulatorResult<> loadRom(const std::filesystem::path& rom) = 0;
    virtual const CartridgeInfo* cartridge() const noexcept = 0;
    virtual bool paused() const noexcept = 0;
    virtual bool selectSystem(std::string_view system) noexcept = 0;
    virtual bool configureFirmware(const std::filesystem::path &root) { return root.empty(); }
    virtual std::string configurationIdentity() const { return {}; }
    // Controls private graphics observations only; native execution/video/audio continue.
    virtual bool graphicsCapture(bool enabled) { return enabled; }
    virtual std::optional<EmulatorFrameCosts> frameCosts() const noexcept { return {}; }
};

std::optional<std::string> cartridgeSha256(std::span<const std::uint8_t> bytes);
std::optional<std::size_t> gameBoyDeclaredRomSize(std::span<const std::uint8_t> header) noexcept;
std::string_view emulatorErrorName(EmulatorError error) noexcept;
} // namespace mrr
