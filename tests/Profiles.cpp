#include "Mock3D.hpp"

#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <set>
#include <sstream>
#include <tuple>

namespace mrr {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
const fs::path shipped = MRR_TEST_PROFILES;
const CameraState view{{0, 5, 13}, {0, .6F, 3}, Projection::orthographic};

struct Fixture {
    fs::path root;
    Fixture() {
        const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
        root = fs::temp_directory_path() / ("mrr-test-profiles-" + std::to_string(suffix));
        REQUIRE(fs::create_directory(root));
        fs::copy(shipped, root, fs::copy_options::recursive);
    }
    ~Fixture() {
        std::error_code ignored;
        if (root.parent_path() == fs::temp_directory_path() && root.filename().string().starts_with("mrr-test-profiles-")) {
            fs::remove_all(root, ignored);
        }
    }
    fs::path visual(std::string_view id) const { return root / "visuals" / (std::string(id) + ".json"); }
};
Json jsonFile(const fs::path& file) {
    std::ifstream input(file, std::ios::binary);
    REQUIRE(input.good());
    return Json::parse(input);
}
TEST_CASE("Compatibility entries reference each shipped game, backend and visual mode") {
    const auto registry = jsonFile(shipped / "compatibility.json");
    REQUIRE(registry.at("version") == 1);
    REQUIRE(registry.at("systems").size() == 9);
    REQUIRE(registry.at("games").size() == 8);
    const ProfileManager manager(shipped);
    for (const auto& system : registry.at("systems")) {
        CHECK(system.at("level") == 2);
        CHECK(registry.at("backends").contains(system.at("backend").get<std::string>()));
        CHECK(fs::is_regular_file(shipped / "systems" / (system.at("system").get<std::string>() + ".json")));
    }
    for (const auto& game : registry.at("games")) {
        const auto profile = game.at("profile").get<std::string>();
        CAPTURE(profile);
        CHECK(game.at("level") == 5);
        CHECK(game.at("replacementModes").size() == (profile=="n64-demo"||profile=="ps1-demo"?4:3));
        CHECK(manager.matchRom(game.at("system").get<std::string>(), game.at("backend").get<std::string>(),
            game.at("sha256").get<std::string>(), profile));
    }
}
void write(const fs::path& file, const std::string& data) {
    std::ofstream output(file, std::ios::binary);
    output << data;
    REQUIRE(output.good());
}
void startArena(Mock3D& arena) {
    REQUIRE(arena.initialize() == EmulatorResult<>{});
    REQUIRE(arena.loadGame(mock3DGame) == EmulatorResult<>{});
}

struct FakeRenderer final : IRenderer {
    unsigned textureUploads{}, meshUploads{}, releases{};
    bool failTexture{};
    std::set<TextureId> textures;
    std::set<MeshId> meshes;
    void resize() noexcept override {}
    bool render(const RenderScene&, const Overlay&, RgbaImage*) override { return true; }
    TextureId uploadSpriteTexture(const RgbaImage&) override {
        if (failTexture) { throw std::runtime_error("test allocation failure"); }
        textures.insert(++textureUploads);
        return textureUploads;
    }
    void releaseSpriteTexture(TextureId id) override { releases += static_cast<unsigned>(textures.erase(id)); }
    MeshId uploadMesh(const MeshData&) override {
        meshes.insert(++meshUploads);
        return meshUploads;
    }
    void releaseMesh(MeshId id) override { releases += static_cast<unsigned>(meshes.erase(id)); }
    std::uint64_t atlasPreview(TextureId) const noexcept override { return 0; }
    std::optional<double> gpuFrameMilliseconds() const noexcept override { return {}; }
    std::string_view deviceName() const noexcept override { return "fake"; }
    bool validationEnabled() const noexcept override { return false; }
};

TEST_CASE("all shipped profiles validate through the graphics-free catalog") {
    ProfileManager manager(shipped);
    const auto entries = manager.discover();
    REQUIRE(entries.size() == 65);
    for (const auto& item : entries) {
        CHECK_MESSAGE(item.error.empty(), item.path.string(), " ", item.error);
        std::ostringstream result;
        CHECK_NOTHROW(manager.validate(item.path, result));
        CHECK(result.str().find("Valid " + item.type + " profile v1: " + item.id) != std::string::npos);
    }
}

TEST_CASE("schema, semantic references, and asset path restrictions reject invalid profiles") {
    Fixture fixture;
    ProfileManager manager(fixture.root);
    const auto path = fixture.visual("arena-hybrid");
    const auto original = jsonFile(path);
    std::ostringstream output;
    const auto rejected = [&](const Json& bad, const char* reason) {
        write(path, bad.dump());
        CHECK_THROWS_WITH_AS(manager.validate(path, output), doctest::Contains(reason), std::runtime_error);
    };
    auto value = original;
    value["version"] = 2;
    rejected(value, "unsupported profile version");
    value = original;
    value["script"] = "launch";
    rejected(value, "unknown property script");
    value = original;
    value.erase("camera");
    rejected(value, "missing required property camera");
    value = original;
    value["camera"]["pitch"] = 3;
    rejected(value, "number out of range");
    value = original;
    value["game"] = "arena-hybrid";
    rejected(value, "Missing or incompatible game");
    value["game"] = "platformer";
    rejected(value, "Visual system does not match");
    value = original;
    value["rules"].push_back(value["rules"].front());
    rejected(value, "Duplicate rule ID");
    value["rules"].back()["id"] = "duplicate-selector";
    rejected(value, "Duplicate rule selector");
    value = original;
    value["assets"][1]["file"] = "../outside.mesh.json";
    rejected(value, "Unsafe path component");
    value["assets"][1]["file"] = "https://example.test/remote.json";
    rejected(value, "Unsafe asset path");
    value = original;
    value["rules"][0]["appearance"]["aliases"][0]["to"] = "undefined";
    rejected(value, "Unknown sprite clip");
    write(path, "{\"version\":1,\"version\":2}");
    CHECK_THROWS_WITH_AS(manager.validate(path, output), doctest::Contains("Duplicate JSON key"), std::runtime_error);
    write(path, original.dump());
    write(fixture.visual("duplicate-theme"), original.dump());
    CHECK_THROWS_WITH_AS(manager.prepare("arena-hybrid"), doctest::Contains("Duplicate profile ID"), std::runtime_error);
}

TEST_CASE("registry precedence uses identity, capability evidence and a deterministic tie") {
    Fixture fixture;
    const auto path = fixture.visual("arena-original");
    auto doc = jsonFile(path);
    doc["fallback"] = "hide";
    doc["rules"] = Json::parse(R"json([
        {"id":"sys","scope":"system","match":{"objectType":"pilot"},"appearance":{"kind":"hide"}},
        {"id":"game","scope":"game","match":{"objectType":"pilot"},"appearance":{"kind":"original"}},
        {"id":"zz-side","scope":"scene","match":{"scene":"courtyard","actorKind":"player"},"appearance":{"kind":"mesh"}},
        {"id":"aa-side","scope":"scene","match":{"scene":"courtyard","objectType":"pilot"},"appearance":{"kind":"mesh"}},
        {"id":"exact","scope":"instance","match":{"instance":7},"appearance":{"kind":"hide"}},
        {"id":"unobserved","priority":100,"scope":"game","match":{"texture":"not-an-identity"},"appearance":{"kind":"hide"}}
    ])json");
    write(path, doc.dump());
    ProfileManager manager(fixture.root);
    const auto profile = manager.prepare("arena-original");
    FrameState frame;
    frame.objects.push_back({7, ObjectType::player, {}, {}, {}, true, {}, {}, ActorState{ActorKind::player}});
    auto keys = profile->identify(frame, frame.objects.front());
    const auto match = [&](std::string_view id) {
        const auto result = profile->resolve(keys, true);
        REQUIRE(result.rule);
        CHECK(result.rule->id == id);
        CHECK(result.trace.size() >= 5);
    };
    match("exact");
    frame.objects.push_back(frame.objects.front());
    keys = profile->identify(frame, frame.objects.front());
    CHECK(keys.at("instance").status == SourceStatus::invalid);
    CHECK(keys.at("scene").status == SourceStatus::inferred);
    CHECK(keys.at("texture").status == SourceStatus::unsupported);
    CHECK(keys.at("tile").status == SourceStatus::missing);
    match("aa-side");
    keys.at("scene").status = SourceStatus::missing;
    match("game");
    keys.at("objectType").value.clear();
    const auto missing = profile->resolve(keys, true);
    CHECK_FALSE(missing.rule);
    CHECK(missing.fallback == Fallback::hide);
    CHECK(std::ranges::any_of(profile->warnings, [](const auto& warning) { return warning.starts_with("Ambiguous rules"); }));
    CHECK(std::ranges::any_of(missing.trace, [](const auto& line) { return line.find("texture is unsupported") != std::string::npos; }));
}

