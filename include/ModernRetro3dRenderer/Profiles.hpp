#pragma once

#include <ModernRetro3dRenderer/ArenaPresentation.hpp>
#include <ModernRetro3dRenderer/GameStateDecoder.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <ModernRetro3dRenderer/Character.hpp>
#include <ModernRetro3dRenderer/ArtDirection.hpp>

namespace mrr {
namespace reconstruction {struct RulePack;}

enum class SourceStatus { verified, inferred, unsupported, missing, invalid };
enum class Fallback { original, genericMesh, genericSprite, hide, reject };
enum class AppearanceKind { original, sprite, mesh, material, hide };
enum class ProfileWorld { original, mapped, hidden };

struct SourceValue {
    SourceStatus status = SourceStatus::unsupported;
    std::string value;
};
using SourceKeys = std::map<std::string, SourceValue, std::less<>>;
struct Appearance {
    AppearanceKind kind = AppearanceKind::original;
    std::string asset, actor, material, variant;
    Primitive primitive = Primitive::box;
    Transform adjustment;
    bool visible = true, lighting{};
    std::array<float, 4> tint{1, 1, 1, 1};
    std::optional<Billboard> billboard;
    std::optional<SpriteFilter> filter;
    std::optional<SpriteBlend> blend;
    std::optional<float> cutoff;
    std::optional<SpriteLighting> spriteLighting;
    std::optional<SpriteShadow> spriteShadow;
    std::optional<Vec3> proxyScale;
    std::optional<ShadowProxy> proxyShape;
    std::optional<float> shadowGround, shadowSize;
    std::map<std::string, std::string, std::less<>> aliases;
    float animationRate = 1;
    bool nativeFeet{};
    std::string fallbackClip;
    unsigned directions{};
    std::array<unsigned, 2> repeat{1, 1};
    std::optional<character::Settings> character;
    std::optional<SpriteSizing> sizing;
};
struct ReplacementRule {
    std::string id;
    unsigned scope{};
    int priority{};
    std::map<std::string, std::string, std::less<>> match;
    std::vector<std::string> requiresKeys;
    Appearance appearance;
};
struct Resolution {
    const ReplacementRule* rule{};
    const Appearance* appearance{};
    Fallback fallback = Fallback::original;
    std::vector<std::string> trace;
};
class IAssetReplacementRegistry {
public:
    virtual ~IAssetReplacementRegistry() = default;
    virtual Resolution resolve(const SourceKeys& keys, bool explain = false) const = 0;
};

struct ProfileAsset {
    std::map<std::filesystem::path,std::uint64_t> dependencies; // Immutable decoded-resource identity, including external buffers.
    std::string kind, builtin;
    std::optional<SpriteAtlas> atlas;
    RgbaImage image;
    MeshData mesh;
    std::optional<Material> meshMaterial;
    bool linear{};
    std::shared_ptr<const character::SkeletalModel> skeleton;
    std::string processingIdentity;
    unsigned textureScale=1;
};
struct MaterialProfile {
    Material value{{1, 1, 1}};
    std::string texture;
    std::string normalTexture, ormTexture, emissiveTexture;
};
struct EffectProfile {
    bool enabled = true;
    std::optional<Vec3> color;
    float duration = 0.36F, size = 1;
};
struct BackgroundLayer {
    std::string id, texture;
    int depth{};
    Vec2 origin, size{1, 1};
    float parallax{};
    std::array<float, 4> tint{1, 1, 1, 1};
    SpriteFilter filter = SpriteFilter::nearest;
};
struct PreparedProfile final : IAssetReplacementRegistry {
    std::string id, name, system, game, backend, scene;
    std::vector<std::string> content, romHashes, warnings;
    std::filesystem::path path;
    std::string sourceJson, mode;
    PresentationSettings presentation;
    CameraSettings camera;
    ArenaCameraSettings arenaCamera;
    ArenaVisualSettings arena;
    bool decodedCamera{};
    std::shared_ptr<const reconstruction::RulePack> reconstruction;
    std::string reconstructionReference;
    ProfileWorld world = ProfileWorld::original;
    std::optional<Vec3> background;
    std::vector<BackgroundLayer> backgroundLayers;
    Vec3 coordinateOffset;
    float coordinateScale = 1;
    float lighting = 1;
    GraphicsSettings graphics;
    DisplaySettings display;
    std::vector<Light> lights;
    std::string environment;
    Fallback fallback = Fallback::original;
    std::map<std::string, SourceStatus, std::less<>> capabilities;
    std::map<std::string, std::string, std::less<>> capabilityEvidence;
    std::map<std::pair<ObjectType, std::optional<ActorKind>>, std::string> objects;
    std::map<TerrainKind, std::array<std::string, 3>> terrain;
    std::map<std::uint32_t, std::array<std::string, 3>> tiles;
    std::map<ActorAction, std::string> animations;
    std::map<GameplayEventType, EffectProfile> effects;
    std::map<std::string, std::shared_ptr<const ProfileAsset>, std::less<>> assets;
    std::map<std::filesystem::path, std::uint64_t> dependencies;
    std::map<std::string, MaterialProfile, std::less<>> materials;
    std::vector<ReplacementRule> rules;
    std::optional<Appearance> defaults;
    std::shared_ptr<const UIProfile> ui;
    std::shared_ptr<const art::Profile> artDirection;

    bool appliesTo(std::string_view backendId, std::string_view contentId, std::string_view romSha256 = {}) const;
    SourceKeys identify(const FrameState& frame, const ObjectState& object) const;
    SourceKeys identify(TerrainKind kind) const;
    SourceKeys identifyTile(std::uint32_t tile, unsigned layer, std::string_view decodedScene = {}) const;
    Resolution resolve(const SourceKeys& keys, bool explain = false) const override;
private:
    SourceKeys baseKeys() const;
};

struct ProfileEntry {
    std::string type, id, name;
    std::filesystem::path path;
    std::string error;
    std::string backend;
    std::vector<std::string> content, romHashes;
};
struct RomGameProfile {
    std::string id, system, content, defaultVisual;
    DecoderMemory decoder;
};
struct InstanceAppearanceEdit {
    ObjectId object{};
    AppearanceKind kind = AppearanceKind::mesh;
    std::string asset, actor;
    Vec3 offset;
    float scale = 1;
    std::string material, classification;
    std::optional<bool> nativeFeet;
    std::optional<SpriteSizing> sizing;
};
class ProfileManager {
public:
    explicit ProfileManager(std::filesystem::path root);
    ~ProfileManager();
    void swap(ProfileManager&) noexcept;
    ProfileManager(const ProfileManager&) = delete;
    ProfileManager& operator=(const ProfileManager&) = delete;
    const std::filesystem::path& root() const noexcept;
    std::vector<ProfileEntry> discover() const;
    std::optional<RomGameProfile> matchRom(std::string_view system, std::string_view backend,
                                          std::string_view sha256, std::string_view requested = {}) const;
    std::shared_ptr<const PreparedProfile> prepare(std::string_view id);
    void validate(const std::filesystem::path& file, std::ostream& report);
    bool changed(const PreparedProfile& profile) const;
    std::filesystem::path saveCopy(const PreparedProfile& profile, std::string_view id,
                                   std::optional<Vec3> background = {}, std::optional<InstanceAppearanceEdit> edit = {},
                                   std::optional<UIProfile> ui = {});
private:
    struct State;
    std::unique_ptr<State> state_;
};

int profileValidationMain(const std::filesystem::path& file, const std::filesystem::path& root = {});
std::string_view sourceStatusName(SourceStatus status);
std::string_view fallbackName(Fallback fallback);

} // namespace mrr
