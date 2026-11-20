// SPDX-License-Identifier: MIT
#include "CompatibilityJson.hpp"
#include <sstream>

namespace mrr::compatibility {
using namespace detail;
namespace {
Json environmentJson(const Environment &e) {
    return Json{{"build", e.build},
                {"git", e.git},
                {"os", e.os},
                {"cpu", e.cpu},
                {"gpu", e.gpu},
                {"driver", e.driver},
                {"renderer", e.renderer},
                {"configuration", e.configuration},
                {"validation", e.validation},
                {"hardwareRendering", e.hardwareRendering}};
}
Environment parseEnvironment(const Json &j) {
    fields(j, {"build", "git", "os", "cpu", "gpu", "driver", "renderer", "configuration", "validation",
               "hardwareRendering"});
    return {text(j, "build", 128),
            text(j, "git", 128),
            text(j, "os", 256),
            text(j, "cpu", 256),
            text(j, "gpu", 256),
            text(j, "driver", 128),
            text(j, "renderer", 128),
            text(j, "configuration", 1024),
            j.at("validation").get<bool>(),
            j.at("hardwareRendering").get<bool>()};
}
Json distributionJson(const Distribution &d) {
    return Json{
        {"median", optional(d.median)}, {"p95", optional(d.p95)}, {"p99", optional(d.p99)}, {"samples", d.samples}};
}
Distribution parseDistribution(const Json &j) {
    fields(j, {"median", "p95", "p99", "samples"});
    Distribution d;
    d.samples = u32(j.at("samples"));
    demand(d.samples <= 65536, "Report timing count exceeded");
    if (!j.at("median").is_null())
        d.median = finite(j.at("median"), 0);
    if (!j.at("p95").is_null())
        d.p95 = finite(j.at("p95"), 0);
    if (!j.at("p99").is_null())
        d.p99 = finite(j.at("p99"), 0);
    demand((d.samples == 0 && !d.median && !d.p95 && !d.p99) ||
               (d.samples && d.median && d.p95 && d.p99 && *d.median <= *d.p95 && *d.p95 <= *d.p99),
           "Invalid percentile ordering/availability");
    return d;
}
std::string escape(std::string_view text) {
    std::string out;
    for (char c : text) {
        if (c == '<' || c == '>') {
            out += c == '<' ? "&lt;" : "&gt;";
            continue;
        }
        if (c == '|' || c == '[' || c == ']' || c == '`' || c == '*' || c == '_' || c == '\\')
            out += '\\';
        if (c == '\n' || c == '\r')
            out += ' ';
        else
            out += c;
    }
    return out;
}
std::string bmp(const RgbaImage &image) {
    demand(image.width && image.height && image.width <= 2048 && image.height <= 2048 &&
               image.rgba.size() == std::size_t(image.width) * image.height * 4,
           "Invalid artifact image");
    std::string bytes(54 + image.rgba.size(), '\0');
    const auto put = [&](unsigned at, std::uint32_t value, unsigned length) {
        for (unsigned b = 0; b < length; ++b)
            bytes[at + b] = char(value >> (b * 8));
    };
    bytes[0] = 'B';
    bytes[1] = 'M';
    put(2, unsigned(bytes.size()), 4);
    put(10, 54, 4);
    put(14, 40, 4);
    put(18, image.width, 4);
    put(22, std::uint32_t(-std::int32_t(image.height)), 4);
    put(26, 1, 2);
    put(28, 32, 2);
    put(34, unsigned(image.rgba.size()), 4);
    for (std::size_t p = 0; p < image.rgba.size(); p += 4) {
        bytes[54 + p] = char(image.rgba[p + 2]);
        bytes[55 + p] = char(image.rgba[p + 1]);
        bytes[56 + p] = char(image.rgba[p]);
        bytes[57 + p] = char(image.rgba[p + 3]);
    }
    return bytes;
}
bool invalid(const Issue &i) {
    return i.severity == Severity::invalid || i.severity == Severity::blocking;
}
} // namespace
namespace detail {
Json presentedJson(const PresentedObject &o) {
    return Json{{"source", optional(o.source)},
                {"track", o.track},
                {"kind", o.kind},
                {"asset", o.asset},
                {"rule", o.rule},
                {"clip", o.clip},
                {"competing", o.competing},
                {"position", vectorJson(o.transform.position)},
                {"rotation", vectorJson(o.transform.rotation)},
                {"scale", vectorJson(o.transform.scale)},
                {"size", Json::array({o.size.x, o.size.y})},
                {"bounds", o.bounds ? boundsJson(*o.bounds) : Json()},
                {"classification", o.classification ? Json(unsigned(*o.classification)) : Json()},
                {"direction", o.direction},
                {"directions", o.directions},
                {"animationFrame", o.animationFrame},
                {"nativeParts", o.nativeParts},
                {"animationSeconds", optional(o.animationSeconds)},
                {"visible", o.visible},
                {"ambiguous", o.ambiguous},
                {"world", o.world},
                {"actor", o.actor},
                {"animationDuration", optional(o.animationDuration)},
                {"animationLoop", optional(o.animationLoop)},
                {"animationTerminalFrame", o.animationTerminalFrame},
                {"directionHysteresis", o.directionHysteresis}};
}
PresentedObject presented(const Json &j) {
    fields(j, {"source",
               "track",
               "kind",
               "asset",
               "rule",
               "clip",
               "competing",
               "position",
               "rotation",
               "scale",
               "size",
               "bounds",
               "classification",
               "direction",
               "directions",
               "animationFrame",
               "nativeParts",
               "animationSeconds",
               "visible",
               "ambiguous",
               "world",
               "actor",
               "animationDuration",
               "animationLoop",
               "animationTerminalFrame",
               "directionHysteresis"});
    PresentedObject o;
    if (!j.at("source").is_null())
        o.source = unsignedValue(j.at("source"));
    o.track = unsignedValue(j.at("track"));
    o.kind = text(j, "kind", 32);
    o.asset = text(j, "asset", 128);
    o.rule = text(j, "rule", 128);
    o.clip = text(j, "clip", 128);
    o.competing = strings(j.at("competing"));
    o.transform = {vector(j.at("position")), vector(j.at("rotation")), vector(j.at("scale"))};
    count(j.at("size"), 2);
    demand(j.at("size").size() == 2, "Invalid presentation size");
    o.size = {float(finite(j.at("size")[0])), float(finite(j.at("size")[1]))};
    if (!j.at("bounds").is_null())
        o.bounds = detail::bounds(j.at("bounds"));
    if (!j.at("classification").is_null())
        o.classification = enumeration<ObjectType>(j.at("classification"), 9);
    o.direction = u32(j.at("direction"));
    o.directions = u32(j.at("directions"));
    o.animationFrame = u32(j.at("animationFrame"));
    o.nativeParts = u32(j.at("nativeParts"));
    demand(o.directions && o.directions <= 32 && o.direction < o.directions, "Invalid observed direction");
    if (!j.at("animationSeconds").is_null())
        o.animationSeconds = finite(j.at("animationSeconds"), 0, 1e9);
    o.visible = j.at("visible").get<bool>();
    o.ambiguous = j.at("ambiguous").get<bool>();
    o.world = j.at("world").get<bool>();
    o.actor = j.value("actor", std::string{});
    demand(o.actor.size() <= 128, "Observed actor label too long");
    if (j.contains("animationDuration") && !j.at("animationDuration").is_null())
        o.animationDuration = finite(j.at("animationDuration"), .000001, 1e9);
    if (j.contains("animationLoop") && !j.at("animationLoop").is_null())
        o.animationLoop = j.at("animationLoop").get<bool>();
    if (j.contains("animationTerminalFrame"))
        o.animationTerminalFrame = u32(j.at("animationTerminalFrame"));
    if (j.contains("directionHysteresis"))
        o.directionHysteresis = float(finite(j.at("directionHysteresis"), 0, 6.2831854));
    return o;
}
} // namespace detail
std::string Report::serialize(bool observations) const {
    Json checkpointsJson = Json::array(), issueValues = Json::array(), stageValues = Json::array(),
         times = Json::object(), usage = Json::object();
    for (const auto &c : checkpoints) {
        Json metrics = Json::array(), issuesJson = Json::array(), objects = Json::array();
        for (auto m : c.metrics) {
            if (!observations && m.name.starts_with("memory.mapping.")) {
                m.value.reset();
                m.unavailable = "Captured mapping values omitted by export policy";
            }
            metrics.push_back(metricJson(m));
        }
        for (auto i : c.issues) {
            if (!observations) {
                if (!i.observed.empty())
                    i.observed = "Captured data omitted";
                if (!i.expected.empty())
                    i.expected = "Detailed reference omitted";
            }
            issuesJson.push_back(issueJson(i));
        }
        if (observations)
            for (const auto &o : c.objects)
                objects.push_back(presentedJson(o));
        checkpointsJson.push_back(Json{{"step", c.step},
                                       {"frame", c.frame},
                                       {"metrics", metrics},
                                       {"issues", issuesJson},
                                       {"objects", objects},
                                       {"camera", observations && c.camera ? cameraJson(*c.camera) : Json()},
                                       {"videoDigest", c.videoDigest},
                                       {"memoryDigest", c.memoryDigest},
                                       {"graphicsDigest", c.graphicsDigest}});
    }
    for (auto i : issues) {
        if (!observations) {
            if (!i.expected.empty())
                i.expected = "Detailed reference omitted";
            if (!i.observed.empty())
                i.observed = "Captured data omitted";
        }
        issueValues.push_back(issueJson(i));
    }
    for (const auto &s : stages)
        stageValues.push_back(stageJson(s));
    for (const auto &[key, value] : timings)
        times[key] = distributionJson(value);
    for (const auto &[key, value] : memoryBytes)
        usage[key] = distributionJson(value);
    return Json{{"format", "mrr-compatibility-report"},
                {"version", 1},
                {"id", id},
                {"scenario", scenario},
                {"dateUtc", date},
                {"system", system},
                {"sha256", sha256},
                {"gameProfile", gameProfile},
                {"visualProfile", visualProfile},
                {"gameRevision", gameRevision},
                {"visualRevision", visualRevision},
                {"initial", initial},
                {"configuration", configuration},
                {"backend", backendJson(backend)},
                {"environment", environmentJson(environment)},
                {"outcome", unsigned(outcome)},
                {"executed", executed},
                {"planned", planned},
                {"repetition", repetition},
                {"compared", compared},
                {"firstDivergence", optional(firstDivergence)},
                {"stages", stageValues},
                {"checkpoints", checkpointsJson},
                {"issues", issueValues},
                {"timingsMs", times},
                {"memoryBytes", usage},
                {"limitations", limitations},
                {"artifacts", artifacts},
                {"manifest", parseJson(manifest, 1024 * 1024)},
                {"observationsIncluded", observations}}
        .dump(2);
}
Report Report::parse(std::string_view source, const Limits &limits) {
    const auto j = parseJson(source, limits.fileBytes);
    fields(j, {"format",        "version",        "id",
               "scenario",      "dateUtc",        "system",
               "sha256",        "gameProfile",    "visualProfile",
               "gameRevision",  "visualRevision", "initial",
               "configuration", "backend",        "environment",
               "outcome",       "executed",       "planned",
               "repetition",    "compared",       "firstDivergence",
               "stages",        "checkpoints",    "issues",
               "timingsMs",     "memoryBytes",    "limitations",
               "artifacts",     "manifest",       "observationsIncluded"});
    demand(j.at("format") == "mrr-compatibility-report" && j.at("version") == 1,
           "Unsupported compatibility report/version");
    Report r;
    r.id = text(j, "id", 128);
    r.scenario = text(j, "scenario", 128);
    r.date = text(j, "dateUtc", 64);
    r.system = text(j, "system", 64);
    r.sha256 = text(j, "sha256", 64);
    demand(identifier(r.id) && identifier(r.scenario) && digest(r.sha256), "Invalid report identity");
    r.gameProfile = text(j, "gameProfile", 64);
    r.visualProfile = text(j, "visualProfile", 64);
    r.gameRevision = text(j, "gameRevision", 128);
    r.visualRevision = text(j, "visualRevision", 128);
    r.initial = text(j, "initial", 32);
    r.configuration = text(j, "configuration", 512);
    r.backend = detail::backend(j.at("backend"));
    r.environment = parseEnvironment(j.at("environment"));
    r.outcome = enumeration<Outcome>(j.at("outcome"), 6);
    r.executed = u32(j.at("executed"));
    r.planned = u32(j.at("planned"));
    r.repetition = u32(j.at("repetition"));
    r.compared = u32(j.at("compared"));
    demand(r.executed <= r.planned && r.planned <= limits.frames * 16 && r.repetition <= 16,
           "Report frame/count budget");
    if (!j.at("firstDivergence").is_null()) {
        r.firstDivergence = u32(j.at("firstDivergence"));
        demand(*r.firstDivergence && *r.firstDivergence <= limits.frames, "Invalid divergent frame");
    }
    count(j.at("stages"), 6);
    demand(j.at("stages").size() == 6, "Six report stages required");
    for (unsigned i = 0; i < 6; ++i)
        r.stages[i] = stage(j.at("stages")[i]);
    count(j.at("checkpoints"), limits.checkpoints * 16);
    for (const auto &c : j.at("checkpoints")) {
        fields(c, {"step", "frame", "metrics", "issues", "objects", "camera", "videoDigest", "memoryDigest",
                   "graphicsDigest"});
        CheckpointResult checkpoint;
        checkpoint.step = u32(c.at("step"));
        checkpoint.frame = unsignedValue(c.at("frame"));
        demand(checkpoint.step && checkpoint.step <= limits.frames, "Report checkpoint index invalid");
        count(c.at("metrics"), 4096);
        count(c.at("issues"), limits.issues);
        count(c.at("objects"), limits.objects);
        for (const auto &m : c.at("metrics"))
            checkpoint.metrics.push_back(metric(m));
        for (const auto &i : c.at("issues"))
            checkpoint.issues.push_back(issue(i));
        for (const auto &o : c.at("objects"))
            checkpoint.objects.push_back(presented(o));
        if (!c.at("camera").is_null())
            checkpoint.camera = detail::camera(c.at("camera"));
        checkpoint.videoDigest = unsignedValue(c.at("videoDigest"));
        checkpoint.memoryDigest = unsignedValue(c.at("memoryDigest"));
        checkpoint.graphicsDigest = unsignedValue(c.at("graphicsDigest"));
        r.checkpoints.push_back(std::move(checkpoint));
    }
    count(j.at("issues"), limits.issues);
    for (const auto &i : j.at("issues"))
        r.issues.push_back(issue(i));
    demand(j.at("timingsMs").is_object() && j.at("timingsMs").size() <= 64, "Timing stage count exceeded");
    for (const auto &[key, value] : j.at("timingsMs").items()) {
        demand(identifier(key), "Invalid timing stage ID");
        r.timings[key] = parseDistribution(value);
    }
    r.limitations = strings(j.at("limitations"), 128, 2048);
    if (j.contains("memoryBytes")) {
        demand(j.at("memoryBytes").is_object() && j.at("memoryBytes").size() <= 64,
               "Memory measurement count exceeded");
        for (const auto &[key, value] : j.at("memoryBytes").items()) {
            demand(identifier(key), "Invalid memory measurement ID");
            r.memoryBytes[key] = parseDistribution(value);
        }
    }
    r.artifacts = strings(j.at("artifacts"), 64, 240);
    r.manifest = Manifest::parse(j.at("manifest").dump(), limits).serialize();
    return r;
}
std::string Report::markdown() const {
    std::ostringstream out;
    out << "# Compatibility run: " << escape(scenario) << "\n\n**" << name(outcome) << "** — " << executed << " / "
        << planned << " emulator frames; " << escape(date) << " UTC.\n\nSystem: " << escape(system)
        << "; SHA-256: " << escape(sha256) << ". Backend: " << escape(backend.id) << ' ' << escape(backend.version)
        << " / " << escape(backend.commit) << ".\n\nGame profile: " << escape(gameProfile) << " @ "
        << escape(gameRevision) << "; visual: " << escape(visualProfile) << " @ " << escape(visualRevision)
        << ".\n\nGPU: " << escape(environment.gpu.empty() ? "unavailable" : environment.gpu)
        << "; driver: " << escape(environment.driver.empty() ? "unavailable" : environment.driver)
        << "; configuration: " << escape(environment.configuration)
        << ".\n\n| Stage | Scoped status |\n| --- | --- |\n";
    constexpr std::array stagesNames{"Original emulation",   "Graphics extraction",   "Semantic interpretation",
                                     "Scene reconstruction", "Replacement rendering", "Verified remastering"};
    for (unsigned s = 0; s < 6; ++s)
        out << "| " << stagesNames[s] << " | " << name(stages[s].status) << " |\n";
    out << "\nCounts: " << (outcome == Outcome::passed ? 1 : 0) << " passed, "
        << (outcome == Outcome::failed || outcome == Outcome::diverged ? 1 : 0) << " failed, "
        << (outcome == Outcome::skipped ? 1 : 0) << " skipped, " << (outcome == Outcome::blocked ? 1 : 0)
        << " blocked, " << (outcome == Outcome::cancelled ? 1 : 0) << " cancelled.\n";
    if (firstDivergence)
        out << "\nEarliest observed divergence: scenario frame **" << *firstDivergence
            << "**. Later semantic comparisons are not used to blame rendering.\n";
    const auto showIssue = [&](const Issue &i) {
        out << "- [" << name(i.severity) << "] frame " << i.frame << " / " << escape(i.code) << " / "
            << escape(i.subsystem) << ": " << escape(i.summary)
            << (i.hypothesis ? " (hypothesis, not confirmed root cause)" : "") << "\n";
    };
    out << "\n## Diagnostics\n\n";
    for (const auto &i : issues)
        showIssue(i);
    for (const auto &c : checkpoints)
        for (const auto &i : c.issues)
            showIssue(i);
    out << "\n## Accuracy checkpoints\n\n| Step | Metric | Value | Unit / availability |\n| --- | --- | ---: | --- |\n";
    for (const auto &c : checkpoints)
        for (const auto &m : c.metrics) {
            out << "| " << c.step << " | " << escape(m.name) << " | ";
            if (m.value)
                out << *m.value;
            else
                out << "unavailable";
            out << " | " << escape(m.value ? m.unit : m.unavailable) << " |\n";
        }
    out << "\n## Performance\n\nPost-warmup CPU wall timings in milliseconds; GPU timing is the renderer's last "
           "completed query when available. Hardware/configuration must match before regression comparison.\n\n| Stage "
           "| Samples | Median | P95 | P99 |\n| --- | ---: | ---: | ---: | ---: |\n";
    for (const auto &[key, t] : timings)
        out << "| " << escape(key) << " | " << t.samples << " | "
            << (t.median ? std::to_string(*t.median) : "unavailable") << " | "
            << (t.p95 ? std::to_string(*t.p95) : "unavailable") << " | "
            << (t.p99 ? std::to_string(*t.p99) : "unavailable") << " |\n";
    if (!memoryBytes.empty()) {
        out << "\nMemory usage in bytes (process-wide or named payload/target accounting):\n\n| Measurement | Samples "
               "| Median | P95 | P99 |\n| --- | ---: | ---: | ---: | ---: |\n";
        for (const auto &[key, value] : memoryBytes)
            out << "| " << escape(key) << " | " << value.samples << " | " << value.median.value_or(0) << " | "
                << value.p95.value_or(0) << " | " << value.p99.value_or(0) << " |\n";
    }
    out << "\n## Limitations\n\n";
    for (const auto &limitation : limitations)
        out << "- " << escape(limitation) << "\n";
    out << "\nReproduce with the exported manifest and the locally supplied matching content; no ROM, firmware or "
           "audio is included. Save-state initialization is only usable when the selected adapter actually supports "
           "it.\n";
    return out.str();
}
Differential compareReports(const Report &baseline, const Report &current,
                            std::span<const PerformanceThreshold> thresholds, bool allowProfileChange) {
    Differential result;
    const auto add = [&](std::string code, std::string subsystem, std::string summary, Severity severity) {
        Issue i;
        i.code = std::move(code);
        i.subsystem = std::move(subsystem);
        i.summary = std::move(summary);
        i.severity = severity;
        i.hypothesis = false;
        result.issues.push_back(std::move(i));
    };
    if (baseline.system != current.system || baseline.sha256 != current.sha256 ||
        baseline.backend.id != current.backend.id || baseline.backend.version != current.backend.version ||
        baseline.backend.commit != current.backend.commit ||
        baseline.backend.binaryDigest != current.backend.binaryDigest || baseline.initial != current.initial ||
        baseline.configuration != current.configuration) {
        result.outcome = Outcome::blocked;
        add("differential.precondition", "timing",
            "Content/backend/revision/configuration/initial conditions differ; runs are not equivalent",
            Severity::blocking);
        return result;
    }
    const auto a = Manifest::parse(baseline.manifest), b = Manifest::parse(current.manifest);
    const auto rawA = Json::parse(a.serialize()), rawB = Json::parse(b.serialize());
    if (rawA.at("memory") != rawB.at("memory") || a.width != b.width || a.height != b.height ||
        (!allowProfileChange && a.mode != b.mode)) {
        result.outcome = Outcome::blocked;
        add("differential.observation-policy", "runner",
            "Capture windows, viewport or uncontrolled rendering mode differ", Severity::blocking);
        return result;
    }
    if (a.warmup != b.warmup || a.frameCount() != b.frameCount() || a.comparisonStart != b.comparisonStart ||
        a.compareVideo != b.compareVideo || a.compareMemory != b.compareMemory ||
        a.compareGraphics != b.compareGraphics) {
        result.outcome = Outcome::blocked;
        add("differential.timeline", "input", "Input timeline/initial warmup differs", Severity::blocking);
        return result;
    }
    for (unsigned step = 1; step <= a.frameCount(); ++step)
        if (inputJson(a.inputAt(step)) != inputJson(b.inputAt(step))) {
            result.outcome = Outcome::blocked;
            add("differential.input", "input", "Controller histories differ", Severity::blocking);
            return result;
        }
    if (!allowProfileChange &&
        (baseline.gameRevision != current.gameRevision || baseline.visualRevision != current.visualRevision)) {
        result.outcome = Outcome::blocked;
        add("differential.profile", "profile", "Profile revisions differ without an explicit controlled comparison",
            Severity::blocking);
        return result;
    }
    for (const auto &old : baseline.checkpoints) {
        const auto now = std::ranges::find(current.checkpoints, old.step, &CheckpointResult::step);
        if (now == current.checkpoints.end()) {
            add("differential.missing-checkpoint", "runner", "Current run lacks a baseline checkpoint",
                Severity::invalid);
            continue;
        }
        if ((a.compareMemory && old.memoryDigest && old.memoryDigest != now->memoryDigest) ||
            (a.compareVideo && old.videoDigest && old.videoDigest != now->videoDigest) ||
            (a.compareGraphics && old.graphicsDigest && old.graphicsDigest != now->graphicsDigest)) {
            result.outcome = Outcome::diverged;
            result.firstDivergence = old.step;
            add("differential.raw-divergence", "timing",
                "Earliest differing checkpoint output; later semantic comparisons stopped", Severity::invalid);
            return result;
        }
        for (const auto &issue : now->issues)
            if (invalid(issue) && std::ranges::none_of(old.issues, [&](const auto &prior) {
                    return prior.code == issue.code && prior.source == issue.source && invalid(prior);
                }))
                add("regression." + issue.code, issue.subsystem, "New checkpoint failure: " + issue.summary,
                    Severity::invalid);
    }
    if (current.outcome != Outcome::passed && baseline.outcome == Outcome::passed)
        add("regression.scenario", "runner", "Previously passing scenario now fails/is blocked/skipped; not a pass",
            Severity::invalid);
    const bool cpuIdentity =
        !baseline.environment.cpu.empty() && baseline.environment.cpu == current.environment.cpu &&
        baseline.environment.renderer == current.environment.renderer &&
        baseline.environment.hardwareRendering == current.environment.hardwareRendering &&
        baseline.environment.validation == current.environment.validation &&
        baseline.environment.build == current.environment.build && baseline.environment.os == current.environment.os &&
        baseline.environment.configuration == current.environment.configuration && !baseline.environment.os.empty() &&
        baseline.environment.os.find("unavailable") == std::string::npos;
    const bool sameGpu = !baseline.environment.gpu.empty() && baseline.environment.gpu == current.environment.gpu &&
                         !baseline.environment.driver.empty() &&
                         baseline.environment.driver == current.environment.driver &&
                         baseline.environment.configuration == current.environment.configuration;
    const bool sameCpu = cpuIdentity && (baseline.system != "n64" || sameGpu);
    unsigned unavailablePerformance{};
    for (const auto &threshold : thresholds) {
        const auto &oldValues = threshold.unit == "bytes" ? baseline.memoryBytes : baseline.timings;
        const auto &newValues = threshold.unit == "bytes" ? current.memoryBytes : current.timings;
        const auto old = oldValues.find(threshold.stage), now = newValues.find(threshold.stage);
        if (!sameCpu || (threshold.stage.starts_with("gpu") && !sameGpu) || old == oldValues.end() ||
            now == newValues.end() || old->second.samples < threshold.minimumSamples ||
            now->second.samples < threshold.minimumSamples || !old->second.p95 || !now->second.p95) {
            add("performance.unavailable", "performance",
                "Hardware/configuration or sufficient comparable samples unavailable for " + threshold.stage,
                Severity::information);
            ++unavailablePerformance;
            continue;
        }
        const auto limit = *old->second.p95 * (1 + threshold.relative) +
                           (threshold.unit == "bytes" ? threshold.absoluteBytes : threshold.absoluteMs);
        if (*now->second.p95 > limit)
            add(threshold.unit == "bytes" ? "performance.memory-regression" : "performance.regression", "performance",
                threshold.stage + " P95 exceeds relative plus absolute noise allowance", Severity::invalid);
    }
    if (std::ranges::any_of(result.issues, invalid))
        result.outcome = Outcome::failed;
    else if (unavailablePerformance)
        result.outcome = Outcome::skipped;
    return result;
}
bool knownPublicContent(std::string_view hash) {
    constexpr std::array<std::string_view, 9> hashes{
        "8f192294bfd6243ee09bcda00bc9ee26b4b33af5c0a966a332d4904f4cd4cd18",
        "78aab756f71b4e0b6c3dfb4985a193bf5e236d5b7342ca065ee0ffc25212d67a",
        "72b1e85b6844a7eae310ea1c8ae176e991692b9ef4ce019bfb072238f0785ecc",
        "7a82ec929fcb698cd4f6ac9fdc3c6ec9c5ecbab6351a95e9d30c729e25c65f95",
        "9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421",
        "f6fc0e55aca0c710e3c9164aae56682be885495c13d8c0b954de678223a64ca9",
        "88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2",
        "60f61148ffd9a13fb40611509e50035348af0d4e06a02617a97a03ca7cc459dd",
        "a6f57877fb2686d9086e43baf69249d486037d240e3170320c8d056069d0e71f"};
    return std::ranges::find(hashes, hash) != hashes.end();
}
std::vector<std::string> exportPreview(const Report &report, const analysis::Recording &recording,
                                       const ExportPolicy &policy) {
    std::vector<std::string> files{"report.json — summary/accuracy/performance; no raw RAM or pixels",
                                   "report.md — human-readable summary",
                                   "manifest.json — content hash and complete initialization/input recipe"};
    if (policy.includeObservations && !recording.frames.empty())
        files.push_back("recording.json — captured object/graphics metadata and RAM digests" +
                        std::string(policy.includeMemory ? " plus raw memory bytes" : "; raw bytes omitted"));
    if (policy.includeImages)
        files.push_back(
            "original.bmp / reconstructed.bmp / overlay.bmp / difference.bmp — game-derived pixels when available");
    if (policy.includeMemory)
        demand(policy.includeObservations, "Memory export requires observation export");
    demand(recording.frames.size() <= 4096 && identifier(report.id), "Export resource/identity budget exceeded");
    return files;
}
void exportRun(const std::filesystem::path &root, const Report &input, const analysis::Recording &recording,
               const Frame *frame, const ExportPolicy &policy) {
    static_cast<void>(exportPreview(input, recording, policy));
    demand(!(policy.includeObservations || policy.includeImages || policy.includeMemory) ||
               (policy.publicFixture && knownPublicContent(input.sha256)) || policy.confirmedLocalData,
           "Captured game-derived export requires preview and explicit confirmation; default summaries contain no "
           "captures");
    auto report = input;
    if (policy.includeObservations && recording.frames.empty())
        report.limitations.push_back(
            "Observation export requested, but no executed observations are available; no recording was fabricated");
    auto manifest = reproduction(Manifest::parse(report.manifest), report);
    manifest.content.clear();
    auto recorded = Manifest::parse(report.manifest);
    recorded.content.clear();
    report.manifest = recorded.serialize();
    std::map<std::string, std::string> files;
    files["manifest.json"] = manifest.serialize();
    if (policy.includeObservations && !recording.frames.empty())
        files["recording.json"] = analysis::serializeRecording(recording, {policy.includeMemory});
    if (policy.includeImages && frame) {
        files["capture.json"] = Json{{"format", "mrr-compatibility-capture"},
                                     {"version", 1},
                                     {"step", frame->step},
                                     {"backendFrame", frame->backendFrame},
                                     {"videoFrame", frame->videoFrame},
                                     {"originalWidth", frame->original ? frame->original->width : 0},
                                     {"originalHeight", frame->original ? frame->original->height : 0},
                                     {"reconstructedWidth", frame->reconstructed ? frame->reconstructed->width : 0},
                                     {"reconstructedHeight", frame->reconstructed ? frame->reconstructed->height : 0},
                                     {"note", "Owned latest checkpoint images; reconstructed visualization is viewport "
                                              "sampled; report metrics retain all checkpoints"}}
                                    .dump(2);
        if (frame->original)
            files["original.bmp"] = bmp(*frame->original);
        if (frame->reconstructed)
            files["reconstructed.bmp"] = bmp(*frame->reconstructed);
        if (frame->original && frame->reconstructed) {
            const auto images = compareImages(*frame->original, *frame->reconstructed);
            if (images.meanAbsolute) {
                files["overlay.bmp"] = bmp(images.overlay);
                files["difference.bmp"] = bmp(images.difference);
            }
        }
    }
    for (const auto &[key, value] : files) {
        demand(value.size() <= 16 * 1024 * 1024, "Export artifact exceeds file budget");
        report.artifacts.push_back(key);
    }
    auto encoded = report.serialize(policy.includeObservations);
    const auto safe = Report::parse(encoded);
    files["report.json"] = std::move(encoded);
    files["report.md"] = safe.markdown();
    std::size_t total{};
    for (const auto &[key, value] : files) {
        static_cast<void>(key);
        total += value.size();
    }
    demand(total <= 64 * 1024 * 1024, "Export bundle exceeds budget");
    const auto base = std::filesystem::canonical(root), target = base / report.id;
    demand(!std::filesystem::exists(target),
           "Run already exported; preserve existing evidence and choose a new run ID");
    const auto staging = base / (report.id + ".stage-" + stamp());
    demand(std::filesystem::create_directory(staging), "Cannot create exclusive report staging directory");
    try {
        for (const auto &[file, bytes] : files)
            analysis::writeLocalFile(staging, file, bytes);
        std::filesystem::rename(staging, target);
    } catch (...) {
        std::error_code error;
        if (staging.parent_path() == base)
            std::filesystem::remove_all(staging, error);
        throw;
    }
}
Manifest reproduction(const Manifest &original, const Report &report) {
    Manifest result = original;
    if (report.outcome != Outcome::diverged)
        result.repeat = 1;
    result.backendVersion = report.backend.version;
    result.backendCommit = report.backend.commit;
    if (digest(report.backend.binaryDigest))
        result.backendBinaryDigest = report.backend.binaryDigest;
    result.gameRevision = report.gameRevision;
    result.visualRevision = report.visualRevision;
    auto stop = report.firstDivergence.value_or(original.frameCount());
    if (report.outcome == Outcome::failed)
        for (const auto &checkpoint : report.checkpoints)
            if (std::ranges::any_of(checkpoint.issues,
                                    [](const auto &issue) { return issue.severity == Severity::invalid; }))
                stop = std::min(stop, checkpoint.step);
    if (report.outcome == Outcome::failed)
        for (const auto &issue : report.issues)
            if (issue.code == "scenario.execution" && issue.frame && issue.frame <= original.frameCount())
                stop = std::min(stop, unsigned(issue.frame));
    if (stop < original.frameCount()) {
        result.warmup = std::min(result.warmup, stop - 1);
        result.inputs.clear();
        unsigned remaining = stop - result.warmup;
        if (stop <= original.warmup) {
            result.inputs.push_back({remaining, {}, "Preserved neutral boot input"});
            remaining = 0;
        }
        for (const auto &segment : original.inputs) {
            if (!remaining)
                break;
            auto kept = segment;
            kept.frames = std::min(remaining, segment.frames);
            result.inputs.push_back(kept);
            remaining -= kept.frames;
        }
        result.checkpoints.clear();
        for (auto checkpoint : original.checkpoints)
            if (checkpoint <= stop)
                result.checkpoints.push_back(checkpoint);
        if (result.checkpoints.empty() || result.checkpoints.back() != stop)
            result.checkpoints.push_back(stop);
        std::erase_if(result.references, [&](const auto &c) { return c.frame > stop; });
        result.comparisonStart = std::min(result.comparisonStart, stop);
    }
    result.notes = original.notes + "\nReproduction of " + report.id + "; " + std::string(name(report.outcome)) +
                   ". Preserve full cold-load input prefix; hashes do not contain ROM data.";
    if (result.notes.size() > 2048)
        result.notes.resize(2048);
    return Manifest::parse(result.serialize());
}
} // namespace mrr::compatibility
