// SPDX-License-Identifier: MIT
#include "CartridgeProgress.hpp"
#include <ares/ares.hpp>
#include <nall/nall.hpp>
#include <nall/span-helpers.hpp>
namespace {
using namespace nall;
auto operator+=(string &lhs, const string &rhs) -> string & {
    lhs.append(rhs);
    return lhs;
}
struct Medium {
    static auto name(const string &location) -> string { return location; }
};
struct MegaDrive {
    auto analyzeStorage(std::vector<u8> &rom, string hash) -> void;
#include "MrrMegaDriveStorageDecl.inc"
};
#include "MrrMegaDriveStorage.inc"
struct GameBoyAdvance {
    string location = "Game Boy Advance cartridge", sha256;
    auto analyze(std::vector<u8> &rom) -> string;
};
#include "MrrGbaMedia.inc"
} // namespace
std::optional<CartridgeProgressInfo> genesisProgress(std::span<const std::uint8_t> image) {
    if (image.size() < 0x200 || image.size() > 4 * 1024 * 1024 || image.size() % 2)
        return {};
    // Preserve the existing tiny ROM-only lab path. Pinned MIA storage analysis
    // requires 2 KiB; do not infer a save device for a shorter image.
    if (image.size() < 0x800)
        return image[0x1b0] == 'R' && image[0x1b1] == 'A' ? std::nullopt
                                                          : std::optional{CartridgeProgressInfo{}};
    std::vector<u8> rom(image.begin(), image.end());
    MegaDrive analyzer;
    analyzer.analyzeStorage(rom, Hash::SHA256(image).digest());
    if (analyzer.board || !std::equal(rom.begin(), rom.end(), image.begin(), image.end()))
        return {};
    CartridgeProgressInfo out;
    if (analyzer.eeprom) {
        const auto &e = analyzer.eeprom;
        out.name = "save.eeprom";
        out.size = e.size;
        out.address = e.address;
        out.mode = e.mode.data();
        out.rsda = e.rsda;
        out.wsda = e.wsda;
        out.wscl = e.wscl;
    } else if (analyzer.ram) {
        const auto &r = analyzer.ram;
        out.name = "save.ram";
        out.size = r.size;
        out.address = r.address;
        out.mode = r.mode.data();
        out.enabled = r.enable;
    }
    if (out.size > 128 * 1024 || (out.size && out.address > 0xffffff))
        return {};
    return out;
}
std::optional<CartridgeProgressInfo> gbaProgress(std::span<const std::uint8_t> image) {
    if (image.size() < 0xc0 || image.size() > 32 * 1024 * 1024 || image.size() % 4)
        return {};
    std::vector<u8> rom(image.begin(), image.end());
    GameBoyAdvance analyzer;
    analyzer.sha256 = Hash::SHA256(image).digest();
    const auto doc = BML::unserialize(analyzer.analyze(rom));
    if (!doc)
        return {};
    if (!std::equal(rom.begin(), rom.end(), image.begin(), image.end()))
        return {};
    CartridgeProgressInfo out;
    out.mirror = doc["game/board/memory(type=ROM)/mirror"].boolean();
    out.rtc = bool(doc["game/board/memory(type=RTC,content=Time)"]);
    for (const auto *type : {"RAM", "Flash", "EEPROM"}) {
        const auto node = doc[nall::string{"game/board/memory(type=", type, ",content=Save)"}];
        if (!node)
            continue;
        out.name = std::string_view(type) == "RAM"     ? "save.ram"
                   : std::string_view(type) == "Flash" ? "save.flash"
                                                       : "save.eeprom";
        out.size = node["size"].natural();
        out.manufacturer = node["manufacturer"].string().data();
        out.dynamicEeprom = out.name == "save.eeprom" && out.size == 0;
    }
    if (out.size > 128 * 1024)
        return {};
    return out;
}
