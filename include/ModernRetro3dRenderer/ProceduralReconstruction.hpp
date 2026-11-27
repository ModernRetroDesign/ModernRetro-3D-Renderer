// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Reconstruction.hpp>

namespace mrr::reconstruction {
enum class TileCategory {
    ground,
    wall,
    platform,
    ceiling,
    background,
    foreground,
    water,
    door,
    ladder,
    hazard,
    decoration,
    unknown,
    slope
};
std::string_view categoryName(TileCategory);
struct TileClassification {
    std::uint32_t tile{};
    unsigned layer{};
    TileCategory category = TileCategory::unknown;
    Evidence evidence;
    bool collisionVerified{};
};
std::vector<TileClassification> classifyTiles(const Observation &, const Budget & = {});
struct EnvironmentRule {
    std::string id, module, edgeModule, cornerModule;
    TileCategory category = TileCategory::unknown;
    std::vector<std::uint32_t> tiles;
    std::optional<unsigned> layer;
    float depth = 1, z{}, thickness = .5F, slopeRise{};
    Vec3 color{.4F, .5F, .6F};
    unsigned uvRepeat = 1;
    bool merge = true, requireCollision{};
    Evidence evidence;
};
struct RulePack {
    unsigned version = 1, seed = 1;
    std::string id = "original-environment", author, license = "MIT", source, structures = "tilemap";
    std::vector<EnvironmentRule> rules;
    bool requireCamera = true;
    float alignmentTolerance = .01F;
    std::string fallback = "original";
};
std::string serializeRulePack(const RulePack &);
RulePack parseRulePack(std::string_view);
// Conservative authored-selector overlaps. Existing first accepted rule order
// remains deterministic; these diagnostics require explicit target-game review.
std::vector<std::string> ruleConflicts(const RulePack&);
struct GeneratedModule {
    std::string key, rule, asset;
    Primitive primitive = Primitive::box;
    Transform transform;
    Material material{{1, 1, 1}};
    TileCategory category = TileCategory::unknown;
    unsigned layer{}, cells{}, edges{}, corners{};
    std::array<unsigned, 2> repeat{1, 1};
    Evidence evidence;
};
struct ReconstructedScene {
    std::uint64_t frame{};
    std::string scene;
    std::vector<GeneratedModule> modules;
    std::vector<std::string> issues;
    unsigned unknown{}, reused{}, rebuilt{};
    double milliseconds{};
};
class SceneReconstructor {
  public:
    explicit SceneReconstructor(Budget budget = {}) : budget_(budget) {}
    const ReconstructedScene &update(const Observation &, const RulePack &, std::stop_token = {});
    void clear() {
        cache_.clear();
        result_ = {};
        diagnosedPack_.clear();conflicts_.clear();
    }
    const ReconstructedScene &result() const {
        return result_;
    }

  private:
    std::string diagnosedPack_;
    std::vector<std::string> conflicts_;
    struct CachedLayer {
        TilemapState map;
        std::string scene, pack;
        std::vector<GeneratedModule> modules;
        unsigned unknown{};
    };
    Budget budget_;
    std::vector<std::optional<CachedLayer>> cache_;
    ReconstructedScene result_;
};
MeshData slopeModule();
std::string validateProfileSpec(std::string_view);
// Extend an existing normal visual profile with accepted instance/material
// mappings and a confined rule-pack reference. The normal loader validates it.
struct GeneratedProfile {
    std::string json;
    std::vector<std::string> unresolved;
};
GeneratedProfile generateProfile(std::string_view baseVisual, std::string id, std::span<const MatchSource>,
                                 const AssetLibrary &, const ReviewLedger &, std::string rulePackReference = {});
} // namespace mrr::reconstruction
