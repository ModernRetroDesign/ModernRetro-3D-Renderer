#include "NativeHost.hpp"
#include <fc/fc.hpp>
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>

namespace fc = ares::Famicom;

bool openNes(MrrAres& host, unsigned system, std::span<const uint8_t> image) {
    const auto layout=mrr::nesLayout(image,image.size());if(!layout)return false;
    const auto &cart=*layout;const size_t prg=cart.program;
    const auto market = std::array{"NTSC-U", "NTSC-J", "PAL"}[system];
    const bool vertical = (image[6] & 1) != 0;
    auto& pak = host.cartridgePak;
    pak->setAttribute("title", "NES cartridge");
    pak->setAttribute("region", market);
    const char* board=cart.mapper==0?(prg==16384?"HVC-NROM-128":"HVC-NROM-256"):
        cart.mapper==1?(cart.character?"HVC-SLROM":"HVC-SNROM"):
        cart.mapper==2?"HVC-UNROM":cart.mapper==3?"HVC-CNROM":cart.programRam?"HVC-TKROM":"HVC-TLROM";
    pak->setAttribute("board", board);
    pak->setAttribute("mirror", vertical ? "vertical" : "horizontal");
    pak->append("program.rom", {image.data()+cart.offset,prg});
    if(cart.character)pak->append("character.rom",{image.data()+cart.offset+prg,cart.character});
    if(cart.characterRam)pak->append("character.ram",cart.characterRam);
    if(cart.programRam){
        if(cart.battery&&!(mrrAresProgressRestrictions(system,image.data(),image.size())&MRR_PROGRESS_NES_NV_LAYOUT)){
            if(!host.provisionSave("save.ram",cart.programRam))return false;
        }
        else pak->append("save.ram",cart.programRam);
    }
    if (!fc::load(host.root, nall::string{"[Nintendo] Famicom (", market, ")"}) ||
        !host.connect(fc::cartridgeSlot.port) || !host.connectController(fc::controllerPort1.port,0,"Gamepad") ||
        !host.connectController(fc::controllerPort2.port,1,"Gamepad")) { return false; }
    fc::ppu.screen->setOverscan(true);
    host.raster = [system](unsigned, unsigned) { return MrrRaster{system == MRR_NES_PAL ? 18U : 16U, 0, 256, 240}; };
    host.controller = {{{"Right", MRR_RIGHT}, {"Left", MRR_LEFT}, {"Up", MRR_UP}, {"Down", MRR_DOWN},
        {"A", MRR_A}, {"B", MRR_B}, {"Select", MRR_SELECT}, {"Start", MRR_START}}};
    host.bytes({"cpu-ram", 0, 2048, 2048, MRR_CPU_BUS}, fc::cpu.debugger.memory.ram);
    host.bytes({"ciram", 0x2000, 2048, 1024, MRR_VIDEO_BUS}, fc::ppu.debugger.memory.ciram);
    host.bytes({"palette", 0x3f00, 32, 32, MRR_VIDEO_BUS}, fc::ppu.debugger.memory.cgram);
    host.bytes({"oam", 0, 256, 256, MRR_NO_BUS}, fc::ppu.debugger.memory.oam);
    // Current mapper-visible pattern window, including bank changes/CHR RAM.
    // Supported boards 0–4 have side-effect-free CHR reads; no PPU bus/IRQ hook
    // is invoked by this diagnostic read.
    host.region({"chr-rom",0,8192,8192,MRR_VIDEO_BUS},[](auto out){
        for(unsigned i=0;i<out.size();++i)out[i]=uint8_t(fc::cartridge.readCHR(i));
    });
    host.region({"nametables",0x2000,4096,1024,MRR_NO_BUS},[](auto out){
        for(unsigned i=0;i<out.size();++i)out[i]=uint8_t(fc::cartridge.readCHR(0x2000+i));
    });
    host.region({"ppu-state", 0, 8, 8, MRR_NO_BUS}, [](auto out) {
        const auto& ppu = fc::ppu;
        const auto scroll = static_cast<unsigned>(ppu.scroll.data);
        out[0] = static_cast<uint8_t>(scroll);
        out[1] = static_cast<uint8_t>(scroll >> 8);
        out[2] = static_cast<uint8_t>(ppu.scroll.fineX);
        out[3] = ppu.io.bgAddress ? 1 : 0;
        out[4] = ppu.io.spriteAddress ? 1 : 0;
        out[5] = static_cast<uint8_t>(ppu.io.spriteHeight);
        out[6] = (ppu.io.bgEnable ? 1 : 0) | (ppu.io.spriteEnable ? 2 : 0);
        out[7] = static_cast<uint8_t>(ppu.io.emphasis);
    });
    host.region({"cartridge-wiring", 0, 1, 1, MRR_NO_BUS}, {});
    host.regions.back().data[0] = vertical;
    return true;
}
