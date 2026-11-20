#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <bit>
#include <algorithm>
#include <fstream>
#include <chrono>
#include <cstdlib>

using namespace mrr;
using namespace mrr::analysis;
namespace {
std::shared_ptr<Snapshot> snapshot(std::uint64_t frame, std::size_t bytes = 64, unsigned bank = 0) {
    auto s = std::make_shared<Snapshot>();
    s->context = {"test", "fixture", "hash", "revision", "deterministic"};
    s->frame = frame;
    s->regions.push_back({{"ram", 0xc000, bytes, bytes, bank, MemoryView::physical, MemoryAddressSpace::cpu},
                          0,
                          std::vector<std::byte>(bytes)});
    return s;
}
void put(Snapshot &s, unsigned at, std::uint64_t value, unsigned width = 1, ByteOrder order = ByteOrder::little) {
    for (unsigned i = 0; i < width; ++i)
        s.regions[0].bytes[at + (order == ByteOrder::little ? i : width - i - 1)] = std::byte(value >> (i * 8));
}
void finish(MemorySearch &search) {
    unsigned n{};
    while (!search.advance(7)) {
        REQUIRE(++n < 10000);
    }
}
SearchSpec spec(Encoding encoding = {}, unsigned size = 64) {
    return {"ram", 0, size, encoding.width, encoding, {}};
}
class FixtureCore final : public ICartridgeBackend {
  public:
    std::shared_ptr<Snapshot> memory = snapshot(1);
    CartridgeInfo info;
    InputState input;
    FixtureCore() {
        info.sha256 = memory->context.romHash;
    }
    EmulatorResult<> initialize() override {
        return {};
    }
    void shutdown() noexcept override {}
    EmulatorResult<> loadGame(std::string_view) override {
        return EmulatorError::unsupported;
    }
    EmulatorResult<> loadRom(const std::filesystem::path &) override {
        return EmulatorError::unsupported;
    }
    EmulatorResult<> unloadGame() override {
        return EmulatorError::unsupported;
    }
    EmulatorResult<> reset() override {
        memory = snapshot(0);
        return {};
    }
    EmulatorResult<> stepFrame(StepMode) override {
        ++memory->frame;
        auto x = std::to_integer<unsigned>(memory->regions[0].bytes[3]);
        put(*memory, 3, x + (input.right ? 1 : 0) - (input.left ? 1 : 0));
        return {};
    }
    EmulatorResult<> setInput(InputState value) override {
        input = value;
        return {};
    }
    EmulatorResult<> readMemory(std::string_view region, std::uint64_t at, std::span<std::byte> out) const override {
        try {
            std::ranges::copy(memory->view(region, at, out.size()), out.begin());
            return {};
        } catch (...) {
            return EmulatorError::invalidAddress;
        }
    }
    EmulatorResult<std::span<const MemoryRegion>> memoryRegions() const override {
        region_ = {
            "ram", 0xc000, 64, 64, memory->regions[0].identity.bank, MemoryView::physical, MemoryAddressSpace::cpu};
        return std::span(&region_, 1);
    }
    EmulatorResult<VideoFrame> videoFrame() const override {
        return VideoFrame{
            1, 1, 4, std::span(memory->regions[0].bytes).first(4), memory->frame, VideoBoundary::rendered};
    }
    SystemInformation systemInformation() const noexcept override {
        return {"fixture", 60, 1, Capability::memory | Capability::input | Capability::video};
    }
    EmulatorResult<std::uint64_t> frameNumber() const noexcept override {
        return memory->frame;
    }
    const CartridgeInfo *cartridge() const noexcept override {
        return &info;
    }
    bool paused() const noexcept override {
        return false;
    }
    bool selectSystem(std::string_view) noexcept override {
        return false;
    }

