// SPDX-License-Identifier: MIT
// Entirely original renderer fixture, separate from native-console capture evidence.
#include "SceneCaptureGpu.hpp"
#include "../src/capture/SceneCaptureJson.hpp"
#include <ModernRetro3dRenderer/OfflineScene.hpp>
#include <cstring>
#include <fstream>
#include <set>
namespace mrr::scene_capture {
int qualifyGpu(IRenderer &renderer, const std::filesystem::path &destination) {
    const auto root = std::filesystem::absolute(destination);
    project::safeRoot(root.parent_path());
    if (std::filesystem::exists(root))
        throw std::runtime_error("Qualification destination exists; retained evidence is never overwritten");
    std::filesystem::create_directory(root);
    std::string phase = "fixture";
    Json timing = Json::object();
    auto require = [](bool ok, std::string_view reason) {
        if (!ok)
            throw std::runtime_error(std::string(reason));
    };
    auto start = std::chrono::steady_clock::now();
    auto elapsed = [&] {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    };
    auto render = [&](RenderScene scene) {
        scene.captureSceneOnly = true;
        RgbaImage image;
        bool shown{};
        for (unsigned retry = 0; retry < 8 && !shown; ++retry)
            shown = renderer.render(scene, {}, &image);
        require(shown, "GPU fixture render deferred");
        return image;
    };
    auto hash = [](const RgbaImage &image) {
        return project::sha256({reinterpret_cast<const char *>(image.rgba.data()), image.rgba.size()});
    };
    const auto initial = renderer.resourceStatistics();
    try {
        RgbaImage texture{2, 2, {255, 40, 10, 255, 10, 255, 40, 255, 40, 10, 255, 255, 255, 255, 40, 128}};
        const auto albedo = renderer.uploadSpriteTexture(texture);
        RgbaImage normal{
            2, 2, {128, 128, 255, 255, 128, 128, 255, 255, 128, 128, 255, 255, 128, 128, 255, 255}};
        const auto data = renderer.uploadDataTexture(normal);
        MeshData geometry;
        geometry.vertices = {{{-1, 0, 0}, {0, 0, 1}, {0, 0}},
                             {{1, 0, 0}, {0, 0, 1}, {1, 0}},
                             {{0, 2, 0}, {0, 0, 1}, {.5F, 1}}};
        geometry.indices = {0, 1, 2};
        for (auto &v : geometry.vertices)
            v.weights = {1, 0, 0, 0};
        const auto mesh = renderer.uploadMesh(geometry);
        RenderScene scene;
        scene.clearColor = {.03F, .07F, .13F};
        scene.camera.eye = {0, 1, 6};
        scene.camera.target = {0, 1, 0};
        scene.pixels = {320, 240, false, true, false};
        MeshInstance triangle{Primitive::box, {}, Material{{1, 1, 1}}};
        triangle.mesh = mesh;
        triangle.source = 1;
        triangle.artAsset = "original-owned-skinned-triangle";
        triangle.material.texture = albedo;
        triangle.material.normalTexture = data;
        triangle.material.roughness = .6F;
        triangle.skin = std::make_shared<const std::vector<Matrix>>(
            std::vector<Matrix>{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, .1F, 0, 0, 1}});
        scene.meshes.push_back(triangle);
        SpriteInstance sprite;
        sprite.texture = albedo;
        sprite.position = {1.6F, .6F, 0};
        sprite.size = {1, 1};
        sprite.source = 2;
        sprite.clip = "original-owned-directional-pose";
        sprite.directionCount = 4;
        sprite.direction = 2;
        sprite.frame = 1;
        sprite.animationSeconds = .25;
        sprite.animationDuration = 1;
        sprite.animationLoop = true;
        sprite.logicalSize = {16, 16};
        sprite.sourceSize = {2, 2};
        sprite.artAsset = "owned-directional-billboard";
        scene.sprites.push_back(sprite);
        auto background = sprite;
        background.position = {-2, 1, -1};
        background.layer = -1;
        scene.backgrounds.push_back(background);
        scene.graphics = graphicsPreset(Quality::low);
        scene.graphics.enabled = true;
        scene.graphics.toneMap = ToneMap::none;
        scene.lights.push_back({});
        scene.atmosphere.enabled = true;
        scene.atmosphere.sky = true;
        scene.atmosphere.clouds = .25F;
        scene.atmosphere.seconds = 4.25;
        scene.presentationSeconds = 4.25;
        auto ui = std::make_shared<UIPresentation>();
        auto profile = std::make_shared<UIProfile>();
        UIBinding binding;
        binding.id = "owned-hud";
        binding.source = "owned-hud";
        binding.required = false;
        binding.bounds = {20, 20, 60, 12};
        binding.color = {.8F, .2F, .1F, .9F};
        profile->bindings.push_back(binding);
        ui->profile = profile;
        auto state = std::make_shared<UIFrameState>();
        state->width = 320;
        state->height = 240;
        state->sourceFrame = 1;
        state->provenance = "Original authored renderer fixture UI observation at source frame one";
        state->scene = "owned-static-ui";
        UIElementState element;
        element.id = "owned-hud";
        element.sourceFrame = 1;
        element.category = UICategory::hud;
        element.confidence = UIConfidence::verified;
        element.provenance = "Original authored renderer fixture";
        state->elements.push_back(element);
        ui->state = state;
        ui->sourceFrame = 1;
        scene.ui = ui;
        scene = renderer.presentationSnapshot(scene);
        auto image = render(scene);
        auto noUiScene = scene;
        noUiScene.ui.reset();
        const auto noUi = render(noUiScene);
        require(hash(noUi) != hash(image), "Owned UI inclusion policy did not affect actual rendered pixels");
        writeScreenshot(root / "no-ui.png", noUi);
        std::set<std::uint32_t> colors;
        for (std::size_t i = 0; i < image.rgba.size(); i += 4) {
            std::uint32_t p{};
            std::memcpy(&p, image.rgba.data() + i, 4);
            colors.insert(p);
        }
        require(colors.size() > 8, "Owned 3D fixture did not produce usable nonuniform graphics");
        Origin origin;
        origin.system = "owned-renderer";
        origin.backend = "renderer-fixture";
        origin.backendVersion = "1";
        origin.backendRevision = "original-m27-renderer-fixture-1";
        origin.gameSha256 = project::sha256("Original M27 mesh sprite UI environment fixture source");
        origin.observationFrame = 1;
        origin.observedCamera = scene.camera;
        origin.cameraConfidence = "authored renderer camera";
        origin.geometryConfidence = "authored renderer mesh, not extracted native game-world geometry";
        origin.provenance =
            "Original MIT renderer acceptance fixture; no emulator, ROM, BIOS or commercial assets";
        origin.observationEvidence = {{"expectedReadbackSha256", hash(image)},
                                      {"viewportWidth", image.width},
                                      {"viewportHeight", image.height},
                                      {"nativeExecution", false}};
        Reader reader{[&](auto id) { return renderer.captureTexture(id); },
                      [&](auto id) { return renderer.captureMesh(id); }};
        start = std::chrono::steady_clock::now();
        auto packet = take(scene, origin, reader);
        timing["snapshotMs"] = elapsed();
        phase = "write";
        start = std::chrono::steady_clock::now();
        write(root / "owned-3d.mrrscene", packet);
        timing["hashAndWriteMs"] = elapsed();
        start = std::chrono::steady_clock::now();
        auto reopened = read(root / "owned-3d.mrrscene");
        timing["readAndIntegrityMs"] = elapsed();
        const auto immutable = project::fileSha256(root / "owned-3d.mrrscene", 256ULL * 1024 * 1024);
        const auto variant = [&](RenderScene view, std::string name) {
            auto pixels = render(view);
            auto identity = origin;
            identity.id.clear();
            identity.observationEvidence["expectedReadbackSha256"] = hash(pixels);
            write(root / (name + ".mrrscene"), take(view, identity, reader));
        };
        auto flat = scene;
        flat.meshes.clear();
        flat.graphics.enabled = false;
        flat.atmosphere.enabled = false;
        flat.camera.projection = Projection::orthographic;
        flat.sprites[0].space = SpriteSpace::screen;
        flat.sprites[0].position = {100, 120, 0};
        flat.sprites[0].size = {64, 64};
        flat.backgrounds.clear();
        variant(flat, "owned-2d");
        auto hybrid = scene;
        hybrid.meshes.clear();
        hybrid.camera.projection = Projection::orthographic;
        variant(hybrid, "owned-25d");
        phase = "GPU-restore";
        start = std::chrono::steady_clock::now();
        auto loaded = std::make_unique<Loaded>(renderer, reopened);
        timing["uploadMs"] = elapsed();
        auto restored = render(loaded->scene());
        require(image.rgba == restored.rgba,
                "Owned custom mesh/sprite/UI/pose/environment restoration differs");
        writeScreenshot(root / "original.png", image);
        auto workspace = Workspace::create(root / "project", root / "owned-3d.mrrscene");
        const auto focused =
            frameObject(workspace->draft(), 0, scene.camera, float(image.width) / float(image.height));
        workspace->edit("Frame selected and bookmark authored camera", [&](auto &s) {
            auto c = focused;
            c.projection = Projection::orthographic;
            s["scene"]["camera"] = c;
            s["bookmarks"].push_back(c);
        });
        require(hash(render(loaded->resolve(workspace->draft()))) != hash(image),
                "Offline camera focus/projection did not change actual presentation");
        workspace->session().undo();
        require(render(loaded->resolve(workspace->draft())).rgba == image.rgba,
                "Camera undo did not restore captured viewpoint");
        workspace->session().redo();
        require(workspace->state()["bookmarks"].size() == 1, "Camera bookmark redo failed");
        workspace->session().undo();
        auto changed = *workspace->draft()->textures.at(1);
        for (std::size_t i = 0; i < changed.image.rgba.size(); i += 4) {
            changed.image.rgba[i] = 10;
            changed.image.rgba[i + 1] = 30;
            changed.image.rgba[i + 2] = 240;
        }
        auto candidate = replaceTexture(workspace->draft(), 1, changed, "original-owned-blue-texture-v2");
        std::unique_ptr<Loaded> edited;
        phase = "replacement";
        workspace->replace(candidate, "original-owned-blue-texture-v2",
                           [&](auto p) { edited = std::make_unique<Loaded>(renderer, p); });
        auto replacement = render(edited->resolve(workspace->draft()));
        require(hash(image) != hash(replacement), "Replacement texture did not affect actual Vulkan output");
        workspace->session().undo();
        require(render(loaded->resolve(workspace->draft())).rgba == image.rgba,
                "Undo failed to restore actual original pixels");
        workspace->session().redo();
        require(render(edited->resolve(workspace->draft())).rgba == replacement.rgba,
                "Redo failed to restore actual replacement pixels");
        phase = "comparisons";
        start = std::chrono::steady_clock::now();
        auto comparison = compatibility::compareImages(image, replacement);
        timing["comparisonMs"] = elapsed();
        require(comparison.changedFraction && *comparison.changedFraction > 0,
                "Measured comparison unavailable");
        workspace->comparison(image, replacement, presentation(workspace->draft()).at("camera"));
        writeScreenshot(root / "side-by-side.png", comparison.sideBySide);
        writeScreenshot(root / "overlay.png", comparison.overlay);
        writeScreenshot(root / "difference.png", comparison.difference);
        auto split = replacement;
        for (unsigned y = 0; y < split.height; ++y)
            for (unsigned x = 0; x < split.width / 3; ++x)
                for (unsigned c = 0; c < 4; ++c)
                    split.rgba[(std::size_t(y) * split.width + x) * 4 + c] =
                        image.rgba[(std::size_t(y) * image.width + x) * 4 + c];
        writeScreenshot(root / "split-one-third.png", split);
        workspace->review("mesh/0", "replaced",
                          "Original owned blue texture revision applied to the captured material");
        workspace->verifyOffline("mesh/0", 1,
                                 "Actual same-camera Vulkan material output, undo and redo reviewed against "
                                 "original fixture expectation; offline only");
        workspace->review("sprite/0", "intentionally-original",
                          "Intentional original directional pose presentation");
        require(workspace->coverage()["denominator"] == 3 &&
                    workspace->coverage()["counts"]["verified"] == 1 &&
                    workspace->coverage()["counts"]["unknown"] == 1,
                "Explicit capture inventory counts incorrect");
        auto secondOrigin = origin;
        secondOrigin.observationFrame = 2;
        secondOrigin.id.clear();
        auto secondScene = scene;
        auto added = triangle;
        added.source = 3;
        added.transform.position = {-1.2F, 0, -.5F};
        added.artAsset = "original-owned-new-observed-instance";
        secondScene.meshes.push_back(added);
        secondOrigin.observationEvidence["expectedReadbackSha256"] = hash(render(secondScene));
        auto second = take(secondScene, secondOrigin, reader);
        write(root / "second-view.mrrscene", second);
        workspace->addInventory(root / "second-view.mrrscene");
        require(workspace->coverage()["denominator"] == 7,
                "Second captured inventory with additional observed instance denominator incorrect");
        workspace->screenshot(root / "edited.png", replacement, "owned offline replacement");
        workspace->session().autosave();
        workspace->session().save();
        auto saved = workspace->state();
        workspace.reset();
        workspace = Workspace::open(root / "project");
        require(workspace->state() == saved,
                "Offline reviews, replacements and comparisons did not survive reopening");
        require(project::fileSha256(root / "owned-3d.mrrscene", 256ULL * 1024 * 1024) == immutable,
                "Original capture modified");
        phase = "partial-and-invalid";
        auto partialReader = reader;
        partialReader.mesh = {};
        auto partial = take(scene, origin, partialReader);
        write(root / "missing-resource.mrrscene", partial);
        bool refused{};
        try {
            Loaded rejected(renderer, read(root / "missing-resource.mrrscene"));
        } catch (const std::exception &) {
            refused = true;
        }
        require(refused, "Incomplete resources activated");
        auto invalid = geometry;
        invalid.indices = {0, 60000, 2};
        refused = false;
        try {
            (void)replaceMesh(workspace->draft(), 0, invalid, triangle.material, "invalid-owned-topology");
        } catch (const std::exception &) {
            refused = true;
        }
        require(refused, "Invalid mesh accepted");
        start = std::chrono::steady_clock::now();
        auto coverage = workspace->coverage();
        auto usage = workspace->usage();
        timing["coverageAndUsageMs"] = elapsed();
        edited.reset();
        loaded.reset();
        renderer.releaseMesh(mesh);
        renderer.releaseSpriteTexture(albedo);
        renderer.releaseSpriteTexture(data);
        const auto retired = renderer.resourceStatistics();
        require(retired.meshes == initial.meshes && retired.textures == initial.textures,
                "Offline resource retirement leaked GPU meshes/textures");
        auto memory = processMemoryStatistics();
        workspace->session().close(project::Close::save);
        project::atomicJson(root, "qualification.json",
                            {{"status", "passed"},
                             {"fixture", "original renderer 3D/2.5D with mesh, skin pose, directional "
                                         "sprite, material maps, lights, atmosphere, static UI"},
                             {"sourceCaptureSha256", immutable},
                             {"readbackSha256", hash(image)},
                             {"editedReadbackSha256", hash(replacement)},
                             {"sameCameraRestorationByteIdentical", true},
                             {"replacementUndoRedoPixelsVerified", true},
                             {"coverage", coverage},
                             {"usage", usage},
                             {"timings", timing},
                             {"privateCommitBytes", memory.privateCommit},
                             {"validation", renderer.validationEnabled()},
                             {"nativeBackendCalls", 0},
                             {"nativeStateCalls", 0},
                             {"resourceRetirementBalanced", true}});
        return 0;
    } catch (const std::exception &e) {
        project::atomicJson(root, "failed.json",
                            {{"phase", phase}, {"error", e.what()}, {"timings", timing}});
        throw;
    }
}
} // namespace mrr::scene_capture
