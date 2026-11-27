#include "NativeHost.hpp"
#include <sfc/sfc.hpp>
#include "SnesMedia.hpp"
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>

namespace sfc = ares::SuperFamicom;

bool openSnes(MrrAres& host, unsigned, std::span<const uint8_t> image) {
    const auto hash=nall::Hash::SHA256(image).digest();
    const bool lab=mrr::snesLabBoot(std::string_view(hash.data(),hash.size()));
    std::optional<SnesMediaInfo> media;
    if(!lab){media=analyzeSnesMedia(image);if(!media){host.loadFailure="INTEGRATION_LIMITATION: unsupported SNES cartridge board/media";return false;}
        if(host.firmware.size()!=64){host.loadFailure="INTEGRATION_LIMITATION: SNES requires local 64-byte SPC700 IPL";return false;}}
    // ROM-only LoROM board descriptor. The ares bus interprets the map.
    if(lab)host.systemPak->append("boards.bml", nall::string{
        "board: LOROM\n  memory type=ROM content=Program\n    map address=00-7d,80-ff:8000-ffff mask=0x8000\n"});
    else {const auto boards=snesBoards();host.systemPak->append("boards.bml",{reinterpret_cast<const uint8_t*>(boards.data()),boards.size()});}
    // Original SPC700 idle bootstrap. The ROM-only demo does not upload an SPC sound program.
    std::array<uint8_t, 64> ipl{};
    ipl[0] = 0x2f;  // BRA $ffc0
    ipl[1] = 0xfe;
    ipl[62] = 0xc0;
    ipl[63] = 0xff;
    if(lab)host.systemPak->append("ipl.rom", {ipl.data(), ipl.size()});
    else host.systemPak->append("ipl.rom",{host.firmware.data(),host.firmware.size()});
    auto& pak = host.cartridgePak;
    pak->setAttribute("title", "SNES cartridge");
    pak->setAttribute("board", lab?"LOROM":media->board.c_str());
    pak->setAttribute("region", lab?"NTSC":media->region.c_str());
    if(lab)pak->append("program.rom", {image.data(), image.size()});
    else {pak->append("program.rom",{media->rom.data(),media->rom.size()});pak->append("manifest.bml",{reinterpret_cast<const uint8_t*>(media->manifest.data()),media->manifest.size()});
        if(!host.provisionSave("save.ram",media->ramBytes))return false;}
    sfc::ppu.setAccurate(true);
    host.loadFailure="INTEGRATION_LIMITATION: SNES system/cartridge/controller connection failed";
    if (!sfc::load(host.root, !lab&&media->region=="PAL"?"[Nintendo] Super Famicom (PAL)":"[Nintendo] Super Famicom (NTSC)") || !host.connect(sfc::cartridgeSlot.port) ||
        !host.connectController(sfc::controllerPort1.port,0,"Gamepad") ||
        !host.connectController(sfc::controllerPort2.port,1,"Gamepad")) { return false; }
    if(!lab&&(sfc::cartridge.rom.size()!=media->rom.size()||sfc::cartridge.ram.size()!=media->ramBytes)){host.loadFailure="INTEGRATION_LIMITATION: SNES cartridge resources did not connect at their declared sizes";return false;}
    auto& ppu = *static_cast<sfc::PPU*>(sfc::ppu.implementation);
    ppu.screen->setOverscan(true);
    host.raster = [&ppu](unsigned, unsigned height) {
        const unsigned yScale = ppu.interlace() ? 2 : 1;
        const bool hires = ppu.io.pseudoHires || ppu.io.bgMode == 5 || ppu.io.bgMode == 6;
        const unsigned top = (ppu.overscan() ? 1 : 9) * yScale;
        const unsigned lines = ppu.overscan() ? 239 : 224;
        return MrrRaster{hires ? 26U : 27U, top, hires ? 512U : 256U, std::min(height - top, lines * yScale),
            hires ? 1U : 2U};
    };
    host.controller = {{{"Right", MRR_RIGHT}, {"Left", MRR_LEFT}, {"Up", MRR_UP}, {"Down", MRR_DOWN},
        {"A", MRR_A}, {"B", MRR_B}, {"Select", MRR_SELECT}, {"Start", MRR_START},
        {"X", MRR_X}, {"Y", MRR_Y}, {"L", MRR_L}, {"R", MRR_R}}};
    host.bytes({"cpu-ram", 0x7e0000, 131072, 131072, MRR_CPU_BUS}, sfc::cpu.debugger.memory.wram);
    if(!lab&&media->ramBytes)host.bytes({"save-ram",0,media->ramBytes,media->ramBytes,MRR_CPU_BUS},sfc::cartridge.debugger.memory.ram);
    host.bytes({"vram", 0, 65536, 65536, MRR_VIDEO_BUS}, ppu.debugger.memory.vram);
    host.bytes({"palette", 0, 512, 512, MRR_NO_BUS}, ppu.debugger.memory.cgram);
    host.bytes({"oam", 0, 544, 544, MRR_NO_BUS}, ppu.debugger.memory.oam);
    host.region({"ppu-state", 0, 64, 64, MRR_NO_BUS}, [&ppu](auto out) {
        const auto put = [&](unsigned pos, unsigned value) {
            out[pos] = static_cast<uint8_t>(value);
            out[pos + 1] = static_cast<uint8_t>(value >> 8);
        };
        out[0] = static_cast<uint8_t>(ppu.io.bgMode);
        out[1] = (!ppu.io.displayDisable ? 1 : 0) | (ppu.interlace() ? 2 : 0) | (ppu.io.pseudoHires ? 4 : 0) |
            (ppu.io.extbg ? 8 : 0);
        out[2] = static_cast<uint8_t>(ppu.obj.io.baseSize);
        out[3] = (ppu.obj.io.aboveEnable ? 1 : 0) | (ppu.obj.io.belowEnable ? 2 : 0);
        const auto objBase = unsigned(ppu.obj.io.tiledataAddress);
        put(4, objBase * 2);
        put(6, (objBase + 0x1000 * (1 + unsigned(ppu.obj.io.nameselect))) * 2);
        const std::array backgrounds{&ppu.bg1, &ppu.bg2, &ppu.bg3, &ppu.bg4};
        for (unsigned i = 0; i < backgrounds.size(); ++i) {
            const auto& bg = backgrounds[i]->io;
            const auto at = 8 + i * 10;
            out[at] = static_cast<uint8_t>(bg.mode);
            out[at + 1] = unsigned(bg.screenSize) | (bg.tileSize ? 4 : 0) | (bg.aboveEnable ? 8 : 0) | (bg.belowEnable ? 16 : 0);
            put(at + 2, unsigned(bg.screenAddress) * 2);
            put(at + 4, unsigned(bg.tiledataAddress) * 2);
            put(at + 6, bg.hoffset);
            put(at + 8, bg.voffset);
        }
        put(48, ppu.io.m7a);
        put(50, ppu.io.m7b);
        put(52, ppu.io.m7c);
        put(54, ppu.io.m7d);
        put(56, ppu.io.m7x);
        put(58, ppu.io.m7y);
        put(60, ppu.io.hoffsetMode7);
        put(62, ppu.io.voffsetMode7);
    });
    return true;
}
