// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Audio.hpp>
#include <ModernRetro3dRenderer/Emulator.hpp>
#include <future>
#include <map>

namespace mrr::audio {
struct Binding {
    std::string system, backend, revision, sha256;
    bool operator==(const Binding &) const = default;
};
struct Asset {
    std::filesystem::path path;
    std::string license, author;
    Metadata metadata;
    std::shared_ptr<const Clip> clip;
    bool streaming{};
    bool identityBound{};
    std::uintmax_t encodedBytes{};
    std::filesystem::file_time_type modified;
};
struct ObservationSource {
    std::string region, evidence;
    std::uint64_t offset{};
    unsigned width = 1;
    bool verified{};
    bool bigEndian{};
    bool operator==(const ObservationSource&)const = default;
};
struct MusicMapping {
    std::string asset;
    Loop loop;
    double fade = .1;
    Curve curve = Curve::equalPower;
    float gain = 1;
    bool stop{};
    std::string intro, outro, ambience;
    Spatial spatial;
};
struct PositionSource {
    std::optional<ObservationSource> x, y, z;
    Vec3 scale{1, 1, 1}, origin{};
    std::optional<ObservationSource> subtractX, subtractY, subtractZ;
};
struct EffectMapping {
    std::string id, asset;
    ObservationSource source;
    VoiceSettings voice;
    unsigned cooldownFrames{};
    std::vector<std::string> variants;
    std::optional<PositionSource> positionSource;
};
struct FrameEventMapping {
    std::string type, asset, evidence;
    bool verified{}, useEventPosition{};
    VoiceSettings voice;
};
struct Profile {
    std::string id, name, sourceJson;
    Binding binding;
    Mode mode = Mode::original;
    std::filesystem::path file, root;
    std::map<std::string, Asset, std::less<>> assets;
    ObservationSource musicSource;
    std::map<std::uint32_t, MusicMapping> music;
    std::string guardRegion;
    std::uint64_t guardOffset{};
    std::vector<std::byte> guardBytes;
    std::vector<EffectMapping> effects;
    std::array<float, static_cast<unsigned>(Bus::count)> gains{1, 1, 1, 1, 1, 1};
    float lowpass = 1, reverb = 0;
    std::string ambience;
    bool cameraListener{};
    bool playerListener{};
    Listener authoredListener;
    std::string listenerEvidence;
    Spatial ambienceSpatial;
    std::string frameDecoder;
    std::vector<FrameEventMapping> frameEvents;
};
// Strict versioned schema and decoded-resource validation. Fails transactionally.
std::shared_ptr<const Profile> loadProfile(const std::filesystem::path &profileRoot,
                                           const std::filesystem::path &file,
                                           const std::optional<Binding> &expected = {});
std::string validateProfileDocument(std::string_view); // canonical JSON, no filesystem access
// Atomic copy under private generated authoring root; never overwrites a public profile.
std::filesystem::path saveProfileCopy(const std::filesystem::path &profileRoot, std::string_view document,
                                      std::string_view id);
struct ObservedValue {
    std::string id, evidence;
    std::optional<std::uint32_t> value;
    bool verified{};
    std::uint64_t frame{};
};
class Remaster {
  public:
    explicit Remaster(Engine &);
    ~Remaster();
    void activate(std::shared_ptr<const Profile>, const Binding &);
    void deactivate();
    void mode(Mode);
    void observe(const IEmulatorBackend &, std::uint64_t frame,
                 const std::optional<CameraState> &camera = {});
    void observeFrame(const FrameState &, std::string_view decoder);
    void discontinuity(Discontinuity, std::uint64_t frame = 0);
    void poll();
    const Profile *profile() const { return profile_.get(); }
    const std::vector<ObservedValue> &observations() const { return observations_; }
    const std::string &diagnostic() const { return diagnostic_; }
    const std::string &listenerDiagnostic() const { return listenerDiagnostic_; }
    void preview(std::string_view asset, bool music);

  private:
    struct EffectCounter {
        bool initialized{};
        std::uint32_t last{};
        std::uint64_t lastFrame{};
    };
    void requestMusic(std::uint32_t, const MusicMapping &);
    void requestPreview();
    Engine &engine_;
    std::shared_ptr<const Profile> profile_;
    std::vector<ObservedValue> observations_;
    std::vector<EffectCounter> counters_;
    std::optional<std::uint32_t> musicId_;
    std::future<std::shared_ptr<Stream>> pending_;
    std::uint64_t requestGeneration_{}, generation_{}, eventSequence_{};
    std::optional<std::uint32_t> pendingId_;
    std::optional<std::string> queuedPreview_;
    MusicMapping pendingMapping_;
    std::optional<MusicMapping> currentMapping_;
    Mode requested_ = Mode::original;
    std::string diagnostic_;
    bool retryMusic_ = true, ambienceStarted_{};
    std::optional<std::uint64_t> lastFrame_;
    std::vector<std::uint64_t> frameEventIds_;
    bool frameEventsInitialized_{}, pendingPreview_{};
    std::string currentAmbience_;
    std::string listenerDiagnostic_ = "Authored fixed listener";
    std::uint64_t streamFailures_{};
};
} // namespace mrr::audio
