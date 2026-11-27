// SPDX-License-Identifier: MIT
#include "EnvironmentDemo.hpp"
#include <ModernRetro3dRenderer/Environment.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <backends/imgui_impl_sdl3.h>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace mrr {
namespace {
void expect(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}
RgbaImage capture(IRenderer &renderer, const RenderScene &scene) {
    RgbaImage out;
    for (unsigned i = 0; i < 8; ++i)
        if (renderer.render(scene, {}, &out))
            return out;
    throw std::runtime_error("Environment capture unavailable");
}
unsigned difference(const RgbaImage &a, const RgbaImage &b) {
    expect(a.width == b.width && a.height == b.height, "Environment capture extent changed");
    unsigned count = 0;
    for (std::size_t i = 0; i < a.rgba.size(); i += 4)
        count += std::abs(int(a.rgba[i]) - b.rgba[i]) + std::abs(int(a.rgba[i + 1]) - b.rgba[i + 1]) +
                     std::abs(int(a.rgba[i + 2]) - b.rgba[i + 2]) >
                 12;
    return count;
}
void save(const RgbaImage &image, const char *name) {
    auto *surface =
        SDL_CreateSurfaceFrom(int(image.width), int(image.height), SDL_PIXELFORMAT_RGBA32,
                              const_cast<std::uint8_t *>(image.rgba.data()), int(image.width * 4));
    expect(surface, "Cannot create environment image");
    const auto okay = SDL_SavePNG(surface, name);
    SDL_DestroySurface(surface);
    expect(okay, "Cannot save environment image");
}
} // namespace
int runEnvironmentDemo(IRenderer &renderer, SDL_Window &window, bool smoke) {
    using namespace environment;
    const auto caps = renderer.graphicsCapabilities();
    expect(caps.hdr && caps.sampledDepth, "Environment demo requires HDR and sampled depth");
    const auto root = std::filesystem::path(SDL_GetBasePath()) / "profiles";
    auto profile = environment::loadProfile(root, root / "environments/owned-showroom.json");
    struct Owned {
        IRenderer &renderer;
        Resources handles;
        std::vector<TextureId> extra;
        ~Owned() {
            if (handles.plane)
                renderer.releaseMesh(handles.plane);
            for (auto id : {handles.particle, handles.foliage, handles.decal, handles.sky})
                if (id)
                    renderer.releaseSpriteTexture(id);
            for (auto id : extra)
                renderer.releaseSpriteTexture(id);
        }
    } owned{renderer, {}, {}};
    owned.handles.particle = renderer.uploadSpriteTexture(particleImage());
    owned.handles.foliage = renderer.uploadSpriteTexture(vegetationImage());
    owned.handles.decal = renderer.uploadSpriteTexture(decalImage());
    owned.handles.plane = renderer.uploadMesh(planeMesh(32));
    std::array<RgbaImage, 6> cube;
    constexpr std::array<std::array<std::uint8_t, 3>, 6> colors{
        {{210, 90, 50}, {40, 120, 180}, {100, 170, 230}, {55, 65, 50}, {110, 155, 75}, {145, 90, 165}}};
    for (unsigned i = 0; i < 6; ++i)
        cube[i] = {1, 1, {colors[i][0], colors[i][1], colors[i][2], 255}};
    owned.handles.sky = renderer.uploadSpriteTexture(cubePanorama(cube));
    RgbaImage checker{8, 8, std::vector<std::uint8_t>(8 * 8 * 4, 255)};
    for (unsigned y = 0; y < 8; ++y)
        for (unsigned x = 0; x < 8; ++x)
            for (unsigned c = 0; c < 3; ++c)
                checker.rgba[(y * 8 + x) * 4 + c] = ((x / 2 + y / 2) % 2) ? 220 : 70;
    const auto checkerTexture = renderer.uploadSpriteTexture(checker);
    owned.extra.push_back(checkerTexture);
    RenderScene base;
    base.camera = {{9, 6, 11}, {0, .4F, 0}, Projection::perspective, .72F, 8, .1F, 100};
    base.clearColor = {.015F, .025F, .04F};
    base.graphics = graphicsPreset(Quality::high);
    base.graphics.ssr = false;
    base.graphics.bloom = false;
    base.graphics.fogDensity = .008F;
    base.meshes.push_back({Primitive::box, {{0, -.3F, 0}, {}, {16, .6F, 14}}, {{.22F, .26F, .18F}}, 1});
    base.meshes.front().material.texture = checkerTexture;
    base.meshes.front().uvRepeat = {8, 8};
    for (unsigned i = 0; i < 5; ++i)
        base.meshes.push_back({Primitive::box,
                               {{float(i) * 2 - 4, .6F, -1}, {0, .2F * float(i), 0}, {1, 1.2F, 1}},
                               {{.2F + .1F * i, .15F, .08F + .12F * i}},
                               2 + i});
    Controller controller;
    controller.activate(profile, profile->binding);
    Decals decals;
    Context context;
    context.worldAvailable = true;
    context.positionConfidence = Confidence::authored;
    context.camera = base.camera.eye;
    auto prepare = [&](std::string_view state, std::uint64_t frame, Quality quality = Quality::high) {
        controller.userOverride(std::string(state));
        context.frame = frame;
        auto scene = base;
        scene.graphics = graphicsPreset(quality);
        scene.graphics.bloom = false;
        scene.graphics.ssr = false;
        const auto &current = controller.advance(context);
        decals.observe(current);
        const auto stats = append(scene, current, owned.handles, decals, quality);
        return std::pair{std::move(scene), stats};
    };
    if (smoke) {
        auto original = capture(renderer, prepare("original", 0).first);
        nlohmann::json report{
            {"type", "mrr-environment-gpu"},
            {"scope", "original renderer-authored presentation fixture; no native game/state claim"},
            {"device", renderer.deviceName()},
            {"independentBlend", caps.independentBlend},
            {"validation", renderer.validationEnabled()},
            {"cases", nlohmann::json::array()}};
        std::uint64_t frame = 60;
        for (auto name : {"clear", "water", "storm", "snow", "forest", "underwater", "cubemap"}) {
            auto [scene, stats] = prepare(name, frame);
            auto image = capture(renderer, scene);
            const auto changed = difference(original, image);
            expect(changed > 100, "Environment state did not change visible output");
            expect(image.rgba == capture(renderer, scene).rgba,
                   "Same source frame environment render is not repeatable");
            if (std::string_view(name) == "water") {
                save(image, "environment-water.png");
                auto flat = scene;
                for (auto &mesh : flat.meshes)
                    mesh.material.environment.waveAmplitude = 0;
                expect(difference(image, capture(renderer, flat)) > 20,
                       "Water displacement/normal animation did not affect output");
                auto reflected = scene;
                reflected.graphics.reflectionIntensity = 1.5F;
                auto noReflection = reflected;
                for (auto &mesh : noReflection.meshes)
                    if (mesh.material.environment.surface == EnvironmentSurface::water)
                        mesh.material.environment.reflection = 0;
                expect(difference(capture(renderer, reflected), capture(renderer, noReflection)) > 20,
                       "Water environment/Fresnel reflection did not affect output");
                if (caps.independentBlend) {
                    auto refracted = scene;
                    for (auto &mesh : refracted.meshes)
                        mesh.material.environment.shoreline = false;
                    auto noRefraction = refracted;
                    for (auto &mesh : noRefraction.meshes)
                        mesh.material.environment.refraction = 0;
                    expect(difference(capture(renderer, refracted), capture(renderer, noRefraction)) > 10,
                           "Screen-space refraction did not affect output");
                }
            }
            if (std::string_view(name) == "forest") {
                auto still = scene;
                still.atmosphere.windSpeed = 0;
                still.atmosphere.gust = 0;
                for (auto &sprite : still.sprites)
                    sprite.environment.wind = 0;
                expect(difference(image, capture(renderer, still)) > 20,
                       "Foliage wind did not affect output");
                save(image, "environment-forest.png");
            }
            if (std::string_view(name) == "underwater")
                save(image, "environment-underwater.png");
            auto timing = renderer.renderTimings();
            report["cases"].push_back({{"state", name},
                                       {"changedPixels", changed},
                                       {"water", stats.water},
                                       {"foliage", stats.foliage},
                                       {"particles", stats.precipitation},
                                       {"gpuMs", timing.frame.value_or(0)},
                                       {"targetBytes", timing.targetBytes}});
            frame += 120;
        }
        RenderScene native2d;
        native2d.camera = {{0, 2, 12}, {}};
        native2d.sourceView = SourceView{checkerTexture, 8, 8, SourceViewMode::original};
        native2d.pixels = {8, 8, false, true, true, true};
        const auto nativeImage = capture(renderer, native2d);
        auto enhanced2d = native2d;
        enhanced2d.sourceView.reset();
        enhanced2d.preserveWorldAspect = true;
        enhanced2d.graphics = graphicsPreset(Quality::high);
        enhanced2d.graphics.toneMap = ToneMap::none;
        enhanced2d.graphics.bloom = false;
        SpriteInstance nativeBackground;
        nativeBackground.texture = checkerTexture;
        nativeBackground.space = SpriteSpace::screen;
        nativeBackground.pivot = {0, 0};
        nativeBackground.size = {8, 8};
        nativeBackground.style.depthTest = false;
        nativeBackground.style.depthWrite = false;
        nativeBackground.style.fog = false;
        enhanced2d.backgrounds.push_back(nativeBackground);
        State planar;
        planar.enabled = true;
        planar.presentation.space = Space::enhanced2d;
        planar.seconds = 22;
        auto neutral2d = enhanced2d;
        append(neutral2d, planar, owned.handles, decals);
        expect(difference(nativeImage, capture(renderer, neutral2d)) == 0,
               "Neutral enhanced-2D underlay changed source viewport/color");
        planar.presentation.weather = Weather::rain;
        planar.presentation.intensity = .7F;
        planar.presentation.particleBudget = 64;
        planar.presentation.emission.bounds = {{0, 0, -1}, {8, 8, 1}};
        auto rain2d = enhanced2d;
        append(rain2d, planar, owned.handles, decals);
        expect(difference(nativeImage, capture(renderer, rain2d)) > 100,
               "Low-alpha enhanced-2D precipitation was discarded");
        report["enhanced2d"] = {{"neutralUnderlayMatched", true}, {"lowAlphaRainVisible", true}};
        auto optics = prepare("cubemap", frame++).first;
        Material glass{{.6F, .8F, .9F}};
        glass.alpha = Material::Alpha::blend;
        glass.opacity = .3F;
        glass.roughness = .06F;
        glass.environment.surface = EnvironmentSurface::glass;
        glass.environment.refraction = .03F;
        glass.castShadow = false;
        optics.meshes.push_back({Primitive::box, {{1, 1.5F, 3}, {0, .3F, 0}, {3, 3, .4F}}, glass, {}});
        auto glassImage = capture(renderer, optics);
        auto noGlass = optics;
        noGlass.meshes.pop_back();
        expect(difference(glassImage, capture(renderer, noGlass)) > 100,
               "Transparent environment glass did not render");
        Material mirror{{.9F, .9F, .9F}};
        mirror.metallic = 1;
        mirror.roughness = .03F;
        mirror.environment.surface = EnvironmentSurface::mirror;
        mirror.castShadow = false;
        optics.meshes.push_back({Primitive::box, {{-3, 1.5F, 3}, {0, -.3F, 0}, {2, 3, .3F}}, mirror, {}});
        auto mirrorImage = capture(renderer, optics);
        auto noMirrorReflection = optics;
        noMirrorReflection.meshes.back().material.environment.reflection = 0;
        expect(difference(mirrorImage, capture(renderer, noMirrorReflection)) > 100,
               "Environment-only mirror reflection did not render");
        auto scroll = optics;
        scroll.meshes.front().material.uvOffset = {.125F, 0};
        expect(difference(mirrorImage, capture(renderer, scroll)) > 100,
               "Animated material UV transform did not affect output");
        auto night = optics;
        night.atmosphere.zenith = {.003F, .008F, .02F};
        night.atmosphere.horizon = {.015F, .02F, .04F};
        night.atmosphere.skyMode = 0;
        night.atmosphere.sunIntensity = 0;
        night.atmosphere.moonIntensity = .2F;
        night.atmosphere.stars = 1;
        expect(difference(mirrorImage, capture(renderer, night)) > 100,
               "Configured night sky did not affect output");
        report["specialMaterials"] = {{"glass", true},
                                      {"mirrorTechnique", "environment-only"},
                                      {"materialUvTransform", true},
                                      {"configuredNightSky", true},
                                      {"cubemapTechnique", "six-face conversion to panorama"}};
        // Exercise preset changes and swapchain recreation with the same prepared resources.
        auto uploads = renderer.resourceStatistics();
        for (auto quality : {Quality::low, Quality::medium, Quality::high, Quality::ultra}) {
            auto [scene, stats] = prepare("forest", frame++, quality);
            capture(renderer, scene);
            report["cases"].push_back({{"preset", unsigned(quality)},
                                       {"foliage", stats.foliage},
                                       {"particles", stats.precipitation}});
        }
        struct Measure {
            const char *name;
            const char *state;
            Quality quality = Quality::high;
            bool refraction = true, reflection = true, wind = true, decal = false;
        };
        const std::array measurements{
            Measure{"baseline", "original"},
            Measure{"sky", "clear"},
            Measure{"cubemap-panorama", "cubemap"},
            Measure{"water", "water"},
            Measure{"water-no-refraction", "water", Quality::high, false},
            Measure{"water-no-environment-reflection", "water", Quality::high, true, false},
            Measure{"underwater", "underwater"},
            Measure{"rain-wind", "storm"},
            Measure{"snow", "snow"},
            Measure{"foliage", "forest"},
            Measure{"foliage-no-wind", "forest", Quality::high, true, true, false},
            Measure{"source-event-decals", "clear", Quality::high, true, true, true, true},
            Measure{"foliage-low", "forest", Quality::low},
            Measure{"foliage-medium", "forest", Quality::medium},
            Measure{"foliage-high", "forest", Quality::high},
            Measure{"foliage-ultra", "forest", Quality::ultra}};
        auto performance = nlohmann::json{
            {"type", "mrr-environment-performance"},
            {"device", renderer.deviceName()},
            {"validation", renderer.validationEnabled()},
            {"samplesPerCase", 32},
            {"warmupFramesPerCase", 4},
            {"scope",
             "isolated frozen authored showroom; CPU preparation includes controller and scene copy/append; "
             "GPU query is the preceding render of the same frozen case; no retail performance claim"},
            {"cases", nlohmann::json::array()}};
        for (const auto &measure : measurements) {
            const auto frozenFrame = frame++;
            auto build = [&] {
                auto scene = prepare(measure.state, frozenFrame, measure.quality).first;
                for (auto &mesh : scene.meshes) {
                    if (!measure.refraction)
                        mesh.material.environment.refraction = 0;
                    if (!measure.reflection && mesh.material.environment.surface == EnvironmentSurface::water)
                        mesh.material.environment.reflection = 0;
                }
                if (!measure.wind)
                    for (auto &sprite : scene.sprites)
                        sprite.environment.wind = 0;
                if (measure.decal) {
                    State state;
                    state.enabled = true;
                    state.context.worldAvailable = true;
                    state.context.eventConfidence = Confidence::verified;
                    state.presentation = profile->states.at("clear");
                    state.presentation.decals.push_back(
                        {"melee",
                         "Controlled original renderer source-event/flat-floor fixture; not native gameplay "
                         "evidence",
                         true});
                    state.context.terrain = std::make_shared<const std::vector<TerrainSolid>>(
                        std::vector<TerrainSolid>{{{{-8, -1, -7}, {8, 0, 7}}, TerrainKind::floor}});
                    for (unsigned i = 0; i < 32; ++i)
                        state.context.events.push_back({GameplayEventType::melee,
                                                        {},
                                                        1 + i,
                                                        {},
                                                        {float(i % 8) - 3.5F, 1, float(i / 8) + 1}});
                    Decals events;
                    auto initial = state;
                    initial.context.events.clear();
                    events.observe(initial);
                    state.context.frame = 1;
                    events.observe(state);
                    environment::append(scene, state, owned.handles, events, measure.quality);
                }
                return scene;
            };
            for (unsigned i = 0; i < 4; ++i)
                expect(renderer.render(build(), {}), "Environment benchmark warmup deferred");
            std::vector<double> cpu, gpu;
            RenderTimings timings;
            const auto resident = renderer.resourceStatistics();
            for (unsigned i = 0; i < 32; ++i) {
                const auto start = std::chrono::steady_clock::now();
                auto scene = build();
                cpu.push_back(
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                        .count());
                expect(renderer.render(scene, {}), "Environment benchmark sample deferred");
                timings = renderer.renderTimings();
                if (timings.frame)
                    gpu.push_back(*timings.frame);
            }
            expect(renderer.resourceStatistics().meshUploads == resident.meshUploads &&
                       renderer.resourceStatistics().textureUploads == resident.textureUploads,
                   "Benchmark re-uploaded prepared resources");
            auto c = sampleStatistics(cpu), g = sampleStatistics(gpu);
            performance["cases"].push_back(
                {{"name", measure.name},
                 {"quality", unsigned(measure.quality)},
                 {"cpuPrepareMeanMs", c.mean},
                 {"cpuPrepareP95Ms", c.p95},
                 {"gpuSamples", g.count},
                 {"gpuMeanMs", gpu.empty() ? nlohmann::json(nullptr) : nlohmann::json(g.mean)},
                 {"gpuP95Ms", gpu.empty() ? nlohmann::json(nullptr) : nlohmann::json(g.p95)},
                 {"targetBytes", timings.targetBytes},
                 {"meshBytes", resident.meshBytes},
                 {"textureBytes", resident.textureBytes},
                 {"instances", timings.instances},
                 {"draws", timings.submittedDraws},
                 {"uploadedDuringSamples", false}});
        }
        std::ofstream measured("environment-performance.json");
        measured << performance.dump(2) << '\n';
        expect(bool(measured), "Environment performance evidence write failed");
        renderer.resize();
        capture(renderer, prepare("water", frame++).first);
        expect(renderer.resourceStatistics().meshUploads == uploads.meshUploads &&
                   renderer.resourceStatistics().textureUploads == uploads.textureUploads,
               "Environment transitions uploaded duplicate assets");
        const auto restored = capture(renderer, prepare("original", frame++).first);
        expect(difference(original, restored) == 0,
               "Environment disable did not restore original presentation");
        std::ofstream output("environment-gpu.json");
        output << report.dump(2) << '\n';
        expect(bool(output), "Environment evidence write failed");
        std::cout << "Environment GPU passed: owned sky/water/refraction/underwater/weather/foliage, "
                     "repeated-frame images, presets, resize, resource reuse and Original restoration. "
                     "Native recovery and retail semantics not tested here.\n";
        return 0;
    }
    std::string selected = "water";
    bool running = true, paused = false;
    std::uint64_t frame = 0;
    int quality = 2;
    auto last = std::chrono::steady_clock::now();
    double accumulator = 0;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT)
                running = false;
            if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
                renderer.resize();
        }
        auto now = std::chrono::steady_clock::now();
        if (!paused)
            accumulator += std::min(.1, std::chrono::duration<double>(now - last).count());
        last = now;
        while (accumulator >= 1. / 60) {
            ++frame;
            accumulator -= 1. / 60;
        }
        auto [scene, stats] = prepare(selected, frame, Quality(quality));
        renderer.render(scene, [&] {
            ImGui::Begin("Environment presentation showroom");
            ImGui::TextWrapped("Original authored renderer content. This preview does not run a native game "
                               "or verify swimming/collision semantics.");
            for (const auto &[id, state] : profile->states)
                if (ImGui::RadioButton(state.name.c_str(), selected == id))
                    selected = id;
            ImGui::Checkbox("Pause presentation clock", &paused);
            ImGui::Combo("Quality", &quality, "Low\0Medium\0High\0Ultra\0");
            ImGui::Text("Water %u, foliage %u, particles %u, skipped %u", stats.water, stats.foliage,
                        stats.precipitation, stats.dropped);
            ImGui::TextWrapped("%s", controller.state().diagnostic.c_str());
            ImGui::Text("Source frame %llu, presentation %.2fs", static_cast<unsigned long long>(frame),
                        controller.state().seconds);
            ImGui::TextWrapped("Reflection: environment map. Refraction: depth-checked screen distortion. "
                               "Fog/caustics/clouds are presentation approximations.");
            renderer.graphicsControls(scene);
            ImGui::End();
        });
    }
    static_cast<void>(window);
    return 0;
}
} // namespace mrr