TEST_CASE("fallback policies apply to corrupt assets and unknown references remain invalid") {
    Fixture fixture;
    const auto path = fixture.visual("arena-hybrid");
    auto doc = jsonFile(path);
    const auto mesh = fixture.root / "assets" / "barricade.mesh.json";
    write(mesh, "{\"version\":1,\"vertices\":[],\"indices\":[42]}");
    ProfileManager manager(fixture.root);
    CHECK_THROWS_WITH_AS(manager.prepare("arena-hybrid"), doctest::Contains("Invalid mesh topology"), std::runtime_error);
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    Mock3D arena;
    startArena(arena);
    const auto frame = arena.decode().value();
    for (const auto fallback : {"original", "genericMesh", "genericSprite", "hide", "reject"}) {
        doc["fallback"] = fallback;
        write(path, doc.dump());
        FakeRenderer renderer;
        ProfileRuntime live(fixture.root, renderer, &atlas, 100);
        if (std::string_view(fallback) == "reject") {
            CHECK_FALSE(live.activate("arena-hybrid", "mock-arena", mock3DGame));
            CHECK_FALSE(live.active());
            continue;
        }
        REQUIRE(live.activate("arena-hybrid", "mock-arena", mock3DGame));
        REQUIRE(live.active());
        CHECK(std::ranges::any_of(live.active()->profile().warnings, [](const auto& line) { return line.starts_with("Asset armor:"); }));
        const auto result = live.active()->inspect(live.active()->profile().identify(TerrainKind::obstacle));
        CHECK_FALSE(result.appearance);
        CHECK(fallbackName(result.fallback) == fallback);
        ArenaPresentation scene(&atlas, 100);
        const auto& p = live.active()->profile();
        const auto& display = scene.compose(frame, frame, 1, view, p.presentation, p.arena, live.active());
        const auto markers = std::ranges::count_if(display.meshes, [](const auto& item) { return item.material.color == Vec3{.74F, .22F, .58F}; });
        const auto icons = std::ranges::count_if(display.sprites, [](const auto& item) {
            return item.tint == std::array{.74F, .22F, .58F, 1.F};
        });
        if (std::string_view(fallback) == "genericMesh") { CHECK(markers > 0); }
        if (std::string_view(fallback) == "genericSprite") { CHECK(icons > 0); }
        if (std::string_view(fallback) == "hide" || std::string_view(fallback) == "original") { CHECK(markers + icons == 0); }
    }
}

