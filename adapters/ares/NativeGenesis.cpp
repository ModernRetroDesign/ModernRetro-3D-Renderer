#include "NativeHost.hpp"
#include <md/md.hpp>
#include "CartridgeProgress.hpp"

namespace md = ares::MegaDrive;

bool openGenesis(MrrAres& host, unsigned system, std::span<const uint8_t> image) {
    const auto storage=genesisProgress(image);
    if(!storage){host.loadFailure="INTEGRATION_LIMITATION: unsupported Mega Drive storage/board metadata";return false;}
    auto& pak = host.cartridgePak;
    pak->setAttribute("title", "Mega Drive cartridge");
    pak->setAttribute("region", system == MRR_MEGA_DRIVE ? "NTSC-J" : "NTSC-U");
    pak->setAttribute("bootable", true);
    pak->append("program.rom", {image.data(), image.size()});
    if(storage->size){
        if(!host.provisionSave(storage->name.c_str(),storage->size))return false;
        auto fp=pak->write(storage->name.c_str());
        fp->setAttribute("address",storage->address);fp->setAttribute("mode",storage->mode.c_str());
        if(storage->name=="save.ram")fp->setAttribute("enable",storage->enabled);
        else{fp->setAttribute("rsda",storage->rsda);fp->setAttribute("wsda",storage->wsda);fp->setAttribute("wscl",storage->wscl);}
    }
    const char* model = system == MRR_MEGA_DRIVE ? "[Sega] Mega Drive (NTSC-J)" : "[Sega] Mega Drive (NTSC-U)";
    if (!md::load(host.root, model) || !host.connect(md::cartridgeSlot.port) ||
        !host.connectController(md::controllerPort1.port,0,"Control Pad") ||
        !host.connectController(md::controllerPort2.port,1,"Control Pad")) { return false; }
    md::vdp.screen->setOverscan(false);
    host.raster = [](unsigned width, unsigned height) {
        const unsigned stride = md::vdp.h40() ? 4 : 5;
        return MrrRaster{stride / 2, 0, width / stride, height, stride};
    };
    host.controller = {{{"Right", MRR_RIGHT}, {"Left", MRR_LEFT}, {"Up", MRR_UP}, {"Down", MRR_DOWN},
        {"A", MRR_A}, {"B", MRR_B}, {"C", MRR_C}, {"Start", MRR_START}}};
    host.bytes({"cpu-ram", 0xff0000, 65536, 65536, MRR_CPU_BUS}, md::cpu.debugger.memory.ram);
    host.bytes({"vram", 0, 65536, 65536, MRR_VIDEO_BUS}, md::vdp.debugger.memory.vram);
    host.bytes({"palette", 0, 128, 128, MRR_NO_BUS}, md::vdp.debugger.memory.cram);
    host.bytes({"vsram", 0, 80, 80, MRR_NO_BUS}, md::vdp.debugger.memory.vsram);
    const auto spriteBase = [] { return (unsigned(md::vdp.sprite.nametableAddress) * 2) & (md::vdp.h40() ? 0xfc00 : 0xfe00); };
    host.region({"sprite-table", 0, 640, 640, MRR_NO_BUS}, [spriteBase](auto out) {
        const auto start = spriteBase();
        for (unsigned i = 0; i < out.size(); ++i) {
            out[i] = static_cast<uint8_t>(md::vdp.debugger.memory.vram->read((start + i) & 65535));
        }
    });
    host.region({"vdp-state", 0, 24, 24, MRR_NO_BUS}, [spriteBase](auto out) {
        const auto& vdp = md::vdp;
        const auto put = [&](unsigned pos, unsigned value) {
            out[pos] = static_cast<uint8_t>(value);
            out[pos + 1] = static_cast<uint8_t>(value >> 8);
        };
        const auto flags = vdp.observationFlags();
        out[0] = flags & 1 ? 5 : 4;
        out[1] = static_cast<uint8_t>(vdp.layers.hscrollMode);
        out[2] = static_cast<uint8_t>(vdp.layers.vscrollMode);
        out[3] = ((flags >> 1) & 1) | (vdp.h40() ? 2 : 0) | (flags & 4);
        put(4, unsigned(vdp.layerA.nametableAddress) * 2);
        put(6, unsigned(vdp.layerB.nametableAddress) * 2);
        put(8, unsigned(vdp.window.nametableAddress) * 2 & (vdp.h40() ? 0xf000 : 0xf800));
        put(10, spriteBase());
        put(12, unsigned(vdp.layers.hscrollAddress) * 2);
        out[14] = static_cast<uint8_t>(vdp.layers.nametableWidth);
        out[15] = static_cast<uint8_t>(vdp.layers.nametableHeight);
        put(16, vdp.window.io.hoffset);
        put(18, vdp.window.io.voffset);
        out[20] = (vdp.window.io.hdirection ? 1 : 0) | (vdp.window.io.vdirection ? 2 : 0);
    });
    return true;
}
