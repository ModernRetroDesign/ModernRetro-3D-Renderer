// SPDX-License-Identifier: MIT
// Explicit local qualification tool. No ROM, PCM, memory, image or save export.
#include "AresAdapter.hpp"
#include "SameBoyAdapter.hpp"
#include <ModernRetro3dRenderer/Audio.hpp>
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
namespace {
template <class T> T value(mrr::EmulatorResult<T> result) {
    if (auto *p = std::get_if<T>(&result))
        return *p;
    throw std::runtime_error("Native observation unavailable");
}
void check(const mrr::EmulatorResult<> &result, std::string_view why) {
    if (!std::holds_alternative<std::monostate>(result))
        throw std::runtime_error(std::string(why));
}
std::uint64_t digest(std::span<const std::byte> bytes) {
    std::uint64_t result = 14695981039346656037ULL;
    for (auto b : bytes)
        result = (result ^ std::to_integer<unsigned>(b)) * 1099511628211ULL;
    return result;
}
std::string read(const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        throw std::runtime_error("Cannot read local configuration");
    return {std::istreambuf_iterator<char>(input), {}};
}
} // namespace
int main(int argc, char **argv) {
    using namespace mrr;
    using namespace mrr::audio;
    using Json = nlohmann::json;
    try {
        if (argc != 3)
            throw std::runtime_error("Usage: mrr_audio_retail_probe PRIVATE_CASE_JSON PRIVATE_REPORT_JSON");
        const auto config = Json::parse(read(argv[1]));
        std::unique_ptr<ICartridgeBackend> backend;
        if (config.at("backend") == "sameboy")
            backend = std::make_unique<SameBoyAdapter>();
        else
            backend = std::make_unique<AresAdapter>();
        auto &core = *backend;
        check(core.initialize(), "Initialization failed");
        if (!core.selectSystem(config.at("system").get<std::string>()))
            throw std::runtime_error("System unavailable");
        if (!core.configureFirmware(std::filesystem::u8path(config.value("firmware", std::string{}))))
            throw std::runtime_error("Firmware integration unavailable");
        const auto loaded = core.loadRom(std::filesystem::u8path(config.at("rom").get<std::string>()));
        check(loaded, core.loadDiagnostic());
        if (config.contains("sha256") && core.cartridge()->sha256 != config.at("sha256").get<std::string>())
            throw std::runtime_error("Private content identity mismatch");
        std::optional<compatibility::Manifest> recipe;
        if (config.contains("recipe"))
            recipe = compatibility::Manifest::parse(
                read(std::filesystem::u8path(config.at("recipe").get<std::string>())));
        const unsigned frames = recipe ? recipe->frameCount() : config.value("frames", 1800U);
        if (frames > 10000)
            throw std::runtime_error("Qualification frame bound");
        Engine engine;
        const auto clip = decodeClip(std::filesystem::path(MRR_PROFILE_ROOT) / "assets/audio/attack.wav");
        PerformanceHistory timing;
        double peak{}, energy{};
        std::uint64_t pcmFrames{}, audible{}, authority{}, changes{}, memoryChecks{}, originalChecks{};
        const std::string observedRegion = config.at("backend") == "sameboy" ? "wram"
                                           : config.at("system") == "n64"    ? "rdram"
                                                                             : "cpu-ram";
        std::size_t observedBytes{};
        std::array<unsigned, 3> modeFrames{};
        double previousEnergy{};
        for (unsigned i = 1; i <= frames; ++i) {
            InputState input;
            if (recipe)
                input = recipe->inputAt(i);
            else {
                input.start = i == 240 || i == 720;
                input.primary = i == 480 || i == 960;
                input.right = i >= 1000 && i < 1300;
            }
            check(core.setInput(input), "Input failed");
            check(core.stepFrame(), "Step failed");
            const auto frame = value(core.frameNumber());
            const auto videoBefore = digest(value(core.videoFrame()).rgba8);
            const auto native = value(core.audioSamples());
            if (native.sampleRate != 48000 || native.channels != 2)
                throw std::runtime_error("Native audio integration format differs");
            const std::vector<float> pcm(native.interleaved.begin(), native.interleaved.end());
            const auto audioBefore = digest(std::as_bytes(std::span(pcm)));
            const auto &region = observedRegion;
            std::vector<std::byte> memory;
            for (const auto &r : value(core.memoryRegions()))
                if (r.id == region)
                    memory.resize(r.size);
            const bool available =
                !memory.empty() && std::holds_alternative<std::monostate>(core.readMemory(region, 0, memory));
            if (available)
                observedBytes = memory.size();
            const auto memoryBefore = digest(memory);
            const unsigned phase = (i / 300) % 3;
            ++modeFrames[phase];
            engine.mode(phase == 0 ? Mode::original : phase == 1 ? Mode::overlay : Mode::fullReplacement);
            if (i % 60 == 0)
                engine.effect("explicit-authored-preview", clip);
            std::vector<float> output(pcm.size());
            engine.render({pcm}, output);
            timing.add("audio.retail.mixer", engine.diagnostics().mixMilliseconds);
            if (phase == 0) {
                const auto raw = std::as_bytes(std::span(pcm)), mixed = std::as_bytes(std::span(output));
                if (!std::equal(raw.begin(), raw.end(), mixed.begin(), mixed.end()))
                    throw std::runtime_error("Original PCM bits changed by presentation");
                ++originalChecks;
            }
            double frameEnergy{};
            for (float sample : pcm) {
                if (!std::isfinite(sample))
                    throw std::runtime_error("Nonfinite native PCM");
                peak = std::max(peak, std::abs(double(sample)));
                frameEnergy += double(sample) * sample;
            }
            if (frameEnergy > 1e-8)
                ++audible;
            if (std::abs(frameEnergy - previousEnergy) > 1e-5)
                ++changes;
            previousEnergy = frameEnergy;
            energy += frameEnergy;
            pcmFrames += pcm.size() / 2;
            if (value(core.frameNumber()) != frame || digest(value(core.videoFrame()).rgba8) != videoBefore ||
                digest(std::as_bytes(value(core.audioSamples()).interleaved)) != audioBefore)
                throw std::runtime_error("Audio presentation changed native authority");
            if (available) {
                ++memoryChecks;
                check(core.readMemory(region, 0, memory), "RAM observation failed");
                if (digest(memory) != memoryBefore)
                    throw std::runtime_error("Audio presentation changed exposed RAM");
            }
            ++authority;
        }
        const auto stats = timing.statistics("audio.retail.mixer");
        Json report = {
            {"format", "mrr-private-audio-qualification"},
            {"version", 1},
            {"title", config.value("title", std::string("local content"))},
            {"backend", config.at("backend")},
            {"system", config.at("system")},
            {"sha256", core.cartridge()->sha256},
            {"frames", frames},
            {"pcmFrames", pcmFrames},
            {"audibleFrames", audible},
            {"peak", peak},
            {"energy", energy},
            {"energyChangeCandidates", changes},
            {"musicIdentity", "unavailable: energy changes are candidates only"},
            {"sfxIdentity", "unavailable"},
            {"selectiveSuppression", "unsupported: final mixed PCM only"},
            {"spatialPositions", "unavailable"},
            {"manualAuthoredPreview", "explicit overlay/full-bus preview; no retail semantic event claimed"},
            {"authorityComparisons", authority},
            {"memoryRegion", observedRegion},
            {"memoryBytes", observedBytes},
            {"memoryComparisons", memoryChecks},
            {"originalBusByteComparisons", originalChecks},
            {"modeFrames", modeFrames},
            {"comparisonScope",
             "Frozen same-frame RAM/RGBA/PCM digest comparisons; Original bus also compared as raw float "
             "bytes. No native serialized-state or independent replay equivalence claim."},
            {"mixerWindow",
             {{"samples", stats.count},
              {"meanMs", stats.mean},
              {"p95Ms", stats.p95},
              {"maximumMs", stats.maximum}}},
            {"configuration", core.configurationIdentity()},
            {"saveFiles", "not configured; private save files untouched"},
            {"exportedPcmMemoryImages", false}};
        std::ofstream out(argv[2]);
        out << report.dump(2) << '\n';
        if (!out)
            throw std::runtime_error("Private report write failed");
        std::cout << report.at("title") << ": " << frames << " native frames; " << audible
                  << " nonzero PCM frames; " << authority
                  << " authority comparisons preserved; semantic audio IDs unavailable\n";
        check(core.unloadGame(), "Unload failed");
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "INTEGRATION_LIMITATION or qualification failure: " << error.what() << '\n';
        return 1;
    }
}
