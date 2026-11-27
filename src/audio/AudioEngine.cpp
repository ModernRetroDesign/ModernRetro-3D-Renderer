// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Audio.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace mrr::audio {
namespace {
constexpr auto index(Bus b) { return static_cast<unsigned>(b); }
float finite(float x) { return std::isfinite(x) ? x : 0.F; }
Vec3 normalized(Vec3 v, Vec3 fallback) {
    const float n = std::sqrt(dot(v, v));
    return n > .00001F ? v * (1.F / n) : fallback;
}
} // namespace
struct Engine::Voice {
    bool active{}, music{}, preview{};
    std::string key,ambienceGroup;
    std::shared_ptr<const Clip> clip;
    std::shared_ptr<Stream> stream;
    VoiceSettings settings;
    double cursor{};
    float envelope = 1, from = 1, to = 1;
    std::uint64_t fadeAt{}, fadeLength{};
    Curve curve{};
    void fade(float target, double seconds, Curve c) {
        from = envelope;
        to = target;
        fadeAt = 0;
        fadeLength = std::uint64_t(std::clamp(seconds, 0.0, 30.0) * outputRate);
        curve = c;
        if (!fadeLength)
            envelope = to;
    }
};
Engine::Engine() {
    gains_.fill(1);
    targetGains_.fill(1);
    for (auto &voice : voices_)
        voice = std::make_unique<Voice>();
}
Engine::~Engine() = default;
void Engine::listener(Listener value) {
    auto finite = [](Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); };
    const auto axis = cross(value.forward, value.up);
    if (!finite(value.position) || !finite(value.forward) || !finite(value.up) || dot(axis, axis) < 1e-10F)
        throw std::runtime_error("Invalid audio listener");
    listener_ = value;
}
void Engine::fastForward(bool value, FastForward policy) {
    if (value != fast_ && policy == FastForward::mute)
        for (auto &v : voices_)
            if (v->settings.bus == Bus::effects || v->settings.bus == Bus::ui)
                v->active = false;
    fast_ = value;
    fastPolicy_ = policy;
}
void Engine::sourcePosition(std::string_view key, std::optional<Vec3> position) {
    for (auto &voice : voices_)
        if (voice->active && voice->key == key)
            voice->settings.spatial.position = position;
}
void Engine::stopEffect(std::string_view key) {
    for (auto &voice : voices_)
        if (voice->active && !voice->music && voice->key == key)
            voice->active = false;
}
void Engine::fadeEffects(std::string_view prefix,double seconds) {
    if(prefix.empty() || !std::isfinite(seconds) || seconds<0 || seconds>30)
        throw std::invalid_argument("Invalid effect group fade");
    for(auto& v:voices_)if(v->active && v->key.starts_with(prefix))v->fade(0,seconds,Curve::equalPower);
}
bool Engine::ambience(std::string key, std::shared_ptr<const Clip> clip, double seconds, Spatial spatial,std::string_view group,float gain) {
    if (!std::isfinite(seconds) || seconds < 0 || seconds > 30 || !std::isfinite(gain) || gain<0 || gain>2 || !key.starts_with(group))
        return false;
    for (const auto &v : voices_)
        if (v->active && v->settings.bus == Bus::ambience && v->key == key && v->to != 0 && v->ambienceGroup==group) {
            v->settings.gain=gain;return true;
        }
    unsigned active{};
    for (const auto &v : voices_)
        if (v->active && v->settings.bus == Bus::ambience && v->ambienceGroup==group)
            ++active;
    if (active >= 2)
        for (auto &v : voices_)
            if (v->active && v->settings.bus == Bus::ambience && v->to == 0 && v->ambienceGroup==group) {
                v->active = false;
                break;
            }
    VoiceSettings settings;
    settings.bus = Bus::ambience;
    settings.loop = true;
    settings.maxInstances = 1;
    settings.spatial = spatial;
    settings.gain = gain;
    if (!effect(key, std::move(clip), settings))
        return false;
    for(auto& v:voices_)if(v->active && v->settings.bus==Bus::ambience && v->key==key)v->ambienceGroup=group;
    for (auto &v : voices_)
        if (v->active && v->settings.bus == Bus::ambience && v->ambienceGroup==group) {
            if (v->key == key) {
                v->envelope = seconds > 0 ? 0.F : 1.F;
                v->fade(1, seconds, Curve::equalPower);
            } else
                v->fade(0, seconds, Curve::equalPower);
        }
    return true;
}
void Engine::mode(Mode value, bool verified) {
    const auto expected = value == Mode::selective && !verified ? Mode::original : value;
    if (diagnostics_.requested == value && diagnostics_.effective == expected &&
        diagnostics_.selectiveAvailable == verified)
        return;
    diagnostics_.requested = value;
    diagnostics_.selectiveAvailable = verified;
    diagnostics_.effective = value;
    filterL_ = filterR_ = 0;
    delay_.fill(0);
    delayAt_ = 0;
    if (value == Mode::selective && !verified) {
        diagnostics_.effective = Mode::original;
        diagnostics_.status = "Selective music suppression unavailable: mixed PCM; original retained";
    } else if (value == Mode::fullReplacement)
        diagnostics_.status = "Full replacement: ALL original music and effects muted";
    else if (value == Mode::overlay)
        diagnostics_.status = "Explicit overlay: original and replacement may duplicate";
    else if (value == Mode::selective)
        diagnostics_.status = "Selective music replacement: verified separated music bus only";
    else
        diagnostics_.status = "Original audio";
}
void Engine::gain(Bus bus, float value) {
    if (index(bus) >= index(Bus::count) || !std::isfinite(value) || value < 0 || value > 2)
        throw std::runtime_error("Invalid audio bus gain");
    targetGains_[index(bus)] = value;
}
void Engine::environment(float cutoff, float reverb) {
    if (!std::isfinite(cutoff) || !std::isfinite(reverb) || cutoff < .01F || cutoff > 1 || reverb < 0 ||
        reverb > .6F)
        throw std::runtime_error("Invalid environmental filter");
    lowpass_ = cutoff;
    reverb_ = reverb;
}
bool Engine::effect(std::string key, std::shared_ptr<const Clip> clip, VoiceSettings settings,
                    std::uint64_t id) {
    if (fast_ && fastPolicy_ == FastForward::mute &&
        (settings.bus == Bus::effects || settings.bus == Bus::ui))
        return false;
    if (!clip || clip->stereo.empty() || clip->stereo.size() % 2 || settings.bus == Bus::master ||
        settings.bus == Bus::original || index(settings.bus) >= index(Bus::count) ||
        !std::isfinite(settings.gain) || settings.gain < 0 || settings.gain > 2 ||
        !std::isfinite(settings.pitch) || settings.pitch < .25F || settings.pitch > 4 ||
        !settings.maxInstances || settings.maxInstances > voiceLimit)
        return false;
    if (id && !event(id, diagnostics_.frame))
        return false;
    for (auto &v : voices_)
        if (!v->active)
            *v = Voice{};
    unsigned instances{};
    Voice *free{};
    Voice *victim{};
    std::size_t resident{};
    std::array<const Clip *, voiceLimit> clips{};
    std::size_t clipCount{};
    for (auto &v : voices_) {
        if (v->active) {
            if (v->key == key)
                ++instances;
            if (v->clip && std::find(clips.begin(), clips.begin() + clipCount, v->clip.get()) ==
                               clips.begin() + clipCount) {
                clips[clipCount++] = v->clip.get();
                resident += v->clip->stereo.size() * sizeof(float);
            }
            if (!v->music && v->settings.bus != Bus::ambience && v->settings.priority < settings.priority &&
                (!victim || v->settings.priority < victim->settings.priority))
                victim = v.get();
        } else if (!free)
            free = v.get();
    }
    const auto added =
        std::find(clips.begin(), clips.begin() + clipCount, clip.get()) == clips.begin() + clipCount
            ? clip->stereo.size() * sizeof(float)
            : 0;
    if (instances >= settings.maxInstances || resident + added > 16 * 1024 * 1024) {
        ++diagnostics_.rejectedVoices;
        return false;
    }
    auto *voice = free ? free : victim;
    if (!voice) {
        ++diagnostics_.rejectedVoices;
        return false;
    }
    *voice = Voice{};
    voice->active = true;
    voice->preview = key == "__preview-effect";
    voice->key = std::move(key);
    voice->clip = std::move(clip);
    voice->settings = settings;
    if (settings.bus == Bus::ambience)
        ++diagnostics_.ambienceStarts;
    else {
        ++diagnostics_.effectStarts;
        diagnostics_.lastEffect = voice->key;
    }
    return true;
}
bool Engine::music(std::string key, std::shared_ptr<Stream> stream, double seconds, Curve curve, float gain,
                   Bus bus, Spatial spatial) {
    const bool preview = bus == Bus::ui;
    if (!preview && key == diagnostics_.track) {
        for (const auto &v : voices_)
            if (v->active && v->music && v->key == key && v->to != 0)
                return true;
    }
    if (!stream || stream->failed() || !std::isfinite(seconds) || seconds < 0 || seconds > 30 ||
        !std::isfinite(gain) || gain < 0 || gain > 2 || (bus != Bus::music && bus != Bus::ui))
        return false;
    for (auto &v : voices_)
        if (!v->active)
            *v = Voice{};
    Voice *slot{};
    unsigned streams{};
    for (auto &v : voices_)
        if (v->active && v->music && v->preview == preview) {
            ++streams;
            v->fade(0, seconds, curve);
        } else if (!v->active && !slot)
            slot = v.get();
    // Interrupted crossfades retain at most two producer threads/rings.
    if (streams >= (preview ? 1U : 2U)) {
        for (auto &v : voices_)
            if (v->active && v->music && v->preview == preview && (preview || v->key != diagnostics_.track)) {
                v->active = false;
                v->stream.reset();
                slot = v.get();
                break;
            }
    }
    if (!slot) {
        ++diagnostics_.rejectedVoices;
        return false;
    }
    *slot = Voice{};
    slot->active = slot->music = true;
    slot->preview = preview;
    slot->key = key;
    slot->stream = std::move(stream);
    slot->settings.bus = bus;
    slot->settings.spatial = spatial;
    slot->settings.gain = gain;
    slot->envelope = seconds > 0 ? 0.F : 1.F;
    slot->fade(1, seconds, curve);
    if (!preview) {
        diagnostics_.track = std::move(key);
        ++diagnostics_.musicStarts;
    }
    return true;
}
void Engine::stopMusic(double seconds) {
    for (auto &voice : voices_)
        if (voice->active && voice->music && !voice->preview)
            voice->fade(0, std::isfinite(seconds) ? seconds : 0, Curve::equalPower);
    diagnostics_.track.clear();
}
void Engine::stopPreview() {
    for (auto &voice : voices_)
        if (voice->preview)
            voice->active = false;
}
bool Engine::event(std::uint64_t id, std::uint64_t frame) {
    if (!id)
        return false;
    diagnostics_.frame = frame;
    if (std::ranges::find(events_, id) != events_.end()) {
        ++diagnostics_.duplicateEvents;
        return false;
    }
    events_[eventNext_++ % events_.size()] = id;
    return true;
}
void Engine::discontinuity(Discontinuity, std::uint64_t frame) {
    for (auto &v : voices_)
        *v = Voice{};
    events_.fill(0);
    eventNext_ = 0;
    delay_.fill(0);
    delayAt_ = 0;
    filterL_ = filterR_ = 0;
    diagnostics_.track.clear();
    diagnostics_.samples = 0;
    diagnostics_.cinematicSamples = 0;
    diagnostics_.cinematic = false;
    diagnostics_.cinematicRequested = diagnostics_.cinematicEffective = Mode::original;
    diagnostics_.lastEffect.clear();
    diagnostics_.musicSeconds = 0;
    diagnostics_.fadeGain = 0;
    diagnostics_.musicPlaying = false;
    diagnostics_.voices = diagnostics_.streams = 0;
    diagnostics_.frame = frame;
    ++diagnostics_.generation;
}
void Engine::render(SourceBuses original, std::span<float> out) noexcept {
    const auto start = std::chrono::steady_clock::now();
    const auto frames = out.size() / 2;
    diagnostics_.voices = diagnostics_.streams = 0;
    diagnostics_.residentBytes = diagnostics_.bufferedFrames = 0;
    diagnostics_.decodeMilliseconds = 0;
    std::array<const Clip *, voiceLimit> clips{};
    std::size_t clipCount{};
    for (const auto &voice : voices_) {
        if (voice->clip && std::find(clips.begin(), clips.begin() + clipCount, voice->clip.get()) ==
                               clips.begin() + clipCount) {
            clips[clipCount++] = voice->clip.get();
            diagnostics_.residentBytes += voice->clip->stereo.size() * sizeof(float);
        }
        if (voice->stream) {
            diagnostics_.residentBytes += voice->stream->workingBytes();
            diagnostics_.bufferedFrames += voice->stream->buffered();
            diagnostics_.decodeMilliseconds += voice->stream->decodeMilliseconds();
        }
        if (voice->active) {
            ++diagnostics_.voices;
            if (voice->stream)
                ++diagnostics_.streams;
        }
    }
    auto effective = diagnostics_.effective;
    const bool cinematic=original.cinematic.active;
    if(cinematic!=diagnostics_.cinematic||(cinematic&&original.cinematic.policy!=diagnostics_.cinematicRequested)){
        filterL_=filterR_=0;delay_.fill(0);delayAt_=0;
    }
    diagnostics_.cinematic=cinematic;
    diagnostics_.cinematicRequested=original.cinematic.policy;
    if(cinematic){
        effective=original.cinematic.policy;
        if((effective==Mode::fullReplacement||effective==Mode::overlay||effective==Mode::selective)&&
            (original.cinematic.stereo.size()!=out.size()||!std::isfinite(original.cinematic.gain)||original.cinematic.gain<0||original.cinematic.gain>2))effective=Mode::original;
    }
    if (effective == Mode::selective &&
        (!original.verifiedSeparation || original.music.size() != out.size() ||
         original.effects.size() != out.size())) {
        effective = Mode::original;
    }
    diagnostics_.cinematicEffective=effective;
    for (std::size_t i = 0; i < frames; ++i) {
        for (unsigned b = 0; b < index(Bus::count); ++b) {
            const auto difference = targetGains_[b] - gains_[b];
            gains_[b] = std::abs(difference) < .000001F ? targetGains_[b] : gains_[b] + difference * .002F;
        }
        float left = 0, right = 0, replaceL = 0, replaceR = 0, uiL = 0, uiR = 0;
        const bool silent = paused_ || (fast_ && fastPolicy_ == FastForward::mute);
        if (!silent && effective != Mode::fullReplacement) {
            const auto samples = effective == Mode::selective ? original.effects : original.mixed;
            if (samples.size() > i * 2 + 1) {
                left = finite(samples[i * 2]) * gains_[index(Bus::original)];
                right = finite(samples[i * 2 + 1]) * gains_[index(Bus::original)];
            }
        }
        if (!(fast_ && fastPolicy_ == FastForward::mute))
            for (auto &voice : voices_) {
                auto &v = *voice;
                if (!v.active)
                    continue;
                if (paused_ && v.settings.bus != Bus::ui)
                    continue;
                float l = 0, r = 0;
                if (v.stream) {
                    if (!v.stream->pop(l, r)) {
                        if (v.stream->failed()) {
                            ++diagnostics_.streamFailures;
                            v.active = false;
                            continue;
                        }
                        if (v.stream->ended())
                            v.active = false;
                        else
                            ++diagnostics_.underruns;
                        continue;
                    }
                    ++v.cursor;
                } else {
                    const auto count = v.clip->stereo.size() / 2;
                    if (v.cursor >= double(count)) {
                        if (v.settings.loop)
                            v.cursor = std::fmod(v.cursor, double(count));
                        else {
                            v.active = false;
                            continue;
                        }
                    }
                    const auto at = std::size_t(v.cursor);
                    const auto next = v.settings.loop ? (at + 1) % count : std::min(at + 1, count - 1);
                    const auto blend = float(v.cursor - double(at));
                    l = v.clip->stereo[at * 2] + (v.clip->stereo[next * 2] - v.clip->stereo[at * 2]) * blend;
                    r = v.clip->stereo[at * 2 + 1] +
                        (v.clip->stereo[next * 2 + 1] - v.clip->stereo[at * 2 + 1]) * blend;
                    v.cursor += v.settings.pitch;
                }
                if (v.fadeLength && v.fadeAt < v.fadeLength) {
                    const auto t = float(++v.fadeAt) / float(v.fadeLength);
                    const auto angle = t * std::numbers::pi_v<float> * .5F;
                    const auto f =
                        v.curve == Curve::linear ? t : (v.to == 0 ? 1 - std::cos(angle) : std::sin(angle));
                    v.envelope = v.from + (v.to - v.from) * f;
                }
                if (v.to == 0 && (!v.fadeLength || v.fadeAt == v.fadeLength)) {
                    v.active = false;
                    continue;
                }
                float gl = 1, gr = 1;
                const auto &spatial = v.settings.spatial;
                if (spatial_ && spatial.enabled && spatial.position) {
                    const auto forward = normalized(listener_.forward, {0, 0, -1});
                    const auto rightAxis = normalized(cross(forward, listener_.up), {1, 0, 0});
                    const auto upAxis = normalized(cross(rightAxis, forward), {0, 1, 0});
                    const auto position = *spatial.position;
                    const auto delta =
                        spatial.space == Space::camera
                            ? rightAxis * position.x + upAxis * position.y - forward * position.z
                            : position - listener_.position;
                    const auto distance =
                        spatial.space == Space::screen ? std::abs(position.z) : std::sqrt(dot(delta, delta));
                    const auto minimum = std::max(.01F, spatial.minimumDistance),
                               maximum = std::max(minimum + .01F, spatial.maximumDistance);
                    const auto attenuation = distance >= maximum
                                                 ? 0.F
                                                 : std::pow(minimum / std::max(distance, minimum),
                                                            std::clamp(spatial.rolloff, 0.F, 4.F));
                    const auto pan = spatial.space == Space::screen
                                         ? std::clamp(position.x, -1.F, 1.F)
                                         : std::clamp(dot(normalized(delta, forward), rightAxis), -1.F, 1.F);
                    gl = attenuation * std::sqrt((1 - pan) * .5F);
                    gr = attenuation * std::sqrt((1 + pan) * .5F);
                    l = r = (l + r) * .5F;
                }
                const auto volume = v.settings.gain * v.envelope * gains_[index(v.settings.bus)];
                if (effective != Mode::original) {
                    if (v.settings.bus == Bus::ui) {
                        uiL += l * gl * volume;
                        uiR += r * gr * volume;
                    } else {
                        replaceL += l * gl * volume;
                        replaceR += r * gr * volume;
                    }
                }
            }
        if(cinematic){
            replaceL=replaceR=uiL=uiR=0;
            if((!silent||(original.cinematic.preview&&!(fast_&&fastPolicy_==FastForward::mute)))&&effective!=Mode::original&&original.cinematic.stereo.size()>i*2+1){
                replaceL=finite(original.cinematic.stereo[i*2])*gains_[index(Bus::music)]*original.cinematic.gain;
                replaceR=finite(original.cinematic.stereo[i*2+1])*gains_[index(Bus::music)]*original.cinematic.gain;
                ++diagnostics_.cinematicSamples;
            }
        }
        if (!silent||(cinematic&&original.cinematic.preview&&!(fast_&&fastPolicy_==FastForward::mute))) {
            filterL_ += (replaceL - filterL_) * lowpass_;
            filterR_ += (replaceR - filterR_) * lowpass_;
            const auto dl = delay_[delayAt_], dr = delay_[(delayAt_ + 1) % delay_.size()];
            delay_[delayAt_] = filterL_ + dl * reverb_;
            delay_[(delayAt_ + 1) % delay_.size()] = filterR_ + dr * reverb_;
            delayAt_ = (delayAt_ + 2) % delay_.size();
            left += (filterL_ + dl * reverb_);
            right += (filterR_ + dr * reverb_);
            if(!silent)++diagnostics_.samples;
        }
        left += uiL;
        right += uiR;
        if (!silent && effective == Mode::original && gains_[index(Bus::original)] == 1 &&
            gains_[index(Bus::master)] == 1 && original.mixed.size() > i * 2 + 1) {
            out[i * 2] = original.mixed[i * 2];
            out[i * 2 + 1] = original.mixed[i * 2 + 1];
        } else {
            out[i * 2] = std::clamp(left * gains_[index(Bus::master)], -1.F, 1.F);
            out[i * 2 + 1] = std::clamp(right * gains_[index(Bus::master)], -1.F, 1.F);
        }
    }
    if (out.size() % 2)
        out.back() = 0;
    diagnostics_.musicPlaying = false;
    for (const auto &v : voices_)
        if (v->active && v->music && !v->preview && v->key == diagnostics_.track) {
            diagnostics_.musicSeconds = v->cursor / outputRate;
            diagnostics_.fadeGain = v->envelope;
            diagnostics_.musicPlaying = true;
        }
    diagnostics_.mixMilliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}
} // namespace mrr::audio