  private:
    mutable MemoryRegion region_;
};
} // namespace
TEST_CASE("Typed values preserve exact 64-bit integers, signs, endian and finite float/fixed encodings") {
    std::array<std::byte, 8> bytes;
    bytes.fill(std::byte{0xff});
    Encoding e;
    e.width = 8;
    const auto max = interpret(bytes, e);
    REQUIRE(max);
    CHECK(std::get<std::uint64_t>(*max) == UINT64_MAX);
    CHECK(compare(*max, parseValue("18446744073709551615", e)) == 0);
    CHECK(compare(*max, Value{UINT64_MAX - 1}) == 1);
    e.kind = ValueKind::signedInteger;
    CHECK(std::get<std::int64_t>(*interpret(bytes, e)) == -1);
    CHECK(compare(Value{std::int64_t(-1)}, Value{UINT64_MAX}) == -1);
    bytes = {std::byte{0x80}, std::byte{1}};
    e.width = 2;
    e.order = ByteOrder::big;
    CHECK(std::get<std::int64_t>(*interpret(bytes, e)) == -32767);
    e.order = ByteOrder::little;
    CHECK(std::get<std::int64_t>(*interpret(bytes, e)) == 384);
    e.kind = ValueKind::fixed;
    e.signedStorage = true;
    e.fractionalBits = 8;
    bytes[0] = std::byte{0x80};
    bytes[1] = std::byte{0xfe};
    CHECK(std::get<double>(*interpret(bytes, e)) == doctest::Approx(-1.5));
    e = {ValueKind::floating, 4};
    const auto bits = std::bit_cast<std::uint32_t>(1.25F);
    for (unsigned i = 0; i < 4; ++i)
        bytes[i] = std::byte(bits >> (i * 8));
    CHECK(std::get<double>(*interpret(bytes, e)) == 1.25);
    bytes.fill(std::byte{0xff});
    CHECK_FALSE(interpret(bytes, e));
    e = {ValueKind::bitfield, 1};
    e.mask = 0xc;
    e.shift = 2;
    bytes[0] = std::byte{0x0c};
    CHECK(std::get<std::uint64_t>(*interpret(bytes, e)) == 3);
    e.kind = ValueKind::boolean;
    CHECK(std::get<std::uint64_t>(*interpret(bytes, e)) == 1);
    e = {ValueKind::bytes, 2};
    CHECK(valueText(*interpret(bytes, e)) == "0cff");
    CHECK(compare(*interpret(bytes, e), parseValue("0cff", e)) == 0);
    CHECK_THROWS(parseValue("nan", Encoding{ValueKind::floating, 4}));
    CHECK_THROWS(validate(Encoding{ValueKind::floating, 3}));
    e = {};
    e.width = 0;
    CHECK_THROWS(validate(e));
    e.width = 1;
    e.scale = 0;
    CHECK_THROWS(validate(e));
}
TEST_CASE("Incremental scans refine unknown values against previous and original snapshots") {
    auto a = snapshot(1);
    put(*a, 8, 10);
    put(*a, 12, 20);
    put(*a, 16, 30);
    MemorySearch search;
    search.begin(a, spec());
    CHECK_FALSE(search.advance(1));
    CHECK(search.progress() < 1);
    finish(search);
    CHECK(search.count() == 64);
    auto b = std::make_shared<Snapshot>(*a);
    b->frame = 2;
    put(*b, 8, 14);
    put(*b, 12, 22);
    search.refine(b, {Predicate::increased});
    finish(search);
    CHECK(search.count() == 2);
    auto c = std::make_shared<Snapshot>(*b);
    c->frame = 3;
    put(*c, 8, 10);
    put(*c, 12, 21);
    search.refine(c, {Predicate::decreasedBy, Value{std::uint64_t(4)}});
    finish(search);
    REQUIRE(search.count() == 1);
    CHECK(search.offsets()[0] == 8);
    auto d = std::make_shared<Snapshot>(*c);
    d->frame = 4;
    search.refine(d, {Predicate::baselineEqual});
    finish(search);
    CHECK(search.count() == 1);
    CHECK(search.candidate(0).history.size() == 4);
    CHECK(search.candidate(0).region.base == 0xc000);
    search.refine(snapshot(5), {Predicate::changed});
    search.cancel();
    CHECK_FALSE(search.running());
    CHECK(search.count() == 1);
}
TEST_CASE("Exact, range, unchanged and nonmatching original filters keep boundaries safe") {
    auto a = snapshot(1, 16);
    for (unsigned i = 0; i < 16; ++i)
        put(*a, i, i);
    MemorySearch exact;
    exact.begin(a, spec({}, 16), {Predicate::range, Value{std::uint64_t(4)}, Value{std::uint64_t(6)}});
    finish(exact);
    CHECK(exact.count() == 3);
    auto b = std::make_shared<Snapshot>(*a);
    b->frame = 2;
    put(*b, 4, 1);
    exact.refine(b, {Predicate::unchanged});
    finish(exact);
    CHECK(exact.count() == 2);
    auto c = std::make_shared<Snapshot>(*b);
    c->frame = 3;
    put(*c, 5, 7);
    exact.refine(c, {Predicate::baselineDifferent});
    finish(exact);
    CHECK(exact.count() == 1);
    CHECK(exact.offsets()[0] == 5);
    MemorySearch last;
    last.begin(a, {"ram", 15, 1, 1, {}, {}}, {Predicate::equal, Value{std::uint64_t(15)}});
    finish(last);
    CHECK(last.count() == 1);
    CHECK_THROWS(last.begin(a, {"ram", 16, 1, 1, {}, {}}));
    CHECK_THROWS(a->view("ram", UINT64_MAX, 1));
}
TEST_CASE("Signed and big-endian unknown searches reject changed bank and ROM contexts") {
    auto a = snapshot(1);
    put(*a, 4, 0xfff0, 2, ByteOrder::big);
    Encoding e{ValueKind::signedInteger, 2};
    e.order = ByteOrder::big;
    MemorySearch search;
    search.begin(a, spec(e), {Predicate::equal, Value{std::int64_t(-16)}});
    finish(search);
    REQUIRE(search.count() == 1);
    auto b = std::make_shared<Snapshot>(*a);
    b->frame = 2;
    put(*b, 4, 0xfff8, 2, ByteOrder::big);
    search.refine(b, {Predicate::increasedBy, Value{std::uint64_t(8)}});
    finish(search);
    CHECK(search.count() == 1);
    auto bank = std::make_shared<Snapshot>(*b);
    bank->frame = 3;
    bank->regions[0].identity.bank = 1;
    CHECK_THROWS(search.refine(bank, {Predicate::changed}));
    auto other = std::make_shared<Snapshot>(*b);
    other->frame = 3;
    other->context.romHash = "other";
    CHECK_THROWS(search.refine(other, {Predicate::changed}));
    CHECK_THROWS(search.refine(b, {}));
    CHECK(search.count() == 1);
}
TEST_CASE("Search and observation budgets report truncation, cancellation and bounded history") {
    Limits limits;
    limits.candidates = 2;
    MemorySearch search(limits);
    auto a = snapshot(1);
    search.begin(a, spec());
    finish(search);
    CHECK(search.truncated());
    CHECK(search.count() == 2);
    CHECK_FALSE(search.candidate(0).contradictions.empty());
    CHECK(search.advance(100000));
    search.begin(a, spec());
    CHECK_THROWS(search.advance(100000));
    search.cancel();
    CHECK_FALSE(search.running());
    limits.history = 2;
    limits.historyBytes = 128;
    Experiment experiment(limits);
    for (unsigned i = 1; i <= 5; ++i)
        experiment.append({snapshot(i), {}, Action::still, "bounded"});
    CHECK(experiment.observations().size() == 2);
    CHECK(experiment.evictions() == 3);
    CHECK(experiment.bytes() == 128);
}
TEST_CASE("Labeled experiments rank reversible coordinates without automatically verifying semantics") {
    auto a = snapshot(1);
    MemorySearch search;
    search.begin(a, spec());
    finish(search);
    Experiment experiment;
    const std::array actions{Action::still, Action::right, Action::left, Action::still,
                             Action::right, Action::left,  Action::still};
    unsigned x = 10;
    for (unsigned i = 0; i < actions.size(); ++i) {
        auto s = snapshot(i + 1);
        if (actions[i] == Action::right)
            x += 3;
        if (actions[i] == Action::left)
            x -= 3;
        put(*s, 19, x);
        put(*s, 20, i);
        experiment.append({s, {}, actions[i], "controlled trial"});
    }
    const auto ranked = rank(search, experiment, Meaning::horizontal);
    REQUIRE(!ranked.empty());
    CHECK(ranked[0].offset == 19);
    CHECK(ranked[0].review == Review::inferred);
    CHECK_FALSE(ranked[0].evidence.empty());
    Candidate accepted = ranked[0];
    CHECK_THROWS(review(accepted, Review::userVerified, ""));
    review(accepted, Review::userVerified, "Repeated movement, graphics alignment checked");
    CHECK(accepted.review == Review::userVerified);
    CHECK_THROWS(review(accepted, Review::automaticallyValidated, "user claim"));
}
TEST_CASE("Pointer chains apply explicit console masks and bases and reject loops or invalid targets") {
    auto s = snapshot(1);
    put(*s, 0, 0x80000010, 4);
    put(*s, 16, 0x80000020, 4);
    PointerStep step;
    step.addressMask = 0x1fffffff;
    step.targetRegion = "ram";
    std::array steps{step, step};
    const auto followed = follow(*s, {"ram", 0, {}}, steps);
    REQUIRE(followed.location);
    CHECK(followed.location->offset == 32);
    CHECK(followed.path.size() == 3);
    put(*s, 16, 0x80000000, 4);
    CHECK_FALSE(follow(*s, {"ram", 0, {}}, steps).location);
    put(*s, 16, 0xffffffff, 4);
    CHECK_FALSE(follow(*s, {"ram", 0, {}}, steps).location);
    CHECK_FALSE(follow(*s, {"ram", 0, {}}, steps, 1).location);
    put(*s, 16, 0x80000020, 4);
    const auto found = pointerCandidates(*s, {"ram", 0, 32, 4, {}, {}}, {"ram", 32, {}}, step);
    REQUIRE(found.size() == 1);
    CHECK(found[0].offset == 16);
}
TEST_CASE("Repeated candidate spacing proposes strides without inventing verified arrays") {
    auto s = snapshot(1, 256);
    const std::array<std::uint64_t, 5> offsets{16, 40, 64, 88, 112};
    const auto found = discoverStrides(*s, "ram", offsets, 2, 64);
    REQUIRE(!found.empty());
    CHECK(found.front().layout.stride == 24);
    CHECK(found.front().layout.count == 5);
    CHECK(found.front().layout.review == Review::candidate);
    auto layout = found.front().layout;
    layout.fields = {{"id", 0, {}}, {"x", 1, {}}, {"y", 2, {}}, {"active", 3, {}}};
    layout.identityField = "id";
    layout.activeField = "active";
    for (unsigned i = 0; i < 5; ++i) {
        put(*s, 16 + i * 24, i + 1);
        put(*s, 17 + i * 24, 10 + i);
        put(*s, 19 + i * 24, 1);
    }
    auto objects = inspectArray(*s, layout);
    CHECK_FALSE(objects[0].verifiedId);
    layout.review = Review::userVerified;
    objects = inspectArray(*s, layout);
    CHECK(objects[0].verifiedId == 1);
    CHECK(objects[4].position.x == 14);
    layout.count = 257;
    CHECK_THROWS(inspectArray(*s, layout));
    layout.count = 5;
    layout.fields[0].offset = 24;
    CHECK_THROWS(inspectArray(*s, layout));
}
TEST_CASE("Tracking handles disappear, reappear, ambiguity and verified identity independently of slots") {
    ObjectTracker tracker;
    ObjectObservation a;
    a.position = {0, 0, 0};
    a.source = "slot0";
    a.verifiedId = 7;
    a.review = Review::userVerified;
    tracker.update(1, std::span(&a, 1));
    const auto id = tracker.tracks()[0].id;
    a.source = "slot9";
    a.position.x = 10;
    tracker.update(2, std::span(&a, 1));
    CHECK(tracker.tracks().size() == 1);
    CHECK(tracker.tracks()[0].id == id);
    tracker.update(3, {});
    tracker.update(4, std::span(&a, 1));
    CHECK(tracker.tracks().size() == 1);
    tracker.update(5, {}, 3, 0);
    CHECK(tracker.tracks()[0].removed);
    tracker.update(6, std::span(&a, 1));
    CHECK(tracker.tracks().size() == 2);
    tracker.clear();
    a.verifiedId.reset();
    a.source = "";
    ObjectObservation b = a;
    b.position.x = -1;
    a.position.x = 1;
    std::array pair{a, b};
    tracker.update(1, pair);
    a.position.x = 0;
    tracker.update(2, std::span(&a, 1));
    CHECK(tracker.tracks().back().ambiguous);
    CHECK_THROWS(tracker.update(2, {}));
}
TEST_CASE("Graphics associations preserve coordinate spaces and report multiple matches") {
    ObjectTracker tracker;
    ObjectObservation object;
    object.position = {2, 3, 0};
    tracker.update(1, std::span(&object, 1));
    GraphicsReference g;
    g.identity = "g1";
    g.position = {2, 3, 0};
    g.space = CoordinateSpace::screen;
    CHECK(associate(tracker.tracks(), std::span(&g, 1), CoordinateSpace::world)[0].graphics.empty());
    g.space = CoordinateSpace::world;
    auto g2 = g;
    g2.identity = "g2";
    const std::array refs{g, g2};
    const auto linked = associate(tracker.tracks(), refs, CoordinateSpace::world);
    CHECK(linked[0].ambiguous);
    CHECK(linked[0].review == Review::inferred);
    g.space = g2.space = CoordinateSpace::screen;
    g.kind = g2.kind = GraphicsReference::Kind::sprite;
    const std::array sprites{g, g2};
    const std::array<std::string, 2> ids{"g1", "g2"};
    CHECK(groupSprites(sprites, ids, 4, "authored").size() == 1);
}
TEST_CASE("Animation timelines detect repeated patterns and one-shot returns with inferred confidence") {
    const std::array<AnimationTransition, 4> sequence{
        {{1, "walk", "a", "right"}, {3, "walk", "b", "right"}, {5, "walk", "a", "right"}, {7, "walk", "b", "right"}}};
    const auto loop = analyzeAnimation(sequence);
    CHECK(loop.period == 2);
    CHECK(loop.review == Review::inferred);
    const std::array<AnimationTransition, 3> shot{
        {{1, "idle", "a", "still"}, {2, "attack", "b", "attack"}, {5, "idle", "a", "still"}}};
    CHECK(analyzeAnimation(shot).oneShot);
}
TEST_CASE("Candidate and recording JSON round trips preserve evidence and avoid embedding memory by default") {
    auto s = snapshot(1);
    put(*s, 3, 23);
    MemorySearch search;
    search.begin(s, spec(), {Predicate::equal, Value{std::uint64_t(23)}});
    finish(search);
    auto c = search.candidate(0);
    review(c, Review::userVerified, "Independent controlled observation");
    const auto candidates = parseCandidates(serializeCandidates(std::span(&c, 1)));
    REQUIRE(candidates.size() == 1);
    CHECK(candidates[0].offset == 3);
    CHECK(candidates[0].notes == c.notes);
    Recording recording;
    recording.id = "test";
    recording.context = s->context;
    recording.initialState = "reset";
    recording.resetAnchored = true;
    recording.selections = {{"ram", 0, 64, {}}};
    recording.append({s, {.right = true}, Action::right, "trial"});
    const auto publicText = serializeRecording(recording);
    CHECK(publicText.find("\"bytes\"") == std::string::npos);
    const auto referencesOnly = parseRecording(publicText);
    CHECK(referencesOnly.frames[0].snapshot->regions[0].bytes.empty());
    CHECK(compareRecordings(recording, referencesOnly).equal);
    CHECK_THROWS(referencesOnly.frames[0].snapshot->view("ram", 0, 1));
    const auto withBytes = parseRecording(serializeRecording(recording, {true}));
    CHECK(withBytes.frames[0].snapshot->regions[0].bytes == s->regions[0].bytes);
    CHECK(compareRecordings(recording, withBytes).equal);
    auto changed = std::make_shared<Snapshot>(*s);
    put(*changed, 3, 24);
    Recording other = recording;
    other.frames[0].snapshot = changed;
    CHECK_FALSE(compareRecordings(recording, other).equal);
    CHECK_THROWS(parseRecording("{\"version\":1,\"version\":2}"));
    CHECK_THROWS(parseCandidates("{\"format\":\"wrong\"}"));
    Recording bounded;
    bounded.context = s->context;
    bounded.frameBudget = 1;
    bounded.append({s});
    auto next = std::make_shared<Snapshot>(*s);
    next->frame = 2;
    CHECK_THROWS(bounded.append({next}));
}
TEST_CASE("Reset replay compares actual outputs and refuses missing anchors or changed identities") {
    FixtureCore core;
    REQUIRE(std::holds_alternative<std::monostate>(core.reset()));
    Recording recording;
    recording.context = core.memory->context;
    recording.initialState = "reset";
    recording.resetAnchored = true;
    const std::array selections{Selection{"ram", 0, 16, {}}};
    for (unsigned i = 0; i < 6; ++i) {
        InputState input;
        input.right = i < 4;
        input.left = i >= 4;
        core.setInput(input);
        core.stepFrame(StepMode::running);
        recording.append({std::make_shared<Snapshot>(capture(core, recording.context, selections)), input,
                          Action::right, "fixture"});
    }
    const auto replay = resetAndReplay(core, recording.context, recording);
    CHECK(replay.equal);
    CHECK(replay.compared == 6);
    const auto saved = parseRecording(serializeRecording(recording));
    CHECK(resetAndReplay(core, recording.context, saved).equal);
    auto incompatible = recording.context;
    incompatible.revision = "other";
    CHECK_FALSE(resetAndReplay(core, incompatible, recording).equal);
    auto noAnchor = recording;
    noAnchor.resetAnchored = false;
    CHECK_FALSE(resetAndReplay(core, recording.context, noAnchor).equal);
    unsigned steps{};
    CHECK_FALSE(resetAndReplay(core, recording.context, recording, [&] { return ++steps > 2; }).equal);
    auto mismatch = recording;
    mismatch.frames[2].input.right = false;
    CHECK_FALSE(resetAndReplay(core, recording.context, mismatch).equal);
}
TEST_CASE("Declarative mapped arrays and composite animation rules emit state without writes") {
    FixtureCore core;
    put(*core.memory, 0, 11);
    put(*core.memory, 8, 12);
    put(*core.memory, 3, 5);
    put(*core.memory, 11, 20);
    put(*core.memory, 4, 3);
    put(*core.memory, 12, 2);
    Candidate x;
    x.context = core.memory->context;
    x.region = core.memory->regions[0].identity;
    x.offset = 3;
    x.review = Review::userVerified;
    x.notes = "Reviewed movement";
    DecoderProgram program;
    program.complete = true;
    ObjectRule object;
    object.name = "actors";
    object.type = ObjectType::enemy;
    object.count = 2;
    object.stride = 8;
    object.review = Review::userVerified;
    object.evidence = "Reviewed array";
    object.fields["x"] = mapping(x);
    object.fields["y"] = constant(1);
    auto id = x;
    id.offset = 0;
    object.fields["id"] = mapping(id);
    auto health = x;
    health.offset = 4;
    object.fields["health"] = mapping(health);
    AnimationRule animation;
    animation.clip = "walk";
    animation.action = ActorAction::walk;
    animation.when = {{"health", ConditionOp::greater, Value{std::uint64_t(0)}},
                      {"x", ConditionOp::greaterEqual, Value{std::uint64_t(5)}}};
    object.animations.push_back(animation);
    program.objects.push_back(object);
    DecoderMemory memory{std::string(declarativeDecoderId), "ram", 0, 1, 1};
    memory.rules = serializeProgram(program);
    const auto bytesBefore = core.memory->regions[0].bytes;
    DeclarativeDecoder decoder(core, core.memory->context, memory);
    const auto frame = decoder.decode();
    REQUIRE(frame);
    REQUIRE(frame->objects.size() == 2);
    CHECK(frame->objects[0].id == 11);
    CHECK(frame->objects[1].id == 12);
    CHECK(frame->objects[0].transform.position.x == 5);
    CHECK(frame->objects[1].actor->health == 2);
    CHECK(frame->objects[0].animation->clip == "walk");
    CHECK(core.memory->regions[0].bytes == bytesBefore);
    core.memory->frame = 2;
    put(*core.memory, 3, 7);
    CHECK(decoder.decode()->objects[0].transform.position.x == 7);
    program.complete = false;
    memory.rules = serializeProgram(program);
    DeclarativeDecoder incomplete(core, core.memory->context, memory);
    CHECK_FALSE(incomplete.decode());
    CHECK(incomplete.status() == DecodeStatus::incompatible);
    program.complete = true;
    program.objects[0].fields["x"].location.offset = UINT64_MAX;
    CHECK_THROWS(parseProgram(serializeProgram(program)));
    program.objects[0].fields["x"].location.offset = 63;
    memory.rules = serializeProgram(program);
    DeclarativeDecoder outOfBounds(core, core.memory->context, memory);
    CHECK_FALSE(outOfBounds.decode());
    program.objects[0].fields["x"].location.offset = 3;
    program.objects[0].review = Review::inferred;
    CHECK_THROWS(parseProgram(serializeProgram(program)));
    program.objects[0].review = Review::userVerified;
    program.objects[0].count = 257;
    CHECK_THROWS(parseProgram(serializeProgram(program)));
}
TEST_CASE("Studio scalar imports require explicit domain mapping and preserve external review origins") {
    const std::string document =
        R"json({"schemaVersion":"1.2","game":{"title":"Original contract fixture","system":"nes","romSha256":"0000000000000000000000000000000000000000000000000000000000000000","synthetic":false},"source":{"sessionId":"acde028c-bb5c-4db6-8083-4b3e6c670c65","emulator":{"adapterId":"fixture","name":"fixture","version":"1"}},"symbols":{"player.x":{"domain":"fixture.work","address":"0x8032","addressSpace":"domainOffset","dataType":"uint16","endianness":"little","validationStatus":"verified","reviewNotes":"Two trials","evidence":[{"code":"movement","sessionId":"f143d4ab-f6e7-4573-a9b2-75511cdcf815","captureSequences":[1,2],"detail":"Independent repeat"}]}}})json";
    Context context{"ares", "nes-ntsc", std::string(64, '0'), "v148", "test"};
    const std::array maps{DomainMapping{"fixture.work", "cpu-ram", 0x8000, 0, 2048, {}, {}}};
    const auto imported = importStudio(document, maps, context);
    REQUIRE(imported.candidates.size() == 1);
    CHECK(imported.candidates[0].offset == 0x32);
    CHECK(imported.candidates[0].review == Review::inferred);
    CHECK(exportStudio(imported) == document);
    CHECK(std::ranges::any_of(imported.candidates[0].evidence, [](const auto &s) {
        return s.find("f143d4ab-f6e7-4573-a9b2-75511cdcf815") != std::string::npos;
    }));
    CHECK(importStudio(document, {}, context).candidates.empty());
    context.romHash = std::string(64, '1');
    CHECK(importStudio(document, maps, context).candidates.empty());
}
TEST_CASE("Authoring exports and reloads ordinary game profiles and rolls back invalid replacements") {
    const auto parent = std::filesystem::absolute("out");
    std::filesystem::create_directories(parent);
    const auto root =
        parent / ("analysis-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(root / "systems");
    struct Cleanup {
        std::filesystem::path root, parent;
        ~Cleanup() {
            if (root.parent_path() == parent && root.filename().string().starts_with("analysis-test-")) {
                std::error_code ignored;
                std::filesystem::remove_all(root, ignored);
            }
        }
    } cleanup{root, parent};
    std::filesystem::copy_file(std::filesystem::path(MRR_TEST_PROFILES) / "systems/nes-ntsc.json",
                               root / "systems/nes-ntsc.json");
    Context context{"ares", "nes-ntsc", std::string(64, '0'), "v148", "test"};
    Candidate x;
    x.context = context;
    x.region.id = "cpu-ram";
    x.region.extent = 2048;
    x.offset = 10;
    review(x, Review::userVerified, "Reviewed repeated movement and alignment");
    DecoderProgram program;
    program.complete = true;
    ObjectRule object;
    object.name = "pilot";
    object.type = ObjectType::player;
    object.actor = ActorKind::player;
    object.review = Review::userVerified;
    object.evidence = "Reviewed object";
    object.fields = {{"x", mapping(x)}, {"y", constant(1)}};
    program.objects.push_back(object);
    const auto bundle = authorProfile(program, context, "test-authored", "Original authored profile");
    CHECK_NOTHROW(exportProfile(root, bundle));
    ProfileManager manager(root);
    const auto match = manager.matchRom("nes-ntsc", "ares", context.romHash, "test-authored");
    REQUIRE(match);
    CHECK(match->decoder.id == declarativeDecoderId);
    CHECK_FALSE(match->decoder.rules.empty());
    CHECK(manager.prepare("test-authored-visual"));
    std::filesystem::create_directories(root / "assets");
    std::filesystem::copy_file(std::filesystem::path(MRR_TEST_PROFILES) / "assets/barricade.mesh.json",
                               root / "assets/barricade.mesh.json");
    const std::array assigned{AssetAssignment{1, "mesh", "assets/barricade.mesh.json", "", 1, {}}};
    const auto custom = assignAssets(bundle, assigned);
    CHECK_NOTHROW(exportProfile(root, custom));
    CHECK(manager.prepare("test-authored-visual")->assets.contains("authored-asset-1"));
    const auto game = readLocalJson(root / "games/test-authored.json");
    auto bad = bundle;
    const auto position = bad.visualJson.find("\"robots\"");
    REQUIRE(position != std::string::npos);
    bad.visualJson.replace(position, 8, "\"missing\"");
    CHECK_THROWS(exportProfile(root, bad));
    CHECK(readLocalJson(root / "games/test-authored.json") == game);
    CHECK_THROWS(writeLocalJson(root, "../escape.json", "{}"));
    CHECK_THROWS(writeLocalJson(root, "bad.json", "{\"x\":1,\"x\":2}"));
    writeLocalJson(root, "good.json", "{\"valid\":true}");
    std::error_code error;
    std::filesystem::create_hard_link(root / "good.json", root / "linked.json", error);
    if (!error)
        CHECK_THROWS(writeLocalJson(root, "good.json", "{}"));
    CHECK(readLocalJson(root / "good.json") == "{\"valid\":true}");
}

TEST_CASE("Optional actual RAM Studio export losslessly round trips without linking its implementation") {
#ifdef _WIN32
    std::array<char, 32768> path{};
    std::size_t length{};
    getenv_s(&length, path.data(), path.size(), "MRR_STUDIO_SAMPLE");
    if (!length)
        return;
    const auto *source = path.data();
#else
    const auto *source = std::getenv("MRR_STUDIO_SAMPLE");
    if (!source)
        return;
#endif
    const auto document = readLocalJson(std::filesystem::path(source));
    Context context{"ares", "nes-ntsc", std::string(64, '0'), "v148", "interop-test"};
    const auto imported = importStudio(document, {}, context);
    CHECK(imported.originalJson == document);
    CHECK_FALSE(imported.issues.empty());
    const auto roundtrip = exportStudio(imported);
    CHECK(roundtrip == document);
    std::filesystem::create_directories("out/m11-interop");
    writeLocalJson(std::filesystem::absolute("out/m11-interop"), "studio-roundtrip.json", roundtrip);
}
TEST_CASE("Graphics motion scoring is bounded evidence and ambiguous bank reads fail") {
    MemorySearch search;
    Experiment experiment;
    std::shared_ptr<Snapshot> current;
    for (unsigned i = 0; i < 6; ++i) {
        current = snapshot(i + 1);
        put(*current, 3, i * i);
        GraphicsReference g;
        g.identity = "sprite/0";
        g.position = {float(i * i), 0, 0};
        experiment.append({current, {}, i % 2 ? Action::right : Action::still, "original unit fixture", {g}});
    }
    search.begin(current, spec(), {Predicate::equal, Value{std::uint64_t(25)}});
    finish(search);
    RankWeights without;
    without.graphics = 0;
    const auto base = rank(search, experiment, Meaning::horizontal, without);
    const auto scored = rank(search, experiment, Meaning::horizontal);
    REQUIRE(base.size() == 1);
    REQUIRE(scored.size() == 1);
    CHECK(scored.front().score == doctest::Approx(base.front().score + 2));
    auto ambiguous = *current;
    ambiguous.regions.push_back(ambiguous.regions.front());
    ambiguous.regions.back().identity.bank = 1;
    CHECK_THROWS(ambiguous.view("ram", 3, 1));
    CHECK_NOTHROW(ambiguous.view("ram", 3, 1, 1));
    Limits limits;
    limits.historyBytes = 1;
    MemorySearch bounded(limits);
    CHECK_THROWS(bounded.begin(current, spec()));
    Recording recording;
    recording.context = current->context;
    recording.byteBudget = 1;
    CHECK_THROWS(recording.append({current}));
}

TEST_CASE("Automatic alignment requires changing independent held-out frames and exposes contradictions") {
    auto initial = snapshot(1);
    MemorySearch search;
    search.begin(initial, spec());
    finish(search);
    auto candidate = search.candidate(3);
    std::vector<AlignmentSample> heldOut;
    for (unsigned i = 0; i < 4; ++i) {
        auto s = snapshot(i + 2);
        put(*s, 3, i + 7);
        heldOut.push_back({s, std::uint64_t(i + 7), "Independent original fixture reference"});
    }
    CHECK(validateAlignment(candidate, heldOut).passed);
    CHECK(candidate.review == Review::automaticallyValidated);
    heldOut.back().expected = std::uint64_t(99);
    CHECK_FALSE(validateAlignment(candidate, heldOut).passed);
    CHECK(candidate.review == Review::inferred);
    CHECK_FALSE(candidate.contradictions.empty());
    heldOut.resize(1);
    CHECK_FALSE(validateAlignment(candidate, heldOut).passed);
}

TEST_CASE("Authored animation loop override clamps one-shot frames while preserving native defaults") {
    SpriteClip clip;
    clip.loop = true;
    clip.directions = {SpriteTrack{{{1, 100}, {2, 100}}, false, false}};
    CHECK(animationFrame(clip, 0, .25) == 1);
    CHECK(animationFrame(clip, 0, .25, false) == 2);
    clip.loop = false;
    CHECK(animationFrame(clip, 0, .25) == 2);
    CHECK(animationFrame(clip, 0, .25, true) == 1);
}

TEST_CASE("Malformed scalar queries and integer overflow fail before scanning or decoding") {
    auto s = snapshot(1);
    MemorySearch search;
    CHECK_THROWS(search.begin(s, spec(), {Predicate::equal, std::vector<std::byte>{std::byte{1}}}));
    auto text = serializeProgram(DecoderProgram{});
    const auto at = text.find("4096");
    REQUIRE(at != std::string::npos);
    text.replace(at, 4, "4294971392");
    CHECK_THROWS(parseProgram(text));
}

TEST_CASE("Geometry descriptors preserve local topology across index reorder and world movement") {
    Graphics3DFrame frame;
    GeometryDraw draw;
    draw.visible = true;
    draw.geometry = "original-quad";
    draw.mesh.vertices.resize(4);
    draw.mesh.vertices[0].position = {0, 0, 0};
    draw.mesh.vertices[1].position = {1, 0, 0};
    draw.mesh.vertices[2].position = {1, 1, 0};
    draw.mesh.vertices[3].position = {0, 1, 0};
    draw.mesh.indices = {0, 1, 2, 0, 2, 3};
    frame.draws.push_back(draw);
    const auto first = references(frame).front().shapeSignature;
    frame.draws[0].model.position = {2, 4, 8};
    frame.draws[0].mesh.indices = {3, 2, 0, 2, 1, 0};
    CHECK(references(frame).front().shapeSignature == first);
    frame.draws[0].mesh.indices = {0, 1, 3, 1, 2, 3};
    CHECK(references(frame).front().shapeSignature != first);
}
