// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
#include "CompatibilityJson.hpp"
#include <charconv>
#include <iostream>

namespace mrr::compatibility {
using namespace detail;
CommandOptions parseCommand(std::span<const std::string_view> args) {
    CommandOptions options;
    std::set<std::string_view> seen;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const auto arg = args[i];
        demand(seen.insert(arg).second, "Duplicate compatibility command option");
        const auto value = [&]() {
            demand(i + 1 < args.size() && !args[i + 1].starts_with("--"), "Missing compatibility option value");
            return args[++i];
        };
        if (arg == "--manifest")
            options.manifest = value();
        else if (arg == "--suite")
            options.suite = value();
        else if (arg == "--profiles")
            options.profiles = value();
        else if (arg == "--content-root")
            options.contentRoot = value();
        else if (arg == "--rom")
            options.content = value();
        else if (arg == "--output")
            options.output = value();
        else if (arg == "--firmware-root")
            options.firmwareRoot = value();
        else if (arg == "--analyze-input")
            options.inputDiagnostics = true;
        else if (arg == "--benchmark-analysis")
            options.benchmarkAnalysis = true;
        else if (arg == "--baseline")
            options.baseline = value();
        else if (arg == "--allow-profile-change")
            options.allowProfileChange = true;
        else if (arg == "--database")
            options.database = value();
        else if (arg == "--repeat") {
            const auto text = value();
            unsigned count{};
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), count);
            demand(error == std::errc{} && end == text.data() + text.size() && count && count <= 16,
                   "Invalid repeat override");
            options.repeat = count;
        } else if (arg == "--captures")
            options.captures = true;
        else if (arg == "--observations")
            options.observations = true;
        else if (arg == "--confirm-local-data")
            options.confirmLocalData = true;
        else if (arg == "--preview-export")
            options.previewExport = true;
        else
            throw std::runtime_error("Unknown compatibility option: " + std::string(arg));
    }
    demand(options.manifest.empty() != options.suite.empty(), "Select exactly one compatibility manifest or suite");
    demand(options.suite.empty() || options.content.empty(),
           "An explicit single ROM cannot identify every game in a suite");
    demand(!options.benchmarkAnalysis || (options.inputDiagnostics && !options.manifest.empty()),
           "Analysis benchmarking requires --analyze-input and one manifest");
    if (options.profiles.empty()) {
#ifdef MRR_SOURCE_PROFILE_ROOT
        options.profiles = MRR_SOURCE_PROFILE_ROOT;
#else
        options.profiles = "profiles";
#endif
    }
    if (options.database.empty()) {
        const auto file = options.profiles.parent_path() / "compatibility/database.json";
        if (std::filesystem::is_regular_file(file))
            options.database = file;
    }
    if (options.contentRoot.empty())
        options.contentRoot = std::filesystem::current_path();
    return options;
}
int runCommand(const CommandOptions &options, IRenderer *renderer, const SpriteAtlas *atlas, TextureId texture,
               const std::function<bool()> &cancelled) {
    if(options.inputDiagnostics) {
        demand(!renderer,"Input authority diagnostics run in the app-free runner; use normal manifests for Vulkan checks");
        return runInputDiagnostics(options,cancelled);
    }
    std::vector<std::filesystem::path> files;
    if (!options.manifest.empty())
        files.push_back(options.manifest);
    else {
        const auto source = parseJson(analysis::readLocalJson(options.suite), 1024 * 1024);
        fields(source, {"format", "version", "id", "tests"});
        demand(source.at("format") == "mrr-compatibility-suite" && source.at("version") == 1 &&
                   identifier(text(source, "id", 128)),
               "Invalid compatibility suite/version");
        count(source.at("tests"), 128);
        demand(!source.at("tests").empty(), "Empty test suite");
        for (const auto &file : source.at("tests")) {
            demand(file.is_string(), "Manifest reference must be a relative path");
            files.push_back(
                confinedFile(std::filesystem::absolute(options.suite).parent_path(), file.get<std::string>()));
        }
    }
    unsigned passed{}, failed{}, skipped{}, blocked{}, cancelledCount{};
    Json reports = Json::array();
    Database database;
    if (std::filesystem::is_regular_file(options.output / "database.json"))
        database = Database::parse(analysis::readLocalJson(options.output / "database.json"));
    else if (!options.database.empty())
        database = Database::parse(analysis::readLocalJson(options.database));
    if (!options.previewExport)
        std::filesystem::create_directories(options.output);
    for (const auto &file : files) {
        const auto manifest = Manifest::parse(analysis::readLocalJson(file));
        NativeScenarioHost host({options.profiles, options.contentRoot, renderer, atlas, texture,
                                 std::filesystem::absolute(file).parent_path(), {}, options.firmwareRoot});
        Runner runner;
        runner.start(manifest, host, {options.content, options.repeat});
        while (runner.running()) {
            if (cancelled && cancelled()) {
                runner.cancel();
                break;
            }
            runner.advance();
        }
        auto report = runner.report();
        if (!options.baseline.empty()) {
            const auto baseline = Report::parse(analysis::readLocalJson(options.baseline));
            const auto comparison = compareReports(baseline, report, manifest.performance, options.allowProfileChange);
            report.issues.insert(report.issues.end(), comparison.issues.begin(), comparison.issues.end());
            if (comparison.outcome != Outcome::passed)
                report.outcome = comparison.outcome;
            if (comparison.firstDivergence)
                report.firstDivergence = comparison.firstDivergence;
        }
        ExportPolicy policy;
        policy.includeImages = options.captures;
        policy.includeObservations = options.observations;
        policy.confirmedLocalData = options.confirmLocalData;
        policy.publicFixture = knownPublicContent(report.sha256);
        if (options.previewExport) {
            std::cout << "Export preview for " << report.id << ":\n";
            for (const auto &item : exportPreview(report, runner.recording(), policy))
                std::cout << "  " << item << '\n';
            std::cout << "Captured data permission: "
                      << (policy.publicFixture        ? "known original MIT fixture"
                          : policy.confirmedLocalData ? "explicitly confirmed local data"
                                                      : "not granted; summary-only export available")
                      << '\n';
        } else
            exportRun(options.output, report, runner.recording(),
                      runner.checkpointFrame() ? &*runner.checkpointFrame() : nullptr, policy);
        updateCompatibility(database, report);
        switch (report.outcome) {
        case Outcome::passed:
            ++passed;
            break;
        case Outcome::skipped:
            ++skipped;
            break;
        case Outcome::blocked:
            ++blocked;
            break;
        case Outcome::cancelled:
            ++cancelledCount;
            break;
        default:
            ++failed;
            break;
        }
        std::cout << report.scenario << ": " << name(report.outcome) << "; executed " << report.executed << "/"
                  << report.planned << "; report " << (options.output / report.id) << '\n';
        for (const auto &issue : report.issues)
            std::cout << "  " << issue.code << ": " << issue.summary << '\n';
        for (const auto &checkpoint : report.checkpoints)
            for (const auto &issue : checkpoint.issues)
                if (issue.severity == Severity::invalid || issue.severity == Severity::blocking)
                    std::cout << "  frame " << checkpoint.frame << " " << issue.code << ": " << issue.summary << '\n';
        reports.push_back(Json{{"scenario", report.scenario},
                               {"run", report.id},
                               {"outcome", unsigned(report.outcome)},
                               {"sha256", report.sha256}});
        if (report.outcome == Outcome::cancelled)
            break;
    }
    if (!options.previewExport) {
        analysis::writeLocalJson(options.output, "database.json", database.serialize());
        analysis::writeLocalJson(options.output, "suite-summary.json",
                                 Json{{"format", "mrr-compatibility-suite-report"},
                                      {"version", 1},
                                      {"passed", passed},
                                      {"failed", failed},
                                      {"skipped", skipped},
                                      {"blocked", blocked},
                                      {"cancelled", cancelledCount},
                                      {"runs", reports}}
                                     .dump(2));
    }
    std::cout << "Compatibility summary: " << passed << " passed, " << failed << " failed, " << skipped << " skipped, "
              << blocked << " blocked, " << cancelledCount << " cancelled\n";
    return failed ? 1 : blocked ? 2 : cancelledCount ? 3 : passed ? 0 : 77;
}
} // namespace mrr::compatibility
