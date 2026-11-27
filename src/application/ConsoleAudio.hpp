// SPDX-License-Identifier: MIT
#pragma once
#include "AudioOutput.hpp"
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <array>
#include <chrono>

namespace mrr {
class ConsoleCinematic;
class ConsoleEnvironment;
class ConsoleAudio {
  public:
    ConsoleAudio(bool enabled, std::filesystem::path root);
    void bind(audio::Binding, bool discover = true);
    std::string projectDraft() const;
    void restoreProjectDraft(std::string_view);
    void load(const std::filesystem::path& file) { request(file); }
    void unbind();
    void presentationRoot(std::filesystem::path root) { root_=std::move(root); }
    void clear(audio::Discontinuity reason = audio::Discontinuity::reset);
    void pause(bool);
    void poll();
    void push(const IEmulatorBackend &, const std::optional<CameraState> &camera = {},
              bool singleStep = false, const FrameState *decoded = nullptr, std::string_view decoder = {});
    void fastForward(bool value) { engine_.fastForward(value); }
    void stateBoundaryAudio(std::span<const float>);
    void event(const SDL_Event &event) { output_.event(event); }
    void panel(bool expand = false);
    const audio::Profile *profile() const { return remaster_.profile(); }
    const std::string& diagnostic()const{return message_;}
    // Paused authored-preview output only; valid until the next audio operation.
    // Native playback and cinematic/native mixed blocks are never exposed here.
    std::span<const float> authoredPreview()const{
        return paused_&&previewPlaying_?std::span<const float>(mixed_).first(authoredPreviewSamples_):std::span<const float>{};
    }
    const audio::Diagnostics &diagnostics() const { return engine_.diagnostics(); }
    audio::OutputStatistics outputStatistics() const { return output_.statistics(); }
    bool preparing() const { return pending_.valid() || requestedFile_.has_value(); }
    std::filesystem::path saveAndActivate(std::string_view, std::string_view id);
    void mode(audio::Mode);
    void previewAsset(std::string_view);
    void cinematic(ConsoleCinematic* value){cinematic_=value;}
    void environment(ConsoleEnvironment* value){environment_=value;}
    std::filesystem::path saveCandidateEvidence();

  private:
    void request(std::filesystem::path);
    void edit(std::string_view);
    void draft();
    audio::Engine engine_;
    audio::Remaster remaster_;
    audio::Output output_;
    std::filesystem::path root_;
    std::optional<audio::Binding> binding_;
    std::future<std::shared_ptr<const audio::Profile>> pending_;
    std::optional<audio::Binding> preparing_;
    std::optional<std::filesystem::path> requestedFile_;
    std::uint64_t requestEpoch_{}, preparingEpoch_{};
    std::array<float, 8192> mixed_{};
    std::size_t authoredPreviewSamples_{};
    std::array<float,8192> cinematicMixed_{};
    ConsoleCinematic* cinematic_{};
    ConsoleEnvironment* environment_{};
    bool environmentWas_{};float environmentLowpass_=1,environmentReverb_{};
    bool cinematicPreviewWas_{};
    std::uint64_t sampleRemainder_{};
    std::size_t lastNativeFrames_{};
    std::vector<float> pendingStateAudio_;
    audio::CandidateAnalysis candidateAnalysis_;
    audio::CandidateMetrics candidates_;
    bool analyse_{};
    std::array<char, 128 * 1024> editor_{};
    std::array<char, 512> path_{}, assetPath_{}, evidence_{};
    std::array<char, 128> assetId_{}, sourceRegion_{}, effectId_{};
    std::array<char, 64> copyId_{}, license_{}, author_{};
    std::array<char, 128> listenerDecoder_{};
    std::array<char, 2049> listenerEvidence_{};
    int listenerMode_{}, coordinateMode_{};
    float fixedPosition_[3]{}, fixedForward_[3]{0, 0, -1}, fixedUp_[3]{0, 1, 0};
    std::string message_, selectedAsset_;
    bool muted_{}, paused_{true}, showEditor_{}, verified_{}, streaming_ = true;
    int mode_{}, musicId_ = 1, offset_{}, width_ = 1, loopBegin_{}, loopEnd_{}, repeats_ = -1;
    float fade_ = .1F, spatialPosition_[3]{}, lowpass_ = 1, reverb_{};
    bool spatial_{}, spatialEnabled_ = true, previewPlaying_{};
    std::chrono::steady_clock::time_point previewUntil_{}, lastPump_ = std::chrono::steady_clock::now();
};
} // namespace mrr
