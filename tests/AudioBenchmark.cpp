// SPDX-License-Identifier: MIT
#include "AudioOutput.hpp"
#include <ModernRetro3dRenderer/Audio.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
using namespace mrr;
using namespace mrr::audio;
namespace {
void require(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}
nlohmann::json statistics(const SampleStatistics &s) {
    return {{"count", s.count}, {"meanMs", s.mean}, {"p95Ms", s.p95}, {"p99Ms", s.p99}, {"maxMs", s.maximum}};
}
} // namespace
int main(int argc, char **argv) {
    try {
        if (argc != 5 && argc != 6)
            throw std::runtime_error(
                "Usage: mrr_audio_benchmark ASSET OFFLINE_SECONDS WALL_SECONDS REPORT_JSON [--play]");
        const auto asset = std::filesystem::path(argv[1]);
        const unsigned offline = unsigned(std::stoul(argv[2])), seconds = unsigned(std::stoul(argv[3]));
        require(offline <= 3600 && seconds <= 60, "Benchmark duration bound");
        const bool play = argc == 6 && std::string_view(argv[5]) == "--play";
        Engine engine;
        engine.mode(Mode::fullReplacement);
        engine.gain(Bus::master, .12F);
        auto stream = std::make_shared<Stream>(asset, Loop{0, 0, -1});
        require(engine.music("soak", stream, 0), "Stream unavailable");
        auto effect = decodeClip(std::filesystem::path(MRR_PROFILE_ROOT) / "assets/audio/attack.wav");
        VoiceSettings settings;
        settings.loop = true;
        settings.maxInstances = 32;
        require(engine.effect("bounded-loop", effect, settings), "Loop unavailable");
        PerformanceHistory history;
        std::array<float, 1600> samples{};
        std::uint64_t rendered{}, blocks{};
        std::size_t maximumBytes{}, maximumBuffered{};
        float peak{};
        const auto start = std::chrono::steady_clock::now();
        auto memoryStart = processMemoryStatistics();
        auto render = [&] {
            engine.render({}, samples);
            history.add("audio.mixer", engine.diagnostics().mixMilliseconds);
            for (auto sample : samples) {
                require(std::isfinite(sample), "Nonfinite output");
                peak = std::max(peak, std::abs(sample));
            }
            rendered += samples.size() / 2;
            ++blocks;
            maximumBytes = std::max(maximumBytes, engine.diagnostics().residentBytes);
            maximumBuffered = std::max(maximumBuffered, stream->buffered());
        };
        const auto offlineDeadline = start + std::chrono::seconds(120);
        for (std::uint64_t i = 0; i < std::uint64_t(offline) * 60; ++i) {
            while (stream->buffered() < 800 && !stream->failed()) {
                require(std::chrono::steady_clock::now() < offlineDeadline, "Offline stream deadline");
                std::this_thread::yield();
            }
            require(!stream->failed(), "Streaming decode failed");
            render();
        }
        const auto offlineElapsed =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        const auto offlineStats = history.statistics("audio.mixer");
        history.clear();
        // Maximum-voice benchmark runs separately from the long stream so elapsed
        // source time and resident voice limits are independently reviewable.
        for (unsigned i = 0; i < 30; ++i)
            require(engine.effect("voice-limit", effect, settings), "Voice limit setup failed");
        std::unique_ptr<Output> output;
        if (play) {
            output = std::make_unique<Output>();
            require(output->available(), "Output device unavailable");
            output->pause(false);
        }
        const auto wallStart = std::chrono::steady_clock::now();
        auto next = wallStart;
        for (unsigned i = 0; i < seconds * 60; ++i) {
            next = wallStart + std::chrono::nanoseconds((std::uint64_t(i) + 1) * 1000000000ULL / 60);
            render();
            if (output)
                output->push(samples);
            std::this_thread::sleep_until(next);
        }
        const auto wallElapsed =
            std::chrono::duration<double>(std::chrono::steady_clock::now() - wallStart).count();
        const auto memoryEnd = processMemoryStatistics();
        const auto &d = engine.diagnostics();
        require(!stream->failed() && d.voices <= 32 && maximumBuffered <= Stream::capacity && peak <= 1,
                "Audio resource or sample bound failed");
        auto stats = output ? output->statistics() : OutputStatistics{};
        nlohmann::json report = {
            {"format", "mrr-audio-benchmark"},
            {"version", 1},
            {"asset", asset.filename().string()},
            {"sourceRate", stream->metadata().rate},
            {"codec", stream->metadata().codec},
            {"residentSfxDecodeMs", effect->decodeMilliseconds},
            {"residentSfxConversionMs", effect->conversionMilliseconds},
            {"offlineSourceSeconds", offline},
            {"offlineWallSeconds", offlineElapsed},
            {"offlineMixerWindow", statistics(offlineStats)},
            {"pacedSeconds", wallElapsed},
            {"pacedMixerWindow", statistics(history.statistics("audio.mixer"))},
            {"outputEnabled", play},
            {"blocks", blocks},
            {"outputFrames", rendered},
            {"peak", peak},
            {"activeVoices", d.voices},
            {"maximumPlaybackWorkingBytes", maximumBytes},
            {"maximumStreamBufferedFrames", maximumBuffered},
            {"streamCapacity", Stream::capacity},
            {"producerDecodeAndConversionMs", stream->decodeMilliseconds()},
            {"streamStarvedFrames", d.underruns},
            {"streamFailures", d.streamFailures},
            {"processWorkingSetBefore", memoryStart.workingSet},
            {"processWorkingSetAfter", memoryEnd.workingSet},
            {"processPeakWorkingSet", memoryEnd.peakWorkingSet},
            {"processPrivateCommitBefore", memoryStart.privateCommit},
            {"processPrivateCommitAfter", memoryEnd.privateCommit},
            {"queueDrops", stats.overflows},
            {"emptyOutputDemandNotifications", stats.emptyRequests},
            {"callbackMeanUs", stats.callbackMeanMicroseconds},
            {"callbackMaximumUs", stats.callbackMaximumMicroseconds},
            {"queuePlusPeriodLatencyEstimateMs", stats.latencyEstimateMilliseconds},
            {"hardwareLatencyMeasured", false},
            {"callbackScope", "SDL demand notification only; conversion/device work not instrumented"}};
        std::ofstream file(argv[4]);
        file << report.dump(2) << '\n';
        require(bool(file), "Report write failed");
        std::cout << report.dump(2) << '\n';
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
