// SPDX-License-Identifier: MIT
// Genuine incompatible native image -> quarantine -> genuine backup recovery.
// No payload bytes, original programs or emulator fields are edited.
#include "AresAdapter.hpp"
#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {
using namespace mrr;
void need(bool value,const char* message){if(!value)throw std::runtime_error(message);}
template<class T>T value(savestate::Result<T> result){
    if(auto* error=std::get_if<savestate::Error>(&result))throw std::runtime_error(error->message);
    return std::get<T>(std::move(result));
}
void load(AresAdapter& core,std::string_view system,const char* file){
    need(core.initialize()==EmulatorResult<>{}&&core.selectSystem(system),"Setup failed");
    need(core.loadRom(file)==EmulatorResult<>{},"Owned fixture load failed");
}
void tick(AresAdapter& core,unsigned frame){
    need(core.setInput({.right=true,.primary=frame==2})==EmulatorResult<>{},"Input failed");
    need(core.stepFrame()==EmulatorResult<>{},"Native step failed");
}
std::vector<std::byte> memory(AresAdapter& core){
    for(const auto& region:std::get<std::span<const MemoryRegion>>(core.memoryRegions()))if(region.id=="cpu-ram"){
        std::vector<std::byte> bytes(region.size);
        need(core.readMemory(region.id,0,bytes)==EmulatorResult<>{},"Main RAM unavailable");return bytes;
    }
    throw std::runtime_error("No main RAM descriptor");
}
}
int main(int argc,char** argv){
    try{
        need(argc==3,"Usage: state_ares_recovery OWNED_NES OWNED_SNES");
        savestate::Image otherSystem;
        {
            AresAdapter other;load(other,"snes",argv[2]);
            for(unsigned f=0;f<120;++f)tick(other,f);
            otherSystem=value(other.saveState());other.shutdown();
        }
        AresAdapter core;load(core,"nes-ntsc",argv[1]);
        for(unsigned f=0;f<120;++f)tick(core,f);
        const auto backup=value(core.saveState());const auto savedRam=memory(core);
        std::vector<std::vector<std::byte>> expected;
        for(unsigned f=0;f<24;++f){tick(core,f);expected.push_back(memory(core));}
        need(expected.back()!=savedRam,"Reference RAM did not advance");
        const auto rejected=core.loadState(otherSystem);
        const auto* error=std::get_if<savestate::Error>(&rejected);
        need(error&&error->code==savestate::ErrorCode::nativeFailure&&error->stateMayHaveChanged,"Genuine other-system image was not rejected by native compatibility check");
        const auto caps=core.stateCapabilities();
        need(!caps.save&&!caps.load&&caps.status==savestate::Status::loadFailed,"Quarantine not exposed to UI");
        need(std::holds_alternative<savestate::Error>(core.saveState()),"Quarantine allowed saving");
        need(core.stepFrame()!=EmulatorResult<>{},"Quarantine allowed execution");
        value(core.loadState(backup));
        need(core.stateCapabilities().save&&core.stateCapabilities().load,"Genuine recovery did not clear quarantine");
        need(memory(core)==savedRam&&std::get<std::uint64_t>(core.frameNumber())==backup.frame,"Recovery RAM/frame mismatch");
        for(unsigned f=0;f<24;++f){tick(core,f);need(memory(core)==expected[f],"Recovered full-RAM continuation differs");}
        core.shutdown();
        std::cout<<"Genuine cross-model native rejection; UI/execution quarantine; genuine backup recovery; 24 full 2 KiB RAM continuations; payloads unmodified; cleanup completed\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
