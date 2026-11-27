// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>
#include <ModernRetro3dRenderer/SpriteBaker.hpp>
#include <algorithm>
#include <ModernRetro3dRenderer/ReconstructionProject.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <ModernRetro3dRenderer/ProfilePresentation.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <chrono>
#include <iostream>

using namespace mrr;
using namespace mrr::reconstruction;
namespace {
Observation sample(std::uint64_t frame) {
    Observation o;
    o.context = {"fixture", "original-test", std::string(64, '0'), "1", "deterministic"};
    o.frame = frame;
    return o;
}
SpriteSample sprite(std::string id, float x, float y, unsigned palette = 0) {
    SpriteSample s;
    s.source = std::move(id);
    s.bounds = {{x, y, 0}, {x + 8, y + 8, 0}};
    s.palette = palette;
    s.signature.exact = 23;
    s.signature.paletteIndependent = 42;
    return s;
}
MeshData triangle(float size = 1) {
    MeshData m;
    m.vertices = {{{0, 0, 0}, {0, 0, 1}, {0, 0}}, {{size, 0, 0}, {0, 0, 1}, {1, 0}}, {{0, size, 0}, {0, 0, 1}, {0, 1}}};
    m.indices = {0, 1, 2};
    return m;
}
} // namespace
TEST_CASE("Image descriptors separate exact content from palette-independent silhouettes") {
    RgbaImage image{8, 8, std::vector<std::uint8_t>(8 * 8 * 4, 0)};
    for (unsigned y = 2; y < 6; ++y)
        for (unsigned x = 1; x < 7; ++x) {
            const auto at = (y * 8 + x) * 4;
            image.rgba[at] = 200;
            image.rgba[at + 3] = 255;
        }
    const auto a = imageSignature(image);
    auto recolored = image;
    for (unsigned i = 0; i < recolored.rgba.size(); i += 4)
        if (recolored.rgba[i + 3]) {
            recolored.rgba[i] = 0;
            recolored.rgba[i + 1] = 150;
        }
    const auto b = imageSignature(recolored);
    CHECK(a.exact != b.exact);
    CHECK(a.paletteIndependent == b.paletteIndependent);
    image.rgba[0] = 123;
    CHECK(imageSignature(image).exact == a.exact);
    image.rgba.pop_back();
    CHECK_THROWS(imageSignature(image));
}
TEST_CASE("Complete sprite descriptors distinguish lower tiles and orient the entire source image") {
    GraphicsFrameState frame;
    frame.number = 1;
    PatternBank bank{0, 2, TileEncoding::nesPlanar, std::vector<std::byte>(64)};
    // Both upper tiles are identical. Only the lower tile's rightmost pixel differs.
    bank.bytes[16] = std::byte{1};
    bank.bytes[48] = std::byte{2};
    frame.patterns.push_back(bank);
    SpritePrimitive a;
    a.width = 8; a.height = 16; a.patternRowStride = 1;
    auto b = a; b.slot = 1; b.pattern = 2; b.x = 32;
    frame.sprites = {a, b};
    const auto image = spritePatternImage(frame, a);
    REQUIRE(image);
    CHECK(image->indices.size() == 128);
    CHECK(image->indices[8 * 8 + 7] == 1);
    CHECK(std::ranges::count(image->indices, 1) == 1);
    const auto observation = observe2D(sample(1).context, frame);
    REQUIRE(observation.sprites.size() == 2);
    CHECK(observation.sprites[0].signature.bytes == 8 * 16 * 4);
    CHECK(observation.sprites[0].signatureCoverage == SpriteSignatureCoverage::complete);
    CHECK(observation.sprites[0].signature.exact != observation.sprites[1].signature.exact);
    CHECK(bank.pixels(0) == bank.pixels(2));
    a.flipX = a.flipY = true;
    const auto flipped = spritePatternImage(frame, a);
    REQUIRE(flipped);
    CHECK(flipped->indices[7 * 8] == 1);
    CHECK(std::ranges::count(flipped->indices, 1) == 1);
}

