// SPDX-License-Identifier: MIT
#include "AudioOutput.hpp"
#include <algorithm>

namespace mrr::audio {
Output::Output(bool enabled) {
    if (enabled) {
        initialized_ = SDL_InitSubSystem(SDL_INIT_AUDIO);
        if (initialized_)
            open();
        else
            error_ = SDL_GetError();
    }
}
Output::~Output() {
    if (stream_)
        SDL_DestroyAudioStream(stream_);
    if (initialized_)
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
}
bool Output::open(SDL_AudioDeviceID id) {
    if (!initialized_)
        return false;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48000};
    auto *next = SDL_OpenAudioDeviceStream(id, &spec, callback, this);
    if (!next) {
        error_ = SDL_GetError();
        return false;
    }
    if (stream_)
        SDL_DestroyAudioStream(stream_);
    stream_ = next;
    ++observerEpoch_;
    error_.clear();
    if (!paused_.load())
        SDL_ResumeAudioStreamDevice(stream_);
    return true;
}
std::vector<Device> Output::devices() const {
    std::vector<Device> result;
    if (!initialized_)
        return result;
    int count{};
    auto *devices = SDL_GetAudioPlaybackDevices(&count);
    for (int i = 0; devices && i < count; ++i) {
        const char *name = SDL_GetAudioDeviceName(devices[i]);
        result.push_back({devices[i], name ? name : "Unnamed output"});
    }
    SDL_free(devices);
    return result;
}
bool Output::push(std::span<const float> stereo) {
    if (!stream_ || paused_.load() || stereo.empty() || stereo.size() % 2 || stereo.size() > 48000 * 2)
        return false;
    constexpr int maximumBytes = 4800 * 2 * sizeof(float);
    const auto bytes = int(stereo.size_bytes());
    const auto observedLead=observer_?std::max(0,SDL_GetAudioStreamQueued(stream_)):0;
    // A stalled output drops presentation PCM, never emulator execution. No growing latency.
    if (SDL_GetAudioStreamQueued(stream_) + bytes > maximumBytes) {
        ++overflows_;
        return false;
    }
    if (!SDL_PutAudioStreamData(stream_, stereo.data(), bytes)) {
        error_ = SDL_GetError();
        return false;
    }
    submittedFrames_ += stereo.size() / 2;
    if(observer_)try {
        const auto lead=std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(double(observedLead)/(48000*2*sizeof(float))));
        observer_(stereo,std::chrono::steady_clock::now()+lead,observerEpoch_);
    }catch(...){} // Diagnostic capture cannot alter accepted device delivery.
    return true;
}
void Output::clear() {
    ++observerEpoch_;
    if (stream_)
        SDL_ClearAudioStream(stream_);
}
void Output::pause(bool value) {
    if (paused_.exchange(value) == value)
        return;
    if (stream_) {
        if (value) {
            SDL_PauseAudioStreamDevice(stream_);
            clear();
        } else
            SDL_ResumeAudioStreamDevice(stream_);
    }
}
void Output::event(const SDL_Event &event) {
    if (!initialized_)
        return;
    if (event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED || event.type == SDL_EVENT_AUDIO_DEVICE_ADDED) {
        // Explicit devices become zombies after removal: SDL keeps consuming
        // their data until the application closes them. Default devices migrate.
        if (event.type == SDL_EVENT_AUDIO_DEVICE_REMOVED && !event.adevice.recording && stream_ &&
            event.adevice.which == logicalDevice()) {
            open();
            return;
        }
        SDL_AudioSpec spec{};
        if (!stream_ || !SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream_), &spec, nullptr))
            open();
    }
}
void SDLCALL Output::callback(void *data, SDL_AudioStream *, int additional, int) {
    auto &self = *static_cast<Output *>(data);
    const auto start = SDL_GetPerformanceCounter();
    if (additional > 0 && !self.paused_.load(std::memory_order_relaxed))
        self.emptyRequests_.fetch_add(1, std::memory_order_relaxed);
    self.callbacks_.fetch_add(1, std::memory_order_relaxed);
    const auto ticks = SDL_GetPerformanceCounter() - start;
    self.callbackTicks_.fetch_add(ticks, std::memory_order_relaxed);
    auto maximum = self.callbackMaximum_.load(std::memory_order_relaxed);
    while (ticks > maximum &&
           !self.callbackMaximum_.compare_exchange_weak(maximum, ticks, std::memory_order_relaxed)) {
    }
}
OutputStatistics Output::statistics() const {
    OutputStatistics result;
    result.overflows = overflows_;
    result.submittedFrames = submittedFrames_;
    result.emptyRequests = emptyRequests_.load();
    result.callbacks = callbacks_.load();
    const auto frequency = double(SDL_GetPerformanceFrequency());
    result.callbackMeanMicroseconds =
        result.callbacks ? double(callbackTicks_.load()) / double(result.callbacks) / frequency * 1e6 : 0;
    result.callbackMaximumMicroseconds = double(callbackMaximum_.load()) / frequency * 1e6;
    if (stream_) {
        result.queuedFrames = unsigned(std::max(0, SDL_GetAudioStreamQueued(stream_))) / (2 * sizeof(float));
        SDL_AudioSpec spec{};
        int period{};
        if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream_), &spec, &period)) {
            result.deviceRate = unsigned(spec.freq);
            result.deviceChannels = unsigned(spec.channels);
            result.deviceFormat = spec.format;
            result.devicePeriodFrames = unsigned(std::max(0, period));
        }
        result.queueMilliseconds = double(result.queuedFrames) / 48;
        result.latencyEstimateMilliseconds =
            result.queueMilliseconds +
            (result.deviceRate ? double(result.devicePeriodFrames) * 1000 / result.deviceRate : 0);
    }
    return result;
}
} // namespace mrr::audio
