// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "AresAdapter.hpp"
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <chrono>
#include <doctest/doctest.h>
#include <iostream>
#include <set>
#include <thread>
using namespace mrr;
using namespace mrr::audio;
namespace {
bool ok(const EmulatorResult<> &v) { return std::holds_alternative<std::monostate>(v); }
unsigned byte(const std::array<std::byte, 64> &p, unsigned at) { return std::to_integer<unsigned>(p[at]); }
} // namespace
TEST_CASE("real pinned NES AU21 music and accepted event counters preserve native authority") {
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem("nes-ntsc"));
    REQUIRE(ok(core.loadRom(MRR_AUDIO_ROM)));
    const Binding binding{"nes-ntsc", "ares", "0aafd85789215e84e1e43415c07d4c88461b7899",
                          core.cartridge()->sha256};
    auto profile = loadProfile(MRR_PROFILE_ROOT,
                               std::filesystem::path(MRR_PROFILE_ROOT) / "audio/signal-audio.json", binding);
    Engine engine;
    Remaster remaster(engine);
    remaster.activate(profile, binding);
    std::array<std::byte, 64> packet{};
    std::set<unsigned> tracks;
    std::array<unsigned, 5> maximumCounters{};
    std::uint64_t nativeNonzero{}, replacementNonzero{}, authority{};
    PerformanceHistory timings;
    unsigned previousMusic{};
    double maximumTransitionMs{};
    for (unsigned i = 0; i < 1200; ++i) {
        InputState input;
        input.start = i == 100 || i == 300 || i == 400 || i == 410;
        input.down = i == 304;
        input.primary = i == 130 || i == 170 || i == 308;
        input.secondary = i == 180 || i == 220;
        if (i >= 500 && byte(packet, 23) > 0) {
            const int x = int(byte(packet, 8)), boss = int(byte(packet, 22));
            input.right = x < boss - 8;
            input.left = x > boss + 8;
            input.secondary = i % 30 == 0 && std::abs(x - boss) < 24;
        }
        REQUIRE(ok(core.setInput(input)));
        REQUIRE(ok(core.stepFrame()));
        REQUIRE(ok(core.readMemory("cpu-ram", 1024, packet)));
        std::array<std::byte, 2048> before{}, after{};
        REQUIRE(ok(core.readMemory("cpu-ram", 0, before)));
        const auto frame = core.frameNumber();
        const auto videoResult = core.videoFrame();
        REQUIRE(std::holds_alternative<VideoFrame>(videoResult));
        const auto video = std::get<VideoFrame>(videoResult);
        const std::vector<std::byte> pixels(video.rgba8.begin(), video.rgba8.end());
        const auto audioResult = core.audioSamples();
        REQUIRE(std::holds_alternative<AudioSamples>(audioResult));
        const auto native = std::get<AudioSamples>(audioResult);
        const std::vector<float> original(native.interleaved.begin(), native.interleaved.end());
        std::vector<float> mixed(original.size());
        if (i == 200 || i == 1000)
            remaster.mode(Mode::fullReplacement);
        if (i == 800)
            remaster.mode(Mode::overlay);
        if (i == 900)
            remaster.mode(Mode::selective);
        remaster.observe(core, i + 1);
        const auto music = byte(packet, 31);
        if (music >= 1 && music <= 4) {
            tracks.insert(music);
            if (music != previousMusic) {
                const auto start = std::chrono::steady_clock::now(),
                           deadline = start + std::chrono::seconds(2);
                while (engine.diagnostics().track != std::to_string(music) &&
                       std::chrono::steady_clock::now() < deadline) {
                    remaster.poll();
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                REQUIRE(engine.diagnostics().track == std::to_string(music));
                maximumTransitionMs = std::max(
                    maximumTransitionMs,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                        .count());
                previousMusic = music;
            }
        }
        engine.render({original}, mixed);
        timings.add("audio.native.mix", engine.diagnostics().mixMilliseconds);
        if (i < 200 || i >= 900 && i < 1000)
            CHECK(mixed == original);
        for (float sample : original)
            if (std::abs(sample) > .0001F) {
                ++nativeNonzero;
                break;
            }
        for (float sample : mixed)
            if (std::abs(sample) > .0001F) {
                ++replacementNonzero;
                break;
            }
        constexpr std::array offsets{32U, 33U, 28U, 35U, 34U};
        if (byte(packet, 0) == 'A' && byte(packet, 1) == 'U')
            for (unsigned c = 0; c < offsets.size(); ++c)
                maximumCounters[c] = std::max(maximumCounters[c], byte(packet, offsets[c]));
        if (i == 400 || i == 800 || i == 1199)
            std::cout << "AU21 checkpoint " << i << " player=" << byte(packet, 8) << "," << byte(packet, 9)
                      << " boss=" << byte(packet, 22) << " hp=" << byte(packet, 23)
                      << " ammo=" << byte(packet, 14) << " music=" << music << '\n';
        // Re-reading the same committed frame must not retrigger effects or music.
        const auto duplicates = engine.diagnostics().duplicateEvents;
        remaster.observe(core, i + 1);
        CHECK(engine.diagnostics().duplicateEvents == duplicates);
        REQUIRE(ok(core.readMemory("cpu-ram", 0, after)));
        CHECK(before == after);
        CHECK(core.frameNumber() == frame);
        const auto finalVideo = std::get<VideoFrame>(core.videoFrame());
        CHECK(std::equal(pixels.begin(), pixels.end(), finalVideo.rgba8.begin(), finalVideo.rgba8.end()));
        const auto finalAudio = std::get<AudioSamples>(core.audioSamples());
        CHECK(std::equal(original.begin(), original.end(), finalAudio.interleaved.begin(),
                         finalAudio.interleaved.end()));
        ++authority;
        if (i == 700) {
            REQUIRE(ok(core.pause()));
            engine.pause(true);
            engine.render({original}, mixed);
            CHECK(std::ranges::all_of(mixed, [](float v) { return v == 0; }));
            CHECK(core.frameNumber() == frame);
            engine.pause(false);
            REQUIRE(ok(core.resume()));
        }
    }
    CHECK(tracks == std::set<unsigned>{1, 2, 3, 4});
    for (auto count : maximumCounters)
        CHECK(count > 0);
    CHECK(nativeNonzero > 1000);
    CHECK(replacementNonzero > 1000);
    CHECK(authority == 1200);
    CHECK(engine.diagnostics().effectStarts == 14);
    CHECK(engine.diagnostics().musicStarts >= 4);
    const auto generation = engine.diagnostics().generation;
    REQUIRE(ok(core.reset()));
    remaster.discontinuity(Discontinuity::reset);
    CHECK(engine.diagnostics().generation == generation + 1);
    CHECK(engine.diagnostics().track.empty());
    std::array<float, 1600> silence{};
    engine.render({}, silence);
    CHECK(std::ranges::all_of(silence, [](float v) { return v == 0; }));
    remaster.deactivate();
    CHECK(engine.mode() == Mode::original);
    const auto stats = timings.statistics("audio.native.mix");
    std::cout << "AU21 frames=" << authority << " original audible=" << nativeNonzero
              << " output nonzero=" << replacementNonzero << " observed tracks=" << tracks.size()
              << " attack/jump/damage/pickup/menu=";
    for (auto c : maximumCounters)
        std::cout << c << '/';
    std::cout << " mixer mean/p95/max=" << stats.mean << '/' << stats.p95 << '/' << stats.maximum
              << " ms; maximum async transition-ready=" << maximumTransitionMs << " ms\n";
}
#ifdef MRR_N64_ROM
TEST_CASE("unchanged explorable native N64 scene supplies positional listener and verified action events") {
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem("n64"));
    REQUIRE(ok(core.loadRom(MRR_N64_ROM)));
    N64DemoDecoder decoder(core, {std::string(n64DecoderId), "rdram", 4096, 1024, 1});
    const Binding binding{"n64", "ares", "0aafd85789215e84e1e43415c07d4c88461b7899",
                          core.cartridge()->sha256};
    auto profile = loadProfile(MRR_PROFILE_ROOT,
                               std::filesystem::path(MRR_PROFILE_ROOT) / "audio/n64-spatial.json", binding);
    Engine engine;
    Remaster remaster(engine);
    remaster.activate(profile, binding);
    remaster.mode(Mode::overlay);
    unsigned decoded{}, events{}, behind{};
    double minimumDistance = 1e9, maximumDistance{}, minimumPan = 1, maximumPan = -1;
    std::optional<Vec3> firstPlayer, lastPlayer;
    std::optional<FrameState> prior;
    for (unsigned i = 0; i < 480; ++i) {
        InputState input;
        if (prior && i < 180) {
            const auto p = prior->objects[5].transform.position, e = prior->objects[6].transform.position;
            if (prior->objects[6].visible) {
                input.left = p.x > e.x + .5F;
                input.right = p.x < e.x - .5F;
                input.up = p.z > e.z + .5F;
                input.down = p.z < e.z - .5F;
                input.triggerZ = i % 12 < 6;
            }
        }
        input.up = input.up || (i >= 180 && i < 240);
        input.cameraRight = i >= 240 && i < 450;
        input.cameraUp = (i >= 240 && i < 244) || (i >= 252 && i < 256);
        REQUIRE(ok(core.setInput(input)));
        REQUIRE(ok(core.stepFrame()));
        auto state = decoder.decode();
        if (!state)
            continue;
        prior = state;
        REQUIRE(state->camera);
        ++decoded;
        events += unsigned(state->events.size());
        const auto number = core.frameNumber();
        std::array<std::byte, 1024> before{}, after{};
        REQUIRE(ok(core.readMemory("rdram", 4096, before)));
        const auto v = std::get<VideoFrame>(core.videoFrame());
        std::vector<std::byte> pixels(v.rgba8.begin(), v.rgba8.end());
        const auto a = std::get<AudioSamples>(core.audioSamples());
        std::vector<float> pcm(a.interleaved.begin(), a.interleaved.end());
        remaster.observe(core, std::get<std::uint64_t>(number), state->camera);
        remaster.observeFrame(*state, n64DecoderId);
        std::array<float, 1600> mixed{};
        engine.render({}, mixed);
        const auto listener = *state->camera;
        const auto delta = *profile->ambienceSpatial.position - listener.eye;
        const auto distance = std::sqrt(dot(delta, delta));
        minimumDistance = std::min(minimumDistance, double(distance));
        maximumDistance = std::max(maximumDistance, double(distance));
        const auto forward = listener.target - listener.eye;
        if (dot(delta, forward) < 0)
            ++behind;
        double left{}, right{};
        for (std::size_t j = 0; j < mixed.size(); j += 2) {
            left += mixed[j] * mixed[j];
            right += mixed[j + 1] * mixed[j + 1];
        }
        if (left + right > 1e-10) {
            const auto pan = (right - left) / (right + left);
            minimumPan = std::min(minimumPan, pan);
            maximumPan = std::max(maximumPan, pan);
        }
        const auto player = std::find_if(state->objects.begin(), state->objects.end(),
                                         [](const auto &o) { return o.type == ObjectType::player; });
        if (player != state->objects.end()) {
            if (!firstPlayer)
                firstPlayer = player->transform.position;
            lastPlayer = player->transform.position;
        }
        REQUIRE(ok(core.readMemory("rdram", 4096, after)));
        CHECK(before == after);
        CHECK(core.frameNumber() == number);
        const auto finalVideo = std::get<VideoFrame>(core.videoFrame());
        CHECK(std::equal(pixels.begin(), pixels.end(), finalVideo.rgba8.begin(), finalVideo.rgba8.end()));
        const auto finalAudio = std::get<AudioSamples>(core.audioSamples());
        CHECK(
            std::equal(pcm.begin(), pcm.end(), finalAudio.interleaved.begin(), finalAudio.interleaved.end()));
    }
    CHECK(decoded > 300);
    CHECK(events > 0);
    CHECK(engine.diagnostics().effectStarts >= 1);
    CHECK(engine.diagnostics().lastEffect.starts_with("frame-"));
    CHECK(maximumDistance - minimumDistance > 1);
    CHECK(maximumPan - minimumPan > .1);
    CHECK(behind > 0);
    REQUIRE(firstPlayer);
    REQUIRE(lastPlayer);
    CHECK(*firstPlayer != *lastPlayer);
    engine.stopEffect("frame-melee");
    engine.stopEffect("frame-damage");
    engine.stopEffect("frame-collectiblePickedUp");
    engine.spatial(false);
    std::array<float, 1600> fallback{};
    engine.render({}, fallback);
    for (std::size_t i = 0; i < fallback.size(); i += 2)
        CHECK(fallback[i] == fallback[i + 1]);
    std::array<std::byte, 1024> listenerBefore{}, listenerAfter{};
    REQUIRE(ok(core.readMemory("rdram", 4096, listenerBefore)));
    const auto frozenFrame = core.frameNumber();
    auto playerProfile = std::make_shared<Profile>(*profile);
    playerProfile->cameraListener = false;
    playerProfile->playerListener = true;
    playerProfile->listenerEvidence = "Original N64 telemetry player and submitted geometry agree";
    remaster.activate(playerProfile, binding);
    remaster.mode(Mode::overlay);
    engine.spatial(true);
    REQUIRE(prior);
    remaster.observe(core, std::get<std::uint64_t>(frozenFrame), prior->camera);
    remaster.observeFrame(*prior, n64DecoderId);
    const auto player = std::find_if(prior->objects.begin(), prior->objects.end(),
                                     [](const auto &object) { return object.type == ObjectType::player; });
    REQUIRE(player != prior->objects.end());
    CHECK(engine.listener().position == player->transform.position);
    CHECK(remaster.listenerDiagnostic().find("player") != std::string::npos);
    engine.render({}, fallback);
    REQUIRE(ok(core.readMemory("rdram", 4096, listenerAfter)));
    CHECK(listenerBefore == listenerAfter);
    CHECK(core.frameNumber() == frozenFrame);
    std::cout << "Native N64 spatial frames=" << decoded << " source events=" << events
              << " source distance range=" << minimumDistance << ".." << maximumDistance
              << " pan range=" << minimumPan << ".." << maximumPan
              << " source behind listener frames=" << behind
              << "; native packet/video/audio/frame preserved\n";
}
#endif
