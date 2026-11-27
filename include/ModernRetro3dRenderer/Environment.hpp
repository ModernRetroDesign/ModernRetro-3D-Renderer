// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <ModernRetro3dRenderer/EnvironmentData.hpp>
#include <ModernRetro3dRenderer/Particles.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <map>
#include <set>

namespace mrr::environment {
enum class Confidence { unknown, inferred, authored, derived, verified };
enum class Tier { verifiedGame, user, pack, inferred, safe };
enum class Curve { immediate, linear, smooth };
enum class Weather { clear, rain, snow, storm, dust };
enum class Space { world, enhanced2d };
struct Scalar {
    std::optional<std::uint32_t> value;
    Confidence confidence = Confidence::unknown;
    std::string evidence;
};
struct Context {
    std::uint64_t frame{}, generation{};
    unsigned rateNumerator = 60, rateDenominator = 1;
    bool paused{}, fastForward{}, worldAvailable{}, sourceAvailable = true;
    std::optional<std::string> sceneId;
    std::string decoder;
    std::map<std::string, Scalar, std::less<>> values;
    std::optional<Vec3> player, camera;
    Confidence positionConfidence = Confidence::unknown;
    Confidence eventConfidence = Confidence::unknown;
    std::vector<GameplayEvent> events;
    std::shared_ptr<const std::vector<TerrainSolid>> terrain;
};
struct Field {
    std::string id;
    audio::ObservationSource source;
};
struct Condition {
    std::string field;
    std::uint32_t minimum{}, maximum = 0xffffffffU;
    Confidence minimumConfidence = Confidence::verified;
};
struct Region {
    Bounds bounds{{-1, -1, -1}, {1, 1, 1}};
    std::string target = "player";
    bool contains(Vec3 point) const noexcept;
};
struct Wind {
    Vec3 direction{1, 0, 0};
    float speed{}, gust{}, turbulence{};
    std::uint32_t seed = 23;
};
struct Water {
    std::string id, evidence;
    Region region;
    float height{}, amplitude = .06F, frequency = 1, speed = 1, refraction = .015F, reflection = .8F,
                    opacity = .65F;
    Vec3 color{.035F, .25F, .35F};
    bool shoreline = true;
};
struct Vegetation {
    std::string id, evidence;
    Region region;
    unsigned count = 32;
    std::uint32_t seed = 23;
    float scale = 1, wind = .2F, opacity = 1, visibilityRadius = 1;
    Vec3 color{.16F, .4F, .12F};
};
struct MaterialOverride {
    std::vector<ObjectId> sources;
    EnvironmentMaterial environment;
    float roughness = -1, metallic = -1, opacity = -1, emission = -1;
    Vec2 scroll{};
    Vec3 tint{1, 1, 1};
};
struct DecalRule {
    std::string event = "melee", evidence;
    bool verified{};
    float size = .4F, lifetime = 4, opacity = .6F, bias = .012F;
    Vec3 color{.15F, .1F, .05F};
};
struct AudioState {
    std::string ambience, thunder;
    float gain = 1, lowpass = 1, reverb{}, thunderDelay = .2F;
    audio::Mode policy = audio::Mode::overlay; // Native mixed PCM never implies selective separation.
};
struct Settings {
    std::string id, name;
    bool enabled = true;
    Space space = Space::world;
    EnvironmentRenderState atmosphere;
    Weather weather = Weather::clear;
    float intensity{}, wetness{}, snowCover{};
    Wind wind;
    Region emission{{{-12, 0, -12}, {12, 12, 12}}, "camera"};
    std::vector<Region> shelters;
    std::vector<Water> waters;
    std::vector<Vegetation> foliage;
    std::vector<MaterialOverride> materials;
    std::vector<DecalRule> decals;
    std::string skyAsset;
    float exposure = 1, fogDensity = .02F, fogStart = 5, lightIntensity = 3;
    Vec3 fogColor{.12F, .18F, .25F}, lightColor{1, 1, 1}, ambient{.1F, .1F, .1F};
    AudioState audio;
    unsigned particleBudget = 256, foliageBudget = 512, decalBudget = 64;
    bool lightning{}, reducedFlashes = true;
    double lightningPeriod = 8;
};
struct Rule {
    std::string id, state, evidence;
    Tier tier = Tier::pack;
    int priority{};
    std::vector<Condition> conditions;
    std::optional<Region> region;
    unsigned confirmationFrames = 1;
    double duration = 1;
    Curve curve = Curve::smooth;
};
struct Asset {
    std::filesystem::path path;
    std::string author, license;
    std::vector<std::filesystem::path> faces;
};
struct Profile {
    std::string id, name, sourceJson, frameDecoder, worldEvidence, safeState;
    audio::Binding binding;
    std::filesystem::path root, file;
    bool enabled{}, allowInferred{};
    std::vector<Field> fields;
    std::string guardRegion;
    std::uint64_t guardOffset{};
    std::vector<std::byte> guard;
    std::map<std::string, Settings, std::less<>> states;
    std::vector<Rule> rules;
    std::map<std::string, Asset, std::less<>> assets;
};
struct Resolution {
    const Rule *rule{};
    const Settings *settings{};
    Confidence confidence = Confidence::unknown;
    std::string diagnostic;
    bool conflict{};
};
Resolution resolve(const Profile &, const Context &, std::optional<std::string_view> userOverride = {});
Settings interpolate(const Settings &, const Settings &, float);
Context observe(const IEmulatorBackend &, const FrameState *, std::string_view, const Profile &,
                std::uint64_t generation = 0);
struct State {
    Settings presentation;
    Context context;
    std::string active, pending, rule, diagnostic;
    Confidence confidence = Confidence::unknown;
    std::uint64_t epoch{}, event{};
    double seconds{}, transition{};
    bool enabled{}, discontinuity{}, changed{}, underwater{};
    float immersion{};
    std::optional<std::uint64_t> lightningEvent;
};
class Controller {
  public:
    void activate(std::shared_ptr<const Profile>, const audio::Binding &);
    void clear();
    void reset();
    void userOverride(std::optional<std::string>);
    const State &advance(Context);
    const State &state() const { return state_; }
    const Profile *profile() const { return profile_.get(); }

