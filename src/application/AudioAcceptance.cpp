// SPDX-License-Identifier: MIT
#include "AudioAcceptance.hpp"
#include "ConsoleAudio.hpp"
#include <SDL3/SDL.h>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
namespace mrr {
namespace {
void demand(bool value, std::string_view message) {
    if (!value)
        throw std::runtime_error(std::string(message));
}
} // namespace
int audioAcceptance(ConsoleAudio &audio, ICartridgeBackend &core, IRenderer &renderer,
                    const std::filesystem::path &root, const std::function<void(InputState)> &tick,
                    const std::function<RenderScene()> &scene) {
    using Json = nlohmann::json;
    auto ready = [&] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (audio.preparing() && std::chrono::steady_clock::now() < deadline) {
            audio.poll();
            SDL_Delay(1);
        }
        demand(!audio.preparing(), "Audio authoring preparation deadline");
    };
    ready();
    demand(audio.profile() != nullptr, "Original audio profile did not bind");
    const auto folder = root / "evidence";
    std::filesystem::create_directories(folder);
    unsigned frozenChecks{}, uiFrames{};
    RgbaImage capture;
    auto render = [&] {
        std::array<std::byte, 2048> before{}, after{};
        demand(core.readMemory("cpu-ram", 0, before) == EmulatorResult<>{}, "AU21 source RAM unavailable");
        const auto frame = core.frameNumber();
        const auto pixels = std::get<VideoFrame>(core.videoFrame());
        std::vector<std::byte> video(pixels.rgba8.begin(), pixels.rgba8.end());
        const auto original = std::get<AudioSamples>(core.audioSamples());
        std::vector<float> pcm(original.interleaved.begin(), original.interleaved.end());
        bool rendered = false;
        for (unsigned retry = 0; retry < 8 && !rendered; ++retry)
            rendered = renderer.render(
                scene(),
                [&] {
                    ImGui::SetNextWindowPos({12, 12}, ImGuiCond_Always);
                    ImGui::SetNextWindowSize({650, 650}, ImGuiCond_Always);
                    ImGui::Begin("Audio remastering authoring acceptance");
                    audio.panel(true);
                    ImGui::End();
                },
                &capture);
        demand(rendered, "Audio authoring Vulkan capture deferred");
        ++uiFrames;
        demand(core.readMemory("cpu-ram", 0, after) == EmulatorResult<>{} && before == after &&
                   frame == core.frameNumber(),
               "Audio authoring changed native RAM/frame");
        const auto finalVideo = std::get<VideoFrame>(core.videoFrame());
        demand(std::equal(video.begin(), video.end(), finalVideo.rgba8.begin(), finalVideo.rgba8.end()),
               "Audio UI changed native video");
        const auto finalAudio = std::get<AudioSamples>(core.audioSamples());
        demand(
            std::equal(pcm.begin(), pcm.end(), finalAudio.interleaved.begin(), finalAudio.interleaved.end()),
            "Audio UI changed native PCM");
        ++frozenChecks;
    };
    const auto candidateFile = audio.saveCandidateEvidence();
    const auto candidate = Json::parse(std::ifstream(candidateFile));
    demand(candidate.at("confidence") == "candidate-only" && !candidate.contains("pcm"),
           "Candidate evidence must remain metadata-only and unverified");
    auto draft = Json::parse(audio.profile()->sourceJson);
    draft["music"]["2"]["fade"] = .2;
    draft["gains"]["music"] = .8;
    draft["authoredListener"] = {{"position", {1, 2, 3}}, {"forward", {0, 0, -1}}, {"up", {0, 1, 0}}};
    const auto copy = audio.saveAndActivate(draft.dump(), "audio-authoring-verified-copy");
    ready();
    demand(audio.profile() && audio.profile()->id == "audio-authoring-verified-copy",
           "Authoring copy activation failed");
    const auto *committed = audio.profile();
    auto invalid = draft;
    invalid["assets"]["title"]["path"] = "assets/audio/does-not-exist.wav";
    audio.saveAndActivate(invalid.dump(), "audio-authoring-rejected-copy");
    ready();
    demand(audio.profile() == committed, "Failed audio activation did not preserve prior profile");
    audio.mode(audio::Mode::fullReplacement);
    audio.pause(false);
    for (unsigned i = 0; i < 300; ++i) {
        InputState input;
        input.start = i == 40;
        input.primary = i == 80;
        input.secondary = i == 120;
        tick(input);
        if (i % 20 == 0)
            render();
    }
    demand(audio.diagnostics().musicStarts >= 1 && audio.diagnostics().effectStarts >= 3,
           "Verified native events did not reach audio playback");
    demand(core.pause() == EmulatorResult<>{}, "Native pause unavailable");
    audio.pause(true);
    const auto frozen = core.frameNumber();
    const auto samples = audio.diagnostics().samples;
    const auto submitted = audio.outputStatistics().submittedFrames;
    audio.previewAsset("attack");
    for (unsigned i = 0; i < 18; ++i) {
        SDL_Delay(17);
        audio.poll();
        render();
    }
    demand(core.frameNumber() == frozen && audio.diagnostics().samples == samples,
           "Preview advanced native/game audio timeline while paused");
    demand(audio.outputStatistics().submittedFrames > submitted,
           "Paused preview was not queued to SDL output");
    audio.mode(audio::Mode::original);
    audio.pause(false);
    demand(core.resume() == EmulatorResult<>{}, "Native resume unavailable");
    const auto generation = audio.diagnostics().generation;
    demand(core.reset() == EmulatorResult<>{}, "Native reset unavailable");
    audio.clear();
    demand(audio.diagnostics().generation > generation && audio.diagnostics().track.empty(),
           "Reset retained stale track");
    for (unsigned i = 0; i < 30; ++i)
        tick({});
    render();
    if (!capture.rgba.empty()) {
        std::ofstream image(folder / "audio-authoring.rgba", std::ios::binary);
        const std::array<std::uint32_t, 2> dimensions{capture.width, capture.height};
        image.write(reinterpret_cast<const char *>(dimensions.data()), sizeof(dimensions));
        image.write(reinterpret_cast<const char *>(capture.rgba.data()),
                    std::streamsize(capture.rgba.size()));
    }
    const auto stats = audio.outputStatistics();
    Json report = {
        {"format", "mrr-audio-ui-acceptance"},
        {"version", 1},
        {"nativeFramesBeforeReset", 300},
        {"uiFrames", uiFrames},
        {"frozenRamVideoPcmFrameChecks", frozenChecks},
        {"ramBytesPerCheck", 2048},
        {"authoringCopyValidated", true},
        {"invalidResourceRollback", true},
        {"pausedPreviewQueued", true},
        {"pausedPreviewPreservesGameAudioTimeline", true},
        {"resetClearsTrackAndIncrementsGeneration", true},
        {"callbackCount", stats.callbacks},
        {"submittedFrames", stats.submittedFrames},
        {"outputDriver", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "unavailable"},
        {"validation", renderer.validationEnabled()},
        {"uiScope", "Shared authoring action APIs and rendered ImGui controls; no claim of automated "
                    "mouse-click coverage"},
        {"nativeSaveStateRestore", "not exercised by this legacy fixture; see Milestone 23.5 qualification"}};
    std::ofstream(folder / "report.json") << report.dump(2) << '\n';
    audio.unbind();
    demand(audio.profile() == nullptr, "Unload retained profile");
    std::cout
        << "Audio Vulkan authoring passed: " << uiFrames << " UI frames, " << frozenChecks
        << " frozen native comparisons, private copy/failed activation, paused preview and reset. Evidence: "
        << folder.string() << '\n';
    return 0;
}
} // namespace mrr
