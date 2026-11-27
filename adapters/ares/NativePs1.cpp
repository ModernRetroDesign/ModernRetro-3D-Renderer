#include "NativeHost.hpp"
#include <ps1/ps1.hpp>

#include <cstring>
#include <memory>
#include <algorithm>
#include <chrono>
#include "MrrPs1Hooks.hpp"
#include <nall/vfs/cdrom.hpp>
#include <ModernRetro3dRenderer/Ps1MemoryCard.hpp>

namespace ps1 = ares::PlayStation;

namespace {
// Explicit little-endian words: no compiler object layout crosses the bridge.
struct Capture {
    std::array<uint32_t, 64*MRR_PS1_DRAW_LIMIT> draws{}, completedDraws{};
    std::array<uint32_t, 132*MRR_PS1_GTE_LIMIT> gte{}, completedGte{};
    std::array<uint32_t, 16384> words{}, completedWords{};
    std::array<uint32_t, 2*MRR_PS1_DMA_LIMIT> dma{}, completedDma{};
    std::array<uint8_t, 1024*512*2> vram{};
    unsigned drawCount{}, gteCount{}, wordCount{}, dmaCount{}, dropped{}, serial{};
    unsigned completeDrawCount{}, completeGteCount{}, completeWordCount{}, completeDmaCount{}, completeDropped{};
    bool valid{};
};
template<class Callback> void observe(Callback callback, uint64_t MrrAresCosts::*counter) {
    auto* host = static_cast<MrrAres*>(ares::platform);
    if (host && host->captureEnabled) {
        const auto start=std::chrono::steady_clock::now();callback(*host);
        host->costs.*counter+=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    }
}
void copyWords(std::span<uint8_t> out, const auto& words) {
    for (unsigned i=0; i<out.size()/4; ++i) for(unsigned j=0;j<4;++j) out[i*4+j]=uint8_t(words[i]>>(j*8));
}
void cardDescriptor(MrrAres& host,unsigned index,bool present){
    const std::string name=index?"card-2.mcd":"card-1.mcd";
    std::erase_if(host.saveDevices,[&](const auto& device){return device.first==name;});
    host.options.ps1CardMask&=~(1U<<index);
    if(present){host.saveDevices.emplace_back(name,128*1024);host.options.ps1CardMask|=1U<<index;}
    std::ranges::sort(host.saveDevices,{},[](const auto& device){return device.first;});
}
bool connectCard(MrrAres& host,unsigned index,std::span<const uint8_t> bytes){
    if(!bytes.empty()&&!mrr::media::validPs1RawCard(bytes))return false;
    auto pak=std::make_shared<nall::vfs::directory>();
    pak->append("save.card",128*1024);auto fp=pak->write("save.card");if(!fp)return false;
    fp->setAttribute("loaded",!bytes.empty());
    if(!bytes.empty())std::ranges::copy(bytes,fp->data());
    // A missing file is formatted by the unchanged upstream peripheral's normal
    // constructor, not by a host-generated hardware state or card template.
    const auto port=index?ps1::memoryCardPort2.port:ps1::memoryCardPort1.port;
    host.cardPaks[index]=pak;
    try{if(host.connect(port,"Memory Card")){cardDescriptor(host,index,true);return true;}}
    catch(...){/* Report the actual empty port after a failed normal allocation. */}
    port->disconnect();host.cardPaks[index].reset();cardDescriptor(host,index,false);return false;
}
bool prepareCard(MrrAres& host,unsigned index){
    if(!(host.options.ps1CardMask&(1U<<index)))return true;
    const auto initial=std::ranges::find(host.initialSaves,index?"card-2.mcd":"card-1.mcd",&MrrAres::SaveMedia::name);
    return connectCard(host,index,initial==host.initialSaves.end()?std::span<const uint8_t>{}:std::span<const uint8_t>(initial->data));
}
}
void mrrPs1Render(const void* render) { observe([&](auto& h) { if(h.ps1Render) h.ps1Render(render); },&MrrAresCosts::captureGpu); }
void mrrPs1Word(uint32_t word) { observe([&](auto& h) { if(h.ps1Word) h.ps1Word(word); },&MrrAresCosts::captureGpu); }
void mrrPs1Dma(uint32_t address,uint32_t tag) { observe([&](auto& h) { if(h.ps1Dma) h.ps1Dma(address,tag); },&MrrAresCosts::captureGpu); }
void mrrPs1Gte(bool before) { observe([&](auto& h) { if(h.ps1Gte) h.ps1Gte(before); },&MrrAresCosts::captureGte); }
void mrrPs1Seal() { observe([](auto& h) { if(h.ps1Seal) h.ps1Seal(); },&MrrAresCosts::captureVram); }
void mrrPs1Blank() { observe([](auto& h) { if(h.ps1Blank) h.ps1Blank(); },&MrrAresCosts::captureVram); }