TEST_CASE("reload reuses existing handles and rolls back a partial GPU upload") {
    Fixture fixture;
    FakeRenderer renderer;
    ProfileRuntime live(fixture.root, renderer, nullptr, 900);
    REQUIRE(live.activate("arena-hybrid", "mock-arena", mock3DGame));
    const auto handles = live.active()->handles();
    CHECK(handles.at("robots").texture == 900);
    CHECK(renderer.meshUploads == 1);
    CHECK(renderer.textureUploads == 1);
    CHECK_FALSE(live.manager().changed(live.active()->profile()));
    REQUIRE(live.reload("mock-arena", mock3DGame));
    CHECK(live.active()->handles().at("armor").mesh == handles.at("armor").mesh);
    CHECK(live.active()->handles().at("panels").texture == handles.at("panels").texture);
    CHECK_FALSE(live.activate("platformer-flat", "mock-arena", mock3DGame));
    CHECK(live.active()->profile().id == "arena-hybrid");
    const auto file = fixture.root / "assets" / "barricade.mesh.json";
    auto mesh = jsonFile(file);
    mesh["vertices"][0][0] = -.3F;
    write(file, mesh.dump());
    write(fixture.root / "assets" / "industrial.rgba", std::string(16 * 16 * 4, 'x'));
    CHECK(live.manager().changed(live.active()->profile()));
    renderer.failTexture = true;
    CHECK_FALSE(live.reload("mock-arena", mock3DGame));
    CHECK(live.message().find("test allocation failure") != std::string::npos);
    CHECK(live.active()->handles().at("armor").mesh == handles.at("armor").mesh);
    CHECK(renderer.meshUploads == 2);
    CHECK(renderer.meshes.size() == 1);
    CHECK(renderer.releases == 1);
    renderer.failTexture = false;
    REQUIRE(live.reload("mock-arena", mock3DGame));
    CHECK(live.active()->handles().at("armor").mesh != handles.at("armor").mesh);
    CHECK(live.active()->handles().at("panels").texture != handles.at("panels").texture);
    CHECK(renderer.meshes.size() == 1);
    CHECK(renderer.textures.size() == 1);
    CHECK_FALSE(live.manager().changed(live.active()->profile()));
    const InstanceAppearanceEdit edit{1, AppearanceKind::mesh, "armor", {}, {0, 1, 0}, 2};
    const auto saved = live.manager().saveCopy(live.active()->profile(), "custom-copy", Vec3{.1F, .2F, .3F}, edit);
    CHECK(fs::exists(saved));
    CHECK_THROWS(live.manager().saveCopy(live.active()->profile(), "custom-copy"));
    REQUIRE(live.activate("custom-copy", "mock-arena", mock3DGame));
    CHECK(live.active()->profile().background == Vec3{.1F, .2F, .3F});
    const auto resolved = live.active()->inspect({{"instance", {SourceStatus::verified, "1"}}});
    REQUIRE(resolved.appearance);
    CHECK(resolved.appearance->adjustment.scale == Vec3{2, 2, 2});
    CHECK(resolved.appearance->adjustment.position == Vec3{0, 1, 0});
    InstanceAppearanceEdit materialEdit;
    materialEdit.object=1;materialEdit.kind=AppearanceKind::material;materialEdit.material="cladding";
    materialEdit.classification="authored-player";
    const auto materialFile=live.manager().saveCopy(live.active()->profile(),"material-classified-copy",{},materialEdit);
    REQUIRE(fs::exists(materialFile));
    const auto classified=live.manager().prepare("material-classified-copy");
    const auto choice=classified->resolve({{"instance",{SourceStatus::verified,"1"}}});
    REQUIRE(choice.appearance);CHECK(choice.appearance->kind==AppearanceKind::material);
    CHECK(choice.appearance->material=="cladding");CHECK(choice.appearance->variant=="authored-player");
    live.deactivate();
    CHECK(renderer.meshes.empty());
    CHECK(renderer.textures.empty());
}

