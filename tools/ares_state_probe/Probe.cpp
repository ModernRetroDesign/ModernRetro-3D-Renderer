// SPDX-License-Identifier: MIT
// Disposable frontend/observer. No core source, MMIO reads, synchronization,
// GPU waits, serializer changes or emulated-memory writes are used to observe.
#include <fstream>
#include <mutex>
#include <cstring>
#include <nlohmann/json.hpp>
#include <n64/n64.hpp>
#include <ps1/ps1.hpp>
#include <nall/vfs/cdrom.hpp>
#include "N64Media.hpp"
#undef dllexport
#ifdef PROBE_INTEGRATED
#include "NativeHost.hpp"
#endif
#undef register
using json=nlohmann::json;
namespace nintendo64=ares::Nintendo64;
namespace ps1=ares::PlayStation;
#define API extern "C" __declspec(dllexport)

namespace {
std::string text;
std::vector<uint8_t> memoryCopy, stateCopy;
std::vector<uint8_t> readFile(const char* name) {
  std::ifstream f(name,std::ios::binary);
  return {std::istreambuf_iterator<char>(f),{}};
}
std::string digest(const void* data,size_t size) {
  auto s=nall::Hash::SHA256(std::span(static_cast<const uint8_t*>(data),size)).digest();
  return {s.data(),s.size()};
}
template<class C> json cpuState(const C& c) {
  json j;
  j["pc"]=uint64_t(c.ipu.pc);
  j["gpr"]=json::array();
  for(unsigned i=0;i<32;++i) {
    if constexpr(requires{c.ipu.r[i].u64;}) j["gpr"].push_back(uint64_t(c.ipu.r[i].u64));
    else j["gpr"].push_back(uint64_t(c.ipu.r[i]));
  }
  if constexpr(requires{c.ipu.lo.u64;}) {j["lo"]=uint64_t(c.ipu.lo.u64);j["hi"]=uint64_t(c.ipu.hi.u64);}
  else {j["lo"]=uint64_t(c.ipu.lo);j["hi"]=uint64_t(c.ipu.hi);}
  if constexpr(requires{c.pipeline.address;}) {
    j["pipelineAddress"]=uint64_t(c.pipeline.address);j["pipelineInstruction"]=uint64_t(c.pipeline.instruction);
  } else {
    j["pipelinePc"]=uint64_t(c.pipeline.pc);j["pipelineNextPc"]=uint64_t(c.pipeline.nextpc);
    j["pipelineState"]=uint64_t(c.pipeline.state);j["pipelineNextState"]=uint64_t(c.pipeline.nstate);
  }
  if constexpr(requires{c.accruedCycles;}) {j["accruedCycles"]=uint64_t(c.accruedCycles);j["cyclesUntilForcedSync"]=int64_t(c.cyclesUntilForcedSync);}
  if constexpr(requires{c.clock();}) j["clock"]=uint64_t(c.clock());
  else j["clock"]=int64_t(c.clock);
  return j;
}
template<class D> json discState(const D& d) {
  json j;
  if constexpr(requires{d.drive.lba.current;}) {
    j["lbaCurrent"]=int64_t(d.drive.lba.current);j["lbaRequest"]=int64_t(d.drive.lba.request);
    j["lbaPending"]=uint64_t(d.drive.lba.pending);j["sectorOffset"]=uint64_t(d.drive.sector.offset);
    j["sectorTrack"]=uint64_t(d.drive.sector.track);j["sectorSha256"]=digest(d.drive.sector.data,sizeof d.drive.sector.data);
  } else j["lbaFieldsUnavailable"]=true;
  if constexpr(requires{d.command.current.command;}) {
    j["command"]=uint64_t(d.command.current.command);j["commandPending"]=uint64_t(d.command.current.pending);
    j["commandCounter"]=int64_t(d.command.current.counter);j["queuedPending"]=uint64_t(d.command.queued.pending);
    j["irqFlag"]=uint64_t(d.irq.flag);j["irqMask"]=uint64_t(d.irq.mask);
  } else j["commandFieldsUnavailable"]=true;
  return j;
}
template<class G> json gpuState(const G& g) {
  json j;
  if constexpr(requires{g.io.hcounter;}) {
    j["hcounter"]=uint64_t(g.io.hcounter);j["vcounter"]=uint64_t(g.io.vcounter);j["field"]=uint64_t(g.io.field);
    j["displayDisable"]=uint64_t(g.io.displayDisable);j["displayStartX"]=uint64_t(g.io.displayStartX);j["displayStartY"]=uint64_t(g.io.displayStartY);
  }
  return j;
}
json observe(unsigned system) {
  json j;
  if(system==10) {
    j["cpu"]=cpuState(nintendo64::cpu);
    j["vi"]={{"clock",int64_t(nintendo64::vi.clock)},{"vcounter",uint64_t(nintendo64::vi.io.vcounter)},
      {"field",uint64_t(nintendo64::vi.io.field)},{"dramAddress",uint64_t(nintendo64::vi.io.dramAddress)},
      {"width",uint64_t(nintendo64::vi.io.width)},{"colorDepth",uint64_t(nintendo64::vi.io.colorDepth)},
      {"gpuOutputValid",nintendo64::vi.gpuOutputValid},{"refreshed",nintendo64::vi.refreshed}};
    const auto& c=nintendo64::rdp.command;
    j["rdp"]={{"clock",int64_t(nintendo64::rdp.clock)},{"start",uint64_t(c.start)},{"end",uint64_t(c.end)},
      {"current",uint64_t(c.current)},{"bufferBusy",uint64_t(c.bufferBusy)},{"pipeBusy",uint64_t(c.pipeBusy)},
      {"tmemBusy",uint64_t(c.tmemBusy)},{"freeze",uint64_t(c.freeze)},{"ready",uint64_t(c.ready)}};
    j["rsp"]={{"clock",int64_t(nintendo64::rsp.clock)}};
    j["gpuBackend"]={{"enabled",nintendo64::vulkan.enable},{"instancePresent",nintendo64::vulkan.implementation!=nullptr},
      {"pendingQueueAndGpuStateAvailable",false}};
  } else {
    j["cpu"]=cpuState(ps1::cpu);j["disc"]=discState(ps1::disc);j["gpu"]=gpuState(ps1::gpu);
    j["threadClocks"]={{"cpu",uint64_t(ps1::cpu.clock())},{"gpu",uint64_t(ps1::gpu.clock())},{"spu",uint64_t(ps1::spu.clock())}};
    j["schedulerSynchronize"]=ps1::scheduler.getSynchronize();
    j["scratchpadSha256"]=digest(ps1::cpu.scratchpad.data,1024);
  }
  return j;
}
void readRam(unsigned system) {
  if(system==10) {
    memoryCopy.resize(nintendo64::rdram.ram.size);
    for(size_t i=0;i<memoryCopy.size();++i) memoryCopy[i]=nintendo64::rdram.ram.data[i^3];
  } else memoryCopy.assign(ps1::cpu.ram.data,ps1::cpu.ram.data+ps1::cpu.ram.size);
}

#ifndef PROBE_INTEGRATED
struct Frontend final:ares::Platform {
  unsigned system{},buttons{};int x{},y{};
  ares::Node::System root;
  ares::VFS::Pak sys=std::make_shared<nall::vfs::directory>(),cart=std::make_shared<nall::vfs::directory>();
  std::mutex videoMutex;
  std::vector<uint8_t> pixels;
  std::vector<float> samples;
  std::vector<std::pair<ares::Node::Audio::Stream,size_t>> audioStreams;
  std::vector<std::string> tracePrefix;
  std::vector<json> traceCpu;
  uint64_t traceCount{};
  bool ownedContent{};
  unsigned width{},height{},videoCount{},statusCount{};
  std::string lastStatus;
  ares::VFS::Pak pak(ares::Node::Object node) override {return node->cast<ares::Node::System>()?sys:cart;}
  void input(ares::Node::Input::Input node) override {
    if(auto a=node->cast<ares::Node::Input::Axis>()){a->setValue(node->name()=="X-Axis"?x:y);return;}
    if(auto b=node->cast<ares::Node::Input::Button>()) {
      const std::pair<const char*,unsigned> map[]={{"Right",1},{"Left",2},{"Up",4},{"Down",8},{"A",16},{"Cross",16},{"B",32},{"Circle",32},{"Select",64},{"Start",128},{"Square",512},{"Triangle",1024},{"L",2048},{"L1",2048},{"R",4096},{"R1",4096},{"Z",8192},{"C-Up",16384},{"C-Down",32768},{"C-Left",65536},{"C-Right",131072},{"L2",262144},{"R2",524288}};
      for(const auto& [name,mask]:map)if(node->name()==name){b->setValue(bool(buttons&mask));return;}
    }
  }
  void video(ares::Node::Video::Screen,const uint32_t* data,uint32_t pitch,uint32_t w,uint32_t h) override {
    std::lock_guard lock(videoMutex);unsigned stride=system==10&&ownedContent?2:1;
    width=w/stride;height=h;pixels.resize(size_t(width)*h*4);++videoCount;
    for(unsigned yy=0;yy<h;++yy)for(unsigned xx=0;xx<width;++xx){auto v=data[size_t(yy)*pitch/4+xx*stride];auto i=(size_t(yy)*width+xx)*4;pixels[i]=v>>16;pixels[i+1]=v>>8;pixels[i+2]=v;pixels[i+3]=255;}
  }
  void audio(ares::Node::Audio::Stream stream) override {
    auto found=std::ranges::find(audioStreams,stream,[](const auto& p){return p.first;});
    while(stream->pending()){double a[2]{};auto count=stream->read(a);if(count&&found!=audioStreams.end()){
      auto& at=found->second;if(samples.size()<at+2)samples.resize(at+2,0);
      samples[at++]+=float(a[0]);samples[at++]+=float(count==1?a[0]:a[1]);}}
  }
  void status(nall::string_view s) override {lastStatus.assign(s.data(),s.size());++statusCount;}
  void log(ares::Node::Debugger::Tracer::Tracer node,nall::string_view s) override {
    if(node->component()=="CPU"&&node->name()=="Instruction"){
      ++traceCount;if(tracePrefix.size()<4096)tracePrefix.emplace_back(s.data(),s.size());
      if(traceCpu.size()<64)traceCpu.push_back(cpuState(ps1::cpu));
    }
  }
  bool connect(ares::Node::Port p,const char* name=nullptr){if(!p||!(name?p->allocate(name):p->allocate()))return false;p->connect();return true;}
  bool open(const char* media,const char* firmware,bool owned,bool gpu) {
    ownedContent=owned;
    auto bytes=readFile(media),bios=readFile(firmware);
    if(system==10) {
      if(owned) {
        std::array<uint32_t,16> words{0x3c08b000,0x35081000,0x3c09a001,0x3c0ab002,0x8d0b0000,0xad2b0000,0x25080004,0x25290004,0x150afffb,0,0x3c1da03f,0x37bdfff0,0x3c198001,0x03200008,0,0};
        bios.assign(0x7c0,0);for(size_t i=0;i<words.size();++i)for(unsigned b=0;b<4;++b)bios[i*4+b]=words[i]>>(24-b*8);
        cart->setAttribute("title","Original owned N64 fixture");cart->setAttribute("region","NTSC");cart->setAttribute("cic","CIC-NUS-6102");cart->append("program.rom",{bytes.data(),bytes.size()});
      } else {
        auto info=analyzeN64Media(bytes);if(!info||bios.size()!=0x7c0)return false;
        cart->setAttribute("title","Local Nintendo 64 cartridge");cart->setAttribute("region",info->region.c_str());cart->setAttribute("cic",info->cic.c_str());
        cart->append("program.rom",{info->rom.data(),info->rom.size()});cart->append("manifest.bml",{reinterpret_cast<const uint8_t*>(info->manifest.data()),info->manifest.size()});
        for(auto [name,size]:{std::pair{"save.eeprom",info->eeprom},{"save.ram",info->sram},{"save.flash",info->flash}})if(size){cart->append(name,size);auto f=cart->write(name);std::fill_n(f->data(),size,0xff);}
      }
      sys->append("pif.ntsc.rom",{bios.data(),bios.size()});
      nintendo64::option("Enable GPU acceleration",gpu?"true":"false");nintendo64::option("Quality","SD");nintendo64::option("Homebrew Mode","false");nintendo64::option("Recompiler",owned?"false":"true");nintendo64::option("Weave Deinterlacing","false");nintendo64::option("Expansion Pak",owned?"false":"true");nintendo64::option("Disable Video Interface Processing",owned?"true":"false");
      if(!nintendo64::load(root,"[Nintendo] Nintendo 64 (NTSC)")||!connect(nintendo64::cartridgeSlot.port)||!connect(nintendo64::controllerPort1.port,"Gamepad"))return false;
    } else {
      if(owned){bios.assign(512*1024,0);uint32_t reset[]{0x3c088003,0x01000008,0};for(unsigned i=0;i<3;++i)for(unsigned b=0;b<4;++b)bios[i*4+b]=reset[i]>>(b*8);cart->append("program.exe",{bytes.data(),bytes.size()});}
      else {text="Disc open or BIOS size";auto cd=nall::vfs::cdrom::open(media);if(!cd||bios.size()!=512*1024){text+="; BIOS bytes="+std::to_string(bios.size());return false;}cart->append("cd.rom",cd);}
      sys->append("bios.rom",{bios.data(),bios.size()});cart->setAttribute("title","Local PlayStation content");cart->setAttribute("region","NTSC-U");cart->setAttribute("audio",false);cart->setAttribute("executable",owned);
      ps1::option("Homebrew Mode",owned?"true":"false");
      text="PS1 system load";if(!ps1::load(root,"[Sony] PlayStation (NTSC-U)"))return false;
      text="PS1 disc connect";if(!connect(ps1::disc.tray))return false;
      text="PS1 gamepad connect";if(!connect(ps1::controllerPort1.port,"Digital Gamepad"))return false;
    }
    for(auto stream:root->find<ares::Node::Audio::Stream>()){stream->setResamplerFrequency(48000);audioStreams.emplace_back(stream,0);}
    root->power(false);return true;
  }
  ~Frontend(){if(root)root->unload();ares::platform=nullptr;}
};
Frontend* active=nullptr;
#endif
}