TEST_CASE("Only complete fully transparent sprite images are omitted from recognition") {
    GraphicsFrameState frame;
    frame.number=1;
    PatternBank bank{0,2,TileEncoding::nesPlanar,std::vector<std::byte>(32)};
    bank.bytes[16]=std::byte{0x80}; // Empty upper tile with a nonempty lower tile.
    frame.patterns.push_back(bank);
    SpritePrimitive tall;
    tall.width=8; tall.height=16; tall.patternRowStride=1;
    auto empty=tall; empty.slot=1; empty.height=8;
    auto unknown=tall; unknown.slot=2; unknown.width=16; unknown.patternRowStride=0;
    frame.sprites={tall,empty,unknown};
    const auto before=frame.patterns[0].bytes;
    const auto observed=observe2D(sample(1).context,frame);
    CHECK(observed.transparentSprites==1);
    REQUIRE(observed.sprites.size()==2);
    CHECK(observed.sprites[0].source=="sprite/0");
    CHECK(observed.sprites[0].signatureCoverage==SpriteSignatureCoverage::complete);
    CHECK(observed.sprites[1].source=="sprite/2");
    CHECK(observed.sprites[1].signatureCoverage==SpriteSignatureCoverage::firstTile);
    CHECK(frame.sprites.size()==3);
    CHECK(frame.patterns[0].bytes==before);
}
TEST_CASE("Sprite pattern sampling rejects incomplete and ambiguous layouts without claiming complete signatures") {
    GraphicsFrameState frame;
    frame.number = 1;
    frame.patterns.push_back({0, 2, TileEncoding::nesPlanar, std::vector<std::byte>(16)});
    SpritePrimitive sprite;
    sprite.width = 8; sprite.height = 16;
    CHECK_FALSE(spritePatternImage(frame, sprite));
    sprite.patternRowStride = 1;
    CHECK_FALSE(spritePatternImage(frame, sprite)); // Required lower tile is missing.
    frame.sprites = {sprite};
    const auto observation = observe2D(sample(1).context, frame);
    REQUIRE(observation.sprites.size() == 1);
    CHECK(observation.sprites[0].signatureCoverage == SpriteSignatureCoverage::firstTile);
    const auto groups = groupSprites(std::span(&observation, 1));
    REQUIRE(groups.size() == 1);
    CHECK(std::ranges::any_of(groups[0].evidence.reasons, [](const auto& s) { return s.find("partial first-tile") != std::string::npos; }));
    sprite.height = 8;
    REQUIRE(spritePatternImage(frame, sprite));
    frame.patterns.push_back(frame.patterns[0]);
    CHECK_FALSE(spritePatternImage(frame, sprite));
    frame.patterns.pop_back();
    sprite.width = 16;
    CHECK_FALSE(spritePatternImage(frame, sprite)); // Row stride narrower than sprite.
    sprite.width = 8; sprite.height = 0;
    CHECK_FALSE(spritePatternImage(frame, sprite));
    sprite.height = 129;
    CHECK_FALSE(spritePatternImage(frame, sprite));
    sprite.height = 8; sprite.pattern = UINT32_MAX;
    CHECK_FALSE(spritePatternImage(frame, sprite));
    sprite.pattern = 0; sprite.affine = GraphicsTransform{};
    CHECK_FALSE(spritePatternImage(frame, sprite));
    frame.patterns.clear(); frame.sprites = {sprite};
    CHECK(observe2D(sample(1).context, frame).sprites[0].signatureCoverage == SpriteSignatureCoverage::unavailable);
}
TEST_CASE("Signature registry preserves collisions and merges actual descriptor duplicates") {
    SignatureDatabase database;
    SignatureRecord a;
    a.id = "a";
    a.kind = "tile";
    a.signature.exact = 123;
    a.signature.secondary = 99;
    a.signature.witness = {1};
    database.insert(a);
    auto duplicate = a;
    duplicate.id = "a-copy";
    CHECK(database.insert(duplicate).occurrences == 2);
    auto collision = a;
    collision.id = "collision";
    collision.signature.witness = {2};
    CHECK(database.insert(collision).collision);
    CHECK(database.records().size() == 2);
    CHECK(database.records()[0].collision);
    CHECK(database.lookup(a.signature).size() == 1);
}
TEST_CASE("Composite sprite grouping requires coherent history and reports overlapping alternatives") {
    std::vector<Observation> history;
    for (unsigned frame = 1; frame <= 4; ++frame) {
        auto o = sample(frame);
        o.sprites = {sprite("a", float(frame), 0), sprite("b", float(frame) + 8, 0), sprite("c", float(frame), 8),
                     sprite("d", float(frame) + 8, 8), sprite("enemy", 80 - float(frame), 0)};
        history.push_back(o);
    }
    const auto groups = groupSprites(history);
    REQUIRE(groups.size() == 2);
    CHECK(groups[0].members.size() == 4);
    CHECK_FALSE(groups[0].ambiguous);
    CHECK(groups[0].bounds.max.x - groups[0].bounds.min.x == 16);
    CHECK(groups[0].evidence.status == Status::suggested);
    auto overlap = sample(1);
    overlap.sprites = {sprite("same-1", 0, 0), sprite("same-2", 0, 0)};
    const auto ambiguous = groupSprites(std::span(&overlap, 1));
    REQUIRE(ambiguous.size() == 2);
    CHECK(ambiguous[0].ambiguous);
    CHECK(ambiguous[1].ambiguous);
    std::stop_source stop;
    stop.request_stop();
    CHECK(groupSprites(history, {}, {}, stop.get_token()).empty());
}
TEST_CASE("Visual tracking handles temporary absence and preserves duplicate-instance ambiguity") {
    VisualTracker tracker;
    auto o = sample(1);
    o.sprites = {sprite("a", 0, 0)};
    tracker.update(o, groupSprites(std::span(&o, 1)));
    REQUIRE(tracker.tracks().size() == 1);
    const auto id = tracker.tracks()[0].track.id;
    o.frame = 2;
    o.sprites[0].bounds = {{1, 0, 0}, {9, 8, 0}};
    tracker.update(o, groupSprites(std::span(&o, 1)));
    CHECK(tracker.tracks()[0].track.id == id);
    o.frame = 3;
    tracker.update(o, {});
    o.frame = 4;
    tracker.update(o, groupSprites(std::span(&o, 1)));
    CHECK(tracker.tracks()[0].track.id == id);
    CHECK_FALSE(tracker.tracks()[0].track.removed);
    for (unsigned i = 5; i < 10; ++i) {
        o.frame = i;
        tracker.update(o, {});
    }
    CHECK(tracker.tracks()[0].track.removed);
    o.frame = 10;
    tracker.update(o, groupSprites(std::span(&o, 1)));
    CHECK(tracker.tracks().size() == 2);
}
TEST_CASE("M16 grouping cannot bridge distinct verified objects through unlabelled parts") {
    auto o = sample(1);
    o.sprites = {sprite("actor-a", 0, 0), sprite("unlabelled", 8, 0), sprite("actor-b", 16, 0)};
    o.sprites[0].verifiedObject = 1;
    o.sprites[2].verifiedObject = 2;
    const auto groups = groupSprites(std::span(&o, 1));
    CHECK(groups.size() >= 2);
    for (const auto& group : groups) {
        const bool hasA = std::ranges::find(group.members, "actor-a") != group.members.end();
        const bool hasB = std::ranges::find(group.members, "actor-b") != group.members.end();
        CHECK_FALSE((hasA && hasB));
    }
}
TEST_CASE("M16 retired verified visual tracks are untracked rather than verified") {
    auto o = sample(1);
    auto s = sprite("a", 0, 0);
    s.verifiedObject = 7;
    o.sprites = {s};
    VisualTracker tracker;
    tracker.update(o, groupSprites(std::span(&o, 1)));
    o.frame = 2;
    tracker.update(o, {}, 32, 0);
    REQUIRE(tracker.tracks().size() == 1);
    REQUIRE(tracker.tracks()[0].track.removed);
    CHECK(tracker.tracks()[0].identity == Identity::untracked);
}
TEST_CASE("M16 visual continuity does not cross content or explicit scene boundaries") {
    auto o = sample(1);
    o.scene = "first-room";
    o.sprites = {sprite("slot-reused", 0, 0)};
    VisualTracker tracker;
    tracker.update(o, groupSprites(std::span(&o, 1)));
    o.frame = 2;
    o.scene = "second-room";
    tracker.update(o, groupSprites(std::span(&o, 1)));
    REQUIRE(tracker.tracks().size() == 1);
    CHECK(tracker.tracks()[0].track.first == 2);
    o.context.romHash = std::string(64, '1');
    o.frame = 3;
    tracker.update(o, groupSprites(std::span(&o, 1)));
    REQUIRE(tracker.tracks().size() == 1);
    CHECK(tracker.tracks()[0].track.first == 3);
}
TEST_CASE("Topology descriptors ignore ordering and scale while keeping dimensions explicit") {
    auto m = triangle();
    const auto a = geometrySignature(m);
    std::reverse(m.indices.begin(), m.indices.end());
    CHECK(geometrySignature(m).topology == a.topology);
    const auto b = geometrySignature(triangle(2));
    CHECK(b.topology == a.topology);
    CHECK(b.dimensions != a.dimensions);
    m.indices[0] = 99;
    CHECK_THROWS(geometrySignature(m));
}
TEST_CASE("Geometry classification preserves supported transforms and screen-only limits") {
    std::vector<Observation> history;
    for (unsigned i = 0; i < 3; ++i) {
        auto o = sample(i + 1);
        auto g = std::make_shared<Graphics3DFrame>();
        g->sourceFrame = i + 1;
        g->confidence = GraphicsConfidence::verified;
        GeometryDraw d;
        d.geometry = "original";
        d.mesh = triangle();
        d.model.position = {0, 0, 0};
        g->draws.push_back(d);
        d.geometry = "moving";
        d.model.position = {float(i), 4, 0};
        g->draws.push_back(d);
        SourcePrimitive p;
        p.vertexCount = 3;
        p.positions = {Vec2{1, 2}, Vec2{3, 2}, Vec2{1, 5}};
        g->primitives.push_back(p);
        o.geometry = g;
        history.push_back(o);
    }
    const auto clusters = clusterGeometry(history);
    REQUIRE(clusters.size() == 3);
    CHECK(clusters[0].classification == GeometryClass::repeatedProp);
    CHECK(clusters[0].staticObserved);
    CHECK(clusters[1].movingObserved);
    CHECK(clusters[1].classification == GeometryClass::movingRigid);
    CHECK(clusters[2].space == CoordinateSpace::screen);
    CHECK(clusters[2].evidence.status == Status::unsupported);
}

