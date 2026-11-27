// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/ArtBatch.hpp>
#include <ModernRetro3dRenderer/ArtProfileExport.hpp>
#include <ModernRetro3dRenderer/ArtTexture.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <doctest/doctest.h>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
using namespace mrr;
using namespace mrr::art;
namespace {
RgbaImage texture(unsigned w = 4, unsigned h = 4) {
    RgbaImage im{w, h, std::vector<std::uint8_t>(w * h * 4)};
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const auto i = (y * w + x) * 4;
            im.rgba[i] = std::uint8_t(x * 255 / std::max(1U, w - 1));
            im.rgba[i + 1] = std::uint8_t(y * 255 / std::max(1U, h - 1));
            im.rgba[i + 2] = 64;
            im.rgba[i + 3] = x ? 255 : 0;
        }
    return im;
}
} // namespace
TEST_CASE("profile precedence uses explicit asset then contextual scene then game then preset") {
    auto movie = parseProfile(
        R"({"version":1,"preset":"original","game":{"videoGrade":{"exposure":0.6,"saturation":0.4}}})");
    CHECK(movie->game.videoGrade->exposure == .6F);
    CHECK(profileJson(*parseProfile(profileJson(*movie))) == profileJson(*movie));
    auto p = parseProfile(
        R"({"version":1,"preset":"modern-3d","game":{"roughness":0.6},"scenes":[{"id":"cave","scene":"cave","evidence":"Verified fixture scene ID","override":{"roughness":0.8,"grade":{"saturation":0.3}},"confirmationFrames":1,"transitionSeconds":0}],"assets":{"hero":{"override":{"roughness":0.2}}}})");
    Context c;
    c.source.frame = 10;
    c.source.sceneId = "cave";
    Controller controller;
    controller.activate(p);
    CHECK(controller.advance(c).roughness == .8F);
    CHECK(controller.style().grade.saturation == .3F);
    CHECK(controller.forAsset("hero").roughness == .2F);
    CHECK(controller.forAsset("other").roughness == .8F);
    c.source.frame++;
    c.source.sceneId.reset();
    CHECK(controller.advance(c).roughness == .6F);
    CHECK(controller.style().grade.saturation == 1);
    CHECK(profileJson(*parseProfile(profileJson(*p))) == profileJson(*p));
    CHECK_THROWS(parseProfile(R"({"version":2})"));
    CHECK_THROWS(parseProfile(R"({"version":1,"saveState":true})"));
    CHECK_THROWS(parseProfile(R"({"version":1,"preset":"modern-3d","preset":"original"})"));
    CHECK_THROWS(parseProfile(R"({"version":1,"game":{"roughness":5}})"));
    CHECK_THROWS(parseProfile(
        R"({"version":1,"assets":{"hero":{"classification":{"category":"character","verified":true}}}})"));
}
TEST_CASE("contextual style guards use existing confidence regions source clocks and stable confirmations") {
    auto p = std::make_shared<Profile>();
    p->preset = "modern-3d";
    ScenePolicy r;
    r.id = "water";
    r.evidence = "Authored pool over verified fixture position";
    r.confirmationFrames = 2;
    r.transitionSeconds = 1;
    r.override.roughness = 1;
    r.conditions = {{"water", 1, 1, environment::Confidence::verified}};
    r.region = environment::Region{{{-1, -1, -1}, {1, 1, 1}}, "player"};
    p->scenes.push_back(r);
    Context c;
    c.source.sourceAvailable = true;
    c.source.worldAvailable = true;
    c.source.player = Vec3{};
    c.source.positionConfidence = environment::Confidence::verified;
    c.source.values["water"] = {1, environment::Confidence::inferred, "heuristic"};
    Controller controller;
    controller.activate(p);
    CHECK(controller.advance(c).roughness == .5F);
    c.source.values["water"].confidence = environment::Confidence::verified;
    c.source.frame = 1;
    controller.advance(c);
    controller.advance(c);
    CHECK(controller.activeRule() == "game");
    c.source.frame = 2;
    controller.advance(c);
    CHECK(controller.activeRule() == "water");
    c.source.frame = 32;
    CHECK(controller.advance(c).roughness == doctest::Approx(.75));
    c.source.paused = true;
    c.source.frame = 62;
    CHECK(controller.advance(c).roughness == doctest::Approx(.75));
    c.source.paused = false;
    CHECK(controller.advance(c).roughness == 1);
    c.source.generation++;
    c.source.frame = 0;
    controller.advance(c);
    CHECK(controller.activeRule() == "game");
    CHECK(controller.style().roughness == .5F);
    auto q = *p;
    q.scenes.push_back(r);
    q.scenes.back().id = "conflict";
    c.source.frame++;
    CHECK_FALSE(resolve(q, c).diagnostic.empty());
    CHECK(resolve(q, c).style.roughness == .5F);
}
TEST_CASE("neutral color grading and presentation exceptions preserve original values and geometry") {
    Grade neutral;
    Vec3 color{.2F, .5F, .8F};
    auto result = gradeColor(color, neutral);
    CHECK(result.x == doctest::Approx(color.x));
    CHECK(result.y == doctest::Approx(color.y));
    CHECK(result.z == doctest::Approx(color.z));
    RenderScene scene;
    scene.camera.eye = {1, 2, 3};
    MeshInstance mesh{};
    mesh.material.texture = 7;
    mesh.material.roughness = .12F;
    mesh.transform.scale = {4, 8, 2};
    scene.meshes.push_back(mesh);
    SpriteInstance sprite;
    sprite.texture = 7;
    sprite.size = {9, 11};
    sprite.pivot = {.2F, .9F};
    sprite.direction = 3;
    sprite.frame = 4;
    scene.sprites.push_back(sprite);
    auto policy = std::make_shared<Presentation>();
    policy->global = preset("modern-3d");
    policy->textures[7] = preset("original");
    scene.art = policy;
    applyPresentation(scene);
    CHECK(scene.meshes[0].material.roughness == .12F);
    CHECK(scene.sprites[0].style.filter == SpriteFilter::nearest);
    CHECK(scene.sprites[0].size == sprite.size);
    CHECK(scene.sprites[0].pivot == sprite.pivot);
    CHECK(scene.sprites[0].direction == 3);
    CHECK(scene.sprites[0].frame == 4);
    CHECK(scene.meshes[0].transform.scale == mesh.transform.scale);
    CHECK(scene.camera.eye == Vec3{1, 2, 3});
    scene.sourceView = SourceView{99, 256, 240, SourceViewMode::original};
    scene.art = policy;
    const auto graphics = scene.graphics;
    applyPresentation(scene);
    CHECK(scene.graphics == graphics);
    CHECK(scene.sourceView->texture == 99);
}
TEST_CASE("per-asset overrides remain independent when registry entries share GPU resources") {
    Patch local;
    local.roughness = .35F;
    auto isolated = applyPatch(preset("original"), local);
    CHECK(isolated.applyMaterials);
    CHECK(isolated.roughness == .35F);
    Material authored{{1, 1, 1}};
    authored.metallic = .8F;
    authored.normalScale = 2;
    applyMaterial(authored, isolated);
    CHECK(authored.metallic == .8F);
    CHECK(authored.normalScale == 2);
    local.applyMaterials = false;
    CHECK_FALSE(applyPatch(preset("original"), local).applyMaterials);
    RenderScene scene;
    MeshInstance a{}, b{};
    a.material.texture = b.material.texture = 7;
    a.artAsset = "stone";
    b.artAsset = "metal";
    scene.meshes = {a, b};
    auto policy = std::make_shared<Presentation>();
    policy->global = preset("modern-3d");
    auto stone = preset("modern-3d"), metal = stone;
    stone.roughness = .9F;
    stone.metallic = 0;
    metal.roughness = .1F;
    metal.metallic = 1;
    policy->assets["stone"] = stone;
    policy->assets["metal"] = metal;
    scene.art = policy;
    applyPresentation(scene);
    CHECK(scene.meshes[0].material.texture == scene.meshes[1].material.texture);
    CHECK(scene.meshes[0].material.roughness == .9F);
    CHECK(scene.meshes[1].material.roughness == .1F);
    CHECK(scene.meshes[0].material.metallic == 0);
    CHECK(scene.meshes[1].material.metallic == 1);
}
TEST_CASE("consistency findings carry evidence exceptions and unknown classification safety") {
    auto small = texture(), large = texture(64, 64);
    AssetObservation a;
    a.id = "small";
    a.image = &small;
    a.filter = SpriteFilter::linear;
    a.roughness = .05F;
    AssetObservation b = a;
    b.id = "large";
    b.image = &large;
    AssetObservation mid = a;
    mid.id = "mid";
    Profile p;
    p.preset = "classic-pixel";
    p.assets["small"].exceptions.insert("filter-mismatch");
    p.assets["small"].exceptionReason = "Intentional authored smooth UI";
    auto findings = analyze(std::array{a, b, mid}, p, preset(p.preset));
    CHECK(std::any_of(findings.begin(), findings.end(), [](const auto &f) {
        return f.asset == "small" && f.code == "filter-mismatch" && f.approvedException;
    }));
    CHECK(std::any_of(findings.begin(), findings.end(),
                      [](const auto &f) { return f.code == "unknown-classification"; }));
    CHECK(std::any_of(findings.begin(), findings.end(),
                      [](const auto &f) { return f.code == "texture-resolution"; }));
    for (const auto &f : findings) {
        CHECK_FALSE(f.evidence.empty());
        CHECK_FALSE(f.suggestion.empty());
    }
    CHECK(nlohmann::json::parse(findingsJson(findings)).at("heuristic") == true);
}
TEST_CASE("batch manifests reuse exact configurations invalidate one source and preserve originals") {
    const auto root =
        std::filesystem::temp_directory_path() /
        ("mrr-art-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    BatchAsset a;
    a.id = "stone";
    a.image = texture();
    a.texture.scale = 4;
    a.maps = MapOptions{};
    a.provenance = {"Owned fixture", "ModernRetro3dRenderer", "MIT", "owned", "Test", true, true};
    BatchAsset b = a;
    b.id = "wood";
    std::array assets{a, b};
    const auto original = imageHash(a.image);
    auto first = processBatch(root, assets);
    CHECK(first.processed == 2);
    CHECK(first.cacheHits == 0);
    auto again = processBatch(root, assets);
    CHECK(again.processed == 0);
    CHECK(again.cacheHits == 2);
    assets[0].image.rgba[4] = 77;
    auto changed = processBatch(root, assets);
    CHECK(changed.processed == 1);
    CHECK(changed.cacheHits == 1);
    CHECK(imageHash(a.image) == original);
    assets[0].texture.sharpen = .5F;
    auto settings = processBatch(root, assets);
    CHECK(settings.processed == 1);
    CHECK(settings.cacheHits == 1);
    const auto j = nlohmann::json::parse(first.manifest);
    const auto folder = root / j["assets"][0]["folder"].get<std::string>();
    CHECK(std::filesystem::exists(folder / "base.tga"));
    CHECK(j["assets"][0]["manifest"]["configuration"]["provenance"]["license"] == "MIT");
    CHECK(j["assets"][0]["manifest"]["mapMethods"]["metallic"] == "authored-constant");
    std::ofstream(folder / "base.rgba", std::ios::binary | std::ios::trunc) << "corrupt";
    CHECK_THROWS(processBatch(root, std::span(&a, 1)));
    std::stop_source stop;
    stop.request_stop();
    CHECK_THROWS(processBatch(root, assets, {}, stop.get_token()));
    for (const auto &entry : std::filesystem::directory_iterator(root))
        CHECK_FALSE(entry.path().filename().string().starts_with(".art-stage"));
    auto duplicate = std::array{a, a};
    CHECK_THROWS(processBatch(root, duplicate));
    CHECK_THROWS(processBatch(root, std::span(&a, 1), {4096, 100}));
    // Remove only the freshly-created test root, whose resolved parent is the system test temp.
    REQUIRE(std::filesystem::canonical(root).parent_path() ==
            std::filesystem::canonical(std::filesystem::temp_directory_path()));
    std::filesystem::remove_all(root);
}
TEST_CASE("batch source loader rejects traversal corrupt formats and unsafe dimensions") {
    const auto root = std::filesystem::current_path();
    using J = nlohmann::json;
    J job = {
        {"type", "mrr-art-job"},
        {"version", 1},
        {"assets", J::array({{{"id", "bad"}, {"file", "../private.rgba"}, {"width", 4}, {"height", 4}}})}};
    CHECK_THROWS(loadBatch(root, job.dump()));
    job["assets"][0]["file"] = "missing.rgba";
    CHECK_THROWS(loadBatch(root, job.dump()));
    job["assets"][0]["width"] = -1;
    CHECK_THROWS(loadBatch(root, job.dump()));
}
TEST_CASE(
    "existing visual profiles retain authored images and opt-in derivatives survive private package reload") {
    ProfileManager manager(MRR_ART_PROFILES);
    auto base = manager.prepare("interface-enhanced"), styled = manager.prepare("interface-art");
    REQUIRE(styled->artDirection);
    CHECK(styled->assets.at("portrait")->image.width == base->assets.at("portrait")->image.width * 2);
    CHECK(styled->assets.at("portrait") == manager.prepare("interface-art")->assets.at("portrait"));
    CHECK(art::imageHash(styled->assets.at("oversized")->image) ==
          art::imageHash(base->assets.at("oversized")->image));
    CHECK(styled->assets.at("oversized")->atlas->actors.begin()->second.pivot ==
          base->assets.at("oversized")->atlas->actors.begin()->second.pivot);
    const auto material = manager.prepare("n64-hybrid");
    const auto &image = material->assets.at("panels")->image;
    TextureOptions options;
    options.scale = 4;
    Derivative d;
    d.asset = "panels";
    d.image = enhance(image, options);
    d.maps = generateMaps(d.image, materialPreset("metal"));
    Profile policy;
    policy.preset = "modern-3d";
    auto pack = profileSnapshot(manager, "n64-hybrid", policy, std::span(&d, 1));
    CHECK_THROWS(authoring::serializePackage(pack));
    const auto root =
        std::filesystem::temp_directory_path() /
        ("mrr-art-revision-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root);
    authoring::RevisionStore store(root);
    auto revision = store.save(pack, "Owned test", {});
    store.checkout(revision.id, root / "checkout");
    ProfileManager copied(root / "checkout");
    auto loaded = copied.prepare("n64-hybrid");
    CHECK(loaded->assets.at("panels")->image.width == 64);
    CHECK(loaded->assets.at("panels-source")->image.width == 16);
    CHECK(loaded->assets.at("panels-art-normal")->linear);
    CHECK(loaded->assets.at("panels-art-orm")->linear);
    CHECK_FALSE(loaded->assets.at("panels-art-emissive")->linear);
    CHECK(imageHash(loaded->assets.at("panels-art-orm")->image) == imageHash(d.maps->orm));
    CHECK(loaded->artDirection->preset == "modern-3d");
    CHECK(std::any_of(loaded->materials.begin(), loaded->materials.end(), [](const auto &m) {
        return m.second.texture == "panels" && m.second.normalTexture == "panels-art-normal" &&
               m.second.value.roughness == 1;
    }));
    CHECK_FALSE(copied.changed(*loaded));
    auto path = root / "checkout/visuals/n64-hybrid.json";
    auto json = nlohmann::json::parse(std::ifstream(path));
    json["artDirection"]["game"]["roughness"] = .2;
    std::ofstream(path) << json.dump(2);
    CHECK(copied.changed(*loaded));
    CHECK(copied.prepare("n64-hybrid")->artDirection->game.roughness == .2F);
    REQUIRE(std::filesystem::canonical(root).parent_path() ==
            std::filesystem::canonical(std::filesystem::temp_directory_path()));
    std::filesystem::remove_all(root);
}
TEST_CASE("bounded scaling preserves exact nearest texels and supports arbitrary dimensions") {
    auto im = texture();
    const auto hash = imageHash(im);
    for (unsigned n : {1U, 2U, 3U, 4U, 8U}) {
        TextureOptions o;
        o.scale = n;
        auto out = enhance(im, o);
        CHECK(out.width == im.width * n);
        CHECK(out.height == im.height * n);
        for (unsigned y = 0; y < out.height; ++y)
            for (unsigned x = 0; x < out.width; ++x)
                for (unsigned c = 0; c < 4; ++c)
                    CHECK(out.rgba[(y * out.width + x) * 4 + c] ==
                          im.rgba[((y / n) * im.width + x / n) * 4 + c]);
    }
    for (auto method : {Resample::bilinear, Resample::bicubic, Resample::area}) {
        TextureOptions o;
        o.resample = method;
        o.width = 7;
        o.height = 3;
        auto a = enhance(im, o);
        CHECK(a.width == 7);
        CHECK(a.height == 3);
        CHECK(imageHash(a) == imageHash(enhance(im, o)));
    }
    CHECK(imageHash(im) == hash);
    TextureOptions o;
    o.scale = 8;
    CHECK_THROWS(enhance(im, o, {16, 1024}));
    std::stop_source stop;
    stop.request_stop();
    CHECK_THROWS(enhance(im, {}, {}, stop.get_token()));
    o.width = 3;
    CHECK_THROWS(enhance(im, o));
    o = {};
    o.sharpen = std::nanf("");
    CHECK_THROWS(enhance(im, o));
}
TEST_CASE("smooth resampling uses linear color and independent alpha without a transparent halo") {
    RgbaImage im{2, 1, {0, 0, 0, 255, 255, 255, 255, 255}};
    TextureOptions o;
    o.resample = Resample::area;
    o.width = o.height = 1;
    auto out = enhance(im, o);
    CHECK(out.rgba[0] == 188);
    CHECK(out.rgba[3] == 255);
    o.channels = Channels::linear;
    CHECK(enhance(im, o).rgba[0] == 128);
    im.rgba = {255, 0, 0, 255, 0, 255, 0, 0};
    o.channels = Channels::srgb;
    out = enhance(im, o);
    CHECK(out.rgba[0] == 255);
    CHECK(out.rgba[1] == 0);
    CHECK(out.rgba[3] == 128);
    im.rgba = {128, 0, 0, 128, 0, 0, 0, 0};
    o.resample = Resample::nearest;
    o.width = 2;
    o.premultiplied = true;
    CHECK(enhance(im, o).rgba[0] == 255);
    o = {};
    o.channels = Channels::normal;
    o.paletteLimit = 4;
    CHECK_THROWS(enhance(im, o));
}
TEST_CASE("palette enforcement remains last and never changes alpha") {
    auto im = texture(16, 8);
    TextureOptions o;
    o.palette = {{0, 0, 0}, {255, 255, 255}, {200, 50, 50}};
    o.paletteLimit = 3;
    o.outline = true;
    o.sharpen = 1;
    for (auto d : {Dither::none, Dither::ordered, Dither::diffusion}) {
        o.dither = d;
        auto a = enhance(im, o);
        CHECK(colors(a).size() <= 3);
        CHECK(imageHash(a) == imageHash(enhance(im, o)));
        for (auto f : colors(a))
            CHECK(std::find(o.palette.begin(), o.palette.end(), f.color) != o.palette.end());
    }
    o.outline = false;
    auto a = enhance(im, o);
    for (std::size_t i = 3; i < im.rgba.size(); i += 4)
        CHECK(im.rgba[i] == a.rgba[i]);
    CHECK(parsePalette(paletteJson(o.palette)) == o.palette);
    CHECK_THROWS(parsePalette(R"({"type":"mrr-palette","version":1,"colors":[[256,0,0]]})"));
    CHECK(palettePreset("monochrome").size() == 4);
    CHECK(palettePreset("8bit-inspired").size() == 16);
    CHECK(palettePreset("16bit-inspired").size() == 32);
    CHECK(palettePreset("32bit-inspired").size() == 64);
    CHECK(palettePreset("hd").empty());
    CHECK_THROWS(parseTextureOptions(R"({"scale":2,"scale":4})"));
    CHECK_THROWS(parseTextureOptions(R"({"scale":1.5})"));
    CHECK_THROWS(parseTextureOptions(R"({"cloud":true})"));
    CHECK(textureOptionsJson(parseTextureOptions(textureOptionsJson(o))) == textureOptionsJson(o));
    o.mipmaps = true;
    CHECK_THROWS(enhance(im, o));
    o = {};
    o.mipmaps = true;
    o.resample = Resample::area;
    auto mipImage = enhance(im, o);
    auto mips = textureMipChain(mipImage, false);
    CHECK(mips.levels.back().width == 1);
    CHECK(mips.levels.back().height == 1);
}
TEST_CASE("Scale2x is edge aware palette preserving and never blends transparent RGB") {
    RgbaImage im{3, 3, {}};
    im.rgba.resize(36);
    for (unsigned i = 0; i < 9; ++i) {
        im.rgba[4 * i] = 255;
        im.rgba[4 * i + 3] = 255;
    }
    // Top and left are blue, right/bottom red: the center's upper-left subpixel becomes blue.
    for (unsigned i : {1U, 3U}) {
        im.rgba[4 * i] = 0;
        im.rgba[4 * i + 2] = 255;
    }
    TextureOptions o;
    o.resample = Resample::scale2x;
    o.scale = 2;
    auto out = enhance(im, o);
    CHECK(out.rgba[(2 * 6 + 2) * 4] == 0);
    CHECK(out.rgba[(2 * 6 + 2) * 4 + 2] == 255);
    CHECK(colors(out).size() == 2);
    o.scale = 3;
    CHECK_THROWS(enhance(im, o));
    o.scale = 8;
    CHECK(enhance(im, o).width == 24);
}
TEST_CASE("atlas enhancement isolates frames and preserves oversized logical and directional metadata") {
    auto im = texture();
    SpriteAtlas atlas;
    atlas.width = atlas.height = 4;
    atlas.frames = {{0, 0, 2, 4}, {2, 0, 2, 4}};
    SpriteDefinition actor;
    actor.size = {7, 9};
    actor.pivot = {.25F, .8F};
    SpriteClip clip;
    clip.directions = {{{{0, 75}, {1, 125}}}, {{{1, 90}}}};
    actor.clips["walk"] = clip;
    atlas.actors["hero"] = actor;
    SpriteSizing sizing;
    sizing.logicalSize = {2, 4};
    sizing.visualSize = {8, 12};
    sizing.pixelPivot = Vec2{1, 3};
    atlas.actors.at("hero").sizing = sizing;
    TextureOptions o;
    o.scale = 4;
    o.resample = Resample::bilinear;
    auto a = enhanceAtlas(im, atlas, o);
    CHECK(a.atlas.width == 16);
    CHECK(a.atlas.frames[1].x == 8);
    CHECK(a.atlas.frames[0].width == 8);
    SpriteInstance oldSprite, newSprite;
    sizeSprite(oldSprite, sizing, 2, 4, false, false);
    sizeSprite(newSprite, *a.atlas.actors.at("hero").sizing, 8, 16, false, false);
    CHECK(oldSprite.pivot == newSprite.pivot);
    CHECK(oldSprite.size == newSprite.size);
    CHECK(a.atlas.actors.at("hero").size == actor.size);
    CHECK(a.atlas.actors.at("hero").pivot == actor.pivot);
    CHECK(a.atlas.actors.at("hero").clips.at("walk").directions[0].frames[1].durationMs == 125);
    CHECK(a.atlas.actors.at("hero").clips.at("walk").directions.size() == 2);
    o.width = o.height = 16;
    CHECK_THROWS(enhanceAtlas(im, atlas, o));
}
TEST_CASE("authored height normals ORM and emission carry explicit semantics") {
    auto im = texture();
    RgbaImage height{4, 4, std::vector<std::uint8_t>(64, 255)};
    for (unsigned y = 0; y < 4; ++y)
        for (unsigned x = 0; x < 4; ++x)
            height.rgba[(y * 4 + x) * 4] = std::uint8_t(x * 70);
    MapOptions o;
    o.metallic = .8F;
    o.roughness = .3F;
    auto maps = generateMaps(im, o, {&height, nullptr, nullptr, nullptr, &height});
    validateMaps(maps);
    CHECK(maps.normal.rgba[(1 * 4 + 1) * 4] < 128);
    CHECK(maps.normal.rgba[(1 * 4 + 1) * 4 + 2] > 128);
    CHECK(maps.orm.rgba[1] == 77);
    CHECK(maps.orm.rgba[2] == 204);
    CHECK(maps.normalMethod == "height-derived-tangent-space");
    CHECK(maps.metallicMethod == "authored-constant");
    CHECK(maps.emissive.rgba[4] == 70);
    auto heuristic = generateMaps(im, {});
    CHECK(heuristic.reviewRequired);
    CHECK(heuristic.heightMethod == "heuristic-linear-luminance-height");
    CHECK(heuristic.orm.rgba[2] == 0);
    CHECK(heuristic.emissive.rgba[0] == 0);
    o.estimateHeight = false;
    CHECK_THROWS(generateMaps(im, o));
    CHECK_NOTHROW(generateMaps(im, o, {&height}));
    o.roughness = 2;
    CHECK_THROWS(generateMaps(im, o));
    auto invalid = texture(2, 2);
    CHECK_THROWS(generateMaps(im, {}, {&invalid}));
    CHECK_THROWS(generateMaps(im, {}, {}, {4096, 100}));
    CHECK(materialPreset("metal").metallic == 1);
    CHECK(materialPreset("stone").metallic == 0);
    CHECK_THROWS(materialPreset("gray pixels"));
    CHECK(mapOptionsJson(parseMapOptions(mapOptionsJson({}))) == mapOptionsJson({}));
    for (unsigned y = 0; y < 4; ++y)
        for (unsigned x = 0; x < 4; ++x)
            height.rgba[(y * 4 + x) * 4] = std::uint8_t(y * 70);
    o = {};
    auto up = generateMaps(im, o, {&height});
    o.flipNormalY = true;
    auto down = generateMaps(im, o, {&height});
    CHECK(up.normal.rgba[21] < 128);
    CHECK(down.normal.rgba[21] > 128);
}
