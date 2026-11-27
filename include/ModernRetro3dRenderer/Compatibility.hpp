// SPDX-License-Identifier: MIT
#pragma once
#include <stdexcept>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <functional>
#include <map>
#include <stop_token>

namespace mrr::compatibility {
class IntegrationLoadLimitation:public std::runtime_error {public:using std::runtime_error::runtime_error;};
enum class Status { notTested, unsupported, partial, experimental, verified, regression, blocked };
enum class Outcome { running, passed, failed, skipped, blocked, cancelled, diverged };
enum class Severity { information, suspicious, invalid, blocking };
inline constexpr std::string_view upstreamEmulatorLimitation = "UPSTREAM_EMULATOR_LIMITATION";
std::string_view name(Status);
std::string_view name(Outcome);
std::string_view name(Severity);
struct Limits {
    unsigned frames = 4096, checkpoints = 256, objects = 512, issues = 1024, games = 4096, runs = 128;
    std::size_t recordingBytes = 64 * 1024 * 1024, imageBytes = 16 * 1024 * 1024, fileBytes = 16 * 1024 * 1024;
};
struct Metric {
    std::string name, unit, reference, unavailable;
    std::optional<double> value;
};
struct Issue {
    std::string code, subsystem, summary, source, rule, asset, expected, observed;
    Severity severity = Severity::suspicious;
    std::uint64_t frame{};
    std::vector<std::string> evidence, alternatives;
    bool hypothesis = true;
};
struct BackendIdentity {
    std::string id, version, commit, binaryDigest;
};
struct Environment {
    std::string build, git, os, cpu, gpu, driver, renderer, configuration;
    bool validation{}, hardwareRendering{};
};
struct Stage {
    Status status = Status::notTested;
    std::vector<std::string> scenarios, evidence, limitations;
};
struct Game {
    std::string id, system, title, region, revision, sha256, format, license, firmware, gameProfile;
    BackendIdentity backend;
    std::vector<std::string> visuals, techniques, rationale;
    std::array<Stage, 6> stages;
    bool redistributable{};
};
struct System {
    std::string id, backend;
    std::map<std::string, Status> capabilities;
    std::vector<std::string> evidence;
};
class Database {
  public:
    void upsert(Game);
    void setSystem(System);
    const Game *find(std::string_view system, std::string_view sha256, std::string_view backend) const;
    const Game *find(std::string_view system, std::string_view sha256, const BackendIdentity &) const;
    const std::vector<Game> &games() const {
        return games_;
    }
    const std::vector<System> &systems() const {
        return systems_;
    }
    std::string serialize() const;
    static Database parse(std::string_view, const Limits & = {});

