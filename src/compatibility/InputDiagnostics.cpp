// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/CompatibilitySuggestions.hpp>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include <ModernRetro3dRenderer/Reconstruction.hpp>
#ifdef MRR_HAS_ARES
#include <ModernRetro3dRenderer/NesGraphics.hpp>
#endif
#include "CompatibilityJson.hpp"
#include <chrono>
#include <iostream>
#include <set>

namespace mrr::compatibility
{
using namespace detail;
namespace {
// A metamorphic check of persistent visual association on identical source
// observations. It does not assign semantic labels or alter emulator inputs.
class TrackOrderMeasurements {
    reconstruction::VisualTracker original_, reordered_;
    std::uint64_t frames_{}, groups_{}, differences_{}, unambiguousDifferences_{};
    std::uint64_t continuityDifferences_{}, retainedGroups_{};
    std::array<std::map<std::uint64_t,std::string>,2> origins_;
    Json inputs_=Json::array();
    bool truncated_{};
    Json examples_ = Json::array();
  public:
    void observe(const reconstruction::Observation& observation,
                 const std::vector<reconstruction::SpriteGroup>& groups, std::uint64_t videoDigest) {
        auto reversed = groups;
        if (frames_) std::reverse(reversed.begin(), reversed.end());
        original_.update(observation, groups);
        reordered_.update(observation, reversed);
        for (unsigned i=0;i<2;++i) {
            const auto& tracks=i?reordered_.tracks():original_.tracks();
            std::set<std::uint64_t> retained;
            for (const auto& visual:tracks) {
                const auto& track=visual.track;
                retained.insert(track.id);
                origins_[i].try_emplace(track.id,std::to_string(track.first)+"/"+track.object.source);
            }
            std::erase_if(origins_[i],[&](const auto& item){return !retained.contains(item.first);});
        }
        ++frames_;
        Json rows=Json::array();
        const bool retain=inputs_.size()<512 && retainedGroups_+groups.size()<=32768;
        for (const auto& group : groups) {
            const auto active = [&](const reconstruction::VisualTrack& value) {
                return !value.track.removed && value.track.last == observation.frame &&
                       value.track.object.source == group.key;
            };
            const auto a = std::ranges::find_if(original_.tracks(), active);
            const auto b = std::ranges::find_if(reordered_.tracks(), active);
            demand(a != original_.tracks().end() && b != reordered_.tracks().end(),
                   "Visual group missing from persistent tracking");
            ++groups_;
            const auto& normalOrigin=origins_[0].at(a->track.id);
            const auto& reverseOrigin=origins_[1].at(b->track.id);
            continuityDifferences_+=normalOrigin!=reverseOrigin;
            if(retain) rows.push_back(Json{{"source",group.key},
                {"position",{a->track.object.position.x,a->track.object.position.y,a->track.object.position.z}},
                {"appearance",std::to_string(group.signature.paletteIndependent)},{"ambiguous",group.ambiguous},
                {"normalOrigin",normalOrigin},{"reverseOrigin",reverseOrigin}});
            if (a->track.id == b->track.id) continue;
            ++differences_;
            const bool unambiguous = a->identity != reconstruction::Identity::ambiguous &&
                                     b->identity != reconstruction::Identity::ambiguous;
            unambiguousDifferences_ += unambiguous;
            if (examples_.size() < 16)
                examples_.push_back(Json{{"frame",observation.frame},{"source",group.key},
                    {"originalTrack",a->track.id},{"reorderedTrack",b->track.id},
                    {"bothUnambiguous",unambiguous}});
        }
        if(retain) {
            inputs_.push_back(Json{{"frame",observation.frame},{"videoDigest",videoDigest},{"groups",rows}});
            retainedGroups_+=groups.size();
        } else truncated_=true;
    }
    Json inputs() const { return Json{{"format","mrr-private-track-inputs"},{"version",1},
        {"truncated",truncated_},{"frames",inputs_},
        {"scope","Bounded copied screen-group evidence; no semantic labels, source pixels, ROM or RAM payloads"}}; }
    Json summary() const {
        return Json{{"format","mrr-visual-track-order-check"},{"version",1},{"frames",frames_},
            {"groupObservations",groups_},{"differentTrackAssignments",differences_},
            {"unambiguousDifferentAssignments",unambiguousDifferences_},{"examples",examples_},
            {"differentContinuityAssignments",continuityDifferences_},
            {"scope","Same source observations; reverse group iteration after the shared initial frame. "
                     "Checks association order dependence, not semantic identity accuracy or replay determinism."}};
    }
};
Json visualGroupRows(std::span<const reconstruction::SpriteGroup> groups) {
    Json rows=Json::array();
    for(const auto& group:groups)
        rows.push_back(Json{{"key",group.key},{"members",group.members},{"ambiguous",group.ambiguous},
            {"status",reconstruction::statusName(group.evidence.status)},{"score",group.evidence.score},
            {"reasons",group.evidence.reasons},
            {"boundsXYXY",{group.bounds.min.x,group.bounds.min.y,group.bounds.max.x,group.bounds.max.y}}});
    return rows;
}
reconstruction::Observation legacyTransparentParts(const reconstruction::Observation& corrected,
                                                   const GraphicsFrameState& source) {
    // Replay only the removed recognition policy on the same immutable source.
    // Native observations and production recognition are never changed.
    auto legacy=corrected;
    legacy.sprites.clear();
    legacy.transparentSprites=0;
    for(const auto& sprite:source.sprites) {
        if(sprite.hidden) continue;
        const auto id="sprite/"+std::to_string(sprite.slot);
        const auto found=std::ranges::find(corrected.sprites,id,&reconstruction::SpriteSample::source);
        if(found!=corrected.sprites.end()) {legacy.sprites.push_back(*found); continue;}
        const auto image=spritePatternImage(source,sprite);
        demand(image && std::ranges::all_of(image->indices,[](auto index){return index==0;}),
               "Legacy transparency model may restore only proven complete empty source images");
        reconstruction::SpriteSample sample;
        sample.source=id;
        sample.graphicsAddress="pattern/"+std::to_string(sprite.patternBank)+"/"+std::to_string(sprite.pattern);
        sample.bounds={{float(sprite.x),float(sprite.y),0},
                       {float(sprite.x+int(sprite.width)),float(sprite.y+int(sprite.height)),0}};
        sample.palette=sprite.palette; sample.priority=sprite.priority;
        sample.signature=reconstruction::imageSignature({sprite.width,sprite.height,
            std::vector<std::uint8_t>(sprite.width*sprite.height*4)});
        sample.signatureCoverage=reconstruction::SpriteSignatureCoverage::complete;
        legacy.sprites.push_back(std::move(sample));
    }
    return legacy;
}
Json benchmarkAnalysis(const ICartridgeBackend& backend, const analysis::Context& context,
                       const std::vector<GraphicsFrameState>& source,
                       const std::function<bool()>& cancelled) {
    using Clock = std::chrono::steady_clock;
    constexpr unsigned warmups = 8, samples = 64;
    demand(!source.empty() && source.size() <= 8, "Capture up to eight NES source frames before benchmarking");
    std::array<std::vector<double>,5> times;
    std::uint64_t expectedFingerprint{};
    std::size_t sprites{}, groups{}, ambiguous{}, complete{}, partial{};
    const auto before = backend.frameNumber();
    demand(std::holds_alternative<std::uint64_t>(before), "Benchmark frame unavailable");
    for(unsigned trial=0;trial<warmups+samples;++trial) {
        if(cancelled && cancelled()) return Json{{"cancelled",true}};
        const auto extractionBegin=Clock::now();
        const auto extracted=hardwareGraphics(backend);
        const auto extractionEnd=Clock::now();
        demand(extracted && extracted->number==source.back().number,
               "Frozen extraction frame changed during analysis benchmark");
        std::vector<reconstruction::Observation> observations;
        observations.reserve(source.size());
        const auto begin=Clock::now();
        for(const auto& frame:source) observations.push_back(reconstruction::observe2D(context,frame));
        const auto observationEnd=Clock::now();
        const auto observationMs=std::chrono::duration<double,std::milli>(observationEnd-begin).count();
        const auto grouped=reconstruction::groupSprites(observations);
        const auto groupingEnd=Clock::now();
        reconstruction::VisualTracker tracker;
        tracker.update(observations.back(),grouped);
        const auto trackingEnd=Clock::now();
        reconstruction::VisualTracker persistent;
        for (std::size_t i=0;i+1<observations.size();++i)
            persistent.update(observations[i],reconstruction::groupSprites(
                std::span<const reconstruction::Observation>(observations.data(),i+1)));
        const auto persistentBegin=Clock::now();
        persistent.update(observations.back(),grouped);
        const auto persistentEnd=Clock::now();
        // Consume results outside the timing windows, and reject changed output
        // fingerprints across repetitions on the identical immutable input.
        std::uint64_t fingerprint=14695981039346656037ULL;
        const auto mix=[&](std::uint64_t value){fingerprint=(fingerprint^value)*1099511628211ULL;};
        sprites=complete=partial=0;
        for(const auto& observation:observations) for(const auto& sprite:observation.sprites) {
            ++sprites; complete+=sprite.signatureCoverage==reconstruction::SpriteSignatureCoverage::complete;
            partial+=sprite.signatureCoverage==reconstruction::SpriteSignatureCoverage::firstTile;
            mix(sprite.signature.exact); mix(sprite.signature.secondary); mix(sprite.signature.paletteIndependent);
        }
        groups=grouped.size(); ambiguous=0;
        for(const auto& group:grouped) {mix(group.signature.exact); mix(group.members.size()); ambiguous+=group.ambiguous;}
        mix(tracker.tracks().size());
        for (const auto& value:persistent.tracks()) { mix(value.track.id); mix(value.track.last); mix(unsigned(value.identity)); }
        if(trial==0) expectedFingerprint=fingerprint;
        demand(fingerprint==expectedFingerprint,"Frozen analysis output changed across benchmark repetitions");
        if(trial>=warmups) {
            times[0].push_back(std::chrono::duration<double,std::milli>(extractionEnd-extractionBegin).count());
            times[1].push_back(observationMs/static_cast<double>(source.size()));
            times[2].push_back(std::chrono::duration<double,std::milli>(groupingEnd-observationEnd).count());
            times[3].push_back(std::chrono::duration<double,std::milli>(trackingEnd-groupingEnd).count());
            times[4].push_back(std::chrono::duration<double,std::milli>(persistentEnd-persistentBegin).count());
        }
    }
    demand(backend.frameNumber()==before,"Analysis benchmark advanced the native frame");
    const auto stats=[](std::vector<double> values) {
        std::ranges::sort(values);
        const auto n=values.size();
        return Json{{"samples",n},{"median",(values[(n-1)/2]+values[n/2])/2},
                    {"p95",values[(n*95+99)/100-1]},{"maximum",values.back()}};
    };
    Json frames=Json::array();
    for(const auto& frame:source) frames.push_back(frame.number);
    return Json{{"format","mrr-frozen-analysis-benchmark"},{"version",2},{"cancelled",false},
                {"context",{{"backend",context.backend},{"system",context.console},{"romSha256",context.romHash},
                            {"revision",context.revision},{"configuration",context.configuration}}},
                {"warmups",warmups},{"repetitions",samples},{"sourceFrames",frames},
                {"nativeFrame",std::get<std::uint64_t>(before)},{"nativeFrameUnchanged",true},
                {"spriteSamplesPerHistory",sprites},{"completeDescriptors",complete},{"firstTileDescriptors",partial},
                {"addressOnlyDescriptors",sprites-complete-partial},{"latestFrameGroups",groups},
                {"ambiguousLatestGroups",ambiguous},{"outputFingerprint",expectedFingerprint},
                {"extractionMsPerLatestFrame",stats(times[0])},{"observationMsPerFrame",stats(times[1])},
                {"groupingMsPerHistory",stats(times[2])},{"initialTrackingMsPerPublication",stats(times[3])},
                {"persistentTrackingMsPerLatestFrame",stats(times[4])},
                {"scope","Frozen NES snapshots only. Extraction decodes the latest published snapshot; observation averages an up-to-eight-frame batch; grouping uses that history; initial tracking publishes once into a fresh tracker. Persistent tracking measures the final update after untimed prefill from earlier frozen frames. Excludes emulator stepping, rendering, UI, IO and longer histories. Timings are measurements, not correctness or real-time guarantees."}};
}
struct SpriteSignatureMeasurements {
    std::uint64_t samples{}, tall{}, flipped{}, referencePixels{}, legacyPixels{},
        legacyMismatches{}, correctedMismatches{}, unavailable{}, legacyAliases{}, correctedAliases{},
        transparentSprites{}, transparentFilterErrors{};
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
            bool opaque{};
            for (unsigned y = 0; y < sprite.height; ++y) for (unsigned x = 0; x < sprite.width; ++x) {
                const auto index = source.spritePixel(sprite.slot, x, y), at = (y * sprite.width + x) * 4;
                expected.rgba[at] = expected.rgba[at + 1] = expected.rgba[at + 2] = std::uint8_t(index * 85);
                expected.rgba[at + 3] = index ? 255 : 0;
                opaque |= index!=0;
            }
            if(!opaque) {
                ++transparentSprites;
                transparentFilterErrors += sample!=observation.sprites.end();
                continue;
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
            {"transparentSpritesFiltered",transparentSprites},{"transparentFilterErrors",transparentFilterErrors},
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
    demand(!options.benchmarkAnalysis || manifest.system=="nes-ntsc" || manifest.system=="nes-pal" || manifest.system=="famicom",
           "Frozen analysis benchmarking currently requires an existing NES scenario");
    manifest.repeat = 1;
    manifest.required = {true, false, false, false, false, false};
    manifest.mode = "extraction";
    if (manifest.memory.empty())
        manifest.memory = {{"cpu-ram", 0, 2048, {}}};
    std::filesystem::create_directories(options.output);
    std::array<analysis::Recording, 3> recordings;
    std::array<Report, 3> reports;
    std::vector<reconstruction::Observation> graphicsHistory;
    std::vector<reconstruction::Observation> legacyTransparencyHistory;
    Json checkpointGroups=Json::array();
    std::vector<GraphicsFrameState> benchmarkSource;
    Json benchmark=Json::object();
    std::uint64_t sampledPixels{}, legacyBankErrors{}, correctedBankErrors{};
    SpriteSignatureMeasurements signatures;
    TrackOrderMeasurements trackOrder;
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
                        legacyTransparencyHistory.push_back(legacyTransparentParts(observation,*raw));
                        if(legacyTransparencyHistory.size()>8) legacyTransparencyHistory.erase(legacyTransparencyHistory.begin());
                        if(options.benchmarkAnalysis) {
                            benchmarkSource.push_back(*raw);
                            if(benchmarkSource.size()>8) benchmarkSource.erase(benchmarkSource.begin());
                        }
                        graphicsHistory.push_back(std::move(observation));
                        if (graphicsHistory.size() > 8)
                            graphicsHistory.erase(graphicsHistory.begin());
                        if (graphicsHistory.back().frame > manifest.warmup)
                            trackOrder.observe(graphicsHistory.back(), reconstruction::groupSprites(graphicsHistory),
                                runner.latest()->snapshot ? runner.latest()->snapshot->videoDigest : 0);
                        if(checkpointGroups.size()<16 &&
                           std::ranges::binary_search(manifest.checkpoints,unsigned(graphicsHistory.back().frame))) {
                            Json frames=Json::array();
                            for(const auto& observed:graphicsHistory) frames.push_back(observed.frame);
                            checkpointGroups.push_back(Json{{"frame",graphicsHistory.back().frame},{"historyFrames",frames},
                                {"transparentPrimitivesOmitted",graphicsHistory.back().transparentSprites},
                                {"videoDigest",runner.latest()->snapshot ? Json(runner.latest()->snapshot->videoDigest) : Json(nullptr)},
                                {"groups",visualGroupRows(reconstruction::groupSprites(graphicsHistory))},
                                {"legacyTransparentGroups",visualGroupRows(reconstruction::groupSprites(legacyTransparencyHistory))}});
                        }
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
        if(trial==1 && options.benchmarkAnalysis) {
            benchmark=benchmarkAnalysis(*host.backend(),runner.recording().context,benchmarkSource,cancelled);
            benchmark["captureReport"]=reports[trial].id;
            analysis::writeLocalJson(options.output,"analysis-benchmark.private.json",benchmark.dump(2));
            if(benchmark.at("cancelled").get<bool>()) return 3;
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
    Json grouping = {{"format","mrr-private-visual-groups"},{"version",1},{"sha256",manifest.sha256},
                     {"system",manifest.system},{"space","screen"},{"checkpoints",checkpointGroups},
                     {"legacyTransparencyModel","Removed inclusion of complete zero-index source images, reconstructed in original source order on identical observations; no native fault or altered input"},
                     {"checkpointLimit",16},{"checkpointLimitReached",checkpointGroups.size()==16},
                     {"frames", graphicsHistory.size()},
                     {"semanticIdentity", "unavailable; visual grouping candidates only"}};
    if (!graphicsHistory.empty())
    {
        const auto groups = reconstruction::groupSprites(graphicsHistory);
        grouping["groups"] = visualGroupRows(groups);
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
                      {"analysisBenchmark",benchmark},
                      {"persistentTrackOrder",trackOrder.summary()},
                      {"patternReference", "Captured PPU sprite-control state and the pre-existing NES sprite sampler; "
                                           "not semantic or perceptual ground truth"},
                      {"comparedFrames", comparison.compared},
                      {"firstDifference", comparison.firstDifference},
                      {"differences", comparison.differences},
                      {"scope", "Complete recorded input/frame timelines, selected RAM windows and native framebuffer "
                                "digests; not complete emulator-state equivalence"},
                      {"analysis", finding}};
    analysis::writeLocalJson(options.output, "input-diagnostics.json", authority.dump(2));
    auto trackingInputs=trackOrder.inputs();
    trackingInputs["sha256"]=manifest.sha256;
    trackingInputs["system"]=manifest.system;
    trackingInputs["captureReport"]=reports[1].id;
    trackingInputs["nativeCaptureEqual"]=comparison.equal;
    analysis::writeLocalJson(options.output,"tracking-inputs.private.json",trackingInputs.dump(2));
    std::cout << "Native versus capture observations: " << (comparison.equal ? "equal" : "different") << "; "
              << comparison.compared << " frames; " << candidates.size()
              << " inferred candidates (not semantic ground truth)\n";
    return comparison.equal && !signatures.correctedMismatches && !signatures.unavailable && !signatures.transparentFilterErrors ?
        (controlPrefixEqual && responseFrames ? 0 : 2) : 1;
}
} // namespace mrr::compatibility
