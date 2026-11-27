// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <ModernRetro3dRenderer/CompatibilitySuggestions.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <cmath>
using namespace mrr;
using namespace mrr::compatibility;
using Json = nlohmann::json;
TEST_CASE("M17 independent scene references reject wrong and unavailable selectors") {
    Manifest m;m.id="scene-reference";m.system="fixture";m.backend="fixture";m.sha256=std::string(64,'a');
    m.inputs={{2,{},{}}};m.checkpoints={2};Checkpoint expected;expected.frame=2;expected.scene="reviewed-gameplay-1";m.references={expected};
    m=Manifest::parse(m.serialize());CHECK(m.references[0].scene==expected.scene);
    Frame f;f.step=2;f.backendFrame=2;auto checked=evaluateFrame(m,f);
    CHECK(std::ranges::any_of(checked.issues,[](const auto& i){return i.code=="decoded.scene";}));
    f.decoded=FrameState{};f.decoded->number=2;f.decoded->sceneId="wrong";checked=evaluateFrame(m,f);
    CHECK(std::ranges::any_of(checked.issues,[](const auto& i){return i.code=="decoded.scene";}));
    f.decoded->sceneId=expected.scene;checked=evaluateFrame(m,f);
    CHECK(std::ranges::none_of(checked.issues,[](const auto& i){return i.code=="decoded.scene";}));
}
TEST_CASE("M16 independent decoded references fail without presentation or matching observations") {
    Manifest m;
    m.id="decoded-reference";m.system="fixture";m.backend="fixture";m.sha256=std::string(64,'a');
    m.inputs={{2,{},{}}};m.checkpoints={2};m.mode="extraction";
    Checkpoint c;c.frame=2;
    ReferenceObject ref;ref.id=1;ref.position=Vec3{2,3,0};ref.type=ObjectType::player;
    c.decodedObjects.push_back(ref);m.references.push_back(c);
    m=Manifest::parse(m.serialize());
    REQUIRE(m.references[0].decodedObjects.size()==1);
    Frame f;f.step=2;f.backendFrame=2;
    auto result=evaluateFrame(m,f);
    CHECK(std::ranges::any_of(result.issues,[](const auto& i){return i.code=="decoder-reference.object.missing";}));
    CHECK(std::ranges::any_of(result.issues,[](const auto& i){return i.code=="decoder-reference.unavailable";}));
    FrameState decoded;decoded.number=2;
    ObjectState o;o.id=1;o.type=ObjectType::player;o.transform.position={2,3,0};decoded.objects.push_back(o);
    f.decoded=decoded;
    result=evaluateFrame(m,f);
    CHECK(result.issues.empty());
    const auto metric=std::ranges::find(result.metrics,"decoder-reference.position.maximum",&Metric::name);
    REQUIRE(metric!=result.metrics.end());CHECK(metric->value==0);
    f.decoded->objects[0].transform.position.x+=1;
    result=evaluateFrame(m,f);
    CHECK(std::ranges::any_of(result.issues,[](const auto& i){return i.code=="decoder-reference.object.position";}));
    f.decoded->objects.push_back(f.decoded->objects.front());
    result=evaluateFrame(m,f);
    CHECK(std::ranges::any_of(result.issues,[](const auto& i){return i.code=="decoder-reference.replacement.duplicate";}));
    m.references[0].decodedObjects.push_back(ref);CHECK_THROWS(Manifest::parse(m.serialize()));
    m.references[0].decodedObjects.resize(1);m.references[0].decodedObjects[0].direction=1;
    CHECK_THROWS(Manifest::parse(m.serialize()));
    m.references[0].decodedObjects.clear();m.references[0].objects={ref};
    result=evaluateFrame(m,f);
    CHECK(std::ranges::any_of(result.issues,[](const auto& i){return i.code=="object.presentation-unavailable";}));
}
namespace {
Manifest scenario() {
    Manifest m;
    m.id = "synthetic-unit";
    m.system = "fixture";
    m.sha256 = std::string(64, 'a');
    m.backend = "fixture";
    m.inputs = {{4, {}, "fixed input"}};
    m.checkpoints = {2, 4};
    m.required = {true, true, true, true, false, false};
    m.repeat = 2;
    return m;
}
struct Host final : IScenarioHost {
    unsigned frame{}, iteration{};
    bool hardware{};
    bool changeRevision{};
    Manifest manifest;
    std::function<void(Frame &, unsigned)> fault;
    std::optional<std::uint64_t> observedFrame() const noexcept override {
        return frame;
    }
    HostInfo open(const Manifest &m, const std::filesystem::path &) override {
        manifest = m;
        frame = 0;
        ++iteration;
        HostInfo info;
        info.context = {m.backend, m.system, m.sha256, "1", "default"};
        info.backend = {m.backend, "1", "test-commit", "fixture"};
        info.environment.build = "unit";
        info.environment.hardwareRendering = hardware;
        info.visualRevision = changeRevision && iteration > 1 ? "changed" : "stable";
        info.environment.cpu = "unit";
        info.environment.os = "fixture";
        return info;
    }
    Frame advance(InputState, bool images) override {
        Frame f;
        f.videoAvailable = true;
        f.backendFrame = f.videoFrame = ++frame;
        f.emulated = f.extracted = f.scene = true;
        auto snapshot = std::make_shared<analysis::Snapshot>();
        snapshot->context = {manifest.backend, manifest.system, manifest.sha256, "1", "default"};
        snapshot->frame = frame;
        snapshot->videoDigest = frame;
        snapshot->regions = {{{"cpu", 0, 16, 0, 0}, 0, std::vector<std::byte>(16, std::byte(frame)), {}, 16}};
        f.snapshot = snapshot;
        FrameState decoded;
        decoded.number = frame;
        ObjectState object;
        object.id = 1;
        object.type = ObjectType::player;
        object.transform.position = {float(frame), 0, 0};
        decoded.objects = {object};
        f.decoded = decoded;
        PresentedObject shown;
        shown.source = 1;
        shown.track = 1;
        shown.kind = "sprite";
        shown.asset = "robot";
        shown.rule = "player";
        shown.transform = object.transform;
        f.presented = {shown};
        f.timings = {{"emulation", .5}, {"scene", .1}};
        if (images)
            f.original = f.reconstructed = RgbaImage{1, 1, {10, 20, 30, 255}};
        if (fault)
            fault(f, iteration);
        return f;
    }
};
Report run(Manifest m, Host &host) {
    Runner runner;
    runner.start(std::move(m), host);
    while (!runner.advance(16)) {
    }
    return runner.report();
}
} // namespace
TEST_CASE("Compatibility manifests round trip and enforce bounded identity/timeline") {
    auto m = scenario();
    const auto parsed = Manifest::parse(m.serialize());
    CHECK(parsed.frameCount() == 4);
    CHECK(parsed.repeat == 2);
    auto j = Json::parse(m.serialize());
    j["sha256"] = "filename.nes";
    CHECK_THROWS(Manifest::parse(j.dump()));
    j = Json::parse(m.serialize());
    j["unknown"] = 1;
    CHECK_THROWS(Manifest::parse(j.dump()));
    j = Json::parse(m.serialize());
    j["inputs"][0]["frames"] = -1;
    CHECK_THROWS(Manifest::parse(j.dump()));
    j = Json::parse(m.serialize());
    j["checkpoints"] = {2, 2};
    CHECK_THROWS(Manifest::parse(j.dump()));
}
TEST_CASE("loader restrictions are integration limitations and execute no emulation"){
    struct Restricted final:IScenarioHost{
        HostInfo open(const Manifest&,const std::filesystem::path&)override{throw IntegrationLoadLimitation("INTEGRATION_LIMITATION: regional N64 PIF firmware missing");}
        Frame advance(InputState,bool)override{throw std::runtime_error("must not execute");}
        std::optional<std::uint64_t> observedFrame()const noexcept override{return {};}
    }host;
    auto m=scenario();m.required={true,false,false,false,false,false};Runner runner;runner.start(m,host);
    const auto& report=runner.report();CHECK(report.outcome==Outcome::blocked);CHECK(report.executed==0);REQUIRE(report.issues.size()==1);CHECK(report.issues[0].code=="integration.load-limitation");CHECK(report.issues[0].subsystem=="integration");CHECK(runner.recording().frames.empty());
}
TEST_CASE("Upstream emulator limitations produce diagnostic guidance instead of renderer correction candidates") {
    Host host;
    auto report = run(scenario(), host);
    Issue issue;
    issue.code = std::string(upstreamEmulatorLimitation);
    issue.subsystem = "emulation";
    issue.summary = "Native repeatability is unestablished";
    issue.hypothesis = true;
    issue.evidence = {"Difference reproduces with graphics observation disabled"};
    report.issues.push_back(issue);
    Issue misleading;
    misleading.code = "replacement.mapping";
    misleading.summary = "Later presentation differs after native divergence";
    report.issues.push_back(misleading);
    const auto suggestions = suggestCorrections(report);
    REQUIRE(suggestions.size() == 1);
    CHECK(suggestions[0].id == "upstream-emulator-limitation");
    const auto round = Report::parse(report.serialize());
    CHECK(round.issues[0].code == upstreamEmulatorLimitation);
    CHECK(round.issues[0].hypothesis);
}
TEST_CASE("save IO restrictions retain executed frames and are not emulator failures"){
    struct SaveFailure final:IScenarioHost{
        Host inner;
        HostInfo open(const Manifest& m,const std::filesystem::path& p)override{return inner.open(m,p);}
        Frame advance(InputState i,bool b)override{static_cast<void>(inner.advance(i,b));throw IntegrationLoadLimitation("INTEGRATION_LIMITATION: private save destination unavailable");}
        std::optional<std::uint64_t> observedFrame()const noexcept override{return inner.frame;}
    }host;
    auto m=scenario();Runner runner;runner.start(m,host);runner.advance(1);
    const auto& result=runner.report();CHECK(result.executed==1);CHECK(result.outcome==Outcome::blocked);REQUIRE(result.issues.size()==1);CHECK(result.issues[0].code=="integration.save-limitation");CHECK(result.issues[0].subsystem=="integration");CHECK(runner.recording().frames.empty());
}
TEST_CASE("Compatibility stages and revisions require evidence independently of filenames") {
    Database db;
    Game planned;
    planned.id = "game";
    planned.system = "nes-ntsc";
    planned.title = "Planning target";
    planned.backend.id = "ares";
    db.upsert(planned);
    planned.stages[0].status = Status::verified;
    CHECK_THROWS(db.upsert(planned));
    planned.sha256 = std::string(64, 'a');
    planned.region = "NTSC";
    planned.revision = "1";
    planned.stages[0].scenarios = {"boot-only"};
    planned.stages[0].evidence = {"observed native video"};
    db.upsert(planned);
    planned.sha256 = std::string(64, 'b');
    planned.region = "PAL";
    planned.revision = "2";
    db.upsert(planned);
    REQUIRE(db.find("nes-ntsc", std::string(64, 'a'), "ares"));
    CHECK(db.find("nes-ntsc", std::string(64, 'a'), "ares")->stages[5].status == Status::notTested);
    CHECK(db.find("nes-ntsc", "game.nes", "ares") == nullptr);
    CHECK(Database::parse(db.serialize()).games().size() == 3);
}
TEST_CASE("Object comparison separates misses duplicates mapping type and position errors") {
    ReferenceObject a;
    a.id = 1;
    a.type = ObjectType::player;
    a.position = Vec3{};
    ReferenceObject b = a;
    b.id = 2;
    PresentedObject o;
    o.source = 1;
    o.classification = ObjectType::platform;
    o.transform.position.x = 3;
    const std::array truth{a, b};
    const std::array seen{o, o};
    const auto result = compareObjects(truth, seen);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "replacement.duplicate"; }));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "object.missing"; }));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "object.classification"; }));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "object.position"; }));
}
TEST_CASE("Memory health distinguishes authored suspicious values from invalid addresses and banks") {
    analysis::Snapshot snapshot;
    snapshot.regions = {{{"ram", 0, 16, 8, 1}, 0, std::vector<std::byte>(16, std::byte{0xff}), {}, 16}};
    MemoryRule r;
    r.id = "signed";
    r.location = {"ram", 0, 1};
    r.encoding = {analysis::ValueKind::signedInteger, 2, 0, 0, analysis::ByteOrder::big, true};
    r.minimum = 0;
    r.maximum = 100;
    auto result = validateMemory(snapshot, std::span(&r, 1));
    REQUIRE(result.issues.size() == 1);
    CHECK(result.issues[0].severity == Severity::suspicious);
    r.strict = true;
    CHECK(validateMemory(snapshot, std::span(&r, 1)).issues[0].severity == Severity::invalid);
    r.location.bank = 0;
    CHECK(validateMemory(snapshot, std::span(&r, 1)).issues[0].code == "memory.bank-mismatch");
    r.location = {"ram", 999, 1};
    CHECK(validateMemory(snapshot, std::span(&r, 1)).issues[0].code == "memory.unavailable");
}
TEST_CASE("Image comparisons preserve dimensions and expose unavailable rather than false zero") {
    RgbaImage a{1, 1, {0, 0, 0, 255}}, b{1, 1, {255, 0, 0, 255}};
    const auto same = compareImages(a, a), different = compareImages(a, b);
    REQUIRE(same.meanAbsolute);
    CHECK(*same.meanAbsolute == 0);
    REQUIRE(different.changedFraction);
    CHECK(*different.changedFraction == 1);
    CHECK(different.sideBySide.width == 2);
    b.width = 2;
    CHECK_FALSE(compareImages(a, b).meanAbsolute);
    CHECK_FALSE(compareImages(a, b).unavailable.empty());
}
TEST_CASE("Tracking validation detects switches merges loss and reacquisition") {
    TrackingValidator tracker;
    PresentedObject a;
    a.source = 1;
    a.track = 1;
    PresentedObject b = a;
    b.source = 2;
    b.track = 2;
    const std::array first{a, b};
    tracker.update(1, first);
    a.track = 2;
    b.track = 2;
    const std::array changed{a, b};
    auto result = tracker.update(2, changed);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "tracking.identity-switch"; }));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "tracking.merge"; }));
    tracker.update(3, {});
    CHECK_NOTHROW(tracker.update(4, first));
    CHECK_THROWS(tracker.update(4, first));
}
TEST_CASE("Runner reuses recording comparisons and stops at earliest raw divergence") {
    Host host;
    auto good = run(scenario(), host);
    CHECK(good.outcome == Outcome::passed);
    CHECK(good.executed == 8);
    CHECK(good.compared == 4);
    CHECK(Report::parse(good.serialize()).outcome == Outcome::passed);
    Host broken;
    broken.fault = [](Frame &frame, unsigned iteration) {
        if (iteration == 2 && frame.backendFrame == 3) {
            auto snapshot = std::make_shared<analysis::Snapshot>(*frame.snapshot);
            snapshot->videoDigest = 999;
            frame.snapshot = snapshot;
        }
    };
    auto failed = run(scenario(), broken);
    CHECK(failed.outcome == Outcome::diverged);
    CHECK(failed.firstDivergence == 3);
    CHECK(failed.executed == 7);
}
TEST_CASE("Cancellation and hardware-unavailable scenarios are not counted as passed") {
    Host host;
    Runner runner;
    runner.start(scenario(), host);
    runner.advance();
    runner.cancel();
    CHECK(runner.report().outcome == Outcome::cancelled);
    auto manifest = scenario();
    manifest.required[4] = true;
    manifest.bindings = {{1, {}, "sprite", "robot"}};
    runner.start(manifest, host);
    CHECK(runner.report().outcome == Outcome::skipped);
    CHECK(runner.report().executed == 0);
}
TEST_CASE("M16 fallback observations cannot displace a later critical replay failure") {
    Host host;auto m=scenario();m.inputs={{16,{},"long fallback"}};m.checkpoints={16};
    host.fault=[](Frame& frame,unsigned iteration) {
        frame.fallback=true;frame.graphicsReason="Expected unavailable source";
        if(iteration==2&&frame.backendFrame==12) {
            auto memory=std::make_shared<analysis::Snapshot>(*frame.snapshot);memory->videoDigest++;
            frame.snapshot=memory;
        }
    };
    Limits limits;limits.issues=2;Runner runner(limits);runner.start(m,host);
    while(runner.running())runner.advance(8);
    CHECK(runner.report().outcome==Outcome::diverged);CHECK(runner.report().firstDivergence==12);
    CHECK(runner.report().issues.size()<=2);
    CHECK(std::ranges::any_of(runner.report().issues,[](const auto& i){return i.code=="replay.divergence";}));
}
TEST_CASE("Performance comparisons gate hardware and measurement noise") {
    Host host;
    auto a = run(scenario(), host), b = a;
    a.timings["scene"] = {1, 1, 1, 32};
    b.timings["scene"] = {1, 1.1, 1.2, 32};
    PerformanceThreshold threshold{"scene", .25, .2, 16};
    CHECK(compareReports(a, b, std::span(&threshold, 1)).outcome == Outcome::passed);
    b.timings["scene"] = {3, 3, 3, 32};
    CHECK(compareReports(a, b, std::span(&threshold, 1)).outcome == Outcome::failed);
    b.environment.cpu = "another machine";
    CHECK(compareReports(a, b, std::span(&threshold, 1)).outcome == Outcome::skipped);
    CHECK_THROWS(distribution(std::array{1., -1.}));
}
TEST_CASE("Private observations require explicit export confirmation and malformed paths are rejected") {
    Host host;
    Runner runner;
    runner.start(scenario(), host);
    while (!runner.advance(8)) {
    }
    const auto root = std::filesystem::absolute("out/m13-export-unit");
    std::filesystem::create_directories(root);
    ExportPolicy captures;
    captures.includeObservations = true;
    CHECK_THROWS(exportRun(root, runner.report(), runner.recording(), nullptr, captures));
    CHECK_THROWS(confinedFile(root, "../escape.json"));
    CHECK_THROWS(confinedFile(root, "C:/escape.json"));
    CHECK_THROWS(analysis::writeLocalFile(root, "unsafe.exe", "bytes"));
    CHECK_NOTHROW(exportRun(root, runner.report(), runner.recording(), nullptr));
    const auto text = analysis::readLocalJson(root / runner.report().id / "report.json");
    const auto j = Json::parse(text);
    CHECK(j["checkpoints"][0]["objects"].empty());
    CHECK_FALSE(std::filesystem::exists(root / runner.report().id / "recording.json"));
}