  private:
    std::vector<Game> games_;
    std::vector<System> systems_;
};
struct InputSegment {
    unsigned frames = 1;
    InputState input;
    std::string label;
};
struct MemoryRule {
    std::string id;
    analysis::Location location;
    analysis::Encoding encoding;
    std::vector<analysis::PointerStep> pointers;
    std::optional<double> minimum, maximum, maximumDelta;
    std::vector<double> enumeration;
    std::optional<std::uint64_t> signature;
    unsigned signatureBytes{};
    bool strict{};
};
struct ReferenceObject {
    ObjectId id{};
    std::optional<ObjectType> type;
    std::optional<Vec3> position, rotation, scale;
    std::optional<bool> visible;
    std::optional<Bounds> bounds;
    std::string animation;
    std::optional<unsigned> direction, animationFrame;
    std::optional<double> animationSeconds;
};
struct Binding {
    std::optional<ObjectId> object;
    std::optional<ObjectType> type;
    std::string kind, asset, rule, clip;
    Vec3 offset{};
    float scale = 1;
    bool feet{}, suppressOriginal = true, required = true;
    std::string actor;
};
struct Tolerances {
    double position = .02, rotation = .02, scale = .02, camera = .02, animationSeconds = .025;
    double normalizedPosition = .01, imageMean = 0, maxMovement = 1000;
};
struct Checkpoint {
    unsigned frame{};
    std::vector<ReferenceObject> objects;
    std::optional<CameraState> camera;
    std::optional<unsigned> primitives, minimumMeshes;
    std::optional<std::uint64_t> videoDigest;
    std::string referenceImage;
    bool comparePresentation = true;
    // Explicit independent decoder references, separate from rendered objects.
    // IDs may be authored aliases; this comparison does not verify native ownership.
    std::vector<ReferenceObject> decodedObjects;
    std::string scene;
};
struct PerformanceThreshold {
    std::string stage;
    double relative = .25, absoluteMs = .2;
    unsigned minimumSamples = 16;
    std::string unit = "ms";
    double absoluteBytes{};
};
struct Manifest {
    std::string id, title, system, sha256, format, backend, backendVersion, backendCommit, backendBinaryDigest;
    std::string gameProfile, visualProfile, gameRevision, visualRevision;
    std::string content, initial = "cold-load", configuration = "default", mode = "replacement", notes;
    unsigned warmup{}, repeat = 1, width = 320, height = 240;
    // The full cold-load prefix is always executed and recorded. Equality is
    // established only for this explicit range; excluding boot requires a reason.
    unsigned comparisonStart = 1;
    std::string comparisonReason;
    std::vector<InputSegment> inputs;
    std::vector<unsigned> checkpoints;
    std::vector<Checkpoint> references;
    std::vector<analysis::Selection> memory;
    std::vector<MemoryRule> memoryRules;
    std::vector<Binding> bindings;
    std::vector<PerformanceThreshold> performance;
    Tolerances tolerances;
    Vec3 cameraOffset{};
    std::optional<Projection> cameraProjection;
    std::optional<float> cameraFov, cameraHeight;
    std::array<bool, 6> required{true, false, false, false, false, false};
    bool compareVideo = true, compareMemory = true, compareGraphics = true, requireDeterminism = true;
    bool allowSourceFallback{}, captureImages{}, extraction = true;
    std::string serialize() const;
    static Manifest parse(std::string_view, const Limits & = {});
    unsigned frameCount() const;
    InputState inputAt(unsigned) const;
};
struct PresentedObject {
    std::optional<ObjectId> source;
    std::uint64_t track{};
    std::string kind, asset, rule, clip;
    std::vector<std::string> competing;
    Transform transform;
    Vec2 size{};
    std::optional<Bounds> bounds;
    std::optional<ObjectType> classification;
    unsigned direction{}, directions = 1, animationFrame{}, nativeParts{};
    std::optional<double> animationSeconds;
    bool visible = true, ambiguous{}, world = true;
    std::string actor;
    std::optional<double> animationDuration;
    std::optional<bool> animationLoop;
    unsigned animationTerminalFrame{};
    float directionHysteresis{};
};
struct Frame {
    unsigned step{};
    std::uint64_t backendFrame{}, videoFrame{};
    std::shared_ptr<const analysis::Snapshot> snapshot;
    std::vector<analysis::GraphicsReference> graphics;
    std::optional<FrameState> decoded;
    std::optional<CameraState> camera;
    std::vector<PresentedObject> presented;
    unsigned sourcePrimitives{}, unsupportedPrimitives{}, invalidPrimitives{}, worldMeshes{}, originalMeshes{};
    bool emulated{}, extracted{}, scene{}, rendered{}, fallback{}, extractionPartial{};
    bool videoAvailable{};
    std::string graphicsReason, memoryUnavailable;
    std::optional<RgbaImage> original, reconstructed, referenceImage;
    std::map<std::string, double> timings;
    std::vector<Metric> measurements;
    std::uint64_t accountedBytes{}, gpuBytes{};
};
struct Evaluation {
    std::vector<Metric> metrics;
    std::vector<Issue> issues;
};
Evaluation evaluateFrame(const Manifest &, const Frame &, const Frame *previous = nullptr);
Evaluation compareObjects(std::span<const ReferenceObject>, std::span<const PresentedObject>, const Tolerances & = {});
Evaluation validateMemory(const analysis::Snapshot &, std::span<const MemoryRule>,
                          const analysis::Snapshot *previous = nullptr);
struct ImageComparison {
    std::optional<double> meanAbsolute, maximum, changedFraction;
    std::string unavailable;
    RgbaImage overlay, difference, sideBySide;
};
ImageComparison compareImages(const RgbaImage &, const RgbaImage &, const Limits & = {});
class TrackingValidator {
  public:
    Evaluation update(std::uint64_t, std::span<const PresentedObject>);
    void clear() {
        identities_.clear();
        last_.reset();
    }