bool openPs1(MrrAres& host, unsigned, std::span<const uint8_t> image) {
    const bool retail=!host.discPath.empty();
    if(retail) {
        host.loadFailure="PS1 retail BIOS size unavailable";
        if(host.firmware.size()!=512*1024)return false;
        host.loadFailure="PS1 CUE parser or disc size rejected the disc";
        const auto disc=nall::vfs::cdrom::open(host.discPath.c_str());
        if(!disc||disc->size()>1100ULL*1024*1024)return false;
        host.systemPak->append("bios.rom",{host.firmware.data(),host.firmware.size()});
        host.cartridgePak->setAttribute("title","Local PlayStation disc");
        host.cartridgePak->setAttribute("region","NTSC-U");
        host.cartridgePak->setAttribute("audio",false);
        host.cartridgePak->setAttribute("executable",false);
        host.cartridgePak->append("cd.rom",disc);
    } else {
    const auto word = [&](unsigned at) {
        return uint32_t(image[at]) | uint32_t(image[at+1])<<8 |
            uint32_t(image[at+2])<<16 | uint32_t(image[at+3])<<24;
    };
    if (image.size() < 2048 || image.size() > 2048 + 0x1f0000 ||
        std::memcmp(image.data(), "PS-X EXE", 8)) { return false; }
    const auto entry = word(0x10), target = word(0x18), length = word(0x1c);
    if (target < 0x80010000 || target >= 0x80200000 || (target & 3) || (entry & 3) ||
        length != image.size() - 2048 || length > 0x80200000 - target ||
        entry < target || entry >= target + length) { return false; }
    // Original three-instruction reset stub, invoking ares's existing EXE loader.
    // The executable initializes hardware and uses no Sony BIOS services.
    std::array<uint8_t, 512*1024> boot{};
    constexpr uint32_t reset[]{0x3c088003, 0x01000008, 0x00000000};
    for (unsigned i=0; i<3; ++i) for (unsigned j=0; j<4; ++j) boot[i*4+j]=uint8_t(reset[i]>>(j*8));
    host.systemPak->append("bios.rom", {boot.data(), boot.size()});
    host.cartridgePak->setAttribute("title", "ModernRetro3dRenderer PS1 homebrew");
    host.cartridgePak->setAttribute("region", "NTSC-U");
    host.cartridgePak->setAttribute("audio", false);
    host.cartridgePak->setAttribute("executable", true);
    host.cartridgePak->append("program.exe", {image.data(), image.size()});
    }
    ps1::option("Homebrew Mode", retail?"false":"true");
    host.loadFailure="PS1 system initialization rejected the requested model";
    if (!ps1::load(host.root, "[Sony] PlayStation (NTSC-U)"))return false;
    host.loadFailure="PS1 disc tray connection failed";
    if(!host.connect(ps1::disc.tray))return false;
    host.loadFailure="PS1 controller connection failed";
    if(!host.connectController(ps1::controllerPort1.port,0,"Digital Gamepad")||
       !host.connectController(ps1::controllerPort2.port,1,"Digital Gamepad"))return false;
    host.loadFailure="PS1 memory card format or normal peripheral connection rejected";
    if(!prepareCard(host,0)||!prepareCard(host,1))return false;
    host.ps1CardBusy=[] {
        return unsigned(ps1::memoryCardPort1.active())|(unsigned(ps1::memoryCardPort2.active())<<1);
    };
    host.ps1CardMask=[] {
        return unsigned(bool(ps1::memoryCardPort1.port->connected()))|(unsigned(bool(ps1::memoryCardPort2.port->connected()))<<1);
    };
    host.ps1CardMount=[&host](unsigned index,bool connected,std::span<const uint8_t> bytes){
        if(index>=2)return false;
        const auto port=index?ps1::memoryCardPort2.port:ps1::memoryCardPort1.port;
        if(!port||!port->hotSwappable())return false;
        if(connected)return connectCard(host,index,bytes);
        if(!port->connected())return false;
        port->disconnect();host.cardPaks[index].reset();cardDescriptor(host,index,false);return true;
    };
    host.ps1Eject=[&host] {
        if(!ps1::disc.tray||!ps1::disc.tray->hotSwappable()||!ps1::disc.tray->connected())return false;
        ps1::disc.tray->disconnect();host.discPath.clear();return true;
    };
    host.ps1Insert=[&host](const char* path) {
        if(!ps1::disc.tray||!ps1::disc.tray->hotSwappable()||ps1::disc.tray->connected())return false;
        const auto file=nall::vfs::cdrom::open(path);
        if(!file||!file->size()||file->size()>1100ULL*1024*1024)return false;
        auto pak=std::make_shared<nall::vfs::directory>();
        pak->setAttribute("title","Local PlayStation disc");pak->setAttribute("region","NTSC-U");
        pak->setAttribute("audio",false);pak->setAttribute("executable",false);pak->append("cd.rom",file);
        host.cartridgePak=pak;
        if(!host.connect(ps1::disc.tray)||!ps1::disc.fd){ps1::disc.tray->disconnect();return false;}
        host.discPath=path;return true;
    };
    host.controller = {{{"Right", MRR_RIGHT}, {"Left", MRR_LEFT}, {"Up", MRR_UP}, {"Down", MRR_DOWN},
        {"Cross", MRR_A}, {"Circle", MRR_B}, {"Square", MRR_X}, {"Triangle", MRR_Y},
        {"Select", MRR_SELECT}, {"Start", MRR_START}, {"L1", MRR_L}, {"R1", MRR_R},
        {"L2", MRR_L2}, {"R2", MRR_R2}}};
    host.rate = 60; // Upstream PS1's current rounded NTSC refresh hint.
    host.presentationDevice=[](unsigned* d) {
        const auto& g=ps1::gpu;const auto& i=g.io;
        const unsigned values[]{unsigned(i.displayDisable),unsigned(i.displayStartX),unsigned(i.displayStartY),
            unsigned(i.displayRangeX1),unsigned(i.displayRangeX2),unsigned(i.displayRangeY1),unsigned(i.displayRangeY2),
            unsigned(i.colorDepth),unsigned(i.interlace),unsigned(i.field),unsigned(i.mode),
            unsigned(i.drawingAreaOriginX1),unsigned(i.drawingAreaOriginY1),unsigned(i.drawingAreaOriginX2),unsigned(i.drawingAreaOriginY2),
            unsigned(i.drawingAreaOffsetX),unsigned(i.drawingAreaOffsetY),unsigned(i.checkMaskBit),unsigned(i.forceMaskBit),
            unsigned(g.display.width),unsigned(g.display.height),unsigned(g.display.dotclock),unsigned(i.hcounter),unsigned(i.vcounter)};
        std::copy(std::begin(values),std::end(values),d);
    };
    const auto capture = std::make_shared<Capture>();
    host.captureControl = [&host,capture](bool enabled) {
        host.captureEnabled=enabled; std::memset(capture.get(),0,sizeof(Capture));
        for(auto& r:host.regions) if(std::string_view(r.spec.id).starts_with("ps1-") || std::string_view(r.spec.id)=="vram")
            std::ranges::fill(r.data,0);
    };
    host.resetCapture = [capture] { std::memset(capture.get(),0,sizeof(Capture)); };
    host.ps1Word = [capture](uint32_t value) {
        if(capture->wordCount<capture->words.size()) capture->words[capture->wordCount++]=value;
        else ++capture->dropped;
    };
    host.ps1Dma = [capture](uint32_t address,uint32_t tag) {
        if(capture->dmaCount<MRR_PS1_DMA_LIMIT) {
            capture->dma[capture->dmaCount*2]=address; capture->dma[capture->dmaCount++*2+1]=tag;
        } else ++capture->dropped;
    };
    host.ps1Render = [capture](const void* input) {
        const auto& r=*static_cast<const ps1::GPU::Render*>(input);
        if(r.command>=0x100) return;
        if(capture->drawCount>=MRR_PS1_DRAW_LIMIT) { ++capture->dropped; return; }
        auto* d=capture->draws.data()+64*capture->drawCount++;
        std::fill_n(d,64,0);
        d[0]=r.command; d[1]=capture->gteCount; d[2]=capture->wordCount;
        d[3]=r.dithering|(r.checkMaskBit<<1)|(r.forceMaskBit<<2); d[4]=r.semiTransparency;
        d[5]=r.drawingAreaOriginX1;d[6]=r.drawingAreaOriginY1;d[7]=r.drawingAreaOriginX2;d[8]=r.drawingAreaOriginY2;
        d[9]=r.drawingAreaOffsetX;d[10]=r.drawingAreaOffsetY;
        d[11]=r.textureDepth;d[12]=r.texturePageBaseX;d[13]=r.texturePageBaseY;
        d[14]=r.texturePaletteX;d[15]=r.texturePaletteY;
        d[16]=r.texelMaskX;d[17]=r.texelMaskY;d[18]=r.texelOffsetX;d[19]=r.texelOffsetY;
        const bool polygon=r.command>=0x20&&r.command<0x40, line=r.command>=0x40&&r.command<0x60;
        const bool textured=(r.command&4)&&r.command>=0x20;
        d[20]=polygon?((r.command&8)?4:3):line?2:1;
        if(!polygon&&!line) { d[21]=r.size.w;d[22]=r.size.h; }
        const ps1::GPU::Vertex* vertices[]{&r.v0,&r.v1,&r.v2,&r.v3};
        for(unsigned i=0;i<d[20];++i) {
            const auto& v=*vertices[i]; auto* dest=d+24+i*8;
            dest[0]=v.x;dest[1]=v.y;dest[2]=v.r|(v.g<<8)|(v.b<<16);
            if(textured) { dest[3]=v.u;dest[4]=v.v; }
        }
    };
    host.ps1Gte = [capture](bool before) {
        if(capture->gteCount>=MRR_PS1_GTE_LIMIT) { if(before) ++capture->dropped; return; }
        auto* d=capture->gte.data()+capture->gteCount*132;
        if(before) { d[0]=ps1::cpu.pipeline.instruction; d[1]=ps1::cpu.pipeline.address;d[2]=capture->gteCount;d[3]=capture->drawCount; }
        const auto base=before?4:68;
        for(unsigned i=0;i<32;++i) { d[base+i]=ps1::cpu.gte.getControlRegister(i); d[base+32+i]=ps1::cpu.gte.getDataRegister(i); }
        if(!before) ++capture->gteCount;
    };
    host.ps1Seal = [capture] {
        // Caller owns the same VRAM lock used by the native display copy.
        std::memcpy(capture->vram.data(),ps1::gpu.vram.data,capture->vram.size());
        capture->completedDraws=capture->draws;capture->completedGte=capture->gte;
        capture->completedWords=capture->words;capture->completedDma=capture->dma;
        capture->completeDrawCount=capture->drawCount;capture->completeGteCount=capture->gteCount;
        capture->completeWordCount=capture->wordCount;capture->completeDmaCount=capture->dmaCount;capture->completeDropped=capture->dropped;
        capture->drawCount=capture->gteCount=capture->wordCount=capture->dmaCount=capture->dropped=0;
        ++capture->serial;
        capture->valid=true;
    };
    host.ps1Blank = [capture] {
        capture->drawCount=capture->gteCount=capture->wordCount=capture->dmaCount=capture->dropped=0;
        capture->completeDrawCount=capture->completeGteCount=capture->completeWordCount=capture->completeDmaCount=capture->completeDropped=0;
        capture->valid=false;++capture->serial;
    };
    host.region({"ps1-gpu",0,unsigned(capture->draws.size()*4),0,MRR_NO_BUS},[capture](auto out){copyWords(out,capture->completedDraws);});
    host.region({"ps1-gte",0,unsigned(capture->gte.size()*4),0,MRR_NO_BUS},[capture](auto out){copyWords(out,capture->completedGte);});
    host.region({"ps1-gp0",0,unsigned(capture->words.size()*4),0,MRR_NO_BUS},[capture](auto out){copyWords(out,capture->completedWords);});
    host.region({"ps1-dma",0,unsigned(capture->dma.size()*4),0,MRR_NO_BUS},[capture](auto out){copyWords(out,capture->completedDma);});
    host.region({"vram",0,1024*512*2,1024*2,MRR_VIDEO_BUS},[capture](auto out){std::memcpy(out.data(),capture->vram.data(),out.size());});
    host.region({"ps1-capture-state",0,32,32,MRR_NO_BUS},[capture,&host](auto out){
        const std::array<uint32_t,8> data{unsigned(host.captureEnabled),capture->serial,capture->completeDrawCount,
            capture->completeGteCount,capture->completeWordCount,capture->completeDmaCount,capture->completeDropped,capture->valid?1U:0U};
        copyWords(out,data);
    });
    host.region({"cpu-ram", 0, 2*1024*1024, 2*1024*1024, MRR_CPU_BUS}, [](auto out) {
        std::memcpy(out.data(), ps1::cpu.ram.data, out.size());
    });
    host.region({"scratchpad", 0x1f800000, 1024, 1024, MRR_CPU_BUS}, [](auto out) {
        std::memcpy(out.data(), ps1::cpu.scratchpad.data, out.size());
    });
    host.region({"cpu-execution",0,16,16,MRR_NO_BUS},[](auto out) {
        const std::array<uint32_t,4> state{uint32_t(ps1::cpu.ipu.pc),uint32_t(ps1::cpu.ipu.r[29]),
            uint32_t(ps1::cpu.scc.cause.interruptPending),uint32_t(ps1::cpu.scc.status.interruptMask)};
        copyWords(out,state);
    });
    return true;
}
