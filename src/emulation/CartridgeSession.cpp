#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>

#include <algorithm>
#include <array>
#include <fstream>

namespace mrr {
namespace {
EmulatorResult<CartridgeFormat> detectFormat(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) { return EmulatorError::unreadableFile; }
    const auto size = std::filesystem::file_size(path, ec);
    if (ec) { return EmulatorError::unreadableFile; }
    std::ifstream file(path, std::ios::binary);
    if (!file) { return EmulatorError::unreadableFile; }
    std::array<unsigned char, 0x10200> header{}; // Include an optional SNES copier prefix.
    file.read(reinterpret_cast<char*>(header.data()), header.size());
    const auto bytes = file.gcount();
    if (file.bad()) { return EmulatorError::unreadableFile; }
    return classifyCartridge(std::span(header).first(static_cast<std::size_t>(bytes)), size);
}
}

EmulatorResult<CartridgeFormat> classifyCartridge(std::span<const std::uint8_t> rom, std::uint64_t bytes,
    std::optional<CartridgeFormat> preferred) {
    const auto contains = [&](std::size_t offset, std::string_view text) {
        return offset <= rom.size() && text.size() <= rom.size() - offset &&
            std::ranges::equal(rom.subspan(offset, text.size()), text);
    };
    const bool nes = contains(0, "NES\x1a");
    const bool n64 = bytes >= 0x1000 && bytes<=64*1024*1024 && !(bytes%4) && rom.size() >= 4 &&
        ((rom[0]==0x80&&rom[1]==0x37&&rom[2]==0x12&&rom[3]==0x40)||
         (rom[0]==0x37&&rom[1]==0x80&&rom[2]==0x40&&rom[3]==0x12)||
         (rom[0]==0x40&&rom[1]==0x12&&rom[2]==0x37&&rom[3]==0x80));
    const bool gameBoy = gameBoyDeclaredRomSize(rom) == bytes;
    bool sms{};
    for (const auto offset : {0x1ff0U, 0x3ff0U, 0x7ff0U}) {
        if (rom.size() >= offset + 16 && contains(offset, "TMR SEGA")) {
            const auto market = rom[offset + 15] >> 4;
            sms |= market == 3 || market == 4;
        }
    }
    const bool md = bytes >= 0x200 && !(bytes & 1) && contains(0x100, "SEGA");
    const bool snes = snesLayout(rom, bytes).has_value();
    bool gba{};
    if (rom.size() >= 0xc0 && rom[0xb2] == 0x96 && rom[3] == 0xea) {
        unsigned checksum = 0U - 0x19U;
        for (unsigned i = 0xa0; i < 0xbd; ++i) { checksum -= rom[i]; }
        gba = (checksum & 255) == rom[0xbd];
    }
    const std::array signatures{
        std::pair{nes, CartridgeFormat::ines}, std::pair{gameBoy, CartridgeFormat::gameBoy},
        std::pair{sms, CartridgeFormat::masterSystem}, std::pair{md, CartridgeFormat::megaDrive},
        std::pair{snes, CartridgeFormat::snes}, std::pair{gba, CartridgeFormat::gba}, std::pair{n64, CartridgeFormat::n64},
        std::pair{bytes>=2048&&contains(0,"PS-X EXE"),CartridgeFormat::psxExecutable}
    };
    std::optional<CartridgeFormat> found;
    for (const auto& [matches, format] : signatures) {
        if (!matches || (preferred && *preferred != format)) { continue; }
        if (found) { return EmulatorError::ambiguousContent; }
        found = format;
    }
    if (found) { return *found; }
    return EmulatorError::unknownGame;
}

CartridgeSession::~CartridgeSession() { if (active_) { active_->shutdown(); } }

EmulatorResult<> CartridgeSession::load(const std::filesystem::path& path, std::string_view backend, std::string_view system,
                                      const std::filesystem::path& firmwareRoot,const std::filesystem::path& saveRoot,
                                      const PeripheralConfiguration& peripherals) {
    loadFailure_.clear();
    const CartridgeBackend* selected{};
    if (!backend.empty() || !system.empty()) {
        const auto match = std::ranges::find_if(available_, [&](const CartridgeBackend& entry) {
            return (backend.empty() || backend == entry.id) &&
                (system.empty() || std::ranges::find(entry.systems, system) != entry.systems.end());
        });
        if (match != available_.end()) { selected = &*match; }
    } else {
        const auto format = detectFormat(path);
        if (const auto* error = std::get_if<EmulatorError>(&format)) { return *error; }
        const auto match = std::ranges::find_if(available_, [&](const auto& entry) {
            return accepts(entry.format, std::get<CartridgeFormat>(format));
        });
        if (match != available_.end()) { selected = &*match; }
    }
    if (!selected) { return EmulatorError::unsupported; }
    if (selected == descriptor_) {
        active_->configureSaveRoot(saveRoot);
        if (!active_->configureFirmware(firmwareRoot)) { return EmulatorError::unsupported; }
        if (!active_->selectSystem(system)) { return EmulatorError::unsupported; }
        if (!active_->configurePeripherals(peripherals)) { loadFailure_="Requested peripheral configuration is not integrated for this backend";return EmulatorError::unsupported; }
        const auto result=active_->loadRom(path);loadFailure_=active_->loadDiagnostic();return result;
    }

    auto candidate = selected->create();
    if (!candidate || !candidate->selectSystem(system)) { return EmulatorError::unsupported; }
    if (!candidate->configurePeripherals(peripherals)) { loadFailure_="Requested peripheral configuration is not integrated for this backend";return EmulatorError::unsupported; }
    candidate->configureSaveRoot(saveRoot);
    if (!candidate->configureFirmware(firmwareRoot)) { return EmulatorError::unsupported; }
    if (const auto initialized = candidate->initialize(); !std::holds_alternative<std::monostate>(initialized)) { return initialized; }
    const auto loaded = candidate->loadRom(path);
    if (!std::holds_alternative<std::monostate>(loaded)) {
        loadFailure_=candidate->loadDiagnostic();
        candidate->shutdown();
        return loaded;
    }
    if (active_) {if(!std::holds_alternative<std::monostate>(active_->flushSaveData())){loadFailure_=active_->saveDiagnostic();return EmulatorError::backendFailure;}active_->shutdown(); }
    active_ = std::move(candidate);
    descriptor_ = selected;
    return {};
}
} // namespace mrr
