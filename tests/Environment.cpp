// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/Environment.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>
#include <fstream>
#include <nlohmann/json.hpp>
using namespace mrr;
using namespace mrr::environment;
namespace {
std::shared_ptr<Profile> profile() {
    auto p = std::make_shared<Profile>();
    p->enabled = true;
    p->safeState = "safe";
    p->binding = {"owned", "fixture", "frozen", "exact"};
    for (auto id : {"safe", "rain", "snow", "water"}) {
        Settings s;
        s.id = id;
        p->states.emplace(id, s);
    }
    p->states.at("rain").weather = Weather::rain;
    p->states.at("rain").intensity = 1;
    p->states.at("rain").exposure = 3;
    p->states.at("snow").weather = Weather::snow;
    p->states.at("snow").exposure = 5;
    p->states.at("water").atmosphere.underwater = true;
    Rule r;
    r.id = "rain-rule";
    r.state = "rain";
    r.evidence = "Authored fixture climate";
    r.duration = 1;
    r.curve = Curve::linear;
    r.conditions.push_back({"level", 1, 1, Confidence::verified});
    p->rules.push_back(r);
    return p;
}
Context context(std::uint64_t frame = 0, std::uint32_t level = 0) {
    Context c;
    c.frame = frame;
    c.values["level"] = {level, Confidence::verified, "owned telemetry"};
    return c;
}
class Observation final : public IEmulatorBackend {
  public:
    std::array<std::byte, 8> bytes{};
    bool readable = true;
    std::uint64_t frame = 10;
    EmulatorResult<> initialize() override { return {}; }
    void shutdown() noexcept override {}
    EmulatorResult<> loadGame(std::string_view) override { return {}; }
    EmulatorResult<> unloadGame() override { return {}; }
    EmulatorResult<> reset() override { return {}; }
    EmulatorResult<> stepFrame(StepMode) override {
        ++frame;
        return {};
    }
    EmulatorResult<> setInput(InputState) override { return {}; }
    SystemInformation systemInformation() const noexcept override {
        return {"owned", 60000, 1001, Capability::memory};
    }
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override { return frame; }
    EmulatorResult<> readMemory(std::string_view region, std::uint64_t offset,
                                std::span<std::byte> out) const override {
        if (!readable || region != "ram" || offset > bytes.size() || out.size() > bytes.size() - offset)
            return EmulatorError::invalidAddress;
        std::copy_n(bytes.begin() + offset, out.size(), out.begin());
        return {};
    }
};
} // namespace
TEST_CASE("deterministic precedence retains verified signals above explicit user and pack choices") {
    auto p = profile();
    auto c = context(0, 1);
    CHECK(resolve(*p, c).settings->id == "rain");
    CHECK(resolve(*p, c, "snow").settings->id == "snow");
    auto v = p->rules.front();
    v.id = "verified";
    v.tier = Tier::verifiedGame;
    v.state = "water";
    p->rules.push_back(v);
    CHECK(resolve(*p, c, "snow").settings->id == "water");
    c.values["level"].confidence = Confidence::authored;
    CHECK(resolve(*p, c, "snow").settings->id == "snow");
    CHECK(resolve(*p, c).settings->id == "safe");
    CHECK(resolve(*p, c, "missing").settings->id == "safe");
}
TEST_CASE("equal priority conflict falls back safely independent of document order") {
    auto p = profile();
    auto r = p->rules[0];
    r.id = "conflict";
    r.state = "snow";
    p->rules.push_back(r);
    auto result = resolve(*p, context(0, 1));
    CHECK(result.conflict);
    CHECK(result.settings->id == "safe");
    std::reverse(p->rules.begin(), p->rules.end());
    CHECK(resolve(*p, context(0, 1)).conflict);
    p->rules[0].priority = 1;
    CHECK_FALSE(resolve(*p, context(0, 1)).conflict);
    CHECK(resolve(*p, context(0, 1)).settings->id == "snow");
}
TEST_CASE("unknown values and unreviewed inference never become qualified context") {
    auto p = profile();
    auto c = context();
    c.values.clear();
    CHECK(resolve(*p, c).settings->id == "safe");
    p->rules[0].conditions.clear();
    p->rules[0].tier = Tier::inferred;
    CHECK(resolve(*p, c).settings->id == "safe");
    p->allowInferred = true;
    CHECK(resolve(*p, c).confidence == Confidence::inferred);
    p->rules[0].tier = Tier::verifiedGame;
    CHECK(resolve(*p, c).settings->id == "safe");
    c.sourceAvailable = false;
    CHECK(resolve(*p, c, "rain").settings->id == "safe");
}
TEST_CASE("authored regions require qualified world positions and remain authored") {
    auto p = profile();
    auto &r = p->rules[0];
    r.conditions.clear();
    r.region = Region{};
    auto c = context();
    c.player = Vec3{};
    c.positionConfidence = Confidence::verified;
    CHECK(resolve(*p, c).settings->id == "safe");
    c.worldAvailable = true;
    CHECK(resolve(*p, c).settings->id == "rain");
    CHECK(resolve(*p, c).confidence == Confidence::authored);
    c.player = Vec3{2, 0, 0};
    CHECK(resolve(*p, c).settings->id == "safe");
    c.player = Vec3{NAN, 0, 0};
    CHECK(resolve(*p, c).settings->id == "safe");
}
TEST_CASE("source frame transitions pause, repeat, interrupt and safely revert") {
    auto p = profile();
    Controller controller;
    controller.activate(p, p->binding);
    controller.advance(context());
    controller.advance(context(60, 1));
    CHECK(controller.state().presentation.exposure == doctest::Approx(1));
    controller.advance(context(90, 1));
    CHECK(controller.state().presentation.exposure == doctest::Approx(2));
    controller.advance(context(90, 1));
    CHECK(controller.state().presentation.exposure == doctest::Approx(2));
    controller.userOverride("snow");
    controller.advance(context(105, 1));
    // User changes are immediate; a rule interruption preserves the in-progress value instead.
    CHECK(controller.state().active == "snow");
    CHECK(controller.state().presentation.exposure == doctest::Approx(5));
    controller.userOverride({});
    controller.advance(context(120, 1));
    auto paused = context(150, 1);
    paused.paused = true;
    controller.advance(paused);
    CHECK(controller.state().presentation.exposure == doctest::Approx(5));
    controller.advance(context(180, 1));
    CHECK(controller.state().presentation.exposure == doctest::Approx(4));
    controller.advance(context(181));
    CHECK(controller.state().active == "safe");
    CHECK(controller.state().presentation.exposure == doctest::Approx(1));
}
TEST_CASE("rule interruption evaluates the source clock before starting a new transition") {
    auto p = profile();
    auto r = p->rules[0];
    r.id = "snow-rule";
    r.state = "snow";
    r.conditions[0].minimum = 2;
    r.conditions[0].maximum = 2;
    p->rules.push_back(r);
    Controller controller;
    controller.activate(p, p->binding);
    controller.advance(context());
    controller.advance(context(60, 1));
    controller.advance(context(90, 2));
    CHECK(controller.state().presentation.exposure == doctest::Approx(2));
    controller.advance(context(120, 2));
    CHECK(controller.state().presentation.exposure == doctest::Approx(3.5));
}
TEST_CASE("confirmation uses distinct frames and cannot be satisfied by repeated rendering") {
    auto p = profile();
    p->rules[0].confirmationFrames = 3;
    Controller controller;
    controller.activate(p, p->binding);
    controller.advance(context(0, 1));
    CHECK(controller.state().active == "safe");
    for (int i = 0; i < 20; ++i)
        controller.advance(context(0, 1));
    CHECK(controller.state().active == "safe");
    controller.advance(context(1, 1));
    CHECK(controller.state().active == "safe");
    controller.advance(context(2, 1));
    CHECK(controller.state().active == "rain");
    controller.advance(context(3));
    CHECK(controller.state().active == "safe");
}
TEST_CASE("generation scene and backward-frame recovery reset presentation without native restoration") {
    auto p = profile();
    Controller controller;
    controller.activate(p, p->binding);
    controller.advance(context());
    controller.advance(context(60, 1));
    controller.advance(context(120, 1));
    auto epoch = controller.state().epoch;
    controller.advance(context(30, 1));
    CHECK(controller.state().discontinuity);
    CHECK(controller.state().epoch == epoch + 1);
    CHECK(controller.state().seconds == 0);
    CHECK(controller.state().presentation.exposure == 3);
    auto c = context(31);
    c.generation = 2;
    controller.advance(c);
    CHECK(controller.state().discontinuity);
    CHECK(controller.state().active == "safe");
    c.frame = 32;
    c.sceneId = "changed";
    controller.advance(c);
    CHECK(controller.state().discontinuity);
    CHECK_THROWS(controller.activate(p, {}));
}
TEST_CASE("storm one-shots deduplicate, reduced flashes bound intensity and resets do not replay thunder") {
    auto p = profile();
    auto &s = p->states["rain"];
    s.weather = Weather::storm;
    s.lightning = true;
    s.lightningPeriod = 2;
    Controller controller;
    controller.activate(p, p->binding);
    controller.advance(context(0, 1));
    controller.advance(context(120, 1));
    CHECK(controller.state().lightningEvent.has_value());
    CHECK(controller.state().presentation.atmosphere.lightning <= .06F);
    controller.advance(context(120, 1));
    CHECK_FALSE(controller.state().lightningEvent);
    auto c = context(240, 1);
    c.generation = 1;
    controller.advance(c);
    CHECK_FALSE(controller.state().lightningEvent);
    controller.clear();
    CHECK_FALSE(controller.advance(c).enabled);
}
TEST_CASE("read-only observation guards byte order and rejects stale or unbound world/event data") {
    auto p = profile();
    p->fields.push_back({"level", {"ram", "Owned source field evidence", 2, 2, true, true}});
    p->guardRegion = "ram";
    p->guard = {std::byte{23}};
    p->frameDecoder = "owned-decoder";
    p->worldEvidence = "Owned camera and collision telemetry";
    Observation core;
    core.bytes[0] = std::byte{23};
    core.bytes[2] = std::byte{1};
    core.bytes[3] = std::byte{2};
    FrameState f;
    f.sourceFrame = 10;
    f.camera = CameraState{};
    f.world = WorldState{};
    f.player = PlayerState{1, false, 0};
    ObjectState object{};
    object.id = 1;
    object.transform.position = {1, 2, 3};
    f.objects.push_back(object);
    auto c = observe(core, &f, "owned-decoder", *p);
    REQUIRE(c.values["level"].value);
    CHECK(*c.values["level"].value == 258);
    CHECK(c.values["level"].confidence == Confidence::verified);
    CHECK(c.worldAvailable);
    CHECK(c.positionConfidence == Confidence::authored);
    CHECK(c.eventConfidence == Confidence::authored);
    auto geometry = std::make_shared<Graphics3DFrame>();
    geometry->confidence = GraphicsConfidence::partial;
    geometry->sourceFrame = 10;
    f.geometry = geometry;
    CHECK_FALSE(observe(core, &f, "owned-decoder", *p).worldAvailable);
    geometry->confidence = GraphicsConfidence::verified;
    geometry->camera = f.camera;
    c = observe(core, &f, "owned-decoder", *p);
    CHECK(c.positionConfidence == Confidence::verified);
    CHECK(c.eventConfidence == Confidence::verified);
    geometry->sourceFrame = 9;
    CHECK_FALSE(observe(core, &f, "owned-decoder", *p).worldAvailable);
    geometry->sourceFrame = 10;
    REQUIRE(c.player);
    CHECK(c.player->y == 2);
    f.sourceFrame = 9;
    CHECK_FALSE(observe(core, &f, "owned-decoder", *p).worldAvailable);
    f.sourceFrame = 10;
    CHECK_FALSE(observe(core, &f, "different", *p).worldAvailable);
    core.bytes[0] = std::byte{};
    c = observe(core, &f, "owned-decoder", *p);
    CHECK_FALSE(c.values["level"].value);
    CHECK_FALSE(c.worldAvailable);
}
TEST_CASE("entering a storm does not invent a flash or replay thunder and fast-forward skips old events") {
    auto p = profile();
    auto &storm = p->states["rain"];
    storm.weather = Weather::storm;
    storm.lightning = true;
    storm.lightningPeriod = 2;
    Controller controller;
    controller.activate(p, p->binding);
    controller.advance(context());
    controller.userOverride("rain");
    controller.advance(context(30));
    CHECK_FALSE(controller.state().lightningEvent);
    CHECK(controller.state().presentation.atmosphere.lightning == 0);
    controller.advance(context(119));
    CHECK_FALSE(controller.state().lightningEvent);
    controller.advance(context(120));
    CHECK(controller.state().lightningEvent);
    CHECK(controller.state().presentation.atmosphere.lightning > 0);
    auto fast = context(240);
    fast.fastForward = true;
    controller.advance(fast);
    CHECK_FALSE(controller.state().lightningEvent);
    CHECK(controller.state().presentation.atmosphere.lightning == 0);
    controller.advance(context(241));
    CHECK_FALSE(controller.state().lightningEvent);
    CHECK(controller.state().presentation.atmosphere.lightning == 0);
}
TEST_CASE("wind is deterministic and stateless with a safe zero direction") {
    Wind wind;
    wind.speed = 2;
    wind.gust = 1;
    wind.turbulence = .2F;
    CHECK(windAt(wind, {1, 2, 3}, 10) == windAt(wind, {1, 2, 3}, 10));
    CHECK(windAt(wind, {1, 2, 3}, 10) != windAt(wind, {1, 2, 3}, 11));
    wind.direction = {};
    wind.turbulence = 0;
    CHECK(windAt(wind, {}, 10) == Vec3{});
}
TEST_CASE("bounded deterministic presentation preserves base state and rejects unavailable world geometry") {
    State state;
    state.enabled = true;
    state.context.worldAvailable = true;
    state.context.camera = Vec3{0, 2, 5};
    auto &s = state.presentation;
    s.weather = Weather::rain;
    s.intensity = 1;
    s.particleBudget = 100;
    s.foliageBudget = 20;
    s.wind.speed = 2;
    s.foliage.push_back(
        {"grass", "Explicit authored original patch", {{{-5, 0, -5}, {5, 1, 5}}, "player"}, 50});
    s.waters.push_back(
        {"pool", "Explicit authored original water bounds", {{{-2, -2, -2}, {2, 2, 2}}, "player"}});
    RenderScene base;
    base.camera = {{0, 2, 5}, {0, 0, 0}};
    base.graphics = graphicsPreset(Quality::high);
    const Resources resources{1, 2, 3, 0, 4};
    Decals decals;
    auto a = base, b = base;
    auto stats = append(a, state, resources, decals);
    append(b, state, resources, decals);
    CHECK(stats.water == 1);
    CHECK(stats.foliage == 20);
    CHECK(stats.precipitation == 100);
    state.presentation.foliage.front().opacity = .4F;
    auto translucent = base;
    append(translucent, state, resources, decals);
    REQUIRE(!translucent.sprites.empty());
    CHECK(translucent.sprites.front().style.blend == SpriteBlend::alpha);
    CHECK_FALSE(translucent.sprites.front().style.depthWrite);
    CHECK(base.meshes.empty());
    CHECK(base.sprites.empty());
    REQUIRE(a.sprites.size() == b.sprites.size());
    for (unsigned i = 0; i < a.sprites.size(); ++i)
        CHECK(a.sprites[i].position == b.sprites[i].position);
    auto low = base;
    stats = append(low, state, resources, decals, Quality::low);
    CHECK(stats.precipitation == 32);
    state.context.worldAvailable = false;
    auto fallback = base;
    stats = append(fallback, state, resources, decals);
    CHECK(stats.worldFallback);
    CHECK(fallback.meshes.empty());
    CHECK_FALSE(fallback.atmosphere.enabled);
    state.context.worldAvailable = true;
    fallback.preserveMeshOrder = true;
    CHECK(append(fallback, state, resources, decals).worldFallback);
    state.enabled = false;
    CHECK(append(fallback, state, resources, decals).water == 0);
}
TEST_CASE("weather shelters exclude particles and underwater uses authored camera bounds") {
    auto p = profile();
    Water water;
    water.id = "owned";
    water.region.bounds = {{-4, -4, -4}, {4, 4, 4}};
    water.height = 1;
    p->states["rain"].waters.push_back(water);
    Controller controller;
    controller.activate(p, p->binding);
    auto c = context(0, 1);
    c.worldAvailable = true;
    c.camera = Vec3{0, 0, 0};
    controller.advance(c);
    CHECK(controller.state().underwater);
    c.frame = 1;
    c.camera = Vec3{0, 2, 0};
    controller.advance(c);
    CHECK_FALSE(controller.state().underwater);
    auto state = controller.state();
    state.presentation.emission.bounds = {{-1, -1, -1}, {1, 1, 1}};
    state.presentation.shelters.push_back({{{-10, -10, -10}, {10, 10, 10}}, "camera"});
    RenderScene scene;
    scene.graphics = graphicsPreset(Quality::high);
    Decals decals;
    CHECK(append(scene, state, {1, 0, 0, 0, 0}, decals).precipitation == 0);
}
TEST_CASE("source event decals require terrain evidence and reset without replaying old impacts") {
    State state;
    state.enabled = true;
    state.context.worldAvailable = true;
    state.presentation.decals.push_back({"melee", "Owned source-confirmed event", true});
    state.context.events.push_back({GameplayEventType::melee, 1, 1, {}, {0, 1, 0}});
    Decals decals;
    decals.observe(state);
    CHECK(decals.items().empty());
    state.context.frame = 1;
    state.context.eventConfidence = Confidence::verified;
    state.context.events[0].id = 2;
    state.context.terrain = std::make_shared<const std::vector<TerrainSolid>>(
        std::vector<TerrainSolid>{{{{-2, -1, -2}, {2, 0, 2}}, TerrainKind::floor}});
    decals.observe(state);
    REQUIRE(decals.items().size() == 1);
    CHECK(decals.items()[0].position.y == 0);
    decals.observe(state);
    CHECK(decals.items().size() == 1);
    state.context.frame = 2;
    decals.observe(state);
    CHECK(decals.items().size() == 1);
    state.context.frame = 3;
    state.discontinuity = true;
    decals.observe(state);
    CHECK(decals.items().empty());
    state.discontinuity = false;
    state.context.frame = 4;
    state.seconds = 10;
    decals.observe(state);
    CHECK(decals.items().empty());
    state.context.frame = 5;
    state.context.events[0].id = 3;
    decals.observe(state);
    CHECK(decals.items().size() == 1);
    state.context.frame = 6;
    state.seconds = 20;
    state.context.events.clear();
    decals.observe(state);
    CHECK(decals.items().empty());
}
TEST_CASE("water mesh and owned foliage assets are bounded and cubemap conversion samples all faces") {
    auto mesh = planeMesh(16);
    CHECK(mesh.vertices.size() == 289);
    CHECK(mesh.indices.size() == 1536);
    CHECK_THROWS(planeMesh(65));
    for (auto index : mesh.indices)
        REQUIRE(index < mesh.vertices.size());
    auto grass = vegetationImage();
    CHECK(grass.rgba.size() == 32 * 64 * 4);
    CHECK(grass.mipmaps);
    std::array<RgbaImage, 6> cube;
    for (unsigned i = 0; i < cube.size(); ++i)
        cube[i] = {1, 1, {std::uint8_t(i * 40), 0, 0, 255}};
    auto panorama = cubePanorama(cube, 64);
    CHECK(panorama.width == 64);
    CHECK(panorama.height == 32);
    std::set<unsigned> colors;
    for (std::size_t i = 0; i < panorama.rgba.size(); i += 4)
        colors.insert(panorama.rgba[i]);
    CHECK(colors.size() == 6);
    cube[0].rgba.clear();
    CHECK_THROWS(cubePanorama(cube));
    EnvironmentMaterial material;
    material.refraction = .2F;
    CHECK_THROWS(validateEnvironment(material));
    EnvironmentRenderState atmosphere;
    atmosphere.enabled = true;
    atmosphere.seconds = NAN;
    CHECK_THROWS(validateEnvironment(atmosphere));
}
TEST_CASE("strict common profiles validate references, provenance, limits and unsupported policies") {
    using Json = nlohmann::json;
    Json j = {
        {"type", "mrr-environment"},
        {"version", 1},
        {"id", "owned-environment"},
        {"name", "Owned environment"},
        {"binding",
         {{"system", "owned"},
          {"backend", "fixture"},
          {"revision", "pinned"},
          {"sha256", std::string(64, 'a')}}},
        {"enabled", true},
        {"safeState", "safe"},
        {"states",
         {{"safe", {{"name", "Safe"}}}, {"rain", {{"name", "Rain"}, {"weather", "rain"}, {"intensity", 1}}}}},
        {"rules", Json::array({{{"id", "pack"},
                                {"state", "rain"},
                                {"evidence", "Explicit authored climate"},
                                {"tier", "pack"}}})},
        {"assets", Json::object()}};
    REQUIRE(validateProfileDocument(j.dump()).empty());
    auto duplicate = j.dump();
    duplicate.insert(1, "\"enabled\":false,");
    CHECK(validateProfileDocument(duplicate).find("duplicate") != std::string::npos);
    auto bad = j;
    bad["unexpected"] = true;
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["states"]["rain"]["fogDensity"] = -.1;
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["states"]["rain"]["audio"] = {{"policy", "full-replacement"}};
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["states"]["rain"]["skyAsset"] = "missing";
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["rules"][0]["tier"] = "verified-game";
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["rules"][0]["conditions"] = Json::array({{{"field", "missing"}, {"minimum", 0}, {"maximum", 1}}});
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["rules"][0]["confirmationFrames"] = 0;
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["assets"]["outside"] = {{"path", "../outside.png"}, {"author", "Owned"}, {"license", "CC0-1.0"}};
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["assets"]["outside"] = {{"path", "C:/outside.png"}, {"author", "Owned"}, {"license", "CC0-1.0"}};
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    bad = j;
    bad["states"]["safe"]["wind"] = {{"seed", 1.2}};
    CHECK_FALSE(validateProfileDocument(bad.dump()).empty());
    CHECK_FALSE(validateProfileDocument(std::string(256 * 1024 + 1, ' ')).empty());
    const auto root = std::filesystem::temp_directory_path() / "mrr-m23-private-profile-test";
    std::filesystem::create_directories(root);
    // Unique IDs and no-replace publication make repeats safe without deleting any prior evidence.
    const auto name = "copy-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto saved = saveProfileCopy(root, j.dump(), name);
    REQUIRE(std::filesystem::is_regular_file(saved));
    auto loaded = loadProfile(root, saved);
    CHECK(loaded->id == name);
    CHECK(loaded->states.size() == 2);
    CHECK_THROWS(saveProfileCopy(root, j.dump(), name));
    CHECK_THROWS(saveProfileCopy(root, j.dump(), "../escape"));
    CHECK_THROWS(environment::loadProfile(root, saved, audio::Binding{}));
    CHECK(saved.parent_path().filename() == "environment");
    // Cleanup only these files reserved and created by this invocation.
    std::filesystem::remove(saved);
}
TEST_CASE("public environment documents pass strict runtime and confined resource preparation") {
    const auto root = std::filesystem::path(MRR_ENVIRONMENT_PROFILES);
    unsigned count = 0;
    for (const auto &entry : std::filesystem::directory_iterator(root / "environments"))
        if (entry.path().extension() == ".json") {
            auto p = environment::loadProfile(root, entry.path());
            CHECK(p->states.contains(p->safeState));
            CHECK_FALSE(p->states.at(p->safeState).enabled);
            ++count;
        }
    CHECK(count >= 3);
}
TEST_CASE("camera immersion fades on source time and opposite sky directions stay finite") {
    auto p = profile();
    Water water;
    water.id = "authored";
    water.height = 1;
    water.region.bounds = {{-4, -4, -4}, {4, 4, 4}};
    p->states["rain"].waters.push_back(water);
    Controller controller;
    controller.activate(p, p->binding);
    auto c = context(0, 1);
    c.worldAvailable = true;
    c.camera = Vec3{0, 2, 0};
    controller.advance(c);
    CHECK(controller.state().immersion == 0);
    c.frame = 1;
    c.camera = Vec3{};
    controller.advance(c);
    CHECK(controller.state().immersion > 0);
    CHECK(controller.state().immersion < 1);
    auto first = controller.state().immersion;
    controller.advance(c);
    CHECK(controller.state().immersion == first);
    c.frame = 30;
    controller.advance(c);
    CHECK(controller.state().immersion == 1);
    c.frame = 31;
    c.camera = Vec3{0, 2, 0};
    controller.advance(c);
    CHECK(controller.state().immersion < 1);
    CHECK(controller.state().presentation.atmosphere.underwater);
    c.frame = 60;
    controller.advance(c);
    CHECK(controller.state().immersion == 0);
    CHECK_FALSE(controller.state().presentation.atmosphere.underwater);
    Settings a, b;
    a.atmosphere.sunDirection = {0, 1, 0};
    b.atmosphere.sunDirection = {0, -1, 0};
    auto middle = interpolate(a, b, .5F);
    CHECK(dot(middle.atmosphere.sunDirection, middle.atmosphere.sunDirection) == doctest::Approx(1));
}
