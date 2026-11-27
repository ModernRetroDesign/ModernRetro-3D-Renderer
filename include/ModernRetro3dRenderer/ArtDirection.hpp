// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ArtTexture.hpp>
#include <ModernRetro3dRenderer/Environment.hpp>

namespace mrr::art {
enum class Category {
    character,
    enemy,
    weapon,
    prop,
    architecture,
    ground,
    water,
    vegetation,
    sky,
    particle,
    ui,
    text,
    cinematic,
    unknown
};
std::string_view categoryName(Category);
struct Classification {
    Category category = Category::unknown;
    environment::Confidence confidence = environment::Confidence::unknown;
    std::string source, game, rule;
    bool verified{};
};
using Grade = ColorGrade;
struct Style {
    std::string id = "original";
    Grade grade;
    std::optional<Grade> videoGrade;
    SpriteFilter filter = SpriteFilter::nearest;
    bool pixelGrid{}, applyMaterials{}, applyFilter{}, gradeEnabled{}, styleUi{};
    unsigned pixelWidth = 320, pixelHeight = 240;
    float roughness = .75F, metallic{}, normalStrength = 1, emissionLimit = 8;
    bool outlines{};
    unsigned paletteLimit{};
    std::vector<Color> palette;
    TextureOptions texture;
    MapOptions maps;
};
struct Patch {
    std::optional<Grade> grade;
    std::optional<Grade> videoGrade;
    std::optional<SpriteFilter> filter;
    std::optional<bool> pixelGrid, applyMaterials, applyFilter, styleUi, outlines;
    std::optional<unsigned> pixelWidth, pixelHeight, paletteLimit;
    std::optional<float> roughness, metallic, normalStrength, emissionLimit;
    std::optional<std::vector<Color>> palette;
    std::optional<TextureOptions> texture;
    std::optional<MapOptions> maps;
};
struct AssetPolicy {
    Classification classification;
    Patch override;
    bool excluded{}, processAuthored{};
    float logicalPixels = 1, expectedTexelsPerUnit{};
    std::set<std::string> exceptions;
    std::string exceptionReason;
    std::string provenanceJson; // Bounded structured processing/rights history retained in the same profile.
};
struct ScenePolicy {
    std::string id, scene, environmentState, evidence;
    bool cinematicOnly{};
    int priority{};
    unsigned confirmationFrames = 2;
    double transitionSeconds = .25;
    std::vector<environment::Condition> conditions;
    std::optional<environment::Region> region;
    Patch override;
};
struct Profile {
    unsigned version = 1;
    std::string preset = "original";
    Patch game;
    std::vector<ScenePolicy> scenes;
    std::map<std::string, AssetPolicy, std::less<>> assets;
};
Style preset(std::string_view);
const std::array<std::string_view, 7> &presetNames();
Style applyPatch(Style, const Patch &);
std::shared_ptr<const Profile> parseProfile(std::string_view);
std::string profileJson(const Profile &);
struct Context {
    environment::Context source;
    std::string environmentState;
    bool cinematic{};
    std::optional<double> sourceSeconds;
};
struct Selection {
    Style style;
    std::string rule, diagnostic;
    double duration{};
    unsigned confirmations = 1;
};
Selection resolve(const Profile &, const Context &);
class Controller {
  public:
    void activate(std::shared_ptr<const Profile>);
    void reset();
    const Style &advance(const Context &);
    Style forAsset(std::string_view) const;
    const Style &style() const { return current_; }
    const std::string &diagnostic() const { return diagnostic_; }
    const std::string &activeRule() const { return active_; }
    double evaluationMilliseconds() const { return evaluationMs_; }
    double transition() const { return transition_; }

  private:
    std::shared_ptr<const Profile> profile_;
    Style current_, from_, target_;
    std::string active_, pending_, diagnostic_;
    std::optional<std::uint64_t> frame_;
    std::uint64_t generation_{};
    unsigned confirmations_{};
    double start_{}, duration_{}, transition_ = 1, evaluationMs_{};
};
// Applies to a copied presentation scene. Never mutates assets, native output or game state.
void applyStyle(RenderScene &, const Style &, bool allowUi = false);
void applyMaterial(Material &, const Style &);
void applyGrade(GraphicsSettings &, const Grade &);
Vec3 gradeColor(Vec3, const Grade &); // scene-linear CPU oracle for shader validation
struct Presentation {
    Style global;
    std::map<TextureId, Style> textures;
    std::map<MeshId, Style> meshes;
    std::map<std::string, Style, std::less<>> assets;
};
void applyPresentation(RenderScene &);

struct AssetObservation {
    std::string id, scene;
    const RgbaImage *image{};
    Classification classification;
    SpriteFilter filter = SpriteFilter::nearest;
    float logicalPixels{}, texelsPerUnit{}, roughness = .75F, metallic{}, normalStrength = 1, emission{};
    unsigned outlinePixels{};
    bool hasNormal{}, hasOrm{}, linearData{}, dataMap{}, authored = true;
};
enum class Severity { information, warning, error };
struct Finding {
    std::string asset, scene, style, category, code, evidence, suggestion;
    Severity severity = Severity::warning;
    environment::Confidence confidence = environment::Confidence::inferred;
    bool automatic{}, approvedException{};
};
std::vector<Finding> analyze(std::span<const AssetObservation>, const Profile &, const Style &);
std::string findingsJson(std::span<const Finding>);
} // namespace mrr::art