  private:
    struct Identity {
        std::uint64_t track{}, first{}, last{};
        bool visible{};
    };
    std::map<ObjectId, Identity> identities_;
    std::optional<std::uint64_t> last_;
};
struct Distribution {
    std::optional<double> median, p95, p99;
    unsigned samples{};
};
Distribution distribution(std::span<const double>);
struct CheckpointResult {
    unsigned step{};
    std::uint64_t frame{};
    std::vector<Metric> metrics;
    std::vector<Issue> issues;
    std::vector<PresentedObject> objects;
    std::optional<CameraState> camera;
    std::uint64_t videoDigest{}, memoryDigest{}, graphicsDigest{};
};
struct Report {
    std::string id, scenario, date, system, sha256, gameProfile, visualProfile, gameRevision, visualRevision, initial,
        configuration;
    BackendIdentity backend;
    Environment environment;
    Outcome outcome = Outcome::running;
    unsigned executed{}, planned{}, repetition{}, compared{};
    std::optional<unsigned> firstDivergence;
    std::array<Stage, 6> stages;
    std::vector<CheckpointResult> checkpoints;
    std::vector<Issue> issues;
    std::map<std::string, Distribution> timings;
    std::map<std::string, Distribution> memoryBytes;
    std::vector<std::string> limitations, artifacts;
    std::string manifest;
    std::string serialize(bool includeObservations = false) const;
    static Report parse(std::string_view, const Limits & = {});
    std::string markdown() const;
};
struct HostInfo {
    analysis::Context context;
    BackendIdentity backend;
    Environment environment;
    std::string gameProfile, visualProfile, gameRevision, visualRevision;
    std::vector<std::string> limitations;
};
class IScenarioHost {
  public:
    virtual ~IScenarioHost() = default;
    virtual HostInfo open(const Manifest &, const std::filesystem::path &content) = 0;
    virtual Frame advance(InputState, bool images) = 0;
    // Optional committed adapter counter, including an advance whose capture failed.
    virtual std::optional<std::uint64_t> observedFrame() const noexcept {
        return {};
    }
};
struct RunOptions {
    std::filesystem::path content;
    std::optional<unsigned> repeat;
};
class Runner {
  public:
    explicit Runner(Limits limits = {}) : limits_(limits) {}
    void start(Manifest, IScenarioHost &, RunOptions = {});
    bool advance(unsigned frames = 1);
    void cancel();
    bool running() const {
        return running_;
    }
    const Report &report() const {
        return report_;
    }
    const analysis::Recording &recording() const {
        return recording_;
    }
    const std::optional<Frame> &latest() const {
        return latest_;
    }
    const std::optional<Frame> &checkpointFrame() const {
        return checkpoint_;
    }
    const Manifest &manifest() const {
        return manifest_;
    }

  private:
    Limits limits_;
    Manifest manifest_;
    IScenarioHost *host_{};
    RunOptions options_;
    HostInfo info_;
    Report report_;
    analysis::Recording recording_, baseline_;
    std::optional<Frame> latest_, checkpoint_;
    TrackingValidator tracking_;
    std::map<std::string, std::vector<double>> timings_;
    std::map<std::string, std::vector<double>> memorySamples_;
    unsigned step_{}, repetition_{};
    bool running_{};
    void open();
    void finish(Outcome);
};
struct Differential {
    Outcome outcome = Outcome::passed;
    std::optional<unsigned> firstDivergence;
    std::vector<Issue> issues;
};
Differential compareReports(const Report &, const Report &, std::span<const PerformanceThreshold> = {},
                            bool allowProfileChange = false);
void updateCompatibility(Game &, const Report &);
void updateCompatibility(Database &, const Report &);
struct ExportPolicy {
    bool includeObservations{}, includeImages{}, includeMemory{}, confirmedLocalData{}, publicFixture{};
};
bool knownPublicContent(std::string_view sha256);
std::vector<std::string> exportPreview(const Report &, const analysis::Recording &, const ExportPolicy &);
void exportRun(const std::filesystem::path &root, const Report &, const analysis::Recording &, const Frame *,
               const ExportPolicy & = {});
Manifest reproduction(const Manifest &, const Report &);
std::filesystem::path confinedFile(const std::filesystem::path &root, const std::filesystem::path &relative);
} // namespace mrr::compatibility
