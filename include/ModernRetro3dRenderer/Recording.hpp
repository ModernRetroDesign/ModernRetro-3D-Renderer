// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <chrono>
#include <memory>
namespace mrr::recording {
using Clock=std::chrono::steady_clock;
struct Options {
    std::filesystem::path file;
    unsigned width{},height{},rate=30,maximumSeconds=120;
    std::uint64_t maximumBytes=1024ULL*1024*1024;
    bool audio=true;
};
enum class Phase { recording,paused,finalizing,completed,failed };
struct Statistics {
    Phase phase=Phase::recording;
    std::uint64_t frames{},sourceFrames{},duplicated{},rateSelectedOut{},queueDropped{},bytes{},
        audioFrames{},silenceFrames{},trimmedAudioFrames{},audioOverflows{},firstSource{},lastSource{};
    std::uint64_t audioClockJitterFrames{},audioDiscontinuities{};
    unsigned queueDepth{},maximumQueueDepth{},pauses{};
    double elapsedSeconds{},workerMilliseconds{},maximumWorkerMilliseconds{};
    std::string message;
    std::string sha256;
};
void validate(const Options &);
// CPU-owned immutable copies only. This API accepts no core, device, or emulator state.
class Session {
  public:
    explicit Session(Options,Clock::time_point origin=Clock::now());
    ~Session();
    Session(const Session &)=delete;
    bool wantsFrame(Clock::time_point) const;
    bool video(RgbaImage,Clock::time_point,std::uint64_t sourcePublication);
    void audio(std::span<const float> stereo,Clock::time_point firstSample,std::uint64_t streamEpoch=0);
    void pause(bool,Clock::time_point now=Clock::now());
    void stop(std::string message={}); // Nonblocking; completion follows trailer, flush and publication.
    void fail(std::string message); // Presentation failure; retain incomplete private output.
    void wait(); // Shutdown/tests only; never used in the native stepping path.
    Statistics statistics() const;
    const Options &options() const;
  private:
    struct Impl;std::unique_ptr<Impl> impl_;
};
// Application-owned routing for the already mixed/accepted 48 kHz stereo stream.
void activeAudio(std::weak_ptr<Session>);
void mixedAudio(std::span<const float>,Clock::time_point firstSample,std::uint64_t streamEpoch=0) noexcept;
} // namespace mrr::recording
