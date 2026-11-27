#include "NativeHost.hpp"
#include "CartridgeProgress.hpp"
#include "SnesMedia.hpp"
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#ifdef MRR_NATIVE_N64
#include "N64Media.hpp"
#endif

#include <algorithm>
#include <chrono>
#include <memory>
#include <mutex>

namespace {
using Clock = std::chrono::steady_clock;
uint64_t elapsed(Clock::time_point start) {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start).count());
}
std::mutex platformLifetime;
thread_local const char* lastLoadFailure = "No failed native load";
using Loader = bool (*)(MrrAres&, unsigned, std::span<const uint8_t>);
Loader loader(unsigned system) {
    switch (system) {
    case MRR_NES_NTSC: case MRR_FAMICOM: case MRR_NES_PAL: return openNes;
#ifdef MRR_NATIVE_SMS
    case MRR_MASTER_SYSTEM: case MRR_MARK_III: return openMasterSystem;
#endif
#ifdef MRR_NATIVE_MD
    case MRR_GENESIS: case MRR_MEGA_DRIVE: return openGenesis;
#endif
#ifdef MRR_NATIVE_SNES
    case MRR_SNES: case MRR_SUPER_FAMICOM: return openSnes;
#endif
#ifdef MRR_NATIVE_GBA
    case MRR_GBA: return openGba;
#endif
#ifdef MRR_NATIVE_N64
    case MRR_N64: return openN64;
#endif
#ifdef MRR_NATIVE_PS1
    case MRR_PS1: return openPs1;
#endif
    default: return nullptr;
    }
}
}