TEST_CASE("Native 3D association uses the captured source frame rather than the ROM game counter") {
    Frame frame;
    frame.backendFrame = frame.videoFrame = 81;
    frame.decoded = FrameState{};
    frame.decoded->number = 72;
    auto geometry = std::make_shared<Graphics3DFrame>();
    geometry->sourceFrame = 81;
    frame.decoded->geometry = geometry;
    auto result = evaluateFrame(scenario(), frame);
    CHECK(std::ranges::none_of(result.issues, [](const auto &i) { return i.code == "frame.semantic-association"; }));
    geometry->sourceFrame = 80;
    result = evaluateFrame(scenario(), frame);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "frame.semantic-association"; }));
    frame.memoryUnavailable = "Native RAM withheld during boot";
    result = evaluateFrame(scenario(), frame);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) {
        return i.code == "memory.capture-unavailable" && i.severity == Severity::blocking;
    }));
}
TEST_CASE("Visible graphics references exclude inactive background register noise") {
    GraphicsFrameState frame;
    TilemapLayer visible;
    visible.name = "active";
    TilemapLayer disabled;
    disabled.name = "inactive";
    disabled.visible = false;
    disabled.scroll.x = 12345;
    frame.layers = {visible, disabled};
    const auto references = analysis::references(frame);
    REQUIRE(references.size() == 1);
    CHECK(references[0].identity == "layer/0");
    disabled.visible = true;
    frame.layers[1] = disabled;
    CHECK(analysis::references(frame).size() == 2);
}
TEST_CASE("A declared initialized observation window preserves boot inputs without claiming their equality") {
    auto manifest = scenario();
    manifest.comparisonStart = 2;
    CHECK_THROWS(Manifest::parse(manifest.serialize()));
    manifest.comparisonReason = "Unit fixture deliberately varies undefined power-on data";
    Host host;
    host.fault = [](Frame &f, unsigned repeat) {
        if (repeat == 2 && f.backendFrame == 1) {
            auto s = std::make_shared<analysis::Snapshot>(*f.snapshot);
            s->videoDigest = 999;
            f.snapshot = s;
        }
    };
    const auto report = run(manifest, host);
    CHECK(report.outcome == Outcome::passed);
    CHECK(report.executed == 8);
    CHECK(report.compared == 3);
    CHECK_FALSE(report.limitations.empty());
    Host late;
    late.fault = [](Frame &f, unsigned repeat) {
        if (repeat == 2 && f.backendFrame == 2) {
            auto s = std::make_shared<analysis::Snapshot>(*f.snapshot);
            s->videoDigest = 999;
            f.snapshot = s;
        }
    };
    CHECK(run(manifest, late).firstDivergence == 2);
}
TEST_CASE("Failure reproduction within boot retains neutral input and the complete cold prefix") {
    auto manifest = scenario();
    manifest.warmup = 8;
    manifest.inputs.front().input.right = true;
    manifest.checkpoints = {9, 12};
    Report failed;
    failed.id = "unit-reproduction";
    failed.outcome = Outcome::diverged;
    failed.firstDivergence = 3;
    const auto copy = reproduction(manifest, failed);
    CHECK(copy.frameCount() == 3);
    CHECK(copy.repeat == 2);
    for (unsigned frame = 1; frame <= 3; ++frame)
        CHECK_FALSE(copy.inputAt(frame).right);
    CHECK(copy.checkpoints.back() == 3);
}
TEST_CASE("Explicit image bounds and clock references fail or block instead of producing a false accuracy pass") {
    auto manifest = scenario();
    Checkpoint reference;
    reference.frame = 2;
    reference.referenceImage = "golden.rgba";
    manifest.references = {reference};
    Frame frame;
    frame.step = 2;
    frame.referenceImage = RgbaImage{1, 1, {0, 0, 0, 255}};
    frame.reconstructed = RgbaImage{1, 1, {255, 0, 0, 255}};
    auto result = evaluateFrame(manifest, frame);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "image.reference-error"; }));
    frame.reconstructed.reset();
    result = evaluateFrame(manifest, frame);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) {
        return i.code == "image.reference-unavailable" && i.severity == Severity::blocking;
    }));
    ReferenceObject expected;
    expected.id = 1;
    expected.bounds = Bounds{{0, 0, 0}, {1, 1, 1}};
    expected.animationSeconds = 1;
    PresentedObject shown;
    shown.source = 1;
    result = compareObjects(std::span(&expected, 1), std::span(&shown, 1));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "geometry.bounds-unavailable"; }));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "animation.clock-unavailable"; }));
    shown.bounds = Bounds{{3, 0, 0}, {4, 1, 1}};
    shown.animationSeconds = 5;
    result = compareObjects(std::span(&expected, 1), std::span(&shown, 1));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "geometry.bounds"; }));
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "animation.clock"; }));
}
TEST_CASE("Sampler observations diagnose wrapped one-shots and unexpected playback resets") {
    auto manifest = scenario();
    Frame previous, current;
    previous.backendFrame = 1;
    current.backendFrame = 2;
    previous.decoded = FrameState{};
    current.decoded = FrameState{};
    ObjectState source;
    source.id = 1;
    previous.decoded->objects = {source};
    current.decoded->objects = {source};
    PresentedObject sprite;
    sprite.source = 1;
    sprite.kind = "sprite";
    sprite.clip = "attack";
    sprite.animationSeconds = 2;
    sprite.animationLoop = false;
    sprite.animationDuration = 1;
    sprite.animationTerminalFrame = 9;
    sprite.animationFrame = 0;
    current.presented = {sprite};
    auto result = evaluateFrame(manifest, current);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "animation.one-shot-wrap"; }));
    sprite.animationFrame = 9;
    sprite.animationSeconds = 2;
    previous.presented = {sprite};
    sprite.animationSeconds = .1;
    current.presented = {sprite};
    result = evaluateFrame(manifest, current, &previous);
    CHECK(std::ranges::any_of(result.issues, [](const auto &i) { return i.code == "animation.unexpected-reset"; }));
    current.decoded->objects[0].poseRevision = 1;
    result = evaluateFrame(manifest, current, &previous);
    CHECK(std::ranges::none_of(result.issues, [](const auto &i) { return i.code == "animation.unexpected-reset"; }));
}
TEST_CASE("A public-fixture flag cannot bypass the exact original-content allowlist") {
    Host host;
    Runner runner;
    runner.start(scenario(), host);
    while (runner.running())
        runner.advance(8);
    ExportPolicy policy;
    policy.includeObservations = true;
    policy.publicFixture = true;
    const auto root = std::filesystem::absolute("out/m13-export-unit");
    CHECK_FALSE(knownPublicContent(runner.report().sha256));
    CHECK_THROWS(exportRun(root, runner.report(), runner.recording(), nullptr, policy));
}
TEST_CASE("Memory regression policies use bytes and sample noise independently of milliseconds") {
    Host host;
    auto baseline = run(scenario(), host), current = baseline;
    baseline.memoryBytes["memory.working-set"] = {1000, 1100, 1200, 32};
    current.memoryBytes["memory.working-set"] = {2000, 2200, 2400, 32};
    PerformanceThreshold threshold;
    threshold.stage = "memory.working-set";
    threshold.unit = "bytes";
    threshold.relative = .2;
    threshold.absoluteBytes = 100;
    CHECK(compareReports(baseline, current, std::span(&threshold, 1)).outcome == Outcome::failed);
    current.memoryBytes["memory.working-set"] = {1000, 1200, 1300, 32};
    CHECK(compareReports(baseline, current, std::span(&threshold, 1)).outcome == Outcome::passed);
    CHECK(Report::parse(current.serialize()).memoryBytes.at("memory.working-set").p95 == 1200);
    auto manifest = scenario();
    manifest.performance = {threshold};
    CHECK(Manifest::parse(manifest.serialize()).performance[0].unit == "bytes");
}
TEST_CASE("Public catalog and every shipped scenario retain honest content and stage identity") {
    const auto root = std::filesystem::path(MRR_TEST_COMPATIBILITY_ROOT);
    const auto database = Database::parse(analysis::readLocalJson(root / "database.json"));
    unsigned planned{}, publicGames{}, localGames{}, m17Games{}, scopedSceneProfiles{}, scenarios{};
    for (const auto &game : database.games()) {
        if (game.sha256.empty()) {
            ++planned;
            for (const auto &stage : game.stages)
                CHECK(stage.status == Status::notTested);
        } else if (game.redistributable) {
            ++publicGames;
            CHECK(knownPublicContent(game.sha256));
        } else {
            ++localGames;
            CHECK_FALSE(knownPublicContent(game.sha256));
            CHECK(game.gameProfile.empty());
            if(game.id.starts_with("m17-")) {
                ++m17Games;
                CHECK(game.backend.binaryDigest=="acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60");
            }
            const bool scopedScene=game.id=="m17-nes-ntsc-0b3d9e1f01ed";
            if(scopedScene) {
                ++scopedSceneProfiles;
                CHECK(game.sha256=="0b3d9e1f01ed1668205bab34d6c82b0e281456e137352e4f36a9b2cfa3b66dea");
                CHECK(std::ranges::find(game.visuals,"m17-smb-scene-reference-visual")!=game.visuals.end());
            }
            for (unsigned stage=2;stage<6;++stage) {
                CHECK(game.stages[stage].status==(scopedScene&&stage<4?Status::partial:Status::notTested));
                if(scopedScene&&stage<4) {
                    CHECK_FALSE(game.stages[stage].evidence.empty());
                    CHECK_FALSE(game.stages[stage].limitations.empty());
                    CHECK_FALSE(game.stages[stage].scenarios.empty());
                }
            }
        }
    }
    CHECK(planned == 60);
    CHECK(publicGames == 8);
    CHECK(localGames == 21);
    CHECK(m17Games == 9);
    CHECK(scopedSceneProfiles == 1);
    CHECK(database.games().size() == planned+publicGames+localGames);
    for (const auto &entry : std::filesystem::directory_iterator(root / "scenarios"))
        if (entry.path().extension() == ".json") {
            const auto manifest = Manifest::parse(analysis::readLocalJson(entry.path()));
            CHECK(knownPublicContent(manifest.sha256));
            CHECK(manifest.initial == "cold-load");
            ++scenarios;
        }
    CHECK(scenarios >= 16);
}
TEST_CASE("M16 local scenario metadata stays separate from redistributable CI fixtures") {
    const auto root=std::filesystem::path(MRR_TEST_COMPATIBILITY_ROOT);
    const auto suite=Json::parse(analysis::readLocalJson(root/"local-m16.json"));
    const auto paths=suite.at("tests").get<std::vector<std::string>>();
    REQUIRE(paths.size()==14); // Twelve initial exact revisions plus two held-out input sequences.
    for (const auto& path:paths) {
        CHECK(path.starts_with("local/scenarios/m16-"));
        const auto manifest=Manifest::parse(analysis::readLocalJson(root/path));
        CHECK_FALSE(knownPublicContent(manifest.sha256));
        CHECK(manifest.content.empty());
        CHECK_FALSE(manifest.captureImages);
        CHECK(manifest.bindings.empty());
        CHECK(manifest.references.empty());
        CHECK(manifest.gameProfile.empty());
        CHECK(manifest.backendCommit=="0aafd85789215e84e1e43415c07d4c88461b7899");
        for(unsigned stage=2;stage<6;++stage) CHECK_FALSE(manifest.required[stage]);
    }
    const auto ci=Json::parse(analysis::readLocalJson(root/"public-all.json"));
    for(const auto& path:ci.at("tests").get<std::vector<std::string>>()) CHECK_FALSE(path.starts_with("local/"));
}
TEST_CASE("Skipped preconditions export metadata without fabricating an empty captured recording") {
    Host host;
    auto manifest = scenario();
    manifest.required[4] = true;
    manifest.bindings = {{1, {}, "sprite", "robot"}};
    Runner runner;
    runner.start(manifest, host);
    REQUIRE(runner.report().outcome == Outcome::skipped);
    ExportPolicy policy;
    policy.includeObservations = true;
    policy.confirmedLocalData = true;
    const auto root = std::filesystem::absolute("out/m13-export-unit");
    std::filesystem::create_directories(root);
    CHECK_NOTHROW(exportRun(root, runner.report(), runner.recording(), nullptr, policy));
    CHECK_FALSE(std::filesystem::exists(root / runner.report().id / "recording.json"));
}
TEST_CASE("Semantic failure recipes stop at the first failing scenario checkpoint") {
    Host host;
    auto manifest = scenario();
    manifest.repeat = 1;
    manifest.bindings = {{1, {}, "sprite", "robot"}};
    host.fault = [](Frame &frame, unsigned) { frame.presented.front().transform.position.x += 3; };
    const auto failed = run(manifest, host);
    REQUIRE(failed.outcome == Outcome::failed);
    CHECK_FALSE(failed.firstDivergence);
    const auto copy = reproduction(manifest, failed);
    CHECK(copy.frameCount() == 2);
    CHECK(copy.checkpoints == std::vector<unsigned>{2});
    CHECK(failed.stages[5].status == Status::notTested);
}
TEST_CASE("Capture failure retains the native committed frame count and exact failing input prefix") {
    Host host;
    host.fault = [](Frame &frame, unsigned) {
        if (frame.backendFrame == 3)
            throw std::runtime_error("capture failed after real step");
    };
    const auto failed = run(scenario(), host);
    CHECK(failed.outcome == Outcome::failed);
    CHECK(failed.executed == 3);
    CHECK(failed.issues.back().frame == 3);
    CHECK(reproduction(scenario(), failed).frameCount() == 3);
}
TEST_CASE("Backend binary revisions keep independent evidence and cancellation cannot verify an incomplete scope") {
    Host host;
    const auto original = run(scenario(), host);
    Database database;
    updateCompatibility(database, original);
    auto changed = original;
    changed.id += "-new-backend";
    changed.backend.binaryDigest = "different-binary";
    changed.outcome = Outcome::blocked;
    for (auto &stage : changed.stages) {
        stage.status = Status::blocked;
        stage.scenarios.clear();
        stage.evidence.clear();
    }
    updateCompatibility(database, changed);
    REQUIRE(database.games().size() == 2);
    REQUIRE(database.find(original.system, original.sha256, original.backend));
    CHECK(database.find(original.system, original.sha256, original.backend)->stages[0].status == Status::verified);
    CHECK(database.find(changed.system, changed.sha256, changed.backend)->stages[0].status == Status::blocked);
    Runner runner;
    runner.start(scenario(), host);
    runner.advance(2);
    runner.cancel();
    CHECK(runner.report().stages[0].status == Status::partial);
    CHECK(runner.report().outcome == Outcome::cancelled);
}
TEST_CASE("A rendered native fallback cannot establish replacement-rendering compatibility") {
    Host host;
    host.hardware = true;
    host.fault = [](Frame &frame, unsigned) {
        frame.scene = false;
        frame.rendered = true;
        frame.fallback = true;
    };
    auto manifest = scenario();
    manifest.required[4] = true;
    manifest.bindings = {{1, {}, "sprite", "robot"}};
    manifest.allowSourceFallback = true;
    const auto report = run(manifest, host);
    CHECK(report.outcome == Outcome::blocked);
    CHECK(report.stages[4].status != Status::verified);
    CHECK(report.stages[5].status == Status::notTested);
}
TEST_CASE("Replay refuses a changed profile revision before comparing another cold load") {
    Host host;
    host.changeRevision = true;
    const auto report = run(scenario(), host);
    CHECK(report.outcome == Outcome::blocked);
    CHECK(report.executed == 4);
    CHECK(report.compared == 0);
    CHECK(report.issues.back().code == "replay.preconditions-changed");
}
TEST_CASE("Required bindings cannot point at absent sources or verify an untouched native world") {
    Host host;
    host.hardware = true;
    host.fault = [](Frame &frame, unsigned) { frame.rendered = true; };
    auto manifest = scenario();
    manifest.required[4] = manifest.required[5] = true;
    manifest.bindings = {{99, {}, "sprite", "robot"}};
    const auto missing = run(manifest, host);
    CHECK(missing.outcome == Outcome::failed);
    CHECK(std::ranges::any_of(missing.checkpoints.front().issues,
                              [](const auto &issue) { return issue.code == "replacement.source-missing"; }));
    CHECK(missing.stages[5].status != Status::verified);
    Host untouched;
    untouched.hardware = true;
    untouched.fault = [](Frame &frame, unsigned) {
        frame.rendered = true;
        frame.presented.front().kind = "native";
    };
    manifest.bindings = {{1, {}, "native", ""}};
    const auto native = run(manifest, untouched);
    CHECK(native.outcome == Outcome::blocked);
    CHECK(native.stages[4].status != Status::verified);
    CHECK(native.stages[5].status != Status::verified);
}

