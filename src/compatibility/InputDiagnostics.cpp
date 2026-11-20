// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/CompatibilitySuggestions.hpp>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include <ModernRetro3dRenderer/Reconstruction.hpp>
#ifdef MRR_HAS_ARES
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#endif
#include "CompatibilityJson.hpp"
#include <iostream>

namespace mrr::compatibility
{
using namespace detail;
namespace {
struct SpriteSignatureMeasurements {
    std::uint64_t samples{}, tall{}, flipped{}, referencePixels{}, legacyPixels{},
        legacyMismatches{}, correctedMismatches{}, unavailable{}, legacyAliases{}, correctedAliases{};
    Json checkpoints = Json::array();
#ifdef MRR_HAS_ARES
    void observe(const NesGraphics& source, const analysis::Context& context, bool checkpoint) {
        const auto graphics = nesGraphicsFrame(source);
        const auto observation = reconstruction::observe2D(context, graphics);
        std::vector<reconstruction::Signature> legacy, corrected, reference;
        for (const auto& sprite : graphics.sprites) {
            if (sprite.hidden) continue;
            const auto sample = std::ranges::find(observation.sprites, "sprite/" + std::to_string(sprite.slot),
                                                  &reconstruction::SpriteSample::source);
            RgbaImage expected{sprite.width, sprite.height, std::vector<std::uint8_t>(sprite.width * sprite.height * 4)};
            for (unsigned y = 0; y < sprite.height; ++y) for (unsigned x = 0; x < sprite.width; ++x) {
                const auto index = source.spritePixel(sprite.slot, x, y), at = (y * sprite.width + x) * 4;
                expected.rgba[at] = expected.rgba[at + 1] = expected.rgba[at + 2] = std::uint8_t(index * 85);
                expected.rgba[at + 3] = index ? 255 : 0;
            }
            auto expectedSignature = reconstruction::imageSignature(expected);
            const auto bank = std::ranges::find(graphics.patterns, sprite.patternBank, &PatternBank::id);
            if (sample == observation.sprites.end() || bank == graphics.patterns.end() ||
                sample->signatureCoverage != reconstruction::SpriteSignatureCoverage::complete) {
                ++unavailable; continue;
            }
            // Reproduce the removed M14 analysis expression on these same observations:
            // one unflipped 8x8 tile, followed by advertised full sprite dimensions.
            const auto indices = bank->pixels(sprite.pattern);
            if (!indices) { ++unavailable; continue; }
            RgbaImage first{8, 8, std::vector<std::uint8_t>(256)};
            for (unsigned i = 0; i < 64; ++i) {
                first.rgba[i * 4] = first.rgba[i * 4 + 1] = first.rgba[i * 4 + 2] = std::uint8_t((*indices)[i] * 85);
                first.rgba[i * 4 + 3] = (*indices)[i] ? 255 : 0;
            }
            auto oldSignature = reconstruction::imageSignature(first);
            oldSignature.dimensions = {float(sprite.width), float(sprite.height), 0};
            ++samples; tall += sprite.height > 8; flipped += sprite.flipX || sprite.flipY;
            referencePixels += sprite.width * sprite.height; legacyPixels += 64;
            legacyMismatches += oldSignature != expectedSignature;
            correctedMismatches += sample->signature != expectedSignature;
            legacy.push_back(oldSignature); corrected.push_back(sample->signature); reference.push_back(expectedSignature);
            if (checkpoint && checkpoints.size() < 512)
                checkpoints.push_back(Json{{"frame",source.frame},{"slot",sprite.slot},{"width",sprite.width},
                    {"height",sprite.height},{"flipX",sprite.flipX},{"flipY",sprite.flipY},
                    {"legacyExact",oldSignature.exact},{"correctedExact",sample->signature.exact},
                    {"referenceExact",expectedSignature.exact},{"coverage","complete-source-indices"}});
        }
        for (unsigned i = 0; i < legacy.size(); ++i) for (unsigned j = i + 1; j < legacy.size(); ++j)
            if (reference[i] != reference[j]) {
                legacyAliases += legacy[i] == legacy[j]; correctedAliases += corrected[i] == corrected[j];
            }
    }
#endif
    Json summary() const {
        return Json{{"available",samples > 0},{"samples",samples},{"tallSprites",tall},{"flippedSprites",flipped},
            {"referencePixels",referencePixels},{"legacyRepresentedPixels",legacyPixels},
            {"legacyMismatches",legacyMismatches},{"correctedMismatches",correctedMismatches},
            {"unavailable",unavailable},{"legacyAliasedPairs",legacyAliases},{"correctedAliasedPairs",correctedAliases},
            {"reference","Pre-existing NES OAM source-index sampler; not palette RGB, semantic labels or perceptual screenshot truth"},
            {"legacyScope","Removed first-tile, unflipped analysis expression on the identical observations"}};
    }
};
}
int runInputDiagnostics(const CommandOptions &options, const std::function<bool()> &cancelled)
{
    if (options.previewExport)
    {
        std::cout << "Input diagnostics write local inferred memory values and an inactive draft; no ROMs or native "
                     "pixels are exported. Explicit local-data consent is required.\n";
        return 0;
    }
    demand(options.confirmLocalData, "Input diagnostics include local captured candidate values; inspect "
                                     "--preview-export and supply --confirm-local-data");
    demand(!options.manifest.empty() && options.suite.empty(), "Input diagnostics require one exact-content manifest");
    auto manifest = Manifest::parse(analysis::readLocalJson(options.manifest));
    manifest.repeat = 1;
    manifest.required = {true, false, false, false, false, false};
    manifest.mode = "extraction";
    if (manifest.memory.empty())
        manifest.memory = {{"cpu-ram", 0, 2048, {}}};
    std::filesystem::create_directories(options.output);
    std::array<analysis::Recording, 3> recordings;
    std::array<Report, 3> reports;
    std::vector<reconstruction::Observation> graphicsHistory;
    std::uint64_t sampledPixels{}, legacyBankErrors{}, correctedBankErrors{};
    SpriteSignatureMeasurements signatures;
    for (unsigned trial = 0; trial < 3; ++trial)
    {
        auto test = manifest;
        test.id = manifest.id.substr(0, 75) + (trial == 2 ? "-neutral" : trial ? "-capture" : "-native");
        test.extraction = trial != 0;
        if (trial == 2)
            for (auto &segment : test.inputs)
            {
                segment.input.left = segment.input.right = segment.input.up = segment.input.down = false;
                segment.input.analogX = segment.input.analogY = segment.input.moveX = segment.input.moveZ = 0;
            }
        NativeScenarioHost host({options.profiles,
                                 options.contentRoot,
                                 nullptr,
                                 nullptr,
                                 0,
                                 std::filesystem::absolute(options.manifest).parent_path(),
                                 {},
                                 options.firmwareRoot});
        Runner runner;
        runner.start(test, host, {options.content, {}});
        while (runner.running())
        {
            if (cancelled && cancelled())
            {
                runner.cancel();
                break;
            }
            runner.advance();
            if (trial == 1 && host.backend() && runner.latest())
            {
                if (const auto raw = hardwareGraphics(*host.backend()))
                {
                    auto observation = reconstruction::observe2D(runner.recording().context, *raw);
                    if (graphicsHistory.empty() || observation.frame > graphicsHistory.back().frame)
                    {
                        graphicsHistory.push_back(std::move(observation));
                        if (graphicsHistory.size() > 8)
                            graphicsHistory.erase(graphicsHistory.begin());
                    }
                }
#ifdef MRR_HAS_ARES
                if (manifest.system == "nes-ntsc" || manifest.system == "nes-pal" || manifest.system == "famicom")
                    if (const auto g = readNesGraphics(*host.backend())) {
                        signatures.observe(*g, runner.recording().context,
                            std::ranges::binary_search(manifest.checkpoints, unsigned(g->frame)));
                        for (const auto &p : nesGraphicsFrame(*g).sprites)
                            if (!p.hidden)
                            {
                                const auto source = g->sprite(p.slot);
                                for (unsigned y = 0; y < p.height; ++y)
                                    for (unsigned x = 0; x < 8; ++x)
                                    {
                                        const auto px = p.flipX ? 7 - x : x, py = p.flipY ? p.height - 1 - y : y;
                                        const auto reference = g->spritePixel(p.slot, x, y);
                                        const auto corrected =
                                            g->patternPixel(p.patternBank, p.pattern + py / 8, px, py % 8);
                                        const auto legacy =
                                            g->patternPixel((g->reg(0) & 8) ? 1 : 0, source->tile + py / 8, px, py % 8);
                                        ++sampledPixels;
                                        legacyBankErrors += legacy != reference;
                                        correctedBankErrors += corrected != reference;
                                    }
                            }
                    }
#endif
            }
        }
        reports[trial] = runner.report();
        recordings[trial] = runner.recording();
        exportRun(options.output, reports[trial], recordings[trial], nullptr, {});
        analysis::writeLocalJson(options.output, "fix-candidates-" + std::to_string(trial) + ".json",
                                 serializeSuggestions(suggestCorrections(reports[trial])));
        if (reports[trial].outcome != Outcome::passed)
        {
            std::cout << "Input diagnostic trial blocked/failed: " << name(reports[trial].outcome) << '\n';
            return reports[trial].outcome == Outcome::cancelled ? 3 : 2;
        }
    }
    // M11 compares complete input/frame timelines, captured RAM and native video.
    // Graphics extraction is intentionally different between these two trials.
    const auto comparison = analysis::compareRecordings(recordings[0], recordings[1]);
    const auto &recording = recordings[1];
    std::optional<unsigned> moving;
    for (unsigned i = 1; i < recording.frames.size(); ++i)
        if (recording.frames[i].input.left || recording.frames[i].input.right)
        {
            moving = i;
            break;
        }
    std::vector<analysis::Candidate> candidates;
    Json finding = Json::object();
    finding["semanticAccuracy"] = "unavailable: no independent commercial semantic annotations";
    bool controlPrefixEqual{};
    unsigned responseFrames{};
    if (moving)
    {
        auto prefix = recordings[0], control = recordings[2];
        prefix.frames.resize(*moving);
        control.frames.resize(*moving);
        controlPrefixEqual = analysis::compareRecordings(prefix, control).equal;
        if (controlPrefixEqual && recordings[2].frames.size() == recording.frames.size())
            for (unsigned i = *moving; i < recording.frames.size(); ++i)
            {
                const auto &a = *recording.frames[i].snapshot, &b = *recordings[2].frames[i].snapshot;
                bool difference = a.videoDigest != b.videoDigest;
                for (unsigned r = 0; r < a.regions.size() && r < b.regions.size(); ++r)
                    difference |= a.regions[r].bytes != b.regions[r].bytes;
                if (difference)
                    ++responseFrames;
            }
        const auto &before = recording.frames[*moving - 1].snapshot;
        if (before && !before->regions.empty() && !before->regions.front().bytes.empty())
        {
            analysis::MemorySearch search;
            analysis::SearchSpec spec;
            spec.region = before->regions.front().identity.id;
            spec.offset = before->regions.front().offset;
            spec.size = before->regions.front().bytes.size();
            spec.encoding = {};
            search.begin(before, spec);
            while (search.running())
            {
                if (cancelled && cancelled())
                    return 3;
                search.advance();
            }
            const auto last = std::min<unsigned>(unsigned(recording.frames.size() - 1), *moving + 31);
            search.refine(recording.frames[last].snapshot, {analysis::Predicate::changed});
            while (search.running())
            {
                if (cancelled && cancelled())
                    return 3;
                search.advance();
            }
            for (std::size_t i = 0; i < search.count() && i < 256; ++i)
            {
                auto c = search.candidate(i);
                c.review = analysis::Review::inferred;
                if (controlPrefixEqual)
                {
                    const auto paired =
                        recordings[2].frames[last].snapshot->view(c.region.id, c.offset, c.encoding.width);
                    const auto value = recording.frames[last].snapshot->view(c.region.id, c.offset, c.encoding.width);
                    if (paired.size() == value.size() && std::ranges::equal(paired, value))
                        continue;
                    c.evidence.push_back("Paired neutral-direction control has a matching initial observation prefix "
                                         "and a different held-out value");
                }
                c.notes = "Changed during a labeled input interval; timers, camera and unrelated state can also "
                          "change. Not a verified object identity.";
                c.evidence.push_back("Actual native observations at frames " + std::to_string(before->frame) + " and " +
                                     std::to_string(recording.frames[last].snapshot->frame));
                candidates.push_back(std::move(c));
            }
            finding["changedCandidates"] = search.count();
            finding["retainedCandidates"] = candidates.size();
            finding["truncated"] = search.truncated();
        }
    }
    analysis::writeLocalJson(options.output, "memory-candidates.private.json",
                             analysis::serializeCandidates(candidates));
    Json grouping = {{"frames", graphicsHistory.size()},
                     {"semanticIdentity", "unavailable; visual grouping candidates only"}};
    if (!graphicsHistory.empty())
    {
        const auto groups = reconstruction::groupSprites(graphicsHistory);
        Json rows = Json::array();
        for (const auto &group : groups)
            rows.push_back(Json{{"key", group.key},
                                {"members", group.members},
                                {"ambiguous", group.ambiguous},
                                {"status", reconstruction::statusName(group.evidence.status)},
                                {"score", group.evidence.score},
                                {"reasons", group.evidence.reasons}});
        grouping["groups"] = rows;
        grouping["candidateGroups"] = groups.size();
    }
    analysis::writeLocalJson(options.output, "visual-groups.private.json", grouping.dump(2));
    analysis::writeLocalJson(options.output, "sprite-signatures.private.json",
        Json{{"summary",signatures.summary()},{"checkpointSamples",signatures.checkpoints},
             {"sampleLimit",512},{"sampleLimitReached",signatures.checkpoints.size()==512}}.dump(2));
    if (!candidates.empty())
    {
        analysis::DecoderProgram draft;
        draft.scene = "local-input-candidates";
        draft.complete = false;
        analysis::ObjectRule object;
        object.name = "unverified-candidate";
        object.type = ObjectType::other;
        object.review = analysis::Review::inferred;
        object.evidence = "Draft only. No player/enemy identity or world/camera claim.";
        object.fields["x"] = analysis::mapping(candidates.front());
        draft.objects.push_back(std::move(object));
        analysis::writeLocalJson(options.output, "draft-program.private.json", analysis::serializeProgram(draft));
    }
    Json authority = {{"format", "mrr-commercial-input-diagnostics"},
                      {"version", 1},
                      {"sha256", manifest.sha256},
                      {"system", manifest.system},
                      {"scenario", manifest.id},
                      {"nativeRun", reports[0].id},
                      {"captureRun", reports[1].id},
                      {"authoritativeObservationsEqual", comparison.equal},
                      {"neutralRun", reports[2].id},
                      {"controlPrefixEqual", controlPrefixEqual},
                      {"directionalResponseObserved", controlPrefixEqual && responseFrames > 0},
                      {"responseDifferenceFrames", responseFrames},
                      {"spritePatternPixels", sampledPixels},
                      {"legacyBankModelMismatches", legacyBankErrors},
                      {"correctedBankMismatches", correctedBankErrors},
                      {"spriteSignatures", signatures.summary()},
                      {"patternReference", "Captured PPU sprite-control state and the pre-existing NES sprite sampler; "
                                           "not semantic or perceptual ground truth"},
                      {"comparedFrames", comparison.compared},
                      {"firstDifference", comparison.firstDifference},
                      {"differences", comparison.differences},
                      {"scope", "Complete recorded input/frame timelines, selected RAM windows and native framebuffer "
                                "digests; not complete emulator-state equivalence"},
                      {"analysis", finding}};
    analysis::writeLocalJson(options.output, "input-diagnostics.json", authority.dump(2));
    std::cout << "Native versus capture observations: " << (comparison.equal ? "equal" : "different") << "; "
              << comparison.compared << " frames; " << candidates.size()
              << " inferred candidates (not semantic ground truth)\n";
    return comparison.equal && !signatures.correctedMismatches && !signatures.unavailable ?
        (controlPrefixEqual && responseFrames ? 0 : 2) : 1;
}
} // namespace mrr::compatibility