  private:
    std::shared_ptr<const Profile> profile_;
    State state_;
    std::optional<std::string> override_;
    std::optional<std::uint64_t> frame_;
    std::optional<std::string> scene_;
    std::uint64_t generation_{}, events_{};
    unsigned confirmations_{};
    double start_{}, duration_{};
    Curve curve_ = Curve::smooth;
    Settings from_;
    std::optional<std::uint64_t> lightningSlot_, lightningTrigger_;
    bool overrideDirty_{};
};
std::string validateProfileDocument(std::string_view);
std::shared_ptr<const Profile> loadProfile(const std::filesystem::path &, const std::filesystem::path &,
                                           const std::optional<audio::Binding> &expected = {});
std::filesystem::path saveProfileCopy(const std::filesystem::path &, std::string_view, std::string_view);
Vec3 windAt(const Wind &, Vec3, double);
struct Decal {
    std::uint64_t event{};
    Vec3 position, normal{0, 1, 0}, color;
    float size{}, opacity{}, bias{};
    double begin{}, lifetime{};
};
class Decals {
  public:
    void clear() {
        decals_.clear();
        seen_.clear();
        order_.clear();
        initialized_ = false;
    }
    void observe(const State &);
    const std::deque<Decal> &items() const { return decals_; }

  private:
    std::deque<Decal> decals_;
    std::set<std::uint64_t> seen_;
    std::deque<std::uint64_t> order_;
    bool initialized_{};
    std::uint64_t frame_{}, epoch_{};
};
struct Resources {
    TextureId particle{}, foliage{}, decal{}, sky{};
    MeshId plane{};
};
struct Statistics {
    unsigned water{}, precipitation{}, foliage{}, decals{}, dropped{};
    bool worldFallback{};
    double preparationMs{};
};
Statistics append(RenderScene &, const State &, const Resources &, const Decals &, Quality = Quality::high,
                  bool debug = false);
MeshData planeMesh(unsigned subdivisions = 16);
RgbaImage vegetationImage();
RgbaImage decalImage();
RgbaImage cubePanorama(const std::array<RgbaImage, 6> &, unsigned width = 512);
} // namespace mrr::environment
