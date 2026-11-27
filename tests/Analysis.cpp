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
namespace {
std::pair<Graphics3DFrame,ProjectionModelRule> modelFixture() {
    ProjectionModelRule rule;rule.programCounter=0x80001000;rule.review=Review::automaticallyValidated;
    rule.evidence="Original synthetic two-cell depth-varying model with independently specified screen coordinates";
    rule.axes={0,1};rule.grid={3,2};rule.minimum={0,0};rule.step=100;rule.scale=.01F;
    Graphics3DFrame raw;raw.protocol="PS1 GP0 / GTE";raw.sourceFrame=10;raw.commandStreamComplete=true;
    auto evidence=std::make_shared<SourceProjectionEvidence>();evidence->sourceFrame=10;
    for(unsigned cell=0;cell<2;++cell) {
        SourceProjectionCandidate c;c.observationFrame=9;c.age=1;c.primitive=cell;c.vertexCount=4;
        c.programCounter.fill(rule.programCounter);
        c.transform={4096,0,4096,0,4096,0,0,1000,160U<<16,120U<<16,100};
        SourcePrimitive p;p.kind=SourcePrimitiveKind::quad;p.order=cell;p.vertexCount=4;p.textured=true;
        p.pageTexture="original-page";p.rawTexture=true;
        // z=0 at the first row and z=1000 at the second: camera check must use actual depth.
        for(unsigned v=0;v<4;++v) {
            c.input[v]={float((cell+(v&1))*100),float((v>>1)*100),float((v>>1)*1000)};
            p.positions[v]={160+c.input[v].x*100/(1000+c.input[v].z),120+c.input[v].y*100/(1000+c.input[v].z)};
            p.uv[v]={float((cell+(v&1))*50),float((v>>1)*100)};
        }
        raw.primitives.push_back(p);evidence->candidates.push_back(c);
    }
    raw.sourceProjection=evidence;raw.sourcePages.push_back({"original-page",{256,256,std::vector<std::uint8_t>(256*256*4,255)}});
    return {raw,rule};
}
}
TEST_CASE("M16 reviewed source model derives depth and camera without promoting game-world or entity evidence") {
    auto [raw,rule]=modelFixture();const auto result=reconstructProjectionModel(raw,rule);
    REQUIRE(result->modelQualification);CHECK(result->confidence==GraphicsConfidence::partial);CHECK(usableGeometry(*result));
    CHECK(result->modelQualification->primitives==2);CHECK(result->modelQualification->gridVertices==6);
    CHECK(result->modelQualification->maximumProjectionError<.001F);
    REQUIRE(result->draws.size()==1);const auto& draw=result->draws.front();
    CHECK(draw.space==CoordinateSpace::model);CHECK(draw.provenance==GraphicsProvenance::profile);
    CHECK(draw.mesh.vertices.size()==8);CHECK(draw.mesh.indices.size()==12);CHECK(draw.bounds.max.z==10);
    FixtureCore core;core.memory->frame=10;core.info.sha256=core.memory->context.romHash;
    DecoderProgram program;program.complete=true;program.existingGeometry=true;program.camera.existing=true;
    program.projectionModel=rule;ObjectRule object;object.graphicsSource=1;object.review=Review::automaticallyValidated;
    object.evidence=rule.evidence;object.fields={{"x",constant(0)},{"y",constant(0)},{"z",constant(0)}};program.objects={object};
    DecoderMemory memory{std::string(declarativeDecoderId),"ram",0,64,1};memory.rules=serializeProgram(program);
    CHECK(parseProgram(memory.rules).projectionModel->programCounter==rule.programCounter);
    DeclarativeDecoder decoder(core,core.memory->context,memory);decoder.graphics(std::make_shared<Graphics3DFrame>(raw));
    const auto frame=decoder.decode();INFO(decoder.diagnostic());REQUIRE(frame);CHECK(frame->geometry->modelQualification.has_value());
    CHECK_FALSE(decoder.observedIdentity(1));CHECK(frame->objects.front().mesh.has_value());
    CHECK_FALSE(frame->objects.front().actor);CHECK_FALSE(frame->objects.front().animation);
    for(auto& p:raw.primitives) {
        p.nativeState[10]=240;
        for(auto& point:p.positions)point.y+=240;
    }
    const auto backBuffer=reconstructProjectionModel(raw,rule);
    CHECK(backBuffer->modelQualification->maximumProjectionError<.001F);
    CHECK(backBuffer->draws.front().mesh.vertices.front().position==draw.mesh.vertices.front().position);
    raw.dropped=1;decoder.graphics(std::make_shared<Graphics3DFrame>(raw));CHECK_FALSE(decoder.decode());
    CHECK(decoder.status()==DecodeStatus::waiting);
    raw.dropped=0;decoder.graphics(std::make_shared<Graphics3DFrame>(raw));
    CHECK(decoder.decode().has_value());CHECK(decoder.status()==DecodeStatus::ready);
}
TEST_CASE("M16 source model rejects missing or contradictory geometry and unsupported projection contracts") {
    for(unsigned fault=0;fault<16;++fault) {
        auto [raw,rule]=modelFixture();auto evidence=std::make_shared<SourceProjectionEvidence>(*raw.sourceProjection);raw.sourceProjection=evidence;
        if(fault==0)evidence->candidates.pop_back();
        if(fault==1)evidence->candidates.push_back(evidence->candidates.front());
        if(fault==2)evidence->candidates.back().transform[5]=1;
        if(fault==3)evidence->candidates.back().input[0].z=1;
        if(fault==4)raw.primitives.back().pageTexture="missing";
        if(fault==5)evidence->candidates.back().programCounter[0]++;
        if(fault==6)evidence->candidates.back().age=0;
        if(fault==7)evidence->incompleteCaptures=1;
        if(fault==8)raw.sourcePages.front().image.width=8;
        if(fault==9)for(auto& c:evidence->candidates)c.transform[8]+=65536;
        if(fault==10)for(auto& c:evidence->candidates)c.transform[0]=2048;
        if(fault==11)raw.primitives.front().positions[0].x+=3;
        if(fault==12)raw.commandStreamComplete=false;
        if(fault==13)raw.primitives.front().semiTransparent=true;
        if(fault==14)evidence->candidates.front().observationFrame=8;
        if(fault==15) {
            raw.primitives.back().nativeState[10]=240;
            for(auto& p:raw.primitives.back().positions)p.y+=240;
        }
        INFO(fault);CHECK_THROWS(reconstructProjectionModel(raw,rule));
    }
    auto [raw,rule]=modelFixture();
    for(unsigned fault=0;fault<7;++fault) {
        auto invalid=rule;
        if(fault==0)invalid.version=2;if(fault==1)invalid.axes={0,0};if(fault==2)invalid.grid={64,64};
        if(fault==3)invalid.age=5;if(fault==4)invalid.review=Review::inferred;
        if(fault==5)invalid.evidence.clear();if(fault==6)invalid.scale=0;
        CHECK_THROWS(validateProjectionModel(invalid,true));
    }
}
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
TEST_CASE("M16 association protects verified identity from an unlabelled nearby observation") {
    ObjectTracker tracker;
    ObjectObservation known;
    known.verifiedId = 7;
    known.source = "verified-player";
    known.position = {0, 0, 0};
    tracker.update(1, std::span(&known, 1));
    const auto id = tracker.tracks()[0].id;
    auto unknown = known;
    unknown.verifiedId.reset();
    unknown.source = "nearby-effect";
    known.position.x = 10;
    std::array observations{unknown, known};
    tracker.update(2, observations, 20);
    const auto current = std::ranges::find(tracker.tracks(), id, &Track::id);
    REQUIRE(current != tracker.tracks().end());
    CHECK(current->object.verifiedId == 7);
    CHECK(current->object.source == "verified-player");
    CHECK(current->object.position.x == 10);
}
TEST_CASE("M16 association is independent of observation iteration order") {
    ObjectObservation a, b;
    a.source = "left";
    b.source = "right";
    b.position.x = 10;
    std::array initial{a, b};
    ObjectTracker forward, reverse;
    forward.update(1, initial, 12);
    reverse.update(1, initial, 12);
    a.position.x = 6;
    b.position.x = 9;
    std::array current{a, b}, reordered{b, a};
    forward.update(2, current, 12);
    reverse.update(2, reordered, 12);
    for (const auto& t : forward.tracks()) {
        const auto peer = std::ranges::find(reverse.tracks(), t.id, &Track::id);
        REQUIRE(peer != reverse.tracks().end());
        CHECK(t.object.source == peer->object.source);
        CHECK(t.object.position.x == peer->object.position.x);
    }
    CHECK(forward.tracks()[0].object.source == "left");
    CHECK(forward.tracks()[1].object.source == "right");
}
TEST_CASE("M16 a contested stronger edge cannot be claimed through a weaker competing edge") {
    ObjectObservation left,right;
    left.source="old-left";right.source="old-right";right.position.x=4;
    std::array initial{left,right};
    ObjectObservation a,b,c;
    a.source="a";a.position.x=-1;
    b.source="b";b.position.x=1;
    c.source="c";c.position.x=2;
    for (const bool reversed : {false,true}) {
        ObjectTracker tracker;tracker.update(1,initial,8);
        const auto leftId=tracker.tracks()[0].id,rightId=tracker.tracks()[1].id;
        std::array current{a,b,c};if(reversed)std::ranges::reverse(current);
        tracker.update(2,current,8);
        const auto l=std::ranges::find(tracker.tracks(),leftId,&Track::id);
        const auto r=std::ranges::find(tracker.tracks(),rightId,&Track::id);
        REQUIRE(l!=tracker.tracks().end());REQUIRE(r!=tracker.tracks().end());
        CHECK(l->last==1); // The two stronger equal matches retain their uncertainty.
        CHECK(r->last==2);CHECK(r->object.source=="c");
        CHECK(std::ranges::count_if(tracker.tracks(),[](const auto& t){return t.ambiguous;})==2);
    }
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
TEST_CASE("M16 declared memory ages use exact copied frames and preserve fallback across gaps and reset") {
    FixtureCore core;
    put(*core.memory,3,5);
    Candidate candidate;
    candidate.context=core.memory->context;
    candidate.region=core.memory->regions[0].identity;
    candidate.offset=3;
    candidate.review=Review::automaticallyValidated;
    candidate.notes="Original fixture's independently asserted one-frame presentation association";
    DecoderProgram program;
    program.complete=true;
    ObjectRule object;
    object.name="observed-player";
    object.type=ObjectType::player;
    object.review=Review::automaticallyValidated;
    object.evidence="Original controlled fixture, not recovered commercial semantics";
    object.fields["x"]=mapping(candidate);
    object.fields["x"].frameDelay=1;
    object.fields["y"]=constant(0);
    program.objects={object};
    DecoderMemory memory{std::string(declarativeDecoderId),"ram",0,64,1};
    memory.rules=serializeProgram(program);
    DeclarativeDecoder decoder(core,core.memory->context,memory);
    CHECK_FALSE(decoder.decode());
    CHECK(decoder.status()==DecodeStatus::waiting);
    CHECK(core.memory->frame==1);
    core.memory->frame=2;
    put(*core.memory,3,9);
    const auto native=core.memory->regions[0].bytes;
    const auto frame=decoder.decode();
    REQUIRE(frame);
    CHECK(frame->number==2);
    CHECK(frame->sourceFrame==2);
    CHECK(frame->objects[0].transform.position.x==5);
    CHECK_FALSE(decoder.observedIdentity(1)); // An authored alias is not an observed hardware/game identity.
    REQUIRE(decoder.memorySourceFrames().size()==1);
    CHECK(decoder.memorySourceFrames()[0]==1);
    CHECK(core.memory->regions[0].bytes==native);
    CHECK(decoder.decode()->objects[0].transform.position.x==5);
    core.memory->frame=4;
    put(*core.memory,3,11);
    CHECK_FALSE(decoder.decode()); // No manufactured frame 3 after a skipped observation.
    core.memory->frame=5;
    put(*core.memory,3,13);
    REQUIRE(decoder.decode());
    CHECK(decoder.decode()->objects[0].transform.position.x==11);
    core.memory->frame=1;
    CHECK_FALSE(decoder.decode()); // Rewind discards previous execution's history.
    decoder.reset();
    CHECK_FALSE(decoder.decode());
    auto invalid=program;
    invalid.objects[0].fields["x"].frameDelay=9;
    CHECK_THROWS(parseProgram(serializeProgram(invalid)));
    invalid=program;
    invalid.objects[0].fields["y"].frameDelay=1;
    CHECK_THROWS(parseProgram(serializeProgram(invalid)));
    // Default-zero v1 mappings continue to serialize without a new optional key.
    program.objects[0].fields["x"].frameDelay=0;
    CHECK(serializeProgram(program).find("frameDelay")==std::string::npos);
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
    CHECK(decoder.observedIdentity(11));
    CHECK(decoder.observedIdentity(12));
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
TEST_CASE("M17 dynamic object counts and explicit type conversions stay bounded and read-only") {
    FixtureCore core;put(*core.memory,20,2);put(*core.memory,0,1);put(*core.memory,8,2);
    Candidate candidate;candidate.context=core.memory->context;candidate.region=core.memory->regions[0].identity;
    candidate.review=Review::userVerified;candidate.notes="Independent original fixture type/count observations";
    candidate.offset=20;auto count=mapping(candidate);count.indexed=false;
    candidate.offset=0;DecoderProgram program;program.complete=true;ObjectRule objects;
    objects.count=2;objects.stride=8;objects.review=Review::userVerified;objects.evidence=candidate.notes;
    objects.fields={{"x",constant(1)},{"y",constant(2)},{"count",count},{"type",mapping(candidate)}};program.objects={objects};
    DecoderMemory memory{std::string(declarativeDecoderId),"ram",0,1,1};memory.rules=serializeProgram(program);
    const auto before=core.memory->regions[0].bytes;DeclarativeDecoder decoder(core,core.memory->context,memory);
    const auto decoded=decoder.decode();REQUIRE(decoded);REQUIRE(decoded->objects.size()==2);
    CHECK(decoded->objects[0].type==ObjectType::enemy);CHECK(decoded->objects[1].type==ObjectType::collectible);
    CHECK(before==core.memory->regions[0].bytes);
    ++core.memory->frame;put(*core.memory,20,0);REQUIRE(decoder.decode());CHECK(decoder.decode()->objects.empty());
    ++core.memory->frame;put(*core.memory,20,3);CHECK_FALSE(decoder.decode());CHECK(decoder.status()==DecodeStatus::invalid);
    program.objects[0].fields["count"].indexed=true;CHECK_THROWS(parseProgram(serializeProgram(program)));
}
TEST_CASE("M17 reviewed scene/event selectors observe transitions without changing game state") {
    FixtureCore core;Candidate candidate;candidate.context=core.memory->context;candidate.region=core.memory->regions[0].identity;
    candidate.review=Review::userVerified;candidate.notes="Explicit original fixture scene/event conversion";
    DecoderProgram program;program.complete=true;ObjectRule object;object.review=Review::userVerified;object.evidence=candidate.notes;
    object.fields={{"x",constant(3)},{"y",constant(4)}};program.objects={object};
    candidate.offset=20;auto scene=mapping(candidate);scene.indexed=false;candidate.offset=21;auto event=mapping(candidate);event.indexed=false;
    program.globals={{"scene",scene},{"event",event},{"eventObject",constant(1)}};
    DecoderMemory memory{std::string(declarativeDecoderId),"ram",0,1,1};memory.rules=serializeProgram(program);
    DeclarativeDecoder decoder(core,core.memory->context,memory);auto frame=decoder.decode();REQUIRE(frame);CHECK(frame->sceneId=="analyzed-game-0");CHECK(frame->events.empty());
    ++core.memory->frame;put(*core.memory,20,2);put(*core.memory,21,unsigned(GameplayEventType::damage)+1);
    const auto before=core.memory->regions[0].bytes;frame=decoder.decode();REQUIRE(frame);REQUIRE(frame->events.size()==1);
    CHECK(frame->events[0].type==GameplayEventType::damage);CHECK(frame->events[0].object==1);CHECK(frame->events[0].position.x==3);CHECK(frame->sceneId=="analyzed-game-2");
    CHECK(before==core.memory->regions[0].bytes);++core.memory->frame;frame=decoder.decode();REQUIRE(frame);CHECK(frame->events.empty());
    ++core.memory->frame;put(*core.memory,21,255);CHECK_FALSE(decoder.decode());
    program.globals["scene"].review=Review::inferred;CHECK_THROWS(parseProgram(serializeProgram(program)));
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
