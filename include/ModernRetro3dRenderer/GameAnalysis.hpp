#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>
#include <deque>
#include <functional>
#include <set>

namespace mrr::analysis {
enum class Review { observed, candidate, inferred, userVerified, automaticallyValidated, rejected, unsupported };
std::string_view reviewName(Review);
enum class ByteOrder { little, big };
enum class ValueKind { unsignedInteger, signedInteger, floating, fixed, bitfield, boolean, bytes };
struct Encoding {
    ValueKind kind = ValueKind::unsignedInteger;
    unsigned width = 1, fractionalBits{}, shift{};
    ByteOrder order = ByteOrder::little;
    bool signedStorage{};
    std::uint64_t mask = ~std::uint64_t{};
    double scale = 1, bias = 0;
    bool operator==(const Encoding &) const = default;
};
using Value = std::variant<std::uint64_t, std::int64_t, double, std::vector<std::byte>>;
void validate(const Encoding &);
std::optional<Value> interpret(std::span<const std::byte>, const Encoding &);
Value parseValue(std::string_view, const Encoding &);
std::string valueText(const Value &);
std::optional<double> number(const Value &);
int compare(const Value &, const Value &, double tolerance = 0);

struct Context {
    std::string backend, console, romHash, revision, configuration;
    bool operator==(const Context &) const = default;
};
struct RegionIdentity {
    std::string id;
    std::uint64_t base{}, extent{}, bankSize{};
    unsigned bank{};
    MemoryView view = MemoryView::physical;
    MemoryAddressSpace addressSpace = MemoryAddressSpace::unspecified;
    bool operator==(const RegionIdentity &) const = default;
};
struct Selection {
    std::string region;
    std::uint64_t offset{}, size{};
    std::optional<unsigned> bank;
};
struct RegionImage {
    RegionIdentity identity;
    std::uint64_t offset{};
    std::vector<std::byte> bytes;
    std::optional<std::uint64_t> referenceDigest;
    std::uint64_t declaredSize{};
};
struct Snapshot {
    Context context;
    std::uint64_t frame{}, videoDigest{};
    std::vector<RegionImage> regions;
    std::span<const std::byte> view(std::string_view region, std::uint64_t offset, std::size_t size,
                                    std::optional<unsigned> bank = {}) const;
    std::size_t byteSize() const;
};
struct Limits {
    std::size_t snapshotBytes = 16 * 1024 * 1024, historyBytes = 64 * 1024 * 1024, candidates = 1'048'576;
    unsigned history = 16, pointerDepth = 8, objects = 256, reads = 4096, resultRows = 4096;
};
Snapshot capture(const IEmulatorBackend &, Context, std::span<const Selection>, const Limits & = {});
std::uint64_t contentDigest(std::span<const std::byte>);

enum class Predicate {
    any,
    equal,
    notEqual,
    changed,
    unchanged,
    increased,
    decreased,
    increasedBy,
    decreasedBy,
    range,
    baselineEqual,
    baselineDifferent
};
struct Query {
    Predicate predicate = Predicate::any;
    Value value = std::uint64_t{}, upper = std::uint64_t{};
    double tolerance{};
};
struct SearchSpec {
    std::string region;
    std::uint64_t offset{}, size{};
    unsigned alignment = 1;
    Encoding encoding;
    std::optional<unsigned> bank;
};
struct Sample {
    std::uint64_t frame{};
    Value value;
};
struct Candidate {
    Context context;
    RegionIdentity region;
    std::uint64_t offset{};
    Encoding encoding;
    Review review = Review::candidate;
    double score{};
    std::string meaning, notes;
    std::vector<std::string> evidence, contradictions;
    std::vector<Sample> history;
};
class MemorySearch {
  public:
    explicit MemorySearch(Limits limits = {}) : limits_(limits) {}
    void begin(std::shared_ptr<const Snapshot>, SearchSpec, Query = {});
    void refine(std::shared_ptr<const Snapshot>, Query);
    bool advance(unsigned operations = 4096); // Bounded work; true when complete.
    void cancel();
    bool running() const {
        return running_;
    }
    bool truncated() const {
        return truncated_;
    }
    double progress() const;
    std::size_t count() const {
        return offsets_.size();
    }
    std::span<const std::uint64_t> offsets() const {
        return offsets_;
    }
    Candidate candidate(std::size_t) const;
    const SearchSpec &spec() const {
        return spec_;
    }
    double milliseconds() const {
        return milliseconds_;
    }

  private:
    Limits limits_;
    SearchSpec spec_;
    Query query_;
    std::shared_ptr<const Snapshot> baseline_, previous_, incoming_;
    std::deque<std::shared_ptr<const Snapshot>> history_;
    std::vector<std::uint64_t> offsets_, work_;
    std::uint64_t cursor_{}, end_{};
    std::size_t index_{};
    bool running_{}, initial_{}, truncated_{};
    double milliseconds_{};
};
enum class Action {
    still,
    left,
    right,
    forward,
    backward,
    jump,
    fall,
    land,
    wall,
    turn,
    camera,
    damage,
    heal,
    attack,
    fire,
    spawn,
    disappear,
    level,
    menu,
    pause,
    custom
};
std::string_view actionName(Action);
struct GraphicsReference {
    enum class Kind { sprite, tile, geometry, texture, transform } kind = Kind::sprite;
    std::string identity, source;
    std::optional<std::uint64_t> semanticId;
    Vec3 position{};
    CoordinateSpace space = CoordinateSpace::screen;
    std::uint64_t shapeSignature{}, appearanceSignature{};
    unsigned command{}, layer{};
};
std::vector<GraphicsReference> references(const GraphicsFrameState &);
std::vector<GraphicsReference> references(const Graphics3DFrame &, float quantization = .001F);
struct Observation {
    std::shared_ptr<const Snapshot> snapshot;
    InputState input;
    Action action = Action::custom;
    std::string label;
    std::vector<GraphicsReference> graphics;
    std::optional<FrameState> decoded;
};
class Experiment {
  public:
    explicit Experiment(Limits limits = {}) : limits_(limits) {}
    void append(Observation);
    void clear() {
        observations_.clear();
        bytes_ = 0;
    }
    const std::deque<Observation> &observations() const {
        return observations_;
    }
    std::size_t bytes() const {
        return bytes_;
    }
    std::uint64_t evictions() const {
        return evictions_;
    }

