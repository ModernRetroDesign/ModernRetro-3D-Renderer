// SPDX-License-Identifier: MIT
#include "CompatibilityAcceptance.hpp"
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <chrono>
#include <algorithm>
#include <iostream>
#include <set>

namespace mrr::compatibility {
namespace {
void require(bool ok, std::string_view reason) {
    if (!ok)
        throw std::runtime_error(std::string(reason));
}
struct Result {
    Report report;
    analysis::Recording recording;
};
// Deliberately confined to BUILD_TESTING. The fault modifies presentation
// observations after real emulation/decoding; it cannot write emulated memory.
class TestHost final : public IScenarioHost {
  public:
    NativeScenarioHost native;
    std::function<void(Frame &)> inspect;
    explicit TestHost(NativeHostOptions options) : native(std::move(options)) {}
    HostInfo open(const Manifest &manifest, const std::filesystem::path &content) override {
        return native.open(manifest, content);
    }
    Frame advance(InputState input, bool images) override {
        auto frame = native.advance(input, images);
        if (inspect)
            inspect(frame);
        return frame;
    }
    std::optional<std::uint64_t> observedFrame() const noexcept override {
        return native.observedFrame();
    }
};
bool code(const Report &report, std::string_view expected) {
    for (const auto &checkpoint : report.checkpoints)
        for (const auto &issue : checkpoint.issues)
            if (issue.code == expected)
                return true;
    return std::ranges::any_of(report.issues, [&](const auto &issue) { return issue.code == expected; });
}
void authority(const Result &baseline, const Result &current) {
    const auto compared = compareReports(baseline.report, current.report, {}, true);
    require(compared.outcome != Outcome::diverged,
            "A visual-only change altered compared native checkpoint observations");
    require(baseline.recording.frames.size() == current.recording.frames.size(),
            "Visual test changed the executed input prefix");
    // M11 comparison includes RAM, native pixels, frame/input histories and
    // decoded objects. It intentionally omits host presentation/GPU resources.
    const auto full = analysis::compareRecordings(baseline.recording, current.recording);
    require(full.equal, full.differences.empty() ? "Authoritative replay differed" : full.differences.front());
}
} // namespace
int acceptance(IRenderer *renderer, const std::filesystem::path &profiles, const std::filesystem::path &scenarios,
               const std::filesystem::path &content, const SpriteAtlas *atlas, TextureId texture) {
    require(renderer && renderer->graphicsCapabilities().apiVersion, "A–D acceptance requires a real Vulkan renderer");
    const auto root = std::filesystem::absolute("out/m13-acceptance") /
                      std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    std::filesystem::create_directories(root);
    const auto local = root / "profiles";
    std::filesystem::copy(profiles, local, std::filesystem::copy_options::recursive);
    ProfileManager manager(local);
    const auto manifest = [&](std::string_view name) {
        auto m = Manifest::parse(analysis::readLocalJson(scenarios / (std::string(name) + "-vulkan.json")));
        m.repeat = 1;
        return m;
    };
    const auto run = [&](Manifest m, std::function<void(Frame &)> inspect = {},
                         std::function<void(NativeScenarioHost &)> probe = {}) {
        TestHost host({local, content, renderer, atlas, texture});
        host.inspect = std::move(inspect);
        Runner runner;
        runner.start(m, host);
        bool probed{};
        while (runner.running()) {
            runner.advance();
            if (probe && !probed && runner.latest() && runner.latest()->backendFrame == 81) {
                probe(host.native);
                probed = true;
            }
        }
        require(!probe || probed, "Required live presentation probe was never reached");
        auto result = Result{runner.report(), runner.recording()};
        ExportPolicy policy;
        policy.includeObservations = true;
        policy.includeImages = true;
        policy.publicFixture = true;
        exportRun(root, result.report, result.recording,
                  runner.checkpointFrame() ? &*runner.checkpointFrame() : nullptr, policy);
        std::cout << m.id << ": " << name(result.report.outcome) << " (" << result.report.executed << " real frames)\n";
        return result;
    };
    auto a = manifest("nes-ntsc");
    a.id = "acceptance-a-2d";
    const auto original = run(a);
    require(original.report.outcome == Outcome::passed, "A: baseline NES reconstruction failed");
    InstanceAppearanceEdit edit;
    edit.object = 1;
    edit.kind = AppearanceKind::sprite;
    edit.asset = "robots";
    edit.actor = "patrol";
    edit.offset = {3, 0, 0};
    edit.scale = .64F;
    manager.saveCopy(*manager.prepare(a.visualProfile), "m13-a-wrong", {}, edit);
    auto wrongA = a;
    wrongA.id = "acceptance-a-wrong";
    wrongA.visualProfile = "m13-a-wrong";
    const auto wrong = run(wrongA);
    require(wrong.report.outcome == Outcome::failed && code(wrong.report, "replacement.actor") &&
                code(wrong.report, "object.position"),
            "A: incorrect identity/offset escaped diagnostics");
    authority(original, wrong);
    edit.actor = "player";
    edit.offset = {};
    manager.saveCopy(*manager.prepare(a.visualProfile), "m13-a-fixed", {}, edit);
    auto fixedA = a;
    fixedA.id = "acceptance-a-fixed";
    fixedA.visualProfile = "m13-a-fixed";
    const auto fixed = run(fixedA);
    require(fixed.report.outcome == Outcome::passed, "A: corrected mapping still fails");
    authority(original, fixed);
    auto b = manifest("n64");
    b.id = "acceptance-b-native-geometry";
    b.mode = "geometry";
    b.required[4] = b.required[5] = false;
    b.bindings.clear();
    const auto geometry = run(b);
    require(geometry.report.outcome == Outcome::passed, "B: original geometry Vulkan reconstruction failed");
    edit.object = 6;
    edit.kind = AppearanceKind::mesh;
    edit.asset = "armor";
    edit.actor.clear();
    edit.scale = .7F;
    edit.offset = {};
    manager.saveCopy(*manager.prepare("n64-sprites"), "m13-b-modern", {}, edit);
    auto modern = b;
    modern.id = "acceptance-b-modern";
    modern.mode = "replacement";
    modern.visualProfile = "m13-b-modern";
    Binding mesh;
    mesh.object = 6;
    mesh.kind = "mesh";
    mesh.asset = "armor";
    mesh.scale = .7F;
    modern.bindings = {mesh};
    modern.required[5] = true;
    modern.required[4] = true;
    const auto goodModern = run(modern);
    require(goodModern.report.outcome == Outcome::passed, "B: modern mesh mapping failed");
    authority(geometry, goodModern);
    edit.offset = {3, 0, 0};
    manager.saveCopy(*manager.prepare("m13-b-modern"), "m13-b-wrong", {}, edit);
    auto badModern = modern;
    badModern.id = "acceptance-b-wrong";
    badModern.visualProfile = "m13-b-wrong";
    const auto geometryWrong = run(badModern);
    require(geometryWrong.report.outcome == Outcome::failed && code(geometryWrong.report, "object.position"),
            "B: controlled geometry offset escaped detection");
    authority(geometry, geometryWrong);
    edit.offset = {};
    manager.saveCopy(*manager.prepare("m13-b-wrong"), "m13-b-fixed", {}, edit);
    modern.id = "acceptance-b-fixed";
    modern.visualProfile = "m13-b-fixed";
    const auto geometryFixed = run(modern);
    require(geometryFixed.report.outcome == Outcome::passed, "B: geometry correction failed");
    authority(geometry, geometryFixed);
    auto c = manifest("n64");
    c.id = "acceptance-c-3d-sprites";
    std::string previous = "n64-sprites";
    for (ObjectId id : {6ULL, 7ULL, 8ULL}) {
        InstanceAppearanceEdit sprite;
        sprite.object = id;
        sprite.kind = AppearanceKind::sprite;
        sprite.asset = "robots";
        sprite.actor = id == 6 ? "arenaPlayer" : "arenaPatrol";
        sprite.nativeFeet = true;
        const auto next = "m13-c-feet-" + std::to_string(id);
        manager.saveCopy(*manager.prepare(previous), next, {}, sprite);
        previous = next;
    }
    c.visualProfile = previous;
    for (auto &binding : c.bindings) {
        binding.feet = true;
        binding.offset = {};
    }
    Vec3 minimum{1e6F, 1e6F, 1e6F}, maximum{-1e6F, -1e6F, -1e6F};
    std::set<unsigned> directions;
    std::set<ObjectId> enemies;
    unsigned grounded{};
    Evaluation depth;
    const auto observe = [&](Frame &frame) {
        if (!frame.decoded || !frame.scene)
            return;
        for (const auto &source : frame.decoded->objects)
            if (source.id) {
                if (source.type == ObjectType::player) {
                    const auto p = source.transform.position;
                    minimum = {std::min(minimum.x, p.x), std::min(minimum.y, p.y), std::min(minimum.z, p.z)};
                    maximum = {std::max(maximum.x, p.x), std::max(maximum.y, p.y), std::max(maximum.z, p.z)};
                    if (source.actor && source.actor->grounded)
                        ++grounded;
                }
                if (source.type == ObjectType::enemy)
                    enemies.insert(*source.id);
            }
        for (const auto &object : frame.presented)
            if (object.source == 6)
                directions.insert(object.direction);
    };
    const auto sprites = run(c, observe, [&](NativeScenarioHost &host) {
        depth = host.probeSpriteDepth(6);
        require(depth.issues.empty(), "C: live sprite depth probe failed");
    });
    require(sprites.report.outcome == Outcome::passed, "C: native-feet sprite diagnostics failed");
    require(maximum.x - minimum.x > .05F && maximum.y - minimum.y > .05F && maximum.z - minimum.z > .05F,
            "C: three-axis source movement not observed");
    require(directions.size() >= 2 && enemies.size() >= 2 && grounded,
            "C: camera directions/enemy identities/grounding unobserved");
    authority(geometry, sprites);
    InstanceAppearanceEdit badIdentity;
    badIdentity.object = 6;
    badIdentity.kind = AppearanceKind::sprite;
    badIdentity.asset = "robots";
    badIdentity.actor = "arenaPatrol";
    badIdentity.nativeFeet = true;
    manager.saveCopy(*manager.prepare(c.visualProfile), "m13-c-wrong-identity", {}, badIdentity);
    auto wrongC = c;
    wrongC.visualProfile = "m13-c-wrong-identity";
    wrongC.id = "acceptance-c-wrong-identity";
    const auto identity = run(wrongC);
    require(identity.report.outcome == Outcome::failed && code(identity.report, "replacement.actor"),
            "C: wrong replacement identity was not detected");
    authority(sprites, identity);
    analysis::writeLocalJson(root, "regression-c.json", c.serialize());
    auto sms = manifest("master-system");
    sms.id = "acceptance-d-sms";
    auto nes = a;
    nes.id = "acceptance-d-nes";
    const auto sharedFault = [](Frame &frame) {
        for (auto &object : frame.presented)
            if (object.source == 1)
                object.transform.position.x += 3;
    };
    for (auto test : {nes, sms}) {
        const auto baseline = run(test);
        require(baseline.report.outcome == Outcome::passed, "D: cross-game baseline failed");
        auto fault = test;
        fault.id += "-shared-fault";
        const auto affected = run(fault, sharedFault);
        require(affected.report.outcome == Outcome::failed && code(affected.report, "object.position"),
                "D: shared transform defect escaped game scenario");
        authority(baseline, affected);
        test.id += "-restored";
        const auto restored = run(test);
        require(restored.report.outcome == Outcome::passed, "D: restored shared component remains regressed");
        authority(baseline, restored);
    }
    std::string report =
        "# Milestone 13 real-emulator A–D acceptance\n\nA: NES real emulator; wrong atlas actor and world offset "
        "detected, validated profile correction passed.\n\nB: N64 original geometry and modern mesh rendered in "
        "Vulkan; controlled offset failed and corrected profile passed.\n\nC: Native player and two enemy identities "
        "preserved, native-feet sprites; all three source axes changed, camera rotation selected " +
        std::to_string(directions.size()) + " directional bins; grounding observed. Vulkan pixel probes:\n";
    for (const auto &metric : depth.metrics)
        report += "- " + metric.name + ": " + std::to_string(metric.value.value_or(0)) + " pixels\n";
    report += "\nD: test-only shared presentation observation fault detected in real NES and SMS scenarios; both "
              "passed after removing the fault. This tests the shared diagnostic path, not a modified emulator or "
              "production shader.\n\nEvery visual experiment compared full M11 authoritative recordings against its "
              "corresponding baseline. Public exports contain only original MIT fixtures. Each subrun has "
              "JSON/Markdown and a cold-load reproduction recipe.\n";
    analysis::writeLocalFile(root, "acceptance.md", report);
    std::cout << "M13 A–D acceptance passed: " << root << '\n';
    return 0;
}
} // namespace mrr::compatibility
