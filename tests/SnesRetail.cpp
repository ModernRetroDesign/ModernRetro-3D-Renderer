// SPDX-License-Identifier: MIT
// Explicit local-only cold-boot comparison tool. Never writes emulator memory.
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
template<class T> T value(mrr::EmulatorResult<T> result){
    if(auto* v=std::get_if<T>(&result))return *v;
    throw std::runtime_error("Native observation unavailable");
}
void check(const mrr::EmulatorResult<>& result){
    if(!std::holds_alternative<std::monostate>(result))throw std::runtime_error("Native operation failed");
}
std::uint64_t digest(std::span<const std::byte> bytes){
    std::uint64_t hash=14695981039346656037ULL;
    for(auto b:bytes)hash=(hash^std::to_integer<unsigned>(b))*1099511628211ULL;
    return hash;
}
}
int main(int argc,char** argv){
    try{
        if(argc!=6)throw std::runtime_error("Usage: probe ROM FIRMWARE_ROOT RECIPE OUTPUT CAPTURE_0_OR_1");
        std::ifstream recipe(argv[3]);
        if(!recipe)throw std::runtime_error("Recipe unreadable");
        const auto manifest=mrr::compatibility::Manifest::parse(std::string(std::istreambuf_iterator<char>(recipe),{}));
        const bool capture=std::string_view(argv[5])=="1";
        mrr::AresAdapter core;check(core.initialize());
        if(!core.selectSystem("snes")||!core.configureFirmware(argv[2]))throw std::runtime_error("Configuration failed");
        const auto loaded=core.loadRom(argv[1]);
        if(!std::holds_alternative<std::monostate>(loaded))throw std::runtime_error(core.loadDiagnostic());
        if(core.cartridge()->sha256!=manifest.sha256)throw std::runtime_error("Content identity mismatch");
        if(!core.graphicsCapture(capture))throw std::runtime_error("Capture control unavailable");
        const auto regions=value(core.memoryRegions());
        const auto ram=std::ranges::find(regions,std::string("cpu-ram"),&mrr::MemoryRegion::id);
        if(ram==regions.end())throw std::runtime_error("WRAM unavailable");
        std::vector<std::byte> memory(static_cast<std::size_t>(ram->size));
        const auto save=std::ranges::find(regions,std::string("save-ram"),&mrr::MemoryRegion::id);
        std::vector<std::byte> saveMemory(save==regions.end()?0:save->size);
        nlohmann::json result{{"sha256",manifest.sha256},{"configuration",core.configurationIdentity()},
            {"recipe",manifest.id},{"initial","normal cold-load; volatile empty cartridge saves; no save-state restore"},
            {"capture",capture},{"wramBytes",memory.size()},{"saveRamBytes",saveMemory.size()},{"frames",nlohmann::json::array()},
            {"digest","FNV-1a-64; complete exposed physical WRAM and cartridge save RAM, native RGBA and native audio per step; no internal state claim"}};
        for(unsigned frame=1;frame<=manifest.frameCount();++frame){
            check(core.setInput(manifest.inputAt(frame)));check(core.stepFrame());
            const auto read=core.readMemory("cpu-ram",0,memory);
            nlohmann::json row{{"step",frame},{"backendFrame",value(core.frameNumber())}};
            if(std::holds_alternative<std::monostate>(read))row["wram"]=digest(memory);
            else row["wram"]={{"unavailable",int(std::get<mrr::EmulatorError>(read))}};
            if(!saveMemory.empty()){const auto saved=core.readMemory("save-ram",0,saveMemory);if(std::holds_alternative<std::monostate>(saved))row["saveRam"]=digest(saveMemory);else row["saveRam"]={{"unavailable",int(std::get<mrr::EmulatorError>(saved))}}; }
            if(const auto observed=core.videoFrame();const auto* video=std::get_if<mrr::VideoFrame>(&observed))
                row["video"]={{"width",video->width},{"height",video->height},{"rowBytes",video->rowBytes},{"frame",video->frame},{"boundary",int(video->boundary)},{"digest",digest(video->rgba8)}};
            else row["video"]=nullptr;
            if(const auto observed=core.audioSamples();const auto* audio=std::get_if<mrr::AudioSamples>(&observed))
                row["audio"]={{"sampleRate",audio->sampleRate},{"channels",audio->channels},{"samples",audio->interleaved.size()},{"digest",digest(std::as_bytes(audio->interleaved))}};
            else row["audio"]=nullptr;
            result["frames"].push_back(std::move(row));
        }
        std::ofstream out(argv[4]);out<<result.dump(2)<<'\n';
        if(!out)throw std::runtime_error("Cannot save private comparison report");
        std::cout<<manifest.title<<": "<<manifest.frameCount()<<" normal cold-boot steps; capture="<<capture<<'\n';
        return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