  private:
    Limits limits_;
    std::deque<Observation> observations_;
    std::size_t bytes_{};
    std::uint64_t evictions_{};
};
struct RankWeights {
    double direction = 3, still = 2, reverse = 2, smoothness = 1, repetition = 1, graphics = 2;
};
enum class Meaning { horizontal, vertical, depth, camera, health, state };
std::vector<Candidate> rank(const MemorySearch &, const Experiment &, Meaning, const RankWeights & = {},
                            unsigned maximum = 4096);
void review(Candidate &, Review, std::string notes);
struct AlignmentSample {
    std::shared_ptr<const Snapshot> snapshot;
    Value expected;
    std::string reference;
};
struct AlignmentResult {
    bool passed{};
    unsigned compared{};
    double maximumError{};
    std::string reason;
};
// Validates numeric alignment against independent, frame-matched references.
// This establishes the stated relationship, not causal or semantic identity.
AlignmentResult validateAlignment(Candidate &, std::span<const AlignmentSample>, double tolerance = 0,
                                  unsigned minimum = 3);

struct PointerStep {
    Encoding encoding{ValueKind::unsignedInteger, 4};
    std::uint64_t addressMask = ~std::uint64_t{}, targetBase{};
    std::int64_t displacement{};
    std::string targetRegion;
    std::optional<unsigned> bank;
};
struct Location {
    std::string region;
    std::uint64_t offset{};
    std::optional<unsigned> bank;
    bool operator==(const Location &) const = default;
};
struct PointerResult {
    std::optional<Location> location;
    std::vector<Location> path;
    std::string reason;
};
PointerResult follow(const Snapshot &, Location, std::span<const PointerStep>, unsigned maximumDepth = 8);
std::vector<Location> pointerCandidates(const Snapshot &, const SearchSpec &, const Location &target,
                                        const PointerStep &, unsigned maximum = 1024);
struct Field {
    std::string name;
    std::uint64_t offset{};
    Encoding encoding;
};
struct ArrayLayout {
    Location base;
    unsigned count{}, stride{};
    std::vector<Field> fields;
    std::string identityField, activeField;
    double activeEquals = 1;
    bool invertActive{};
    Review review = Review::candidate;
};
struct StructureCandidate {
    ArrayLayout layout;
    double score{};
    std::vector<std::string> evidence;
};
std::vector<StructureCandidate> discoverStrides(const Snapshot &, std::string_view region,
                                                std::span<const std::uint64_t> correlatedOffsets,
                                                unsigned minStride = 2, unsigned maxStride = 256,
                                                unsigned maxCount = 256);
struct ObjectObservation {
    std::optional<std::uint64_t> verifiedId;
    std::string source, appearance, classification;
    Vec3 position{};
    CoordinateSpace space = CoordinateSpace::world;
    Review review = Review::observed;
    bool active = true;
};
std::vector<ObjectObservation> inspectArray(const Snapshot &, const ArrayLayout &, const Limits & = {});
struct Track {
    std::uint64_t id{}, first{}, last{};
    ObjectObservation object;
    unsigned missed{};
    bool ambiguous{}, removed{};
    std::vector<std::uint64_t> alternatives;
    Vec3 velocity{};
};
class ObjectTracker {
  public:
    void update(std::uint64_t frame, std::span<const ObjectObservation>, float maximumDistance = 3, unsigned grace = 3, bool predictMotion = false);
    const std::vector<Track> &tracks() const {
        return tracks_;
    }
    void clear() {
        tracks_.clear();
        next_ = 1;
        frame_.reset();
    }

  private:
    std::vector<Track> tracks_;
    std::uint64_t next_ = 1;
    std::optional<std::uint64_t> frame_;
};
struct Association {
    std::uint64_t track{};
    std::vector<std::string> graphics;
    Review review = Review::inferred;
    double error{}, score{};
    bool ambiguous{};
    std::string evidence;
};
std::vector<Association> associate(std::span<const Track>, std::span<const GraphicsReference>, CoordinateSpace,
                                   float tolerance = 1);
std::vector<GraphicsReference> groupSprites(std::span<const GraphicsReference>,
                                            std::span<const std::string> identifiers, float maximumSeparation,
                                            std::string groupId);
struct AnimationTransition {
    std::uint64_t frame{};
    std::string state, graphics, action;
};
struct AnimationPattern {
    std::vector<AnimationTransition> transitions;
    std::optional<unsigned> period;
    bool oneShot{};
    Review review = Review::candidate;
};
AnimationPattern analyzeAnimation(std::span<const AnimationTransition>);
} // namespace mrr::analysis
