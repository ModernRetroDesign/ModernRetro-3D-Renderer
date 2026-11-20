#include "NativeHost.hpp"
#include <n64/n64.hpp>

#include <cstring>
#include <memory>
#include <chrono>
#include <string_view>
#include "MrrN64Hooks.hpp"

namespace nintendo64 = ares::Nintendo64;

namespace {
struct Capture {
    bool enabled = true;
    std::array<uint8_t, 4096> pending{}, complete{};
    std::array<uint8_t, 4096> pendingImem{}, completeImem{};
    std::array<uint8_t, 32768> commands{}, completeCommands{};
    unsigned words{}, triangles{}, dropped{}, completedWords{}, completedTriangles{};
};
void put(std::span<uint8_t> out, unsigned at, uint32_t value) {
    for (unsigned j = 0; j < 4; ++j) { out[at + j] = uint8_t(value >> (24 - j * 8)); }
}
}
void mrrN64Dma(uint32_t dram, uint32_t local, uint32_t size, bool imem) {
    auto* host = static_cast<MrrAres*>(ares::platform);
    if (host && host->captureEnabled && host->n64Dma) {
        const auto start=std::chrono::steady_clock::now();host->n64Dma(dram, local, size, imem);
        host->costs.captureRsp+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    }
}
void mrrN64Rdp(const uint32_t* words, uint32_t count) {
    auto* host = static_cast<MrrAres*>(ares::platform);
    if (host && host->captureEnabled && host->n64Rdp) {
        const auto start=std::chrono::steady_clock::now();host->n64Rdp(words,count);
        host->costs.captureRdp+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    }
}

