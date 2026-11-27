// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <atomic>
#include <stop_token>
#include <unordered_map>

namespace mrr::reconstruction {
enum class Status { draft, suggested, accepted, validated, verified, unsupported, rejected };
std::string_view statusName(Status);
bool accepted(Status);
struct Evidence {
    analysis::Context context;
    std::uint64_t first{}, last{};
    std::vector<std::string> graphics, memory, reasons, contradictions, dependencies;
    std::string method, rule, author, notes;
    double score{}; // Relative support, never a calibrated probability.
    Status status = Status::suggested;
};
struct Budget {
    unsigned sprites = 512, groups = 512, draws = 256, triangles = 32768, tiles = 16384, modules = 4096, assets = 2048,
             records = 8192;
    unsigned history = 8;
    std::size_t bytes = 32 * 1024 * 1024;
};
struct Signature {
    std::uint64_t exact{}, secondary{}, perceptual{}, paletteIndependent{}, topology{}, bytes{};
    Vec3 dimensions{};
    std::vector<std::uint8_t> witness;
    bool operator==(const Signature &) const = default;
};
Signature imageSignature(const RgbaImage &, const Budget & = {});
Signature geometrySignature(const MeshData &, const Budget & = {});
struct SignatureRecord {
    std::string id, kind, asset;
    Signature signature;
    Evidence evidence;
    unsigned occurrences = 1;
    bool collision{};
};
class SignatureDatabase {
  public:
    explicit SignatureDatabase(Budget budget = {}) : budget_(budget) {}
    const SignatureRecord &insert(SignatureRecord);
    std::vector<const SignatureRecord *> lookup(const Signature &, bool exactOnly = true) const;
    const std::vector<SignatureRecord> &records() const {
        return records_;
    }
    std::string serialize() const;
    static SignatureDatabase parse(std::string_view, const Budget & = {});

  private:
    Budget budget_;
    std::vector<SignatureRecord> records_;
    std::unordered_multimap<std::uint64_t, std::size_t> index_;
};
enum class SpriteSignatureCoverage { unavailable, firstTile, complete };
struct SpriteSample {
    std::string source, graphicsAddress;
    Bounds bounds;
    unsigned palette{}, priority{};
    Signature signature;
    std::optional<ObjectId> verifiedObject;
    CoordinateSpace space = CoordinateSpace::screen;
    SpriteSignatureCoverage signatureCoverage = SpriteSignatureCoverage::unavailable;
};
struct Observation {
    analysis::Context context;
    std::uint64_t frame{};
    std::string scene;
    std::vector<SpriteSample> sprites;
    std::shared_ptr<const Graphics3DFrame> geometry;
    std::vector<TilemapState> maps;
    std::optional<CameraState> camera;
    std::vector<ObjectState> verifiedObjects;
    unsigned transparentSprites{}; // Complete source images with no opaque indices; raw capture is unchanged.
};
Observation observe2D(analysis::Context, const GraphicsFrameState &, const FrameState *decoded = nullptr);
std::size_t observationBytes(const Observation &);
struct SpriteGroup {
    std::string key;
    std::vector<std::string> members;
    Bounds bounds;
    Signature signature;
    Evidence evidence;
    std::optional<ObjectId> verifiedObject;
    bool ambiguous{};
    std::vector<std::string> lineage;
};
struct GroupSettings {
    float gap = 2, motionTolerance = 1;
    unsigned coherentFrames = 3;
    bool paletteAffinity = true;
};
std::vector<SpriteGroup> groupSprites(std::span<const Observation>, const GroupSettings & = {}, const Budget & = {},
                                      std::stop_token = {}, std::atomic<float> *progress = nullptr);
enum class Identity { verified, strong, weak, ambiguous, untracked };
struct VisualTrack {
    analysis::Track track;
    Identity identity = Identity::untracked;
    Evidence evidence;
    Vec3 predicted{};
};
class VisualTracker {
  public:
    void update(const Observation &, std::span<const SpriteGroup>, float radius = 32, unsigned grace = 3);
    const std::vector<VisualTrack> &tracks() const {
        return tracks_;
    }
    void clear() {
        tracker_.clear();
        tracks_.clear();
        velocities_.clear();
        last_.reset();
        context_.reset();
        scene_.clear();
    }

