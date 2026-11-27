// SPDX-License-Identifier: MIT
#include "VulkanRenderer.hpp"
#include "../application/ApplicationUi.hpp"
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <algorithm>
namespace mrr {
void VulkanRenderer::finishRecordingFrames() noexcept {
    for(auto &slot:recordingReadbacks_) {
        if(!slot.pending)continue;slot.pending=false;
        if(!slot.presented)continue;
        if(auto sink=slot.sink.lock())try {
            if(!sink->wantsFrame(slot.time))continue;
            RgbaImage image;readCapture(*slot.buffer,slot.extent,image);
            sink->video(std::move(image),slot.time,slot.publication);
        }catch(const std::exception &e){sink->fail(e.what());}catch(...){sink->fail("Recording readback failed");}
    }
}
VulkanRenderer::RecordingReadback *VulkanRenderer::prepareRecordingFrame() {
    auto sink=recordingSink_.lock();if(!sink||!sink->wantsFrame(recording::Clock::now()))return nullptr;
    if(!captureSupported_){sink->fail("Surface does not support presentation readback");return nullptr;}
    if(sink->options().width!=extent_.width||sink->options().height!=extent_.height){sink->stop("Render size changed; finalized previous size. Start a new recording for the new size.");return nullptr;}
    auto &slot=recordingReadbacks_[recordingSlot_];recordingSlot_=(recordingSlot_+1)%unsigned(recordingReadbacks_.size());
    try {
        const auto bytes=VkDeviceSize(extent_.width)*extent_.height*capturePixelBytes();
        if(!slot.buffer||slot.buffer->size!=bytes)slot.buffer=makeHostBuffer(bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
        slot.sink=sink;slot.extent=extent_;slot.presented=false;slot.pending=true;return &slot;
    }catch(const std::exception &e){sink->fail(e.what());return nullptr;}
}
void VulkanRenderer::recordingPanel(const RenderScene &scene) {
    const auto display=!scene.fixedPresentationSettings&&displayOverride_?userDisplay_:scene.display;
    const auto session=recordingOwned_?recordingOwned_:recordingSink_.lock();
    const auto state=session?session->statistics():recording::Statistics{};
    if(session)ui::applicationDiagnosticEvent(diagnostics::Stage::recording,
        state.phase==recording::Phase::failed?diagnostics::Error::recordingFailed:diagnostics::Error::none);
    const bool active=session&&state.phase!=recording::Phase::completed&&state.phase!=recording::Phase::failed;
    if(!recordingPanelVisible_&&!active)return;
    const auto* viewport=ImGui::GetMainViewport();const auto scale=ui::applicationUiScale();
    ImGui::SetNextWindowSize({std::min(470*scale,viewport->WorkSize.x*.94F),
        std::min(440*scale,viewport->WorkSize.y*.94F)},ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({std::min(320*scale,viewport->WorkSize.x),
        std::min(240*scale,viewport->WorkSize.y)},viewport->WorkSize);
    if(ImGui::Begin("Local video recording",&recordingPanelVisible_)) {
        ImGui::TextWrapped("AVI | uncompressed lossless SDR RGB24 | optional 48 kHz stereo PCM16. Large files: bounded short clips. Uses only local files and resources.");
        ImGui::Text("Actual render size: %u x %u",extent_.width,extent_.height);
        ImGui::TextWrapped("Records the current presentation view (Original, remastered, comparison or captured scene/photo). Select that view in its existing controls. No native frames or unseen geometry are generated.");
        ImGui::BeginDisabled(active);
        ImGui::InputText("Private output folder",recordingFolder_,sizeof recordingFolder_);
        ImGui::Combo("Recording FPS",&recordingRate_,"30\0 60\0");
        ImGui::InputInt("Maximum seconds (1..120)",&recordingSeconds_);
        ImGui::InputInt("Maximum file MiB (1..2047)",&recordingMiB_);
        ImGui::Checkbox("Include accepted mixed presentation audio",&recordingAudio_);
        ImGui::Checkbox("Include editor overlays",&recordingIncludeEditor_);
        ImGui::TextWrapped("Audio respects output mute/pause/device delivery. Unavailable or late audio is explicitly counted as silence; this does not create missing native audio. Pause removes recording time and leaves the emulator running.");
        if(ImGui::Button("Start recording"))try {
            if(display.policy==CrtPolicy::entirePresentation&&activeDisplay(display)&&!recordingIncludeEditor_)
                throw std::runtime_error("Use game/HUD CRT policy or include editor overlays when recording the entire treated presentation");
            const auto root=std::filesystem::absolute(std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(recordingFolder_))));
            scene_capture::preparePrivateDirectory(root);
            recording::Options options;options.file=root/("recording-"+std::to_string(recording::Clock::now().time_since_epoch().count())+".avi");
            options.width=extent_.width;options.height=extent_.height;options.rate=recordingRate_?60U:30U;
            options.maximumSeconds=unsigned(recordingSeconds_);options.maximumBytes=std::uint64_t(recordingMiB_)*1024*1024;options.audio=recordingAudio_;
            recordingOwned_=std::make_shared<recording::Session>(options);recordTo(recordingOwned_);recording::activeAudio(recordingOwned_);
            ui::applicationDiagnosticEvent(diagnostics::Stage::recording);
            recordingMessage_="Recording started";
        }catch(const std::exception &e){ui::applicationDiagnosticEvent(diagnostics::Stage::recording,diagnostics::Error::recordingFailed);recordingMessage_=e.what();}
        ImGui::EndDisabled();
        if(session) {
            const auto s=session->statistics();
            ImGui::Text("%s | %.2f s | %llu encoded frames",s.phase==recording::Phase::recording?"Recording":s.phase==recording::Phase::paused?"Paused":s.phase==recording::Phase::finalizing?"Finalizing":s.phase==recording::Phase::completed?"Completed":"Failed",s.elapsedSeconds,static_cast<unsigned long long>(s.frames));
            ImGui::Text("Queue %u/4, maximum %u | dropped %llu | held output %llu",s.queueDepth,s.maximumQueueDepth,static_cast<unsigned long long>(s.queueDropped),static_cast<unsigned long long>(s.duplicated));
            ImGui::Text("Mixed PCM %llu | silence %llu | audio overflow %llu",static_cast<unsigned long long>(s.audioFrames),static_cast<unsigned long long>(s.silenceFrames),static_cast<unsigned long long>(s.audioOverflows));
            ImGui::Text("Worker %.2f ms max | %.1f MiB %s",s.maximumWorkerMilliseconds,double(s.bytes)/(1024*1024),s.phase==recording::Phase::completed?"final":"estimated payload");
            ImGui::TextWrapped("%s",session->options().file.string().c_str());
            ImGui::TextWrapped("%s",s.message.c_str());
            if(s.phase==recording::Phase::recording||s.phase==recording::Phase::paused) {
                if(ImGui::Button(s.phase==recording::Phase::paused?"Resume recording":"Pause recording"))session->pause(s.phase!=recording::Phase::paused);
                ImGui::SameLine();if(ImGui::Button("Stop and finalize"))session->stop();
            }
            if(ImGui::Button("Open output folder")) {
                const auto url=std::string("file:///")+session->options().file.parent_path().generic_string();
                if(!SDL_OpenURL(url.c_str()))recordingMessage_=SDL_GetError();
            }
        }
        ImGui::TextWrapped("%s",recordingMessage_.c_str());
        if(!recordingReference_.empty())ImGui::TextWrapped("Private project recording reference (not copied or revalidated automatically): %s",recordingReference_.c_str());
    }ImGui::End();
}
} // namespace mrr