MrrAres::~MrrAres() {
    if (root) { root->unload(); }
    if (ares::platform == this) { ares::platform = nullptr; }
}
bool MrrAres::provisionSave(const char* name,size_t size) {
    if(!size)return true;
    const auto found=std::ranges::find(initialSaves,std::string(name),&SaveMedia::name);
    if(found!=initialSaves.end()&&found->data.size()!=size){loadFailure="INTEGRATION_LIMITATION: save file size differs from the native cartridge device";return false;}
    cartridgePak->append(name,size);
    auto fp=cartridgePak->write(name);if(!fp)return false;
    if(found==initialSaves.end())std::fill_n(fp->data(),fp->size(),uint8_t(0xff));
    else std::copy(found->data.begin(),found->data.end(),fp->data());
    saveDevices.emplace_back(name,size);return true;
}
ares::VFS::Pak MrrAres::pak(ares::Node::Object object) {
    if(const auto parent=object->parent().lock()){
        if(parent->name()=="Memory Card Port 1")return cardPaks[0];
        if(parent->name()=="Memory Card Port 2")return cardPaks[1];
    }
    return object->cast<ares::Node::System>() ? systemPak : cartridgePak;
}
bool MrrAres::connect(ares::Node::Port port, const char* peripheral) {
    if (!port || !(peripheral ? port->allocate(peripheral) : port->allocate())) { return false; }
    port->connect();
    return true;
}
bool MrrAres::connectController(ares::Node::Port port,unsigned index,const char* peripheral){
    if(index>=controllerPorts.size())return false;
    controllerPorts[index]=port;
    controllerPeripherals[index]=peripheral;
    return !(options.controllerMask&(1U<<index))||connect(port,peripheral);
}
void MrrAres::region(MrrAresRegion spec, std::function<void(std::span<uint8_t>)> capture) {
    regions.push_back({spec, std::vector<uint8_t>(spec.size), std::move(capture)});
}
void MrrAres::bytes(MrrAresRegion spec, ares::Node::Debugger::Memory memory) {
    if (!memory || memory->size() != spec.size) { return; }
    region(spec, [memory](auto dest) {
        for (unsigned i = 0; i < dest.size(); ++i) { dest[i] = static_cast<uint8_t>(memory->read(i)); }
    });
}
void MrrAres::begin() {
    unsigned index{};
    for (auto& stream : root->find<ares::Node::Audio::Stream>()) {
        if (index == audioChannels_.size()) { break; }
        stream->setResamplerFrequency(48000);
        audioChannels_[index++].stream = stream;
    }
    root->power(false);
}
void MrrAres::reset() {
    if (resetCapture) { resetCapture(); }
    pads = {};
    width = height = sampleCount = 0;
    for (auto& region : regions) { if (region.read) { std::ranges::fill(region.data, 0); region.published = false; } }
    costs = {};
    root->power(true);
}
void MrrAres::beginStateAudio() {
    sampleCount = 0;
    samples.fill(0);
    for (auto& channel : audioChannels_) { channel.count = 0; }
}
int MrrAres::step(unsigned input) {
    if(observePresentation) ++presentation.runs;
    beginStateAudio();
    presented_ = captured_ = false;
    pads[0].buttons = input;
    costs = {};
    const auto start = Clock::now();
    running = true;
    struct RunningGuard { bool &value; ~RunningGuard(){value=false;} } runningGuard{running};
    root->run();
    costs.step = elapsed(start);
    return presented_ ? (captured_ ? 1 : 2) : 0;
}
void MrrAres::input(ares::Node::Input::Input node) {
    unsigned port=0;
    for(ares::Node::Object parent=node;parent;parent=parent->parent().lock())
        for(unsigned i=0;i<controllerPorts.size();++i)if(parent==controllerPorts[i])port=i;
    const auto pad=(options.controllerMask&(1U<<port))?pads[port]:Pad{};
    if (const auto axis = node->cast<ares::Node::Input::Axis>()) {
        if (node->name() == "X-Axis") { axis->setValue(pad.x); }
        if (node->name() == "Y-Axis") { axis->setValue(pad.y); }
        return;
    }
    if (const auto button = node->cast<ares::Node::Input::Button>()) {
        for (const auto& [name, mask] : controller) {
            if (name && node->name() == name) { button->setValue((pad.buttons & mask) != 0); return; }
        }
    }
}
void MrrAres::video(ares::Node::Video::Screen, const uint32_t* buffer, uint32_t pitch, uint32_t w, uint32_t h) {
    const auto area = raster ? raster(w, h) : MrrRaster{0, 0, w, h};
    if(observePresentation) {
        ++presentation.callbacks;
        presentation.sourceWidth=w;presentation.sourceHeight=h;presentation.sourcePitchBytes=pitch;
        presentation.left=area.left;presentation.top=area.top;presentation.width=area.width;presentation.height=area.height;
        presentation.strideX=area.strideX;presentation.strideY=area.strideY;presentation.accepted=0;
        presentation.videoHostNanoseconds=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count();
    }
    if (!buffer || !area.width || !area.height || area.width > 2048 || area.height > 1024 || pitch / 4 < w ||
        area.left + (area.width - 1) * area.strideX >= w || area.top + (area.height - 1) * area.strideY >= h) { return; }
    const auto start = Clock::now();
    if(observePresentation) {
        if(w<=2048&&h<=1024) {
            upstreamPixels.resize(size_t(w)*h);
            for(unsigned y=0;y<h;++y)std::copy_n(buffer+size_t(y)*(pitch/4),w,upstreamPixels.data()+size_t(y)*w);
        } else upstreamPixels.clear();
        ++presentation.publications;presentation.publicationRun=presentation.runs;presentation.accepted=1;
    }
    width = area.width;
    height = area.height;
    pixels.resize(static_cast<size_t>(width) * height * 4);
    for (unsigned y = 0; y < height; ++y) {
        const auto* row = buffer + (pitch / 4) * (area.top + y * area.strideY) + area.left;
        for (unsigned x = 0; x < width; ++x) {
            const auto value = row[x * area.strideX];
            const auto i = (y * width + x) * 4;
            pixels[i] = static_cast<uint8_t>(value >> 16);
            pixels[i + 1] = static_cast<uint8_t>(value >> 8);
            pixels[i + 2] = static_cast<uint8_t>(value);
            pixels[i + 3] = 255;
        }
    }
    presented_ = true;
    costs.pixels += elapsed(start);
}
void MrrAres::audio(ares::Node::Audio::Stream stream) {
    const auto start = Clock::now();
    auto found = std::ranges::find(audioChannels_, stream, &AudioChannel::stream);
    while (stream->pending()) {
        double stereo[2]{};
        const auto channels = stream->read(stereo);
        if (channels && found != audioChannels_.end() && found->count + 2 <= samples.size()) {
            samples[found->count++] += static_cast<float>(stereo[0]);
            samples[found->count++] += static_cast<float>(channels == 1 ? stereo[0] : stereo[1]);
            sampleCount = std::max(sampleCount, found->count);
        }
    }
    costs.audio += elapsed(start);
}
void MrrAres::event(ares::Event event) {
    if (event != ares::Event::Step) { return; }
    const auto start = Clock::now();
    for (auto& region : regions) {
        if (region.read && (captureEnabled || !region.graphics())) {
            region.read(region.data); region.published = true;
        }
    }
    costs.snapshot += elapsed(start);
    captured_ = true;
    if(observePresentation) {
        ++presentation.snapshots;
        presentation.snapshotHostNanoseconds=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count();
        if(presentationDevice) presentationDevice(presentation.device);
    }
}

