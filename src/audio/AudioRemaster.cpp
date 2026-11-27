// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace mrr::audio {
namespace {
bool usableListener(const Listener &listener) {
    auto finite = [](Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); };
    const auto axis = cross(listener.forward, listener.up);
    return finite(listener.position) && finite(listener.forward) && finite(listener.up) && finite(axis) &&
           dot(axis, axis) > 1e-10F;
}
void unchanged(const Asset &asset, const std::filesystem::path &root) {
    if (!asset.identityBound)
        return;
    const auto resolved = std::filesystem::weakly_canonical(asset.path),
               relative = resolved.lexically_relative(root);
    if (relative.empty() || relative.is_absolute() || *relative.begin() == ".." || resolved != asset.path ||
        std::filesystem::file_size(asset.path) != asset.encodedBytes ||
        std::filesystem::last_write_time(asset.path) != asset.modified)
        throw std::runtime_error("Audio asset changed or escaped its root; reload the profile");
}
std::shared_ptr<Stream> preparedStream(Asset asset, std::optional<Asset> intro,
                                       const std::filesystem::path &root, Loop loop) {
    unchanged(asset, root);
    if (intro)
        unchanged(*intro, root);
    auto stream =
        std::make_shared<Stream>(asset.path, loop, 0, intro ? intro->path : std::filesystem::path{});
    const auto &info = stream->metadata();
    if (info.rate != asset.metadata.rate || info.channels != asset.metadata.channels ||
        info.frames != asset.metadata.frames)
        throw std::runtime_error("Audio metadata changed after profile validation");
    unchanged(asset, root);
    if (intro)
        unchanged(*intro, root);
    return stream;
}
std::optional<std::uint32_t> read(const IEmulatorBackend &backend, const ObservationSource &source) {
    if (source.region.empty())
        return {};
    std::array<std::byte, 4> bytes{};
    if (!std::holds_alternative<std::monostate>(
            backend.readMemory(source.region, source.offset, std::span(bytes).first(source.width))))
        return {};
    std::uint32_t value{};
    for (unsigned i = 0; i < source.width; ++i) {
        if (source.bigEndian)
            value = (value << 8) | std::to_integer<unsigned>(bytes[i]);
        else
            value |= std::uint32_t(std::to_integer<unsigned>(bytes[i])) << (8 * i);
    }
    return value;
}
} // namespace
Remaster::Remaster(Engine &engine) : engine_(engine) {}
Remaster::~Remaster() = default;
void Remaster::activate(std::shared_ptr<const Profile> profile, const Binding &binding) {
    if (!profile || profile->binding != binding)
        throw std::runtime_error("Audio activation binding mismatch; previous presentation retained");
    // Preparation/decoding has already succeeded; only now replace the active presentation.
    discontinuity(Discontinuity::profileChange);
    profile_ = std::move(profile);
    counters_.assign(profile_->effects.size(), {});
    frameEventIds_.assign(profile_->frameEvents.size(), 0);
    frameEventsInitialized_ = false;
    observations_.clear();
    observations_.reserve(counters_.size() + 1);
    requested_ = profile_->mode;
    engine_.listener(profile_->authoredListener);
    listenerDiagnostic_ = "Authored fixed listener";
    for (unsigned i = 0; i < profile_->gains.size(); ++i)
        engine_.gain(static_cast<Bus>(i), profile_->gains[i]);
    engine_.environment(profile_->lowpass, profile_->reverb);
    mode(requested_);
    diagnostic_ = "Profile activated; waiting for a verified music observation";
}
void Remaster::deactivate() {
    discontinuity(Discontinuity::unload);
    profile_.reset();
    counters_.clear();
    observations_.clear();
    requested_ = Mode::original;
    engine_.mode(Mode::original);
    diagnostic_ = "Original audio; no audio profile";
}
void Remaster::mode(Mode mode) {
    requested_ = mode;
    if (mode != Mode::overlay) {
        queuedPreview_.reset();
        engine_.stopPreview();
    }
    retryMusic_ = true;
    if (mode == Mode::overlay || mode == Mode::selective || mode == Mode::original)
        engine_.mode(mode, false);
    else if (profile_ && musicId_ && profile_->music.contains(*musicId_) &&
             !engine_.diagnostics().track.empty())
        engine_.mode(mode);
    else
        engine_.mode(Mode::original);
}
void Remaster::discontinuity(Discontinuity reason, std::uint64_t frame) {
    ++generation_;
    queuedPreview_.reset();
    engine_.discontinuity(reason, frame);
    engine_.mode(Mode::original);
    musicId_.reset();
    currentMapping_.reset();
    lastFrame_.reset();
    for (auto &c : counters_)
        c = {};
    retryMusic_ = true;
    ambienceStarted_ = false;
    currentAmbience_.clear();
    frameEventsInitialized_ = false;
    std::fill(frameEventIds_.begin(), frameEventIds_.end(), 0);
    eventSequence_ = 0;
}
void Remaster::requestMusic(std::uint32_t id, const MusicMapping &mapping) {
    if (pending_.valid())
        return;
    if (mapping.stop) {
        if (currentMapping_ && !currentMapping_->outro.empty()) {
            MusicMapping outro;
            outro.asset = currentMapping_->outro;
            outro.fade = mapping.fade;
            requestMusic(id, outro);
            return;
        }
        engine_.stopMusic(mapping.fade);
        engine_.mode(requested_, false);
        retryMusic_ = false;
        diagnostic_ = "Verified music stop";
        return;
    }
    const auto &asset = profile_->assets.at(mapping.asset);
    const auto loop = mapping.loop;
    const auto intro = mapping.intro.empty() ? std::optional<Asset>{}
                                             : std::optional<Asset>(profile_->assets.at(mapping.intro));
    const auto root = profile_->root;
    requestGeneration_ = generation_;
    pendingId_ = id;
    pendingMapping_ = mapping;
    pendingPreview_ = false;
    pending_ = std::async(std::launch::async,
                          [asset, loop, intro, root] { return preparedStream(asset, intro, root, loop); });
    retryMusic_ = false;
    diagnostic_ = "Preparing replacement stream; original retained until ready";
}
void Remaster::requestPreview() {
    if (!profile_ || pending_.valid() || !queuedPreview_)
        return;
    const auto id = std::move(*queuedPreview_);
    queuedPreview_.reset();
    const auto asset = profile_->assets.at(id);
    const auto root = profile_->root;
    requestGeneration_ = generation_;
    pendingId_.reset();
    pendingMapping_ = {};
    pendingMapping_.asset = id;
    pendingMapping_.fade = .05;
    pendingPreview_ = true;
    pending_ = std::async(std::launch::async, [asset, root] { return preparedStream(asset, {}, root, {}); });
}
void Remaster::poll() {
    if (engine_.diagnostics().streamFailures != streamFailures_) {
        streamFailures_ = engine_.diagnostics().streamFailures;
        engine_.mode(Mode::original);
        engine_.stopMusic(0);
        diagnostic_ = "Streaming decode failed; original audio retained";
        retryMusic_ = false;
    }
    if (pending_.valid()) {
        if (pending_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        const bool obsolete = !profile_ || requestGeneration_ != generation_ ||
                              (pendingPreview_ ? requested_ != Mode::overlay || queuedPreview_.has_value()
                                               : pendingId_ != musicId_);
        try {
            auto stream = pending_.get();
            if (!obsolete) {
                const auto id =
                    pendingPreview_ ? "__preview-" + pendingMapping_.asset : std::to_string(*pendingId_);
                if (!engine_.music(id, std::move(stream), pendingMapping_.fade, pendingMapping_.curve,
                                   pendingMapping_.gain, pendingPreview_ ? Bus::ui : Bus::music,
                                   pendingPreview_ ? Spatial{} : pendingMapping_.spatial))
                    throw std::runtime_error("Replacement stream unavailable");
                if (!pendingPreview_)
                    currentMapping_ = pendingMapping_;
                engine_.mode(requested_, false);
                diagnostic_ = pendingPreview_
                                  ? "Explicit authored preview; source identity not inferred"
                                  : "Verified music ID " + id +
                                        "; replacement timeline (source playback position unavailable)";
            }
        } catch (const std::exception &error) {
            if (!obsolete) {
                if (pendingPreview_)
                    engine_.stopPreview();
                else {
                    engine_.mode(Mode::original);
                    engine_.stopMusic(0);
                    retryMusic_ = false;
                }
                diagnostic_ = std::string("Audio asset unavailable: ") + error.what();
            }
        }
        if (obsolete && !pendingPreview_)
            retryMusic_ = true;
    }
    // Coalesce control-side changes without requiring another emulator frame.
    if (profile_ && retryMusic_ && musicId_) {
        const auto found = profile_->music.find(*musicId_);
        if (found != profile_->music.end())
            requestMusic(*musicId_, found->second);
    }
    if (!pending_.valid())
        requestPreview();
}
void Remaster::observe(const IEmulatorBackend &backend, std::uint64_t frame,
                       const std::optional<CameraState> &camera) {
    poll();
    if (!profile_)
        return;
    if (lastFrame_ && frame < *lastFrame_)
        discontinuity(Discontinuity::rewind, frame);
    if (lastFrame_ && frame == *lastFrame_)
        return;
    lastFrame_ = frame;
    engine_.frame(frame);
    if (!profile_->guardBytes.empty()) {
        std::array<std::byte, 64> guard{};
        const auto bytes = std::span(guard).first(profile_->guardBytes.size());
        if (!std::holds_alternative<std::monostate>(
                backend.readMemory(profile_->guardRegion, profile_->guardOffset, bytes)) ||
            !std::equal(bytes.begin(), bytes.end(), profile_->guardBytes.begin())) {
            engine_.mode(Mode::original);
            engine_.stopMusic(0);
            musicId_.reset();
            for (auto &c : counters_)
                c = {};
            retryMusic_ = true;
            observations_.clear();
            diagnostic_ = "Waiting for verified source packet guard; original retained";
            return;
        }
    }
    engine_.listener(profile_->authoredListener);
    listenerDiagnostic_ = profile_->playerListener ? "Player listener unavailable; authored fixed fallback"
                                                   : "Authored fixed listener";
    if (profile_->cameraListener) {
        if (camera && usableListener({camera->eye, camera->target - camera->eye, camera->up})) {
            engine_.listener({camera->eye, camera->target - camera->eye, camera->up});
            listenerDiagnostic_ = "Presentation camera listener";
        } else
            listenerDiagnostic_ = "Camera listener unavailable; authored fixed fallback";
    }
    const auto ambience = currentMapping_ && !currentMapping_->ambience.empty() ? currentMapping_->ambience
                                                                                : profile_->ambience;
    if ((!ambienceStarted_ || currentAmbience_ != ambience) && !ambience.empty()) {
        if (engine_.ambience("ambience-" + ambience, profile_->assets.at(ambience).clip,
                             currentMapping_ ? currentMapping_->fade : .15, profile_->ambienceSpatial)) {
            ambienceStarted_ = true;
            currentAmbience_ = ambience;
        }
    }
    observations_.clear();
    const auto value = read(backend, profile_->musicSource);
    observations_.push_back(
        {"music", profile_->musicSource.evidence, value, profile_->musicSource.verified, frame});
    if (value && profile_->musicSource.verified) {
        const bool changed = musicId_ != value;
        musicId_ = value;
        const auto found = profile_->music.find(*value);
        if (found == profile_->music.end()) {
            engine_.mode(Mode::original);
            engine_.stopMusic(0);
            diagnostic_ = "Unmapped verified music ID " + std::to_string(*value) + "; original retained";
            retryMusic_ = true;
        } else if (changed || retryMusic_) {
            if (changed) {
                if (engine_.diagnostics().track.empty())
                    engine_.mode(Mode::original);
                retryMusic_ = true;
            }
            requestMusic(*value, found->second);
        }
    } else {
        engine_.mode(requested_ == Mode::overlay ? Mode::overlay : Mode::original);
        diagnostic_ = "Music observation unavailable or candidate-only; original retained (overlay only when "
                      "explicitly selected)";
    }
    for (std::size_t i = 0; i < profile_->effects.size(); ++i) {
        const auto &mapping = profile_->effects[i];
        auto &c = counters_[i];
        const auto counter = read(backend, mapping.source);
        observations_.push_back(
            {mapping.id, mapping.source.evidence, counter, mapping.source.verified, frame});
        if (!counter || !mapping.source.verified) {
            c.initialized = false;
            continue;
        }
        if (!c.initialized) {
            c.initialized = true;
            c.last = *counter;
            continue;
        }
        const auto mask =
            mapping.source.width == 4 ? 0xffffffffULL : (1ULL << (mapping.source.width * 8)) - 1;
        const auto delta = (std::uint64_t(*counter) - c.last) & mask;
        c.last = *counter;
        if (delta > 8) {
            diagnostic_ = "Effect counter discontinuity: historical effects discarded";
            continue;
        }
        auto voice = mapping.voice;
        if (mapping.positionSource) {
            const auto &source = *mapping.positionSource;
            std::array<float, 3> values{};
            const std::array axes{source.x, source.y, source.z};
            const std::array subtract{source.subtractX, source.subtractY, source.subtractZ};
            bool known = true;
            for (unsigned axis = 0; axis < 3; ++axis)
                if (axes[axis]) {
                    auto value = read(backend, *axes[axis]);
                    if (!axes[axis]->verified || !value) {
                        known = false;
                        break;
                    }
                    values[axis] = float(*value);
                }
            for (unsigned axis = 0; axis < 3 && known; ++axis)
                if (subtract[axis]) {
                    const auto value = read(backend, *subtract[axis]);
                    if (!subtract[axis]->verified || !value)
                        known = false;
                    else
                        values[axis] -= float(*value);
                }
            const Vec3 p{values[0] * source.scale.x + source.origin.x,
                         values[1] * source.scale.y + source.origin.y,
                         values[2] * source.scale.z + source.origin.z};
            if (known && std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
                std::abs(p.x) <= 1e6 && std::abs(p.y) <= 1e6 && std::abs(p.z) <= 1e6)
                voice.spatial.position = p;
            else
                voice.spatial.position.reset();
            engine_.sourcePosition(mapping.id, voice.spatial.position);
        }
        for (std::uint64_t n = 0; n < delta; ++n) {
            if (c.lastFrame && frame - c.lastFrame < mapping.cooldownFrames)
                continue;
            const auto &asset = profile_->assets.at(
                mapping.variants.empty() ? mapping.asset
                                         : mapping.variants[eventSequence_ % mapping.variants.size()]);
            if (engine_.effect(mapping.id, asset.clip, voice, ++eventSequence_))
                c.lastFrame = frame;
        }
    }
}
void Remaster::observeFrame(const FrameState &frame, std::string_view decoder) {
    if (!profile_ || profile_->frameDecoder.empty() || decoder != profile_->frameDecoder)
        return;
    if (frame.sourceFrame && *frame.sourceFrame != engine_.diagnostics().frame)
        return;
    if (profile_->playerListener) {
        engine_.listener(profile_->authoredListener);
        listenerDiagnostic_ = "Player listener unavailable; authored fixed fallback";
        const auto player =
            frame.player && frame.player->object
                ? std::find_if(frame.objects.begin(), frame.objects.end(),
                               [&](const auto &object) { return object.id == frame.player->object; })
                : frame.objects.end();
        if (player != frame.objects.end() && std::isfinite(player->transform.rotation.y)) {
            const auto yaw = player->transform.rotation.y;
            Listener listener{player->transform.position, {std::sin(yaw), 0, std::cos(yaw)}, {0, 1, 0}};
            if (usableListener(listener)) {
                engine_.listener(listener);
                listenerDiagnostic_ = "Verified decoder player listener";
            }
        }
    }
    auto name = [](GameplayEventType type) -> std::string_view {
        switch (type) {
        case GameplayEventType::melee:
            return "melee";
        case GameplayEventType::projectileFired:
            return "projectileFired";
        case GameplayEventType::damage:
            return "damage";
        case GameplayEventType::collectiblePickedUp:
            return "collectiblePickedUp";
        case GameplayEventType::healthPickedUp:
            return "healthPickedUp";
        case GameplayEventType::death:
            return "death";
        case GameplayEventType::gateOpened:
            return "gateOpened";
        case GameplayEventType::checkpointReached:
            return "checkpointReached";
        default:
            return {};
        }
    };
    for (std::size_t i = 0; i < profile_->frameEvents.size(); ++i) {
        const auto &mapping = profile_->frameEvents[i];
        if (!mapping.verified)
            continue;
        for (const auto &event : frame.events) {
            if (name(event.type) != mapping.type || !event.id || event.id <= frameEventIds_[i])
                continue;
            frameEventIds_[i] = event.id;
            if (!frameEventsInitialized_)
                continue;
            auto voice = mapping.voice;
            if (mapping.useEventPosition)
                voice.spatial.position = event.position;
            engine_.effect("frame-" + mapping.type, profile_->assets.at(mapping.asset).clip, voice,
                           ++eventSequence_);
        }
    }
    frameEventsInitialized_ = true;
}
void Remaster::preview(std::string_view id, bool music) {
    if (!profile_)
        return;
    const auto found = profile_->assets.find(id);
    if (found == profile_->assets.end())
        return;
    // Preview is explicitly requested; it never implies a verified source event.
    engine_.mode(Mode::overlay);
    requested_ = Mode::overlay;
    diagnostic_ = "Authored preview overlay; source identity not inferred";
    if (music) {
        queuedPreview_ = std::string(id);
        requestPreview();
    } else {
        VoiceSettings settings;
        settings.bus = Bus::ui;
        engine_.effect("__preview-effect", found->second.clip, settings);
    }
}
} // namespace mrr::audio
