// SPDX-License-Identifier: MIT
#include "RendererNativeRecording.hpp"
#include "../src/application/AudioOutput.hpp"
#include "../src/application/SpriteAssets.hpp"
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <ModernRetro3dRenderer/Recording.hpp>
#include <ModernRetro3dRenderer/Audio.hpp>
#ifdef MRR_HAS_ARES
#include "../adapters/ares/AresAdapter.hpp"
#endif
#ifdef MRR_HAS_SAMEBOY
#include "../adapters/sameboy/SameBoyAdapter.hpp"
#endif
#include <algorithm>
#include <cstring>
namespace mrr::renderer_tests {
namespace {
void require(bool value,const char *why){if(!value)throw std::runtime_error(why);}
template<class T>T value(EmulatorResult<T> result){if(auto p=std::get_if<T>(&result))return *p;throw std::runtime_error("Native recording observation unavailable");}
std::string digest(std::span<const std::byte> b){return project::sha256({reinterpret_cast<const char*>(b.data()),b.size()});}
}
int nativeRecording(IRenderer &renderer,std::string_view system,bool record,const std::filesystem::path &report) {
    require(!std::filesystem::exists(report),"Native recording evidence exists");scene_capture::preparePrivateDirectory(report.parent_path());
    std::unique_ptr<ICartridgeBackend> core;std::string file,region;
#ifdef MRR_HAS_ARES
    if(system=="nes"){core=std::make_unique<AresAdapter>();file="signalyard.nes";region="cpu-ram";}
#endif
#ifdef MRR_HAS_SAMEBOY
    if(system=="gb"){core=std::make_unique<SameBoyAdapter>();file="skydock.gb";region="wram";}
#endif
    require(bool(core),"Only the existing original NES/Game Boy fixtures are supported by this diagnostic");
    const auto media=demoAtlasPath().parent_path().parent_path()/"homebrew"/file;
    require(core->initialize()==EmulatorResult<>{}&&core->selectSystem(system=="nes"?"nes-ntsc":"gameboy")&&core->loadRom(media)==EmulatorResult<>{},"Original native fixture initialization/load failed");
    struct Shutdown{ICartridgeBackend &core;~Shutdown(){core.shutdown();}} shutdown{*core};
    auto regions=value(core->memoryRegions());auto found=std::ranges::find(regions,region,&MemoryRegion::id);
    require(found!=regions.end()&&found->size>0&&found->size<=65536,"Native RAM region scope unavailable");
    std::vector<std::byte> before(found->size),after(found->size);
    audio::Engine mixer;audio::Output output;require(output.available(),"Native recording output device unavailable");output.pause(false);output.observer(recording::mixedAudio);
    RenderScene scene;scene.camera.eye={0,0,3};scene.camera.target={0,0,0};scene.clearColor={};scene.fixedPresentationSettings=true;
    TextureId texture{};unsigned textureWidth{},textureHeight{};std::uint64_t lastVideo=UINT64_MAX;
    struct Release{IRenderer &r;TextureId &t;~Release(){if(t)r.releaseSpriteTexture(t);}} release{renderer,texture};
    std::shared_ptr<recording::Session> session;nlohmann::json rows=nlohmann::json::array();
    for(unsigned frame=0;frame<180;++frame) {
        SDL_Event event;while(SDL_PollEvent(&event))if(event.type==SDL_EVENT_QUIT)throw std::runtime_error("Native recording qualification cancelled");
        InputState input;input.start=frame==20;input.right=frame>=30&&frame<90;input.left=frame>=100&&frame<140;input.primary=frame%40==1;
        require(core->setInput(input)==EmulatorResult<>{}&&core->stepFrame()==EmulatorResult<>{},"Native ordinary input/step failed");
        const auto number=value(core->frameNumber());require(core->readMemory(region,0,before)==EmulatorResult<>{},"Native RAM observation failed");
        const auto video=value(core->videoFrame());const std::vector<std::byte> originalVideo(video.rgba8.begin(),video.rgba8.end());
        const auto audio=value(core->audioSamples());const std::vector<float> originalPcm(audio.interleaved.begin(),audio.interleaved.end());
        if(video.boundary!=VideoBoundary::unavailable&&video.width&&video.height&&!video.rgba8.empty()&&video.frame!=lastVideo) {
            require(video.width<=4096&&video.height<=4096&&video.rowBytes>=video.width*4&&video.rgba8.size()>=std::size_t(video.rowBytes)*video.height,"Native video view dimensions invalid");
            RgbaImage image{video.width,video.height,std::vector<std::uint8_t>(std::size_t(video.width)*video.height*4)};
            for(unsigned y=0;y<video.height;++y)std::memcpy(image.rgba.data()+std::size_t(y)*video.width*4,video.rgba8.data()+std::size_t(y)*video.rowBytes,video.width*4);
            if(texture&&(textureWidth!=video.width||textureHeight!=video.height)){renderer.releaseSpriteTexture(texture);texture=0;}
            if(!texture){texture=renderer.uploadSpriteTexture(image);textureWidth=video.width;textureHeight=video.height;}
            else require(renderer.updateSpriteTexture(texture,std::as_bytes(std::span(image.rgba))),"Native original texture update failed");
            lastVideo=video.frame;scene.sourceView=SourceView{texture,video.width,video.height};scene.originalFrame=scene.sourceView;
        }
        if(record&&frame==60) {
            const auto size=renderer.presentationSize();recording::Options o;o.file=report.parent_path()/(report.stem().string()+".avi");
            o.width=size[0];o.height=size[1];o.maximumBytes=128ULL*1024*1024;
            session=std::make_shared<recording::Session>(o);renderer.recordTo(session);recording::activeAudio(session);
        }
        if(session&&frame==100)session->pause(true);
        if(session&&frame==120)session->pause(false);
        if(!originalPcm.empty()) {
            require(audio.sampleRate==48000&&audio.channels==2,"Native mixed PCM requires an unimplemented conversion in this diagnostic");
            std::vector<float> mixed(originalPcm.size());mixer.render({originalPcm},mixed);require(mixed==originalPcm,"Original native PCM changed in existing original-mode mixer");output.push(mixed);
        }
        require(renderer.render(scene,{}),"Native recording presentation deferred");
        if(session&&frame==160){renderer.recordTo({});session->stop();recording::activeAudio({});}
        require(value(core->frameNumber())==number&&core->readMemory(region,0,after)==EmulatorResult<>{}&&before==after,"Renderer/recording changed native frame or RAM");
        const auto unchangedVideo=value(core->videoFrame());const auto unchangedAudio=value(core->audioSamples());
        require(unchangedVideo.frame==video.frame&&unchangedVideo.boundary==video.boundary&&std::ranges::equal(unchangedVideo.rgba8,originalVideo),"Renderer/recording changed native video publication/content");
        require(unchangedAudio.sampleRate==audio.sampleRate&&unchangedAudio.channels==audio.channels&&
            unchangedAudio.interleaved.size()==originalPcm.size()&&(originalPcm.empty()||std::memcmp(unchangedAudio.interleaved.data(),originalPcm.data(),originalPcm.size()*sizeof(float))==0),"Renderer/recording changed native PCM");
        rows.push_back({{"step",frame},{"frame",number},{"input",{input.start,input.left,input.right,input.primary}},
            {"RAM",digest(before)},{"video",digest(originalVideo)},{"videoFrame",video.frame},{"videoBoundary",unsigned(video.boundary)},
            {"videoWidth",video.width},{"videoHeight",video.height},{"videoRowBytes",video.rowBytes},
            {"PCM",digest(std::as_bytes(std::span(originalPcm)))},{"pcmSamples",originalPcm.size()},{"pcmRate",audio.sampleRate},{"pcmChannels",audio.channels}});
    }
    nlohmann::json recordingEvidence=nullptr;
    if(session){session->stop();session->wait();const auto s=session->statistics();require(s.phase==recording::Phase::completed,s.message.c_str());
        recordingEvidence={{"frames",s.frames},{"publications",s.sourceFrames},{"pauses",s.pauses},{"sha256",s.sha256},{"bytes",s.bytes},{"queueMaximum",s.maximumQueueDepth}};}
    recording::activeAudio({});renderer.recordTo({});output.pause(true);
    project::atomicJson(report.parent_path(),report.filename().string(),{{"format","mrr-private-native-recording-qualification"},{"version",1},
        {"system",system},{"mediaSha256",core->cartridge()->sha256},{"initialization","normal fresh-process public initialize/select/load; no forced RAM/RNG/firmware state"},
        {"scope","180 exact ordinary input/step calls; all exposed physical RAM region bytes, complete published native video bytes/boundaries, complete borrowed PCM bytes; checked before/after rendering each step"},
        {"ramRegion",region},{"ramBytes",before.size()},{"recordingEnabled",record},{"recording",recordingEvidence},{"trace",rows},
        {"rendererValidation",renderer.validationEnabled()},{"saveStateCalls",0},{"extraNativeSteps",0},{"upstreamChanges",false}});
    return 0;
}
} // namespace mrr::renderer_tests
