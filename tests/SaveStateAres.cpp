// SPDX-License-Identifier: MIT
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/NesDemoDecoder.hpp>
#include <ModernRetro3dRenderer/RelayDecoder.hpp>
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <future>
#include <algorithm>

namespace {
using namespace mrr;
void need(bool value,const char* text){if(!value)throw std::runtime_error(text);}
template<class T> T value(savestate::Result<T> result){if(auto* e=std::get_if<savestate::Error>(&result))throw std::runtime_error(e->message);return std::get<T>(std::move(result));}
std::vector<std::byte> memory(AresAdapter& core,std::string_view id){
    for(const auto& r:std::get<std::span<const MemoryRegion>>(core.memoryRegions()))if(r.id==id){
        std::vector<std::byte> out(r.size);need(core.readMemory(id,0,out)==EmulatorResult<>{},"Native RAM unavailable");return out;
    }
    throw std::runtime_error("Main RAM descriptor unavailable");
}
std::optional<std::vector<std::byte>> availableMemory(AresAdapter& core,std::string_view id){
    for(const auto& r:std::get<std::span<const MemoryRegion>>(core.memoryRegions()))if(r.id==id){
        std::vector<std::byte> out(r.size);if(core.readMemory(id,0,out)==EmulatorResult<>{})return out;return {};
    }return {};
}
// This probe reads the unchanged owned program's committed telemetry directly
// on regional hardware variants. It does not masquerade as a production profile
// or alter the core's reported model/coordinates.
class RegionalProbe final:public IGameStateDecoder {
    AresAdapter& core_;unsigned code_;std::string digest_;
 public:
    RegionalProbe(AresAdapter& core,unsigned code,std::string digest):core_(core),code_(code),digest_(std::move(digest)){}
    std::optional<FrameState> decode()const override{
        if(!core_.cartridge()||core_.cartridge()->sha256!=digest_)return {};
        std::array<std::byte,36> data{};if(core_.readMemory("cpu-ram",256,data)!=EmulatorResult<>{})return {};
        const auto b=[&](unsigned n){return std::to_integer<unsigned>(data[n]);};
        if(b(0)!='M'||b(1)!='R'||b(2)!='R'||b(3)!='7'||b(4)!=1||b(5)!=36||b(6)!=code_||b(7)!=1||
           b(8)!=b(34)||b(9)!=b(35)||!(b(8)||b(9))||b(10)!=1||b(11)<12||b(11)>244||b(12)<90||b(12)>144)return {};
        FrameState frame;frame.number=std::get<std::uint64_t>(core_.frameNumber());frame.sourceFrame=b(8)|(b(9)<<8);
        ObjectState object{};object.id=1;object.type=ObjectType::player;object.transform.position={float(b(11)),float(b(12)),0};object.animation=AnimationState{std::to_string(b(16)),0};frame.objects.push_back(object);
        frame.player=PlayerState{1,b(18)!=0,1U-b(29)};return frame;
    }
    std::string_view id()const noexcept override{return "owned-regional-restoration-probe";}
    DecodeStatus status()const noexcept override{return DecodeStatus::waiting;}
    std::string_view diagnostic()const noexcept override{return "Exact owned telemetry only; no regional rendering-profile claim";}
    void reset()noexcept override{}
};
std::unique_ptr<IGameStateDecoder> decoder(AresAdapter& core,std::string_view system){
    if(system=="nes-ntsc"||system=="famicom"||system=="nes-pal")return std::make_unique<NesDemoDecoder>(core,DecoderMemory{std::string(signalYardDecoderId),"cpu-ram",0x300,36,1});
    if(system=="n64")return std::make_unique<N64DemoDecoder>(core,DecoderMemory{std::string(n64DecoderId),"rdram",4096,1024,1});
    if(system=="ps1")return std::make_unique<Ps1DemoDecoder>(core,DecoderMemory{std::string(ps1DecoderId),"cpu-ram",4096,1024,1});
    if(system=="mark-iii")return std::make_unique<RegionalProbe>(core,1,std::string(relayGames[0].digest));
    if(system=="mega-drive")return std::make_unique<RegionalProbe>(core,2,std::string(relayGames[1].digest));
    if(system=="super-famicom")return std::make_unique<RegionalProbe>(core,3,std::string(relayGames[2].digest));
    return std::make_unique<RelayDecoder>(core,DecoderMemory{std::string(relayDecoderId),"cpu-ram",256,36,1});
}
std::optional<Vec3> player(const std::optional<FrameState>& frame){
    if(!frame||!frame->player||!frame->player->object)return {};
    const auto it=std::ranges::find(frame->objects,frame->player->object,&ObjectState::id);
    if(it==frame->objects.end())return {};return it->transform.position;
}
std::pair<std::string,std::string> outputs(AresAdapter& core){
    const auto v=std::get<VideoFrame>(core.videoFrame());const auto a=std::get<AudioSamples>(core.audioSamples());
    const auto hash=[](std::span<const std::byte> bytes){const auto result=cartridgeSha256({reinterpret_cast<const std::uint8_t*>(bytes.data()),bytes.size()});return result.value_or("");};
    return {hash(v.rgba8),hash(std::as_bytes(a.interleaved))};
}
}
int main(int argc,char** argv){
    try {
        need(argc==4||argc==5,"Usage: state_ares SYSTEM OWNED_ROM SCALAR_REPORT [capture-off]");
        const std::string system=argv[1];AresAdapter core;
        need(core.initialize()==EmulatorResult<>{},"Initialize failed");need(core.selectSystem(system),"System unavailable");
        need(core.loadRom(argv[2])==EmulatorResult<>{},"Owned game load failed");
        if(argc==5)need(core.graphicsCapture(false),"Capture-off request failed");
        auto decode=decoder(core,system);std::optional<FrameState> state;
        unsigned boot{};for(;boot<600&&!state;++boot){need(core.stepFrame()==EmulatorResult<>{},"Boot step failed");state=decode->decode();}
        need(state.has_value(),"Original owned gameplay decoder did not become ready");
        need(core.stateCapabilities().save&&core.stateCapabilities().load,"Qualified configuration not exposed");
        const auto tick=[&](InputState input,StepMode mode=StepMode::running){need(core.setInput(input)==EmulatorResult<>{},"Input failed");need(core.stepFrame(mode)==EmulatorResult<>{},"Step failed");state=decode->decode();};
        for(unsigned i=0;i<12;++i)tick({.right=true,.analogX=.7F});
        need(state&& !state->objects.empty(),"No decoded native player before save");
        const auto beforeSave=player(state);need(beforeSave.has_value(),"No verified player before saving");
        const auto saved=value(core.saveState());decode->reset();state=decode->decode();
        const bool immediateDecoded=state.has_value();
        const auto region=system=="n64"?"rdram":"cpu-ram";const auto savedRam=memory(core,region);
        const auto video=std::get<VideoFrame>(core.videoFrame());const std::vector<std::byte> savedVideo(video.rgba8.begin(),video.rgba8.end());
        std::cout<<"Saved player "<<beforeSave->x<<','<<beforeSave->y<<','<<beforeSave->z<<" frame "<<saved.frame<<'\n';
        struct Expected{std::optional<std::vector<std::byte>> ram;std::optional<Vec3> player;std::pair<std::string,std::string> output;};
        std::vector<Expected> continuation;
        const unsigned continuationFrames=24;
        for(unsigned i=0;i<continuationFrames;++i){tick({.right=true,.primary=i==2,.analogX=.7F});continuation.push_back({availableMemory(core,region),player(state),outputs(core)});
            if(auto p=player(state);p && i%8==7)std::cout<<"Ordinary continuation "<<i<<" player "<<p->x<<','<<p->y<<','<<p->z<<'\n';}
        need(player(state).has_value()&&player(state)!=beforeSave,"Native player did not move after save");
        need(memory(core,region)!=savedRam,"Native RAM did not advance");need(core.pause()==EmulatorResult<>{},"Pause failed");
        unsigned videoDifferences{},audioDifferences{};
        for(unsigned repeat=0;repeat<3;++repeat){
            value(core.loadState(saved));decode->reset();state=decode->decode();
            need(memory(core,region)==savedRam,"Full exposed native RAM did not restore exactly");
            const auto restored=std::get<VideoFrame>(core.videoFrame());need(std::ranges::equal(restored.rgba8,savedVideo),"Published original video cache did not restore");
            need(std::get<std::uint64_t>(core.frameNumber())==saved.frame,"Adapter frame did not restore");
            need(std::get<AudioSamples>(core.audioSamples()).interleaved.empty(),"Old audio publication replayed");
            for(unsigned i=0;i<continuation.size();++i){
                tick({.right=true,.primary=i==2,.analogX=.7F},StepMode::singleFrame);
                const auto actual=availableMemory(core,region);
                if(actual!=continuation[i].ram){
                    std::cerr<<"First continuation difference: repeat "<<repeat<<" step "<<i<<" actual RAM available "<<bool(actual)<<" expected "<<bool(continuation[i].ram)<<'\n';
                    if(actual&&continuation[i].ram){const auto at=std::mismatch(actual->begin(),actual->end(),continuation[i].ram->begin()).first-actual->begin();std::cerr<<"First RAM offset "<<at<<'\n';}
                    throw std::runtime_error("Native full-RAM/availability continuation differs after genuine restore");
                }
                need(player(state)==continuation[i].player,"Decoded native player continuation differs after restore");
                const auto observed=outputs(core);videoDifferences+=observed.first!=continuation[i].output.first;audioDifferences+=observed.second!=continuation[i].output.second;
            }
        }
        auto wrongThread=std::async(std::launch::async,[&]{return core.saveState();}).get();need(std::holds_alternative<savestate::Error>(wrongThread),"Wrong-thread save was accepted");
        auto invalid=saved;invalid.payload.resize(saved.payload.size()/2);need(std::holds_alternative<savestate::Error>(core.loadState(invalid)),"Truncated native image accepted");
        value(core.loadState(saved));need(core.reset()==EmulatorResult<>{},"Reset failed");need(core.resume()==EmulatorResult<>{},"Resume failed");tick({});
        nlohmann::json report={{"system",system},{"backend","ares"},{"revision","0aafd85789215e84e1e43415c07d4c88461b7899"},{"sha256",core.cartridge()->sha256},{"bootFrames",boot},{"savedFrame",saved.frame},{"payloadBytes",saved.payload.size()},{"ramBytesEach",savedRam.size()},{"loads",3},{"continuationFramesEach",24},{"immediateDecoderAvailable",immediateDecoded},{"nativeRamRestored",true},{"nativePlayerRestored",true},{"publishedVideoRestored",true},{"continuedAfterLoad",true},{"wrongThreadRejected",true},{"truncatedRejectedBeforeNative",true},{"coreAlgorithmsChanged",false}};
        report["continuationFramesEach"]=continuationFrames;
        report["comparedContinuationFrames"]=3*continuationFrames;
        report["continuationVideoDifferences"]=videoDifferences;report["continuationAudioDifferences"]=audioDifferences;report["saveBoundaryPcmSamples"]=saved.boundaryAudio.size();
        report["continuationVideoDifferencesOf72"]=videoDifferences;report["continuationAudioDifferencesOf72"]=audioDifferences;
        report["status"]=savestate::statusName(core.stateCapabilities().status);
        report["rawPcmEquivalenceClaimed"]=false;
        std::ofstream output(argv[3]);output<<report.dump(2)<<'\n';need(bool(output),"Report write failed");std::cout<<report.dump(2)<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<"Native save-state qualification failed: "<<e.what()<<'\n';return 1;}
}