bool openN64(MrrAres& host, unsigned, std::span<const uint8_t> image) {
    // Original direct-boot cartridge family. No Nintendo PIF/IPL firmware is distributed.
    if (image.size() != 0x20000 || image[0] != 0x80 || image[1] != 0x37 ||
        image[2] != 0x12 || image[3] != 0x40 || std::memcmp(image.data() + 0x40, "MRRN64", 6)) { return false; }
    std::array<uint8_t, 0x7c0> boot{};
    const std::array<uint32_t, 16> words{
        0x3c08b000, 0x35081000, // t0 = uncached cartridge payload
        0x3c09a001,             // t1 = uncached RDRAM entry, physical 0x10000
        0x3c0ab002,             // t2 = cartridge end
        0x8d0b0000, 0xad2b0000, 0x25080004, 0x25290004,
        0x150afffb, 0x00000000, // copy payload; explicit branch delay slot
        0x3c1da03f, 0x37bdfff0, // stack
        0x3c198001, 0x03200008, 0x00000000, 0x00000000 // execute through KSEG0's instruction cache
    };
    for (size_t i = 0; i < words.size(); ++i) {
        for (unsigned j = 0; j < 4; ++j) { boot[i * 4 + j] = uint8_t(words[i] >> (24 - 8 * j)); }
    }
    host.systemPak->append("pif.ntsc.rom", {boot.data(), boot.size()});
    auto& pak = host.cartridgePak;
    pak->setAttribute("title", "ModernRetro3dRenderer N64 Demo");
    pak->setAttribute("region", "NTSC");
    pak->setAttribute("cic", "CIC-NUS-6102");
    pak->append("program.rom", {image.data(), image.size()});
    nintendo64::option("Enable GPU acceleration", "true");
    nintendo64::option("Quality", "SD");
    nintendo64::option("Disable Video Interface Processing", "true");
    nintendo64::option("Expansion Pak", "false");
    if (!nintendo64::load(host.root, "[Nintendo] Nintendo 64 (NTSC)") ||
        !host.connect(nintendo64::cartridgeSlot.port) || !host.connect(nintendo64::controllerPort1.port, "Gamepad")) { return false; }
    host.controller = {{{"Right", MRR_RIGHT}, {"Left", MRR_LEFT}, {"Up", MRR_UP}, {"Down", MRR_DOWN},
        {"A", MRR_A}, {"B", MRR_B}, {"Z", MRR_Z}, {"Start", MRR_START}, {"L", MRR_L}, {"R", MRR_R},
        {"C-Up", MRR_C_UP}, {"C-Down", MRR_C_DOWN}, {"C-Left", MRR_C_LEFT}, {"C-Right", MRR_C_RIGHT}}};
    host.raster = [](unsigned w, unsigned h) { return MrrRaster{0, 0, w / 2, h, 2, 1}; };
    const auto capture = std::make_shared<Capture>();
    host.captureControl = [capture,&host](bool enabled) {
        *capture = {}; capture->enabled = enabled; host.captureEnabled=enabled;
        for(auto& region:host.regions)if(std::string_view(region.spec.id).starts_with("n64-"))std::ranges::fill(region.data,0);
    };
    host.resetCapture = [capture] { const bool enabled = capture->enabled; *capture = {}; capture->enabled = enabled; };
    host.n64Dma = [capture](uint32_t dram, uint32_t local, uint32_t size, bool imem) {
        if (!capture->enabled || imem || local || size != 4096 || dram > nintendo64::rdram.ram.size - size) { return; }
        for (unsigned i = 0; i < size; ++i) { capture->pending[i] = nintendo64::rdram.ram.data[(dram + i) ^ 3]; }
        for(unsigned i=0;i<4096;++i) { capture->pendingImem[i]=uint8_t(nintendo64::rsp.imem.read<nintendo64::Byte>(i)); }
        capture->words = capture->triangles = 0;
    };
    host.n64Rdp = [capture](const uint32_t* data, uint32_t count) {
        if (!capture->enabled) { return; }
        if (count > 44 || capture->words + count > capture->commands.size() / 4) { ++capture->dropped; return; }
        for (unsigned i = 0; i < count; ++i) { put(capture->commands, (capture->words + i) * 4, data[i]); }
        capture->words += count;
        const auto op = data[0] >> 24 & 63;
        if (op >= 8 && op <= 15) { ++capture->triangles; }
        if (op == 0x29) {
            capture->complete = capture->pending;
            capture->completeImem=capture->pendingImem;
            std::copy_n(capture->commands.begin(),capture->words*4,capture->completeCommands.begin());
            capture->completedWords = capture->words;
            capture->completedTriangles = capture->triangles;
        }
    };
    host.region({"rdram", 0, 4 * 1024 * 1024, 4 * 1024 * 1024, MRR_CPU_BUS}, [](auto out) {
        // Native storage is word-swizzled; publish logical big-endian physical bytes.
        for (size_t i = 0; i < out.size(); ++i) { out[i] = nintendo64::rdram.ram.data[i ^ 3]; }
    });
    host.region({"rsp-imem", 0x04001000, 4096, 4096, MRR_NO_BUS}, [](auto out) {
        for (unsigned i = 0; i < out.size(); ++i) { out[i] = uint8_t(nintendo64::rsp.imem.read<nintendo64::Byte>(i)); }
    });
    host.region({"n64-task", 0, 4096, 4096, MRR_NO_BUS}, [capture](auto out) {
        std::ranges::copy(capture->complete, out.begin());
    });
    host.region({"n64-rdp", 0, 32768, 32768, MRR_NO_BUS}, [capture](auto out) {
        std::ranges::fill(out, 0);
        std::copy_n(capture->completeCommands.begin(), capture->completedWords * 4, out.begin());
    });
    host.region({"n64-capture-state", 0, 32, 32, MRR_NO_BUS}, [capture](auto out) {
        put(out, 0, capture->enabled); put(out, 4, capture->completedWords);
        put(out, 8, capture->completedTriangles); put(out, 12, capture->dropped);
        put(out, 16, nintendo64::vi.io.dramAddress); put(out, 20, nintendo64::vulkan.enable);
    });
    host.region({"n64-rsp-imem",0,4096,4096,MRR_NO_BUS},[capture](auto out){
        std::ranges::copy(capture->completeImem,out.begin());
    });
    // v148's VI hint is rounded. The controlled ROM programs 263 lines of 3094
    // quarter-clocks, with a one-clock-short leap line, at the NTSC video clock.
    host.rate = 48'681'818.0 / 813'721.0;
    return true;
}