TEST_CASE("Asset metadata and ranked suggestions retain alternatives, missing clips and licenses") {
    AssetLibrary library;
    AssetMetadata a;
    a.id = "original-robot";
    a.author = "Project";
    a.license = "MIT";
    a.kind = AssetKind::atlas;
    a.source = "builtin:demo-robots";
    a.actor = "arenaPlayer";
    a.directions = 8;
    a.animations = {"idle", "walk"};
    a.tags = {"robot", "player"};
    a.verifiedType = ObjectType::player;
    library.add(a);
    a.id = "alternative";
    library.add(a);
    a.id = "missing";
    a.file = "missing.json";
    library.add(a);
    AssetQuery q;
    q.license = "MIT";
    q.animations = {"walk"};
    CHECK(library.search(q).size() == 3);
    const auto copy = AssetLibrary::parse(library.serialize());
    CHECK(copy.assets().size() == 3);
    MatchSource source;
    source.key = "object/1";
    source.desired = AssetKind::sprite;
    source.tags = {"robot"};
    source.animations = {"walk"};
    source.directions = 8;
    source.verifiedType = ObjectType::player;
    const auto matches = matchAssets(source, library);
    REQUIRE(matches.size() == 3);
    CHECK(matches[0].ambiguous);
    CHECK(matches[0].evidence.status == Status::suggested);
    CHECK(matches.back().evidence.status == Status::unsupported);
    CHECK_FALSE(matches.back().missing.empty());
    source.animations = {"attack"};
    CHECK_FALSE(matchAssets(source, library)[0].missing.empty());
    a.id = "unsafe";
    a.file = "../escape.json";
    CHECK_THROWS(library.add(a));
}
TEST_CASE("Review precedence, sticky rejection, lock, restore and persistence are explicit") {
    ReviewLedger ledger;
    Correction c;
    c.key = "object/1";
    c.asset = "robot";
    c.author = "Developer";
    c.notes = "Compared held-out source frames";
    c.status = Status::accepted;
    c.priority = Priority::verifiedUser;
    c.locked = true;
    ledger.set(c);
    auto suggestion = c;
    suggestion.asset = "other";
    suggestion.priority = Priority::suggestion;
    CHECK_THROWS(ledger.set(suggestion));
    c.status = Status::rejected;
    c.locked = false;
    ledger.set(c, true);
    CHECK_THROWS(ledger.set(suggestion));
    auto copy = ReviewLedger::parse(ledger.serialize());
    CHECK(copy.find(c.key)->status == Status::rejected);
    CHECK(copy.restore(c.key));
    CHECK(copy.find(c.key)->status == Status::accepted);
    CHECK(copy.find(c.key)->locked);
}
TEST_CASE("Rule packs produce reviewed geometry, connected regions, authored depth and reusable caches") {
    auto o = sample(1);
    o.scene = "validation-A";
    o.camera = CameraState{{0, 0, 10}, {}, Projection::orthographic};
    o.maps = {{{0, 0, 0}, {1, 1, 1}, 4, 3, {1, 1, 1, 1, 0, 2, 2, 0, 0, 0, 0, 0}}};
    const auto proposed = classifyTiles(o);
    REQUIRE_FALSE(proposed.empty());
    CHECK_FALSE(proposed[0].collisionVerified);
    RulePack pack;
    pack.author = "Project";
    EnvironmentRule ground;
    ground.id = "stone-ground";
    ground.category = TileCategory::ground;
    ground.tiles = {1};
    ground.depth = 3;
    ground.evidence.status = Status::accepted;
    ground.evidence.author = "Developer";
    ground.evidence.notes = "Verified controlled fixture layout";
    pack.rules.push_back(ground);
    auto platform = ground;
    platform.id = "platform";
    platform.category = TileCategory::platform;
    platform.tiles = {2};
    platform.thickness = .25F;
    pack.rules.push_back(platform);
    pack = parseRulePack(serializeRulePack(pack));
    SceneReconstructor engine;
    const auto initial = engine.update(o, pack);
    REQUIRE(initial.modules.size() == 2);
    CHECK(initial.modules[0].cells == 4);
    CHECK(initial.modules[0].transform.scale.z == 3);
    CHECK(initial.modules[1].transform.scale.y == .25F);
    CHECK(initial.modules[0].edges > 0);
    CHECK(initial.unknown == 6);
    auto conflicting=pack;auto competing=ground;competing.id="overlapping-second-ground";competing.depth=9;conflicting.rules.push_back(competing);
    CHECK(ruleConflicts(conflicting).size()==1);SceneReconstructor conflictEngine;const auto conflictScene=conflictEngine.update(o,conflicting);
    CHECK(std::ranges::any_of(conflictScene.issues,[](const auto& issue){return issue.starts_with("Overlapping environment rules");}));
    CHECK(conflictScene.modules.front().transform.scale.z==3); // Existing first accepted rule precedence is preserved.
    o.frame = 2;
    o.maps[0].scrollOffset = {-2, 0, 0};
    const auto scrolled = engine.update(o, pack);
    CHECK(scrolled.rebuilt == 0);
    CHECK(scrolled.reused == 1);
    CHECK(scrolled.modules[0].transform.position.x == initial.modules[0].transform.position.x - 2);
    o.frame = 3;
    o.scene = "held-out-B";
    const auto reusedPack = engine.update(o, pack);
    CHECK(reusedPack.rebuilt == 1);
    CHECK(reusedPack.modules.size() == 2);
    o.camera.reset();
    CHECK(engine.update(o, pack).modules.empty());
}
TEST_CASE("Unsupported slopes and unreviewed classifications do not become runtime geometry") {
    auto o = sample(1);
    o.camera = CameraState{{0, 0, 10}, {}};
    o.maps = {{{}, {1, 1, 1}, 1, 1, {1}}};
    RulePack pack;
    pack.author = "Project";
    EnvironmentRule rule;
    rule.id = "slope";
    rule.category = TileCategory::slope;
    rule.tiles = {1};
    rule.slopeRise = 1;
    rule.evidence.status = Status::accepted;
    rule.evidence.author = "Developer";
    rule.evidence.notes = "Appearance only";
    pack.rules.push_back(rule);
    SceneReconstructor engine;
    CHECK(engine.update(o, pack).modules.empty());
    pack.rules[0].evidence.status = Status::verified;
    pack.rules[0].evidence.memory = {"independent original fixture contact observations"};
    CHECK(engine.update(o, pack).modules.size() == 1);
    CHECK_NOTHROW(geometrySignature(slopeModule()));
    pack.rules[0].depth = -1;
    CHECK_THROWS(parseRulePack(serializeRulePack(pack)));
}

