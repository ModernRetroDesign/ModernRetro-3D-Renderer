#pragma once
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/GameStateDecoder.hpp>
#include <ModernRetro3dRenderer/ProjectionModel.hpp>
#include <deque>
#include <set>

namespace mrr::analysis {
inline constexpr std::string_view declarativeDecoderId = "mrr-declarative";
struct Mapping {
    Location location;
    Encoding encoding;
    std::vector<PointerStep> pointers;
    std::optional<Value> constant;
    bool indexed = true;
    Review review = Review::candidate;
    std::string evidence;
    unsigned frameDelay{}; // Presentation association only; copied memory observations, never native timing.
};
enum class ConditionOp { equal, notEqual, less, lessEqual, greater, greaterEqual };
struct Condition {
    std::string field;
    ConditionOp op = ConditionOp::equal;
    Value value = std::uint64_t{};
};
struct AnimationRule {
    std::vector<Condition> when;
    std::string clip = "idle";
    ActorAction action = ActorAction::idle;
    float rate = 1;
    unsigned directions = 8;
    bool loop = true, oneShot{};
};
struct ObjectRule {
    std::string name = "object";
    ObjectType type = ObjectType::other;
    ActorKind actor = ActorKind::patrol;
    ObjectId id = 1;
    unsigned count = 1, stride{};
    std::map<std::string, Mapping, std::less<>> fields;
    std::vector<Condition> conditions;
    std::vector<AnimationRule> animations;
    std::string fallbackAnimation = "idle", spriteAtlas;
    std::optional<ObjectId> graphicsSource;
    Review review = Review::candidate;
    std::string evidence;
};
struct CameraRule {
    std::map<std::string, Mapping, std::less<>> fields;
    Projection projection = Projection::orthographic;
    bool existing = false;
};
struct DecoderProgram {
    unsigned version = 1, readBudget = 4096;
    std::string scene = "analyzed-game";
    bool complete{}, existingGeometry{}, volume{};
    std::vector<ObjectRule> objects;
    CameraRule camera;
    std::optional<ProjectionModelRule> projectionModel;
    // Optional reviewed scalar selectors. Scene codes namespace scene IDs;
    // event codes 1..10 map to GameplayEventType + 1 (0 means no event).
    std::map<std::string,Mapping,std::less<>> globals;
};
Mapping constant(double);
Mapping mapping(const Candidate &);
std::string serializeProgram(const DecoderProgram &);
DecoderProgram parseProgram(std::string_view);
void validateProgram(std::string_view);
class DeclarativeDecoder final : public IGameStateDecoder {
  public:
    DeclarativeDecoder(const ICartridgeBackend &, Context, const DecoderMemory &);
    std::optional<FrameState> decode() const override;
    std::string_view id() const noexcept override {
        return declarativeDecoderId;
    }
    DecodeStatus status() const noexcept override {
        return status_;
    }
    std::string_view diagnostic() const noexcept override {
        return diagnostic_;
    }
    void reset() noexcept override;
    void graphics(std::shared_ptr<const Graphics3DFrame> value) {
        graphics_ = std::move(value);
        frame_.reset();
        cached_.reset();
    }
    double evaluationMilliseconds() const {
        return milliseconds_;
    }
    const DecoderProgram &program() const {
        return program_;
    }
    std::span<const std::uint64_t> memorySourceFrames() const { return memorySourceFrames_; }
    bool observedIdentity(ObjectId id) const { return observedIdentities_.contains(id); }

  private:
    const ICartridgeBackend &backend_;
    Context context_;
    DecoderProgram program_;
    std::shared_ptr<const Graphics3DFrame> graphics_;
    mutable DecodeStatus status_ = DecodeStatus::waiting;
    mutable std::string diagnostic_;
    mutable double milliseconds_{};
    struct AnimationClock {
        std::string clip;
        std::uint64_t start{};
    };
    mutable std::map<ObjectId, AnimationClock> animationClocks_;
    mutable std::optional<std::uint64_t> frame_;
    mutable std::optional<FrameState> cached_;
    unsigned maximumFrameDelay_{};
    mutable std::deque<Snapshot> memoryHistory_;
    mutable std::size_t memoryHistoryBytes_{};
    mutable std::vector<std::uint64_t> memorySourceFrames_;
    mutable std::set<ObjectId> observedIdentities_;
    mutable std::optional<std::uint64_t> lastEventCode_;
    mutable std::string lastScene_;
};
struct AuthoringBundle {
    std::string gameJson, visualJson, gameId;
};
AuthoringBundle authorProfile(const DecoderProgram &, const Context &, std::string id, std::string name,
                              std::string replacement = "sprite", unsigned nativeWidth = 320,
                              unsigned nativeHeight = 240,std::string_view draftRegionDescriptor={});
struct AssetAssignment {
    ObjectId object = 1;
    std::string kind = "sprite", file, actor = "arenaPlayer";
    float scale = 1;
    Vec3 offset;
    Vec3 rotation; // Presentation radians; never native object transforms.
};
AuthoringBundle assignAssets(AuthoringBundle, std::span<const AssetAssignment>);
// Validates a bounded staging copy with the existing ProfileManager, then
// publishes the two JSON files; failed validation leaves existing files intact.
void exportProfile(const std::filesystem::path &profileRoot, const AuthoringBundle &);
} // namespace mrr::analysis
