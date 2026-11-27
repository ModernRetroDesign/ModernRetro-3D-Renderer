// SPDX-License-Identifier: MIT
#include "ConsoleCinematic.hpp"
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <nlohmann/json.hpp>

namespace mrr {
namespace {
using namespace cinematic;
using Json = nlohmann::json;
bool ready(auto &future) {
    return future.valid() && future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}
void unchanged(const cinematic::Asset &asset, const std::filesystem::path &root) {
    const auto path = std::filesystem::canonical(asset.path), local = path.lexically_relative(root);
    if (path != asset.path || local.empty() || local.is_absolute() || *local.begin() == ".." ||
        std::filesystem::file_size(path) != asset.bytes ||
        std::filesystem::last_write_time(path) != asset.modified)
        throw std::runtime_error("Cinematic asset changed or escaped its root; reload the profile");
}
} // namespace
ConsoleCinematic::ConsoleCinematic(IRenderer &renderer, std::filesystem::path root)
    : renderer_(renderer), root_(std::move(root)) {
    std::snprintf(copyId_.data(), copyId_.size(), "my-cinematic");
}
ConsoleCinematic::~ConsoleCinematic() {
    unbind();
    for (auto &future : retired_)
        if (future.valid())
            future.wait();
}
void ConsoleCinematic::retire(std::unique_ptr<media::Player> player, std::shared_ptr<audio::Stream> audio) {
    if (!player && !audio)
        return;
    if (player)
        player->cancel();
    // Starts/resyncs are gated at two workers. An already pending audio result
    // may fill the third before source end, so defer that final exit as well.
    // At most one active player/stream and one pending audio result can arrive
    // while starts are gated. No producer is destroyed/joined on the hot path.
    if (retired_.size() >= 3) {
        if (deferred_.size() >= 3)
            throw std::runtime_error("Cinematic deferred retirement invariant violated");
        deferred_.push_back({std::move(player), std::move(audio)});
        return;
    }
    retired_.push_back(
        std::async(std::launch::async, [player = std::move(player), audio = std::move(audio)]() mutable {
            player.reset();
            audio.reset();
        }));
}
void ConsoleCinematic::stopMedia() {
    ++mediaEpoch_;
    retire(std::move(player_), std::move(externalAudio_));
    playerAsset_.clear();
    activeAudio_.clear();
    frame_.reset();
    texturePts_.reset();
    visualHealthy_ = false;
    presentationFailed_ = false;
    audioHealthy_ = true;
    activeSequence_.clear();
    emittedAudioEnd_.reset();
    if (videoTexture_) {
        renderer_.releaseSpriteTexture(videoTexture_);
        videoTexture_ = 0;
    }
    videoWidth_ = videoHeight_ = 0;
    audioBoundary_ = true;
}
void ConsoleCinematic::unbind() {
    ++requestEpoch_;
    binding_.reset();
    requested_.reset();
    preview_ = false;
    stopMedia();
    controller_.clear();
    previousProfile_.reset();
    for (auto texture : uiTextures_)
        renderer_.releaseSpriteTexture(texture);
    uiTextures_.clear();
    uiResources_.reset();
    history_.clear();
    sourcePreview_.reset();
    cachedDecoded_.reset();
    cachedDecoder_.clear();
    qualifiedWorld_ = false;
    trackPosition_.reset();
}
void ConsoleCinematic::bind(audio::Binding binding, bool discover) {
    unbind();
    binding_ = std::move(binding);
    draft();
    if(discover){request({});poll();}
}
void ConsoleCinematic::clear(bool nativeRestore) {
    ++generation_;
    preview_ = false;
    stopMedia();
    if(nativeRestore)controller_.nativeRestore();else controller_.discontinuity();
    cachedDecoded_.reset();
    cachedDecoder_.clear();
    qualifiedWorld_ = false;
    trackPosition_.reset();
    sourcePreview_.reset();
}
void ConsoleCinematic::pause(bool value) {
    paused_ = value;
    if (controller_.state().original.available) {
        auto observation = controller_.state().original;
        controller_.advance(
            std::move(observation), rateNumerator_, rateDenominator_, paused_, fast_,
            std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    }
}
void ConsoleCinematic::fastForward(bool value) {
    if (value != fast_)
        audioBoundary_ = true;
    if (value && !fast_) {
        preview_ = false;
        stopMedia();
    }
    fast_ = value;
}
void ConsoleCinematic::mode(Mode mode) {
    preview_ = false;
    controller_.mode(mode);
    if (controller_.state().original.available) {
        auto observation = controller_.state().original;
        controller_.advance(
            std::move(observation), rateNumerator_, rateDenominator_, paused_, fast_,
            std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    }
    audioBoundary_ = true;
    if (mode == Mode::original)
        stopMedia();
    else if (controller_.state().active && controller_.state().sequence &&
             controller_.state().playback != Playback::fallback) {
        const auto &sequence = *controller_.state().sequence;
        activeSequence_ = sequence.id;
        if (!sequence.video.empty())
            startMedia(sequence.video);
        reconcileAudio(controller_.state().seconds);
    }
}
void ConsoleCinematic::request(std::filesystem::path path) {
    if (binding_) {
        ++requestEpoch_;
        requested_ = std::move(path);
    }
}
void ConsoleCinematic::edit(std::string_view text) {
    if (text.size() >= editor_.size())
        throw std::runtime_error("Cinematic editor exceeds 256 KiB");
    std::copy(text.begin(), text.end(), editor_.begin());
    editor_[text.size()] = 0;
}
void ConsoleCinematic::draft() {
    if (!binding_)
        return;
    const auto &b = *binding_;
    Json j = {
        {"type", "cinematic"},
        {"version", 1},
        {"id", "my-cinematic"},
        {"name", "My cinematic presentation"},
        {"mode", "original"},
        {"binding",
         {{"system", b.system}, {"backend", b.backend}, {"revision", b.revision}, {"sha256", b.sha256}}},
        {"detection",
         {{"identity",
           {{"region", "ram"},
            {"offset", 0},
            {"width", 1},
            {"verified", false},
            {"evidence", "Candidate only; verify identity and boundaries before activation"}}}}},
        {"assets", Json::object()},
        {"sequences", Json::array()}};
    edit(j.dump(2));
}
std::filesystem::path ConsoleCinematic::saveAndActivate(std::string_view document, std::string_view id) {
    auto file = cinematic::saveProfileCopy(root_, document, id);
    request(file);
    return file;
}
void ConsoleCinematic::install(std::shared_ptr<const cinematic::Profile> profile) {
    if (!binding_ || profile->binding != *binding_)
        throw std::runtime_error("Cinematic profile binding changed");
    const auto observed = controller_.state().original;
    const bool sameReadContract = controller_.profile() &&
                                  controller_.profile()->binding == profile->binding &&
                                  controller_.profile()->detection == profile->detection;
    auto resources = std::make_shared<UIResources>();
    std::vector<TextureId> textures;
    try {
        for (const auto &[id, graphic] : profile->graphics) {
            const auto texture =
                renderer_.uploadSpriteTexture({graphic.atlas->width, graphic.atlas->height, graphic.rgba});
            textures.push_back(texture);
            if (id == "__font")
                resources->fonts.push_back({"cinematic-font", graphic.atlas, texture});
            else
                resources->textures[id] = {texture, graphic.atlas->width, graphic.atlas->height,
                                           graphic.atlas};
        }
    } catch (...) {
        for (auto texture : textures)
            renderer_.releaseSpriteTexture(texture);
        throw;
    }
    auto old = controller_.profile() ? std::make_shared<cinematic::Profile>(*controller_.profile()) : nullptr;
    stopMedia();
    controller_.activate(profile, *binding_);
    // Re-evaluate an immutable known source position after a paused edit. Frame
    // anchors are carried only by Controller's stricter exact-contract rule.
    if (sameReadContract && observed.available)
        controller_.advance(
            observed, rateNumerator_, rateDenominator_, paused_, fast_,
            std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    qualifiedWorld_ =
        cachedDecoded_ && cachedDecoder_ == profile->frameDecoder &&
        cachedDecoded_->sourceFrame == controller_.state().original.frame && cachedDecoded_->geometry &&
        cachedDecoded_->geometry->confidence == GraphicsConfidence::verified && cachedDecoded_->camera;
    trackPosition_.reset();
    if (qualifiedWorld_ && controller_.state().sequence && controller_.state().sequence->trackObject) {
        const auto object = std::find_if(
            cachedDecoded_->objects.begin(), cachedDecoded_->objects.end(),
            [&](const auto &item) { return item.id == controller_.state().sequence->trackObject; });
        if (object != cachedDecoded_->objects.end())
            trackPosition_ = object->transform.position;
    }
    previousProfile_ = std::move(old);
    for (auto texture : uiTextures_)
        renderer_.releaseSpriteTexture(texture);
    uiTextures_ = std::move(textures);
    uiResources_ = std::move(resources);
    edit(profile->sourceJson);
    message_ = "Cinematic profile validated; original is default";
}
void ConsoleCinematic::revert() {
    if (!previousProfile_)
        return;
    auto previous = previousProfile_;
    install(std::move(previous));
    audioBoundary_ = true;
}
void ConsoleCinematic::poll() {
    for (auto it = retired_.begin(); it != retired_.end();)
        if (ready(*it)) {
            it->get();
            it = retired_.erase(it);
        } else
            ++it;
    while (!deferred_.empty() && retired_.size() < 2) {
        auto media = std::move(deferred_.front());
        deferred_.pop_front();
        retire(std::move(media.player), std::move(media.audio));
    }
    if (ready(pendingAudio_)) {
        try {
            auto stream = pendingAudio_.get();
            if (pendingAudioEpoch_ == mediaEpoch_ && !activeAudio_.empty()) {
                retire({}, std::move(externalAudio_));
                externalAudio_ = std::move(stream);
                audioCursor_ = std::uint64_t(std::llround(pendingAudioSeconds_ * 48000));
            } else
                retire({}, std::move(stream));
        } catch (const std::exception &error) {
            if (pendingAudioEpoch_ == mediaEpoch_) {
                message_ = error.what();
                audioHealthy_ = false;
            }
        }
    }
    if (ready(pending_)) {
        const bool current = pendingEpoch_ == requestEpoch_ && binding_.has_value();
        try {
            auto profile = pending_.get();
            if (current) {
                if (profile)
                    install(std::move(profile));
                else {
                    controller_.clear();
                    message_ = "Cinematic semantics unavailable; original presentation retained";
                }
            }
        } catch (const std::exception &error) {
            if (current)
                message_ = error.what();
        }
    }
    if (!pending_.valid() && requested_ && binding_) {
        const auto file = std::move(*requested_);
        requested_.reset();
        const auto root = root_;
        const auto binding = *binding_;
        pendingEpoch_ = requestEpoch_;
        pending_ = std::async(
            std::launch::async, [root, file, binding]() -> std::shared_ptr<const cinematic::Profile> {
                if (!file.empty())
                    return cinematic::loadProfile(root, file, binding);
                const auto directory = root / "cinematics";
                if (!std::filesystem::exists(directory))
                    return {};
                std::vector<std::filesystem::path> files;
                for (const auto &entry : std::filesystem::directory_iterator(directory)) {
                    if (files.size() >= 128)
                        throw std::runtime_error("Cinematic catalog exceeds 128 files");
                    if (entry.path().extension() == ".json")
                        files.push_back(entry.path());
                }
                std::ranges::sort(files);
                std::shared_ptr<const cinematic::Profile> match;
                for (const auto &path : files) {
                    try {
                        auto next = cinematic::loadProfile(root, path, binding);
                        if (match)
                            throw std::runtime_error(
                                "Multiple cinematic profiles match; select one explicitly");
                        match = std::move(next);
                    } catch (const std::exception &error) {
                        if (std::string_view(error.what()).find("binding differs") == std::string_view::npos)
                            throw;
                    }
                }
                return match;
            });
    }
    if (preview_ && !player_ && !previewAsset_.empty())
        startMedia(previewAsset_);
    if (preview_ && player_) {
        const auto now = std::chrono::steady_clock::now();
        const double elapsed = std::clamp(std::chrono::duration<double>(now - lastPreview_).count(), 0.0, .1);
        lastPreview_ = now;
        const auto info = player_->metadata();
        if (!previewPaused_)
            previewTime_ += elapsed;
        if (info && previewTime_ >= info->duration) {
            stopPreview();
            message_ = "Preview finished; source presentation restored";
            return;
        }
        player_->target(previewTime_, previewPaused_);
        frame_ = player_->frame(previewTime_);
    } else if (player_ && controller_.state().active && controller_.state().playback != Playback::fallback &&
               controller_.mode() != Mode::original) {
        player_->target(controller_.state().seconds, paused_);
        frame_ = player_->frame(controller_.state().seconds);
    }
}
void ConsoleCinematic::startMedia(std::string_view id) {
    if (playerAsset_ == id && player_)
        return;
    if (retired_.size() >= 2 || !deferred_.empty()) {
        message_ = "Waiting for cancelled media cleanup; original retained";
        return;
    }
    const auto *profile = controller_.profile();
    if (!profile || !profile->assets.contains(id))
        return;
    if (player_)
        stopMedia();
    if (retired_.size() >= 2)
        return;
    const auto &asset = profile->assets.find(id)->second;
    player_ = std::make_unique<media::Player>(
        asset.path, media::FileIdentity{profile->root, asset.bytes, asset.modified});
    playerAsset_ = id;
    frame_.reset();
    texturePts_.reset();
}
void ConsoleCinematic::preview(std::string_view id) {
    stopMedia();
    if (!controller_.profile() || !controller_.profile()->assets.contains(id))
        return;
    previewAsset_ = id;
    startMedia(id);
    preview_ = true;
    previewPaused_ = false;
    previewTime_ = 0;
    lastPreview_ = std::chrono::steady_clock::now();
    message_ = "Explicit authored A/V preview overlay; no native cinematic identity inferred";
}
void ConsoleCinematic::previewSeek(double seconds) {
    if (player_ && preview_) {
        const auto info = player_->metadata();
        previewTime_ = std::clamp(seconds, 0.0, info ? info->duration : 0.0);
        player_->seek(previewTime_);
        frame_.reset();
        emittedAudioEnd_.reset();
        audioBoundary_ = true;
    }
}
void ConsoleCinematic::stopPreview() {
    preview_ = false;
    stopMedia();
    mode(controller_.mode());
}
void ConsoleCinematic::reconcileAudio(double seconds) {
    const auto *profile = controller_.profile();
    const auto *sequence = controller_.state().sequence;
    if (!profile || !sequence || sequence->audioAsset.empty())
        return;
    if (activeAudio_ != sequence->audioAsset) {
        retire({}, std::move(externalAudio_));
        activeAudio_ = sequence->audioAsset;
    }
    const auto desired = std::uint64_t(std::llround(seconds * 48000));
    if (pendingAudio_.valid() || retired_.size() >= 2 || !deferred_.empty())
        return;
    if (externalAudio_ && std::abs(std::int64_t(audioCursor_) - std::int64_t(desired)) <= 2400)
        return;
    const auto asset = profile->assets.at(activeAudio_);
    const auto root = profile->root;
    const bool loop = sequence->audioLoop;
    pendingAudioEpoch_ = mediaEpoch_;
    pendingAudioSeconds_ = seconds;
    pendingAudio_ = std::async(std::launch::async, [asset, root, seconds, loop] {
        unchanged(asset, root);
        if (!asset.audioMetadata)
            throw std::runtime_error("External cinematic audio metadata unavailable");
        const auto &info = *asset.audioMetadata;
        const auto requested = std::uint64_t(std::llround(seconds * info.rate));
        auto stream = std::make_shared<audio::Stream>(
            asset.path, loop ? audio::Loop{0, 0, -1} : audio::Loop{},
            loop ? requested % info.frames : std::min(requested, info.frames));
        unchanged(asset, root);
        return stream;
    });
}
void ConsoleCinematic::observe(const IEmulatorBackend &core, const FrameState *decoded,
                               std::string_view decoder, bool step) {
    poll();
    singleStep_ = step;
    const auto *profile = controller_.profile();
    if (!profile) {
        visualHealthy_ = false;
        return;
    }
    const auto info = core.systemInformation();
    rateNumerator_ = info.frameRateNumerator;
    rateDenominator_ = info.frameRateDenominator;
    if (decoded) {
        cachedDecoded_ = *decoded;
        cachedDecoder_ = decoder;
    } else {
        cachedDecoded_.reset();
        cachedDecoder_.clear();
    }
    const auto observation = cinematic::observe(core, profile->detection, generation_);
    const auto &state = controller_.advance(
        observation, info.frameRateNumerator, info.frameRateDenominator, paused_, fast_,
        std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    qualifiedWorld_ = decoded && decoder == profile->frameDecoder &&
                      decoded->sourceFrame == observation.frame && decoded->geometry &&
                      decoded->geometry->confidence == GraphicsConfidence::verified && decoded->camera;
    if (recordEvidence_ && (history_.empty() || history_.back().frame != observation.frame ||
                            history_.back().generation != observation.generation)) {
        history_.push_back(observation);
        while (history_.size() > 256)
            history_.pop_front();
    }
    trackPosition_.reset();
    if (qualifiedWorld_ && state.sequence && state.sequence->trackObject) {
        const auto object =
            std::find_if(decoded->objects.begin(), decoded->objects.end(),
                         [&](const auto &value) { return value.id == state.sequence->trackObject; });
        if (object != decoded->objects.end())
            trackPosition_ = object->transform.position;
    }
    if (state.event == Event::ended || state.event == Event::skipped || state.event == Event::restored) {
        preview_ = false;
        stopMedia();
    }
    if (state.event == Event::started || state.event == Event::changed || state.event == Event::restored)
        audioBoundary_ = true;
    if (preview_)
        return;
    if (!state.active) {
        visualHealthy_ = false;
        return;
    }
    if (controller_.mode() == Mode::original || state.playback == Playback::fallback) {
        if (player_ || externalAudio_)
            stopMedia();
        visualHealthy_ = false;
        audioHealthy_ = false;
        return;
    }
    if (!state.sequence)
        return;
    if (activeSequence_ != state.sequence->id) {
        stopMedia();
        activeSequence_ = state.sequence->id;
    }
    if (!state.sequence->video.empty()) {
        startMedia(state.sequence->video);
        if (player_) {
            player_->target(state.seconds, paused_);
            frame_ = player_->frame(state.seconds);
        }
    }
    reconcileAudio(state.seconds);
    if (player_ && player_->statistics().failed) {
        if (audioHealthy_)
            audioBoundary_ = true;
        message_ = player_->statistics().diagnostic;
        audioHealthy_ = false;
        frame_.reset();
    }
}
audio::CinematicInput ConsoleCinematic::audioForBlock(std::size_t offset, std::span<float> samples) {
    std::fill(samples.begin(), samples.end(), 0.F);
    const auto &state = controller_.state();
    if (!state.active && !preview_)
        return {};
    audio::CinematicInput input{true, audio::Mode::original, {}};
    if (presentationFailed_ || fast_ || (paused_ && !preview_ && !singleStep_) ||
        (preview_ && previewPaused_))
        return input;
    if (!preview_ &&
        (controller_.mode() == Mode::original || state.playback == Playback::fallback || !state.sequence))
        return input;
    const double time = (preview_ ? previewTime_ : state.seconds) + double(offset) / 48000;
    const auto policy = preview_ ? audio::Mode::overlay : state.sequence->audio;
    if (policy == audio::Mode::original || policy == audio::Mode::selective)
        return input;
    const auto desired = std::int64_t(std::llround(time * 48000));
    const auto leading = emittedAudioEnd_
                             ? std::size_t(std::clamp(*emittedAudioEnd_ - desired, std::int64_t(0),
                                                      std::int64_t(samples.size() / 2)))
                             : 0;
    auto audioSamples = samples.subspan(leading * 2);
    const double audioTime = time + double(leading) / 48000;
    bool healthy = true;
    if (!preview_ && state.sequence->video.empty() && !qualifiedWorld_)
        healthy = false;
    if (!preview_ && state.sequence->requireDialogue &&
        (!state.original.dialogueVerified || !state.original.dialogue ||
         (*state.original.dialogue && !controller_.cues().size())))
        healthy = false;
    if (!preview_ && state.sequence->requireWorld && !qualifiedWorld_)
        healthy = false;
    if (player_) {
        const auto info = player_->metadata();
        healthy &= frame_ != nullptr && info.has_value() && !player_->statistics().failed;
        if (info && frame_) {
            const bool ended = time >= info->duration;
            healthy &= ended ? state.sequence && state.sequence->endPolicy == EndPolicy::hold
                             : time - frame_->pts < .15;
            if (info->audio && !ended && !audioSamples.empty() &&
                (preview_ || !state.sequence || state.sequence->audioAsset.empty()))
                healthy &= player_->audio(audioTime, audioSamples);
        }
    } else if (preview_ || (!state.sequence->video.empty()))
        healthy = false;
    if (!preview_ && !state.sequence->audioAsset.empty()) {
        healthy &= externalAudio_ != nullptr;
        const auto wanted = desired + std::int64_t(leading);
        if (externalAudio_ && !audioSamples.empty()) {
            healthy &= std::abs(std::int64_t(audioCursor_) - wanted) <= 2400;
            while (healthy && std::int64_t(audioCursor_) < wanted) {
                float left{}, right{};
                healthy = externalAudio_->pop(left, right);
                if (healthy)
                    ++audioCursor_;
            }
            for (std::size_t i = 0; healthy && i < audioSamples.size() / 2; ++i) {
                float left{}, right{};
                if (!externalAudio_->pop(left, right)) {
                    healthy = false;
                    break;
                }
                audioSamples[i * 2] = left;
                audioSamples[i * 2 + 1] = right;
                ++audioCursor_;
            }
        }
    }
    if (audioHealthy_ != healthy)
        audioBoundary_ = true;
    audioHealthy_ = healthy;
    if (!healthy) {
        message_ = "Replacement A/V not synchronized/ready; whole original output retained";
        return input;
    }
    if (message_ == "Replacement A/V not synchronized/ready; whole original output retained")
        message_.clear();
    emittedAudioEnd_ =
        std::max(emittedAudioEnd_.value_or(desired), desired + std::int64_t(samples.size() / 2));
    input.policy = policy;
    input.stereo = samples;
    input.preview = preview_;
    if (!preview_) {
        const auto &sequence = *state.sequence;
        double gain = 1;
        if (sequence.fadeIn > 0)
            gain = std::min(gain, state.seconds / sequence.fadeIn);
        if (sequence.fadeOut > 0 && sequence.expectedDuration > 0)
            gain = std::min(gain, (sequence.expectedDuration - state.seconds) / sequence.fadeOut);
        input.gain = float(std::clamp(gain, 0.0, 1.0));
    }
    return input;
}
bool ConsoleCinematic::worldAvailable(const RenderScene &scene) const {
    return qualifiedWorld_ && !scene.meshes.empty() &&
           (!scene.sourceView || scene.sourceView->mode == SourceViewMode::split);
}
void ConsoleCinematic::apply(RenderScene &scene) {
    uploadMilliseconds_ = 0;
    sourcePreview_ = scene.originalFrame;
    scene.cinematic.reset();
    visualHealthy_ = false;
    const auto &state = controller_.state();
    const auto *profile = controller_.profile();
    if (!profile || (!state.active && !preview_))
        return;
    auto original = [&] {
        scene.cinematic.reset();
        scene.ui.reset();
        if (scene.originalFrame) {
            scene.sourceView = scene.originalFrame;
            scene.sourceView->mode = SourceViewMode::original;
        }
    };
    if (presentationFailed_) {
        original();
        return;
    }
    if (!preview_ && (controller_.mode() == Mode::original || state.playback == Playback::fallback ||
                      !state.sequence || fast_)) {
        original();
        return;
    }
    const auto *sequence = state.sequence;
    if (!preview_ && sequence->requireWorld && !worldAvailable(scene)) {
        message_ =
            "Qualified reconstructed world unavailable; alternative camera disabled; original retained";
        original();
        return;
    }
    if (!preview_ && !paused_ && sequence->audio != audio::Mode::original &&
        sequence->audio != audio::Mode::selective && !audioHealthy_) {
        original();
        return;
    }
    const bool video = preview_ || (sequence && !sequence->video.empty());
    VideoPresentation presentation;
    presentation.compare = !preview_ && controller_.mode() == Mode::compare;
    if (video) {
        if (!player_) {
            original();
            return;
        }
        const auto info = player_->metadata();
        const double time = preview_ ? previewTime_ : state.seconds;
        if (!info || !frame_ || player_->statistics().failed) {
            original();
            return;
        }
        if (time >= info->duration && (!sequence || sequence->endPolicy == EndPolicy::original)) {
            message_ = "Replacement EOF before source end: original fallback";
            original();
            return;
        }
        if (time < info->duration && time - frame_->pts > .15) {
            message_ = "Late replacement frame: original fallback; emulation continues";
            original();
            return;
        }
        try {
            const auto uploadStart = std::chrono::steady_clock::now();
            const bool needsUpload = !videoTexture_ || videoWidth_ != frame_->image.width ||
                                     videoHeight_ != frame_->image.height || texturePts_ != frame_->pts;
            if (!videoTexture_ || videoWidth_ != frame_->image.width ||
                videoHeight_ != frame_->image.height) {
                const auto next = renderer_.uploadSpriteTexture(frame_->image);
                if (videoTexture_)
                    renderer_.releaseSpriteTexture(videoTexture_);
                videoTexture_ = next;
                videoWidth_ = frame_->image.width;
                videoHeight_ = frame_->image.height;
                texturePts_ = frame_->pts;
                ++uploads_;
            } else if (texturePts_ != frame_->pts) {
                if (!renderer_.updateSpriteTexture(videoTexture_,
                                                   std::as_bytes(std::span(frame_->image.rgba)))) {
                    throw std::runtime_error("Video texture update unavailable");
                }
                texturePts_ = frame_->pts;
                ++uploads_;
            }
            if (needsUpload)
                uploadMilliseconds_ =
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - uploadStart)
                        .count();
        } catch (const std::exception &error) {
            message_ = std::string("Video presentation failed; original retained: ") + error.what();
            presentationFailed_ = true;
            audioHealthy_ = false;
            audioBoundary_ = true;
            original();
            return;
        }
        presentation.texture = videoTexture_;
        presentation.width = videoWidth_;
        presentation.height = videoHeight_;
        presentation.sampleAspect = frame_->sampleAspect;
        if (sequence) {
            presentation.fit = sequence->aspect;
            presentation.reframe = sequence->reframe;
        }
        if (scene.originalFrame) {
            scene.sourceView = scene.originalFrame;
            scene.sourceView->mode = presentation.compare ? SourceViewMode::split : SourceViewMode::original;
        }
    } else {
        if (!worldAvailable(scene)) {
            message_ = "No qualified visual layer for this cinematic type; original retained";
            original();
            return;
        }
        if (controller_.mode() == Mode::replacement)
            scene.sourceView.reset();
        else if (controller_.mode() == Mode::compare && scene.originalFrame) {
            scene.sourceView = scene.originalFrame;
            scene.sourceView->mode = SourceViewMode::split;
        }
        if (!sequence->camera.empty()) {
            auto camera = sampleCamera(sequence->camera, state.seconds);
            scene.camera = camera.camera;
            scene.graphics.exposure = camera.exposure;
        }
        if (sequence->trackObject) {
            if (!trackPosition_) {
                message_ = "Tracking target unavailable; original retained";
                original();
                return;
            }
            scene.camera.target = *trackPosition_ + sequence->trackOffset;
            const auto forward = scene.camera.target - scene.camera.eye,
                       axis = cross(forward, scene.camera.up);
            if (dot(forward, forward) < 1e-8F || dot(axis, axis) < 1e-8F) {
                message_ = "Tracking camera basis would be singular; original retained";
                original();
                return;
            }
        }
    }
    if (sequence && !preview_) {
        double gain = 1;
        if (sequence->fadeIn > 0)
            gain = std::min(gain, state.seconds / sequence->fadeIn);
        if (sequence->fadeOut > 0 && sequence->expectedDuration > 0)
            gain = std::min(gain, (sequence->expectedDuration - state.seconds) / sequence->fadeOut);
        gain = std::clamp(gain, 0.0, 1.0);
        if (sequence->transition == "dissolve" && video)
            presentation.opacity = float(gain);
        else if (sequence->transition == "black")
            presentation.fadeBlack = float(1 - gain);
        if (sequence->requireDialogue && state.original.dialogue && *state.original.dialogue &&
            !controller_.cues().size()) {
            message_ = "Current source dialogue/cue unavailable; original retained";
            original();
            return;
        }
    }
    scene.cinematic = presentation;
    if (sequence && !preview_ && !controller_.cues().empty() && uiResources_) {
        auto ui = std::make_shared<UIProfile>();
        auto source = std::make_shared<UIFrameState>();
        source->sourceFrame = state.original.frame;
        source->width = 1280;
        source->height = 720;
        source->scene = sequence->id;
        source->provenance = sequence->evidence;
        ui->logicalSize = {1280, 720};
        ui->textScale = profile->textScale;
        ui->fontFallback = {"cinematic-font"};
        auto add = [&](std::string id, std::string text, UIKind kind, Rect2D bounds, std::string asset = {},
                       float fontSize = 28) {
            source->elements.push_back({id,
                                        kind == UIKind::image ? UICategory::portrait : UICategory::dialogue,
                                        UIConfidence::verified,
                                        sequence->evidence,
                                        true,
                                        false,
                                        state.original.frame,
                                        {},
                                        {},
                                        text});
            UIBinding binding;
            binding.id = id;
            binding.source = id;
            binding.kind = kind;
            binding.bounds = bounds;
            binding.font = "cinematic-font";
            binding.asset = std::move(asset);
            binding.fontSize = fontSize;
            binding.color = kind == UIKind::panel ? std::array<float, 4>{.015F, .025F, .05F, .94F}
                                                  : std::array<float, 4>{1, 1, 1, 1};
            binding.background = {.015F, .025F, .05F, .94F};
            binding.layer = 100;
            binding.filter = SpriteFilter::linear;
            binding.outlineWidth = 1;
            binding.lineSpacing = 1.1F;
            ui->bindings.push_back(std::move(binding));
        };
        unsigned index{};
        for (const auto *cue : controller_.cues()) {
            const auto id = "cinematic-" + std::to_string(index++);
            add(id + "-panel", "", UIKind::panel, {64, 548, 1152, 148});
            const auto portrait = !cue->portrait.empty()      ? cue->portrait
                                  : profile->portrait.empty() ? std::string{}
                                                              : "__portrait";
            if (!portrait.empty())
                add(id + "-portrait", "", UIKind::image, {80, 568, 104, 104}, portrait);
            add(id + "-speaker", cue->speaker, UIKind::text, {208, 558, 960, 34}, {}, 24);
            std::string text = cue->text;
            for (const auto &choice : cue->choices)
                text += "\n" + choice;
            add(id + "-text", text, UIKind::text, {208, 596, 960, 92}, {}, 28);
        }
        scene.ui =
            std::make_shared<UIPresentation>(UIPresentation{ui, source, state.original.frame, uiResources_});
    }
    visualHealthy_ = true;
}
std::filesystem::path ConsoleCinematic::saveEvidence() {
    if (!binding_)
        throw std::runtime_error("Load content before recording cinematic evidence");
    const auto &b = *binding_;
    Json frames = Json::array();
    auto optional = [](const auto &value) -> Json { return value ? Json(*value) : Json(nullptr); };
    for (const auto &item : history_)
        frames.push_back({{"frame", item.frame},
                          {"generation", item.generation},
                          {"identity", optional(item.identity)},
                          {"position", optional(item.position)},
                          {"scene", optional(item.scene)},
                          {"dialogue", optional(item.dialogue)},
                          {"skip", optional(item.skip)},
                          {"active", item.active},
                          {"available", item.available},
                          {"mappingVerified", item.verified}});
    Json document = {
        {"format", "mrr-cinematic-evidence"},
        {"version", 1},
        {"binding",
         {{"system", b.system}, {"backend", b.backend}, {"revision", b.revision}, {"sha256", b.sha256}}},
        {"confidence",
         "Recorded observations; verification remains specific to the authored source contract"},
        {"frames", frames},
        {"scope", "Declared scalar fields only; no framebuffer, original movie, PCM, memory dump or "
                  "extracted dialogue exported"}};
    const auto relative =
        std::filesystem::path("generated/cinematic-evidence") /
        ("observations-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) +
         ".json");
    analysis::writeLocalJson(root_, relative, document.dump(2));
    return root_ / relative;
}
} // namespace mrr
