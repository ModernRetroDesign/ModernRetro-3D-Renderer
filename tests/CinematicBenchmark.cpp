// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Media.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
using namespace mrr;
namespace {
void demand(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
double frequency(const std::vector<float> &pcm, double begin, double end) {
    unsigned crosses{};
    const auto first = std::size_t(begin * 48000), last = std::size_t(end * 48000);
    for (auto i = first + 1; i < last; ++i)
        if (pcm[i - 1] <= 0 && pcm[i] > 0)
            ++crosses;
    return double(crosses) / (end - begin);
}
} // namespace
int main(int argc, char **argv) {
    try {
        demand(argc == 4, "Usage: mrr_cinematic_benchmark OWNED_OPENING OWNED_LONG_VIDEO REPORT_JSON");
        PerformanceHistory history;
        media::Decoder decoder(argv[1]);
        media::Decoded item;
        std::vector<float> sound(3 * 48000);
        unsigned decoded{}, blocks{};
        double firstVideo = -1, lastVideo{}, firstAudio = 10, lastAudio{}, maxGap{};
        std::optional<std::int64_t> audioEnd;
        for (;;) {
            const auto start = std::chrono::steady_clock::now();
            const auto more = decoder.next(item);
            history.add(
                "decode-call",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            if (!more)
                break;
            if (item.video) {
                if (firstVideo < 0)
                    firstVideo = item.video->pts;
                lastVideo = item.video->pts;
                ++decoded;
            }
            if (item.audio) {
                const auto &audio = *item.audio;
                firstAudio = std::min(firstAudio, double(audio.firstSample) / 48000);
                if (audioEnd)
                    maxGap = std::max(maxGap, double(std::abs(audio.firstSample - *audioEnd)) / 48000);
                audioEnd = audio.firstSample + std::int64_t(audio.stereo.size() / 2);
                lastAudio = double(*audioEnd) / 48000;
                for (std::size_t i = 0; i < audio.stereo.size() / 2; ++i) {
                    const auto sample = audio.firstSample + std::int64_t(i);
                    if (sample >= 0 && sample < std::int64_t(sound.size()))
                        sound[std::size_t(sample)] = audio.stereo[i * 2];
                }
                ++blocks;
            }
        }
        const auto low = frequency(sound, .1, .9), high = frequency(sound, 1.1, 1.9);
        demand(decoded == 60 && std::abs(low - 440) < 5 && std::abs(high - 880) < 5,
               "Owned video/audio frequency or frame count mismatch");
        demand(maxGap < .001 && std::abs(firstVideo - firstAudio) < .04,
               "Decoded A/V timestamps exceeded the declared fixture tolerance");
        const auto memoryBefore = processMemoryStatistics();
        std::uint64_t maximumWorking{}, maximumPrivate{};
        std::size_t maximumVideoBytes{}, maximumAudioBytes{};
        unsigned maximumVideoQueue{}, maximumAudioQueue{}, presented{};
        double maximumLag{};
        media::Statistics final;
        {
            media::Player stream(argv[2]);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(120);
            for (unsigned i = 0; i < 3750; ++i) {
                const double time = double(i) / 30;
                stream.target(time);
                std::shared_ptr<const media::VideoFrame> frame;
                while (std::chrono::steady_clock::now() < deadline) {
                    frame = stream.frame(time);
                    auto s = stream.statistics();
                    demand(!s.failed, s.diagnostic.c_str());
                    if (frame && time - frame->pts < .034)
                        break;
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                demand(frame && time - frame->pts < .034, "Long stream did not follow timestamps");
                ++presented;
                std::array<float, 3200> audio{};
                stream.audio(time, audio);
                const auto s = stream.statistics();
                maximumVideoQueue = std::max(maximumVideoQueue, s.videoQueue);
                maximumAudioQueue = std::max(maximumAudioQueue, s.audioQueue);
                maximumVideoBytes = std::max(maximumVideoBytes, s.queuedVideoBytes);
                maximumAudioBytes = std::max(maximumAudioBytes, s.queuedAudioBytes);
                maximumLag = std::max(maximumLag, time - frame->pts);
                if (i % 60 == 0) {
                    const auto m = processMemoryStatistics();
                    maximumWorking = std::max(maximumWorking, m.workingSet);
                    maximumPrivate = std::max(maximumPrivate, m.privateCommit);
                }
            }
            final = stream.statistics();
            stream.cancel();
        }
        for (unsigned i = 0; i < 24; ++i) {
            media::Player stream(argv[1]);
            stream.seek(.5);
            stream.seek(1.2);
            stream.cancel();
        }
        demand(maximumVideoQueue <= media::Player::videoCapacity &&
                   maximumAudioQueue <= media::Player::audioCapacity,
               "Streaming queue exceeded its bound");
        demand(maximumVideoBytes <= 5ULL * 1280 * 720 * 4 &&
                   maximumAudioBytes <= 64ULL * 32768 * 2 * sizeof(float),
               "Streaming memory exceeded its explicit frame bounds");
        const auto memoryAfter = processMemoryStatistics();
        const auto cost = history.statistics("decode-call");
        nlohmann::json report = {
            {"format", "mrr-owned-cinematic-performance"},
            {"decoder", media::configuration()},
            {"openingFrames", decoded},
            {"audioBlocks", blocks},
            {"firstVideoPts", firstVideo},
            {"firstAudioPts", firstAudio},
            {"lastVideoPts", lastVideo},
            {"lastAudioPts", lastAudio},
            {"maximumAudioTimestampGapSeconds", maxGap},
            {"toneHz", {low, high}},
            {"decodeCallMs", {{"mean", cost.mean}, {"p95", cost.p95}, {"maximum", cost.maximum}}},
            {"longVideoSeconds", 125},
            {"longPresentedFrames", presented},
            {"maximumVideoPtsQuantizationSeconds", maximumLag},
            {"videoQueueMaximum", maximumVideoQueue},
            {"audioQueueMaximum", maximumAudioQueue},
            {"queuedRgbaBytesMaximum", maximumVideoBytes},
            {"queuedPcmBytesMaximum", maximumAudioBytes},
            {"workingSetBefore", memoryBefore.workingSet},
            {"workingSetMaximum", maximumWorking},
            {"privateCommitMaximum", maximumPrivate},
            {"workingSetAfterCloseAnd24Cancels", memoryAfter.workingSet},
            {"scope", "Accelerated logical source timeline, software decode, bounded queues and process "
                      "memory; no physical display/acoustic latency or native save-state equivalence claim"}};
        std::ofstream(argv[3]) << report.dump(2) << '\n';
        std::cout << "PASS owned 125-second HD stream, 3750 timestamps, bounded queues, A/V tones and 24 "
                     "cancellation cycles\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
