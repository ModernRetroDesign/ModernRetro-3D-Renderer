// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Camera.hpp>
#include <ModernRetro3dRenderer/Scene.hpp>
#include <functional>
#include <map>
#include <set>
namespace mrr::character {
struct Quaternion { float x{}, y{}, z{}, w{1}; };
struct LocalPose { Vec3 translation{}; Quaternion rotation{}; Vec3 scale{1,1,1}; };
struct JointNode { std::string name; int parent = -1; LocalPose rest; };
enum class ChannelPath { translation, rotation, scale };
struct Channel {
    unsigned node{}; ChannelPath path{}; bool step{};
    std::vector<float> times;
    std::vector<std::array<float,4>> values;
};
struct Clip { std::string name; double duration{}; bool loop = true; std::vector<Channel> channels; };
struct SkinnedPrimitive { MeshData mesh; Material material{{1,1,1}}; unsigned node{}; };
struct SkeletalModel {
    std::vector<JointNode> nodes;
    std::vector<unsigned> joints;
    std::vector<Matrix> inverseBind;
    unsigned root{};
    std::vector<SkinnedPrimitive> primitives;
    std::vector<Clip> clips;
    std::vector<std::string> diagnostics;
};
using Pose = std::vector<LocalPose>;
struct RootPolicy { float maximumTranslation{}; bool rotation = true; };
Quaternion slerp(Quaternion, Quaternion, float);
Matrix matrix(const LocalPose &);
Matrix inverse(const Matrix &);
Vec3 transformPoint(const Matrix &, Vec3);
Pose restPose(const SkeletalModel &);
Pose sample(const SkeletalModel &, const Clip &, double seconds, bool loop);
Pose blend(const Pose &, const Pose &, float);
Vec3 constrainRoot(const SkeletalModel &, Pose &, RootPolicy = {});
std::vector<Matrix> globals(const SkeletalModel &, const Pose &);
std::vector<Matrix> skinPalette(const SkeletalModel &, const Pose &);
std::vector<Matrix> skinPaletteFromGlobals(const SkeletalModel &,std::span<const Matrix>);
MeshData skinCpu(const MeshData &, const std::vector<Matrix> &);
void validate(const SkeletalModel &);
SkeletalModel readSkeletalGltf(std::string_view,
    const std::function<std::string(std::string_view)> &loadBuffer);
struct PlaybackRequest {
    std::string clip;
    double rate = 1, offset{}, fade = .15;
    bool loop = true; int priority{};
    std::optional<double> observedSeconds;
    std::uint64_t revision{};
};
struct PlaybackDiagnostics {
    std::string current, previous, reason;
    double seconds{}, phase{}, blendWeight = 1, rate = 1;
    bool completed{}, completionEvent{}, looping{}, observedPhase{};
    Vec3 removedRoot{};
};
// Consumes snapshot clocks only; no emulator access.
class Controller {
  public:
    Pose update(const SkeletalModel &, const PlaybackRequest &, std::uint64_t frame,
                double simulationSeconds, RootPolicy = {});
    void reset();
    const PlaybackDiagnostics &diagnostics() const { return diagnostics_; }
  private:
    std::optional<std::uint64_t> frame_;
    double lastClock_{}, elapsed_{}, fadeElapsed_{};
    PlaybackRequest request_;
    Pose pose_, from_;
    PlaybackDiagnostics diagnostics_;
};
struct JointMap {
    std::string source, target;
    Quaternion orientation{};
    float translationScale = 1;
    bool required = true;
};
struct RetargetProfile {
    std::vector<JointMap> joints;
    std::map<std::string,std::string> aliases;
    bool scaleByBoneLength = true;
};
std::vector<std::string> validateRetarget(const SkeletalModel &, const SkeletalModel &, const RetargetProfile &);
Pose retarget(const SkeletalModel &, const Pose &, const SkeletalModel &, const RetargetProfile &);
std::optional<unsigned> nodeIndex(const SkeletalModel &, std::string_view);
struct Attachment { std::string joint; LocalPose offset; std::set<std::string> states; };
struct VisualAttachment {
    std::string asset;
    Attachment anchor;
    std::optional<std::string> event;
    double duration = .2;
};
struct Settings {
    std::string rig, fallback = "idle", retargetSource;
    RootPolicy root;
    std::map<std::string,PlaybackRequest> states;
    RetargetProfile retarget;
    std::vector<VisualAttachment> attachments;
    bool reviewedInference{};
};
Settings parseSettings(std::string_view);
std::optional<Matrix> attachmentTransform(const SkeletalModel &, const Pose &, const Attachment &, std::string_view state);
std::optional<Matrix> attachmentFromGlobals(const SkeletalModel &,std::span<const Matrix>,const Attachment &,std::string_view state);
class EventLedger {
  public:
    bool consume(std::uint64_t frame, std::uint64_t event);
    void reset();
  private:
    std::uint64_t frame_{};
    std::map<std::uint64_t,std::uint64_t> seen_;
};
} // namespace mrr::character