TEST_CASE("Partial raw extraction remains partial instead of becoming a verified capture") {
    Host host;
    host.fault=[](Frame &f,unsigned){f.extractionPartial=true;};
    auto m=scenario();m.required={true,true,false,false,false,false};
    Runner runner;runner.start(m,host);while(runner.running())runner.advance();
    CHECK(runner.report().outcome==Outcome::passed);
    CHECK(runner.report().stages[1].status==Status::partial);
    CHECK(runner.report().stages[5].status==Status::notTested);
}

TEST_CASE("Fix suggestions preserve ambiguity, exact revision scope and candidate state") {
    Host host;Report report=run(scenario(),host);report.id="unit-run";report.system="nes-ntsc";report.sha256=std::string(64,'a');report.scenario="local";
    report.limitations={"No exact-ROM game profile/semantic decoder; only raw observations"};
    Issue issue;issue.code="graphics.unsupported-commands";issue.summary="Partial capture";issue.frame=42;
    report.issues={issue,issue};
    const auto before=report.serialize();const auto candidates=suggestCorrections(report);
    REQUIRE(candidates.size()==2);CHECK(report.serialize()==before);
    for(const auto &candidate:candidates){CHECK(candidate.scope.find(report.sha256)!=std::string::npos);CHECK_FALSE(candidate.regressionRisk.empty());CHECK_FALSE(candidate.verification.empty());CHECK_FALSE(candidate.evidence.empty());}
    const auto json=Json::parse(serializeSuggestions(candidates));
    CHECK(json["suggestions"][0]["status"]=="candidate");
    CHECK(json["suggestions"][0]["rankingMeaning"]=="heuristic, not probability");
    report.issues.clear();report.limitations.clear();CHECK(suggestCorrections(report).empty());
}

TEST_CASE("Video-unavailable boot frames are executed but cannot verify original rendering") {
    Host boot;boot.fault=[](Frame &f,unsigned){f.videoAvailable=f.backendFrame>2;};
    auto m=scenario();m.required={true,false,false,false,false,false};m.checkpoints={4};
    const auto ready=run(m,boot);CHECK(ready.outcome==Outcome::passed);CHECK(ready.executed==8);
    Host blank;blank.fault=[](Frame &f,unsigned){f.videoAvailable=false;};
    const auto missing=run(m,blank);CHECK(missing.outcome==Outcome::blocked);CHECK(missing.stages[0].status!=Status::verified);
}
