#include "NativeHost.hpp"
#include <ms/ms.hpp>

namespace sms = ares::MasterSystem;

bool openMasterSystem(MrrAres& host, unsigned system, std::span<const uint8_t> image) {
    auto& pak = host.cartridgePak;
    pak->setAttribute("title", "Master System cartridge");
    pak->setAttribute("board", "Sega");
    pak->setAttribute("ms", true);
    pak->append("program.rom", {image.data(), image.size()});
    // Pinned MIA MasterSystem::analyze selects 32 KiB for its ordinary Sega
    // board. Other mappers/peripherals are separate integration limitations.
    if(!host.provisionSave("save.ram",32*1024))return false;
    const char* model = system == MRR_MARK_III ? "[Sega] Mark III (NTSC-J)" : "[Sega] Master System (NTSC-U)";
    if (!sms::load(host.root, model) || !host.connect(sms::cartridgeSlot.port) || !host.connectController(sms::controllerPort1.port,0,"Gamepad") || !host.connectController(sms::controllerPort2.port,1,"Gamepad")) {
        return false;
    }
    sms::vdp.screen->setOverscan(true);
    host.raster = [](unsigned, unsigned) { return MrrRaster{13, 27, 256, sms::vdp.vlines()}; };
    host.controller = {{{"Right", MRR_RIGHT}, {"Left", MRR_LEFT}, {"Up", MRR_UP}, {"Down", MRR_DOWN},
        {"1", MRR_A}, {"2", MRR_B}, {"Pause", MRR_START}}};
    host.bytes({"cpu-ram", 0xc000, 8192, 8192, MRR_CPU_BUS}, sms::cpu.debugger.memory.ram);
    host.bytes({"vram", 0, 16384, 16384, MRR_VIDEO_BUS}, sms::vdp.debugger.memory.vram);
    host.bytes({"palette", 0, 32, 32, MRR_NO_BUS}, sms::vdp.debugger.memory.cram);
    const auto spriteBase = [] { return (unsigned(sms::vdp.sprite.io.attributeTableAddress) & 0x7e) << 7; };
    host.region({"sprite-table", 0, 256, 256, MRR_NO_BUS}, [spriteBase](auto out) {
        const auto start = spriteBase();
        for (unsigned i = 0; i < out.size(); ++i) { out[i] = static_cast<uint8_t>(sms::vdp.vram[start + i]); }
    });
    host.region({"vdp-state", 0, 12, 12, MRR_NO_BUS}, [spriteBase](auto out) {
        auto& vdp = sms::vdp;
        const auto& bg = vdp.background;
        const auto& sprites = vdp.sprite.io;
        const unsigned name = vdp.vlines() == 192 ? (unsigned(bg.io.nameTableAddress) >> 1) << 11 :
            ((unsigned(bg.io.nameTableAddress) >> 2) << 12) | 0x0700;
        out[0] = static_cast<uint8_t>(vdp.videoMode());
        out[1] = static_cast<uint8_t>(vdp.vlines());
        out[2] = static_cast<uint8_t>(bg.latch.hscroll);
        out[3] = static_cast<uint8_t>(bg.latch.vscroll);
        out[4] = static_cast<uint8_t>(name);
        out[5] = static_cast<uint8_t>(name >> 8);
        out[6] = static_cast<uint8_t>(spriteBase() >> 8);
        out[7] = (sprites.size ? 1 : 0) | (sprites.zoom ? 2 : 0) | (sprites.shift ? 4 : 0) |
            (vdp.displayEnable() ? 8 : 0);
        out[8] = sprites.patternTableAddress.bit(2) ? 1 : 0;
        out[9] = (bg.io.hscrollLock ? 1 : 0) | (bg.io.vscrollLock ? 2 : 0) | (vdp.dac.io.leftClip ? 4 : 0);
        out[10] = static_cast<uint8_t>(vdp.revision->value());
        out[11] = (unsigned(bg.io.nameTableAddress) & 1) | (unsigned(vdp.dac.io.backdropColor) << 1);
    });
    return true;
}
