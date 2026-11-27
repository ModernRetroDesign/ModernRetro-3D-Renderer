// SPDX-License-Identifier: MIT
#include "ArtAcceptance.hpp"
#include "ConsoleArt.hpp"
#include <ModernRetro3dRenderer/ArtProfileExport.hpp>
#include <ModernRetro3dRenderer/Media.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <nlohmann/json.hpp>

namespace mrr {
namespace {
void demand(bool b, std::string_view s) {
    if (!b)
        throw std::runtime_error("Art GPU acceptance: " + std::string(s));
}
RgbaImage capture(IRenderer &r, const RenderScene &s, const IRenderer::Overlay &ui = {}) {
    RgbaImage im;
    for (unsigned n = 0; n < 16; ++n) {
        if (r.render(s, ui, &im))
            return im;
        SDL_Delay(1);
    }
    throw std::runtime_error("Art capture deferred");
}
unsigned difference(const RgbaImage &a, const RgbaImage &b) {
    demand(a.width == b.width && a.height == b.height, "capture extent");
    unsigned count{};
    for (std::size_t i = 0; i < a.rgba.size(); i += 4)
        count += std::abs(int(a.rgba[i]) - b.rgba[i]) + std::abs(int(a.rgba[i + 1]) - b.rgba[i + 1]) +
                     std::abs(int(a.rgba[i + 2]) - b.rgba[i + 2]) >
                 3;
    return count;
}
struct Resources {
    IRenderer &r;
    std::vector<TextureId> ids;
    double uploadMs{};
    unsigned uploads{}, peakTextures{};
    std::uint64_t peakBytes{};
    ~Resources() { clear(); }
    void clear() {
        for (auto id : ids)
            r.releaseSpriteTexture(id);
        ids.clear();
    }
    TextureId add(const RgbaImage &im, bool linear = false) {
        const auto start = std::chrono::steady_clock::now();
        auto id = linear ? r.uploadDataTexture(im) : r.uploadSpriteTexture(im);
        uploadMs +=
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        ++uploads;
        const auto stats = r.resourceStatistics();
        peakTextures = std::max(peakTextures, stats.textures);
        peakBytes = std::max(peakBytes, stats.textureBytes);
        demand(id != 0, "upload failed");
        ids.push_back(id);
        return id;
    }
};
} // namespace
int artGpuAcceptance(IRenderer &r, const std::filesystem::path &root) {
    using J = nlohmann::json;
    // Synthetic presentation-only rule benchmark, without an emulator or a
    // claim that these authored scene labels describe a commercial game.
    J ruleCosts;
    {
        auto policy = std::make_shared<art::Profile>();
        for (unsigned i = 0; i < 64; ++i) {
            art::ScenePolicy rule;
            rule.id = "benchmark-rule-" + std::to_string(i);
            rule.scene = i == 63 ? "benchmark-scene" : rule.id;
            rule.evidence = "Synthetic authored benchmark only";
            rule.confirmationFrames = 1;
            rule.transitionSeconds = 0;
            policy->scenes.push_back(std::move(rule));
        }
        art::Controller controller;
        controller.activate(policy);
        art::Context context;
        context.source.sourceAvailable = true;
        context.source.sceneId = "benchmark-scene";
        double total{};
        const auto start = std::chrono::steady_clock::now();
        for (unsigned i = 0; i < 10000; ++i) {
            context.source.frame = i;
            controller.advance(context);
            total += controller.evaluationMilliseconds();
        }
        demand(controller.activeRule() == "benchmark-rule-63", "rule benchmark did not select its rule");
        ruleCosts = {{"rules", 64}, {"observations", 10000},
                     {"meanInternalMilliseconds", total / 10000},
                     {"loopWallMilliseconds", std::chrono::duration<double, std::milli>(
                         std::chrono::steady_clock::now() - start).count()},
                     {"scope", "Synthetic distinct-frame scene-policy evaluation; no emulator execution"}};
    }
    const auto parent = std::filesystem::current_path() / "out/m24-gpu";
    const auto folder = parent / std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::create_directories(folder);
    Resources resources{r};
    auto input = art::readRgba(root / "assets/art/stone.rgba", 16, 16);
    auto base = resources.add(input);
    art::TextureOptions options;
    options.scale = 4;
    options.resample = art::Resample::bicubic;
    auto enhanced = art::enhance(input, options);
    auto replacement = resources.add(enhanced);
    auto authored = art::readRgba(root / "assets/art/stone-height.rgba", 16, 16);
    art::TextureOptions data;
    data.width = data.height = 64;
    data.channels = art::Channels::linear;
    data.resample = art::Resample::bilinear;
    auto height = art::enhance(authored, data);
    auto maps = art::generateMaps(enhanced, art::materialPreset("stone"),
                                  {&height, nullptr, nullptr, nullptr, &height});
    auto normal = resources.add(maps.normal, true), orm = resources.add(maps.orm, true),
         emission = resources.add(maps.emissive);
    RenderScene scene;
    scene.captureSceneOnly = true;
    scene.camera = {{4, 3, 5}, {0, 0, 0}, Projection::perspective};
    scene.clearColor = {.03F, .04F, .06F};
    scene.graphics = graphicsPreset(Quality::high);
    scene.graphics.bloom = false;
    scene.graphics.shadows = false;
    scene.graphics.fog = false;
    scene.graphics.ssr = false;
    scene.graphics.toneMap = ToneMap::none;
    scene.graphics.ambient = {.25F, .25F, .25F};
    scene.lights = {Light{}};
    MeshInstance box{};
    box.primitive = Primitive::box;
    box.transform.scale = {2, 2, 2};
    box.material.color = {1, 1, 1};
    box.material.texture = base;
    box.material.lighting = 1;
    scene.meshes.push_back(box);
    auto before = capture(r, scene);
    art::Profile neutral;
    neutral.preset = "original";
    auto p = std::make_shared<art::Presentation>();
    p->global = art::preset("original");
    scene.art = p;
    auto noChange = capture(r, scene);
    demand(before.rgba == noChange.rgba, "neutral art policy changed GPU pixels");
    scene.meshes[0].material.texture = replacement;
    scene.meshes[0].material.normalTexture = normal;
    scene.meshes[0].material.ormTexture = orm;
    scene.meshes[0].material.emissiveTexture = emission;
    scene.meshes[0].material.roughness = scene.meshes[0].material.metallic =
        scene.meshes[0].material.occlusion = 1;
    scene.meshes[0].material.emission = .3F;
    scene.meshes[0].material.emissiveColor = {1, 1, 1};
    auto after = capture(r, scene);
    demand(difference(before, after) > 100, "material derivative did not affect GPU output");
    art::writeTga(folder / "before.tga", before);
    art::writeTga(folder / "after.tga", after);
    auto split = art::compare(before, after, false);
    art::writeTga(folder / "split.tga", split);
    auto diff = art::compare(before, after, true);
    art::writeTga(folder / "difference.tga", diff);
    // Round-trip the actual generated material through the existing private
    // profile revision path, then render those reloaded bytes with the same camera.
    {
        ProfileManager manager(root);
        art::Derivative derivative;
        derivative.asset = "panels";
        derivative.image = enhanced;
        derivative.maps = maps;
        art::Profile policy;
        auto package = art::profileSnapshot(manager, "n64-hybrid", policy, std::span(&derivative, 1));
        std::filesystem::create_directories(folder / "private-material-revision");
        authoring::RevisionStore store(folder / "private-material-revision");
        auto revision = store.save(package, "Owned GPU material round trip", {});
        store.checkout(revision.id, folder / "private-material-checkout");
        ProfileManager reloaded(folder / "private-material-checkout");
        auto profile = reloaded.prepare("n64-hybrid");
        auto copy = scene;
        auto &m = copy.meshes[0].material;
        m.texture = resources.add(profile->assets.at("panels")->image);
        m.normalTexture = resources.add(profile->assets.at("panels-art-normal")->image, true);
        m.ormTexture = resources.add(profile->assets.at("panels-art-orm")->image, true);
        m.emissiveTexture = resources.add(profile->assets.at("panels-art-emissive")->image);
        demand(capture(r, copy).rgba == after.rgba, "reloaded generated material changed rendering");
    }
    J styles = J::array();
    for (auto name : art::presetNames()) {
        auto active = std::make_shared<art::Presentation>();
        active->global = art::preset(name);
        scene.art = active;
        auto image = capture(r, scene);
        styles.push_back({{"preset", name},
                          {"hash", art::imageHash(image)},
                          {"changedPixels", difference(after, image)},
                          {"cpuStyleMilliseconds", r.renderTimings().artDirection},
                          {"gpuFrameMilliseconds", r.gpuFrameMilliseconds().value_or(-1)}});
        if (name == "classic-pixel") {
            const auto approved = art::palettePreset("8bit-inspired");
            auto effective = scene;
            art::applyPresentation(effective);
            const auto viewport = pixelViewport(effective.pixels, image.width, image.height);
            unsigned outliers{}, borderOutliers{};
            J unexpected = J::object();
            for (unsigned y = 0; y < image.height; ++y)
                for (unsigned x = 0; x < image.width; ++x) {
                    const auto at = (std::size_t(y) * image.width + x) * 4;
                    bool belongs = false;
                    for (auto c : approved)
                        if (std::abs(int(image.rgba[at]) - c[0]) <= 1 &&
                            std::abs(int(image.rgba[at + 1]) - c[1]) <= 1 &&
                            std::abs(int(image.rgba[at + 2]) - c[2]) <= 1) {
                            belongs = true;
                            break;
                        }
                    if (!belongs) {
                        const bool inViewport = x >= viewport.x && x < viewport.x + viewport.width &&
                                                y >= viewport.y && y < viewport.y + viewport.height;
                        if (inViewport) {
                            ++outliers;
                            const auto key = std::to_string(image.rgba[at]) + "," +
                                             std::to_string(image.rgba[at + 1]) + "," +
                                             std::to_string(image.rgba[at + 2]);
                            unexpected[key] = unexpected.value(key, 0U) + 1;
                        } else
                            ++borderOutliers;
                    }
                }
            art::writeTga(folder / "palette-audit.tga", image);
            std::ofstream(folder / "palette-audit.json") << J{
                {"viewport", {viewport.x, viewport.y, viewport.width, viewport.height}},
                {"worldOutliers", outliers},
                {"ungradedWindowBorderOutliers", borderOutliers},
                {"unexpectedWorldColors", unexpected}}.dump(2);
            demand(outliers == 0,
                   "scene palette introduced unapproved colors inside the graded world viewport");
        }
    }
    // Grade is checked at an unchanged camera against the exact same scene input.
    scene.art.reset();
    scene.graphics.gradeLift = {};
    scene.graphics.gradeGamma = scene.graphics.gradeGain = {1, 1, 1};
    RgbaImage neutralGrade;
    for (unsigned i = 0; i < 3; ++i)
        neutralGrade = capture(r, scene);
    const auto neutralPost = r.renderTimings().post.value_or(-1);
    scene.graphics.gradeLift = {.1F, 0, 0};
    RgbaImage warm;
    for (unsigned i = 0; i < 3; ++i)
        warm = capture(r, scene);
    const auto gradedPost = r.renderTimings().post.value_or(-1);
    demand(difference(neutralGrade, warm) > 100, "lift grade did not reach Vulkan");
    scene.graphics.gradeLift = {};
    demand(capture(r, scene).rgba == neutralGrade.rgba, "neutral grade rollback changed pixels");
    scene.meshes[0].material.emission = 3;
    scene.meshes[0].material.emissionPulse = 1;
    scene.presentationSeconds = .25;
    auto pulseBright = capture(r, scene);
    scene.presentationSeconds = .75;
    auto pulseDark = capture(r, scene);
    demand(difference(pulseBright, pulseDark) > 100, "source-clock emissive pulse is unavailable");
    demand(capture(r, scene).rgba == pulseDark.rgba, "held source time advanced emission");
    scene.meshes[0].material.emissionPulse = 0;
    scene.meshes[0].material.emission = .3F;
    {
        auto shared = scene;
        shared.meshes = {scene.meshes[0], scene.meshes[0]};
        shared.meshes[0].transform.position.x = -1.3F;
        shared.meshes[1].transform.position.x = 1.3F;
        shared.meshes[0].artAsset = "stone";
        shared.meshes[1].artAsset = "metal";
        auto alias = std::make_shared<art::Presentation>();
        alias->global = art::preset("original");
        auto stone = art::preset("modern-3d"), metal = stone;
        stone.roughness = .9F;
        stone.metallic = 0;
        metal.roughness = .1F;
        metal.metallic = 1;
        alias->assets["stone"] = stone;
        alias->assets["metal"] = metal;
        shared.art = alias;
        auto first = capture(r, shared);
        std::swap(alias->assets["stone"], alias->assets["metal"]);
        auto second = capture(r, shared);
        demand(difference(first, second) > 100, "asset overrides collapsed across shared GPU textures");
    }
    // Six original material categories use the same neutral lighting/camera.
    scene.meshes.clear();
    unsigned index = 0;
    for (auto name : {"stone", "wood", "metal", "glass", "water", "vegetation"}) {
        auto sample = art::readRgba(root / "assets/art" / (std::string(name) + ".rgba"), 16, 16);
        auto im = art::enhance(sample, options);
        auto m = art::generateMaps(im, art::materialPreset(name == std::string_view("water")        ? "wet"
                                                           : name == std::string_view("vegetation") ? "fabric"
                                                                                                    : name));
        auto object = box;
        object.transform.position = {float(index % 3) * 2.4F - 2.4F, 0, float(index / 3) * 2.4F - 1.2F};
        object.transform.scale = {1.5F, 1.5F, 1.5F};
        object.material.texture = resources.add(im);
        object.material.normalTexture = resources.add(m.normal, true);
        object.material.ormTexture = resources.add(m.orm, true);
        object.material.roughness = object.material.metallic = 1;
        scene.meshes.push_back(object);
        ++index;
    }
    scene.camera = {{7, 6, 9}, {0, 0, 0}, Projection::perspective};
    auto materials = capture(r, scene);
    art::writeTga(folder / "materials.tga", materials);
    // Pixel sprites inside a fully 3D scene preserve all directional frame metadata.
    SpriteInstance sprite;
    sprite.texture = replacement;
    sprite.position = {0, 1, 0};
    sprite.size = {1, 2};
    sprite.pivot = {.5F, 1};
    sprite.direction = 2;
    sprite.directionCount = 8;
    sprite.frame = 3;
    scene.sprites.push_back(sprite);
    auto retro = std::make_shared<art::Presentation>();
    retro->global = art::preset("retro-3d");
    scene.art = retro;
    auto hybrid = capture(r, scene);
    art::writeTga(folder / "hybrid.tga", hybrid);
    demand(scene.sprites[0].direction == 2 && scene.sprites[0].frame == 3 &&
               scene.sprites[0].size == Vec2{1, 2},
           "style changed directional sizing");
    J modes = J::array();
    for (unsigned mode = 0; mode < 6; ++mode) {
        auto presentation = scene;
        auto policy = std::make_shared<art::Presentation>();
        policy->global = art::preset(mode == 0   ? "enhanced-pixel"
                                     : mode == 1 ? "hand-painted-2d"
                                     : mode == 4 ? "retro-3d"
                                                 : "modern-3d");
        presentation.art = policy;
        if (mode == 0) {
            presentation.meshes.clear();
            presentation.camera = {{0, 1, 5}, {0, 1, 0}, Projection::orthographic};
            presentation.camera.orthoHeight = 5;
        }
        if (mode == 1)
            presentation.camera.projection = Projection::orthographic;
        if (mode == 2 || mode == 5)
            presentation.sprites.clear();
        auto image = capture(r, presentation);
        modes.push_back({{"mode", std::array<const char *, 6>{"enhanced2d", "2.5d", "2d-to-3d-owned-geometry",
                                                              "directional-sprites-in-3d", "retro3d",
                                                              "enhanced3d"}[mode]},
                         {"hash", art::imageHash(image)},
                         {"meshes", presentation.meshes.size()},
                         {"sprites", presentation.sprites.size()},
                         {"gpuMilliseconds", r.gpuFrameMilliseconds().value_or(-1)}});
    }
    bool decodedVideoGrade = false;
    if (media::available()) {
        media::Decoder decoder(root / "assets/cinematic/opening.webm");
        media::Decoded decoded;
        unsigned packets{};
        while (packets++ < 256 && decoder.next(decoded) && !decoded.video) {
        }
        demand(bool(decoded.video), "owned movie did not decode");
        const auto originalHash = art::imageHash(decoded.video->image);
        const auto video = resources.add(decoded.video->image);
        RenderScene movie;
        movie.captureSceneOnly = true;
        movie.cinematic = VideoPresentation{video, decoded.video->image.width, decoded.video->image.height};
        auto original = capture(r, movie);
        movie.cinematic->artGrade = ColorGrade{};
        demand(capture(r, movie).rgba == original.rgba, "neutral decoded-video grade changed pixels");
        ColorGrade g;
        g.exposure = .65F;
        g.saturation = .35F;
        g.temperature = .3F;
        g.lift = {.03F, 0, 0};
        g.gamma = {1.1F, 1, 1};
        movie.cinematic->artGrade = g;
        auto graded = capture(r, movie);
        demand(difference(original, graded) > 1000, "decoded-video grade was not visible");
        auto linear = [](float v) {
            return v <= .04045F ? v / 12.92F : std::pow((v + .055F) / 1.055F, 2.4F);
        };
        auto encoded = [](float v) {
            return v <= .0031308F ? v * 12.92F : 1.055F * std::pow(v, 1 / 2.4F) - .055F;
        };
        for (const auto point : std::array<Vec2, 3>{{{.25F, .25F}, {.5F, .5F}, {.75F, .75F}}}) {
            const auto at = (std::size_t(unsigned(point.y * original.height)) * original.width +
                             unsigned(point.x * original.width)) *
                            4;
            const auto expected =
                art::gradeColor({linear(original.rgba[at] / 255.F), linear(original.rgba[at + 1] / 255.F),
                                 linear(original.rgba[at + 2] / 255.F)},
                                g);
            const std::array values{expected.x, expected.y, expected.z};
            for (unsigned c = 0; c < 3; ++c)
                demand(std::abs(int(graded.rgba[at + c]) -
                                int(std::clamp(std::round(encoded(values[c]) * 255), 0.F, 255.F))) <= 3,
                       "movie GPU grade disagrees with scene-linear CPU oracle");
        }
        for (auto fit : {VideoFit::preserve, VideoFit::fill, VideoFit::reframe, VideoFit::stretch}) {
            movie.cinematic->fit = fit;
            movie.cinematic->compare = true;
            movie.cinematic->opacity = .7F;
            movie.cinematic->fadeBlack = .15F;
            capture(r, movie);
        }
        movie.cinematic->fit = VideoFit::preserve;
        movie.cinematic->compare = false;
        movie.cinematic->opacity = 1;
        movie.cinematic->fadeBlack = 0;
        movie.cinematic->artGrade.reset();
        demand(capture(r, movie).rgba == original.rgba, "movie grade rollback changed output");
        demand(art::imageHash(decoded.video->image) == originalHash, "GPU grade mutated decoded pixels");
        art::writeTga(folder / "movie-before.tga", original);
        art::writeTga(folder / "movie-after.tga", graded);
        decodedVideoGrade = true;
    }
    resources.clear();
    scene.meshes.clear();
    scene.sprites.clear();
    scene.art.reset();
    ConsoleArt workspace(r, root);
    ProfileRuntime runtime(root, r, nullptr, 0);
    const bool activated =
        runtime.activate("interface-art", "ares", "homebrew:signal-interface",
                         "d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b");
    demand(activated, "example art profile did not activate: " + runtime.message());
    art::BatchAsset asset;
    asset.id = "stone";
    asset.image = input;
    asset.texture = options;
    asset.maps = art::materialPreset("stone");
    asset.height = authored;
    asset.emissive = authored;
    workspace.requestPreview(asset);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (workspace.preparing() && std::chrono::steady_clock::now() < deadline) {
        workspace.poll();
        SDL_Delay(1);
    }
    demand(workspace.previewReady() && !workspace.failed(), workspace.message());
    auto inspectorScene = scene;
    inspectorScene.captureSceneOnly = false;
    for (unsigned mode = 0; mode < 8; ++mode) {
        workspace.previewMode(mode);
        auto image = capture(r, inspectorScene, [&] {
            ImGui::SetNextWindowPos({25, 25}, ImGuiCond_Always);
            ImGui::SetNextWindowSize({1100, 660}, ImGuiCond_Always);
            ImGui::Begin("Art Direction acceptance");
            ImGui::SetNextItemOpen(true, ImGuiCond_Always);
            workspace.panel(runtime, "Owned fixtures", "material-room");
            ImGui::End();
        });
        if (mode == 3)
            art::writeTga(folder / "workspace.tga", image);
    }
    for (unsigned tab = 1; tab < 5; ++tab) {
        workspace.openTab(tab);
        capture(r, inspectorScene, [&] {
            ImGui::Begin("Art Direction acceptance");
            ImGui::SetNextItemOpen(true, ImGuiCond_Always);
            workspace.panel(runtime, "Owned fixtures", "material-room");
            ImGui::End();
        });
    }
    const auto resident = r.resourceStatistics();
    auto workspacePeak = resident;
    workspace.clear();
    const auto cleared = r.resourceStatistics();
    demand(cleared.textures + 8 == resident.textures, "preview GPU resources were not released");
    {
        workspace.poll(&runtime);
        art::Profile policy;
        policy.assets["portrait"].override.paletteLimit = 2;
        policy.assets["portrait"].override.palette = std::vector<art::Color>{{0, 0, 0}, {255, 255, 255}};
        workspace.choose(std::make_shared<const art::Profile>(policy));
        workspace.poll(&runtime);
        workspace.analyze(runtime, "consistency-room");
        auto index = [&](std::string_view code) {
            const auto &f = workspace.findings();
            const auto it = std::find_if(f.begin(), f.end(), [&](const auto &row) {
                return row.asset == "portrait" && row.code == code;
            });
            demand(it != f.end(), "intentional consistency mismatch was not detected");
            return std::size_t(it - f.begin());
        };
        workspace.approveFinding(index("unknown-classification"), "Original artwork intentionally unclassified");
        workspace.poll(&runtime);
        workspace.analyze(runtime, "consistency-room");
        demand(workspace.findings()[index("unknown-classification")].approvedException,
               "approved consistency finding did not survive analysis");
        const auto &source = runtime.active()->profile().assets.at("portrait")->image;
        const auto originalHash = art::imageHash(source);
        RenderScene view = scene;
        view.art.reset();
        view.graphics.enabled = false;
        SpriteInstance sprite;
        sprite.texture = runtime.active()->handles().at("portrait").texture;
        sprite.artAsset = "portrait";
        sprite.size = {3, 3};
        sprite.position = {0, 2, 0};
        view.sprites = {sprite};
        const auto original = capture(r, view);
        workspace.correctFinding(runtime, index("palette-mismatch"));
        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (workspace.preparing() && std::chrono::steady_clock::now() < limit) {
            workspace.poll(&runtime);
            SDL_Delay(1);
        }
        demand(workspace.previewReady() && !workspace.failed(), workspace.message());
        const auto correctionResources = r.resourceStatistics();
        workspacePeak.textures = std::max(workspacePeak.textures, correctionResources.textures);
        workspacePeak.textureBytes = std::max(workspacePeak.textureBytes, correctionResources.textureBytes);
        auto corrected = view;
        workspace.apply(corrected, nullptr, {}, false);
        demand(difference(original, capture(r, corrected)) > 100,
               "consistency correction did not reach rendered presentation");
        demand(art::imageHash(source) == originalHash, "consistency correction overwrote source pixels");
        workspace.enablePreview(false);
        auto revertedView = view;
        workspace.apply(revertedView, nullptr, {}, false);
        demand(capture(r, revertedView).rgba == original.rgba, "consistency correction rollback changed source");
        workspace.clear();
    }
    art::Profile classic;
    classic.preset = "classic-pixel";
    workspace.choose(std::make_shared<const art::Profile>(classic));
    workspace.poll();
    art::Profile modern;
    modern.preset = "modern-3d";
    workspace.choose(std::make_shared<const art::Profile>(modern));
    workspace.poll();
    workspace.revert();
    workspace.poll();
    auto reverted = scene;
    workspace.apply(reverted, nullptr, {}, false);
    demand(reverted.art && reverted.art->global.id == "classic-pixel",
           "style rollback did not restore previous policy");
    art::Profile invalid;
    invalid.preset = "unsupported";
    bool rejected = false;
    try {
        workspace.choose(std::make_shared<const art::Profile>(invalid));
    } catch (const std::exception &) {
        rejected = true;
    }
    demand(rejected, "invalid policy was queued");
    const auto saved = workspace.saveStyle("gpu-" + folder.filename().string());
    workspace.loadStyle(saved);
    workspace.poll();
    bool overwriteRejected = false;
    try {
        workspace.saveStyle("gpu-" + folder.filename().string());
    } catch (const std::exception &) {
        overwriteRejected = true;
    }
    demand(overwriteRejected, "style Save As overwrote an existing file");
    J report = {{"type", "mrr-art-gpu-acceptance"},
                {"version", 1},
                {"neutralPolicyByteIdentical", true},
                {"neutralGradeRollbackByteIdentical", true},
                {"materialChangedPixels", difference(before, after)},
                {"styles", styles},
                {"renderingModes", modes},
                {"materialCategories", 6},
                {"paletteOutputVerified", true},
                {"emissivePulseVerified", true},
                {"materialMapGenerationMilliseconds", maps.milliseconds},
                {"textureUploadMilliseconds", resources.uploadMs},
                {"textureUploads", resources.uploads},
                {"peakRendererTextures", std::max(resources.peakTextures, workspacePeak.textures)},
                {"peakRendererTextureBytes", std::max(resources.peakBytes, workspacePeak.textureBytes)},
                {"workspacePreviewModes", 8},
                {"workspaceTabs", 5},
                {"previewTexturesReleased", 8},
                {"gpuFrameMilliseconds", r.gpuFrameMilliseconds().value_or(-1)},
                {"validationEnabled", r.validationEnabled()},
                {"device", r.deviceName()},
                {"resourceScope", "Sampled application-owned texture resources at fixture uploads and workspace installations; not all transient peaks or whole driver/core allocations"}};
    report["assetAliasOverridesVerified"] = true;
    report["decodedVideoGradeVerified"] = decodedVideoGrade;
    report["materialExportReloadRenderingByteIdentical"] = true;
    report["consistencyApproveCorrectCompareRevertVerified"] = true;
    report["ruleEvaluation"] = ruleCosts;
    report["gradingPostPassGpuMilliseconds"] = {{"neutral", neutralPost}, {"graded", gradedPost},
        {"scope", "Published post-pass timestamps after three unchanged-scene captures per setting; includes existing post work and timing noise, not isolated shader instruction cost"}};
    report["compiledShaderStages"] = 14;
    std::ofstream(folder / "report.json") << report.dump(2) << '\n';
    std::ofstream(parent / "latest.json")
        << J{{"folder", folder.filename().string()}, {"report", report}}.dump(2) << '\n';
    std::cout << "Art GPU acceptance passed: neutral identity, maps, six material categories, seven styles, "
                 "hybrid sprites, eight preview modes and five workspace tabs.\n";
    return 0;
}
} // namespace mrr
