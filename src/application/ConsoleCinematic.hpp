// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <ModernRetro3dRenderer/Media.hpp>
#include <deque>
#include <future>
#include <utility>

namespace mrr {
class ConsoleCinematic {
  public:
    ConsoleCinematic(IRenderer &, std::filesystem::path);
    ~ConsoleCinematic();
    void bind(audio::Binding, bool discover = true);
    std::string projectDraft() const;
    void restoreProjectDraft(std::string_view);
    void load(const std::filesystem::path& file) { request(file); }
    void unbind();
    void presentationRoot(std::filesystem::path root) { root_=std::move(root); }
    void clear(bool nativeRestore = false);
    void poll();
    void observe(const IEmulatorBackend &, const FrameState *, std::string_view decoder,
                 bool singleStep = false);
    void pause(bool);
    void fastForward(bool);
    void apply(RenderScene &);
    audio::CinematicInput audioForBlock(std::size_t frameOffset, std::span<float>);
    bool takeAudioBoundary() { return std::exchange(audioBoundary_, false); }
    void mode(cinematic::Mode);
    void panel(bool expand=false);
    bool takeAnalysisRequest() { return std::exchange(analysisRequested_, false); }
    std::filesystem::path saveEvidence();
    void preview(std::string_view asset);
    void previewSeek(double);
    void stopPreview();
    bool previewing() const { return preview_; }
    void previewPause(bool value) {
        if (value != previewPaused_)
            audioBoundary_ = true;
        previewPaused_ = value;
    }
    bool previewPlaying() const { return preview_ && !previewPaused_; }
    double previewSeconds() const { return previewTime_; }
    std::filesystem::path saveAndActivate(std::string_view, std::string_view id);
    void revert();
    const cinematic::Profile *profile() const { return controller_.profile(); }
    const cinematic::State &state() const { return controller_.state(); }
    media::Statistics mediaStatistics() const {
        return player_ ? player_->statistics() : media::Statistics{};
    }
    bool preparing() const { return pending_.valid() || requested_.has_value(); }
    const std::string &diagnostic() const { return message_; }
    bool showingReplacement() const { return visualHealthy_; }
    bool presentationActive() const { return controller_.state().active || preview_; }
    std::uint64_t uploads() const { return uploads_; }
    double uploadMilliseconds() const { return uploadMilliseconds_; }
    std::size_t retirementTasks() const { return retired_.size(); }
    std::size_t deferredRetirements() const { return deferred_.size(); }

  private:
    void request(std::filesystem::path);
    void install(std::shared_ptr<const cinematic::Profile>);
    void stopMedia();
    void startMedia(std::string_view);
    void reconcileAudio(double);
    void retire(std::unique_ptr<media::Player>, std::shared_ptr<audio::Stream> = {});
    void edit(std::string_view);
    void draft();
    bool worldAvailable(const RenderScene &) const;
    IRenderer &renderer_;
    std::filesystem::path root_;
    cinematic::Controller controller_;
    std::optional<audio::Binding> binding_;
    std::optional<std::filesystem::path> requested_;
    std::future<std::shared_ptr<const cinematic::Profile>> pending_;
    std::uint64_t requestEpoch_{}, pendingEpoch_{}, generation_{}, mediaEpoch_{}, uploads_{};
    unsigned rateNumerator_ = 60, rateDenominator_ = 1;
    std::optional<FrameState> cachedDecoded_;
    std::string cachedDecoder_;
    std::shared_ptr<const cinematic::Profile> previousProfile_;
    std::unique_ptr<media::Player> player_;
    std::string playerAsset_, previewAsset_, selectedAsset_, activeSequence_, activeAudio_, message_;
    std::shared_ptr<const media::VideoFrame> frame_;
    std::optional<double> texturePts_;
    TextureId videoTexture_{};
    double uploadMilliseconds_{};
    unsigned videoWidth_{}, videoHeight_{};
    std::shared_ptr<UIResources> uiResources_;
    std::vector<TextureId> uiTextures_;
    std::shared_ptr<audio::Stream> externalAudio_;
    std::future<std::shared_ptr<audio::Stream>> pendingAudio_;
    std::vector<std::future<void>> retired_;
    struct RetiringMedia {
        std::unique_ptr<media::Player> player;
        std::shared_ptr<audio::Stream> audio;
    };
    std::deque<RetiringMedia> deferred_;
    std::uint64_t pendingAudioEpoch_{}, audioCursor_{};
    std::optional<std::int64_t> emittedAudioEnd_;
    double pendingAudioSeconds_{};
    bool paused_{}, fast_{}, singleStep_{}, audioBoundary_{}, audioHealthy_{true}, visualHealthy_{},
        qualifiedWorld_{}, presentationFailed_{};
    std::optional<Vec3> trackPosition_;
    bool preview_{}, previewPaused_{};
    double previewTime_{};
    std::chrono::steady_clock::time_point lastPreview_ = std::chrono::steady_clock::now();
    std::vector<char> editor_ = std::vector<char>(256 * 1024);
    std::array<char, 512> profilePath_{}, mediaPath_{}, evidence_{};
    std::array<char, 96> copyId_{}, assetId_{};
    std::array<char, 128> author_{}, license_{};
    unsigned cueIndex_{}, cameraIndex_{}, sequenceIndex_{};
    float seek_{}, subtitleOffset_{};
    bool recordEvidence_{}, analysisRequested_{};
    std::deque<cinematic::Observation> history_;
    std::optional<SourceView> sourcePreview_;
};
static_assert(sizeof(ConsoleCinematic) < 16 * 1024, "Large cinematic session buffers must stay on the heap");
} // namespace mrr