TEST_CASE("local RGBA8 atlas, layered background, and actor replacement use the staged handles") {
    Fixture fixture;
    const auto path = fixture.visual("arena-original");
    auto theme = jsonFile(path);
    theme["assets"] = Json::parse(R"json([
        {"id":"actor","kind":"atlas","file":"assets/pixel.json"},
        {"id":"sky","kind":"texture","file":"assets/pixel.rgba","dimensions":[4,2]}
    ])json");
    theme["rules"] = Json::parse(R"json([
        {"id":"pilot","scope":"game","match":{"objectType":"pilot"},
         "appearance":{"kind":"sprite","asset":"actor","actor":"pilot","animationRate":2,"aliases":[{"from":"strike","to":"burst"}]}}
    ])json");
    theme["backgroundLayers"] = Json::parse(R"json([
        {"id":"second","texture":"sky","depth":2,"tint":[0.7,0.5,0.4,0.5]},
        {"id":"first","texture":"sky","depth":1,"origin":[0.1,0.2],"parallax":0.03}
    ])json");
    write(path, theme.dump());
    write(fixture.root / "assets" / "pixel.json", R"json({
      "version":1,"texture":"pixel.rgba","width":4,"height":2,
      "grid":{"columns":2,"rows":1,"frameWidth":2,"frameHeight":2},
      "actors":{"pilot":{"size":[1,1.5],"defaultClip":"burst",
        "clips":{"burst":{"loop":false,"directions":[{"start":0,"durationsMs":[60,60]}]}}}}
    })json");
    write(fixture.root / "assets" / "pixel.rgba", std::string(32, 'x'));
    FakeRenderer renderer;
    ProfileRuntime live(fixture.root, renderer, nullptr, 0);
    REQUIRE(live.activate("arena-original", "mock-arena", mock3DGame));
    auto& visual = *live.active();
    CHECK(renderer.textureUploads == 2);
    CHECK(visual.profile().backgroundLayers.front().id == "first");
    FrameState current;
    current.objects.push_back({1, ObjectType::player, {}, {}, AnimationState{"unknown", 0}, true, {}, {},
        ActorState{ActorKind::player, ActorAction::attack}});
    const auto previous = current;
    visual.advance(previous, view);
    current.number = 1;
    current.simulationSeconds = .04;
    visual.advance(current, view);
    RenderScene scene;
    scene.camera = view;
    visual.apply(scene, previous, current, 1);
    REQUIRE(scene.sprites.size() == 1);
    CHECK(scene.sprites.front().texture == visual.handles().at("actor").texture);
    CHECK(scene.sprites.front().clip == "burst");
    CHECK(scene.sprites.front().frame == 1);
    REQUIRE(scene.backgrounds.size() == 2);
    CHECK(scene.backgrounds.front().texture == visual.handles().at("sky").texture);
    CHECK(scene.backgrounds.back().tint[3] == .5F);
    write(fixture.root / "assets" / "pixel.rgba", "bad");
    CHECK_FALSE(live.reload("mock-arena", mock3DGame));
    CHECK(live.active()->handles().size() == 2);
}

