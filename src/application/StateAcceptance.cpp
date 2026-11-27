// SPDX-License-Identifier: MIT
#include "StateAcceptance.hpp"
#include "ConsoleAudio.hpp"
#include "ConsoleCinematic.hpp"
#include "ConsoleEnvironment.hpp"
#include <ModernRetro3dRenderer/UI.hpp>
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include <nlohmann/json.hpp>
#include <imgui.h>
#include <fstream>
#include <chrono>
#include <algorithm>
#include <cmath>

namespace mrr {
namespace {
using Json=nlohmann::json;
void need(bool yes,const std::string& text){if(!yes)throw std::runtime_error(text);}
std::vector<std::byte> memory(ICartridgeBackend& core){
    const auto name=core.systemInformation().systemId.starts_with("gameboy")?"wram":"cpu-ram";
    for(const auto& r:std::get<std::span<const MemoryRegion>>(core.memoryRegions()))if(r.id==name){std::vector<std::byte> out(r.size);need(core.readMemory(name,0,out)==EmulatorResult<>{},"State GPU fixture RAM unavailable");return out;}
    throw std::runtime_error("State GPU fixture has no main RAM");
}
Json summary(const std::optional<FrameState>& frame){
    if(!frame)return nullptr;Json result={{"objects",Json::array()},{"ui",Json::array()}};
    for(const auto& object:frame->objects){if(object.type==ObjectType::player)result["objects"].push_back({{"position",{object.transform.position.x,object.transform.position.y,object.transform.position.z}},{"clip",object.animation?object.animation->clip:""}});}
    if(frame->camera)result["camera"]={frame->camera->eye.x,frame->camera->eye.y,frame->camera->eye.z,frame->camera->target.x,frame->camera->target.y,frame->camera->target.z};
    if(frame->ui)for(const auto& e:frame->ui->elements)result["ui"].push_back({{"id",e.id},{"visible",e.visible},{"value",e.value?Json(*e.value):Json(nullptr)}});
    return result;
}
struct Temporary {
    std::filesystem::path parent=std::filesystem::absolute(std::filesystem::temp_directory_path()).lexically_normal();
    std::filesystem::path root=parent/("mrr-state-gpu-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~Temporary(){if(root.parent_path()==parent&&root.filename().string().starts_with("mrr-state-gpu-")){std::error_code ec;std::filesystem::remove_all(root,ec);}}
};
}
int stateAcceptance(ConsoleStates& states,ConsoleAudio& audio,ConsoleCinematic& cinematic,ConsoleEnvironment& environment,
    ICartridgeBackend& core,IRenderer& renderer,const std::filesystem::path& profiles,std::string_view scenario,
    const std::function<void(InputState)>& tick,const std::function<RenderScene()>& scene,
    const std::function<std::optional<FrameState>()>& frame,const std::function<bool()>& process,
    const std::function<bool(std::string_view)>& select,const std::function<std::uint64_t()>& generation){
    need(states.capabilities().save&&states.capabilities().load,"Native state capability unavailable: "+states.capabilities().reason);
    Temporary temporary;states.root(temporary.root/"states");
    const auto pump=[&]{audio.poll();cinematic.poll();environment.poll();};
    const auto ready=[&]{const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(8);while((audio.preparing()||cinematic.preparing()||environment.preparing())&&std::chrono::steady_clock::now()<until){pump();SDL_Delay(1);}need(!audio.preparing()&&!cinematic.preparing()&&!environment.preparing(),"State acceptance asset preparation deadline");};
    ready();
    for(unsigned f=0;f<400;++f){tick({});if((scenario=="audio"||scenario=="cinematic")?f>30:frame().has_value())break;}
    need(scenario=="audio"||scenario=="cinematic"||frame().has_value(),"Native decoded fixture did not initialize");
    if(scenario=="ps1")need(select("ps1-baked"),"Owned PS1 directional character profile unavailable");
    if(scenario=="ui")need(select("interface-enhanced"),"Owned HUD/composite profile unavailable");
    if(scenario=="audio"){need(audio.profile()!=nullptr,"Native audio profile unavailable");audio.mode(audio::Mode::overlay);}
    if(scenario=="cinematic"){
        need(cinematic.profile()!=nullptr,"Native cinematic profile unavailable");cinematic.mode(cinematic::Mode::replacement);
        for(unsigned f=0;f<180&&(!cinematic.state().active||cinematic.state().seconds<.2);++f)tick({.start=f<4});
        need(cinematic.state().active,"No verified native cinematic active at save point");
    }
    if(scenario!="cinematic"){tick({.primary=true});for(unsigned f=0;f<6;++f)tick({});}
    auto document=Json::parse(std::ifstream(profiles/"environments/owned-showroom.json"));
    document["id"]="state-restoration-environment";document["binding"]={{"backend",core.systemInformation().systemId.starts_with("gameboy")?"sameboy":"ares"},{"system",core.systemInformation().systemId},{"revision",core.systemInformation().systemId.starts_with("gameboy")?"ea667ad79aa28409f034b1fd6da7304e1844750d":"0aafd85789215e84e1e43415c07d4c88461b7899"},{"sha256",core.cartridge()->sha256}};
    document["states"]["storm"]["space"]="enhanced2d";document["states"]["storm"]["atmosphere"]["sky"]=false;
    document["states"]["storm"].erase("materials");
    const auto environmentFile=environment::saveProfileCopy(profiles,document.dump(),"state-restoration-environment");
    environment.load(environmentFile);ready();environment.overrideState("storm");tick({});
    unsigned frozenRenders{};bool panelQueued=false;
    const auto render=[&](bool panel=false){
        const auto ram=memory(core);const auto number=core.frameNumber();const auto v=std::get<VideoFrame>(core.videoFrame());const std::vector<std::byte> video(v.rgba8.begin(),v.rgba8.end());
        const auto a=std::get<AudioSamples>(core.audioSamples());const std::vector<float> pcm(a.interleaved.begin(),a.interleaved.end());
        auto display=scene();display.captureSceneOnly=!panel;RgbaImage capture;bool rendered=false;
        for(unsigned retry=0;retry<8&&!rendered;++retry)rendered=renderer.render(display,[&]{if(panel){ImGui::Begin("State restoration acceptance");states.panel();if(!panelQueued){need(states.request(ConsoleStates::Action::refresh),"UI refresh request not queued");panelQueued=true;}ImGui::End();}},&capture);
        need(rendered,"State restoration GPU render deferred");need(memory(core)==ram&&number==core.frameNumber(),"Renderer/UI changed native RAM/frame during frozen state acceptance");
        need(std::ranges::equal(std::get<VideoFrame>(core.videoFrame()).rgba8,video),"Renderer/UI changed native original video");need(std::ranges::equal(std::get<AudioSamples>(core.audioSamples()).interleaved,pcm),"Renderer/UI changed native original PCM");++frozenRenders;
    };
    SDL_Event panelKey{};panelKey.type=SDL_EVENT_KEY_DOWN;panelKey.key.scancode=SDL_SCANCODE_F4;need(states.event(panelKey,true),"State panel key not consumed");
    render(true);process();
    SDL_Event key{};key.type=SDL_EVENT_KEY_DOWN;key.key.scancode=SDL_SCANCODE_F2;
    need(!states.event(key,false),"Captured UI input triggered a state shortcut");
    const auto beforeQueue=core.frameNumber();need(states.event(key,true),"Quick Save key not consumed");need(core.frameNumber()==beforeQueue,"Shortcut called native save inside event processing");process();
    need(states.slots().size()==1,"Quick Save did not create a private slot: "+states.diagnostic());
    const auto savedRam=memory(core);const auto savedFrame=std::get<std::uint64_t>(core.frameNumber());const auto savedGeneration=generation();
    std::optional<cinematic::Observation> savedCinematic;
    if(scenario=="cinematic"){
        savedCinematic=cinematic::observe(core,cinematic.profile()->detection,generation());
        need(savedCinematic->positionVerified&&savedCinematic->position&&savedCinematic->active,"No reliable source movie clock at saved point");
    }
    std::vector<InputState> input;for(unsigned f=0;f<36;++f)input.push_back({.right=f<24,.primary=f==2,.secondary=f==13,.analogX=f<24?.6F:0});
    std::vector<Json> expectedDecoded;
    for(const auto& i:input){tick(i);expectedDecoded.push_back(summary(frame()));}const auto expectedRam=memory(core);const auto expected=summary(frame());
    if(scenario=="ps1"&&std::ranges::none_of(expectedDecoded,[](const auto& decoded){return !decoded.is_null();})){Ps1GraphicsExtractor probe;throw std::runtime_error("PS1 state comparison unavailable across all inputs: "+probe.extract(core)->reason);}
    if(scenario=="gameboy"||scenario=="ui")need(!expected.is_null(),"Required native player/camera/HUD decoder unavailable at comparison point");
    need(expectedRam!=savedRam,"Original fixture did not advance after saving");render();
    Json cycles=Json::array();
    for(unsigned cycle=0;cycle<2;++cycle){
        if(scenario=="ps1"&&cycle==1)need(select("ps1-skeletal"),"Skeletal restoration profile unavailable");
        const auto oldGeneration=generation();const auto oldAudioGeneration=audio.diagnostics().generation;
        key.key.scancode=SDL_SCANCODE_F3;need(states.event(key,true),"Quick Load key not consumed");need(process(),"Queued native load did not rebuild presentation: "+states.diagnostic());
        need(generation()>oldGeneration&&audio.diagnostics().generation>oldAudioGeneration,"Load did not invalidate native presentation/audio generations");
        need(std::get<std::uint64_t>(core.frameNumber())==savedFrame&&memory(core)==savedRam,"Genuine native snapshot did not restore exact saved RAM/frame");
        const auto restored=frame();if(restored){need(restored->timelineGeneration==generation(),"Decoded snapshot retained old timeline generation");need(restored->events.empty(),"Historical source events survived restoration");}
        need(environment.statistics().decals==0,"Transient environment decals survived restoration");
        if(savedCinematic){
            need(cinematic.state().original.position==savedCinematic->position&&cinematic.state().original.identity==savedCinematic->identity,"Restored cinematic identity/source timeline differs");
            const double expectedSeconds=*savedCinematic->position/cinematic.profile()->detection.ticksPerSecond;
            need(std::abs(cinematic.state().seconds-expectedSeconds)<1e-6,"Replacement movie did not seek from verified restored clock");
            const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(8);
            while(!cinematic.showingReplacement()&&std::chrono::steady_clock::now()<until){pump();render();SDL_Delay(1);}
            need(cinematic.showingReplacement(),"Restored replacement movie never reached ready presentation");
        }
        render();
        const auto effects=audio.diagnostics().effectStarts;
        for(unsigned repeated=0;repeated<3;++repeated){pump();render();}
        need(audio.diagnostics().effectStarts==effects,"Frozen restored rendering replayed historical replacement effects");
        unsigned decodedComparisons{},characterPresentations{};
        for(unsigned step=0;step<input.size();++step){
            tick(input[step]);const auto decoded=frame();
            need(summary(decoded)==expectedDecoded[step],"Restored native decoded fields/availability differ at continuation step "+std::to_string(step));
            if(!expectedDecoded[step].is_null())++decodedComparisons;
            if(scenario=="ps1"&&decoded){
                const auto player=std::ranges::find_if(decoded->objects,[](const auto& object){return object.type==ObjectType::player;});
                need(player!=decoded->objects.end()&&player->id.has_value(),"Restored PS1 player identity unavailable");
                const auto display=scene();
                if(cycle==0)need(std::ranges::any_of(display.sprites,[&](const auto& sprite){return sprite.source==player->id&&sprite.directionCount==8;}),"Restored PS1 baked player was not drawn");
                else need(std::ranges::any_of(display.meshes,[&](const auto& mesh){return mesh.source==player->id&&bool(mesh.skin);}),"Restored PS1 skeletal player was not drawn");
                render();++characterPresentations;
            }
        }
        need(memory(core)==expectedRam,"Native restored continuation RAM differs");need(summary(frame())==expected,"Native player/camera/HUD/action continuation differs");render();
        if(scenario=="ps1")need(characterPresentations>0,"No actual restored PS1 character presentation qualified");
        if(scenario=="audio")need(audio.diagnostics().musicPlaying,"Restored verified music identity did not restart mapped replacement playback");
        cycles.push_back({{"generation",generation()},{"nativeRam",true},{"decodedComparisonAvailable",!expected.is_null()},{"comparedDecodedSummary",expected},{"decodedFramesCompared",decodedComparisons},{"decodedAvailabilityComparedEveryStep",true},{"actualCharacterPresentations",characterPresentations},{"transientDecalsCleared",true},{"frozenEffectsNotReplayed",true},{"decodedAvailableImmediately",bool(restored)}});
    }
    need(states.request(ConsoleStates::Action::save,2),"Numbered slot save not queued");process();need(states.slots().size()==2,"Numbered slot missing");
    const auto historyRam=memory(core);const auto historyFrame=core.frameNumber();
    for(unsigned f=0;f<12;++f)tick({.left=true});
    need(states.request(ConsoleStates::Action::rewind),"History restore not queued");need(process(),"Genuine history restore failed");
    need(core.frameNumber()==historyFrame&&memory(core)==historyRam,"History did not restore the actual earlier native RAM/frame");render();
    need(states.request(ConsoleStates::Action::remove,2),"Slot delete not queued");process();need(states.slots().size()==1,"Numbered slot delete failed");
    const auto unchanged=core.frameNumber();need(states.request(ConsoleStates::Action::save,3),"Pending save not queued");states.unbind();need(!process()&&core.frameNumber()==unchanged,"Content unbind executed a stale queued save");
    {ConsoleStates pending(profiles);pending.bind(core,core.systemInformation().systemId.starts_with("gameboy")?"sameboy":"ares",core.systemInformation().systemId.starts_with("gameboy")?"1.0.5":"v148");pending.root(temporary.root/"shutdown");need(pending.request(ConsoleStates::Action::save),"Shutdown test did not queue save");}
    need(core.frameNumber()==unchanged&&!std::filesystem::exists(temporary.root/"shutdown"),"Shutdown executed pending native state operation");
    Json report={{"scenario",scenario},{"system",core.systemInformation().systemId},{"sha256",core.cartridge()->sha256},{"savedFrame",savedFrame},{"beforeGeneration",savedGeneration},{"loads",cycles},{"frozenRenders",frozenRenders},{"privateStateOutsideRepository",true},{"queuedUiDidNotCallCore",true},{"numberedSlots",true},{"genuineBackwardHistoryRestore",true},{"pendingUnbindCanceled",true},{"pendingShutdownCanceled",true},{"verifiedCinematicClockRestore",bool(savedCinematic)},{"audioReconciled",scenario=="audio"},{"bakedAndSkeletalRestore",scenario=="ps1"},{"validation",renderer.validationEnabled()},{"animationPolicy","Native action re-evaluated; unavailable source phase resets presentation"},{"environmentPolicy","Explicit authored screen storm re-evaluated; no native climate semantics claimed"}};
    std::ofstream("state-gpu-"+std::string(scenario)+".json")<<report.dump(2)<<'\n';return 0;
}
} // namespace mrr
