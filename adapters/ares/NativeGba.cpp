#include "NativeHost.hpp"
#include <gba/gba.hpp>

namespace gba = ares::GameBoyAdvance;

bool openGba(MrrAres& host, unsigned, std::span<const uint8_t> image) {
    // Original ARM reset stub: load the cartridge address and branch in ARM state.
    // The bare-metal cartridge initializes its own stack and uses no BIOS services.
    constexpr std::array<uint8_t, 16384> boot{0x00,0x00,0x9f,0xe5, 0x10,0xff,0x2f,0xe1, 0x00,0x00,0x00,0x08};
    if(!host.firmware.empty()) {
        if(host.firmware.size()!=16384)return false;
        host.systemPak->append("bios.rom",{host.firmware.data(),host.firmware.size()});
    } else host.systemPak->append("bios.rom", {boot.data(), boot.size()});
    auto& pak = host.cartridgePak;
    pak->setAttribute("title", "Game Boy Advance cartridge");
    pak->setAttribute("mirror", false);
    pak->append("program.rom", {image.data(), image.size()});
    const std::string_view text(reinterpret_cast<const char*>(image.data()),image.size());
    // Volatile blank save devices, chosen from the cartridge's SDK signature.
    // Never load/write the user's persistent saves or the original ROM.
    if(text.find("FLASH1M_V")!=text.npos)pak->append("save.flash",128*1024);
    else if(text.find("FLASH_V")!=text.npos||text.find("FLASH512_V")!=text.npos)pak->append("save.flash",64*1024);
    else if(text.find("EEPROM_V")!=text.npos)pak->append("save.eeprom",0);
    else if(text.find("SRAM_V")!=text.npos||text.find("SRAM_F_V")!=text.npos)pak->append("save.ram",32*1024);
    if (!gba::load(host.root, "[Nintendo] Game Boy Advance") || !host.connect(gba::cartridgeSlot.port)) { return false; }
    gba::ppu.setAccurate(true);
    host.controller = {{{"Right", MRR_RIGHT}, {"Left", MRR_LEFT}, {"Up", MRR_UP}, {"Down", MRR_DOWN},
        {"A", MRR_A}, {"B", MRR_B}, {"Select", MRR_SELECT}, {"Start", MRR_START}, {"L", MRR_L}, {"R", MRR_R}}};
    host.bytes({"cpu-ram", 0x02000000, 262144, 262144, MRR_CPU_BUS}, gba::cpu.debugger.memory.ewram);
    host.bytes({"iwram", 0x03000000, 32768, 32768, MRR_CPU_BUS}, gba::cpu.debugger.memory.iwram);
    host.bytes({"vram", 0x06000000, 98304, 98304, MRR_VIDEO_BUS}, gba::ppu.debugger.memory.vram);
    host.bytes({"palette", 0x05000000, 1024, 1024, MRR_VIDEO_BUS}, gba::ppu.debugger.memory.pram);
    host.bytes({"oam", 0x07000000, 1024, 1024, MRR_VIDEO_BUS}, gba::ppu.debugger.memory.oam);
    host.region({"ppu-state", 0x04000000, 120, 120, MRR_NO_BUS}, [](auto out) { gba::ppu.observation(out.data()); });
    return true;
}