TEST_CASE("Baking supports 4/8/16 directions with stable pivots, transparency and reproducible timing") {
    const auto model = originalRobotModel();
    for (unsigned directions : {4U, 8U, 16U}) {
        BakeSettings settings;
        settings.directions = directions;
        settings.frames = 2;
        settings.resolution = 24;
        settings.clips = {"walk"};
        settings.durationMs = 301;
        const auto bake = bakeSprites(model, settings);
        REQUIRE_FALSE(bake.cancelled);
        CHECK(bake.atlas.frames.size() == directions * 2);
        const auto &actor = bake.atlas.actors.at(model.id);
        CHECK(actor.pivot.x == doctest::Approx(.5));
        CHECK(actor.pivot.y > 0.5F);
        CHECK(actor.pivot.y < 1);
        CHECK(actor.clips.at("walk").directions.size() == directions);
        CHECK(actor.clips.at("walk").directions[0].frames[0].durationMs +
                  actor.clips.at("walk").directions[0].frames[1].durationMs ==
              301);
        unsigned opaque{}, transparent{};
        for (std::size_t i = 3; i < bake.image.rgba.size(); i += 4) {
            if (bake.image.rgba[i])
                ++opaque;
            else
                ++transparent;
        }
        CHECK(opaque > 0);
        CHECK(transparent > 0);
        CHECK(bakeSprites(model, settings).image.rgba == bake.image.rgba);
        for (const auto &rectangle : bake.atlas.frames) {
            for (unsigned x = 0; x < rectangle.width; ++x) {
                CHECK(bake.image.rgba[(std::size_t(rectangle.y) * bake.image.width + rectangle.x + x) * 4 + 3] == 0);
                CHECK(bake.image
                          .rgba[(std::size_t(rectangle.y + rectangle.height - 1) * bake.image.width + rectangle.x + x) *
                                    4 +
                                3] == 0);
            }
        }
    }
}
TEST_CASE("Sprite baking checks unavailable animations, processing limits, cancellation and source persistence") {
    const auto model = originalRobotModel();
    const auto restored = parseModel(serializeModel(model));
    CHECK(restored.clips.size() == 3);
    BakeSettings settings;
    settings.resolution = 16;
    settings.frames = 1;
    settings.clips = {"idle"};
    settings.pixels.upscale = 2;
    settings.pixels.levels = 4;
    settings.pixels.dither = true;
    settings.pixels.palette = {{{0, 0, 0}}, {{255, 255, 255}}, {{255, 80, 0}}};
    const auto baked = bakeSprites(restored, settings);
    CHECK(baked.atlas.frames[0].width == 32);
    std::stop_source stop;
    stop.request_stop();
    CHECK(bakeSprites(model, settings, stop.get_token()).cancelled);
    settings.clips = {"invented-skeletal-walk"};
    CHECK_THROWS(bakeSprites(model, settings));
    settings.clips = {"idle"};
    settings.resolution = 4096;
    CHECK_THROWS(bakeSprites(model, settings));
}
TEST_CASE("Baked native atlas and transparent TGA export safely round trip") {
    const auto root = std::filesystem::absolute("out/reconstruction-bake-tests");
    std::filesystem::create_directories(root);
    const auto model = originalRobotModel();
    BakeSettings settings;
    settings.frames = 1;
    settings.resolution = 16;
    settings.clips = {"idle"};
    const auto baked = bakeSprites(model, settings);
    CHECK_NOTHROW(exportSprites(root, "assets/original", baked));
    const auto atlas = loadSpriteAtlas(root / "assets/original.json");
    CHECK(atlas.texture.filename() == "original.rgba");
    CHECK(std::filesystem::file_size(root / "assets/original.rgba") == baked.image.rgba.size());
    CHECK(std::filesystem::file_size(root / "assets/original.tga") == 18 + baked.image.rgba.size());
    CHECK_THROWS(exportSprites(root, "../escape", baked));
    CHECK_THROWS(exportSprites(root, "unsafe.exe", baked));
}
TEST_CASE("Empty optional descriptors cannot match every registry record") {
    SignatureDatabase db;
    SignatureRecord a;
    a.id = "shape";
    a.kind = "mesh";
    a.signature = geometrySignature(triangle());
    db.insert(a);
    CHECK(db.lookup({}, false).empty());
    auto o = sample(1);
    o.sprites = {sprite("a", 0, 0)};
    CHECK(observationBytes(o) >= sizeof(Observation) + sizeof(SpriteSample));
}
TEST_CASE("Reviewed profiles export builtins, materials, animation controls and sticky rejected fallbacks") {
    using Json = nlohmann::json;
    const auto file = std::filesystem::path(MRR_TEST_PROFILES) / "visuals/signal-yard-hybrid.json";
    std::ifstream input(file);
    REQUIRE(input.good());
    const auto base = Json::parse(input).dump();
    AssetLibrary library;
    AssetMetadata a;
    a.id = "stone";
    a.author = "Project";
    a.license = "MIT";
    a.source = "builtin:box";
    library.add(a);
    AssetMetadata mat = a;
    mat.id = "rust";
    mat.kind = AssetKind::material;
    mat.material = Material{{.7F, .2F, .1F}};
    library.add(mat);
    AssetMetadata spriteAsset = a;
    spriteAsset.id = "robots";
    spriteAsset.kind = AssetKind::atlas;
    spriteAsset.source = "builtin:demo-robots";
    spriteAsset.actor = "player";
    spriteAsset.directions = 8;
    spriteAsset.animations = {"idle", "walk"};
    library.add(spriteAsset);
    std::vector<MatchSource> sources(4);
    for (unsigned i = 0; i < sources.size(); ++i) {
        sources[i].key = "object/" + std::to_string(i + 1);
    }
    sources[2].animations = {"run"};
    ReviewLedger review;
    review.set({"object/1", "stone", "", "", "", "Reviewed original geometry", "Project", Status::accepted,
                Priority::verifiedUser, true});
    review.set({"object/2", "rust", "", "", "", "Reviewed material", "Project", Status::accepted});
    Correction animation{"object/3", "robots",        "", "walk", "", "Reviewed available walk sequence",
                         "Project",  Status::accepted};
    animation.animationRate = .75F;
    animation.directions = 4;
    animation.fallbackClip = "idle";
    review.set(animation);
    review.set({"object/4", "stone", "", "", "", "Incorrect geometry", "Project", Status::rejected});
    const auto generated = generateProfile(base, "reviewed-test", sources, library, review);
    const auto json = Json::parse(generated.json);
    REQUIRE(json.at("reconstruction").at("mappings").size() == 3);
    CHECK(generated.unresolved.size() == 1);
    CHECK(json.at("rules").back().at("appearance").at("anchor") == "native-feet");
    CHECK(json.at("rules").back().at("appearance").at("fallbackClip") == "idle");
    CHECK(json.at("rules").back().at("appearance").at("aliases")[0].at("to") == "walk");
    CHECK(json.at("rules").at(json.at("rules").size() - 3).at("appearance").at("primitive") == "box");
    CHECK_NOTHROW(validateProfileSpec(json.at("reconstruction").dump()));
    CHECK(ReviewLedger::parse(review.serialize()).find("object/3")->animationRate == doctest::Approx(.75));
    animation.animation = "not-available";
    review.set(animation, true);
    CHECK_THROWS(generateProfile(base, "invalid-clip", sources, library, review));
    sources.push_back(sources[0]);
    CHECK_THROWS(generateProfile(base, "duplicate-source", sources, library, review));
    auto bad = json.at("reconstruction");
    bad["rulePack"] = "../escape.json";
    CHECK_THROWS(validateProfileSpec(bad.dump()));
}
TEST_CASE("ROM-scoped reconstruction projects preserve reviewed corrections and reject foreign evidence") {
    Project project;
    project.context = sample(1).context;
    project.rules.author = "Project";
    project.review.set({"sprite/2", "", "group/test", "", "", "Reviewed sprite grouping", "Project", Status::accepted});
    const auto source = serializeProject(project);
    const auto parsed = parseProject(source, project.context, {});
    REQUIRE(parsed.review.find("sprite/2"));
    auto foreign = project.context;
    foreign.romHash = std::string(64, '1');
    CHECK_THROWS(parseProject(source, foreign, {}));
    auto j = nlohmann::json::parse(source);
    j["unexpected"] = true;
    CHECK_THROWS(parseProject(j.dump(), project.context, {}));
}
namespace {
struct CacheRenderer final : IRenderer {
    unsigned meshUploads{}, textureUploads{}, meshReleases{}, textureReleases{};
    void resize() noexcept override {}
    bool render(const RenderScene &, const Overlay &, RgbaImage *) override {
        return true;
    }
    TextureId uploadSpriteTexture(const RgbaImage &) override {
        return ++textureUploads;
    }
    void releaseSpriteTexture(TextureId) override {
        ++textureReleases;
    }
    MeshId uploadMesh(const MeshData &) override {
        return ++meshUploads;
    }
    void releaseMesh(MeshId) override {
        ++meshReleases;
    }
    std::uint64_t atlasPreview(TextureId) const noexcept override {
        return 0;
    }
    std::optional<double> gpuFrameMilliseconds() const noexcept override {
        return {};
    }
    std::string_view deviceName() const noexcept override {
        return "test";
    }
    bool validationEnabled() const noexcept override {
        return false;
    }
};
} // namespace
TEST_CASE("Source GPU caching reuses rigid transforms and distinguishes changed content sharing a source name") {
    CacheRenderer renderer;
    {
        GeometryPresentation cache(renderer);
        Graphics3DFrame frame;
        frame.confidence = GraphicsConfidence::verified;
        GeometryDraw draw;
        draw.geometry = "reused-name";
        draw.mesh = triangle();
        draw.material = {{1, 1, 1}};
        frame.draws = {draw};
        RenderScene scene;
        cache.append(scene, frame);
        REQUIRE(scene.meshes.size() == 1);
        const auto first = scene.meshes[0].mesh;
        frame.draws[0].model.position.x = 3;
        scene.meshes.clear();
        cache.append(scene, frame);
        CHECK(renderer.meshUploads == 1);
        CHECK(scene.meshes[0].transform.position.x == 3);
        frame.draws.push_back(draw);
        frame.draws.back().mesh.vertices[1].position.x = 2;
        scene.meshes.clear();
        cache.append(scene, frame);
        REQUIRE(scene.meshes.size() == 2);
        CHECK(scene.meshes[0].mesh == first);
        CHECK(scene.meshes[1].mesh != first);
        frame.textureIdentity = "texture";
        frame.texture = {1, 1, {255, 0, 0, 255}};
        scene.meshes.clear();
        cache.append(scene, frame);
        frame.texture.rgba[0] = 0;
        scene.meshes.clear();
        cache.append(scene, frame);
        CHECK(renderer.textureUploads == 2);
        frame.textures.push_back({"texture", {1, 1, {1, 2, 3, 255}}});
        CHECK_THROWS(cache.append(scene, frame));
        frame.confidence = GraphicsConfidence::partial;
        scene.meshes.clear();
        cache.append(scene, frame);
        CHECK(scene.meshes.empty());
    }
    CHECK(renderer.meshUploads == renderer.meshReleases);
    CHECK(renderer.textureUploads == renderer.textureReleases);
}
TEST_CASE("M16 suppression never treats absent source identity as a replacement instance") {
    CacheRenderer renderer;
    GeometryPresentation cache(renderer);
    Graphics3DFrame frame;
    frame.confidence = GraphicsConfidence::verified;
    GeometryDraw unknown, replaced, retained;
    unknown.mesh = replaced.mesh = retained.mesh = triangle();
    unknown.geometry = "shared";
    replaced.geometry = retained.geometry = "shared";
    replaced.source = 1;
    retained.source = 2;
    frame.draws = frame.sourceOrderDraws = {unknown, replaced, retained};
    const std::array<ObjectId,2> ids{0,1};
    for (bool ordered : {false,true}) {
        RenderScene scene;
        cache.append(scene, frame, ids, ordered);
        REQUIRE(scene.meshes.size() == 2);
        CHECK(scene.meshes[0].source == 0);
        CHECK(scene.meshes[1].source == 2);
    }
}
TEST_CASE("M16 duplicate decoded identities preserve source without duplicate replacements") {
    auto profile = std::make_shared<PreparedProfile>();
    Appearance appearance;
    appearance.kind = AppearanceKind::mesh;
    profile->defaults = appearance;
    ProfilePresentation presentation(profile, {}, nullptr, 0);
    FrameState frame;
    ObjectState object;
    object.id = 7;
    object.type = ObjectType::enemy;
    frame.objects = {object, object};
    RenderScene scene;
    MeshInstance native;
    native.source = 7;
    scene.meshes = {native};
    presentation.apply(scene, frame, frame, 1);
    REQUIRE(scene.meshes.size() == 1);
    CHECK(scene.meshes[0].source == 7);
    REQUIRE(presentation.replacementDecisions().size() == 2);
    CHECK(presentation.replacementDecisions()[0].action == "retain");
    CHECK(presentation.replacementDecisions()[0].reason.find("duplicate") != std::string::npos);
    frame.objects.resize(1);
    scene.meshes = {native};
    presentation.apply(scene, frame, frame, 1);
    REQUIRE(scene.meshes.size() == 1);
    REQUIRE(presentation.replacementDecisions().size() == 1);
    CHECK(presentation.replacementDecisions()[0].action == "replace");
}
TEST_CASE("Baker source roundtrip preserves opacity and CPU texture and rejects invisible outputs") {
    auto model = originalRobotModel();
    model.material.opacity = .6F;
    model.texture = RgbaImage{1, 1, {20, 40, 60, 255}};
    const auto restored = parseModel(serializeModel(model));
    CHECK(restored.material.opacity == doctest::Approx(.6));
    REQUIRE(restored.texture);
    CHECK(restored.texture->rgba == model.texture->rgba);
    BakeSettings settings;
    settings.frames = 1;
    settings.resolution = 16;
    settings.clips = {"idle"};
    settings.pixels.alphaThreshold = 1;
    CHECK(bakeSprites(restored, settings).image.rgba == bakeSprites(model, settings).image.rgba);
    model.material.opacity = 0;
    CHECK_THROWS(bakeSprites(model, settings));
    model.material.opacity = 1;
    model.clips[0].poses[0].time = .5;
    CHECK_THROWS(bakeSprites(model, settings));
}