TEST_CASE("directional sprite mapping uses game animation aliases and keeps per-object overrides") {
    ProfileManager manager(shipped);
    const auto profile = manager.prepare("arena-retro");
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    ProfilePresentation presentation(profile, {{"robots", {7}}}, &atlas, 7);
    Mock3D arena;
    startArena(arena);
    auto frame = arena.decode().value();
    auto& pilot = frame.objects.front();
    REQUIRE(pilot.actor);
    pilot.actor->action = ActorAction::attack;
    pilot.animation = AnimationState{"unrecognized-decoder-label", 0};
    presentation.advance(frame, view);
    ArenaPresentation base(&atlas, 7);
    auto settings = profile->arena;
    const auto& themed = base.compose(frame, frame, 1, view, profile->presentation, settings, &presentation);
    const auto sprite = std::ranges::find(themed.sprites, pilot.id, &SpriteInstance::source);
    REQUIRE(sprite != themed.sprites.end());
    CHECK(sprite->clip == "attack");
    CHECK(sprite->directionCount > 1);
    settings.spriteOverrides[*pilot.id] = false;
    const auto& overridden = base.compose(frame, frame, 1, view, profile->presentation, settings, &presentation);
    CHECK(std::ranges::find(overridden.sprites, pilot.id, &SpriteInstance::source) == overridden.sprites.end());
    CHECK(std::ranges::find(overridden.meshes, pilot.id, &MeshInstance::source) != overridden.meshes.end());
}

