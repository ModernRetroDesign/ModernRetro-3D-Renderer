// SPDX-License-Identifier: MIT
// Local retail save probe. Inputs run normally; no emulator memory/state writes.
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
template<class T>T value(mrr::EmulatorResult<T> result){if(auto* p=std::get_if<T>(&result))return *p;throw std::runtime_error("Native observation unavailable");}
void check(mrr::EmulatorResult<> result,const std::string& why){if(!std::holds_alternative<std::monostate>(result))throw std::runtime_error(why);}
std::uint64_t digest(std::span<const std::byte> bytes){std::uint64_t h=14695981039346656037ULL;for(auto b:bytes)h=(h^std::to_integer<unsigned>(b))*1099511628211ULL;return h;}
std::vector<std::byte> disk(const std::filesystem::path& p){std::ifstream in(p,std::ios::binary);std::vector<char> b{std::istreambuf_iterator<char>(in),{}};std::vector<std::byte> out(b.size());std::ranges::transform(b,out.begin(),[](char c){return std::byte(static_cast<unsigned char>(c));});return out;}
void image(const std::string&prefix,const mrr::VideoFrame&video){
    if(video.boundary==mrr::VideoBoundary::unavailable||video.rgba8.empty())return;
    std::ofstream ppm(prefix+".native.ppm",std::ios::binary);ppm<<"P6\n"<<video.width<<' '<<video.height<<"\n255\n";
    for(std::size_t i=0;i<video.rgba8.size();i+=4)for(unsigned c=0;c<3;++c)ppm.put(char(std::to_integer<unsigned char>(video.rgba8[i+c])));
    if(!ppm)throw std::runtime_error("Private native image publication failed");
}
}
int main(int argc,char** argv){
    try{
        if(argc!=9)throw std::runtime_error("Usage: probe ROM FIRMWARE_ROOT SAVE_ROOT RECIPE OUTPUT_PREFIX DEVICE write_or_read CAPTURE_0_OR_1");
        std::ifstream in(argv[4]);const auto recipe=mrr::compatibility::Manifest::parse(std::string(std::istreambuf_iterator<char>(in),{}));
        std::ifstream dll(std::filesystem::absolute(argv[0]).parent_path()/"mrr_ares_native.dll",std::ios::binary);std::vector<uint8_t> binary{std::istreambuf_iterator<char>(dll),{}};
        const auto binaryDigest=mrr::cartridgeSha256(binary);if(!binaryDigest||*binaryDigest!=recipe.backendBinaryDigest)throw std::runtime_error("Recipe does not identify the actual native integration DLL");
        const std::string mode=argv[7];if(mode!="write"&&mode!="read"&&mode!="boot")throw std::runtime_error("Unknown probe mode");
        mrr::AresAdapter core;check(core.initialize(),"Initialize failed");if(!core.selectSystem(recipe.system)||!core.configureFirmware(argv[2]))throw std::runtime_error("Configuration unavailable");core.configureSaveRoot(argv[3]);
        auto loaded=core.loadRom(argv[1]);check(loaded,core.loadDiagnostic());if(core.cartridge()->sha256!=recipe.sha256)throw std::runtime_error("Content identity mismatch");
        if(!core.graphicsCapture(std::string_view(argv[8])=="1"))throw std::runtime_error("Capture control unavailable");
        const auto file=std::filesystem::absolute(argv[3])/"ares"/recipe.system/recipe.sha256/argv[6];
        const bool existed=std::filesystem::exists(file);const auto initial=value(core.exportBattery());
        if(existed&&initial!=disk(file))throw std::runtime_error("Save was not loaded exactly before execution");
        nlohmann::json report{{"title",recipe.title},{"sha256",recipe.sha256},{"backendBinarySha256",*binaryDigest},{"mode",mode},{"capture",std::string_view(argv[8])=="1"},{"configuration",core.configurationIdentity()},{"saveBytes",initial.size()},{"loadedExistingFile",existed},{"initialSaveDigest",digest(initial)}};
        if(mode!="write"&&!existed)throw std::runtime_error("Read/boot probe requires an existing private save");
        if(mode!="read")for(unsigned step=1;step<=recipe.frameCount();++step){check(core.setInput(recipe.inputAt(step)),"Input failed");check(core.stepFrame(),"Native step failed");
            if(recipe.captureImages&&std::ranges::find(recipe.checkpoints,step)!=recipe.checkpoints.end())image(std::string(argv[5])+".frame-"+std::to_string(step),value(core.videoFrame()));}
        const auto final=value(core.exportBattery());const auto frame=value(core.frameNumber());
        const auto video=value(core.videoFrame());const auto videoBefore=digest(video.rgba8);const auto audioBefore=digest(std::as_bytes(value(core.audioSamples()).interleaved));
        std::vector<std::byte> memory;const std::string region=recipe.system=="n64"?"rdram":"cpu-ram";
        for(const auto& r:value(core.memoryRegions()))if(r.id==region)memory.resize(r.size);
        const bool available=std::holds_alternative<std::monostate>(core.readMemory(region,0,memory));const auto before=memory;
        auto flushed=core.flushSaveData();check(flushed,core.saveDiagnostic());
        if(value(core.frameNumber())!=frame||digest(value(core.videoFrame()).rgba8)!=videoBefore||digest(std::as_bytes(value(core.audioSamples()).interleaved))!=audioBefore)throw std::runtime_error("Save flush changed native frame/video/audio observations");
        if(available){check(core.readMemory(region,0,memory),"Snapshot unavailable after flush");if(memory!=before)throw std::runtime_error("Save flush changed exposed RAM");}
        if(disk(file)!=final)throw std::runtime_error("Private file differs from native save export");
        report["steps"]=frame;report["finalSaveDigest"]=digest(final);report["gameChangedSave"]=initial!=final;report["nonBlankBytes"]=std::count_if(final.begin(),final.end(),[](auto b){return b!=std::byte{0xff};});report["flushPreservesObservedRamFrameVideoAudio"]=true;
        if(mode!="read")image(argv[5],video);
        check(core.unloadGame(),core.saveDiagnostic());
        loaded=core.loadRom(argv[1]);check(loaded,core.loadDiagnostic());if(value(core.exportBattery())!=final)throw std::runtime_error("Same-process reopen did not restore exact save bytes");
        report["sameProcessReopenExact"]=true;check(core.unloadGame(),core.saveDiagnostic());
        std::ofstream out(std::string(argv[5])+".private.json");out<<report.dump(2)<<'\n';if(!out)throw std::runtime_error("Cannot write private report");
        std::cout<<recipe.title<<": "<<mode<<" passed; "<<frame<<" steps; "<<final.size()<<" private save bytes\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