API const char* probeObserve(void* core,unsigned system) {
  try {
#ifdef PROBE_INTEGRATED
    auto* h=static_cast<MrrAres*>(core);if(!h||h->running||h->owner!=std::this_thread::get_id())return "{}";
#endif
    auto j=observe(system);
#ifdef PROBE_INTEGRATED
    j["output"]={{"videoWidth",h->width},{"videoHeight",h->height},{"videoSha256",digest(h->pixels.data(),h->pixels.size())},{"audioSamples",h->sampleCount/2},{"audioSha256",digest(h->samples.data(),h->sampleCount*sizeof(float))}};
#else
    if(!active)return "{}";std::lock_guard lock(active->videoMutex);
    j["output"]={{"videoWidth",active->width},{"videoHeight",active->height},{"videoPublications",active->videoCount},{"videoSha256",digest(active->pixels.data(),active->pixels.size())},{"audioSamples",active->samples.size()/2},{"audioSha256",digest(active->samples.data(),active->samples.size()*sizeof(float))}};
    if(active->traceCount)j["trace"]={{"instructionCount",active->traceCount},{"prefix",active->tracePrefix},{"firstInstructionCpuStates",active->traceCpu}};
#endif
    text=j.dump();return text.c_str();
  }catch(...){return "{}";}
}
API const uint8_t* probeRam(unsigned system,size_t* size) {readRam(system);*size=memoryCopy.size();return memoryCopy.data();}
API const uint8_t* probePixels(void* core,size_t* size,unsigned* width,unsigned* height) {
#ifdef PROBE_INTEGRATED
  auto* h=static_cast<MrrAres*>(core);memoryCopy=h->pixels;*width=h->width;*height=h->height;
#else
  std::lock_guard lock(active->videoMutex);memoryCopy=active->pixels;*width=active->width;*height=active->height;
#endif
  *size=memoryCopy.size();return memoryCopy.data();
}
#ifndef PROBE_INTEGRATED
API void probeTrace(int enabled) {
  // Supported upstream debugger configuration only; no instruction stepping,
  // execution redirection, emulated-memory write or CPU register mutation.
  if(active&&active->system==11){auto t=ps1::cpu.debugger.tracer.instruction;t->setDepth(0);t->setMask(false);t->setFile(enabled);}
}
API const char* probeLastError(){return text.c_str();}
API void* probeOpen(unsigned system,const char* media,const char* firmware,int owned,int gpu) {
  if(active)return nullptr;auto h=std::make_unique<Frontend>();h->system=system;ares::platform=h.get();
  try{if(!h->open(media,firmware,owned,gpu))return nullptr;}catch(...){return nullptr;}active=h.release();return active;
}
API int probeStep(unsigned buttons,int x,int y) {
  if(!active)return 0;active->buttons=buttons;active->x=x;active->y=y;active->samples.clear();active->traceCount=0;active->tracePrefix.clear();active->traceCpu.clear();for(auto& p:active->audioStreams)p.second=0;active->root->run();return 1;
}
API const uint8_t* probeSave(size_t* size) {active->samples.clear();for(auto& p:active->audioStreams)p.second=0;auto s=active->root->serialize(true);stateCopy.assign(s.data(),s.data()+s.size());*size=stateCopy.size();return stateCopy.data();}
API int probeLoad(const uint8_t* data,size_t size,int desktopUndo) {
  if(desktopUndo){auto undo=active->root->serialize(true);}
  nall::serializer s(data,uint32_t(size));bool ok=active->root->unserialize(s);active->samples.clear();for(auto& p:active->audioStreams)p.second=0;return ok;
}
API void probeClose(){delete active;active=nullptr;}
#endif
