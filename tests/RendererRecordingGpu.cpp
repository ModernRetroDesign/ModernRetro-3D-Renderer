// SPDX-License-Identifier: MIT
#include "RendererRecordingGpu.hpp"
#include "../src/application/AudioOutput.hpp"
#include <ModernRetro3dRenderer/Recording.hpp>
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <ModernRetro3dRenderer/Audio.hpp>
#include <ModernRetro3dRenderer/Startup.hpp>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <cmath>
namespace mrr::renderer_tests {
namespace {void require(bool v,const char *why){if(!v)throw std::runtime_error(why);}}
void recordingFixture(IRenderer &renderer,SDL_Window &window,const std::filesystem::path &report) {
    require(!std::filesystem::exists(report),"Recording fixture report exists");scene_capture::preparePrivateDirectory(report.parent_path());
    require(SDL_SetWindowSize(&window,640,480),"Recording fixture resize failed");SDL_PumpEvents();renderer.resize();
    RenderScene scene;scene.camera.eye={4,3,6};scene.camera.target={0,0,0};scene.clearColor={.04F,.02F,.01F};
    scene.fixedPresentationSettings=true;scene.captureSceneOnly=true;scene.graphics=graphicsPreset(Quality::medium);
    MeshInstance mesh{};mesh.primitive=Primitive::box;mesh.material.color={.9F,.1F,.04F};scene.meshes.push_back(mesh);
    mesh.primitive=Primitive::crystal;mesh.material.color={.05F,.7F,.85F};mesh.transform.position={1.5F,0,0};scene.meshes.push_back(mesh);
    auto overlay=[] {
        ImGui::SetNextWindowPos({10,10});ImGui::SetNextWindowSize({260,90});ImGui::SetNextWindowBgAlpha(1);
        ImGui::Begin("Visible recording editor fixture",nullptr,ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextUnformatted("This editor stays visible, but out of the AVI.");ImGui::End();
    };
    RgbaImage reference;for(unsigned n=0;n<4;++n)require(renderer.render(scene,overlay,&reference),"Recording baseline deferred");
    scene_capture::writeScreenshot(report.parent_path()/(report.stem().string()+"-reference.png"),reference);
    audio::Engine mixer;audio::Output output;require(output.available(),"Recording fixture audio device unavailable");
    output.observer(recording::mixedAudio);output.pause(false);
    nlohmann::json cases=nlohmann::json::array();
    const auto originalScene=scene;
    for(unsigned scenario=0;scenario<3;++scenario) {
        const bool animated=scenario!=0,withPause=scenario==2;scene=originalScene;
        recording::Options options;options.file=report.parent_path()/(report.stem().string()+(withPause?"-paused.avi":animated?"-animated.avi":"-static.avi"));
        options.width=reference.width;options.height=reference.height;options.maximumSeconds=3;options.maximumBytes=64ULL*1024*1024;
        const auto begin=recording::Clock::now();auto session=std::make_shared<recording::Session>(options,begin);
        recording::activeAudio(session);renderer.recordTo(session);
        unsigned cursor{},presentations{},sourceEvents{};bool changed{},pauseBegan{},pauseEnded{};double markerTime{};
        double pauseHost{},resumeHost{},firstChangedPresent{};
        unsigned audioAnchorCursor{};double audioAnchorHost{};bool audioAnchorKnown{};
        double expectedAudioMarker{};bool audioMarkerKnown{};
        // Source timing evidence does not pace rendering or rewrite timestamps,
        // PCM, or the unchanged decoded A/V bound.
        nlohmann::json audioEvents=nlohmann::json::array(),presentationEvents=nlohmann::json::array();
        output.observer([&](std::span<const float> pcm,recording::Clock::time_point first,std::uint64_t epoch) {
            const auto host=std::chrono::duration<double>(first-begin).count();
            const bool accepted=!withPause||!pauseBegan||pauseEnded;
            if(accepted&&!audioAnchorKnown){audioAnchorCursor=cursor;audioAnchorHost=host;audioAnchorKnown=true;}
            const auto marker=withPause?36000U:24000U;
            if(animated&&accepted&&cursor<=marker&&marker<cursor+pcm.size()/2) {
                expectedAudioMarker=audioAnchorHost+double(marker-audioAnchorCursor)/48000;
                audioMarkerKnown=true;
                // This is one owned audiovisual source event. A separate host
                // threshold used to delay geometry until a later render loop,
                // making the *input* markers exceed the recording tolerance.
                // Count outside any throwing assertion: Output intentionally
                // contains observer exceptions. The post-run check is strict.
                changed=true;++sourceEvents;scene.clearColor={.01F,.04F,.25F};
                scene.meshes[0].transform.position.x=-1;
                markerTime=std::chrono::duration<double>(recording::Clock::now()-begin).count();
            }
            audioEvents.push_back({{"sourceCursor",cursor},{"firstSampleHostSeconds",host},
                                  {"observedHostSeconds",std::chrono::duration<double>(recording::Clock::now()-begin).count()},
                                  {"frames",pcm.size()/2},{"epoch",epoch},{"recordingAccepted",accepted}});
            recording::mixedAudio(pcm,first,epoch);
        });
        double frameTotal{},frameMaximum{},fenceMaximum{},acquireMaximum{},presentMaximum{},ownerResidualMaximum{},gpuMaximum{};
        const auto memory=processMemoryStatistics();
        while(std::chrono::duration<double>(recording::Clock::now()-begin).count()<(withPause?1.4:animated?1.15:.65)) {
            const auto elapsed=std::chrono::duration<double>(recording::Clock::now()-begin).count();
            if(withPause&&!pauseBegan&&elapsed>=.25){const auto at=recording::Clock::now();session->pause(true,at);pauseHost=std::chrono::duration<double>(at-begin).count();pauseBegan=true;audioAnchorKnown=false;}
            if(withPause&&!pauseEnded&&elapsed>=.5){const auto at=recording::Clock::now();session->pause(false,at);resumeHost=std::chrono::duration<double>(at-begin).count();pauseEnded=true;}
            while(cursor<unsigned(elapsed*48000)+1600) {
                std::array<float,1600> original{},mixed{};
                for(unsigned n=0;n<800;++n) {
                    const auto sample=cursor+n;const auto frequency=animated&&sample>=(withPause?36000U:24000U)?880.F:440.F;
                    original[n*2]=original[n*2+1]=.2F*std::sin(6.28318530718F*frequency*float(sample)/48000.F);
                }
                const auto immutable=original;mixer.render({original},mixed);
                require(original==immutable&&mixed==original,"Recording fixture changed original mixed PCM");
                output.push(mixed);cursor+=800;
            }
            const auto drawBegin=recording::Clock::now();
            require(renderer.render(scene,overlay,nullptr),"Recording presentation deferred");++presentations;
            const auto drawEnd=recording::Clock::now();
            if(changed&&!firstChangedPresent)firstChangedPresent=std::chrono::duration<double>(drawEnd-begin).count();
            presentationEvents.push_back({{"changed",changed},{"paused",pauseBegan&&!pauseEnded},
                {"beginHostSeconds",std::chrono::duration<double>(drawBegin-begin).count()},
                {"returnHostSeconds",std::chrono::duration<double>(drawEnd-begin).count()}});
            const auto drawMs=std::chrono::duration<double,std::milli>(recording::Clock::now()-drawBegin).count();const auto timings=renderer.renderTimings();
            frameTotal+=drawMs;frameMaximum=std::max(frameMaximum,drawMs);fenceMaximum=std::max(fenceMaximum,timings.fenceWait);
            acquireMaximum=std::max(acquireMaximum,timings.acquire);presentMaximum=std::max(presentMaximum,timings.presentation);
            ownerResidualMaximum=std::max(ownerResidualMaximum,drawMs-timings.fenceWait-timings.acquire-timings.recording-timings.submission-timings.presentation);
            if(timings.frame)gpuMaximum=std::max(gpuMaximum,*timings.frame);
        }
        // The next ordinary frame consumes the previous frame after its existing fence.
        require(renderer.render(scene,overlay,nullptr),"Final readback publication deferred");
        renderer.recordTo({});session->stop();session->wait();recording::activeAudio({});
        output.observer({});
        const auto s=session->statistics();require(s.phase==recording::Phase::completed,s.message.c_str());
        require(sourceEvents==(animated?1U:0U)&&(!animated||audioMarkerKnown),"Recording fixture source event was not delivered once");
        require(s.pauses==(withPause?1U:0U)&&(!withPause||(pauseBegan&&pauseEnded)),"Actual recording pause/resume lifecycle did not run");
        require(s.frames>=10&&s.audioFrames>0&&s.maximumQueueDepth<=4,"Recording fixture is empty or unbounded");
        const auto after=processMemoryStatistics();
        cases.push_back({{"animated",animated},{"paused",withPause},{"pauses",s.pauses},{"file",options.file.filename().string()},
            {"frames",s.frames},{"publications",s.sourceFrames},{"dropped",s.queueDropped},{"duplicates",s.duplicated},
            {"audioFramesReceived",s.audioFrames},{"silenceFrames",s.silenceFrames},{"trimmedAudioFrames",s.trimmedAudioFrames},
            {"audioOverflows",s.audioOverflows},{"maximumQueueDepth",s.maximumQueueDepth},{"maximumWorkerMs",s.maximumWorkerMilliseconds},
            {"audioClockJitterFrames",s.audioClockJitterFrames},{"audioDiscontinuities",s.audioDiscontinuities},
            {"presentations",presentations},{"markerHostSeconds",markerTime},{"sourceEvents",sourceEvents},
            {"pauseHostSeconds",pauseHost},{"resumeHostSeconds",resumeHost},
            {"firstChangedPresentHostSeconds",firstChangedPresent},
            {"expectedAudioMarkerHostSeconds",audioMarkerKnown?nlohmann::json(expectedAudioMarker):nlohmann::json(nullptr)},
            {"audioObserverEvents",audioEvents},
            {"presentationEvents",presentationEvents},
            {"meanRenderMs",frameTotal/presentations},{"maximumRenderMs",frameMaximum},{"maximumFenceMs",fenceMaximum},
            {"maximumAcquireMs",acquireMaximum},{"maximumPresentMs",presentMaximum},{"maximumOwnerResidualMs",ownerResidualMaximum},{"maximumGpuMs",gpuMaximum},
            {"workingSetBefore",memory.workingSet},{"workingSetAfter",after.workingSet}});
        output.clear();
    }
    output.pause(true);
    startup::timeline().note("recording GPU fixture",{{"cases",cases},{"video","actual selected presentation readbacks; two slots; existing frame fence"},
        {"audio","existing original-mode mixer then accepted SDL output observer"},{"validation",renderer.validationEnabled()},
        {"nativeBackendCalls",0},{"nativeStateCalls",0},{"sourcePcmUnchanged",true}});
}
void recordingResizeFixture(IRenderer& renderer,SDL_Window& window,const std::filesystem::path& report) {
    require(!std::filesystem::exists(report),"New recording-resize evidence required");
    scene_capture::preparePrivateDirectory(report.parent_path());
    require(renderer.validationEnabled(),"Available Vulkan validation is required for recording resize");
    require(SDL_SetWindowSize(&window,640,480),"Owned recording initial resize failed");SDL_PumpEvents();renderer.resize();
    RenderScene scene;scene.captureSceneOnly=true;scene.fixedPresentationSettings=true;scene.clearColor={.03F,.06F,.09F};
    scene.camera.eye={3,2,5};scene.camera.target={};
    MeshInstance box{};box.primitive=Primitive::box;box.material.color={.7F,.2F,.1F};scene.meshes.push_back(box);
    RgbaImage reference;for(unsigned n=0;n<4;++n)require(renderer.render(scene,{},&reference),"Resize recording baseline deferred");
    require(reference.width==640&&reference.height==480,"Actual initial recording extent differs");
    scene_capture::writeScreenshot(report.parent_path()/"reference.png",reference);
    recording::Options options;options.file=report.parent_path()/"resize.avi";options.width=640;options.height=480;
    options.audio=false;options.maximumSeconds=3;options.maximumBytes=32*1024*1024;
    auto session=std::make_shared<recording::Session>(options);renderer.recordTo(session);
    for(unsigned n=0;n<120&&session->statistics().frames<3;++n) {
        SDL_PumpEvents();require(renderer.render(scene,{}),"Initial recording presentation deferred");SDL_Delay(8);
    }
    require(session->statistics().frames>=3,"Resize must follow actual recorded frames");
    const auto before=session->statistics().frames;
    require(SDL_SetWindowSize(&window,800,600),"Owned active recording resize failed");SDL_PumpEvents();renderer.resize();
    for(unsigned n=0;n<60;++n) {
        SDL_PumpEvents();require(renderer.render(scene,{}),"Resized recording presentation deferred");
        const auto phase=session->statistics().phase;
        if(phase==recording::Phase::completed||phase==recording::Phase::failed||phase==recording::Phase::finalizing)break;
        SDL_Delay(8);
    }
    const auto stopped=session->statistics().phase;
    require(stopped==recording::Phase::completed||stopped==recording::Phase::finalizing,"Render-size change did not stop the previous-size clip");
    renderer.recordTo({});session->wait();const auto stats=session->statistics();
    require(stats.phase==recording::Phase::completed,"Previous-size recording did not finalize safely");
    require(stats.message=="Render size changed; finalized previous size. Start a new recording for the new size.","Resize finalization reason differs");
    const auto extent=renderer.presentationSize();require(extent[0]==800&&extent[1]==600,"Actual Vulkan presentation did not continue at new size");
    startup::timeline().note("M29 actual recording resize",{{"framesBeforeResize",before},{"frames",stats.frames},
        {"oldExtent",{640,480}},{"newExtent",{extent[0],extent[1]}},{"message",stats.message},
        {"file","resize.avi"},{"bytes",stats.bytes},{"sha256",stats.sha256},{"validation",renderer.validationEnabled()},
        {"nativeExecutionCalls",0},{"nativeStateCalls",0},{"audio","disabled; no invented source audio"}});
}
} // namespace mrr::renderer_tests
