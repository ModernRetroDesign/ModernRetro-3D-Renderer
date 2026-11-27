// SPDX-License-Identifier: MIT
#include "CompatibilityJson.hpp"
#include <ctime>
#include <atomic>

namespace mrr::compatibility {
using namespace detail;
namespace {
std::string utc() {
    const auto now = std::time(nullptr);
    std::tm value{};
#ifdef _WIN32
    gmtime_s(&value, &now);
#else
    gmtime_r(&now, &value);
#endif
    char buffer[32]{};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &value);
    return buffer;
}
std::uint64_t memoryDigest(const analysis::Snapshot &snapshot) {
    if (snapshot.regions.empty())
        return 0;
    Json memory = Json::array();
    for (const auto &r : snapshot.regions)
        memory.push_back(Json{{"identity", regionJson(r.identity)},
                              {"offset", r.offset},
                              {"size", r.declaredSize ? r.declaredSize : r.bytes.size()},
                              {"digest", r.referenceDigest.value_or(analysis::contentDigest(r.bytes))}});
    const auto text = memory.dump();
    return analysis::contentDigest(std::as_bytes(std::span(text)));
}
std::uint64_t graphicsDigest(std::span<const analysis::GraphicsReference> refs) {
    if (refs.empty())
        return 0;
    Json graphics = Json::array();
    for (const auto &g : refs)
        graphics.push_back(Json{{"kind", unsigned(g.kind)},
                                {"identity", g.identity},
                                {"source", g.source},
                                {"semantic", optional(g.semanticId)},
                                {"position", vectorJson(g.position)},
                                {"space", unsigned(g.space)},
                                {"shape", g.shapeSignature},
                                {"appearance", g.appearanceSignature},
                                {"command", g.command},
                                {"layer", g.layer}});
    const auto text = graphics.dump();
    return analysis::contentDigest(std::as_bytes(std::span(text)));
}
Issue failure(std::string code, std::string subsystem, std::string summary, Severity severity = Severity::blocking,
              unsigned frame = 0) {
    Issue i;
    i.code = std::move(code);
    i.subsystem = std::move(subsystem);
    i.summary = std::move(summary);
    i.severity = severity;
    i.frame = frame;
    i.hypothesis = false;
    return i;
}
unsigned issueStage(const Issue &i) {
    if (i.subsystem == "emulation" || i.subsystem == "input" || i.subsystem == "timing")
        return 0;
    if (i.subsystem == "extraction")
        return 1;
    if (i.subsystem == "memory" || i.subsystem == "identification" || i.subsystem == "tracking")
        return 2;
    if (i.subsystem == "camera" || i.subsystem == "reconstruction")
        return 3;
    return 4;
}
std::uint64_t semanticDigest(const FrameState &frame) {
    Json objects = Json::array();
    for (const auto &o : frame.objects)
        objects.push_back(Json{{"id", optional(o.id)},
                               {"type", unsigned(o.type)},
                               {"position", vectorJson(o.transform.position)},
                               {"rotation", vectorJson(o.transform.rotation)},
                               {"scale", vectorJson(o.transform.scale)},
                               {"visible", o.visible},
                               {"clip", o.animation ? o.animation->clip : ""},
                               {"clock", o.animation ? o.animation->seconds : 0},
                               {"pose", o.poseRevision},
                               {"health", o.actor ? o.actor->health : 0}});
    const auto text = Json{{"objects", objects}, {"camera", frame.camera ? cameraJson(*frame.camera) : Json()}}.dump();
    return analysis::contentDigest(std::as_bytes(std::span(text)));
}
} // namespace
void Runner::start(Manifest manifest, IScenarioHost &host, RunOptions options) {
    demand(!running_, "Compatibility scenario is already running");
    manifest_ = Manifest::parse(manifest.serialize(), limits_);
    if (options.repeat) {
        demand(*options.repeat && *options.repeat <= 16, "Repeat override out of range");
        manifest_.repeat = *options.repeat;
    }
    host_ = &host;
    options_ = std::move(options);
    report_ = {};
    static std::atomic<unsigned> serial{};
    report_.id = manifest_.id.substr(0, 80) + "-" + stamp() + "-" + std::to_string(++serial);
    report_.scenario = manifest_.id;
    report_.backend.id = manifest_.backend;
    report_.date = utc();
    report_.system = manifest_.system;
    report_.sha256 = manifest_.sha256;
    report_.initial = manifest_.initial;
    report_.configuration = manifest_.configuration;
    report_.planned = manifest_.frameCount() * manifest_.repeat;
    report_.manifest = manifest_.serialize();
    latest_.reset();
    checkpoint_.reset();
    baseline_ = {};
    recording_ = {};
    timings_.clear();
    memorySamples_.clear();
    repetition_ = 0;
    running_ = true;
    open();
}
void Runner::open() {
    try {
        const auto prior = info_;
        info_ = host_->open(manifest_, options_.content);
        if (repetition_ &&
            (prior.backend.id != info_.backend.id || prior.backend.version != info_.backend.version ||
             prior.backend.commit != info_.backend.commit || prior.backend.binaryDigest != info_.backend.binaryDigest ||
             prior.gameProfile != info_.gameProfile || prior.visualProfile != info_.visualProfile ||
             prior.gameRevision != info_.gameRevision || prior.visualRevision != info_.visualRevision ||
             prior.environment.configuration != info_.environment.configuration ||
             prior.environment.hardwareRendering != info_.environment.hardwareRendering)) {
            report_.issues.push_back(failure("replay.preconditions-changed", "profile",
                                             "Backend/profile/render configuration changed between repeats; no "
                                             "deterministic comparison was claimed"));
            finish(Outcome::blocked);
            return;
        }
        demand(info_.context.console == manifest_.system && info_.context.romHash == manifest_.sha256 &&
                   info_.context.backend == manifest_.backend,
               "Loaded system/hash/backend differs from scenario; filenames are not identity");
        demand(manifest_.backendVersion.empty() || info_.backend.version == manifest_.backendVersion,
               "Required emulator version differs");
        demand(manifest_.backendCommit.empty() || info_.backend.commit == manifest_.backendCommit,
               "Required emulator commit differs");
        demand(manifest_.backendBinaryDigest.empty() || info_.backend.binaryDigest == manifest_.backendBinaryDigest,
               "Required emulator binary digest differs");
        demand(manifest_.gameProfile.empty() || info_.gameProfile == manifest_.gameProfile,
               "Required game profile unavailable/mismatched");
        demand(manifest_.visualProfile.empty() || info_.visualProfile == manifest_.visualProfile,
               "Required visual profile unavailable/mismatched");
        demand(manifest_.gameRevision.empty() || info_.gameRevision == manifest_.gameRevision,
               "Required game profile revision differs");
        demand(manifest_.visualRevision.empty() || info_.visualRevision == manifest_.visualRevision,
               "Required visual profile revision differs");
        if (repetition_ && info_.context != baseline_.context) {
            report_.issues.push_back(
                failure("replay.context", "emulation", "Backend/revision/configuration changed between repeats"));
            finish(Outcome::diverged);
            return;
        }
        report_.backend = info_.backend;
        report_.environment = info_.environment;
        report_.gameProfile = info_.gameProfile;
        report_.visualProfile = info_.visualProfile;
        report_.gameRevision = info_.gameRevision;
        report_.visualRevision = info_.visualRevision;
        report_.limitations = info_.limitations;
        if (manifest_.comparisonStart > 1)
            report_.limitations.push_back(
                "Repeat equality begins at scenario frame " + std::to_string(manifest_.comparisonStart) + ": " +
                manifest_.comparisonReason + "; earlier executed/recorded frames are outside the equality claim");
        if (manifest_.required[4] && !info_.environment.hardwareRendering) {
            report_.issues.push_back(
                failure("renderer.unavailable", "rendering",
                        "Required hardware rendering is unavailable; semantic staging is not a rendered pass",
                        Severity::information));
            finish(Outcome::skipped);
            return;
        }
        recording_ = {};
        recording_.context = info_.context;
        recording_.id = manifest_.id;
        recording_.gameProfile = info_.gameProfile;
        recording_.initialState = manifest_.initial == "cold-load" ? "reload" : manifest_.initial;
        recording_.resetAnchored = manifest_.initial == "cold-load" || manifest_.initial == "reset";
        recording_.selections = manifest_.memory;
        recording_.byteBudget = limits_.recordingBytes;
        recording_.frameBudget = limits_.frames;
        tracking_.clear();
        latest_.reset();
        step_ = 0;
        report_.repetition = repetition_ + 1;
    } catch (const IntegrationLoadLimitation &error) {
        report_.issues.push_back(failure("integration.load-limitation", "integration", error.what()));
        finish(Outcome::blocked);
    } catch (const std::exception &error) {
        report_.issues.push_back(failure("scenario.precondition", "emulation", error.what()));
        finish(Outcome::blocked);
    }
}
bool Runner::advance(unsigned frames) {
    if (!running_)
        return true;
    demand(frames && frames <= 4096, "Invalid compatibility work slice");
    for (unsigned n = 0; n < frames && running_; ++n) {
        const auto beforeFrame = host_->observedFrame();
        const auto completedBefore = report_.executed;
        const auto next = step_ + 1;
        try {
            const bool atCheckpoint = std::ranges::binary_search(manifest_.checkpoints, next);
            const bool referencePixels = std::ranges::any_of(
                manifest_.references, [&](const auto &c) { return c.frame == next && !c.referenceImage.empty(); });
            auto frame =
                host_->advance(manifest_.inputAt(next), atCheckpoint && (manifest_.captureImages || referencePixels));
            const auto diagnosticsStart = std::chrono::steady_clock::now();
            if (beforeFrame)
                demand(frame.backendFrame == *beforeFrame + 1,
                       "Native host did not execute exactly one requested frame");
            frame.step = next;
            demand(frame.emulated && frame.backendFrame, "Host did not execute an actual emulator frame");
            demand(frame.presented.size() <= limits_.objects && frame.graphics.size() <= 1024,
                   "Captured observation count exceeded");
            if (latest_)
                demand(frame.backendFrame > latest_->backendFrame, "Backend frame failed to advance");
            if (!frame.snapshot) {
                auto snapshot = std::make_shared<analysis::Snapshot>();
                snapshot->context = info_.context;
                snapshot->frame = frame.backendFrame;
                frame.snapshot = std::move(snapshot);
            }
            demand(frame.snapshot->context == info_.context, "Captured context differs from loaded content");
            analysis::Observation observation{frame.snapshot,           manifest_.inputAt(next),
                                              analysis::Action::custom, "compatibility scenario",
                                              frame.graphics,           frame.decoded};
            if (repetition_ && next >= manifest_.comparisonStart) {
                demand(step_ < baseline_.frames.size(), "Repeat exceeded baseline timeline");
                const auto &expected = baseline_.frames[step_];
                bool divergent{}, comparable{};
                std::vector<std::string> differences;
                auto left = std::make_shared<analysis::Snapshot>(*expected.snapshot),
                     right = std::make_shared<analysis::Snapshot>(*frame.snapshot);
                if (!manifest_.compareVideo)
                    left->videoDigest = right->videoDigest = 0;
                if (!manifest_.compareMemory) {
                    left->regions.clear();
                    right->regions.clear();
                }
                if (left->videoDigest || !left->regions.empty()) {
                    comparable = true;
                    analysis::Recording a, b;
                    a.context = b.context = info_.context;
                    auto previous = expected, current = observation;
                    previous.snapshot = left;
                    current.snapshot = right;
                    previous.decoded.reset();
                    current.decoded.reset();
                    a.frames = {previous};
                    b.frames = {current};
                    const auto comparison = analysis::compareRecordings(a, b);
                    divergent = !comparison.equal;
                    differences = comparison.differences;
                }
                if (manifest_.compareGraphics && (!expected.graphics.empty() || !frame.graphics.empty()))
                    comparable = true;
                if (manifest_.compareGraphics && graphicsDigest(expected.graphics) != graphicsDigest(frame.graphics)) {
                    divergent = true;
                    differences.push_back("Graphics command/reference fingerprint differs");
                    for (const auto &ref : frame.graphics) {
                        const auto old =
                            std::ranges::find(expected.graphics, ref.identity, &analysis::GraphicsReference::identity);
                        if (old == expected.graphics.end() ||
                            graphicsDigest(std::span(&*old, 1)) != graphicsDigest(std::span(&ref, 1))) {
                            differences.push_back("First changed graphics identity: " + ref.identity);
                            break;
                        }
                    }
                }
                if (divergent) {
                    report_.firstDivergence = next;
                    auto i = failure(
                        "replay.divergence", "timing",
                        "Earliest observed raw-state/video/graphics divergence; later semantic comparisons stopped",
                        Severity::invalid, unsigned(frame.backendFrame));
                    i.evidence = std::move(differences);
                    i.hypothesis = true;
                    report_.issues.push_back(std::move(i));
                    recording_.append(std::move(observation));
                    ++report_.executed;
                    latest_ = std::move(frame);
                    finish(Outcome::diverged);
                    return true;
                }
                if (expected.decoded && frame.decoded &&
                    semanticDigest(*expected.decoded) != semanticDigest(*frame.decoded)) {
                    report_.firstDivergence = next;
                    report_.issues.push_back(
                        failure("replay.semantic-divergence", "memory",
                                "Raw compared outputs agree, but decoded object/camera/animation metadata differs",
                                Severity::invalid, unsigned(frame.backendFrame)));
                    recording_.append(std::move(observation));
                    ++report_.executed;
                    latest_ = std::move(frame);
                    finish(Outcome::diverged);
                    return true;
                }
                if (expected.decoded && frame.decoded)
                    comparable = true;
                if (comparable)
                    ++report_.compared;
            }
            recording_.append(std::move(observation));
            ++step_;
            ++report_.executed;
            if (step_ > manifest_.warmup)
                for (const auto &[stage, time] : frame.timings) {
                    demand(std::isfinite(time) && time >= 0 && timings_[stage].size() < 65536,
                           "Invalid/excessive timing sample");
                    timings_[stage].push_back(time);
                }
            if (frame.fallback && !atCheckpoint && report_.issues.size() < limits_.issues &&
                std::ranges::none_of(report_.issues,[&](const auto& issue) {
                    return issue.code=="graphics.source-fallback"&&issue.summary==
                        (frame.graphicsReason.empty()?"Original-video fallback retained":frame.graphicsReason);
                })) {
                auto i =
                    failure("graphics.source-fallback", "extraction",
                            frame.graphicsReason.empty() ? "Original-video fallback retained" : frame.graphicsReason,
                            Severity::information, unsigned(frame.backendFrame));
                report_.issues.push_back(std::move(i));
            }
            const auto tracks = tracking_.update(frame.backendFrame, frame.presented);
            if (!atCheckpoint)
                for (auto issue : tracks.issues) {
                    issue.frame = frame.backendFrame;
                    report_.issues.push_back(std::move(issue));
                }
            if (atCheckpoint) {
                auto evaluation = evaluateFrame(manifest_, frame, latest_ ? &*latest_ : nullptr);
                evaluation.metrics.insert(evaluation.metrics.end(), tracks.metrics.begin(), tracks.metrics.end());
                evaluation.issues.insert(evaluation.issues.end(), tracks.issues.begin(), tracks.issues.end());
                bool observedReplacement{};
                if (frame.decoded)
                    for (const auto &object : frame.presented)
                        if (object.visible && object.source &&
                            (object.kind == "sprite" || object.kind == "mesh" || object.kind == "material")) {
                            const auto source =
                                std::ranges::find(frame.decoded->objects, object.source, &ObjectState::id);
                            if (source != frame.decoded->objects.end())
                                for (const auto &binding : manifest_.bindings)
                                    if ((!binding.object || binding.object == source->id) &&
                                        (!binding.type || binding.type == source->type))
                                        observedReplacement = true;
                        }
                const std::array available{
                    frame.emulated && frame.videoAvailable,
                    frame.extracted,
                    frame.decoded.has_value(),
                    frame.scene,
                    frame.rendered && frame.scene && manifest_.mode == "replacement" && observedReplacement,
                    frame.rendered && frame.scene && manifest_.mode == "replacement" && observedReplacement};
                for (unsigned stage = 0; stage < 6; ++stage) {
                    if (stage == 5 && !manifest_.required[stage])
                        continue;
                    auto &state = report_.stages[stage];
                    if (!manifest_.required[stage] && stage > 0 && !available[stage])
                        continue;
                    const auto evidence =
                        "checkpoint " + std::to_string(step_) + " / source frame " + std::to_string(frame.backendFrame);
                    state.scenarios = {manifest_.id};
                    if (state.evidence.size() < limits_.checkpoints)
                        state.evidence.push_back(evidence);
                    if (available[stage]) {
                        if (state.status != Status::regression && state.status != Status::blocked &&
                            state.status != Status::partial)
                            state.status = Status::verified;
                        if(stage==1&&frame.extractionPartial) {
                            state.status=Status::partial;
                            if(state.limitations.size()<limits_.checkpoints)
                                state.limitations.push_back("Raw capture is available, but unsupported or dropped observations prevent full extraction verification");
                        }
                    } else {
                        state.status = frame.fallback ? Status::partial : Status::blocked;
                        state.limitations.push_back("Required observation unavailable at " + evidence);
                        if (manifest_.required[stage])
                            evaluation.issues.push_back(
                                failure("capability.unavailable", "capability",
                                        "Required stage " + std::to_string(stage + 1) + " unavailable at checkpoint",
                                        Severity::blocking, unsigned(frame.backendFrame)));
                    }
                }
                for (const auto &i : evaluation.issues)
                    if (i.severity == Severity::invalid) {
                        auto &failed = report_.stages[issueStage(i)];
                        failed.status = Status::regression;
                        failed.scenarios = {manifest_.id};
                        if (failed.evidence.empty())
                            failed.evidence = {"Failed checkpoint " + std::to_string(step_)};
                        if (manifest_.required[5]) {
                            report_.stages[5].status = Status::regression;
                            report_.stages[5].scenarios = {manifest_.id};
                            if (report_.stages[5].evidence.empty())
                                report_.stages[5].evidence = {"Failed checkpoint " + std::to_string(step_)};
                        }
                    }
                demand(report_.checkpoints.size() < limits_.checkpoints * manifest_.repeat,
                       "Checkpoint report budget exceeded");
                CheckpointResult result;
                result.step = step_;
                result.frame = frame.backendFrame;
                result.metrics = std::move(evaluation.metrics);
                result.issues = std::move(evaluation.issues);
                result.objects = frame.presented;
                result.camera = frame.camera;
                result.videoDigest = frame.snapshot->videoDigest;
                result.memoryDigest = memoryDigest(*frame.snapshot);
                result.graphicsDigest = graphicsDigest(frame.graphics);
                report_.checkpoints.push_back(std::move(result));
                checkpoint_ = frame;
            }
            if (step_ > manifest_.warmup) {
                timings_["diagnostics-wall"].push_back(
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - diagnosticsStart)
                        .count());
                for (const auto &metric : frame.measurements)
                    if (metric.unit == "bytes" && metric.value) {
                        demand(std::isfinite(*metric.value) && *metric.value >= 0 &&
                                   memorySamples_[metric.name].size() < 65536,
                               "Invalid memory sample");
                        memorySamples_[metric.name].push_back(*metric.value);
                    }
                memorySamples_["memory.accounted"].push_back(double(frame.accountedBytes));
                if (frame.rendered)
                    memorySamples_["gpu.targets"].push_back(double(frame.gpuBytes));
            }
            latest_ = std::move(frame);
            if (step_ == manifest_.frameCount()) {
                bool invalid{}, blocked{};
                for (const auto &checkpoint : report_.checkpoints)
                    for (const auto &issue : checkpoint.issues) {
                        invalid |= issue.severity == Severity::invalid;
                        blocked |= issue.severity == Severity::blocking;
                    }
                if (++repetition_ < manifest_.repeat) {
                    if (repetition_ == 1)
                        baseline_ = recording_;
                    open();
                } else if (manifest_.requireDeterminism && manifest_.repeat > 1 && report_.compared == 0) {
                    report_.issues.push_back(failure(
                        "replay.no-reference", "timing",
                        "No comparable output observations; repeated inputs alone do not establish determinism"));
                    finish(Outcome::blocked);
                } else
                    finish(invalid ? Outcome::failed : blocked ? Outcome::blocked : Outcome::passed);
            }
        } catch (const IntegrationLoadLimitation &error) {
            const auto afterFrame=host_->observedFrame();
            if(beforeFrame&&afterFrame&&*afterFrame>*beforeFrame&&report_.executed==completedBefore&&report_.executed<report_.planned)++report_.executed;
            report_.issues.push_back(failure("integration.save-limitation","integration",error.what(),Severity::blocking,next));
            finish(Outcome::blocked);
        } catch (const std::exception &error) {
            const auto afterFrame = host_->observedFrame();
            if (beforeFrame && afterFrame && *afterFrame > *beforeFrame && report_.executed == completedBefore &&
                report_.executed < report_.planned)
                ++report_.executed;
            report_.issues.push_back(failure("scenario.execution", "emulation", error.what(), Severity::invalid, next));
            finish(Outcome::failed);
        }
    }
    return !running_;
}
void Runner::finish(Outcome outcome) {
    running_ = false;
    if ((outcome == Outcome::passed || outcome == Outcome::blocked) &&
        std::ranges::any_of(report_.issues, [](const auto &i) { return i.severity == Severity::invalid; }))
        outcome = Outcome::failed;
    report_.outcome = outcome;
    const bool incomplete = report_.executed < report_.planned ||
                            report_.checkpoints.size() < manifest_.checkpoints.size() * manifest_.repeat ||
                            outcome == Outcome::diverged;
    if (incomplete)
        for (auto &stage : report_.stages)
            if (stage.status == Status::verified) {
                stage.status = Status::partial;
                stage.limitations.push_back("Scenario did not finish every required checkpoint/repeat; completed "
                                            "observations are partial evidence");
            }
    for (const auto &[stage, values] : timings_)
        report_.timings[stage] = distribution(values);
    for (const auto &[stage, values] : memorySamples_)
        report_.memoryBytes[stage] = distribution(values);
    if (outcome == Outcome::blocked || outcome == Outcome::skipped)
        for (unsigned s = 0; s < 6; ++s)
            if (manifest_.required[s] && report_.stages[s].status == Status::notTested) {
                auto &stage = report_.stages[s];
                stage.status = Status::blocked;
                stage.limitations.push_back("Scenario precondition or capability unavailable");
            }
    if (report_.issues.size() > limits_.issues) {
        // Repeated low-severity observations must not discard the actual failure.
        std::stable_sort(report_.issues.begin(),report_.issues.end(),[](const auto& a,const auto& b) {
            return a.severity>b.severity;
        });
        report_.issues.resize(limits_.issues);
    }
}
void Runner::cancel() {
    if (!running_)
        return;
    report_.issues.push_back(failure("scenario.cancelled", "runner",
                                     "Stopped explicitly; incomplete checkpoints are not passes", Severity::information,
                                     step_));
    finish(Outcome::cancelled);
}
void updateCompatibility(Game &game, const Report &report) {
    demand(game.system == report.system && game.sha256 == report.sha256 && game.backend.id == report.backend.id,
           "Report belongs to another game revision/backend");
    demand((game.backend.version.empty() || game.backend.version == report.backend.version) &&
               (game.backend.commit.empty() || game.backend.commit == report.backend.commit) &&
               (game.backend.binaryDigest.empty() || game.backend.binaryDigest == report.backend.binaryDigest),
           "Backend revision differs; use a separate compatibility record");
    for (unsigned s = 0; s < 6; ++s) {
        const auto &observed = report.stages[s];
        if (observed.status == Status::notTested)
            continue;
        if (game.stages[s].status == Status::verified &&
            (observed.status == Status::blocked ||
             (observed.status == Status::partial && report.outcome == Outcome::cancelled))) {
            game.stages[s].limitations.push_back("Latest attempt blocked; prior verified scope retained: " + report.id);
            continue;
        }
        game.stages[s] = observed;
        if (game.stages[s].evidence.size() < 256)
            game.stages[s].evidence.push_back(report.id);
    }
    game.backend = report.backend;
    if (!report.visualProfile.empty() && std::ranges::find(game.visuals, report.visualProfile) == game.visuals.end())
        game.visuals.push_back(report.visualProfile);
}
void updateCompatibility(Database &database, const Report &report) {
    Game game;
    if (const auto *existing = database.find(report.system, report.sha256, report.backend))
        game = *existing;
    else if (const auto *related = database.find(report.system, report.sha256, report.backend.id)) {
        game = *related;
        game.stages = {};
        game.backend = report.backend;
    } else {
        const auto manifest = Manifest::parse(report.manifest);
        game.id = report.scenario;
        game.system = report.system;
        game.sha256 = report.sha256;
        game.backend = report.backend;
        game.title = manifest.title.empty() ? report.scenario : manifest.title;
        game.format = manifest.format;
        game.gameProfile = report.gameProfile;
        game.region = "not reported";
        game.revision = "identified by exact content hash";
        game.redistributable = knownPublicContent(report.sha256);
        game.license = game.redistributable ? "MIT original fixture" : "local content; rights not assessed";
    }
    updateCompatibility(game, report);
    database.upsert(std::move(game));
}
} // namespace mrr::compatibility