TEST_CASE("switching and reloading themes during an arena replay leaves the authoritative state identical") {
    const auto atlas = loadSpriteAtlas(MRR_TEST_ATLAS);
    FakeRenderer renderer;
    ProfileRuntime profiles(shipped, renderer, &atlas, 100);
    ArenaPresentation presentation(&atlas, 100);
    CameraRig rig;
    ArenaCamera follow;
    auto layout = demoArena();
    layout.checkpoint = Vec3{0, 0, 7.6F};
    layout.controlSwitch = Vec3{0, 0, 8.F};
    Mock3D live(layout), reference(layout);
    startArena(live);
    startArena(reference);
    auto previous = live.decode().value();
    bool collected = false, checkpoint = false, projectiles = false, gate = false, tookDamage = false;
    const std::array ids{"arena-original", "arena-retro", "arena-hybrid"};
    for (unsigned tick = 0; tick < 210; ++tick) {
        if (tick % 31 == 0) { REQUIRE(profiles.activate(ids[(tick / 31) % ids.size()], "mock-arena", mock3DGame)); }
        if (tick == 75) { REQUIRE(profiles.reload("mock-arena", mock3DGame)); }
        if (tick == 101) { CHECK_FALSE(profiles.activate("invalid", "mock-arena", mock3DGame)); }
        const InputState input{.jumpPressed = tick == 69, .moveX = tick > 70 ? .65F : 0.F, .moveZ = -.75F,
            .run = tick < 68, .attackPressed = tick % 23 == 15, .shootPressed = tick % 19 == 11, .interactPressed = tick == 8};
        for (auto* arena : {&live, &reference}) {
            REQUIRE(arena->setInput(input) == EmulatorResult<>{});
            REQUIRE(arena->stepFrame() == EmulatorResult<>{});
        }
        const auto current = live.decode().value();
        auto& appearance = *profiles.active();
        const auto& profile = appearance.profile();
        follow.advance(current, profile.arenaCamera, 1.F / 60.F);
        const auto camera = follow.resolve(rig, profile.camera, profile.arenaCamera, previous, current, .5F);
        appearance.advance(current, camera);
        presentation.advance(current, camera, &appearance);
        const auto count = presentation.effectCount();
        presentation.advance(current, camera, &appearance);
        CHECK(presentation.effectCount() == count);
        presentation.compose(previous, current, .5F, camera, profile.presentation, profile.arena, &appearance);
        const auto actual = live.decode().value(), expected = reference.decode().value();
        CHECK(actual.number == expected.number);
        CHECK(actual.simulationSeconds == expected.simulationSeconds);
        REQUIRE(actual.player);
        REQUIRE(expected.player);
        const auto player = [](const PlayerState& p) { return std::tie(p.object, p.grounded, p.collectibles); };
        CHECK(player(*actual.player) == player(*expected.player));
        const auto world = [](const WorldState& w) {
            return std::tie(w.checkpointReached, w.gateOpen, w.collisionContacts, w.activeProjectiles);
        };
        REQUIRE(actual.world);
        REQUIRE(expected.world);
        CHECK(world(*actual.world) == world(*expected.world));
        REQUIRE(actual.world->terrain->size() == expected.world->terrain->size());
        for (std::size_t i = 0; i < actual.world->terrain->size(); ++i) {
            CHECK(actual.world->terrain->at(i).bounds == expected.world->terrain->at(i).bounds);
            CHECK(actual.world->terrain->at(i).kind == expected.world->terrain->at(i).kind);
        }
        REQUIRE(actual.objects.size() == expected.objects.size());
        for (std::size_t i = 0; i < actual.objects.size(); ++i) {
            const auto& a = actual.objects[i];
            const auto& b = expected.objects[i];
            const auto entity = [](const ObjectState& o) {
                return std::tie(o.id, o.type, o.transform.position, o.transform.rotation, o.transform.scale,
                    o.velocity, o.visible, o.trigger, o.poseRevision);
            };
            CHECK(entity(a) == entity(b));
            REQUIRE(a.actor.has_value() == b.actor.has_value());
            if (a.actor) {
                const auto actor = [](const ActorState& s) {
                    return std::tie(s.kind, s.action, s.ai, s.health, s.maxHealth, s.grounded, s.surfaceBelow, s.bounds, s.attackBounds);
                };
                CHECK(actor(*a.actor) == actor(*b.actor));
            }
            REQUIRE(a.animation.has_value() == b.animation.has_value());
            if (a.animation) {
                CHECK(a.animation->clip == b.animation->clip);
                CHECK(a.animation->seconds == b.animation->seconds);
            }
        }
        REQUIRE(actual.events.size() == expected.events.size());
        for (std::size_t i = 0; i < actual.events.size(); ++i) {
            const auto event = [](const GameplayEvent& e) { return std::tie(e.id, e.type, e.object, e.target, e.position); };
            CHECK(event(actual.events[i]) == event(expected.events[i]));
            tookDamage |= actual.events[i].type == GameplayEventType::damage;
        }
        collected |= actual.player->collectibles > 0;
        checkpoint |= actual.world->checkpointReached;
        projectiles |= actual.world->activeProjectiles > 0;
        gate |= actual.world->gateOpen;
        previous = current;
    }
    CHECK(collected);
    CHECK(checkpoint);
    CHECK(projectiles);
    CHECK(gate);
    CHECK(tookDamage);
}

} // namespace
} // namespace mrr
