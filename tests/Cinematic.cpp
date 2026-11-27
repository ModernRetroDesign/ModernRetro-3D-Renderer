// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <ModernRetro3dRenderer/Media.hpp>
#include <cmath>
#include <doctest/doctest.h>
#include <fstream>
#include <nlohmann/json.hpp>
#include <thread>
using namespace mrr;
using namespace mrr::cinematic;
namespace {
audio::Binding binding() { return {"fixture", "observations", std::string(40, 'a'), std::string(64, 'b')}; }
std::shared_ptr<Profile> fixture() {
    auto p = std::make_shared<Profile>();
    p->binding = binding();
    p->mode = Mode::replacement;
    p->detection.position.verified = true;
    p->detection.ticksPerSecond = 60;
    Sequence q;
    q.id = "opening";
    q.sourceId = 1;
    q.verified = true;
    q.type = Type::fmv;
    q.sync = Sync::source;
    q.cues = {{0, 1, "A source-owned greeting", "Pilot", "", "en", 1, {}},
              {1, 2, "Proceed", "Guide", "", "en", 2, {"Continue", "Wait"}}};
    p->sequences.push_back(q);
    return p;
}
Observation source(std::uint64_t frame, std::uint32_t identity = 1, std::uint32_t position = 0) {
    Observation o;
    o.frame = frame;
    o.identity = identity;
    o.position = position;
    o.verified = o.available = true;
    o.skipVerified = o.positionVerified = o.dialogueVerified = o.sceneVerified = true;
    o.active = identity != 0;
    o.evidence = "Controlled original source contract";
    return o;
}
std::filesystem::path asset(std::string_view name) {
    return std::filesystem::path(MRR_CINEMATIC_FIXTURES) / name;
}
} // namespace
TEST_CASE("cinematic lifecycle follows verified source state, skip and timeline epochs") {
    Controller c;
    auto p = fixture();
    c.activate(p, binding());
    auto o = source(100, 0);
    CHECK_FALSE(c.advance(o, 60, 1).active);
    o = source(101, 1, 0);
    auto s = c.advance(o, 60, 1);
    CHECK(s.event == Event::started);
    CHECK(s.playback == Playback::playing);
    auto event = s.eventId;
    CHECK(c.advance(o, 60, 1).event == Event::none);
    CHECK(c.state().eventId == event);
    o = source(161, 1, 60);
    o.dialogue = 2;
    CHECK(c.advance(o, 60, 1).seconds == 1);
    CHECK(c.cues().size() == 1);
    CHECK(c.cues()[0]->speaker == "Guide");
    CHECK(c.advance(o, 60, 1, true).playback == Playback::paused);
    CHECK(c.advance(o, 60, 1, false, true).playback == Playback::fallback);
    o.skip = 5;
    c.advance(o, 60, 1);
    o.frame++;
    o.skip = 6;
    s = c.advance(o, 60, 1);
    CHECK(s.event == Event::skipped);
    CHECK_FALSE(s.active);
    o.frame++;
    CHECK_FALSE(c.advance(o, 60, 1).active); // An active flag lingering after skip never restarts media.
    o.active = false;
    o.identity = 0;
    c.advance(o, 60, 1);
    o = source(200, 1, 5);
    CHECK(c.advance(o, 60, 1).event == Event::started);
    auto epoch = c.state().epoch;
    o = source(20, 1, 30);
    s = c.advance(o, 60, 1);
    CHECK(s.epoch > epoch);
    CHECK(s.seconds == .5);
    CHECK(s.event == Event::restored);
    o.generation++;
    s = c.advance(o, 60, 1);
    CHECK(s.event == Event::restored);
    CHECK(s.eventId > event);
    o.available = false;
    CHECK(c.advance(o, 60, 1).playback == Playback::ended);
    CHECK(c.cues().empty());
    auto wrong = binding();
    wrong.sha256 = std::string(64, 'c');
    CHECK_THROWS(c.activate(p, wrong));
    CHECK(c.profile() == p.get());
    c.clear();
    CHECK(c.profile() == nullptr);
    CHECK(c.mode() == Mode::original);
}
TEST_CASE("frame timing requires an observed start and authored timing declares approximation") {
    Controller c;
    auto p = fixture();
    p->sequences[0].sync = Sync::emulatedFrames;
    c.activate(p, binding());
    CHECK(c.advance(source(100), 60000, 1001).playback == Playback::fallback);
    c.advance(source(101, 0), 60000, 1001);
    CHECK(c.advance(source(102), 60000, 1001).playback == Playback::playing);
    CHECK(c.advance(source(162), 60000, 1001).seconds == doctest::Approx(1.001));
    p = fixture();
    p->sequences[0].sync = Sync::authored;
    c.activate(p, binding());
    c.advance(source(1), 60, 1, false, false, 10);
    CHECK(c.advance(source(2), 60, 1, false, false, 10.1).seconds == doctest::Approx(.1));
    CHECK(c.state().approximate);
    CHECK(c.advance(source(2), 60, 1, true, false, 10.2).seconds == doctest::Approx(.1));
    auto candidate = fixture();
    candidate->sequences[0].verified = false;
    c.activate(candidate, binding());
    CHECK_FALSE(c.advance(source(1), 60, 1).active);
}
TEST_CASE("native restoration seeks verified cinematic clocks and rejects unanchored authored clocks") {
    Controller c;auto p=fixture();c.activate(p,binding());c.advance(source(100,1,60),60,1);
    c.nativeRestore();auto restored=c.advance(source(30,1,20),60,1);CHECK(restored.playback==Playback::playing);CHECK(restored.seconds==doctest::Approx(1.0/3));
    p=fixture();p->sequences[0].sync=Sync::authored;c.activate(p,binding());c.advance(source(100,1),60,1,false,false,10);
    c.nativeRestore();CHECK(c.advance(source(30,1),60,1,false,false,20).playback==Playback::fallback);
    CHECK(c.advance(source(31,1),60,1,false,false,21).playback==Playback::fallback);
    c.advance(source(32,0),60,1,false,false,22);CHECK(c.advance(source(33,1),60,1,false,false,23).playback==Playback::playing);
}
TEST_CASE("camera tracks interpolate position target FOV exposure and handle cuts and degenerate crossings") {
    CameraKey a;
    a.camera.eye = {0, 1, 5};
    a.camera.target = {0, 1, 0};
    CameraKey b = a;
    b.seconds = 2;
    b.camera.eye = {4, 2, 3};
    b.camera.verticalFov = 1;
    b.exposure = 2;
    b.ease = Ease::linear;
    std::array keys{a, b};
    auto sample = sampleCamera(keys, 1);
    CHECK(sample.camera.eye == Vec3{2, 1.5, 4});
    CHECK(sample.exposure == 1.5F);
    CHECK(sampleCamera(keys, -1).camera.eye == a.camera.eye);
    CHECK(sampleCamera(keys, 3).camera.eye == b.camera.eye);
    keys[1].ease = Ease::cut;
    CHECK(sampleCamera(keys, 1).camera.eye == a.camera.eye);
    CHECK(sampleCamera(keys, 2).camera.eye == b.camera.eye);
    keys[1].ease = Ease::smooth;
    CHECK(sampleCamera(keys, .5).camera.eye.x < 1);
    keys[1].camera.eye = {0, 1, -5};
    auto crossing = sampleCamera(keys, 1);
    CHECK(dot(crossing.camera.target - crossing.camera.eye, crossing.camera.target - crossing.camera.eye) >
          0);
    CHECK_THROWS(sampleCamera({}, 0));
}
TEST_CASE("frame anchors survive only edits of the exact observed read contract") {
    Controller c;
    auto p = fixture();
    p->sequences[0].sync = Sync::emulatedFrames;
    c.activate(p, binding());
    c.advance(source(10, 0), 60, 1);
    c.advance(source(11), 60, 1);
    c.advance(source(71), 60, 1, true);
    const auto epoch = c.state().epoch;
    auto edit = std::make_shared<Profile>(*p);
    edit->sequences[0].offset = .5;
    c.activate(edit, binding());
    CHECK(c.state().epoch > epoch);
    CHECK(c.advance(source(71), 60, 1, true).seconds == doctest::Approx(1.5));
    CHECK(c.state().playback == Playback::paused);
    c.activate(p, binding());
    CHECK(c.advance(source(71), 60, 1, true).seconds == 1);
    edit = std::make_shared<Profile>(*p);
    edit->detection.identity.offset++;
    c.activate(edit, binding());
    CHECK(c.advance(source(71), 60, 1, true).playback == Playback::fallback);
    c.discontinuity();
    CHECK(c.advance(source(12), 60, 1).playback == Playback::fallback);
    c.advance(source(13, 0), 60, 1);
    CHECK(c.advance(source(14), 60, 1).playback == Playback::playing);
    auto restored = source(14);
    restored.generation = 2;
    CHECK(c.advance(restored, 60, 1).playback == Playback::fallback);
    CHECK(c.state().event == Event::restored);
}
TEST_CASE("candidate observations cannot activate skip scene or semantic dialogue") {
    Controller c;
    auto p = fixture();
    c.activate(p, binding());
    auto o = source(1);
    o.verified = false;
    CHECK_FALSE(c.advance(o, 60, 1).active);
    o = source(2);
    o.scene = 7;
    o.sceneVerified = false;
    p = fixture();
    p->sequences[0].scene = 7;
    c.activate(p, binding());
    CHECK_FALSE(c.advance(o, 60, 1).active);
    p = fixture();
    c.activate(p, binding());
    o = source(3);
    o.skip = 0;
    o.skipVerified = false;
    c.advance(o, 60, 1);
    o.frame++;
    o.skip = 1;
    CHECK(c.advance(o, 60, 1).active);
    p = fixture();
    p->sequences[0].requireDialogue = true;
    c.activate(p, binding());
    o = source(5);
    o.dialogue = 1;
    o.dialogueVerified = false;
    CHECK(c.advance(o, 60, 1).playback == Playback::fallback);
    CHECK(c.cues().empty());
    p = fixture();
    p->sequences[0].type = Type::unknown;
    c.activate(p, binding());
    CHECK(c.advance(source(6), 60, 1).playback == Playback::fallback);
    p = fixture();
    p->sequences[0].offset = 7199;
    c.activate(p, binding());
    CHECK(c.advance(source(7, 1, 120), 60, 1).playback == Playback::fallback);
}
TEST_CASE("video aspect policies preserve letterbox pillarbox crop and authored reframe across windows") {
    for (const auto dest : std::array<Viewport, 6>{{{0, 0, 640, 480},
                                                    {0, 0, 1920, 1080},
                                                    {0, 0, 1920, 1200},
                                                    {0, 0, 2560, 1080},
                                                    {0, 0, 3840, 1080},
                                                    {31, 9, 823, 711}}}) {
        auto fit = videoLayout(1920, 1080, 1, dest, Aspect::preserve);
        CHECK(fit.bounds.width / fit.bounds.height == doctest::Approx(16.0 / 9));
        CHECK(fit.bounds.width <= dest.width + .01F);
        CHECK(fit.bounds.height <= dest.height + .01F);
        auto fill = videoLayout(1920, 1080, 1, dest, Aspect::fill);
        CHECK(fill.bounds.width == dest.width);
        CHECK(fill.uv.u1 <= 1);
        CHECK(fill.uv.v1 <= 1);
    }
    auto anamorphic = videoLayout(720, 480, 32.F / 27, {0, 0, 1920, 1080}, Aspect::preserve);
    CHECK(anamorphic.bounds.width == doctest::Approx(1920));
    auto crop = videoLayout(1920, 1080, 1, {0, 0, 600, 600}, Aspect::reframe, {.25F, 0, .5F, 1});
    CHECK(crop.uv.u0 == .25F);
    CHECK(crop.uv.u1 == .75F);
    CHECK_THROWS(videoLayout(0, 1, 1, {0, 0, 1, 1}, Aspect::preserve));
    CHECK_THROWS(videoLayout(1, 1, 1, {0, 0, 1, 1}, Aspect::reframe, {.9F, 0, .5F, 1}));
}
TEST_CASE("strict SRT subset validates UTF8 timing wrapping text and malformed cues") {
    auto cues = parseSubRip("1\r\n00:00:00,000 --> 00:00:01,000\r\nOriginal text\r\nSecond "
                            "line\r\n\r\n2\r\n00:00:01,000 --> 00:00:02,000\r\nNext\r\n");
    REQUIRE(cues.size() == 2);
    CHECK(cues[0].text == "Original text\nSecond line");
    CHECK_THROWS(parseSubRip(""));
    CHECK_THROWS(parseSubRip("1\n00:00:02,000 --> 00:00:01,000\nBad\n"));
    CHECK_THROWS(parseSubRip("1\n00:00:00,000 --> 00:00:01,000\n<b>Markup</b>\n"));
    CHECK_THROWS(parseSubRip(std::string("1\n00:00:00,000 --> 00:00:01,000\n") + char(-1)));
}
TEST_CASE("optional real media decoder uses the audited subset and bounded timestamped player") {
    if (!media::available()) {
        CHECK_THROWS(media::Decoder(asset("opening.webm")));
        return;
    }
    const auto configuration = media::configuration();
    CHECK(configuration.find("8.0.3") != std::string::npos);
    CHECK(configuration.find("LGPL version 2.1 or later") != std::string::npos);
    CHECK(configuration.find("--enable-gpl") == std::string::npos);
    CHECK(configuration.find("--enable-nonfree") == std::string::npos);
    CHECK(configuration.find("--disable-network") != std::string::npos);
    CHECK(configuration.find("--enable-protocol=file") != std::string::npos);
    CHECK_THROWS(media::Decoder(asset("missing.webm")));
    CHECK_THROWS(media::Decoder(asset("invalid.webm")));
    media::Decoder decoder(asset("opening.webm"));
    CHECK(decoder.metadata().width == 1280);
    CHECK(decoder.metadata().height == 720);
    CHECK(decoder.metadata().audio);
    CHECK(decoder.metadata().videoCodec == "vp8");
    media::Decoded decoded;
    double prior = -1;
    unsigned frames{}, audio{};
    while (decoder.next(decoded)) {
        if (decoded.video) {
            CHECK(decoded.video->pts >= prior);
            prior = decoded.video->pts;
            CHECK(decoded.video->image.rgba.size() == 1280 * 720 * 4);
            ++frames;
        }
        if (decoded.audio) {
            CHECK(decoded.audio->stereo.size() % 2 == 0);
            ++audio;
        }
    }
    CHECK(frames >= 59);
    CHECK(audio > 0);
    CHECK(decoder.seek(.8));
    CHECK_THROWS(decoder.seek(-1));
    CHECK_THROWS(decoder.seek(10000));
    media::Player player(asset("opening.webm"));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (player.statistics().videoQueue < 2 && !player.statistics().failed &&
           std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    auto stats = player.statistics();
    REQUIRE_MESSAGE(!stats.failed, stats.diagnostic);
    CHECK(stats.videoQueue <= media::Player::videoCapacity);
    CHECK(stats.audioQueue <= media::Player::audioCapacity);
    std::shared_ptr<const media::VideoFrame> firstFrame;
    const auto frameDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!(firstFrame = player.frame(0)) && std::chrono::steady_clock::now() < frameDeadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    REQUIRE(firstFrame); // A nonblocking consumer may briefly lose its lock even after a ready snapshot.
    std::array<float, 1600> pcm{};
    bool audioReady{};
    const auto audioDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!(audioReady = player.audio(0, pcm)) && std::chrono::steady_clock::now() < audioDeadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(audioReady); // Video readiness alone does not guarantee audio readiness or a free consumer lock.
    player.seek(1);
    player.target(1, true);
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    std::shared_ptr<const media::VideoFrame> frame;
    while (!frame && std::chrono::steady_clock::now() < end) {
        frame = player.frame(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(frame);
    CHECK(frame->pts <= 1.001);
    CHECK(player.statistics().seeks >= 1);
    CHECK_THROWS(player.target(-1));
}

TEST_CASE("real codec matrix resamples complete audio and rejects unsupported HDR and codecs") {
    if (!media::available())
        return;
    for (const auto name : {"codecs/vp9-flac.mkv", "codecs/vp8-pcm.mkv"}) {
        media::Decoder decoder(asset(name));
        media::Decoded item;
        unsigned video{};
        std::int64_t samples{};
        std::optional<std::int64_t> audioEnd;
        double previous = -1;
        while (decoder.next(item)) {
            if (item.video) {
                CHECK(item.video->pts >= previous);
                previous = item.video->pts;
                ++video;
                CHECK(item.video->image.width == 96);
                CHECK(item.video->image.height == 64);
            }
            if (item.audio) {
                if (audioEnd)
                    CHECK(item.audio->firstSample == *audioEnd);
                audioEnd = item.audio->firstSample + std::int64_t(item.audio->stereo.size() / 2);
                samples += item.audio->stereo.size() / 2;
            }
        }
        CHECK(video == 30);
        CHECK(samples >= 47999);
        CHECK(samples <= 48001);
        CHECK_FALSE(decoder.metadata().fallback.empty());
        CHECK(decoder.seek(.5));
        CHECK(decoder.next(item));
    }
    CHECK_THROWS(media::Decoder(asset("codecs/codec-rejected.mkv")));
    CHECK_THROWS([&] {
        media::Decoder decoder(asset("codecs/hdr-rejected.mkv"));
        media::Decoded item;
        while (decoder.next(item)) {
        };
    }());
    for (unsigned i = 0; i < 24; ++i) {
        media::Player cancelled(asset("opening.webm"));
        cancelled.seek(.3);
        cancelled.seek(1.2);
        cancelled.cancel();
    }
    auto path = std::filesystem::canonical(asset("opening.webm"));
    media::Player changed(path,
                          media::FileIdentity{path.parent_path(), 1, std::filesystem::last_write_time(path)});
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!changed.statistics().failed && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(changed.statistics().failed);
    CHECK(changed.statistics().videoQueue == 0);
}
TEST_CASE("strict cinematic profiles reject unsafe mappings and retain validated copies") {
    using Json = nlohmann::json;
    Json j = {
        {"type", "cinematic"},
        {"version", 1},
        {"id", "controlled"},
        {"name", "Owned cinematic"},
        {"binding",
         {{"system", "fixture"},
          {"backend", "observations"},
          {"revision", std::string(40, 'a')},
          {"sha256", std::string(64, 'b')}}},
        {"detection",
         {{"identity",
           {{"region", "fixture"},
            {"offset", 0},
            {"width", 1},
            {"verified", true},
            {"evidence", "Source-owned identity with known start and end"}}}}},
        {"assets",
         {{"opening", {{"path", "opening.webm"}, {"author", "Project contributors"}, {"license", "MIT"}}}}},
        {"sequences", Json::array({{{"id", "opening"},
                                    {"sourceId", 1},
                                    {"verified", true},
                                    {"evidence", "Original source script owns this opening"},
                                    {"type", "fmv"},
                                    {"sync", "frames"},
                                    {"video", "opening"}}})}};
    CHECK_NOTHROW(validateProfileDocument(j.dump()));
    auto expanded = j;
    expanded["sequences"][0]["cues"] = Json::array();
    for (unsigned i = 0; i < 1024; ++i)
        expanded["sequences"][0]["cues"].push_back(
            {{"begin", 0}, {"end", 1}, {"text", std::string(180, 'x')}});
    REQUIRE(expanded.dump().size() < 256 * 1024);
    REQUIRE(expanded.dump(2).size() > 256 * 1024);
    CHECK_THROWS(validateProfileDocument(expanded.dump()));
    auto bad = j;
    bad["version"] = 99;
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["assets"]["opening"]["path"] = "../escape.webm";
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["assets"]["opening"]["path"] = "C:/escape.webm";
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["sequences"][0]["sync"] = "source";
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["sequences"][0]["audio"] = "overlay";
    bad["sequences"][0]["speed"] = 2;
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["sequences"].push_back(bad["sequences"][0]);
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad = j;
    bad["sequences"][0]["camera"] =
        Json::array({{{"seconds", 0}, {"eye", {0, 0, 3}}, {"target", {0, 0, 0}}}});
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    bad["frameDecoder"] = "owned-world";
    bad["worldEvidence"] = "Original submitted geometry and camera agree";
    CHECK_NOTHROW(validateProfileDocument(bad.dump()));
    bad["sequences"][0]["camera"][0]["eye"] = {0, 0, 0};
    CHECK_THROWS(validateProfileDocument(bad.dump()));
    if (!media::available())
        return;
    const auto parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    const auto folder =
        parent /
        ("mrr-cinematic-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(std::filesystem::create_directory(folder));
    struct Owned {
        std::filesystem::path dir, parent;
        ~Owned() {
            if (dir.parent_path() == parent && dir.filename().string().starts_with("mrr-cinematic-"))
                std::filesystem::remove_all(dir);
        }
    } owned{folder, parent};
    std::filesystem::copy_file(asset("opening.webm"), folder / "opening.webm");
    const auto copy = saveProfileCopy(folder, j.dump(), "private-copy");
    auto loaded = cinematic::loadProfile(folder, copy, binding());
    CHECK(loaded->id == "private-copy");
    CHECK(loaded->mode == Mode::original);
    CHECK(loaded->sequences.size() == 1);
    CHECK_THROWS(saveProfileCopy(folder, j.dump(), "private-copy"));
    CHECK(loadProfile(folder, copy)->id == "private-copy");
    bad = j;
    bad["assets"]["opening"]["path"] = "absent.webm";
    CHECK_THROWS(saveProfileCopy(folder, bad.dump(), "invalid-copy"));
    CHECK_FALSE(std::filesystem::exists(folder / "generated/cinematics/invalid-copy.json"));
}

TEST_CASE("cinematic audio reuses the original mixer with explicit full overlay and capability gates") {
    audio::Engine engine;
    std::array<float, 1600> original{}, replacement{}, effects{}, out{};
    original.fill(.1F);
    replacement.fill(.2F);
    effects.fill(.05F);
    audio::SourceBuses source{original};
    source.cinematic = {true, audio::Mode::original, {}};
    engine.render(source, out);
    CHECK(out == original);
    source.cinematic = {true, audio::Mode::fullReplacement, replacement};
    engine.render(source, out);
    for (auto value : out)
        CHECK(value == doctest::Approx(.2));
    CHECK(engine.diagnostics().cinematicEffective == audio::Mode::fullReplacement);
    source.cinematic.policy = audio::Mode::overlay;
    engine.render(source, out);
    for (auto value : out)
        CHECK(value == doctest::Approx(.3));
    source.cinematic.policy = audio::Mode::selective;
    engine.render(source, out);
    CHECK(out == original);
    source.music = replacement;
    source.effects = effects;
    source.verifiedSeparation = true;
    engine.render(source, out);
    for (auto value : out)
        CHECK(value == doctest::Approx(.25));
    source.cinematic.stereo = {};
    engine.render(source, out);
    CHECK(out == original);
    source.cinematic = {true, audio::Mode::overlay, replacement};
    engine.pause(true);
    engine.render(source, out);
    for (auto value : out)
        CHECK(value == 0);
    const auto before = engine.diagnostics().samples;
    source.cinematic.preview = true;
    engine.render(source, out);
    for (auto value : out)
        CHECK(value == doctest::Approx(.2));
    CHECK(engine.diagnostics().samples == before);
    CHECK(engine.diagnostics().cinematicSamples > 0);
    engine.pause(false);
    source.cinematic = {};
    engine.render(source, out);
    CHECK(out == original);
}
