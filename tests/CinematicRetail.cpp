// SPDX-License-Identifier: MIT
// Explicit local qualification. Exports scalar results only; never ROM/media/dialogue/RAM/saves.
#include "AresAdapter.hpp"
#include "SameBoyAdapter.hpp"
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
namespace {
using Json = nlohmann::json;
template <class T> T value(mrr::EmulatorResult<T> result) {
    if (auto *data = std::get_if<T>(&result))
        return *data;
    throw std::runtime_error("Native observation unavailable");
}
void check(mrr::EmulatorResult<> result) {
    if (!std::holds_alternative<std::monostate>(result))
        throw std::runtime_error("Native integration operation unavailable");
}
std::string read(const std::filesystem::path &path) {
    std::ifstream input(path);
    if (!input)
        throw std::runtime_error("Private case unavailable");
    return {std::istreambuf_iterator<char>(input), {}};
}
} // namespace
int main(int argc, char **argv) {
    using namespace mrr;
    using namespace mrr::cinematic;
    try {
        if (argc != 3)
            throw std::runtime_error("Usage: mrr_cinematic_retail_probe PRIVATE_CASE PRIVATE_REPORT");
        const auto config = Json::parse(read(argv[1]));
        std::unique_ptr<ICartridgeBackend> backend;
        if (config.at("backend") == "sameboy")
            backend = std::make_unique<SameBoyAdapter>();
        else
            backend = std::make_unique<AresAdapter>();
        auto &core = *backend;
        check(core.initialize());
        if (!core.selectSystem(config.at("system").get<std::string>()))
            throw std::runtime_error("System integration unavailable");
        if (!core.configureFirmware(std::filesystem::path(config.value("firmware", std::string{}))))
            throw std::runtime_error("Firmware integration unavailable");
        check(core.loadRom(std::filesystem::path(config.at("rom").get<std::string>())));
        if (config.contains("sha256") && core.cartridge()->sha256 != config.at("sha256").get<std::string>())
            throw std::runtime_error("Content identity mismatch");
        const auto regions = value(core.memoryRegions());
        if (regions.empty())
            throw std::runtime_error("Read-only memory integration unavailable");
        const auto system = config.at("system").get<std::string>();
        const auto regionName = config.at("backend") == "sameboy" ? "wram"
                                : system == "n64"                 ? "rdram"
                                                                  : "cpu-ram";
        const auto found = std::find_if(regions.begin(), regions.end(),
                                        [&](const auto &region) { return region.id == regionName; });
        if (found == regions.end())
            throw std::runtime_error("Requested native RAM region unavailable");
        const auto region = *found;
        std::vector<std::byte> before(region.size), after(region.size);
        const auto revision = config.at("backend") == "sameboy" ? "ea667ad79aa28409f034b1fd6da7304e1844750d"
                                                                : "0aafd85789215e84e1e43415c07d4c88461b7899";
        audio::Binding binding{config.at("system").get<std::string>(),
                               config.at("backend").get<std::string>(), revision, core.cartridge()->sha256};
        auto candidate = std::make_shared<Profile>();
        candidate->binding = binding;
        candidate->mode = Mode::replacement;
        candidate->detection.identity.region = region.id;
        candidate->detection.identity.offset = 0;
        candidate->detection.identity.width = 1;
        candidate->detection.identity.verified = false;
        candidate->detection.identity.evidence =
            "Unverified raw observation; no cinematic identity or boundaries inferred";
        Controller controller;
        controller.activate(candidate, binding);
        audio::Engine mixer;
        unsigned nonzeroVideo{}, audible{}, comparisons{}, candidates{}, memoryChecks{}, memoryUnavailable{};
        Json unavailableReasons = Json::object();
        std::optional<compatibility::Manifest> recipe;
        if (config.contains("recipe"))
            recipe = compatibility::Manifest::parse(
                read(std::filesystem::path(config.at("recipe").get<std::string>())));
        const unsigned frames = recipe ? recipe->frameCount() : config.value("frames", 1800U);
        if (frames > 10000)
            throw std::runtime_error("Qualification frame bound exceeded");
        for (unsigned i = 1; i <= frames; ++i) {
            InputState input;
            if (recipe)
                input = recipe->inputAt(i);
            else {
                input.start = i == 240 || i == 720;
                input.primary = i == 480 || i == 960;
            }
            check(core.setInput(input));
            check(core.stepFrame());
            const auto frame = value(core.frameNumber());
            const auto video = value(core.videoFrame());
            std::vector<std::byte> pixels(video.rgba8.begin(), video.rgba8.end());
            const auto pcm = value(core.audioSamples());
            std::vector<float> sound(pcm.interleaved.begin(), pcm.interleaved.end()), output(sound.size());
            const auto memoryResult = core.readMemory(region.id, 0, before);
            const bool memoryAvailable = std::holds_alternative<std::monostate>(memoryResult);
            if (!memoryAvailable) {
                ++memoryUnavailable;
                const auto reason = std::string(emulatorErrorName(std::get<EmulatorError>(memoryResult)));
                unavailableReasons[reason] = unavailableReasons.value(reason, 0U) + 1;
            }
            const auto observation = cinematic::observe(core, candidate->detection, 0);
            const auto info = core.systemInformation();
            const auto &state =
                controller.advance(observation, info.frameRateNumerator, info.frameRateDenominator);
            if (state.active || state.playback == Playback::playing)
                throw std::runtime_error("Unverified retail source incorrectly activated replacement");
            if (observation.identity)
                ++candidates;
            audio::SourceBuses buses{sound};
            buses.cinematic = {true, audio::Mode::original, {}};
            mixer.render(buses, output);
            if (sound.size() != output.size() ||
                (!sound.empty() && std::memcmp(sound.data(), output.data(), sound.size() * sizeof(float))))
                throw std::runtime_error("Native fallback PCM changed");
            if (std::ranges::any_of(sound, [](float sample) { return std::abs(sample) > .0001F; }))
                ++audible;
            if (std::ranges::any_of(pixels,
                                    [](std::byte b) { return b != std::byte(0) && b != std::byte(255); }))
                ++nonzeroVideo;
            const auto finalMemoryResult = core.readMemory(region.id, 0, after);
            if (finalMemoryResult != memoryResult || (memoryAvailable && before != after))
                throw std::runtime_error("Read-only inspection changed native RAM or its availability");
            if (memoryAvailable)
                ++memoryChecks;
            const auto finalVideo = value(core.videoFrame());
            const auto finalAudio = value(core.audioSamples());
            if (frame != value(core.frameNumber()) || pixels.size() != finalVideo.rgba8.size() ||
                !std::equal(pixels.begin(), pixels.end(), finalVideo.rgba8.begin()) ||
                sound.size() != finalAudio.interleaved.size() ||
                (!sound.empty() &&
                 std::memcmp(sound.data(), finalAudio.interleaved.data(), sound.size() * sizeof(float))))
                throw std::runtime_error("Read-only cinematic inspection changed native output or RAM");
            ++comparisons;
        }
        Json report = {
            {"format", "mrr-private-cinematic-qualification"},
            {"version", 1},
            {"title", config.value("title", std::string("Local game"))},
            {"system", binding.system},
            {"backend", binding.backend},
            {"revision", binding.revision},
            {"sha256", binding.sha256},
            {"frames", frames},
            {"initialization",
             "Fresh native load; supplied ordinary input recipe; no private save root configured"},
            {"configuration", core.configurationIdentity()},
            {"authorityComparisons", comparisons},
            {"memoryRegion", region.id},
            {"memoryBytes", region.size},
            {"memoryComparisons", memoryChecks},
            {"memoryUnavailableFrames", memoryUnavailable},
            {"memoryUnavailableReasons", unavailableReasons},
            {"nonzeroNativeVideoFrames", nonzeroVideo},
            {"audibleNativeFrames", audible},
            {"rawCandidateFrames", candidates},
            {"cinematicIdentity", "unavailable: no verified retail mapping"},
            {"cinematicStartEnd", "unavailable"},
            {"retailReplacementPlayback", "not qualified; original retained"},
            {"semanticDialogue", "unavailable"},
            {"nativeSaveStateRestore", "not exercised by this legacy fixture; see Milestone 23.5 qualification"},
            {"classification", "INTEGRATION_LIMITATION: cinematic observation/mapping unavailable; no "
                               "emulator defect inferred"},
            {"comparisonScope", "Frozen selected full RAM region when available (unavailable frames counted "
                                "separately) and all published RGBA/PCM bytes/frame number; "
                                "no independent replay/full serialized-state equivalence"},
            {"commercialMediaExported", false},
            {"saveFiles", "not configured; prior saves untouched"}};
        std::ofstream(argv[2]) << report.dump(2) << '\n';
        check(core.unloadGame());
        std::cout << report.at("title") << ": " << comparisons
                  << " native comparisons; semantic cinematic mapping unavailable; original retained\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "INTEGRATION_LIMITATION or qualification failure: " << error.what() << '\n';
        return 1;
    }
}
