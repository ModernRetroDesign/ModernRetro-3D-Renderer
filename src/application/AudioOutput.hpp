// SPDX-License-Identifier: MIT
#pragma once
#include <SDL3/SDL.h>
#include <atomic>
#include <span>
#include <string>
#include <vector>
#include <functional>
#include <chrono>

namespace mrr::audio {
struct Device {
    SDL_AudioDeviceID id{};
    std::string name;
};
struct OutputStatistics {
    unsigned queuedFrames{}, devicePeriodFrames{}, deviceRate{}, deviceChannels{};
    SDL_AudioFormat deviceFormat{};
    std::uint64_t overflows{}, emptyRequests{}, callbacks{}, submittedFrames{};
    double queueMilliseconds{}, latencyEstimateMilliseconds{}, callbackMeanMicroseconds{},
        callbackMaximumMicroseconds{};
};
// One SDL AudioStream/device. The application mixes before queueing, outside SDL's callback.
class Output {
  public:
    explicit Output(bool enabled = true);
    ~Output();
    Output(const Output &) = delete;
    bool open(SDL_AudioDeviceID = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
    std::vector<Device> devices() const;
    bool push(std::span<const float> stereo);
    void clear();
    void pause(bool);
    void event(const SDL_Event &);
    bool available() const { return stream_ != nullptr; }
    SDL_AudioDeviceID logicalDevice() const { return stream_ ? SDL_GetAudioStreamDevice(stream_) : 0; }
    const std::string &error() const { return error_; }
    OutputStatistics statistics() const;
    // Owner-thread read-only observation after accepted final mixed PCM delivery.
    void observer(std::function<void(std::span<const float>,std::chrono::steady_clock::time_point,std::uint64_t)> value) { observer_=std::move(value); }

  private:
    static void SDLCALL callback(void *, SDL_AudioStream *, int, int);
    SDL_AudioStream *stream_{};
    bool initialized_{};
    std::string error_;
    std::atomic<bool> paused_{true};
    std::atomic<std::uint64_t> emptyRequests_{}, callbacks_{}, callbackTicks_{}, callbackMaximum_{};
    std::uint64_t overflows_{}, submittedFrames_{};
    std::function<void(std::span<const float>,std::chrono::steady_clock::time_point,std::uint64_t)> observer_;
    std::uint64_t observerEpoch_{};
};
} // namespace mrr::audio