  private:
    analysis::ObjectTracker tracker_;
    std::vector<VisualTrack> tracks_;
    std::map<std::uint64_t, Vec3> velocities_;
    std::optional<std::uint64_t> last_;
    std::optional<analysis::Context> context_;
    std::string scene_;
};
enum class GeometryClass { unknown, staticEnvironment, repeatedProp, movingRigid, character, effect };
struct GeometryCluster {
    std::string key;
    std::vector<std::string> sources;
    std::vector<unsigned> draws;
    Bounds bounds;
    Transform transform;
    Signature signature;
    CoordinateSpace space = CoordinateSpace::world;
    GeometryClass classification = GeometryClass::unknown;
    Evidence evidence;
    bool ambiguous{}, staticObserved{}, movingObserved{};
};
std::vector<GeometryCluster> clusterGeometry(std::span<const Observation>, const Budget & = {}, std::stop_token = {});

enum class AssetKind { sprite, atlas, mesh, animatedMesh, texture, material, environment, particle };
struct AssetMetadata {
    std::string id, file, actor, author, license, source, contentHash;
    AssetKind kind = AssetKind::mesh;
    Vec3 dimensions{1, 1, 1};
    float worldScale = 1;
    std::vector<std::string> animations, materialSlots, tags, modes;
    unsigned directions = 1;
    std::optional<ObjectType> verifiedType;
    Signature signature;
    bool available = true;
    std::optional<Material> material;
};
struct AssetQuery {
    std::optional<AssetKind> kind;
    std::vector<std::string> tags, animations;
    std::string license, mode;
    unsigned directions{};
    std::optional<Vec3> size;
};
class AssetLibrary {
  public:
    explicit AssetLibrary(Budget budget = {}) : budget_(budget) {}
    void add(AssetMetadata, const std::filesystem::path &root = {});
    const std::vector<AssetMetadata> &assets() const {
        return assets_;
    }
    std::vector<const AssetMetadata *> search(const AssetQuery &) const;
    std::string serialize() const;
    static AssetLibrary parse(std::string_view, const std::filesystem::path &root = {}, const Budget & = {});

  private:
    Budget budget_;
    std::vector<AssetMetadata> assets_;
};
struct MatchSource {
    std::string key;
    Signature signature;
    std::vector<std::string> tags, animations;
    std::optional<ObjectType> verifiedType;
    AssetKind desired = AssetKind::mesh;
    unsigned directions{};
    Evidence evidence;
    Vec3 anchorOffset{};
};
struct AssetSuggestion {
    std::string source, asset;
    Evidence evidence;
    std::vector<std::string> missing;
    bool ambiguous{};
};
std::vector<AssetSuggestion> matchAssets(const MatchSource &, const AssetLibrary &, unsigned maximum = 16);
enum class Priority { verifiedUser, verifiedGame, rulePack, suggestion, fallback };
struct Correction {
    std::string key, asset, category, animation, rule, notes, author;
    Status status = Status::draft;
    Priority priority = Priority::suggestion;
    bool locked{};
    float animationRate = 1;
    unsigned directions{};
    std::string fallbackClip;
};
class ReviewLedger {
  public:
    void set(Correction, bool explicitReconsider = false);
    bool restore(std::string_view);
    const Correction *find(std::string_view) const;
    std::string serialize() const;
    static ReviewLedger parse(std::string_view);
    const std::map<std::string, Correction> &entries() const {
        return entries_;
    }

  private:
    std::map<std::string, Correction> entries_;
    std::vector<std::pair<std::string, std::optional<Correction>>> history_;
};
std::vector<SpriteGroup> correctGroups(const Observation &, std::span<const SpriteGroup>, const ReviewLedger &);
struct AnimationSuggestion {
    std::string source, clip;
    Evidence evidence;
};
std::vector<AnimationSuggestion> suggestAnimations(const ObjectState &, const AssetMetadata &, Evidence);
} // namespace mrr::reconstruction