MrrAres* mrrAresOpen(unsigned system, const uint8_t* data, size_t size) {
    return mrrAresOpenConfigured(system, data, size, nullptr, 0, nullptr);
}
MrrAres* mrrAresOpenConfigured(unsigned system, const uint8_t* data, size_t size,
    const uint8_t* firmware, size_t firmwareSize, const char* cuePath) {
    return mrrAresOpenPersistent(system,data,size,firmware,firmwareSize,cuePath,nullptr,0);
}
MrrAres* mrrAresOpenPersistent(unsigned system,const uint8_t* data,size_t size,
    const uint8_t* firmware,size_t firmwareSize,const char* cuePath,const MrrAresSaveData* saves,unsigned count){
    return mrrAresOpenPersistentOptions(system,data,size,firmware,firmwareSize,cuePath,saves,count,1);
}
MrrAres* mrrAresOpenPersistentOptions(unsigned system,const uint8_t* data,size_t size,
    const uint8_t* firmware,size_t firmwareSize,const char* cuePath,const MrrAresSaveData* saves,unsigned count,int n64GpuAcceleration){
    const MrrAresSessionOptions options{1,1,0};
    return mrrAresOpenSession(system,data,size,firmware,firmwareSize,cuePath,saves,count,n64GpuAcceleration,&options);
}
MrrAres* mrrAresOpenSession(unsigned system,const uint8_t* data,size_t size,
    const uint8_t* firmware,size_t firmwareSize,const char* cuePath,const MrrAresSaveData* saves,unsigned count,int n64GpuAcceleration,const MrrAresSessionOptions* options){
    const unsigned ports=system==MRR_N64?15:system==MRR_GBA?1:3;
    if(!options||options->version!=1||(options->controllerMask&~ports)||(options->ps1CardMask&~3U)||(options->ps1CardMask&&system!=MRR_PS1))return nullptr;
    if(n64GpuAcceleration!=0&&n64GpuAcceleration!=1)return nullptr;
    const auto open = loader(system);
    if (!open || ((!data || !size) && !cuePath) || firmwareSize > 512*1024 || (firmwareSize&&!firmware)||count>3||(count&&!saves)) { return nullptr; }
    try {
        const std::scoped_lock guard(platformLifetime);
        if (ares::platform) { return nullptr; }
        auto core = std::make_unique<MrrAres>();
        core->system = system;core->n64GpuAcceleration=n64GpuAcceleration!=0;core->options=*options;
        for(unsigned i=0;i<count;++i){
            if(!saves[i].name||!saves[i].data||!saves[i].size||saves[i].size>128*1024)return nullptr;
            const std::string name=saves[i].name;
            if((name!="save.ram"&&name!="save.eeprom"&&name!="save.flash"&&name!="card-1.mcd"&&name!="card-2.mcd")||std::ranges::find(core->initialSaves,name,&MrrAres::SaveMedia::name)!=core->initialSaves.end())return nullptr;
            core->initialSaves.push_back({name,{saves[i].data,saves[i].data+saves[i].size}});
        }
        if(firmwareSize)core->firmware.assign(firmware,firmware+firmwareSize);
        if(cuePath)core->discPath=cuePath;
        core->systemPak = std::make_shared<nall::vfs::directory>();
        core->cartridgePak = std::make_shared<nall::vfs::directory>();
        ares::platform = core.get();
        if (!open(*core, system, {data, size})) { lastLoadFailure=core->loadFailure; return nullptr; }
        for(const auto& initial:core->initialSaves)if(std::ranges::find(core->saveDevices,initial.name,[](const auto& v){return v.first;})==core->saveDevices.end()){lastLoadFailure="INTEGRATION_LIMITATION: save file does not belong to a connected cartridge device";return nullptr;}
        core->begin();
        return core.release();
    } catch (...) { lastLoadFailure="Exception during native content initialization";return nullptr; }
}
unsigned mrrAresProgressRestrictions(unsigned system,const uint8_t*data,size_t size){
    if(!data||size<16)return 0;
    try{
        if(system==MRR_GBA){const auto info=gbaProgress({data,size});return info?
            (info->dynamicEeprom?MRR_PROGRESS_DYNAMIC_EEPROM:0)|(info->rtc?MRR_PROGRESS_RTC:0):0;}
        if(system<=MRR_NES_PAL){const auto info=mrr::nesLayout({data,size},size);
            if(info&&info->nes20&&((data[11]>>4)||((data[10]&15)&&(data[10]>>4))))return MRR_PROGRESS_NES_NV_LAYOUT;}
    }catch(...){}return 0;
}
int mrrAresDescribeSaves(unsigned system,const uint8_t* data,size_t size,MrrAresSaveData* output,unsigned capacity){
    if(!data||!size)return -1;
    try{
        std::vector<MrrAresSaveData> result;
        if(system<=MRR_NES_PAL){
            const auto layout=mrr::nesLayout({data,size},size);if(!layout)return -1;
            if(layout->battery&&layout->programRam&&!(mrrAresProgressRestrictions(system,data,size)&MRR_PROGRESS_NES_NV_LAYOUT))result.push_back({"save.ram",layout->programRam,nullptr});
        }else if(system==MRR_MASTER_SYSTEM||system==MRR_MARK_III)result.push_back({"save.ram",32*1024,nullptr});
        else if(system==MRR_GENESIS||system==MRR_MEGA_DRIVE||system==MRR_GBA){
            const auto storage=system==MRR_GBA?gbaProgress({data,size}):genesisProgress({data,size});if(!storage)return -1;
            if(storage->size){const char*name=storage->name=="save.ram"?"save.ram":storage->name=="save.flash"?"save.flash":"save.eeprom";result.push_back({name,storage->size,nullptr});}
        }else if(system==MRR_SNES||system==MRR_SUPER_FAMICOM){
            const auto hash=nall::Hash::SHA256(std::span(data,size)).digest();
            if(!mrr::snesLabBoot(std::string_view(hash.data(),hash.size()))){auto info=analyzeSnesMedia({data,size});if(!info)return -1;if(info->ramBytes)result.push_back({"save.ram",info->ramBytes,nullptr});}
        }
#ifdef MRR_NATIVE_N64
        else if(system==MRR_N64){
            const bool demo=size==0x20000&&data[0]==0x80&&!std::memcmp(data+0x40,"MRRN64",6);
            if(!demo){auto info=analyzeN64Media({data,size});if(!info)return -1;
                if(info->eeprom)result.push_back({"save.eeprom",info->eeprom,nullptr});
                if(info->sram)result.push_back({"save.ram",info->sram,nullptr});
                if(info->flash)result.push_back({"save.flash",info->flash,nullptr});}
        }
#endif
        else return -1;
        if(result.size()>capacity||(!output&&!result.empty()))return -1;
        std::copy(result.begin(),result.end(),output);return int(result.size());
    }catch(...){return -1;}
}
int mrrAresExportSaves(MrrAres* core,MrrAresSaveData* output,unsigned capacity){
    if(!core||core->owner!=std::this_thread::get_id()||core->running||core->saveDevices.size()>capacity||(!output&&!core->saveDevices.empty()))return -1;
    if(core->ps1CardBusy&&core->ps1CardBusy())return -1;
    try{core->root->save();for(unsigned i=0;i<core->saveDevices.size();++i){const auto& [name,size]=core->saveDevices[i];
        const int card=name=="card-1.mcd"?0:name=="card-2.mcd"?1:-1;
        auto fp=card>=0?core->cardPaks[card]->read("save.card"):core->cartridgePak->read(name.c_str());
        if(!fp||fp->size()!=size)return -1;output[i]={name.c_str(),size,fp->data()};}return int(core->saveDevices.size());}catch(...){return -1;}
}
const char* mrrAresLastLoadFailure(void) {return lastLoadFailure;}
void mrrAresClose(MrrAres* core) {
    const std::scoped_lock guard(platformLifetime);
    delete core;
}
void mrrAresReset(MrrAres* core) { core->reset(); }
double mrrAresRate(const MrrAres* core) { return core->rate; }
int mrrAresSupports(unsigned system) { return loader(system) != nullptr; }
int mrrAresStep(MrrAres* core, unsigned buttons) { return core->step(buttons); }
unsigned mrrAresBoundaryFlags(const MrrAres* core) {return core?core->boundaryFlags():0;}
void mrrAresAnalog(MrrAres* core, int x, int y) {
    core->pads[0].x = std::clamp(x, -32767, 32767);
    core->pads[0].y = std::clamp(y, -32767, 32767);
}
int mrrAresPortInput(MrrAres* core,unsigned port,unsigned buttons,int x,int y){
    if(!core||core->owner!=std::this_thread::get_id()||core->running||port>=4||!(core->options.controllerMask&(1U<<port)))return 0;
    core->pads[port]={buttons,std::clamp(x,-32767,32767),std::clamp(y,-32767,32767)};return 1;
}
unsigned mrrAresControllerMask(const MrrAres* core){return core?core->options.controllerMask:0;}
int mrrAresSetControllerMask(MrrAres* core,unsigned mask){
    if(!core||core->owner!=std::this_thread::get_id()||core->running||mask>15)return 0;
    if(mask==core->options.controllerMask)return 1;
    if(core->system==MRR_GBA)return 0; // Built-in keypad, no removable controller port.
    if(core->ps1CardBusy&&core->ps1CardBusy())return 0;
    for(unsigned i=0;i<4;++i){
        if((mask&(1U<<i))&&!core->controllerPorts[i])return 0;
        if(((mask^core->options.controllerMask)&(1U<<i))&&
           (!core->controllerPorts[i]||!core->controllerPorts[i]->hotSwappable()))return 0;
    }
    bool success=true;
    for(unsigned i=0;i<4;++i)if((mask^core->options.controllerMask)&(1U<<i)){
        const auto port=core->controllerPorts[i];core->pads[i]={};
        if(mask&(1U<<i)){
            try{if(!core->connect(port,core->controllerPeripherals[i])){port->disconnect();success=false;}}
            catch(...){port->disconnect();success=false;}
        }else port->disconnect();
    }
    unsigned actual{};for(unsigned i=0;i<4;++i)if(core->controllerPorts[i]&&core->controllerPorts[i]->connected())actual|=1U<<i;
    core->options.controllerMask=actual;return success&&actual==mask;
}
unsigned mrrAresPs1CardBusy(const MrrAres* core){
    if(!core||core->owner!=std::this_thread::get_id()||core->running)return 3;
    return core->ps1CardBusy?core->ps1CardBusy():0;
}
unsigned mrrAresPs1CardMask(const MrrAres* core){
    if(!core||core->owner!=std::this_thread::get_id()||core->running)return 0;
    return core->ps1CardMask?core->ps1CardMask():0;
}
int mrrAresPs1CardMount(MrrAres* core,unsigned port,int connected,const uint8_t* data,size_t size){
    if(!core||core->owner!=std::this_thread::get_id()||core->running||!core->ps1CardMount||port>=2||
       (connected!=0&&connected!=1)||size>128*1024||(!data&&size)||(!connected&&(data||size)))return 0;
    if(core->ps1CardBusy&&core->ps1CardBusy())return 0;
    try{return core->ps1CardMount(port,connected!=0,{data,size});}catch(...){return 0;}
}
int mrrAresPs1Eject(MrrAres* core){
    if(!core||core->owner!=std::this_thread::get_id()||core->running||!core->ps1Eject)return 0;
    try{return core->ps1Eject();}catch(...){return 0;}
}
int mrrAresPs1Insert(MrrAres* core,const char* path){
    if(!core||core->owner!=std::this_thread::get_id()||core->running||!path||!core->ps1Insert)return 0;
    try{return core->ps1Insert(path);}catch(...){return 0;}
}
void mrrAresCapture(MrrAres* core, int enabled) {
    if (core->captureControl) { core->captureControl(enabled != 0); }
    core->captureEnabled = enabled != 0;
    for (auto& region : core->regions) if (region.graphics() && region.read) {
        std::ranges::fill(region.data, 0); region.published = false;
    }
}
const uint8_t* mrrAresVideo(const MrrAres* core, unsigned* width, unsigned* height) {
    *width = core->width;
    *height = core->height;
    return core->pixels.data();
}
int mrrAresObservePresentation(MrrAres* core,int enabled) {
    if(!core||core->running||core->owner!=std::this_thread::get_id())return 0;
    core->observePresentation=enabled!=0;core->presentation={};core->upstreamPixels.clear();return 1;
}
int mrrAresPresentationInfo(const MrrAres* core,MrrAresPresentationInfo* out) {
    if(!core||!out||!core->observePresentation||core->running||core->owner!=std::this_thread::get_id())return 0;
    *out=core->presentation;out->boundaryFlags=core->boundaryFlags();
    for(unsigned i=0;i<4;++i)out->device[24+i]=core->pads[i].buttons;
    return 1;
}
const uint32_t* mrrAresUpstreamVideo(const MrrAres* core,size_t* pixels) {
    if(pixels)*pixels=0;
    if(!core||!pixels||!core->observePresentation||core->running||core->owner!=std::this_thread::get_id())return nullptr;
    *pixels=core->upstreamPixels.size();return core->upstreamPixels.data();
}
const float* mrrAresAudio(const MrrAres* core, unsigned* count) { *count = core->sampleCount; return core->samples.data(); }
unsigned mrrAresRegionCount(const MrrAres* core) { return static_cast<unsigned>(core->regions.size()); }
int mrrAresRegion(const MrrAres* core, unsigned index, MrrAresRegion* out) {
    if (index >= core->regions.size()) { return 0; }
    *out = core->regions[index].spec;
    return 1;
}
const uint8_t* mrrAresMemory(const MrrAres* core, unsigned index) {
    if (index >= core->regions.size()) return nullptr;
    const auto& region = core->regions[index];
    if (region.graphics() && (!core->captureEnabled || (region.read && !region.published))) return nullptr;
    return region.data.data();
}
void mrrAresFrameCosts(const MrrAres* core, MrrAresCosts* out) { *out = core->costs; }
