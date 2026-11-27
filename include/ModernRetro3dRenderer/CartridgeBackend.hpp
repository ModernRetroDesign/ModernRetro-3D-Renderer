#pragma once

#include <ModernRetro3dRenderer/Emulator.hpp>
#include <ModernRetro3dRenderer/PersistentMedia.hpp>
#include <ModernRetro3dRenderer/DiscGameSet.hpp>
#include <filesystem>
#include <array>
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
struct PeripheralConfiguration {
    unsigned controllerMask = 1; // Bit zero is native port one; no merged players.
    std::optional<unsigned> ps1CardMask; // Absent uses the backend's normal default.
    std::array<std::string,2> ps1CardProfiles{"default","default"};
    std::optional<media::GameSet> ps1GameSet;
};

class ICartridgeBackend : public IEmulatorBackend {
public:
    virtual EmulatorResult<> loadRom(const std::filesystem::path& rom) = 0;
    virtual const CartridgeInfo* cartridge() const noexcept = 0;
    virtual bool paused() const noexcept = 0;
    virtual bool selectSystem(std::string_view system) noexcept = 0;
    virtual bool configureFirmware(const std::filesystem::path &root) { return root.empty(); }
    virtual std::string configurationIdentity() const { return {}; }
    virtual std::string loadDiagnostic() const {return {};}
    virtual void configureSaveRoot(const std::filesystem::path&) {}
    virtual bool configurePeripherals(const PeripheralConfiguration& value) {
        return value.controllerMask == 1 && !value.ps1CardMask&&!value.ps1GameSet&&
            value.ps1CardProfiles[0]=="default"&&value.ps1CardProfiles[1]=="default";
    }
    virtual unsigned controllerMask() const noexcept { return cartridge() ? 1 : 0; }
    virtual EmulatorResult<> setControllerMask(unsigned value) {
        return cartridge()&&value==controllerMask()?EmulatorResult<>{}:EmulatorResult<>{EmulatorError::unsupported};
    }
    virtual std::string inputDiagnostic() const { return {}; }
    virtual EmulatorResult<> setPortInput(unsigned port, InputState value) {
        return port == 0 ? setInput(value) : EmulatorResult<>{EmulatorError::unsupported};
    }
    virtual std::vector<ProgressDevice> progressDevices() const { return {}; }
    virtual EmulatorResult<> flushSaveData() {return {};}
    virtual bool saveFilesActive()const noexcept{return false;}
    virtual std::string saveDiagnostic()const{return "INTEGRATION_LIMITATION: save-file management is unavailable for this backend";}
    // Controls private graphics observations only; native execution/video/audio continue.
    virtual bool graphicsCapture(bool enabled) { return enabled; }
    virtual std::optional<EmulatorFrameCosts> frameCosts() const noexcept { return {}; }
};

std::optional<std::string> cartridgeSha256(std::span<const std::uint8_t> bytes);
std::optional<std::size_t> gameBoyDeclaredRomSize(std::span<const std::uint8_t> header) noexcept;
std::string_view emulatorErrorName(EmulatorError error) noexcept;
} // namespace mrr
