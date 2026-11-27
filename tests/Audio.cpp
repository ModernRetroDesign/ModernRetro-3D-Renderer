// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/Audio.hpp>
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <doctest/doctest.h>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
using namespace mrr;
using namespace mrr::audio;
namespace {
// Observation-only contract fixture. It does not execute a CPU or implement native save states.
class ObservationFixture final : public IEmulatorBackend {
  public:
    std::array<std::byte, 8> bytes{};
    std::uint64_t frame{};
    bool readable = true;
    EmulatorResult<> initialize() override { return {}; }
    void shutdown() noexcept override {}
    EmulatorResult<> loadGame(std::string_view) override { return {}; }
    EmulatorResult<> unloadGame() override { return {}; }
    EmulatorResult<> reset() override { return {}; }
    EmulatorResult<> stepFrame(StepMode) override {
        ++frame;
        return {};
    }
    EmulatorResult<> setInput(InputState) override { return {}; }
    SystemInformation systemInformation() const noexcept override {
        return {"observation-fixture", 60, 1, Capability::memory};
    }
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override { return frame; }
    EmulatorResult<> readMemory(std::string_view region, std::uint64_t offset,
                                std::span<std::byte> out) const override {
        if (!readable || region != "fixture" || offset > bytes.size() || out.size() > bytes.size() - offset)
            return EmulatorError::invalidAddress;
        std::copy_n(bytes.begin() + offset, out.size(), out.begin());
        return {};
    }
};
std::filesystem::path asset(std::string_view name) {
    return std::filesystem::path(MRR_AUDIO_FIXTURES) / name;
}
std::shared_ptr<Clip> constant(float value = .25F, unsigned frames = 8192) {
    auto c = std::make_shared<Clip>();
    c->source = {48000, 2, frames, "test"};
    c->stereo.assign(frames * 2, value);
    return c;
}
double energy(std::span<const float> data, unsigned channel) {
    double result = 0;
    for (std::size_t i = channel; i < data.size(); i += 2)
        result += data[i] * data[i];
    return result;
}
} // namespace
TEST_CASE("actual WAV FLAC and Vorbis decoding, source seeks, metadata and bounds") {
    auto wav = decodeClip(asset("pattern.wav"));
    REQUIRE(wav->source.frames == 4800);
    CHECK(wav->source.channels == 2);
    CHECK(wav->source.rate == 48000);
    for (auto name : {"pattern.flac", "pattern.ogg"}) {
        auto decoded = decodeClip(asset(name));
        CHECK(decoded->source.frames == 4800);
        REQUIRE(decoded->stereo.size() == wav->stereo.size());
        double error = 0;
        for (std::size_t i = 0; i < wav->stereo.size(); ++i)
            error += std::pow(decoded->stereo[i] - wav->stereo[i], 2);
        CHECK(error / double(wav->stereo.size()) < (name == std::string_view("pattern.flac") ? 1e-12 : 1e-4));
        Decoder d(asset(name));
        CHECK(d.seek(100));
        std::array<float, 8> values{};
        CHECK(d.read(values) == 4);
        CHECK_FALSE(d.seek(99999));
    }
    auto mono = decodeClip(asset("mono.wav"));
    CHECK(mono->stereo.size() == 9600);
    for (std::size_t i = 0; i < mono->stereo.size(); i += 2)
        REQUIRE(mono->stereo[i] == mono->stereo[i + 1]);
    CHECK_THROWS(decodeClip(asset("missing.wav")));
    CHECK_THROWS(decodeClip(asset("pattern.wav"), 8));
    CHECK_THROWS(Decoder(asset("LICENSE.txt")));
    CHECK_THROWS(Stream(asset("pattern.wav"), Loop{100, 10, -1}));
    CHECK_THROWS(Stream(asset("pattern.wav"), Loop{0, 5000, -1}));
}
TEST_CASE("bounded streaming loops canonical frames without accumulated drift") {
    auto expected = decodeClip(asset("pattern.wav"));
    for (auto name : {"pattern.wav", "pattern.flac", "pattern.ogg"}) {
        Stream stream(asset(name), {64, 128, -1});
        CHECK(stream.buffered() <= Stream::capacity);
        double worst = 0;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        for (unsigned frame = 0; frame < 48000; ++frame) {
            float l{}, r{};
            while (!stream.pop(l, r)) {
                REQUIRE(std::chrono::steady_clock::now() < deadline);
                std::this_thread::yield();
            }
            const auto source = frame < 128 ? frame : 64 + (frame - 128) % 64;
            worst = std::max(worst, std::abs(double(l - expected->stereo[source * 2])));
        }
        CHECK(worst < (name == std::string_view("pattern.ogg") ? .03 : 1e-7));
        CHECK_FALSE(stream.failed());
        CHECK_FALSE(stream.ended());
    }
}
TEST_CASE("44.1 kHz streaming conversion retains exact rational phase over one hundred loops") {
    Decoder decoder(asset("rate44100.wav"));
    std::vector<float> raw(4410 * 2);
    REQUIRE(decoder.read(raw) == 4410);
    Stream stream(asset("rate44100.wav"), {0, 4410, -1});
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    double error{};
    for (std::uint64_t frame = 0; frame < 480000; ++frame) {
        float l{}, r{};
        while (!stream.pop(l, r)) {
            REQUIRE(std::chrono::steady_clock::now() < deadline);
            std::this_thread::yield();
        }
        const auto phase = frame * 44100, a = (phase / 48000) % 4410, b = (a + 1) % 4410;
        const auto t = float(phase % 48000) / 48000;
        const auto expected = raw[a * 2] + (raw[b * 2] - raw[a * 2]) * t;
        error = std::max(error, std::abs(double(l - expected)));
        CHECK(l == r);
    }
    CHECK(error < 1e-7);
    CHECK(stream.workingBytes() < 1024 * 1024);
}
TEST_CASE("separate intro and loop, finite repeats, source seek and streaming rate conversion") {
    auto clip = decodeClip(asset("pattern.wav"));
    Stream stream(asset("pattern.flac"), {64, 128, -1}, 0, asset("pattern.wav"));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    for (unsigned i = 0; i < 9600; ++i) {
        float l{}, r{};
        while (!stream.pop(l, r)) {
            REQUIRE(std::chrono::steady_clock::now() < deadline);
            std::this_thread::yield();
        }
        const auto frame = i < 4800 ? i : 64 + (i - 4800) % 64;
        CHECK(l == clip->stereo[frame * 2]);
        CHECK(r == clip->stereo[frame * 2 + 1]);
    }
    CHECK_THROWS(Stream(asset("pattern.wav"), {}, 0, asset("mono.wav")));
    Stream finite(asset("pattern.wav"), {64, 128, 2});
    unsigned frames{};
    float l{}, r{};
    while (!finite.ended()) {
        if (finite.pop(l, r))
            ++frames;
        else
            std::this_thread::yield();
        REQUIRE(std::chrono::steady_clock::now() < deadline);
    }
    CHECK(frames == 4928);
    Stream seek(asset("pattern.wav"), {}, 4000);
    CHECK(seek.pop(l, r));
    CHECK(l == clip->stereo[8000]);
    auto mono = decodeClip(asset("mono.wav"));
    Stream converted(asset("mono.wav"));
    frames = 0;
    while (!converted.ended()) {
        if (converted.pop(l, r)) {
            CHECK(l == doctest::Approx(mono->stereo[frames * 2]));
            CHECK(r == l);
            ++frames;
        } else
            std::this_thread::yield();
        REQUIRE(std::chrono::steady_clock::now() < deadline);
    }
    CHECK(frames == 4800);
}
TEST_CASE("original identity, full mute, selective capability and explicit overlay") {
    Engine engine;
    std::array<float, 1600> original{}, out{};
    for (std::size_t i = 0; i < original.size(); ++i)
        original[i] = float(i % 201) / 200.F - .5F;
    original[0] = 1.25F;
    original[1] = -1.25F;
    original[2] = -0.F;
    original[3] = 0.F;
    engine.render({original}, out);
    CHECK(out == original);
    CHECK(std::equal(std::as_bytes(std::span(out)).begin(), std::as_bytes(std::span(out)).end(),
                     std::as_bytes(std::span(original)).begin()));
    engine.mode(Mode::selective);
    CHECK(engine.mode() == Mode::original);
    engine.render({original}, out);
    CHECK(out == original);
    engine.mode(Mode::fullReplacement);
    engine.render({original}, out);
    CHECK(energy(out, 0) == 0);
    CHECK(engine.diagnostics().status.find("ALL") != std::string::npos);
    engine.mode(Mode::selective, true);
    engine.render({original}, out);
    CHECK(out == original); // advertisement alone cannot authorize erasure
    std::array<float, 1600> music{}, effects{};
    music.fill(.2F);
    effects.fill(.1F);
    engine.render({original, music, effects, true}, out);
    CHECK(out[0] == .1F); // unrelated separated SFX preserved
    engine.mode(Mode::overlay);
    REQUIRE(engine.effect("test", constant(.2F)));
    original.fill(.1F);
    engine.render({original}, out);
    CHECK(out[100] == doctest::Approx(.3));
    engine.gain(Bus::effects, 0);
    for (int i = 0; i < 10; ++i)
        engine.render({original}, out);
    CHECK(out[200] == doctest::Approx(.1).epsilon(.001));
}
TEST_CASE("voice bounds, priority, clipping, event epochs and stale sound clearing") {
    Engine engine;
    engine.mode(Mode::fullReplacement);
    auto clip = constant(.5F);
    VoiceSettings settings;
    settings.maxInstances = 32;
    for (unsigned i = 0; i < 32; ++i)
        CHECK(engine.effect("effect", clip, settings, i + 1));
    CHECK_FALSE(engine.effect("overflow", clip, settings, 100));
    CHECK_FALSE(engine.effect("duplicate", clip, settings, 1));
    std::array<float, 1600> out{};
    engine.render({}, out);
    CHECK(out[0] == 1);
    CHECK(engine.diagnostics().voices == 32);
    CHECK(engine.diagnostics().duplicateEvents == 1);
    engine.discontinuity(Discontinuity::reset);
    CHECK(engine.event(1, 0));
    CHECK(engine.diagnostics().generation == 1);
    engine.render({}, out);
    CHECK(energy(out, 0) == 0);
    for (auto why : {Discontinuity::rewind, Discontinuity::restore, Discontinuity::unload,
                     Discontinuity::profileChange}) {
        engine.effect("new", clip);
        engine.discontinuity(why);
        engine.render({}, out);
        CHECK(energy(out, 0) == 0);
    }
}
TEST_CASE("pause and fast forward freeze replacement timeline, fades and interrupted crossfades") {
    Engine engine;
    engine.mode(Mode::fullReplacement);
    CHECK(engine.music("title", std::make_shared<Stream>(asset("pattern.wav"), Loop{0, 4800, -1}), .01));
    std::array<float, 1600> out{};
    engine.render({}, out);
    CHECK(energy(out, 0) > 0);
    const auto position = engine.diagnostics().samples;
    engine.pause(true);
    engine.render({}, out);
    CHECK(energy(out, 0) == 0);
    CHECK(engine.diagnostics().samples == position);
    engine.pause(false);
    engine.fastForward(true);
    engine.render({}, out);
    CHECK(energy(out, 0) == 0);
    CHECK(engine.diagnostics().samples == position);
    engine.fastForward(false);
    CHECK(engine.music("boss", std::make_shared<Stream>(asset("pattern.flac"), Loop{64, 128, -1}), .01));
    engine.render({}, out);
    CHECK(energy(out, 0) > 0);
    for (unsigned i = 0; i < 8; ++i) {
        CHECK(engine.music("change" + std::to_string(i),
                           std::make_shared<Stream>(asset("pattern.wav"), Loop{64, 128, -1}), .02));
        engine.render({}, out);
        CHECK(engine.diagnostics().streams <= 2);
    }
    engine.stopMusic(.001);
    engine.render({}, out);
    engine.render({}, out);
    CHECK(energy(out, 0) == 0);
}
TEST_CASE("explicit UI preview continues during pause without advancing game audio or retaining fast-forward "
          "effects") {
    Engine engine;
    engine.mode(Mode::overlay);
    engine.pause(true);
    auto clip = constant();
    VoiceSettings settings;
    settings.bus = Bus::ui;
    CHECK(engine.effect("explicit-preview", clip, settings));
    std::array<float, 1600> out{};
    engine.render({}, out);
    CHECK(energy(out, 0) > 0);
    CHECK(engine.diagnostics().samples == 0);
    engine.fastForward(true);
    CHECK_FALSE(engine.effect("stale", clip));
    engine.render({}, out);
    CHECK(energy(out, 0) == 0);
    engine.fastForward(false);
    engine.pause(false);
    engine.render({}, out);
    CHECK(energy(out, 0) == 0);
}
TEST_CASE("spatial direction distance moving source listener rotation and unknown fallback") {
    auto test = [](Spatial spatial, Listener listener) {
        Engine engine;
        engine.mode(Mode::fullReplacement);
        engine.listener(listener);
        VoiceSettings settings;
        settings.spatial = spatial;
        CHECK(engine.effect("source", constant(), settings));
        std::array<float, 1600> out{};
        engine.render({}, out);
        return std::pair{energy(out, 0), energy(out, 1)};
    };
    Spatial right{true, Vec3{1, 0, 0}, 1, 50, 1};
    auto a = test(right, {});
    CHECK(a.first == 0);
    CHECK(a.second > 0);
    auto b = test(right, {{}, {0, 0, 1}, {0, 1, 0}});
    CHECK(b.first > 0);
    CHECK(b.second == 0);
    right.position = Vec3{10, 0, 0};
    auto farther = test(right, {});
    CHECK(farther.second < a.second * .02);
    right.position.reset();
    auto unknown = test(right, {});
    CHECK(unknown.first == unknown.second);
    CHECK(unknown.first > 0);
    right.position = Vec3{100, 0, 0};
    auto outside = test(right, {});
    CHECK(outside.first + outside.second == 0);
    Engine moving;
    moving.mode(Mode::fullReplacement);
    VoiceSettings settings;
    settings.spatial = {true, Vec3{1, 0, 0}};
    settings.loop = true;
    CHECK(moving.effect("moving", constant(), settings));
    std::array<float, 1600> out{};
    moving.render({}, out);
    CHECK(energy(out, 0) == 0);
    moving.sourcePosition("moving", Vec3{-1, 0, 0});
    moving.render({}, out);
    CHECK(energy(out, 1) == 0);
    CHECK(energy(out, 0) > 0);
    moving.sourcePosition("moving", {});
    moving.render({}, out);
    CHECK(energy(out, 0) == energy(out, 1));
    moving.stopEffect("moving");
    moving.render({}, out);
    CHECK(energy(out, 0) == 0);
}
TEST_CASE("screen and camera coordinates preserve their declared presentation space") {
    Engine screen;
    screen.mode(Mode::fullReplacement);
    VoiceSettings settings;
    settings.spatial = {true, Vec3{.75F, 0, 0}, 1, 50, 1, Space::screen};
    CHECK(screen.effect("screen", constant(), settings));
    std::array<float, 1600> a{}, b{};
    screen.render({}, a);
    CHECK(energy(a, 1) > energy(a, 0) * 6);
    screen.listener({{100, 20, 40}, {0, 0, 1}, {0, 1, 0}});
    screen.render({}, b);
    CHECK(a == b);
    Engine camera;
    camera.mode(Mode::fullReplacement);
    settings.spatial = {true, Vec3{1, 0, -1}, 1, 50, 1, Space::camera};
    CHECK(camera.effect("camera", constant(), settings));
    camera.render({}, a);
    camera.listener({{10, 20, 30}, {0, 0, 1}, {0, 1, 0}});
    camera.render({}, b);
    CHECK(a == b);
    CHECK(energy(a, 1) > energy(a, 0));
    CHECK_THROWS(camera.listener({{}, {0, 0, 0}, {0, 1, 0}}));
    Engine music;
    music.mode(Mode::fullReplacement);
    CHECK(music.music("spatial-override", std::make_shared<Stream>(asset("mono.wav")), 0, Curve::linear, 1,
                      Bus::music, {true, Vec3{1, 0, 0}}));
    music.render({}, a);
    CHECK(energy(a, 0) == 0);
    CHECK(energy(a, 1) > 0);
}
TEST_CASE("environment filtering and mixer timing use M19 statistics") {
    Engine engine;
    engine.mode(Mode::fullReplacement);
    engine.environment(.1F, .3F);
    VoiceSettings settings;
    settings.maxInstances = 32;
    auto clip = constant();
    for (unsigned i = 0; i < 16; ++i)
        CHECK(engine.effect("voice", clip, settings));
    std::array<float, 1600> out{};
    PerformanceHistory history;
    for (unsigned i = 0; i < 300; ++i) {
        engine.render({}, out);
        history.add("audio.mixer", engine.diagnostics().mixMilliseconds);
    }
    auto timing = history.statistics("audio.mixer");
    CHECK(timing.count == 300);
    CHECK(std::isfinite(timing.maximum));
    CHECK(engine.diagnostics().residentBytes <= 16 * 1024 * 1024);
    std::cout << "Audio mixer 800 stereo frames, up to 16 resident voices: mean=" << timing.mean
              << " p95=" << timing.p95 << " max=" << timing.maximum << " ms\n";
}
TEST_CASE("ambience layers crossfade and interruptions retain at most two ambient voices") {
    Engine engine;
    engine.mode(Mode::fullReplacement);
    std::array<float, 1600> out{};
    CHECK(engine.ambience("forest", constant(.1F), 0));
    engine.render({}, out);
    CHECK(out[0] == .1F);
    CHECK(engine.ambience("rain", constant(-.1F), .01));
    engine.render({}, out);
    engine.render({}, out);
    CHECK(out.back() == doctest::Approx(-.1));
    for (unsigned i = 0; i < 8; ++i) {
        CHECK(engine.ambience("context" + std::to_string(i), constant(.1F), .5));
        engine.render({}, out);
        CHECK(engine.diagnostics().voices <= 2);
    }
    CHECK(engine.diagnostics().ambienceStarts == 10);
}
TEST_CASE("environment ambience crossfades only its group and preserves native PCM and other ambience") {
    Engine engine;engine.mode(Mode::overlay);
    std::array<float,1600> native,out;native.fill(.2F);const auto original=native;
    REQUIRE(engine.ambience("game-ambience",constant(.1F),0));
    REQUIRE(engine.ambience("mrr-environment-rain",constant(.05F),0,{},"mrr-environment-"));
    engine.render({native},out);CHECK(out.back()==doctest::Approx(.35F));CHECK(native==original);
    REQUIRE(engine.ambience("next-game-ambience",constant(.12F),0));
    engine.render({native},out);CHECK(out.back()==doctest::Approx(.37F));
    engine.fadeEffects("mrr-environment-",0);engine.render({native},out);CHECK(out.back()==doctest::Approx(.32F));
    for(unsigned i=0;i<10;++i){REQUIRE(engine.ambience("mrr-environment-"+std::to_string(i),constant(.05F),.1,{},"mrr-environment-",.5F));engine.render({native},out);CHECK(engine.diagnostics().voices<=3);}
    CHECK_FALSE(engine.ambience("wrong-key",constant(),.1,{},"mrr-environment-"));
    CHECK_THROWS(engine.fadeEffects("",.1));CHECK_THROWS(engine.fadeEffects("mrr-environment-",-1));
    engine.environment(.2F,.3F);CHECK(engine.lowpass()==.2F);CHECK(engine.reverb()==.3F);
}
TEST_CASE("read-only signal candidates never emit semantic IDs or change samples") {
    CandidateAnalysis analysis;
    std::array<float, 1600> input{};
    input.fill(.25F);
    const auto before = input;
    auto first = analysis.observe(input, 2);
    CHECK_FALSE(first.referenceAvailable);
    CHECK(first.rms == .25F);
    analysis.reference(input, 2);
    const auto reference = analysis.observe(input, 2);
    CHECK(reference.authorizedReference);
    CHECK(reference.referenceCorrelation == 1);
    CHECK(std::isfinite(reference.spectralCentroidHz));
    auto same = analysis.observe(input, 2);
    CHECK(same.correlation == 1);
    CHECK_FALSE(same.energyChange);
    input.fill(-.25F);
    auto inverse = analysis.observe(input, 2);
    CHECK(inverse.correlation == -1);
    input.fill(0);
    auto silence = analysis.observe(input, 2);
    CHECK(silence.energyChange);
    CHECK(std::isfinite(silence.correlation));
    CHECK(before[0] == .25F);
    CHECK(input[0] == 0);
    for (unsigned i = 0; i < input.size() / 2; ++i)
        input[i * 2] = input[i * 2 + 1] = std::sin(float(i) * 2 * 3.14159265359F * 1000 / 48000);
    const auto spectrum = analysis.observe(input, 2);
    CHECK(spectrum.spectralCentroidHz > 900);
    CHECK(spectrum.spectralCentroidHz < 1100);
}
TEST_CASE("verified observation contract drives intro stop outro effects and restore notifications without "
          "native state claims") {
    auto profile = std::make_shared<Profile>();
    profile->binding = {"fixture", "observation", std::string(40, 'a'), std::string(64, 'b')};
    profile->mode = Mode::fullReplacement;
    Asset track;
    track.path = asset("pattern.wav");
    track.streaming = true;
    track.metadata = Decoder(track.path).metadata();
    profile->assets["track"] = track;
    profile->assets["intro"] = track;
    profile->assets["outro"] = track;
    Asset effect;
    effect.clip = constant(.2F);
    profile->assets["effect"] = effect;
    profile->musicSource = {"fixture", "Controlled fixture music ID evidence", 0, 1, true};
    MusicMapping music;
    music.asset = "track";
    music.intro = "intro";
    music.outro = "outro";
    music.loop = {64, 128, -1};
    music.fade = .001;
    profile->music[1] = music;
    MusicMapping stop;
    stop.stop = true;
    stop.fade = .001;
    profile->music[0] = stop;
    EffectMapping mapping;
    mapping.id = "attack";
    mapping.asset = "effect";
    mapping.source = {"fixture", "Controlled fixture accepted-attack counter", 1, 1, true};
    mapping.voice.maxInstances = 2;
    mapping.cooldownFrames = 2;
    mapping.variants = {"effect"};
    profile->effects.push_back(mapping);
    profile->frameDecoder = "controlled-decoder";
    FrameEventMapping frameEvent;
    frameEvent.type = "melee";
    frameEvent.asset = "effect";
    frameEvent.evidence = "Controlled fixture event ID and position";
    frameEvent.verified = frameEvent.useEventPosition = true;
    frameEvent.voice.spatial.enabled = true;
    profile->frameEvents.push_back(frameEvent);
    Engine engine;
    Remaster remaster(engine);
    remaster.activate(profile, profile->binding);
    ObservationFixture fixture;
    fixture.bytes[0] = std::byte{1};
    fixture.frame = 1;
    remaster.observe(fixture, 1);
    auto ready = [&](std::string_view id) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (engine.diagnostics().track != id && std::chrono::steady_clock::now() < deadline) {
            remaster.poll();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(engine.diagnostics().track == id);
    };
    ready("1");
    CHECK(engine.mode() == Mode::fullReplacement);
    const auto musicStarts = engine.diagnostics().musicStarts;
    remaster.observe(fixture, 1);
    remaster.observe(fixture, 2);
    CHECK(engine.diagnostics().musicStarts == musicStarts);
    std::array<float, 1600> mixed{};
    engine.render({}, mixed);
    CHECK(energy(mixed, 0) > 0);
    fixture.bytes[1] = std::byte{1};
    remaster.observe(fixture, 3);
    CHECK(engine.diagnostics().effectStarts == 1);
    remaster.observe(fixture, 3);
    CHECK(engine.diagnostics().effectStarts == 1);
    fixture.bytes[1] = std::byte{2};
    remaster.observe(fixture, 4);
    CHECK(engine.diagnostics().effectStarts == 1);
    fixture.bytes[1] = std::byte{3};
    remaster.observe(fixture, 5);
    CHECK(engine.diagnostics().effectStarts == 2);
    fixture.bytes[0] = std::byte{0};
    remaster.observe(fixture, 6);
    ready("0");
    CHECK(engine.diagnostics().musicStarts == musicStarts + 1);
    for (unsigned i = 0; i < 20; ++i)
        engine.render({}, mixed);
    CHECK_FALSE(engine.diagnostics().musicPlaying);
    const auto effects = engine.diagnostics().effectStarts, generation = engine.diagnostics().generation;
    fixture.bytes[0] = std::byte{1};
    fixture.bytes[1] = std::byte{255};
    remaster.discontinuity(Discontinuity::restore, 2);
    remaster.observe(fixture, 2);
    ready("1");
    CHECK(engine.diagnostics().generation == generation + 1);
    CHECK(engine.diagnostics().effectStarts == effects);
    fixture.bytes[1] = std::byte{0};
    remaster.observe(fixture, 3);
    CHECK(engine.diagnostics().effectStarts == effects + 1);
    FrameState frame;
    frame.sourceFrame = 3;
    frame.events.push_back({GameplayEventType::melee, 1, 5, {}, Vec3{1, 0, -1}});
    remaster.observeFrame(frame, "controlled-decoder");
    CHECK(engine.diagnostics().effectStarts == effects + 1);
    frame.events[0].id = 6;
    remaster.observeFrame(frame, "controlled-decoder");
    CHECK(engine.diagnostics().effectStarts == effects + 2);
    remaster.observeFrame(frame, "controlled-decoder");
    CHECK(engine.diagnostics().effectStarts == effects + 2);
    frame.events[0].id = 7;
    remaster.observeFrame(frame, "unknown-decoder");
    CHECK(engine.diagnostics().effectStarts == effects + 2);
    fixture.readable = false;
    remaster.observe(fixture, 4);
    CHECK(engine.mode() == Mode::original);
    auto candidate = std::make_shared<Profile>(*profile);
    candidate->musicSource.verified = false;
    remaster.activate(candidate, candidate->binding);
    fixture.readable = true;
    remaster.observe(fixture, 5);
    CHECK(engine.mode() == Mode::original);
    CHECK(remaster.diagnostic().find("candidate-only") != std::string::npos);
    auto following = std::make_shared<Profile>(*profile);
    following->playerListener = true;
    following->authoredListener.position = {0, 2, 4};
    following->frameDecoder = "controlled-decoder";
    remaster.activate(following, following->binding);
    remaster.observe(fixture, 3);
    FrameState playerFrame;
    playerFrame.sourceFrame = 3;
    ObjectState player;
    player.id = 7;
    player.type = ObjectType::player;
    player.transform.position = {10, 0, 0};
    player.transform.rotation.y = 1.57079632679F;
    playerFrame.objects.push_back(player);
    playerFrame.player = PlayerState{7, true, 0};
    remaster.observeFrame(playerFrame, "controlled-decoder");
    CHECK(engine.listener().position == player.transform.position);
    CHECK(engine.listener().forward.x == doctest::Approx(1));
    playerFrame.player.reset();
    remaster.observeFrame(playerFrame, "controlled-decoder");
    CHECK(engine.listener().position == following->authoredListener.position);
    CHECK(remaster.listenerDiagnostic().find("unavailable") != std::string::npos);
    auto big = std::make_shared<Profile>(*profile);
    big->musicSource.offset = 2;
    big->musicSource.width = 2;
    big->musicSource.bigEndian = true;
    fixture.bytes[2] = std::byte{0};
    fixture.bytes[3] = std::byte{1};
    remaster.activate(big, big->binding);
    remaster.observe(fixture, 1);
    ready("1");
    CHECK(engine.mode() == Mode::fullReplacement);
    // A failed obsolete preparation must not poison the newly activated profile.
    auto missing = std::make_shared<Profile>(*big);
    missing->assets["track"].path = asset("missing-obsolete.wav");
    remaster.activate(missing, missing->binding);
    remaster.observe(fixture, 1);
    remaster.activate(big, big->binding);
    remaster.observe(fixture, 1);
    ready("1");
    CHECK(engine.mode() == Mode::fullReplacement);
    // UINT32_MAX remains a valid source ID; explicit previews never borrow it.
    auto maximum = std::make_shared<Profile>(*profile);
    maximum->musicSource.width = 4;
    maximum->music[0xffffffffU] = music;
    fixture.bytes.fill(std::byte{255});
    remaster.activate(maximum, maximum->binding);
    remaster.observe(fixture, 1);
    ready("4294967295");
    engine.pause(true);
    engine.render({}, mixed);
    const auto musicPosition = engine.diagnostics().musicSeconds;
    const auto starts = engine.diagnostics().musicStarts;
    remaster.preview("track", true);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (engine.diagnostics().streams < 2 && std::chrono::steady_clock::now() < deadline) {
        remaster.poll();
        engine.render({}, mixed);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(engine.diagnostics().streams == 2);
    CHECK(engine.diagnostics().track == "4294967295");
    CHECK(engine.diagnostics().musicStarts == starts);
    CHECK(engine.diagnostics().musicSeconds == musicPosition);
    remaster.observe(fixture, 2);
    CHECK(engine.diagnostics().track == "4294967295");
    remaster.mode(Mode::original);
    engine.render({}, mixed);
    CHECK(engine.diagnostics().streams == 1);
}
TEST_CASE("strict versioned audio profiles, bound resources and failed activation rollback") {
    using Json = nlohmann::json;
    Json j = {{"type", "audio"},
              {"version", 1},
              {"id", "test-audio"},
              {"name", "Original audio tests"},
              {"binding",
               {{"system", "nes-ntsc"},
                {"backend", "ares"},
                {"revision", std::string(40, 'a')},
                {"sha256", std::string(64, 'b')}}},
              {"mode", "full-replacement"},
              {"assets",
               {{"music",
                 {{"path", "pattern.wav"},
                  {"license", "MIT"},
                  {"author", "Project contributors"},
                  {"stream", true}}}}},
              {"musicSource",
               {{"region", "ram"},
                {"offset", 0},
                {"width", 1},
                {"verified", true},
                {"evidence", "Original source-owned music ID at RAM byte zero"}}},
              {"music",
               {{"1",
                 {{"asset", "music"},
                  {"loop", {{"begin", 0}, {"end", 4800}, {"unit", "samples"}, {"repeats", -1}}},
                  {"fade", .01}}}}},
              {"effects", Json::array()}};
    CHECK_NOTHROW(validateProfileDocument(j.dump()));
    auto bad = j;
    bad["version"] = 2;
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["mode"] = "mute-channels";
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["music"]["1"]["loop"]["end"] = -1;
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["listener"] = "player";
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad["frameDecoder"] = "controlled-decoder";
    bad["listenerEvidence"] = "Controlled source-owned player binding";
    bad["authoredListener"] = {{"position", {0, 1, 2}}, {"forward", {0, 0, -1}}, {"up", {0, 1, 0}}};
    CHECK_NOTHROW(validateProfileDocument(bad.dump()));
    bad["authoredListener"]["forward"] = {0, 0, 0};
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["assets"]["music"]["path"] = "../escape.wav";
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["mystery"] = true;
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    const auto parent = std::filesystem::weakly_canonical(std::filesystem::temp_directory_path());
    const auto dir =
        parent / ("mrr-audio-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directory(dir));
    struct Owned {
        std::filesystem::path dir, parent;
        ~Owned() {
            if (dir.parent_path() == parent && dir.filename().string().starts_with("mrr-audio-"))
                std::filesystem::remove_all(dir);
        }
    } owned{dir, parent};
    std::filesystem::copy_file(asset("pattern.wav"), dir / "pattern.wav");
    auto write = [&](const Json &value) { std::ofstream(dir / "profile.json") << value.dump(); };
    write(j);
    auto profile = loadProfile(dir, dir / "profile.json");
    CHECK(profile->music.at(1).loop.end == 4800);
    CHECK(profile->assets.at("music").metadata.frames == 4800);
    Engine engine;
    Remaster remaster(engine);
    remaster.activate(profile, profile->binding);
    auto mismatch = profile->binding;
    mismatch.sha256[0] = 'c';
    CHECK_THROWS(remaster.activate(profile, mismatch));
    CHECK(remaster.profile() == profile.get());
    CHECK_THROWS(loadProfile(dir, dir / "profile.json", mismatch));
    bad = j;
    bad["music"]["1"]["loop"]["end"] = 5000;
    write(bad);
    CHECK_THROWS(loadProfile(dir, dir / "profile.json"));
    CHECK(remaster.profile() == profile.get());
    const auto saved = saveProfileCopy(dir, j.dump(), "private-copy");
    CHECK(saved.parent_path().filename() == "audio");
    CHECK_NOTHROW(loadProfile(dir, saved));
    CHECK_THROWS(saveProfileCopy(dir, j.dump(), "private-copy"));
    std::ofstream(dir / "corrupt.wav") << "not audio";
    bad = j;
    bad["assets"]["music"]["path"] = "corrupt.wav";
    write(bad);
    CHECK_THROWS(loadProfile(dir, dir / "profile.json"));
    for (auto name : {"invalid.wav", "invalid.flac", "invalid.ogg", "unsupported.bin"}) {
        std::ofstream(dir / name) << "not an audio stream";
        CHECK_THROWS(Decoder(dir / name));
    }
    auto resource = j;
    resource["musicSource"]["region"] = "fixture";
    write(resource);
    auto prepared = loadProfile(dir, dir / "profile.json");
    remaster.activate(prepared, prepared->binding);
    std::filesystem::last_write_time(
        dir / "pattern.wav", std::filesystem::last_write_time(dir / "pattern.wav") + std::chrono::seconds(1));
    ObservationFixture fixture;
    fixture.bytes[0] = std::byte{1};
    remaster.observe(fixture, 1);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (remaster.diagnostic().find("reload") == std::string::npos &&
           std::chrono::steady_clock::now() < deadline) {
        remaster.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(engine.mode() == Mode::original);
    CHECK(remaster.diagnostic().find("reload") != std::string::npos);
}
