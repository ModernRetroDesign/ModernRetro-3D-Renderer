// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "AudioOutput.hpp"
#include <array>
#include <doctest/doctest.h>
#include <iostream>
using namespace mrr::audio;
TEST_CASE("SDL output enumerates switches converts and bounds its only playback queue") {
    Output output;
    REQUIRE_MESSAGE(output.available(), output.error());
    auto devices = output.devices();
    CHECK_FALSE(devices.empty());
    output.pause(false);
    std::array<float, 1600> samples{};
    std::uint64_t observed{};const auto immutable=samples;
    output.observer([&](std::span<const float> pcm,auto firstSample,auto epoch){CHECK(epoch>0);CHECK(firstSample>=std::chrono::steady_clock::now()-std::chrono::seconds(1));CHECK(std::equal(pcm.begin(),pcm.end(),immutable.begin(),immutable.end()));observed+=pcm.size()/2;});
    CHECK(output.push(samples));
    CHECK(observed==800);
    for (unsigned i = 0; i < 20; ++i)
        output.push(samples);
    CHECK(output.statistics().queuedFrames <= 4800);
    CHECK(output.statistics().overflows > 0);
    output.pause(true);
    CHECK(output.statistics().queuedFrames == 0);
    CHECK_FALSE(output.push(samples));
    const auto accepted=observed;
    CHECK_FALSE(output.push(samples));CHECK(observed==accepted);CHECK(samples==immutable);
    output.pause(false);
    for (const auto &device : devices) {
        CHECK(output.open(device.id));
        CHECK(output.push(samples));
        auto stats = output.statistics();
        CHECK(stats.deviceRate > 0);
        CHECK(stats.deviceChannels > 0);
        std::cout << "Output " << device.name << ": " << stats.deviceRate << " Hz " << stats.deviceChannels
                  << " channels, device period " << stats.devicePeriodFrames
                  << " frames; queue+period latency estimate " << stats.latencyEstimateMilliseconds
                  << " ms\n";
    }
    CHECK_FALSE(output.open(0xffffffe0));
    CHECK(output.available());
    CHECK(output.open());
    SDL_Delay(80);
    const auto stats = output.statistics();
    CHECK(stats.callbacks > 0);
    CHECK(stats.emptyRequests > 0);
    CHECK(stats.callbackMaximumMicroseconds >= stats.callbackMeanMicroseconds);
    std::cout << "SDL demand notification callback mean/max " << stats.callbackMeanMicroseconds << "/"
              << stats.callbackMaximumMicroseconds << " us; empty demand " << stats.emptyRequests
              << " (not measured hardware underruns)\n";
    SDL_Event event{};
    event.type = SDL_EVENT_AUDIO_DEVICE_REMOVED;
    const auto removed = output.logicalDevice();
    event.adevice.which = removed;
    output.event(event);
    CHECK(output.available());
    CHECK(output.logicalDevice() != removed);
}
