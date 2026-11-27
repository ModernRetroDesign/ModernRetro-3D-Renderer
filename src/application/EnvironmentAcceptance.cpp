// SPDX-License-Identifier: MIT
#include "EnvironmentAcceptance.hpp"
#include "ConsoleAudio.hpp"
#include "ConsoleEnvironment.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace mrr {
namespace {
void demand(bool value, std::string_view message) {
    if (!value)
        throw std::runtime_error(std::string(message));
}
template <class T> T value(const EmulatorResult<T> &result) {
    auto p = std::get_if<T>(&result);
    demand(p != nullptr, "Native observation unavailable");
    return *p;
}
} // namespace
int environmentAcceptance(ConsoleEnvironment &environment, ConsoleAudio &audio, ICartridgeBackend &core,
                          IRenderer &renderer, const std::filesystem::path &root,
                          const std::function<void(InputState)> &tick,
                          const std::function<RenderScene()> &scene,
                          const std::function<bool(std::string_view)> &select,
                          const std::function<std::optional<FrameState>()> &decoded) {
    using Json = nlohmann::json;
    demand(select("n64-sprites"), "Owned native directional sprite profile unavailable");
    environment.load(root / "environments/n64-authored-environment.json");
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    do {
        environment.poll();
        audio.poll();
        SDL_Delay(1);
    } while (environment.preparing() && std::chrono::steady_clock::now() < deadline);
    demand(environment.profile() != nullptr && !environment.preparing(),
           "Owned native environment did not prepare");
    audio.mode(audio::Mode::overlay);
    unsigned warmup = 0;
    while (!environment.state().context.worldAvailable && warmup < 48) {
        tick({});
        ++warmup;
    }
    demand(environment.state().context.worldAvailable,
           "Owned native world did not become available after bounded neutral boot");
    std::size_t ramBytes = 0;
    for (const auto &region : value(core.memoryRegions()))
        if (region.id == "rdram")
            ramBytes = region.size;
    demand(ramBytes > 0 && ramBytes <= 16 * 1024 * 1024, "Full owned RDRAM extent unavailable");
    std::vector<std::byte> before(ramBytes), after(ramBytes);
    std::set<std::string> states;
    unsigned frozen = 0, worldFrames = 0, spriteFrames = 0, waterFrames = 0, weatherFrames = 0;
    std::optional<Vec3> firstPlayer, lastPlayer;
    std::optional<CameraState> firstCamera, lastCamera;
    auto frameStats = Json::array();
    for (unsigned i = 0; i < 480; ++i) {
        if (i == 200)
            environment.overrideState("storm");
        if (i == 330)
            environment.overrideState("snow");
        if (i == 370)
            environment.overrideState("forest");
        if (i == 410)
            environment.overrideState("underwater");
        if (i == 445)
            environment.overrideState("cubemap");
        if (i == 465)
            environment.overrideState("clear");
        InputState input;
        if (i < 80)
            input.left = true;
        if (i >= 100 && i < 180)
            input.right = true;
        if (i == 185)
            input.primary = true;
        if (i >= 200 && i < 205)
            input.cameraRight = true;
        tick(input);
        const auto number = value(core.frameNumber());
        demand(core.readMemory("rdram", 0, before) == EmulatorResult<>{}, "Full RDRAM snapshot failed");
        const auto native = value(core.videoFrame());
        std::vector<std::byte> pixels(native.rgba8.begin(), native.rgba8.end());
        const auto pcm = value(core.audioSamples());
        std::vector<float> samples(pcm.interleaved.begin(), pcm.interleaved.end());
        auto presentation = scene();
        RgbaImage capture;
        demand(renderer.render(presentation, {}, i % 80 == 0 ? &capture : nullptr),
               "Native environment render deferred");
        demand(core.frameNumber() == EmulatorResult<std::uint64_t>{number},
               "Presentation advanced native execution");
        demand(core.readMemory("rdram", 0, after) == EmulatorResult<>{} && before == after,
               "Environment presentation changed RDRAM");
        auto videoAfter = value(core.videoFrame());
        auto audioAfter = value(core.audioSamples());
        demand(pixels == std::vector<std::byte>(videoAfter.rgba8.begin(), videoAfter.rgba8.end()) &&
                   native.frame == videoAfter.frame,
               "Environment changed published native RGBA/frame");
        demand(samples == std::vector<float>(audioAfter.interleaved.begin(), audioAfter.interleaved.end()),
               "Environment changed published native PCM");
        ++frozen;
        const auto &state = environment.state();
        states.insert(state.active);
        worldFrames += state.context.worldAvailable;
        spriteFrames += !presentation.sprites.empty();
        waterFrames += environment.statistics().water > 0;
        weatherFrames += environment.statistics().precipitation > 0;
        if (auto frame = decoded(); frame && frame->player && frame->player->object) {
            for (const auto &object : frame->objects)
                if (object.id == frame->player->object) {
                    if (!firstPlayer)
                        firstPlayer = object.transform.position;
                    lastPlayer = object.transform.position;
                }
            if (frame->camera) {
                if (!firstCamera)
                    firstCamera = *frame->camera;
                lastCamera = frame->camera;
            }
        }
        if (i % 40 == 0)
            frameStats.push_back({{"frame", number},
                                  {"state", state.active},
                                  {"confidence", unsigned(state.confidence)},
                                  {"water", environment.statistics().water},
                                  {"particles", environment.statistics().precipitation},
                                  {"foliage", environment.statistics().foliage},
                                  {"nativeEqual", true}});
    }
    demand(worldFrames > 400 && spriteFrames > 400,
           "Verified owned native world/directional sprite integration unavailable");
    demand(waterFrames > 10 && weatherFrames > 100 && states.contains("water") && states.contains("storm") &&
               states.contains("snow") && states.contains("underwater"),
           "Native environment transitions not exercised");
    demand(firstPlayer && lastPlayer && *firstPlayer != *lastPlayer,
           "Original native controls did not move the player");
    demand(firstCamera && lastCamera && firstCamera->eye != lastCamera->eye,
           "Original native camera observations did not change");
    const auto binding = environment.profile()->binding;
    const auto profileFile = environment.profile()->file;
    const auto resident = renderer.resourceStatistics();
    const auto memoryStart = processMemoryStatistics();
    auto peakWorking = memoryStart.workingSet, peakCommit = memoryStart.privateCommit;
    const auto fixedFrame = value(core.frameNumber());
    const auto fixedVideo = value(core.videoFrame());
    const auto fixedAudio = value(core.audioSamples());
    const std::vector<std::byte> fixedPixels(fixedVideo.rgba8.begin(), fixedVideo.rgba8.end());
    const std::vector<float> fixedPcm(fixedAudio.interleaved.begin(), fixedAudio.interleaved.end());
    demand(core.readMemory("rdram", 0, before) == EmulatorResult<>{},
           "Resource-cycle RAM baseline unavailable");
    for (unsigned cycle = 0; cycle < 12; ++cycle) {
        environment.load(profileFile);
        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        do {
            environment.poll();
            SDL_Delay(1);
        } while (environment.preparing() && std::chrono::steady_clock::now() < limit);
        demand(!environment.preparing() && environment.profile(), "Environment reload cycle failed");
        const auto frame = decoded();
        environment.observe(core, frame ? &*frame : nullptr, "mrr-n64-demo");
        environment.overrideState(cycle == 0 ? "water" : "forest");
        demand(renderer.render(scene(), cycle == 0 ? IRenderer::Overlay([&] {
                                   ImGui::Begin("Environment authoring verification");
                                   environment.panel(true);
                                   ImGui::End();
                               })
                                                   : IRenderer::Overlay{}),
               "Environment reload render deferred");
        const auto resources = renderer.resourceStatistics();
        demand(resources.meshes == resident.meshes && resources.textures == resident.textures &&
                   resources.meshBytes == resident.meshBytes &&
                   resources.textureBytes == resident.textureBytes,
               "Environment reload retained duplicate GPU resources");
        demand(core.readMemory("rdram", 0, after) == EmulatorResult<>{} && before == after &&
                   core.frameNumber() == EmulatorResult<std::uint64_t>{fixedFrame},
               "Environment reload changed native RAM/frame");
        const auto video = value(core.videoFrame());
        const auto sound = value(core.audioSamples());
        demand(fixedPixels == std::vector<std::byte>(video.rgba8.begin(), video.rgba8.end()) &&
                   fixedPcm == std::vector<float>(sound.interleaved.begin(), sound.interleaved.end()),
               "Environment reload changed native RGBA/PCM");
        const auto memory = processMemoryStatistics();
        peakWorking = std::max(peakWorking, memory.workingSet);
        peakCommit = std::max(peakCommit, memory.privateCommit);
    }
    demand(renderer.render(scene(),
                           [&] {
                               environment.load({});
                               const auto during = renderer.resourceStatistics();
                               demand(during.meshes == resident.meshes &&
                                          during.textures == resident.textures,
                                      "Render callback changed GPU resource lifetime");
                           }),
           "Deferred environment clear render failed");
    demand(environment.profile() != nullptr, "Environment clear was not deferred until update");
    environment.poll();
    demand(environment.profile() == nullptr, "Deferred environment clear did not publish");
    demand(renderer.render(scene(), {}), "Environment unload render deferred");
    const auto unloaded = renderer.resourceStatistics();
    demand(unloaded.meshes < resident.meshes && unloaded.textures < resident.textures,
           "Environment unload retained its GPU resources");
    const auto memoryEnd = processMemoryStatistics();
    auto report = Json{
        {"type", "mrr-native-environment-evidence"},
        {"system", "n64"},
        {"backend", "ares"},
        {"revision", binding.revision},
        {"sha256", core.cartridge()->sha256},
        {"neutralBootFrames", warmup},
        {"nativeFrames", 480},
        {"frozenComparisons", frozen},
        {"ramBytesEach", ramBytes},
        {"comparisonScope",
         "after bounded neutral boot until the first verified world packet; same initialized native "
         "execution; per qualified frame before/after renderer, complete exposed RDRAM, published RGBA/PCM "
         "and source frame; no native save-state or cross-run equivalence"},
        {"input", "frames 0..79 left, 100..179 right, 185 primary, 200..204 camera-right, otherwise neutral"},
        {"environmentProvenance", "authored regions/climate/water over exact-hash verified native "
                                  "positions/world/camera; no native water/swimming/weather semantic claim"},
        {"nativeSaveStateRewind", "unavailable"},
        {"worldFrames", worldFrames},
        {"spriteFrames", spriteFrames},
        {"waterFrames", waterFrames},
        {"weatherFrames", weatherFrames},
        {"reloadCycles", 12},
        {"reloadFrozenComparisons", 12},
        {"residentCountsAndBytesStable", true},
        {"gpuResourcesReleasedOnUnload", true},
        {"resourceClearDeferredOutsideRender", true},
        {"processMemory",
         {{"available", memoryStart.available && memoryEnd.available},
          {"startWorkingSet", memoryStart.workingSet},
          {"endWorkingSet", memoryEnd.workingSet},
          {"peakObservedWorkingSet", peakWorking},
          {"startPrivateCommit", memoryStart.privateCommit},
          {"endPrivateCommit", memoryEnd.privateCommit},
          {"peakObservedPrivateCommit", peakCommit},
          {"scope", "short controlled reload cycles; no process-wide or multi-hour leak-freedom claim"}}},
        {"cases", frameStats}};
    std::ofstream output("environment-native-n64.json");
    output << report.dump(2) << '\n';
    demand(bool(output), "Native environment evidence write failed");
    std::cout << "Owned N64 environment passed: " << frozen
              << " frozen full-RDRAM/native-RGBA/PCM/frame comparisons, authoritative input/camera motion, "
                 "authored environment transitions and native-world directional sprite presentation. Native "
                 "swimming semantics and native save-state/rewind remain unavailable.\n";
    return 0;
}
} // namespace mrr
