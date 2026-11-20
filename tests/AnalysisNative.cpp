#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <ModernRetro3dRenderer/N64Graphics.hpp>
#include <ModernRetro3dRenderer/Ps1Graphics.hpp>
#include "AresAdapter.hpp"
#ifdef MRR_ANALYSIS_GB_ROM
#include "SameBoyAdapter.hpp"
#endif
#include <algorithm>
#include <chrono>
#include <iostream>
#include <cmath>

using namespace mrr;
using namespace mrr::analysis;
namespace {
bool ok(const EmulatorResult<> &result) {
    return std::holds_alternative<std::monostate>(result);
}
void finish(MemorySearch &search) {
    while (!search.advance(65536)) {
    }
}
struct Discovered {
    std::vector<Candidate> candidates;
    Experiment experiment;
    Context context;
    double scanMs{};
};
Discovered discover(ICartridgeBackend &core, std::string backend, std::string revision, std::string region,
                    Encoding encoding) {
    for (unsigned i = 0; i < (backend == "sameboy" ? 560U : 80U); ++i)
        REQUIRE(ok(core.stepFrame()));
    const auto descriptors = core.memoryRegions();
    REQUIRE(std::holds_alternative<std::span<const MemoryRegion>>(descriptors));
    const auto regions = std::get<std::span<const MemoryRegion>>(descriptors);
    const auto memory = std::ranges::find(regions, region, &MemoryRegion::id);
    REQUIRE(memory != regions.end());
    Discovered result;
    result.context = {std::move(backend), std::string(core.systemInformation().systemId), core.cartridge()->sha256,
                      std::move(revision), "default controlled original fixture; no save data; reset boot"};
    const std::array selections{Selection{region, 0, memory->size, {}}};
    const auto initial = std::make_shared<Snapshot>(capture(core, result.context, selections));
    MemorySearch search;
    const auto start = std::chrono::steady_clock::now();
    // Entire exposed RAM, with no supplied address, header, object ID, or native
    // decoder. The ground-truth comparison happens only after this returns.
    search.begin(initial, {region, 0, memory->size, encoding.width, encoding, {}});
    finish(search);
    result.experiment.append({initial, {}, Action::still, "blind initial"});
    for (const auto action : {Action::right, Action::left, Action::still, Action::right, Action::left, Action::still}) {
        InputState input;
        input.right = action == Action::right;
        input.left = action == Action::left;
        REQUIRE(ok(core.setInput(input)));
        if (action == Action::still) {
            for (unsigned i = 0; i < 8; ++i)
                REQUIRE(ok(core.stepFrame()));
            const auto settled = std::make_shared<Snapshot>(capture(core, result.context, selections));
            result.experiment.append({settled, input, Action::custom, "release/settle, not a stillness claim"});
            search.refine(settled, {});
            finish(search);
        }
        for (unsigned i = 0; i < 8; ++i)
            REQUIRE(ok(core.stepFrame()));
        const auto observed = std::make_shared<Snapshot>(capture(core, result.context, selections));
        result.experiment.append({observed, input, action, "blind controlled movement"});
        search.refine(observed, {action == Action::right  ? Predicate::increased
                                 : action == Action::left ? Predicate::decreased
                                                          : Predicate::unchanged});
        finish(search);
    }
    result.candidates = rank(search, result.experiment, Meaning::horizontal);
    result.scanMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::cout << result.context.console << ": full RAM " << memory->size << " bytes; surviving candidates "
              << search.count() << "; discovery incl "
              << (result.experiment.observations().back().snapshot->frame - initial->frame) << " emulator steps ms "
              << result.scanMs << "; search CPU ms " << search.milliseconds() << '\n';
    REQUIRE_FALSE(search.truncated());
    return result;
}
const Candidate &groundTruth(const Discovered &discovery, std::uint64_t oracleOffset) {
    const auto found = std::ranges::find(discovery.candidates, oracleOffset, &Candidate::offset);
    if (found == discovery.candidates.end()) {
        std::cout << "Post-discovery independent oracle history at " << oracleOffset << ": ";
        for (const auto &observation : discovery.experiment.observations()) {
            const auto value = interpret(
                observation.snapshot->view(observation.snapshot->regions[0].identity.id, oracleOffset,
                                           discovery.candidates.empty() ? 1 : discovery.candidates[0].encoding.width),
                discovery.candidates.empty() ? Encoding{} : discovery.candidates[0].encoding);
            if (value)
                std::cout << actionName(observation.action) << '=' << valueText(*value) << "; ";
        }
        std::cout << '\n';
    }
    INFO("Oracle offset " << oracleOffset << "; surviving candidates " << discovery.candidates.size());
    REQUIRE(found != discovery.candidates.end());
    std::cout << discovery.context.console << ": independent oracle candidate rank "
              << (found - discovery.candidates.begin() + 1) << "/" << discovery.candidates.size() << "; score "
              << found->score << '\n';
    CHECK(found->review == Review::inferred);
    return *found;
}
void cameraAndDeclarative(ICartridgeBackend &core, const Context &context, Encoding encoding, bool n64) {
    const std::string region = n64 ? "rdram" : "cpu-ram";
    const auto descriptors = std::get<std::span<const MemoryRegion>>(core.memoryRegions());
    const auto descriptor = std::ranges::find(descriptors, region, &MemoryRegion::id);
    REQUIRE(descriptor != descriptors.end());
    const std::array windows{Selection{region, 0, descriptor->size, descriptor->selectedBank}};
    MemorySearch search;
    Experiment experiment;
    auto initial = std::make_shared<Snapshot>(capture(core, context, windows));
    search.begin(initial, {region, 0, descriptor->size, 4, encoding, descriptor->selectedBank});
    finish(search);
    experiment.append({initial, {}, Action::still, "camera experiment initial"});
    for (unsigned trial = 0; trial < 4; ++trial) {
        InputState input;
        if (n64) {
            input.cameraRight = trial % 2 == 0;
            input.cameraLeft = !input.cameraRight;
        } else {
            input.shoulderR = trial % 2 == 0;
            input.shoulderL = !input.shoulderR;
        }
        REQUIRE(ok(core.setInput(input)));
        for (unsigned i = 0; i < 8; ++i)
            REQUIRE(ok(core.stepFrame()));
        auto s = std::make_shared<Snapshot>(capture(core, context, windows));
        experiment.append({s, input, Action::camera, "camera-only held player controls neutral"});
        search.refine(s, {Predicate::changed});
        finish(search);
    }
    const auto ranked = rank(search, experiment, Meaning::camera);
    const auto eyeX = std::ranges::find(ranked, 0x1040, &Candidate::offset);
    INFO("camera candidates " << search.count());
    REQUIRE(eyeX != ranked.end());
    std::cout << context.console << ": blind camera-only candidates " << search.count()
              << "; independent camera-X rank " << (eyeX - ranked.begin() + 1) << '/' << ranked.size() << '\n';
    // Only after blind camera search, compare explicit original fixture metadata
    // to the existing independently verified native graphics extraction.
    std::shared_ptr<const Graphics3DFrame> graphics;
    if (n64)
        graphics = N64GraphicsExtractor{}.extract(core);
    else
        graphics = Ps1GraphicsExtractor{}.extract(core);
    REQUIRE(graphics);
    REQUIRE(graphics->confidence == GraphicsConfidence::verified);
    REQUIRE(graphics->camera);
    const auto field = [&](unsigned word) {
        Candidate c = *eyeX;
        c.offset = 0x1000 + word * 4;
        review(c, Review::userVerified,
               "Post-discovery comparison against independent native camera/world observations");
        return mapping(c);
    };
    DecoderProgram program;
    program.scene = n64 ? "analysis-n64" : "analysis-ps1";
    program.complete = true;
    program.volume = true;
    program.existingGeometry = true;
    program.camera.projection = Projection::perspective;
    program.camera.fields = {{"eyeX", field(16)},    {"eyeY", field(17)},    {"eyeZ", field(18)},
                             {"targetX", field(19)}, {"targetY", field(20)}, {"targetZ", field(21)}};
    ObjectRule object;
    object.name = "pilot";
    object.type = ObjectType::player;
    object.actor = ActorKind::player;
    object.id = 6;
    object.graphicsSource = 6;
    object.review = Review::userVerified;
    object.evidence = "Original fixture post-search world alignment";
    const auto at = 32 + 5 * 16;
    object.fields = {{"x", field(at + 1)}, {"y", field(at + 2)}, {"z", field(at + 3)}};
    program.objects.push_back(object);
    DecoderMemory memory;
    memory.id = std::string(declarativeDecoderId);
    memory.version = 1;
    memory.rules = serializeProgram(program);
    DeclarativeDecoder decoder(core, context, memory);
    decoder.graphics(graphics);
    const auto frame = decoder.decode();
    INFO(decoder.diagnostic());
    REQUIRE(frame);
    REQUIRE(frame->camera);
    CHECK(frame->geometry == graphics);
    CHECK(frame->objects.size() == 1);
    CHECK(frame->objects.front().mesh.has_value());
    const auto error = frame->camera->eye - graphics->camera->eye;
    const auto length = std::sqrt(dot(error, error));
    CHECK(length < .1F);
    std::cout << context.console << ": declarative camera vs independent native camera error " << length
              << " world units; declarative CPU ms " << decoder.evaluationMilliseconds() << "\n";
}

} // namespace
#ifndef MRR_ANALYSIS_ONLY_N64
TEST_CASE("Blind 8-bit NES and 16/32-bit console discovery uses full live RAM before oracle comparison") {
    struct Scenario {
        const char *system;
        std::filesystem::path rom;
        unsigned oracle;
    };
    const std::array scenarios{
        Scenario{"nes-ntsc", MRR_ANALYSIS_NES_ROM, 0x309},
        Scenario{"master-system", std::filesystem::path(MRR_ANALYSIS_RELAY_DIR) / "relay.sms", 0x10b},
        Scenario{"genesis", std::filesystem::path(MRR_ANALYSIS_RELAY_DIR) / "relay.md", 0x10b},
        Scenario{"snes", std::filesystem::path(MRR_ANALYSIS_RELAY_DIR) / "relay.sfc", 0x10b},
        Scenario{"gba", std::filesystem::path(MRR_ANALYSIS_RELAY_DIR) / "relay.gba", 0x10b}};
    for (const auto &scenario : scenarios) {
        AresAdapter core;
        REQUIRE(ok(core.initialize()));
        REQUIRE(core.selectSystem(scenario.system));
        REQUIRE(ok(core.loadRom(scenario.rom)));
        const auto result = discover(core, "ares", "v148", "cpu-ram", {});
        static_cast<void>(groundTruth(result, scenario.oracle));
    }
}
#ifdef MRR_ANALYSIS_GB_ROM
TEST_CASE("Blind SameBoy discovery observes actual RAM without requiring a homebrew header") {
    SameBoyAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(ok(core.loadRom(MRR_ANALYSIS_GB_ROM)));
    const auto result = discover(core, "sameboy", std::string(SameBoyAdapter::version()), "wram", {});
    static_cast<void>(groundTruth(result, 0x109));
}
#endif
#ifdef MRR_ANALYSIS_PS1_ROM
TEST_CASE("Blind PS1 fixed-point discovery keeps ambiguous world/camera aliases as inferred candidates") {
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem("ps1"));
    REQUIRE(ok(core.loadRom(MRR_ANALYSIS_PS1_ROM)));
    Encoding encoding{ValueKind::fixed, 4};
    encoding.fractionalBits = 8;
    encoding.signedStorage = true;
    const auto result = discover(core, "ares", "v148", "cpu-ram", encoding);
    static_cast<void>(groundTruth(result, 0x1000 + (32 + 5 * 16 + 1) * 4));
    cameraAndDeclarative(core, result.context, encoding, false);
}
#endif
TEST_CASE("Actual NES cold-load input replay compares saved observations and preserves divergence reporting") {
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem("nes-ntsc"));
    REQUIRE(ok(core.loadRom(MRR_ANALYSIS_NES_ROM)));
    Recording recording;
    recording.context = {"ares", "nes-ntsc", core.cartridge()->sha256, "v148",
                         "original direct boot; deterministic default"};
    recording.id = "nes-recording";
    recording.resetAnchored = true;
    recording.initialState = "reload";
    recording.selections = {{"cpu-ram", 0, 2048, {}}};
    for (unsigned i = 0; i < 96; ++i) {
        InputState input;
        input.right = i >= 60 && i < 80;
        input.primary = i == 73;
        REQUIRE(ok(core.setInput(input)));
        REQUIRE(ok(core.stepFrame()));
        recording.append({std::make_shared<Snapshot>(capture(core, recording.context, recording.selections)), input,
                          i >= 60 ? Action::right : Action::still, "real NES"});
    }
    const auto serializeStart = std::chrono::steady_clock::now();
    const auto referenceJson = serializeRecording(recording);
    const auto payloadJson = serializeRecording(recording, {true});
    const auto serializeMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - serializeStart).count();
    const auto snapshotStart = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < 128; ++i)
        static_cast<void>(capture(core, recording.context, recording.selections));
    const auto snapshotMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - snapshotStart).count() / 128;
    std::cout << "NES recording 96 frames: reference JSON " << referenceJson.size() << " bytes; opt-in RAM JSON "
              << payloadJson.size() << " bytes; both serializations CPU ms " << serializeMs
              << "; snapshot+video digest mean ms " << snapshotMs << '\n';
    const auto saved = parseRecording(referenceJson);
    const auto compared = resetAndReplay(core, recording.context, saved);
    INFO((compared.differences.empty() ? std::string{} : compared.differences.front())
         << " at sample " << compared.firstDifference);
    CHECK(compared.equal);
    CHECK(compared.compared == 96);
}
#else
TEST_CASE("Blind N64 big-endian fixed-point discovery scans full RDRAM before checking independent truth") {
    AresAdapter core;
    REQUIRE(ok(core.initialize()));
    REQUIRE(core.selectSystem("n64"));
    REQUIRE(ok(core.loadRom(MRR_ANALYSIS_N64_ROM)));
    Encoding encoding{ValueKind::fixed, 4};
    encoding.fractionalBits = 8;
    encoding.signedStorage = true;
    encoding.order = ByteOrder::big;
    const auto result = discover(core, "ares", "v148", "rdram", encoding);
    static_cast<void>(groundTruth(result, 0x1000 + (32 + 5 * 16 + 1) * 4));
    cameraAndDeclarative(core, result.context, encoding, true);
}
#endif
