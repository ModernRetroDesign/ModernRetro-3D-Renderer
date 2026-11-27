// SPDX-License-Identifier: MIT
// Explicit private qualification; exports scalar evidence, never game media, RAM, firmware or saves.
#include "ConsoleAudio.hpp"
#include "ConsoleEnvironment.hpp"
#include "ConsoleSession.hpp"
#include "EnvironmentAcceptance.hpp"
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <thread>

namespace mrr {
namespace {
using Json = nlohmann::json;
void demand(bool value, std::string_view message) {
    if (!value)
        throw std::runtime_error(std::string(message));
}
std::string read(const std::filesystem::path &path) {
    demand(std::filesystem::is_regular_file(path) && std::filesystem::file_size(path) <= 1024 * 1024,
           "Private case/recipe missing or excessive");
    std::ifstream input(path);
    demand(bool(input), "Cannot open private case/recipe");
    return {std::istreambuf_iterator<char>(input), {}};
}
template <class T> T value(const EmulatorResult<T> &result) {
    auto p = std::get_if<T>(&result);
    demand(p != nullptr, "Native observation unavailable");
    return *p;
}
unsigned difference(const RgbaImage &a, const RgbaImage &b) {
    demand(a.width == b.width && a.height == b.height, "Private comparison extent changed");
    unsigned n = 0;
    for (std::size_t i = 0; i < a.rgba.size(); i += 4)
        n += std::abs(int(a.rgba[i]) - b.rgba[i]) + std::abs(int(a.rgba[i + 1]) - b.rgba[i + 1]) +
                 std::abs(int(a.rgba[i + 2]) - b.rgba[i + 2]) >
             12;
    return n;
}
} // namespace
ConsoleRunOptions environmentRetailOptions(const std::filesystem::path &file,
                                           const std::filesystem::path &report) {
    const auto config = Json::parse(read(file));
    ConsoleRunOptions options;
    options.rom = std::filesystem::path(config.at("rom").get<std::string>());
    options.system = config.at("system").get<std::string>();
    options.backend = config.at("backend").get<std::string>();
    options.firmwareRoot = std::filesystem::path(config.value("firmware", std::string{}));
    options.smoke = true;
    options.noSaves = true;
    options.environmentCase = file;
    options.environmentReport = report;
    return options;
}
int environmentRetailAcceptance(ConsoleEnvironment &environment, ConsoleAudio &audio, ICartridgeBackend &core,
                                IRenderer &renderer, const std::filesystem::path &root,
                                const std::filesystem::path &caseFile,
                                const std::filesystem::path &reportFile,
                                const std::function<void(InputState)> &tick,
                                const std::function<RenderScene()> &scene) {
    static_cast<void>(root);
    const auto config = Json::parse(read(caseFile));
    const auto info = core.systemInformation();
    if (config.contains("sha256"))
        demand(core.cartridge()->sha256 == config.at("sha256").get<std::string>(),
               "Private content identity mismatch");
    const auto backend = config.at("backend").get<std::string>();
    const auto revision = backend == "sameboy" ? "ea667ad79aa28409f034b1fd6da7304e1844750d"
                                               : "0aafd85789215e84e1e43415c07d4c88461b7899";
    const auto regionName = backend == "sameboy" ? "wram" : info.systemId == "n64" ? "rdram" : "cpu-ram";
    auto regions = value(core.memoryRegions());
    const auto found = std::find_if(regions.begin(), regions.end(),
                                    [&](const MemoryRegion &r) { return r.id == regionName; });
    demand(found != regions.end() && found->size <= 16 * 1024 * 1024,
           "Full exposed retail RAM region unavailable");
    const auto region = *found;
    const auto native = value(core.videoFrame());
    Json profile = {
        {"type", "mrr-environment"},
        {"version", 1},
        {"id", "private-retail-environment"},
        {"name", "Explicit authored local screen presentation; no retail semantics"},
        {"binding",
         {{"system", info.systemId},
          {"backend", backend},
          {"revision", revision},
          {"sha256", core.cartridge()->sha256}}},
        {"enabled", true},
        {"safeState", "original"},
        {"assets", Json::object()},
        {"fields",
         Json::array(
             {{{"id", "unreviewed-byte"},
               {"region", regionName},
               {"offset", 0},
               {"width", 1},
               {"verified", false},
               {"evidence",
                "Raw observation is unreviewed; it does not identify native water/weather/level/camera."}}})},
        {"states",
         {{"original", {{"name", "Original fallback"}, {"enabled", false}}},
          {"world",
           {{"name", "World candidate must fall back without qualified geometry"},
            {"atmosphere", {{"sky", true}}}}},
          {"screen",
           {{"name", "Explicit authored rain screen overlay"},
            {"space", "enhanced2d"},
            {"weather", "rain"},
            {"intensity", .7},
            {"wind", {{"speed", 1}}},
            {"emission",
             {{"min", {0, 16, -1}}, {"max", {native.width, native.height, 1}}, {"target", "camera"}}},
            {"particleBudget", 96}}}}},
        {"rules",
         Json::array({{{"id", "reject-unverified-weather"},
                       {"state", "world"},
                       {"tier", "pack"},
                       {"evidence", "Unverified native byte must not activate a semantic environment"},
                       {"conditions", Json::array({{{"field", "unreviewed-byte"},
                                                    {"minimum", 0},
                                                    {"maximum", 255},
                                                    {"confidence", "verified"}}})}}})}};
    profile["states"]["screen-neutral"] = {{"name", "Neutral enhanced-2D underlay control"},
                                           {"space", "enhanced2d"}};
    environment.saveAndActivate(
        profile.dump(),
        "retail-environment-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    do {
        environment.poll();
        audio.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (environment.preparing() && std::chrono::steady_clock::now() < deadline);
    demand(environment.profile() && !environment.preparing(), "Private environment profile did not prepare");
    audio.mode(audio::Mode::overlay);
    std::optional<compatibility::Manifest> recipe;
    if (config.contains("recipe"))
        recipe = compatibility::Manifest::parse(
            read(std::filesystem::path(config.at("recipe").get<std::string>())));
    const auto frames = recipe ? recipe->frameCount() : config.value("frames", 1800U);
    demand(frames > 0 && frames <= 10000, "Private frame bound exceeded");
    std::vector<std::byte> before(region.size), after(region.size);
    unsigned comparisons = 0, memoryChecks = 0, memoryUnavailable = 0, unknownContexts = 0, renderChecks = 0,
             screenChecks = 0, nonzeroVideo = 0, audible = 0;
    Json unavailable = Json::object(), renderEvidence = Json::array();
    auto nativePresentation = [&] {
        const auto source = scene();
        demand(source.originalFrame.has_value(), "Published native framebuffer texture unavailable");
        RenderScene result;
        result.camera = {{0, 2, 12}, {}};
        result.clearColor = {};
        result.originalFrame = source.originalFrame;
        result.sourceView = source.originalFrame;
        result.sourceView->mode = SourceViewMode::original;
        result.pixels = {source.originalFrame->width, source.originalFrame->height, false, true, false, true};
        // Anchor qualification to native pixels even if an unrelated model preview was already available.
        if (environment.presentationActive())
            environment.apply(result);
        return result;
    };
    for (unsigned i = 1; i <= frames; ++i) {
        InputState input;
        if (recipe)
            input = recipe->inputAt(i);
        else {
            input.start = i == 240 || i == 720;
            input.primary = i == 480 || i == 960;
        }
        tick(input);
        const auto frame = value(core.frameNumber());
        const auto video = value(core.videoFrame());
        const auto pcm = value(core.audioSamples());
        std::vector<std::byte> pixels(video.rgba8.begin(), video.rgba8.end());
        std::vector<float> samples(pcm.interleaved.begin(), pcm.interleaved.end());
        const auto memory = core.readMemory(region.id, 0, before);
        const bool memoryAvailable = memory == EmulatorResult<>{};
        if (!memoryAvailable) {
            ++memoryUnavailable;
            const auto error = std::get_if<EmulatorError>(&memory);
            const auto key = error ? std::string(emulatorErrorName(*error)) : "unknown";
            unavailable[key] = unavailable.value(key, 0U) + 1;
        }
        demand(environment.state().active == "original" && !environment.state().context.worldAvailable,
               "Unverified retail context was promoted to reconstructed environment");
        ++unknownContexts;
        const bool visible =
            std::ranges::any_of(pixels, [](std::byte b) { return b != std::byte{} && b != std::byte{255}; });
        nonzeroVideo += visible;
        audible += std::ranges::any_of(samples, [](float s) { return std::abs(s) > .0001F; });
        if (visible && (i % 120 == 0 || i == frames)) {
            RgbaImage original, world, neutral, screen, restored;
            demand(renderer.render(nativePresentation(), {}, &original), "Private Original render deferred");
            environment.overrideState("world");
            demand(renderer.render(nativePresentation(), {}, &world),
                   "Private world fallback render deferred");
            demand(environment.statistics().worldFallback && original.rgba == world.rgba,
                   "Unknown retail world did not retain Original");
            environment.overrideState("screen-neutral");
            demand(renderer.render(nativePresentation(), {}, &neutral),
                   "Neutral enhanced-2D control deferred");
            demand(difference(original, neutral) == 0,
                   "Neutral enhanced-2D underlay changed the native viewport/color beyond HDR rounding");
            environment.overrideState("screen");
            auto overlay = nativePresentation();
            demand(renderer.render(overlay, {}, &screen), "Private authored screen render deferred");
            const auto changed = difference(original, screen);
            if (!(environment.statistics().precipitation > 0 && changed > 10)) {
                const auto timing = renderer.renderTimings();
                throw std::runtime_error(
                    "Explicit authored retail screen overlay unavailable: native frame " +
                    std::to_string(frame) + ", surface " + std::to_string(video.width) + "x" +
                    std::to_string(video.height) + ", boundary " + std::to_string(unsigned(video.boundary)) +
                    ", particles " + std::to_string(environment.statistics().precipitation) +
                    ", changed pixels " + std::to_string(changed) + ", sprite instances " +
                    std::to_string(timing.spriteInstances) + ", state " + environment.state().active);
            }
            ++screenChecks;
            environment.overrideState({});
            demand(renderer.render(nativePresentation(), {}, &restored), "Private Original restore deferred");
            demand(original.rgba == restored.rgba, "Private environment exit did not restore Original");
            ++renderChecks;
            renderEvidence.push_back({{"frame", frame},
                                      {"authoredScreenChangedPixels", changed},
                                      {"worldFallbackEqual", true},
                                      {"neutralUnderlayMatched", true},
                                      {"originalRestored", true},
                                      {"semanticConfidence", "unknown; selected overlay authored"}});
        }
        const auto finalMemory = core.readMemory(region.id, 0, after);
        demand(finalMemory == memory && (!memoryAvailable || before == after),
               "Environment changed retail RAM/availability");
        memoryChecks += memoryAvailable;
        const auto finalVideo = value(core.videoFrame());
        const auto finalAudio = value(core.audioSamples());
        demand(frame == value(core.frameNumber()) && video.frame == finalVideo.frame &&
                   video.width == finalVideo.width && video.height == finalVideo.height &&
                   video.rowBytes == finalVideo.rowBytes && video.boundary == finalVideo.boundary &&
                   pixels.size() == finalVideo.rgba8.size() &&
                   std::equal(pixels.begin(), pixels.end(), finalVideo.rgba8.begin()) &&
                   samples.size() == finalAudio.interleaved.size() &&
                   (samples.empty() || std::memcmp(samples.data(), finalAudio.interleaved.data(),
                                                   samples.size() * sizeof(float)) == 0),
               "Environment changed native retail output");
        ++comparisons;
    }
    demand(renderChecks > 0 && nonzeroVideo > 0,
           "Configured retail scenario produced no qualifiable native picture");
    Json report = {
        {"format", "mrr-private-environment-qualification"},
        {"version", 1},
        {"title", config.value("title", std::string("Local game"))},
        {"system", info.systemId},
        {"backend", backend},
        {"revision", revision},
        {"sha256", core.cartridge()->sha256},
        {"configuration", core.configurationIdentity()},
        {"initialization", "Fresh normal native load and supplied ordinary input recipe; no save root "
                           "configured; no forced initialization or RNG"},
        {"frames", frames},
        {"authorityComparisons", comparisons},
        {"memoryRegion", region.id},
        {"memoryBytes", region.size},
        {"memoryComparisons", memoryChecks},
        {"memoryUnavailableFrames", memoryUnavailable},
        {"memoryUnavailableReasons", unavailable},
        {"unknownContextFrames", unknownContexts},
        {"nonzeroNativeVideoFrames", nonzeroVideo},
        {"audibleNativeFrames", audible},
        {"renderComparisons", renderChecks},
        {"authoredScreenChecks", screenChecks},
        {"comparisonScope", "Each native frame frozen during observer/application work; all available "
                            "exposed RAM bytes and published RGBA/PCM/frame. Render comparisons on listed "
                            "same-frame samples. No cross-run or save-state equivalence."},
        {"retailEnvironmentSemantics", "unavailable: no verified water/weather/level/camera mapping"},
        {"retailWorldReconstruction", "unavailable; world request rejected to Original"},
        {"screenPresentation",
         "explicit authored screen rain only; no inferred native weather, new world geometry or free camera"},
        {"uiLimitation", "Fused native HUD cannot be separated/graded independently without a reviewed "
                         "profile; Original remains available"},
        {"nativeSaveStateRewind", "not exercised by this environment fixture; see per-system Milestone 23.5 capabilities"},
        {"capturesExported", false},
        {"imageComparisons",
         {{"originalWorldAndRestore", "exact captured RGBA equality"},
          {"neutralUnderlay",
           "RGB channel absolute-difference sum <= 12 per pixel for HDR intermediate rounding"},
          {"rainMinimumChangedPixels", 11}}},
        {"renders", renderEvidence}};
    if (!reportFile.parent_path().empty())
        std::filesystem::create_directories(reportFile.parent_path());
    std::ofstream output(reportFile);
    output << report.dump(2) << '\n';
    demand(bool(output), "Cannot write private scalar report");
    std::cout << "Private retail environment qualified " << comparisons << " frozen native frames; "
              << renderChecks
              << " Original/world-fallback/authored-screen/restore image comparisons. Retail semantics/world "
                 "reconstruction remain unavailable. No game media exported.\n";
    return 0;
}
} // namespace mrr
