// SPDX-License-Identifier: MIT
#include "ArtAcceptance.hpp"
#include "ConsoleArt.hpp"
#include "ConsoleCinematic.hpp"
#include "ConsoleStates.hpp"
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <ModernRetro3dRenderer/ObservedSprites.hpp>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace mrr {
namespace {
void demand(bool b, std::string_view s) {
    if (!b)
        throw std::runtime_error("Art native acceptance: " + std::string(s));
}
template <class T> T value(const EmulatorResult<T> &r) {
    auto p = std::get_if<T>(&r);
    demand(p != nullptr, "source observation unavailable");
    return *p;
}
struct Frozen {
    std::string region;
    std::vector<std::byte> memory, video;
    std::vector<float> audio;
    std::uint64_t frame{}, videoFrame{};
    unsigned w{}, h{}, rate{}, channels{};
    explicit Frozen(ICartridgeBackend &core) {
        auto regions = value(core.memoryRegions());
        const auto system = core.systemInformation().systemId;
        region = system == "n64" ? "rdram" : "cpu-ram";
        const auto found = std::find_if(regions.begin(), regions.end(), [&](const auto &r) {
            return r.id == region && r.view == MemoryView::physical;
        });
        demand(found != regions.end() && found->size <= 16 * 1024 * 1024, "full physical region unavailable");
        memory.resize(found->size);
        demand(core.readMemory(region, 0, memory) == EmulatorResult<>{}, "RAM observation");
        auto pixels = value(core.videoFrame());
        video.assign(pixels.rgba8.begin(), pixels.rgba8.end());
        videoFrame = pixels.frame;
        w = pixels.width;
        h = pixels.height;
        auto pcm = value(core.audioSamples());
        audio.assign(pcm.interleaved.begin(), pcm.interleaved.end());
        rate = pcm.sampleRate;
        channels = pcm.channels;
        frame = value(core.frameNumber());
    }
    void verify(ICartridgeBackend &core) const {
        std::vector<std::byte> after(memory.size());
        demand(core.readMemory(region, 0, after) == EmulatorResult<>{} && after == memory,
               "presentation changed physical RAM");
        auto v = value(core.videoFrame());
        auto a = value(core.audioSamples());
        demand(value(core.frameNumber()) == frame && v.frame == videoFrame && v.width == w && v.height == h &&
                   std::equal(video.begin(), video.end(), v.rgba8.begin(), v.rgba8.end()),
               "presentation changed native frame/video");
        demand(a.sampleRate == rate && a.channels == channels &&
                   std::equal(audio.begin(), audio.end(), a.interleaved.begin(), a.interleaved.end()),
               "presentation changed published PCM");
    }
};
RgbaImage render(IRenderer &renderer, const RenderScene &s) {
    RgbaImage im;
    for (unsigned n = 0; n < 16; ++n) {
        if (renderer.render(s, {}, &im))
            return im;
        SDL_Delay(1);
    }
    throw std::runtime_error("Art native render deferred");
}
} // namespace
int artNativeAcceptance(ConsoleArt &workspace, ProfileRuntime &runtime, ConsoleStates &states,
                        ICartridgeBackend &core, IRenderer &renderer, const std::filesystem::path &root,
                        const std::function<void(InputState)> &tick,
                        const std::function<RenderScene()> &scene,
                        const std::function<bool(std::string_view)> &select,
                        const std::function<std::optional<FrameState>()> &decoded) {
    using J = nlohmann::json;
    const auto system = std::string(core.systemInformation().systemId);
    const bool n64 = system == "n64", ps1 = system == "ps1";
    const auto folder = std::filesystem::current_path() / "out/m24-native" / system /
                        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::create_directories(folder);
    demand(select(n64 ? "n64-art" : ps1 ? "ps1-art" : "interface-art"), "owned art profile unavailable");
    workspace.poll(&runtime);
    unsigned warmup = 0;
    while (warmup < 48) {
        tick({});
        ++warmup;
        auto f = decoded();
        if (f && (!n64 && !ps1 || f->geometry && !f->geometry->draws.empty()))
            break;
    }
    auto f = decoded();
    demand(bool(f), "owned decoder unavailable");
    auto baseScene = scene();
    TextureId target{};
    art::BatchAsset asset;
    asset.id = "observed-source";
    asset.texture.scale = 4;
    asset.texture.resample = art::Resample::nearest;
    asset.texture.palette = art::palettePreset("16bit-inspired");
    asset.texture.paletteLimit = 32;
    asset.provenance = {"Copied verified original homebrew texture",
                        "ModernRetro3dRenderer",
                        "MIT",
                        runtime.active()->profile().game,
                        "Read-only observed source; explicit 4x derivative",
                        true,
                        true};
    if ((n64 || ps1) && f->geometry) {
        const auto &g = *f->geometry;
        if (!g.textures.empty()) {
            asset.image = g.textures.front().image;
            const auto &identity = g.textures.front().identity;
            for (const auto &draw : g.draws)
                if (draw.texture == identity)
                    for (const auto &mesh : baseScene.meshes)
                        if (mesh.source == draw.source && mesh.material.texture) {
                            target = mesh.material.texture;
                            break;
                        }
        } else if (!g.texture.rgba.empty()) {
            asset.image = g.texture;
            for (const auto &mesh : baseScene.meshes)
                if (mesh.material.texture) {
                    target = mesh.material.texture;
                    break;
                }
        }
    }
    if (!n64 && !ps1 && f->observedSprites) {
        auto pixels = observedSpriteImage(*f->observedSprites);
        if (pixels) {
            asset.image = std::move(*pixels);
            asset.provenance.source = "Original owned hardware-pattern atlas, with existing explicit "
                                      "index-style colors when RGB is unavailable";
            std::set<TextureId> registered;
            for (const auto &[id, h] : runtime.active()->handles()) {
                (void)id;
                registered.insert(h.texture);
            }
            for (const auto &sprite : baseScene.sprites)
                if (sprite.texture && !registered.contains(sprite.texture)) {
                    target = sprite.texture;
                    break;
                }
        }
    }
    if (asset.image.rgba.empty()) {
        // The original registered 16x16 replacement remains an authored input, not recovered native graphics.
        const auto &profile = runtime.active()->profile();
        auto found = profile.assets.find(n64 || ps1 ? "panels" : "portrait");
        demand(found != profile.assets.end(), "owned authorized image unavailable");
        asset.id = found->first;
        asset.image = found->second->image;
        asset.texture.scale = n64 || ps1 ? 4 : 2;
        auto handle = runtime.active()->handles().find(asset.id);
        demand(handle != runtime.active()->handles().end(), "registered image handle unavailable");
        target = handle->second.texture;
        asset.provenance.source = "Registered original project replacement; not recovered native graphics";
    }
    demand(target != 0, "source-to-presentation texture mapping unavailable");
    if (n64 || ps1)
        asset.maps = art::MapOptions{};
    Frozen preparing(core);
    workspace.requestPreview(asset, target);
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (workspace.preparing() && std::chrono::steady_clock::now() < deadline) {
        workspace.poll();
        SDL_Delay(1);
    }
    demand(workspace.previewReady() && !workspace.failed(), workspace.message());
    preparing.verify(core);
    demand(workspace.enhancedImage()->width == asset.image.width * asset.texture.scale,
           "enhanced source width");
    unsigned frozen{}, directional{}, ui{}, world{};
    J modes = J::array();
    for (unsigned i = 0; i < 180; ++i) {
        InputState input;
        input.right = i < 60;
        input.primary = i == 65;
        input.cameraRight = i >= 90 && i < 95;
        tick(input);
        Frozen before(core);
        auto current = scene();
        auto state = decoded();
        demand(bool(state), "owned frame lost");
        directional += std::any_of(current.sprites.begin(), current.sprites.end(),
                                   [](const auto &s) { return s.directionCount > 1; });
        ui += bool(current.ui);
        world += !current.meshes.empty();
        if (i % 30 == 0) {
            for (auto name : art::presetNames()) {
                art::Profile policy;
                policy.preset = name;
                workspace.choose(std::make_shared<const art::Profile>(policy));
                workspace.poll();
                auto presentation = scene();
                auto image = render(renderer, presentation);
                before.verify(core);
                ++frozen;
                auto styled = presentation;
                art::applyPresentation(styled);
                for (std::size_t j = 0; j < presentation.sprites.size(); ++j) {
                    demand(styled.sprites[j].size == presentation.sprites[j].size &&
                               styled.sprites[j].pivot == presentation.sprites[j].pivot &&
                               styled.sprites[j].frame == presentation.sprites[j].frame &&
                               styled.sprites[j].direction == presentation.sprites[j].direction,
                           "style changed sprite sizing/animation metadata");
                }
                if (i == 0) {
                    art::writeTga(folder / (std::string(name) + ".tga"), image);
                    modes.push_back({{"style", name}, {"imageHash", art::imageHash(image)}});
                }
            }
        } else {
            render(renderer, current);
            before.verify(core);
            ++frozen;
        }
    }
    workspace.followProfile();
    workspace.poll();
    workspace.enablePreview(false);
    auto original = scene();
    auto originalCapture = render(renderer, original);
    Frozen final(core);
    render(renderer, original);
    final.verify(core);
    if (n64)
        demand(!states.capabilities().save && !states.capabilities().load,
               "N64 production state gate changed");
    J report = {{"type", "mrr-art-native-acceptance"},
                {"version", 1},
                {"system", system},
                {"sha256", core.cartridge()->sha256},
                {"revision", "0aafd85789215e84e1e43415c07d4c88461b7899"},
                {"initialization",
                 "Uninterrupted fresh boot; existing boot stubs and deterministic inputs; no state load"},
                {"warmupFrames", warmup},
                {"nativeFrames", 180},
                {"frozenComparisons", frozen},
                {"memoryRegion", final.region},
                {"memoryBytes", final.memory.size()},
                {"nativeVideoAndPublishedPcmUnchanged", true},
                {"sourceAsset", asset.provenance.source},
                {"sourceDimensions", {asset.image.width, asset.image.height}},
                {"outputDimensions", {workspace.enhancedImage()->width, workspace.enhancedImage()->height}},
                {"directionalFrames", directional},
                {"uiFrames", ui},
                {"meshFrames", world},
                {"styles", modes},
                {"stateSaveCapability", states.capabilities().save},
                {"stateLoadCapability", states.capabilities().load},
                {"saveStateOperations", 0},
                {"gpuFrameMilliseconds", renderer.gpuFrameMilliseconds().value_or(-1)},
                {"validationEnabled", renderer.validationEnabled()}};
    std::ofstream(folder / "report.json") << report.dump(2) << '\n';
    std::ofstream(folder.parent_path() / "latest.json")
        << J{{"folder", folder.filename().string()}, {"report", report}}.dump(2) << '\n';
    std::cout << "Art native acceptance passed: " << system << ", " << frozen
              << " frozen RAM/video/published-PCM/frame comparisons; zero state operations.\n";
    return 0;
}
int artCinematicAcceptance(ConsoleArt &art, ConsoleCinematic &cinematic, ICartridgeBackend &core,
                           IRenderer &renderer, const std::function<void(InputState)> &tick,
                           const std::function<RenderScene()> &scene) {
    using J = nlohmann::json;
    demand(core.cartridge()->sha256 == "fa5cfe289fcb5e94e54aaba7b753f0611111dd96ac797b74e074b872185eec4e",
           "owned cinematic content identity");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (cinematic.preparing() && std::chrono::steady_clock::now() < deadline) {
        cinematic.poll();
        SDL_Delay(1);
    }
    demand(cinematic.profile() != nullptr && !cinematic.preparing(), "owned cinematic profile unavailable");
    cinematic.mode(mrr::cinematic::Mode::replacement);
    mrr::art::Profile policy;
    policy.preset = "original";
    mrr::art::ScenePolicy movie;
    movie.id = "verified-movie-grade";
    movie.cinematicOnly = true;
    movie.evidence = "Existing owned M22 native script and media binding";
    movie.confirmationFrames = 1;
    movie.transitionSeconds = 0;
    ColorGrade grade;
    grade.exposure = .65F;
    grade.saturation = .3F;
    grade.tint = {.8F, 1, 1};
    movie.override.videoGrade = grade;
    policy.scenes.push_back(movie);
    art.choose(std::make_shared<const mrr::art::Profile>(policy));
    art.poll();
    // Use the same normal boot interval and Start sequence as the existing
    // cinematic fixture acceptance. The ROM owns when its movie begins.
    for (unsigned i = 0; i < 80; ++i)
        tick({});
    unsigned frozen{}, videoFrames{}, graded{}, captionFrames{};
    std::uint64_t first{}, last{};
    for (unsigned i = 0; i < 300; ++i) {
        tick({.start = i < 4});
        cinematic.poll();
        auto view = scene();
        Frozen before(core);
        if (!i)
            first = before.frame;
        last = before.frame;
        if (view.cinematic && view.cinematic->texture) {
            ++videoFrames;
            // Renderer resolves this immutable policy on its presentation copy.
            graded += view.art && view.art->global.videoGrade.has_value();
            captionFrames += bool(view.ui);
            render(renderer, view);
            before.verify(core);
            ++frozen;
        } else if (i % 10 == 0) {
            render(renderer, view);
            before.verify(core);
            ++frozen;
        }
        SDL_Delay(17); // Match the existing real-time media/audio test cadence.
    }
    demand(videoFrames > 20 && graded > 20 && last > first + 250,
           "native cinematic did not progress with explicit grading: movie=" + std::to_string(videoFrames) +
               ", graded=" + std::to_string(graded) + ", first=" + std::to_string(first) +
               ", last=" + std::to_string(last));
    const auto parent = std::filesystem::current_path() / "out/m24-cinematic";
    const auto folder = parent / std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::filesystem::create_directories(folder);
    J report = {
        {"type", "mrr-art-cinematic-acceptance"},
        {"version", 1},
        {"sha256", core.cartridge()->sha256},
        {"nativeFrames", 300},
        {"videoFrames", videoFrames},
        {"gradedFrames", graded},
        {"uiFrames", captionFrames},
        {"frozenComparisons", frozen},
        {"nativeRamVideoPublishedPcmFrameUnchanged", true},
        {"saveStateOperations", 0},
        {"scope",
         "Existing native M22 script/media clock; explicit movie-only GPU grade; no decoded-frame mutation"},
        {"validationEnabled", renderer.validationEnabled()}};
    std::ofstream(folder / "report.json") << report.dump(2);
    std::ofstream(parent / "latest.json")
        << J{{"folder", folder.filename().string()}, {"report", report}}.dump(2);
    std::cout << "Art native cinematic passed: " << videoFrames << " movie frames, " << graded << " graded, "
              << frozen << " frozen source comparisons.\n";
    return 0;
}
ConsoleRunOptions artRetailOptions(const std::filesystem::path &file, const std::filesystem::path &report) {
    demand(std::filesystem::file_size(file) <= 1024 * 1024, "case document budget");
    std::ifstream input(file);
    auto j = nlohmann::json::parse(input);
    ConsoleRunOptions o;
    o.rom = j.at("rom").get<std::string>();
    o.system = j.at("system").get<std::string>();
    o.backend = j.at("backend").get<std::string>();
    o.firmwareRoot = j.value("firmware", std::string{});
    o.gameProfile = j.value("gameProfile", std::string{});
    o.artVisual = j.value("visualProfile", std::string{});
    o.artProfiles = j.value("profiles", std::string{});
    o.smoke = true;
    o.noSaves = true;
    o.artCase = file;
    o.artReport = report;
    return o;
}
int artRetailAcceptance(ConsoleArt &workspace, ProfileRuntime &runtime, ConsoleStates &states,
                        ICartridgeBackend &core, IRenderer &renderer, const std::filesystem::path &file,
                        const std::filesystem::path &output, const std::function<void(InputState)> &tick,
                        const std::function<RenderScene()> &scene,
                        const std::function<std::optional<FrameState>()> &decoded) {
    using J = nlohmann::json;
    std::ifstream input(file);
    const auto config = J::parse(input);
    demand(core.cartridge()->sha256 == config.at("sha256").get<std::string>(),
           "retail content identity mismatch");
    const auto system = std::string(core.systemInformation().systemId);
    if (system == "n64" || system == "ps1")
        demand(!states.capabilities().save && !states.capabilities().load,
               "retail production save/load gates changed");
    std::optional<compatibility::Manifest> recipe;
    if (config.contains("recipe")) {
        const auto path = std::filesystem::path(config.at("recipe").get<std::string>());
        demand(std::filesystem::file_size(path) <= 1024 * 1024, "recipe budget");
        std::ifstream f(path);
        const std::string text{std::istreambuf_iterator<char>(f), {}};
        recipe = compatibility::Manifest::parse(text);
    }
    const auto frames = recipe ? recipe->frameCount() : config.value("frames", 1800U);
    demand(frames > 0 && frames <= 100000, "frame budget");
    unsigned frozen{}, decodedFrames{}, mappedFrames{}, sourceFallbackFrames{}, enhancedFrames{},
        unavailableCheckpoints{};
    std::size_t memoryBytes{};
    std::string memoryRegion;
    double cpu{}, gpu{};
    unsigned gpuSamples{};
    bool prepared{};
    J comparisons = J::array();
    for (unsigned i = 0; i < frames; ++i) {
        InputState controls;
        if (recipe)
            controls = recipe->inputAt(i + 1); // Existing scenario API uses one-based source steps.
        else {
            controls.start = i == 240 || i == 720;
            controls.primary = i == 480 || i == 960;
        }
        const auto begin = std::chrono::steady_clock::now();
        tick(controls);
        cpu += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        auto state = decoded();
        decodedFrames += bool(state);
        auto presentation = scene();
        const bool mapped = !presentation.meshes.empty() || !presentation.sprites.empty();
        mappedFrames += mapped;
        sourceFallbackFrames +=
            presentation.sourceView && presentation.sourceView->mode == SourceViewMode::original;
        if (i + 1 != frames && i % 240 != 0)
            continue;
        // Fresh boot may not yet expose a completed read-only observation.
        // Keep executing normally and report that unavailable checkpoint; do
        // not fabricate a snapshot or call an unavailable comparison a pass.
        std::byte probe{};
        const auto region = system == "n64" ? "rdram" : "cpu-ram";
        if (core.readMemory(region, 0, std::span(&probe, 1)) != EmulatorResult<>{}) {
            ++unavailableCheckpoints;
            continue;
        }
        Frozen before(core);
        memoryBytes = before.memory.size();
        memoryRegion = before.region;
        workspace.poll(&runtime);
        if (!prepared && mapped && runtime.active() && config.contains("asset")) {
            auto assetId = config.at("asset").get<std::string>();
            const auto &profile = runtime.active()->profile();
            auto asset = profile.assets.find(assetId), end = profile.assets.end();
            demand(asset != end && !asset->second->image.rgba.empty(),
                   "authored retail replacement image unavailable");
            auto handle = runtime.active()->handles().find(assetId);
            demand(handle != runtime.active()->handles().end() && handle->second.texture,
                   "replacement handle unavailable");
            const auto target = handle->second.texture;
            const bool used = std::any_of(presentation.meshes.begin(), presentation.meshes.end(),
                                          [&](const auto &m) { return m.material.texture == target; }) ||
                              std::any_of(presentation.sprites.begin(), presentation.sprites.end(),
                                          [&](const auto &s) { return s.texture == target; });
            if (used) {
                art::BatchAsset job;
                job.id = assetId;
                job.image = asset->second->image;
                job.texture.scale = 4;
                job.texture.resample = art::Resample::bicubic;
                job.texture.sharpen = .25F;
                job.provenance = {"Explicitly mapped existing original replacement",
                                  "ModernRetro3dRenderer",
                                  "MIT",
                                  profile.game,
                                  "Retail presentation qualification only",
                                  true,
                                  true};
                job.maps = art::MapOptions{};
                workspace.requestPreview(std::move(job), target);
                auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
                while (workspace.preparing() && std::chrono::steady_clock::now() < deadline) {
                    workspace.poll();
                    SDL_Delay(1);
                }
                demand(workspace.previewReady() && !workspace.failed(), workspace.message());
                prepared = true;
                before.verify(core);
            }
        }
        workspace.enablePreview(false);
        auto nativeStyle = art::Profile{};
        nativeStyle.preset = "original";
        workspace.choose(std::make_shared<const art::Profile>(nativeStyle));
        workspace.poll();
        auto original = render(renderer, scene());
        before.verify(core);
        ++frozen;
        for (const auto *name : {"classic-pixel", "enhanced-pixel", "stylized-3d", "modern-3d"}) {
            art::Profile policy;
            policy.preset = name;
            workspace.choose(std::make_shared<const art::Profile>(policy));
            workspace.poll();
            workspace.enablePreview(prepared);
            auto styled = scene();
            auto image = render(renderer, styled);
            before.verify(core);
            ++frozen;
            unsigned changed{};
            demand(image.width == original.width && image.height == original.height, "render extent changed");
            for (std::size_t at = 0; at < image.rgba.size(); at += 4)
                changed += std::abs(int(image.rgba[at]) - original.rgba[at]) +
                               std::abs(int(image.rgba[at + 1]) - original.rgba[at + 1]) +
                               std::abs(int(image.rgba[at + 2]) - original.rgba[at + 2]) >
                           3;
            const bool nativeFallback =
                styled.sourceView && styled.sourceView->mode == SourceViewMode::original;
            if (nativeFallback)
                demand(changed == 0, "unknown retail mapping did not retain original output");
            else
                enhancedFrames += prepared;
            comparisons.push_back({{"frame", value(core.frameNumber())},
                                   {"style", name},
                                   {"changedPixels", changed},
                                   {"originalFallback", nativeFallback},
                                   {"derivativeApplied", prepared && !nativeFallback}});
            if (auto timing = renderer.gpuFrameMilliseconds()) {
                gpu += *timing;
                ++gpuSamples;
            }
        }
    }
    demand(frozen > 0, "no available retail observations qualified frozen comparisons");
    const auto resources = renderer.resourceStatistics();
    J report = {
        {"type", "mrr-art-retail-acceptance"},
        {"version", 1},
        {"title", config.value("title", std::string{})},
        {"system", system},
        {"sha256", core.cartridge()->sha256},
        {"revision", "0aafd85789215e84e1e43415c07d4c88461b7899"},
        {"nativeFrames", frames},
        {"decodedFrames", decodedFrames},
        {"mappedFrames", mappedFrames},
        {"originalFallbackFrames", sourceFallbackFrames},
        {"frozenComparisons", frozen},
        {"unavailableObservationCheckpoints", unavailableCheckpoints},
        {"memoryRegion", memoryRegion},
        {"memoryBytes", memoryBytes},
        {"enhancedMappedCaptures", enhancedFrames},
        {"comparisons", comparisons},
        {"meanNativeTickMilliseconds", cpu / frames},
        {"meanSampledGpuMilliseconds", gpuSamples ? gpu / gpuSamples : -1},
        {"rendererTextureBytes", resources.textureBytes},
        {"rendererTextures", resources.textures},
        {"saveStateOperations", 0},
        {"saveCapability", states.capabilities().save},
        {"loadCapability", states.capabilities().load},
        {"validationEnabled", renderer.validationEnabled()},
        {"enhancementStatus",
         prepared && enhancedFrames ? "IMPLEMENTED_AND_VERIFIED" : "INTEGRATION_LIMITATION"},
        {"scope", prepared && enhancedFrames ? "Explicit existing replacement mapping on qualified observed "
                                               "geometry; not whole-game reconstruction"
                                             : "Original execution and unchanged fallback; verified "
                                               "texture/world replacement mapping unavailable"},
        {"initialization",
         "Normal fresh native load; existing ordinary input recipe; no state restoration or game patch"},
        {"nativeScope", "Full selected physical RAM region, published native RGBA/PCM and frame number "
                        "across each frozen render; not hidden hardware-state equivalence"}};
    if (prepared)
        report["outputDimensions"] = {workspace.enhancedImage()->width, workspace.enhancedImage()->height};
    std::filesystem::create_directories(output.parent_path());
    std::ofstream out(output);
    out << report.dump(2) << '\n';
    out.close();
    demand(bool(out), "scalar report write");
    std::cout << "Art retail qualification completed: " << config.value("title", std::string{}) << ", "
              << frames << " ordinary frames, " << frozen << " frozen comparisons; "
              << report["enhancementStatus"].get<std::string>() << ".\n";
    return 0;
}
} // namespace mrr
