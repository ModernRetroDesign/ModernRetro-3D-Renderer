// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <ModernRetro3dRenderer/Camera.hpp>
#include <ModernRetro3dRenderer/UI.hpp>
#include <chrono>

namespace mrr::cinematic {
enum class Type { unknown, fmv, inEngine, dialogue, camera, still, transition };
enum class Sync { source, emulatedFrames, authored };
enum class Mode { original, replacement, compare };
enum class Playback { idle, buffering, playing, paused, fallback, ended };
enum class Event { none, started, changed, progressing, paused, skipped, ended, restored };
using Aspect = VideoFit;
enum class Ease { cut, linear, smooth };
enum class EndPolicy { original, hold };
struct CameraKey {
    double seconds{};
    CameraState camera;
    float exposure = 1;
    Ease ease = Ease::smooth;
};
struct CameraSample {
    CameraState camera;
    float exposure = 1;
};
CameraSample sampleCamera(std::span<const CameraKey>, double seconds);
struct Cue {
    double begin{}, end{};
    std::string text, speaker, portrait, locale = "en";
    std::optional<std::uint32_t> dialogue;
    std::vector<std::string> choices; // Authored labels only; never interprets choice input.
};
std::vector<Cue> parseSubRip(std::string_view); // Strict UTF-8 SRT subset, no markup.
struct AspectLayout {
    Rect2D bounds, clip;
    SpriteUV uv{0, 0, 1, 1};
};
AspectLayout videoLayout(unsigned width, unsigned height, float sampleAspect, Viewport destination, Aspect,
                         Rect2D reframe = {0, 0, 1, 1});
struct Detection {
    audio::ObservationSource identity, active, position, skip, scene, dialogue;
    std::uint32_t activeValue = 1;
    std::string guardRegion;
    std::uint64_t guardOffset{};
    std::vector<std::byte> guard;
    double ticksPerSecond = 60;
    bool operator==(const Detection &) const = default;
};
struct Sequence {
    std::string id, name, evidence, video, subtitleFile, audioAsset;
    bool audioLoop{};
    std::uint32_t sourceId{};
    std::optional<std::uint32_t> scene;
    int priority{};
    bool verified{}, requireDialogue{}, requireWorld{};
    Type type = Type::unknown;
    Sync sync = Sync::emulatedFrames;
    audio::Mode audio = audio::Mode::original;
    Aspect aspect = Aspect::preserve;
    Rect2D reframe{0, 0, 1, 1};
    double offset{}, speed = 1, expectedDuration{}, subtitleOffset{}, fadeIn{}, fadeOut{};
    EndPolicy endPolicy = EndPolicy::original;
    std::string transition = "black";
    std::vector<CameraKey> camera;
    std::optional<ObjectId> trackObject;
    Vec3 trackOffset{};
    std::vector<Cue> cues;
};
struct Asset {
    std::filesystem::path path;
    std::string author, license;
    std::uintmax_t bytes{};
    std::filesystem::file_time_type modified;
    std::optional<audio::Metadata> audioMetadata;
};
struct GraphicResource {
    std::shared_ptr<const SpriteAtlas> atlas;
    std::vector<std::uint8_t> rgba;
};
struct Profile {
    std::string id, name, sourceJson;
    audio::Binding binding;
    std::filesystem::path root, file;
    Mode mode = Mode::original;
    Detection detection;
    std::map<std::string, Asset, std::less<>> assets;
    std::vector<Sequence> sequences;
    std::string frameDecoder, worldEvidence;
    std::string font = "assets/enhanced2d/font-hd.json", portrait;
    std::map<std::string, GraphicResource, std::less<>> graphics;
    std::string locale = "en";
    float textScale = 1;
};
std::string validateProfileDocument(std::string_view);
std::shared_ptr<const Profile> loadProfile(const std::filesystem::path &root,
                                           const std::filesystem::path &file,
                                           const std::optional<audio::Binding> &expected = {});
std::filesystem::path saveProfileCopy(const std::filesystem::path &root, std::string_view,
                                      std::string_view id);
struct Observation {
    std::uint64_t frame{}, generation{};
    std::optional<std::uint32_t> identity, scene, position, skip, dialogue;
    bool available{}, active{}, verified{};
    bool skipVerified{}, positionVerified{}, dialogueVerified{}, sceneVerified{};
    std::string evidence, diagnostic;
};
Observation observe(const IEmulatorBackend &, const Detection &, std::uint64_t generation);
struct State {
    Observation original;
    const Sequence *sequence{};
    Playback playback = Playback::idle;
    Event event = Event::none;
    double seconds{};
    std::uint64_t epoch{}, eventId{};
    bool approximate{}, active{};
    std::string diagnostic = "Original cinematic presentation";
};
// Pure presentation state. No emulator mutation, scheduling, input or native save-state ownership.
class Controller {
  public:
    void activate(std::shared_ptr<const Profile>, const audio::Binding &);
    void clear();
    void mode(Mode value) { mode_ = value; }
    Mode mode() const { return mode_; }
    void discontinuity();
    void nativeRestore() { discontinuity(); requireAuthoredStart_=true; }
    const State &advance(Observation, unsigned rateNumerator, unsigned rateDenominator, bool paused = false,
                         bool fastForward = false, double wallSeconds = 0);
    const State &state() const { return state_; }
    const Profile *profile() const { return profile_.get(); }
    std::vector<const Cue *> cues() const;

  private:
    std::shared_ptr<const Profile> profile_;
    State state_;
    Mode mode_ = Mode::original;
    std::optional<std::uint64_t> previousFrame_;
    std::optional<std::uint32_t> previousSkip_;
    std::optional<std::uint32_t> suppressedId_;
    std::optional<std::uint32_t> previousPosition_, previousIdentity_;
    bool seenInactive_{}, anchored_{};
    bool requireAuthoredStart_{};
    std::uint64_t startFrame_{}, generation_{}, events_{};
    double startWall_{}, previousWall_{}, authoredSeconds_{};
};
} // namespace mrr::cinematic