TEST_CASE("Bounded reconstruction pipeline reports measured CPU stage distributions") {
    using Clock = std::chrono::steady_clock;
    using Json = nlohmann::json;
    std::map<std::string, std::vector<double>> timings;
    const auto measure = [&](const std::string &name, const auto &work) {
        const auto begin = Clock::now();
        work();
        timings[name].push_back(std::chrono::duration<double, std::milli>(Clock::now() - begin).count());
    };
    std::vector<Observation> history;
    for (unsigned f = 1; f <= 4; ++f) {
        auto o = sample(f);
        for (unsigned i = 0; i < 48; ++i)
            o.sprites.push_back(sprite("s" + std::to_string(i), float((i / 2) * 32 + f + (i % 2) * 8), 0));
        o.camera = CameraState{{0, 5, 20}, {}};
        o.maps = {{{}, {1, 1, 1}, 32, 16, std::vector<std::uint32_t>(512, 1)}};
        auto geometry = std::make_shared<Graphics3DFrame>();
        geometry->confidence = GraphicsConfidence::verified;
        for (unsigned i = 0; i < 24; ++i) {
            GeometryDraw d;
            d.geometry = "prop-" + std::to_string(i);
            d.source = i + 1;
            d.mesh = triangle();
            d.model.position = {float(i * 3), 0, 0};
            geometry->draws.push_back(d);
        }
        o.geometry = geometry;
        history.push_back(o);
    }
    AssetLibrary library;
    for (unsigned i = 0; i < 64; ++i) {
        AssetMetadata a;
        a.id = "asset-" + std::to_string(i);
        a.author = "Project";
        a.license = "MIT";
        a.source = "builtin:box";
        a.tags = {"prop"};
        library.add(a);
    }
    MatchSource source;
    source.key = "object/1";
    source.tags = {"prop"};
    ReviewLedger review;
    review.set({source.key, "asset-0", "", "", "", "Reviewed", "Project", Status::accepted});
    std::ifstream input(std::filesystem::path(MRR_TEST_PROFILES) / "visuals/signal-yard-hybrid.json");
    const auto base = Json::parse(input).dump();
    RulePack pack;
    pack.author = "Project";
    EnvironmentRule r;
    r.id = "floor";
    r.category = TileCategory::ground;
    r.tiles = {1};
    r.evidence.status = Status::accepted;
    r.evidence.author = "Project";
    r.evidence.notes = "Reviewed";
    pack.rules = {r};
    SceneReconstructor engine;
    VisualTracker tracker;
    std::vector<SpriteGroup> groups;
    std::vector<GeometryCluster> clusters;
    for (unsigned iteration = 0; iteration < 24; ++iteration) {
        measure("grouping", [&] { groups = groupSprites(history); });
        auto observation = history.back();
        observation.frame += iteration;
        measure("tracking", [&] { tracker.update(observation, groups); });
        measure("clustering", [&] { clusters = clusterGeometry(history); });
        measure("matching", [&] { CHECK_FALSE(matchAssets(source, library).empty()); });
        measure("classification", [&] { CHECK_FALSE(classifyTiles(observation).empty()); });
        measure(iteration ? "scene-update-cached" : "scene-generation-cold",
                [&] { CHECK(engine.update(observation, pack).modules.size() == 1); });
        measure("profile-generation", [&] {
            CHECK_FALSE(generateProfile(base, "bench", std::span(&source, 1), library, review).json.empty());
        });
    }
    BakeSettings settings;
    settings.resolution = 24;
    settings.frames = 2;
    settings.clips = {"walk"};
    for (unsigned i = 0; i < 8; ++i)
        measure("baking", [&] { CHECK(bakeSprites(originalRobotModel(), settings).image.width > 0); });
    std::cout << "M12 stage CPU milliseconds (48 sprites/4 frames, 24 draws, 64 assets, 512 cells); median,p95,p99\n";
    for (auto &[name, values] : timings) {
        std::ranges::sort(values);
        const auto percentile = [&](double p) {
            return values[std::min(values.size() - 1, std::size_t(std::ceil(p * values.size())) - 1)];
        };
        std::cout << name << ',' << percentile(.5) << ',' << percentile(.95) << ',' << percentile(.99) << '\n';
    }
    std::size_t bytes{};
    for (const auto &o : history)
        bytes += observationBytes(o);
    std::cout << "observation-storage-bytes," << bytes << "; atlas working buffer bounded separately\n";
}
TEST_CASE("Cross-draw grouping requires verified same-source connectivity in all three dimensions") {
    auto o = sample(1);
    auto geometry = std::make_shared<Graphics3DFrame>();
    geometry->confidence = GraphicsConfidence::verified;
    GeometryDraw a;
    a.source = 4;
    a.geometry = "part-a";
    a.mesh = triangle();
    GeometryDraw b = a;
    b.geometry = "part-b";
    geometry->draws = {a, b};
    o.geometry = geometry;
    auto clusters = clusterGeometry(std::span(&o, 1));
    REQUIRE(clusters.size() == 1);
    CHECK(clusters[0].draws.size() == 2);
    geometry->draws[1].model.position.z = 5;
    CHECK(clusterGeometry(std::span(&o, 1)).size() == 2);
    geometry->draws[1] = b;
    geometry->draws[1].source = 5;
    CHECK(clusterGeometry(std::span(&o, 1)).size() == 2);
    geometry->confidence = GraphicsConfidence::partial;
    CHECK(clusterGeometry(std::span(&o, 1)).size() == 2);
}
TEST_CASE("NES planar patterns preserve separate eight-row bitplanes") {
    PatternBank bank{0, 2, TileEncoding::nesPlanar, std::vector<std::byte>(16)};
    bank.bytes[0] = std::byte{0x80};
    bank.bytes[8] = std::byte{0x40};
    bank.bytes[15] = std::byte{0x01};
    const auto pixels = bank.pixels(0);
    REQUIRE(pixels);
    CHECK((*pixels)[0] == 1);
    CHECK((*pixels)[1] == 2);
    CHECK((*pixels)[63] == 2);
}
