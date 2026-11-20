// SPDX-License-Identifier: MIT
#include "GraphicsDemo.hpp"
#include <ModernRetro3dRenderer/Particles.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <backends/imgui_impl_sdl3.h>
#include <chrono>
#include <cmath>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <stdexcept>

namespace mrr {
namespace {
void expect(bool value, const char *message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}
RgbaImage capture(IRenderer &renderer, const RenderScene &scene) {
    RgbaImage result;
    for (unsigned i = 0; i < 5; ++i) {
        if (renderer.render(scene, {}, &result)) {
            return result;
        }
    }
    throw std::runtime_error("Graphics test could not capture a frame");
}
unsigned difference(const RgbaImage &a, const RgbaImage &b) {
    expect(a.width == b.width && a.height == b.height, "Graphics capture size changed");
    unsigned count{};
    for (std::size_t i = 0; i < a.rgba.size(); i += 4) {
        count += std::abs(int(a.rgba[i]) - b.rgba[i]) + std::abs(int(a.rgba[i + 1]) - b.rgba[i + 1]) +
                     std::abs(int(a.rgba[i + 2]) - b.rgba[i + 2]) >
                 12;
    }
    return count;
}
RenderScene showroom(TextureId texture, TextureId normal, TextureId orm, TextureId environment) {
    RenderScene scene;
    scene.camera = {{9, 7, 13}, {0, 1, 0}, Projection::perspective, .72F, 8, .1F, 100};
    scene.clearColor = {.012F, .018F, .03F};
    scene.graphics = graphicsPreset(Quality::high);
    scene.graphics.ssr = false;
    scene.graphics.fogDensity = .012F;
    scene.environment = environment;
    Light sun;
    sun.shadow = true;
    sun.intensity = 2;
    scene.lights.push_back(sun);
    Light lamp;
    lamp.type = LightType::point;
    lamp.position = {-3, 3, 2};
    lamp.color = {1, .18F, .05F};
    lamp.intensity = 80;
    lamp.range = 12;
    scene.lights.push_back(lamp);
    Light spot;
    spot.type = LightType::spot;
    spot.position = {4, 7, 4};
    spot.direction = {-.35F, -1, -.5F};
    spot.color = {.15F, .5F, 1};
    spot.intensity = 180;
    spot.range = 20;
    spot.shadow = true;
    scene.lights.push_back(spot);
    Material floor{{.16F, .20F, .24F}};
    floor.roughness = .35F;
    floor.metallic = .4F;
    scene.meshes.push_back({Primitive::box, {{0, -.2F, 0}, {}, {16, .4F, 13}}, floor, {}});
    const std::array<Vec3, 7> colors{{{.35F, .29F, .24F},
                                      {.7F, .72F, .76F},
                                      {.23F, .28F, .22F},
                                      {.9F, .06F, .025F},
                                      {.12F, .26F, .34F},
                                      {.05F, .8F, .6F},
                                      {.15F, .5F, .85F}}};
    const std::array roughness{.95F, .08F, .6F, .3F, .9F, .5F, .1F};
    for (unsigned i = 0; i < colors.size(); ++i) {
        Material m{colors[i]};
        m.roughness = roughness[i];
        m.metallic = (i == 1 || i == 2) ? 1.F : 0.F;
        if (i == 0 || i == 2 || i == 4) {
            m.normalTexture = normal;
            m.ormTexture = orm;
        }
        if (i == 5) {
            m.emission = 8;
        }
        if (i == 6) {
            m.alpha = Material::Alpha::blend;
            m.opacity = .45F;
        }
        scene.meshes.push_back(
            {i == 1 ? Primitive::crystal : Primitive::box,
             {{(float(i % 4) - 1.5F) * 2.5F, 1.1F, i < 4 ? 0.F : -3.F}, {0, .25F, 0}, {1.7F, 2.2F, 1.7F}},
             m,
             {}});
    }
    SpriteInstance sprite;
    sprite.texture = texture;
    sprite.position = {0, .02F, 3};
    sprite.size = {1.5F, 2.1F};
    sprite.style.lighting = SpriteLighting::directional;
    sprite.style.shadow = SpriteShadow::proxy;
    scene.sprites.push_back(sprite);
    return scene;
}
} // namespace
int runGraphicsDemo(IRenderer &renderer, SDL_Window &window, bool smoke) {
    const auto caps = renderer.graphicsCapabilities();
    expect(caps.hdr && caps.sampledDepth, "Advanced demo requires float color targets and sampled depth");
    struct Textures {
        IRenderer &renderer;
        std::vector<TextureId> ids;
        ~Textures() {
            for (auto id : ids) {
                renderer.releaseSpriteTexture(id);
            }
        }
        TextureId color(RgbaImage image, bool linear = false) {
            const auto id = linear ? renderer.uploadDataTexture(image) : renderer.uploadSpriteTexture(image);
            ids.push_back(id);
            return id;
        }
    } textures{renderer, {}};
    RgbaImage sprite{16, 16, std::vector<std::uint8_t>(16 * 16 * 4)};
    for (unsigned y = 0; y < 16; ++y) {
        for (unsigned x = 0; x < 16; ++x) {
            const unsigned i = (y * 16 + x) * 4;
            sprite.rgba[i] = 40;
            sprite.rgba[i + 1] = 220;
            sprite.rgba[i + 2] = 170;
            sprite.rgba[i + 3] = x > 3 && x < 12 && y > 1 && y < 15 ? 255 : 0;
        }
    }
    const auto character = textures.color(sprite);
    const auto particleTexture = textures.color(particleImage());
    const auto normal = textures.color(
        {2, 2, {128, 128, 255, 255, 210, 128, 210, 255, 128, 210, 210, 255, 128, 128, 255, 255}}, true);
    const auto orm = textures.color({1, 1, {210, 190, 255, 255}}, true);
    const auto environment =
        textures.color({4, 2, {30, 70, 120, 255, 220, 160, 100, 255, 25, 100, 160, 255, 210, 230, 255, 255,
                               10, 12, 20,  255, 25,  30,  45,  255, 20, 30,  25,  255, 15,  20,  30,  255}});
    auto scene = showroom(character, normal, orm, environment);
    if (smoke) {
        const auto baseline = capture(renderer, scene);
        const auto surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>(
            SDL_CreateSurfaceFrom(static_cast<int>(baseline.width), static_cast<int>(baseline.height),
                                  SDL_PIXELFORMAT_RGBA32, const_cast<std::uint8_t *>(baseline.rgba.data()),
                                  static_cast<int>(baseline.width * 4)),
            SDL_DestroySurface);
        expect(surface && SDL_SavePNG(surface.get(), "graphics-showroom.png"),
               "Could not write graphics verification image");
        const auto changed = [&](auto mutate, const char *message) {
            auto variant = scene;
            mutate(variant);
            expect(difference(baseline, capture(renderer, variant)) > 80, message);
        };
        changed([](auto &s) { s.graphics.shadows = false; }, "Shadow maps had no visible effect");
        changed(
            [](auto &s) {
                s.lights[1].intensity = 0;
                s.lights[2].intensity = 0;
            },
            "Multiple lights had no visible effect");
        changed([](auto &s) { s.graphics.exposure = .25F; }, "Exposure had no visible effect");
        changed([](auto &s) { s.graphics.bloomIntensity = 1; }, "Bloom had no visible effect");
        changed([](auto &s) { s.graphics.saturation = 0; }, "Color grading had no visible effect");
        changed([](auto &s) { s.graphics.fogDensity = .2F; }, "Fog had no visible effect");
        changed([](auto &s) { s.graphics.reflections = false; },
                "Environment reflections had no visible effect");
        changed([](auto &s) { s.graphics.debug = DebugView::normal; },
                "Normals diagnostics had no visible effect");
        changed(
            [](auto &s) {
                s.meshes[2].material.roughness = 1;
                s.meshes[2].material.metallic = 0;
            },
            "PBR factors had no visible effect");
        changed([](auto &s) { s.sprites[0].style.lighting = SpriteLighting::unlit; },
                "Sprite lighting had no visible effect");
        changed([](auto &s) { s.sprites[0].position.x += 3; }, "Moving sprite proxy had no visible effect");
        changed([](auto &s) { s.graphics.ssr = true; }, "Screen-space reflections had no visible effect");
        changed([](auto &s) { s.meshes[1].material.normalTexture = 0; }, "Normal maps had no visible effect");
        changed(
            [](auto &s) {
                s.meshes[1].material.opacity = .2F;
                s.meshes[1].material.alpha = Material::Alpha::blend;
            },
            "Material transparency had no visible effect");
        changed([](auto &s) { s.sprites[0].style.shadow = SpriteShadow::billboard; },
                "Billboard sprite shadows had no visible effect");
        changed([](auto &s) { s.sprites[0].style.shadow = SpriteShadow::contact; },
                "Contact sprite shadows had no visible effect");
        auto requestedRay = scene;
        requestedRay.graphics.requestRayTracing = true;
        expect(difference(baseline, capture(renderer, requestedRay)) == 0,
               "Unsupported ray tracing changed the raster fallback");
        for (const auto quality : {Quality::low, Quality::medium, Quality::high, Quality::ultra}) {
            auto variant = scene;
            variant.graphics = graphicsPreset(quality);
            static_cast<void>(capture(renderer, variant));
        }
        auto retro = scene;
        retro.graphics.enabled = false;
        static_cast<void>(capture(renderer, retro));
        retro.graphics.enabled = true;
        retro.pixels.lowResolution = true;
        retro.pixels.width = 320;
        retro.pixels.height = 200;
        static_cast<void>(capture(renderer, retro));
        renderer.resize();
        static_cast<void>(capture(renderer, scene));
        expect(renderer.reloadShaders(), "Advanced shader reload failed");
        static_cast<void>(capture(renderer, scene));
        const auto shader = std::filesystem::path(SDL_GetBasePath()) / "shaders" / "advanced.frag.spv";
        if (std::filesystem::exists(shader)) {
            struct ShaderRestore {
                std::filesystem::path file;
                std::string bytes;
                ~ShaderRestore() {
                    std::ofstream output(file, std::ios::binary | std::ios::trunc);
                    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                }
            };
            {
                std::ifstream original(shader, std::ios::binary);
                ShaderRestore restore{
                    shader, {std::istreambuf_iterator<char>(original), std::istreambuf_iterator<char>()}};
                original.close();
                std::ofstream broken(shader, std::ios::binary | std::ios::trunc);
                broken << "invalid";
                broken.close();
                expect(!renderer.reloadShaders(), "Invalid shader replaced the active pipelines");
                static_cast<void>(capture(renderer, scene));
            }
            expect(renderer.reloadShaders(), "Could not reload restored shaders");
        }
        ParticleSystem particles;
        FrameState frame;
        frame.number = 1;
        frame.simulationSeconds = .25;
        ParticleEmitter emitter;
        emitter.effect = ParticleEffect::explosion;
        particles.emit(1, {0, 1, 2}, 0, emitter);
        particles.observe(frame);
        auto effects = scene;
        effects.presentationSeconds = .25;
        particles.append(effects, particleTexture, 128);
        expect(difference(baseline, capture(renderer, effects)) > 20, "Particle quads did not render");
        static_cast<void>(capture(renderer, scene));
        const auto time = renderer.renderTimings();
        std::cout << "Advanced GPU pass on " << renderer.deviceName()
                  << ". HDR, PBR, multi-light/shadows, sprite proxy/lighting, "
                     "bloom, grading, fog, environment/SSR, presets, resize, legacy fallback and particles "
                     "verified.\n";
        std::cout << "AS " << caps.accelerationStructure << ", ray query " << caps.rayQuery
                  << ", ray pipeline " << caps.rayPipeline << ", buffer address " << caps.bufferAddress
                  << ", deferred host operations " << caps.deferredHostOperations << ", RT active "
                  << caps.rayTracingEnabled << '\n';
        if (time.frame) {
            std::cout << "GPU ms frame " << *time.frame << ", shadow " << time.shadow.value_or(0)
                      << ", opaque " << time.opaque.value_or(0) << ", alpha " << time.transparent.value_or(0)
                      << ", post " << time.post.value_or(0) << ", CPU prepare " << time.preparation
                      << ", targets bytes " << time.targetBytes << '\n';
        }
        const std::array names{"basic", "multi-light", "shadows", "sprite crowd", "particles", "reflections"};
        for (unsigned test = 0; test < names.size(); ++test) {
            auto benchmark = scene;
            benchmark.graphics.bloom = false;
            benchmark.graphics.ssr = false;
            if (test == 0) {
                benchmark.lights.resize(1);
                benchmark.graphics.shadows = false;
            }
            if (test == 1) {
                benchmark.graphics.shadows = false;
            }
            if (test == 3) {
                for (unsigned i = 0; i < 128; ++i) {
                    auto actor = scene.sprites.front();
                    actor.position = {float(i % 16) - 7.5F, 0, float(i / 16) - 4.F};
                    actor.size = {.5F, .9F};
                    actor.style.shadow = SpriteShadow::billboard;
                    benchmark.sprites.push_back(actor);
                }
            }
            if (test == 4) {
                const auto cpuStart = std::chrono::steady_clock::now();
                ParticleSystem system;
                for (unsigned i = 0; i < 8; ++i) {
                    auto preset = particlePreset(static_cast<ParticleEffect>(i));
                    preset.count = 64;
                    system.emit(i + 1, {float(i) - 4, 2, 2}, 0, preset);
                }
                benchmark.presentationSeconds = .2;
                system.append(benchmark, particleTexture, 512);
                std::cout << "Particle spawn and sampling CPU ms "
                          << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() -
                                                                       cpuStart)
                                 .count()
                          << '\n';
            }
            if (test == 5) {
                benchmark.graphics.ssr = true;
            }
            static_cast<void>(capture(renderer, benchmark));
            double total{}, shadow{}, opaque{}, alpha{}, post{};
            for (unsigned frameIndex = 0; frameIndex < 16; ++frameIndex) {
                expect(renderer.render(benchmark, {}), "Benchmark presentation deferred");
                const auto sample = renderer.renderTimings();
                total += sample.frame.value_or(0);
                shadow += sample.shadow.value_or(0);
                opaque += sample.opaque.value_or(0);
                alpha += sample.transparent.value_or(0);
                post += sample.post.value_or(0);
            }
            if (caps.timestamps) {
                std::cout << "Benchmark " << names[test] << " GPU ms " << total / 16 << ", shadow "
                          << shadow / 16 << ", opaque " << opaque / 16 << ", alpha " << alpha / 16
                          << ", post " << post / 16 << '\n';
            }
        }
        return 0;
    }
    SDL_SetWindowTitle(&window, "ModernRetro3dRenderer | Materials and Lighting");
    ParticleSystem particles;
    auto previous = std::chrono::steady_clock::now();
    bool running = true, paused = false;
    double time{};
    std::uint64_t event{};
    float azimuth = .6F;
    while (running) {
        SDL_Event input;
        while (SDL_PollEvent(&input)) {
            ImGui_ImplSDL3_ProcessEvent(&input);
            if (input.type == SDL_EVENT_QUIT ||
                (input.type == SDL_EVENT_KEY_DOWN && input.key.scancode == SDL_SCANCODE_ESCAPE)) {
                running = false;
            }
            if (input.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                renderer.resize();
            }
        }
        const auto now = std::chrono::steady_clock::now();
        if (!paused) {
            time += std::chrono::duration<double>(now - previous).count();
        }
        previous = now;
        scene.presentationSeconds = time;
        scene.camera.eye = {14 * std::sin(azimuth), 7, 14 * std::cos(azimuth)};
        scene.meshes[2].transform.rotation.y = static_cast<float>(time) * .3F;
        FrameState frame;
        frame.number = static_cast<std::uint64_t>(time * 60);
        frame.simulationSeconds = time;
        particles.observe(frame);
        if (static_cast<std::uint64_t>(time / 2) > event) {
            event = static_cast<std::uint64_t>(time / 2);
            const auto emitter = particlePreset(static_cast<ParticleEffect>(event % 8));
            particles.emit(event, {0, 1, 3}, time, emitter);
        }
        auto display = scene;
        particles.append(display, particleTexture, scene.graphics.particleBudget);
        renderer.render(display, [&] {
            renderer.graphicsControls(display);
            ImGui::Begin("Material showroom");
            ImGui::TextWrapped("Stone, polished metal, weathered metal, plastic, fabric, emissive and "
                               "transparent surfaces.");
            ImGui::SliderFloat("Camera orbit", &azimuth, -3.14F, 3.14F);
            ImGui::Checkbox("Pause presentation", &paused);
            ImGui::TextUnformatted("Select User override in Graphics to change settings.");
            ImGui::End();
        });
    }
    return 0;
}
} // namespace mrr
