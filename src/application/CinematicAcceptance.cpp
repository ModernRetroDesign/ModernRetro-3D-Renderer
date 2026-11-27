// SPDX-License-Identifier: MIT
#include "CinematicAcceptance.hpp"
#include "ConsoleAudio.hpp"
#include "ConsoleCinematic.hpp"
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <SDL3/SDL.h>
#include <bit>
#include <cmath>
#include <cstring>
#include <fstream>
#include <imgui.h>
#include <iostream>
#include <nlohmann/json.hpp>

namespace mrr {
namespace {
void demand(bool value, std::string_view why) {
    if (!value)
        throw std::runtime_error(std::string(why));
}
template <class T> T value(EmulatorResult<T> result) {
    if (auto *data = std::get_if<T>(&result))
        return *data;
    throw std::runtime_error("Native cinematic observation unavailable");
}
} // namespace
int cinematicAcceptance(ConsoleCinematic &cinematic, ConsoleAudio &audio, ICartridgeBackend &core,
                        IRenderer &renderer, SDL_Window &window, const std::filesystem::path &root,
                        bool world, const std::function<void(InputState)> &tick,
                        const std::function<RenderScene()> &scene,
                        const std::function<bool(std::string_view)> &select) {
    using namespace mrr::cinematic;
    using Json = nlohmann::json;
    const auto *cart = core.cartridge();
    demand(cart && (cart->sha256 == "fa5cfe289fcb5e94e54aaba7b753f0611111dd96ac797b74e074b872185eec4e" ||
                    cart->sha256 == n64CinematicDigest),
           "Acceptance may export only exact original cinematic fixtures");
    auto ready = [&] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (cinematic.preparing() && std::chrono::steady_clock::now() < deadline) {
            cinematic.poll();
            SDL_Delay(1);
        }
        demand(!cinematic.preparing() && cinematic.profile(), "Owned cinematic profile did not bind/prepare");
    };
    ready();
    cinematic.mode(Mode::replacement);
    const auto folder = root / "evidence";
    std::filesystem::create_directories(folder);
    const auto region = world ? "rdram" : "cpu-ram";
    const std::uint64_t offset = world ? 4096 : 0;
    const std::size_t bytes = world ? 1024 : 2048;
    auto nativeProgress = [&] {
        std::array<std::byte, 4> raw{};
        const auto count = world ? 4U : 1U;
        demand(core.readMemory(region, world ? 4096 + 30 * 4 : 1024 + 15, std::span(raw).first(count)) ==
                   EmulatorResult<>{},
               "Native progression counter unavailable");
        std::uint32_t n{};
        for (unsigned i = 0; i < count; ++i)
            n = (n << 8) | std::to_integer<unsigned>(raw[i]);
        return n;
    };
    unsigned frozen{}, uiFrames{}, replacementFrames{}, nativeActive{}, naturalEnds{}, skipEnds{},
        speakerMask{}, cameraFrames{}, subtitleFrames{}, videoPixelChecks{};
    double maximumMediaLag{}, maximumDecode{}, maximumQueueMs{}, maximumLatencyEstimate{};
    RgbaImage capture, cleanCapture;
    PerformanceHistory performance;
    unsigned maximumTextures{}, fallbackChecks{}, resizeChecks{}, representationChecks{}, cameraEditChecks{},
        sourceTransformChecks{}, failureResourceChecks{}, unsupportedVisualFallbackChecks{},
        retirementStressIterations{}, maximumRetirementTasks{}, maximumDeferredRetirements{};
    auto render = [&](bool image = false, bool controls = false) {
        std::vector<std::byte> before(bytes), after(bytes);
        demand(core.readMemory(region, offset, before) == EmulatorResult<>{},
               "Native comparison RAM unavailable");
        const auto number = value(core.frameNumber());
        const auto video = value(core.videoFrame());
        std::vector<std::byte> rgba(video.rgba8.begin(), video.rgba8.end());
        const auto pcm = value(core.audioSamples());
        std::vector<float> original(pcm.interleaved.begin(), pcm.interleaved.end());
        const auto uploadsBeforeScene = cinematic.uploads();
        const auto sceneStart = std::chrono::steady_clock::now();
        auto presentation = scene();
        performance.add(
            "scene-and-cinematic-apply",
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sceneStart).count());
        presentation.captureSceneOnly = !controls;
        if (cinematic.showingReplacement()) {
            ++replacementFrames;
            if (world) {
                ++cameraFrames;
                demand(!presentation.meshes.empty(),
                       "In-engine camera lacks reconstructed geometry/characters");
                auto fixed = [&](unsigned word) {
                    std::uint32_t n{};
                    for (unsigned byte = 0; byte < 4; ++byte)
                        n = (n << 8) | std::to_integer<unsigned>(before[word * 4 + byte]);
                    return float(std::bit_cast<std::int32_t>(n)) / 256;
                };
                const Vec3 root{fixed(113), fixed(114), fixed(115)};
                demand(std::abs(presentation.camera.target.x - root.x) < .001F &&
                           std::abs(presentation.camera.target.y - root.y) < .001F &&
                           std::abs(presentation.camera.target.z - root.z) < .001F,
                       "Cinematic camera detached from the actual published native player");
                const auto player =
                    std::find_if(presentation.meshes.begin(), presentation.meshes.end(),
                                 [](const auto &mesh) { return mesh.source == 6 && mesh.skin; });
                if (player != presentation.meshes.end())
                    demand(std::abs(player->transform.position.x - root.x) < .001F &&
                               std::abs(player->transform.position.z - root.z) < .001F,
                           "Skeletal replacement changed native root position");
                ++sourceTransformChecks;
            }
        }
        const auto renderStart = std::chrono::steady_clock::now();
        bool shown{};
        for (unsigned retry = 0; retry < 8 && !shown; ++retry)
            shown = renderer.render(
                presentation,
                [&] {
                    if (controls) {
                        ImGui::SetNextWindowPos({10, 10}, ImGuiCond_Always);
                        ImGui::SetNextWindowSize({680, 680}, ImGuiCond_Always);
                        ImGui::Begin("Cinematic authoring acceptance");
                        ImGui::SetNextItemOpen(true, ImGuiCond_Always);
                        cinematic.panel();
                        ImGui::End();
                        ++uiFrames;
                    }
                },
                image ? &capture : nullptr);
        demand(shown, "Cinematic Vulkan frame deferred");
        performance.add("render-call", std::chrono::duration<double, std::milli>(
                                           std::chrono::steady_clock::now() - renderStart)
                                           .count());
        if (cinematic.showingReplacement() && presentation.ui && renderer.renderTimings().uiGlyphs > 0)
            ++subtitleFrames;
        const auto timings = renderer.renderTimings();
        if (timings.frame)
            performance.add("gpu-frame", *timings.frame);
        if (cinematic.uploads() > uploadsBeforeScene && cinematic.uploadMilliseconds() > 0)
            performance.add("video-upload", cinematic.uploadMilliseconds());
        performance.add("ui-preparation", timings.uiPreparation);
        performance.add("text-layout", timings.textLayout);
        maximumTextures = std::max(maximumTextures, renderer.resourceStatistics().textures);
        const auto output = audio.outputStatistics();
        maximumQueueMs = std::max(maximumQueueMs, output.queueMilliseconds);
        maximumLatencyEstimate = std::max(maximumLatencyEstimate, output.latencyEstimateMilliseconds);
        if (image && !controls && cinematic.showingReplacement())
            cleanCapture = capture;
        if (cinematic.showingReplacement() &&
            (!presentation.cinematic || presentation.cinematic->opacity >= 1))
            demand(!renderer.renderTimings().uiFallback,
                   "Cinematic UI unexpectedly forced native fallback: " +
                       renderer.renderTimings().uiDiagnostic);
        if (image && !controls && !world && presentation.cinematic && presentation.cinematic->texture &&
            presentation.cinematic->opacity >= 1) {
            media::Decoder reference(cinematic.profile()->assets.at("opening").path);
            media::Decoded decoded;
            while (reference.next(decoded) && !decoded.video) {
            }
            demand(decoded.video != nullptr, "Owned color reference video unavailable");
            const auto layout =
                videoLayout(decoded.video->image.width, decoded.video->image.height, 1,
                            {0, 0, float(capture.width), float(capture.height)}, presentation.cinematic->fit);
            for (unsigned y : std::array<unsigned, 3>{100, 300, 560}) {
                const unsigned x = 1240;
                const auto px = unsigned(layout.bounds.x + layout.bounds.width * (float(x) + .5F) / 1280),
                           py = unsigned(layout.bounds.y + layout.bounds.height * (float(y) + .5F) / 720);
                const auto expected = (std::size_t(y) * 1280 + x) * 4,
                           actual = (std::size_t(py) * capture.width + px) * 4;
                for (unsigned channel = 0; channel < 3; ++channel)
                    demand(std::abs(int(capture.rgba[actual + channel]) -
                                    int(decoded.video->image.rgba[expected + channel])) <= 8,
                           "Displayed HD video differs from decoded SDR color reference");
                ++videoPixelChecks;
            }
        }
        demand(core.readMemory(region, offset, after) == EmulatorResult<>{} && before == after &&
                   value(core.frameNumber()) == number,
               "Cinematic presentation mutated native RAM or frame count");
        const auto finalVideo = value(core.videoFrame());
        const auto finalAudio = value(core.audioSamples());
        demand(rgba.size() == finalVideo.rgba8.size() &&
                   std::equal(rgba.begin(), rgba.end(), finalVideo.rgba8.begin()),
               "Cinematic presentation mutated original video");
        demand(original.size() == finalAudio.interleaved.size() &&
                   (original.empty() || std::memcmp(original.data(), finalAudio.interleaved.data(),
                                                    original.size() * sizeof(float)) == 0),
               "Cinematic presentation mutated native PCM bytes");
        ++frozen;
        const auto stats = cinematic.mediaStatistics();
        if (cinematic.showingReplacement()) {
            maximumMediaLag = std::max(maximumMediaLag, std::abs(stats.driftSeconds));
            maximumDecode = std::max(maximumDecode, stats.lastDecodeMilliseconds);
        }
    };
    for (unsigned i = 0; i < 80; ++i)
        tick({});
    // Shared UI save/validate/activate/revert operations; no mouse-automation claim.
    auto document = Json::parse(cinematic.profile()->sourceJson);
    document["name"] = "Owned cinematic authoring copy";
    cinematic.saveAndActivate(document.dump(), world ? "owned-world-copy" : "owned-movie-copy");
    ready();
    cinematic.mode(Mode::replacement);
    const auto priorId = cinematic.profile()->id;
    auto invalid = document;
    invalid["assets"]["missing"] = {
        {"path", "assets/cinematic/absent.webm"}, {"author", "Project contributors"}, {"license", "MIT"}};
    invalid["sequences"][0]["video"] = "missing";
    bool rejected{};
    try {
        cinematic.saveAndActivate(invalid.dump(), "rejected-cinematic");
    } catch (...) {
        rejected = true;
    }
    demand(rejected && cinematic.profile()->id == priorId,
           "Invalid cinematic activation did not retain prior profile");
    cinematic.revert();
    demand(cinematic.profile() && cinematic.profile()->id != priorId, "Validated cinematic revert failed");
    cinematic.mode(Mode::replacement);
    // Native natural progression, with ordinary controller input and source-frame timing.
    const unsigned duration = world ? 430 : 175;
    const auto naturalProgress = nativeProgress();
    Json clock = Json::array();
    for (unsigned i = 0; i < duration; ++i) {
        tick({.start = i < 4});
        cinematic.poll();
        audio.poll();
        const auto &state = cinematic.state();
        if (state.active)
            ++nativeActive;
        if (state.event == Event::ended)
            ++naturalEnds;
        if (state.original.dialogue && *state.original.dialogue >= 1 && *state.original.dialogue <= 2)
            speakerMask |= 1U << *state.original.dialogue;
        if (i % 30 == 0)
            clock.push_back(
                {{"step", i},
                 {"nativeFrame", state.original.frame},
                 {"sourcePosition", state.original.position ? Json(*state.original.position) : Json(nullptr)},
                 {"sourceCinematic",
                  state.original.identity ? Json(*state.original.identity) : Json(nullptr)}});
        render(i == 60, i == 10 || i == 90);
        SDL_Delay(17);
    }
    std::ofstream(folder / "clock-observations.json") << clock.dump(2) << '\n';
    std::cout << "Native clock qualification: active=" << nativeActive << " end events=" << naturalEnds
              << " last source position="
              << (cinematic.state().original.position ? std::to_string(*cinematic.state().original.position)
                                                      : "unavailable")
              << "\n";
    demand(nativeActive >= (world ? 300U : 100U),
           "Original cinematic did not execute its source-owned duration");
    demand(naturalEnds >= 1 && !cinematic.state().active, "Natural cinematic end left replacement active");
    demand(nativeProgress() == naturalProgress + 1,
           "Natural cinematic end did not advance original game progress");
    demand(replacementFrames >= (world ? 280U : 75U),
           "Insufficient healthy native cinematic replacement frames");
    demand(speakerMask == 6 && subtitleFrames > 30,
           "Original dialogue/speaker state did not drive subtitle presentation");
    if (world)
        demand(cameraFrames > 280, "Cinematic world camera/character presentation unavailable");
    else
        demand(cinematic.uploads() > 20, "HD video did not update a reusable Vulkan texture");
    if (!world)
        demand(videoPixelChecks >= 3, "No actual HD GPU pixel reference was verified");
    // Original skip controls: immediate, halfway, fade and dialogue; no input consumption by player.
    for (unsigned skipAt : std::array<unsigned, 4>{2, world ? 180U : 60U, 4, world ? 240U : 80U}) {
        const auto progress = nativeProgress();
        for (unsigned i = 0; i < skipAt + 12; ++i) {
            tick({.secondary = i >= skipAt && i < skipAt + 6, .start = i < 4});
            if (cinematic.state().event == Event::skipped)
                ++skipEnds;
            render(false, false);
            SDL_Delay(17);
        }
        demand(!cinematic.state().active && !cinematic.showingReplacement(),
               "Native skip left cinematic overlays active");
        demand(nativeProgress() == progress + 1,
               "Original skip did not advance native game progress exactly once");
    }
    demand(skipEnds == 4, "Source-owned skip counter did not identify every original skip");
    if (!world) {
        const auto resourcesBeforeFailures = renderer.resourceStatistics();
        // Change only the unique copied owned asset; keep the public fixture untouched.
        const auto path = cinematic.profile()->assets.at("opening").path;
        demand(path.lexically_relative(std::filesystem::canonical(root)).generic_string() ==
                   "assets/cinematic/opening.webm",
               "Failure fixture escaped isolated owned root");
        const auto backup = path.parent_path() / "opening.controlled-backup.webm";
        demand(!std::filesystem::exists(backup), "Failure fixture backup already exists");
        struct Restore {
            std::filesystem::path path, backup;
            ~Restore() {
                std::error_code error;
                if (std::filesystem::exists(backup, error)) {
                    std::filesystem::remove(path, error);
                    std::filesystem::rename(backup, path, error);
                }
            }
        } restore{path, backup};
        for (unsigned failure = 0; failure < 2; ++failure) {
            std::filesystem::rename(path, backup);
            if (failure) {
                std::ifstream input(backup, std::ios::binary);
                std::string corrupt((std::istreambuf_iterator<char>(input)), {});
                std::fill(corrupt.begin(), corrupt.end(), '!');
                std::ofstream output(path, std::ios::binary);
                output.write(corrupt.data(), std::streamsize(corrupt.size()));
                output.close();
                std::filesystem::last_write_time(path, std::filesystem::last_write_time(backup));
            }
            cinematic.mode(Mode::replacement);
            for (unsigned i = 0; i < 25; ++i) {
                tick({.start = i < 4});
                cinematic.poll();
                render(false, false);
                SDL_Delay(17);
            }
            demand(cinematic.state().active && cinematic.mediaStatistics().failed &&
                       !cinematic.showingReplacement(),
                   "Failed owned media did not retain original presentation");
            demand(audio.diagnostics().cinematicEffective == audio::Mode::original,
                   "Failed movie suppressed original native audio");
            render(true, false);
            const auto failed = capture;
            cinematic.mode(Mode::original);
            render(true, false);
            demand(failed.width == capture.width && failed.height == capture.height &&
                       failed.rgba == capture.rgba,
                   "Failed media framebuffer differs from explicit original at the same held native frame");
            ++fallbackChecks;
            for (unsigned i = 0; i < 12; ++i) {
                tick({.secondary = i < 6});
                render(false, false);
                SDL_Delay(17);
            }
            demand(!cinematic.state().active, "Original skip failed with replacement media unavailable");
            const auto resources = renderer.resourceStatistics();
            demand(resources.textures == resourcesBeforeFailures.textures &&
                       resources.textureBytes == resourcesBeforeFailures.textureBytes &&
                       resources.meshes == resourcesBeforeFailures.meshes,
                   "Controlled failed media leaked renderer resources");
            ++failureResourceChecks;
            if (failure)
                std::filesystem::remove(path);
            std::filesystem::rename(backup, path);
        }
        cinematic.mode(Mode::replacement);
    }
    // Real pause/resume at a source-owned cinematic position, then native B skip after pause.
    tick({.start = true});
    for (unsigned i = 0; i < 20; ++i) {
        tick({.start = i < 3});
        SDL_Delay(17);
    }
    demand(core.pause() == EmulatorResult<>{}, "Native pause unavailable");
    cinematic.pause(true);
    audio.pause(true);
    const auto pausedFrame = value(core.frameNumber());
    const auto pausedTime = cinematic.state().seconds;
    for (unsigned i = 0; i < 6; ++i) {
        cinematic.poll();
        audio.poll();
        render(i == 5, true);
        SDL_Delay(17);
    }
    demand(value(core.frameNumber()) == pausedFrame && cinematic.state().seconds == pausedTime,
           "Pause advanced native cinematic timeline");
    const auto sameTime = cinematic.state().seconds;
    if (world) {
        auto unavailable = scene();
        unavailable.meshes.clear();
        cinematic.apply(unavailable);
        demand(!cinematic.showingReplacement() && unavailable.sourceView &&
                   unavailable.sourceView->mode == SourceViewMode::original,
               "Unavailable reconstructed world did not retain original framebuffer");
        auto edited = Json::parse(cinematic.profile()->sourceJson);
        edited["sequences"][0]["camera"][0]["eye"] = {10, 7, 14};
        cinematic.saveAndActivate(edited.dump(), "owned-paused-camera");
        ready();
        cinematic.mode(Mode::replacement);
        render(false, false);
        demand(cinematic.showingReplacement() && cinematic.state().seconds == sameTime,
               "Paused camera edit lost the verified native frame anchor");
        cinematic.revert();
        cinematic.mode(Mode::replacement);
        render(false, false);
        demand(cinematic.showingReplacement() && cinematic.state().seconds == sameTime,
               "Paused camera revert lost source timing");
        ++cameraEditChecks;
        for (auto id : {"n64-cinematic-skeletal", "n64-cinematic-sprites"}) {
            demand(select(id), "Existing cinematic character profile did not activate");
            auto rendered = scene();
            if (std::string_view(id).ends_with("skeletal"))
                demand(
                    std::ranges::any_of(rendered.meshes,
                                        [](const auto &m) { return m.source && m.skin && !m.skin->empty(); }),
                    "No replacement skeletal character pose");
            else
                demand(std::ranges::any_of(rendered.sprites,
                                           [](const auto &s) { return s.source && s.directionCount == 8; }),
                       "No existing directional sprite character");
            render(false, false);
            ++representationChecks;
        }
        demand(select("n64-cinematic-skeletal"), "Skeletal presentation restoration failed");
    }
    int oldWidth{}, oldHeight{};
    SDL_GetWindowSize(&window, &oldWidth, &oldHeight);
    for (const auto dimensions : std::array<std::array<int, 2>, 2>{{{960, 720}, {1260, 540}}}) {
        demand(SDL_SetWindowSize(&window, dimensions[0], dimensions[1]), "Cinematic window resize failed");
        renderer.resize();
        render(false, false);
        ++resizeChecks;
    }
    demand(SDL_SetWindowSize(&window, oldWidth, oldHeight), "Cinematic window size restoration failed");
    renderer.resize();
    render(false, false);
    cinematic.fastForward(true);
    cinematic.mode(Mode::replacement);
    render(false, false);
    demand(!cinematic.showingReplacement(), "Fast-forward retained stale replacement");
    cinematic.fastForward(false);
    cinematic.mode(Mode::replacement);
    if (!world) {
        auto unsupported = Json::parse(cinematic.profile()->sourceJson);
        unsupported["sequences"][0].erase("video");
        unsupported["sequences"][0]["type"] = "transition";
        cinematic.saveAndActivate(unsupported.dump(), "owned-no-visual-layer");
        ready();
        cinematic.mode(Mode::replacement);
        render(false, false);
        demand(cinematic.state().active && !cinematic.showingReplacement(),
               "Unsupported cinematic type without a visual layer hid original video");
        cinematic.pause(false);
        std::array<float, 1600> absentLayerAudio{};
        demand(cinematic.audioForBlock(0, absentLayerAudio).policy == audio::Mode::original,
               "Unsupported cinematic visual layer suppressed original audio");
        cinematic.pause(true);
        cinematic.revert();
        cinematic.mode(Mode::replacement);
        demand(cinematic.state().active && cinematic.state().seconds == sameTime,
               "Source-clock profile revert lost the known paused source position");
        ++unsupportedVisualFallbackChecks;
        for (unsigned i = 0; i < 24; ++i) {
            cinematic.preview("opening");
            cinematic.stopPreview();
            maximumRetirementTasks = std::max(maximumRetirementTasks, unsigned(cinematic.retirementTasks()));
            maximumDeferredRetirements =
                std::max(maximumDeferredRetirements, unsigned(cinematic.deferredRetirements()));
            demand(cinematic.retirementTasks() <= 3 && cinematic.deferredRetirements() <= 3,
                   "Rapid cinematic cancellation exceeded bounded cleanup storage");
            cinematic.poll();
            ++retirementStressIterations;
        }
        const auto submitted = audio.outputStatistics().submittedFrames;
        const auto samples = audio.diagnostics().samples;
        cinematic.preview("opening");
        for (unsigned i = 0; i < 12; ++i) {
            SDL_Delay(17);
            cinematic.poll();
            audio.poll();
            render(false, true);
        }
        demand(audio.outputStatistics().submittedFrames > submitted && audio.diagnostics().samples == samples,
               "Paused A/V preview did not play independently of game audio timeline");
        cinematic.previewSeek(.8);
        cinematic.previewPause(true);
        cinematic.poll();
        render(false, true);
        cinematic.stopPreview();
    }
    demand(value(core.frameNumber()) == pausedFrame, "Authoring preview/seek advanced emulation");
    demand(core.resume() == EmulatorResult<>{}, "Native resume unavailable");
    cinematic.pause(false);
    audio.pause(false);
    for (unsigned i = 0; i < 8; ++i) {
        tick({.secondary = i < 4});
        render(false, false);
        SDL_Delay(17);
    }
    demand(!cinematic.state().active, "Skip after pause failed");
    // Reset is a real native reset, not a fabricated save-state restoration.
    const auto completedNativeSequences = nativeProgress();
    const auto epoch = cinematic.state().epoch;
    demand(core.reset() == EmulatorResult<>{}, "Native reset unavailable");
    cinematic.clear();
    audio.clear();
    demand(cinematic.state().epoch > epoch && !cinematic.state().active,
           "Reset retained stale cinematic state");
    if (!cleanCapture.rgba.empty()) {
        std::ofstream image(folder / (world ? "cinematic-world.rgba" : "cinematic-movie.rgba"),
                            std::ios::binary);
        const std::array<std::uint32_t, 2> dimensions{cleanCapture.width, cleanCapture.height};
        image.write(reinterpret_cast<const char *>(dimensions.data()), sizeof(dimensions));
        image.write(reinterpret_cast<const char *>(cleanCapture.rgba.data()),
                    std::streamsize(cleanCapture.rgba.size()));
    }
    performance.exportJson(folder / "performance.json",
                           "Cinematic renderer; actual Vulkan device in application log");
    Json report = {{"format", "mrr-owned-cinematic-acceptance"},
                   {"version", 1},
                   {"world", world},
                   {"nativeActiveFrames", nativeActive},
                   {"replacementFrames", replacementFrames},
                   {"naturalEnds", naturalEnds},
                   {"skipScenarios", skipEnds},
                   {"cameraFrames", cameraFrames},
                   {"subtitleFrames", subtitleFrames},
                   {"frozenNativeChecks", frozen},
                   {"memoryRegion", region},
                   {"memoryOffset", offset},
                   {"memoryBytes", bytes},
                   {"uiFrames", uiFrames},
                   {"videoTextureUpdates", cinematic.uploads()},
                   {"videoGpuColorChecks", videoPixelChecks},
                   {"maximumMediaQuantizationSeconds", maximumMediaLag},
                   {"maximumProducerDecodeMs", maximumDecode},
                   {"fallbackPixelChecks", fallbackChecks},
                   {"resizes", resizeChecks},
                   {"representationChecks", representationChecks},
                   {"pausedCameraEdits", cameraEditChecks},
                   {"sourceTransformChecks", sourceTransformChecks},
                   {"failureResourceChecks", failureResourceChecks},
                   {"unsupportedVisualFallbackChecks", unsupportedVisualFallbackChecks},
                   {"retirementStressIterations", retirementStressIterations},
                   {"maximumRetirementTasks", maximumRetirementTasks},
                   {"maximumDeferredRetirements", maximumDeferredRetirements},
                   {"completedNativeSequencesBeforeReset", completedNativeSequences},
                   {"maximumTextures", maximumTextures},
                   {"maximumAudioQueueMs", maximumQueueMs},
                   {"maximumQueueAndDeviceEstimateMs", maximumLatencyEstimate},
                   {"invalidProfileRollback", true},
                   {"profileRevert", true},
                   {"nativePauseAndReset", true},
                   {"nativeSaveStateRestore", "not exercised by this legacy fixture; see Milestone 23.5 qualification"},
                   {"nativeSelectiveAudio", "unsupported"},
                   {"validation", renderer.validationEnabled()},
                   {"comparisonScope",
                    "Same-frame selected RAM, complete published RGBA/PCM bytes and frame count. Native "
                    "registers/full serialized state and independent replay equivalence not claimed."}};
    std::ofstream(folder / "report.json") << report.dump(2) << '\n';
    std::cout
        << "Owned cinematic Vulkan acceptance passed: " << replacementFrames << " replacement frames, "
        << frozen
        << " frozen native comparisons, four skips, pause/preview/reset; native restoration unavailable\n";
    return 0;
}
} // namespace mrr
