// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/FrameState.hpp>
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace mrr::audio {
constexpr unsigned outputRate = 48000;
enum class Bus : unsigned { original, music, effects, ambience, ui, master, count };
enum class Mode { original, fullReplacement, selective, overlay };
enum class Curve { linear, equalPower };
enum class Space { world, screen, camera };
enum class Discontinuity { reset, restore, rewind, unload, profileChange };
enum class FastForward { mute, normal };
struct Metadata {
    unsigned rate{}, channels{};
    std::uint64_t frames{};
    std::string codec;
};
// Canonical decoded source-frame coordinates. end is exclusive, repeats = -1 is infinite.
struct Loop {
    std::uint64_t begin{}, end{};
    int repeats{};
};
class Decoder {
  public:
    explicit Decoder(const std::filesystem::path &);
    ~Decoder();
    Decoder(const Decoder &) = delete;
    const Metadata &metadata() const;
    std::size_t workingBytes() const noexcept;
    std::size_t read(std::span<float> interleaved);
    bool seek(std::uint64_t sourceFrame);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
struct Clip {
    Metadata source;
    std::vector<float> stereo;
    double decodeMilliseconds{}, conversionMilliseconds{};
};
std::shared_ptr<const Clip> decodeClip(const std::filesystem::path &,
                                       std::size_t byteLimit = 4 * 1024 * 1024);
// Disk I/O, codec state and conversion stay on the producer thread. SPSC ring is bounded.
class Stream {
  public:
    static constexpr std::size_t capacity = 32768;
    Stream(const std::filesystem::path &, Loop = {}, std::uint64_t startFrame = 0,
           const std::filesystem::path &separateIntro = {});
    ~Stream();
    Stream(const Stream &) = delete;
    bool pop(float &left, float &right) noexcept;
    std::size_t buffered() const noexcept;
    bool ended() const noexcept;
    bool failed() const noexcept;
    const Metadata &metadata() const;
    double decodeMilliseconds() const noexcept;
    std::size_t workingBytes() const noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
struct Listener {
    Vec3 position{}, forward{0, 0, -1}, up{0, 1, 0};
};
struct Spatial {
    bool enabled{};
    std::optional<Vec3> position;
    float minimumDistance = 1, maximumDistance = 50, rolloff = 1;
    Space space = Space::world;
};
struct VoiceSettings {
    Bus bus = Bus::effects;
    float gain = 1, pitch = 1;
    int priority{};
    unsigned maxInstances = 8;
    Spatial spatial;
    bool loop{};
};
struct Diagnostics {
    std::uint64_t samples{}, generation{}, frame{}, underruns{}, rejectedVoices{}, duplicateEvents{},
        streamFailures{};
    std::uint64_t effectStarts{}, musicStarts{}, ambienceStarts{};
    unsigned voices{}, streams{};
    std::size_t bufferedFrames{}, residentBytes{};
    double mixMilliseconds{}, decodeMilliseconds{};
    double musicSeconds{};
    float fadeGain{};
    bool musicPlaying{};
    Mode requested = Mode::original, effective = Mode::original;
    bool selectiveAvailable{};
    std::string status = "Original audio", track, lastEffect;
    bool cinematic{};
    Mode cinematicRequested = Mode::original, cinematicEffective = Mode::original;
    std::uint64_t cinematicSamples{};
};
struct CinematicInput {
    bool active{};
    Mode policy = Mode::original;
    std::span<const float> stereo;
    float gain = 1;
    bool preview{};
};
struct SourceBuses {
    std::span<const float> mixed, music, effects;
    bool verifiedSeparation{};
    CinematicInput cinematic;
};
struct CandidateMetrics {
    float rms{}, peak{}, correlation{}, zeroCrossingRate{};
    float spectralCentroidHz{}, referenceCorrelation{};
    bool authorizedReference{};
    bool referenceAvailable{}, energyChange{};
};
// Deterministic local signal features only. Never emits music/SFX identities or suppression authority.
class CandidateAnalysis {
  public:
    CandidateMetrics observe(std::span<const float>, unsigned channels, unsigned sampleRate = outputRate);
    void reference(std::span<const float>, unsigned channels);

  private:
    std::array<float, 256> previous_{};
    float previousRms_{};
    bool initialized_{};
    std::array<float, 256> reference_{};
    bool referenceLoaded_{};
};
// Application-side presentation only. Never owns or writes an emulator.
// Called serially by the presentation thread; render never opens files or allocates.
class Engine {
  public:
    static constexpr unsigned voiceLimit = 32;
    Engine();
    ~Engine();
    void mode(Mode, bool verifiedSeparation = false);
    Mode mode() const { return diagnostics_.effective; }
    void gain(Bus, float);
    float gain(Bus b) const { return targetGains_[static_cast<unsigned>(b)]; }
    void listener(Listener value);
    Listener listener() const { return listener_; }
    void environment(float lowpass, float reverb);
    float lowpass()const{return lowpass_;}float reverb()const{return reverb_;}
    bool effect(std::string key, std::shared_ptr<const Clip>, VoiceSettings = {}, std::uint64_t eventId = 0);
    void sourcePosition(std::string_view key, std::optional<Vec3>);
    void stopEffect(std::string_view key);
    bool ambience(std::string key, std::shared_ptr<const Clip>, double fadeSeconds = .15, Spatial = {},
                  std::string_view group = {}, float gain = 1);
    void fadeEffects(std::string_view prefix,double seconds=.15);
    bool music(std::string key, std::shared_ptr<Stream>, double fadeSeconds = .1, Curve = Curve::equalPower,
               float gain = 1, Bus bus = Bus::music, Spatial = {});
    void stopMusic(double fadeSeconds = .1);
    void stopPreview();
    void pause(bool value) { paused_ = value; }
    void fastForward(bool value, FastForward policy = FastForward::mute);
    void spatial(bool value) { spatial_ = value; }
    void discontinuity(Discontinuity, std::uint64_t frame = 0);
    bool event(std::uint64_t id, std::uint64_t frame);
    void frame(std::uint64_t value) { diagnostics_.frame = value; }
    void render(SourceBuses, std::span<float> stereo) noexcept;
    const Diagnostics &diagnostics() const { return diagnostics_; }

  private:
    struct Voice;
    std::array<std::unique_ptr<Voice>, voiceLimit> voices_;
    std::array<float, static_cast<unsigned>(Bus::count)> gains_{}, targetGains_{};
    std::array<std::uint64_t, 512> events_{};
    std::size_t eventNext_{};
    Listener listener_;
    Diagnostics diagnostics_;
    std::array<float, 8192> delay_{};
    std::size_t delayAt_{};
    float lowpass_ = 1, reverb_ = 0, filterL_{}, filterR_{};
    bool paused_{}, fast_{}, spatial_ = true;
    FastForward fastPolicy_ = FastForward::mute;
};
} // namespace mrr::audio
