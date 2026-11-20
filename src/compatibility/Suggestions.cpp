// SPDX-License-Identifier: MIT
#include "CompatibilityJson.hpp"
#include <ModernRetro3dRenderer/CompatibilitySuggestions.hpp>

namespace mrr::compatibility
{
using namespace detail;
std::vector<FixSuggestion> suggestCorrections(const Report &report)
{
    std::vector<FixSuggestion> out;
    const auto scope = report.system + " / " + report.sha256 + " / " + report.scenario;
    const auto add = [&](std::string code, std::string problem, std::string cause, std::string correction, double rank,
                         std::vector<std::string> evidence, std::string risk, std::string verification) {
        if (out.size() >= 32 || std::ranges::any_of(out, [&](const auto &old) { return old.id == code; }))
            return;
        out.push_back({std::move(code), std::move(problem), std::move(cause), std::move(correction), scope,
                       std::move(risk), std::move(verification), std::move(evidence), rank});
    };
    const auto nativeLimit = std::ranges::find(report.issues, upstreamEmulatorLimitation, &Issue::code);
    if (nativeLimit != report.issues.end()) {
        add("upstream-emulator-limitation", nativeLimit->summary,
            "A native-emulation limitation is recorded; confirmation status is retained in the issue hypothesis field",
            "Preserve native evidence and block unestablished reconstruction. Check pinned upstream compatibility; "
            "document a public-safe reproduction. Do not patch the emulator, game or native memory.",
            .95, nativeLimit->evidence, "Profile edits cannot establish correctness of a failing native source",
            "Verify the exact backend/game/configuration with graphics observation disabled and keep confirmed and suspected causes distinct");
        return out;
    }
    for (const auto &limit : report.limitations)
        if (limit.starts_with("No exact-ROM game profile"))
            add("profile-missing", "Semantic interpretation is unavailable for this exact revision",
                "The native runner found no exact-ROM authored decoder",
                "Use F9 controlled input/memory experiments and graphics observations to author a draft. Keep "
                "unverified identities and camera fields as candidates.",
                .9, {"Native host limitation: no exact-ROM decoder", "run " + report.id},
                "A guessed mapping can replace unrelated objects or invent world coordinates",
                "Validate held-out input sequences and independent source/annotation references before activating a "
                "reviewed profile copy");
    const auto inspect = [&](const Issue &issue) {
        const std::vector<std::string> evidence = {"issue " + issue.code, "source frame " + std::to_string(issue.frame),
                                                   "run " + report.id};
        if (issue.code.find("replacement.") == 0)
            add("review-" + issue.code, issue.summary,
                "A declared replacement expectation differs from the observed presentation",
                "Inspect the source ID, competing rules, asset/actor and suppression in the object inspector. Save a "
                "narrower override to a new profile revision only after review.",
                .85, evidence, "A broad rule may fix one instance while suppressing unrelated geometry",
                "Rerun the same content/backend/input/checkpoints, compare the original observation stream and run "
                "related object scenarios");
        else if (issue.code.starts_with("camera.") || issue.code.starts_with("position."))
            add("review-camera-alignment", issue.summary,
                "Camera, scroll compensation, coordinate conversion or mapping offset may disagree",
                "Inspect camera-only and movement-only trials. Distinguish screen-space observations from world data "
                "before changing a profile offset.",
                .65, evidence, "An offset can conceal a projection or timing defect and regress other cameras",
                "Use held-out camera transitions and compare source-frame-aligned projection error before and after a "
                "reviewed copy");
        else if (issue.code.starts_with("memory."))
            add("review-memory-interpretation", issue.summary,
                "Declared bank, offset, encoding, pointer or expected lifetime may differ",
                "Repeat the labeled memory experiment; inspect region/bank/width/endianness and pointer bounds. Keep "
                "alternate candidates until independent validation.",
                .65, evidence, "A coincidental numeric match is not semantic identity",
                "Compare the same scenario and at least one held-out transition; reject a fix that merely disables the "
                "failed check");
        else if (issue.code.starts_with("replay.") || issue.code.find("diverg") != std::string::npos)
            add("review-initial-state", issue.summary,
                "Cold-load state, configuration, revision or initial memory may differ",
                "Inspect the earliest raw divergence and backend/profile/firmware identity. Keep the full boot prefix; "
                "do not silently disable equality checks.",
                .8, evidence, "Changing the comparison window can hide real nondeterminism",
                "Repeat independent cold loads with fixed settings and record any justified comparison-window scope "
                "explicitly");
        else if (issue.code == "graphics.unsupported-commands")
            add("review-capture-coverage", issue.summary,
                "Unsupported commands or bounded capture drops prevent complete interpretation",
                "Separate unsupported opcode counts from dropped observations and unsupported textures. Investigate "
                "the actual stream before raising limits or claiming world reconstruction.",
                .9, evidence,
                "Increasing capture limits increases memory/CPU cost; guessed transforms can corrupt presentation",
                "Compare exact scenario capture counts, native pixels, memory use and existing console regressions "
                "after a measured correction");
    };
    for (const auto &issue : report.issues)
        inspect(issue);
    for (const auto &checkpoint : report.checkpoints)
        for (const auto &issue : checkpoint.issues)
            inspect(issue);
    std::stable_sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.ranking > b.ranking; });
    return out;
}
std::string serializeSuggestions(std::span<const FixSuggestion> suggestions)
{
    demand(suggestions.size() <= 32, "Suggestion budget exceeded");
    Json rows = Json::array();
    for (const auto &s : suggestions)
        rows.push_back(Json{{"id", s.id},
                            {"status", "candidate"},
                            {"problem", s.problem},
                            {"suspectedCause", s.suspectedCause},
                            {"proposedCorrection", s.proposedCorrection},
                            {"ranking", s.ranking},
                            {"rankingMeaning", "heuristic, not probability"},
                            {"scope", s.scope},
                            {"evidence", s.evidence},
                            {"regressionRisk", s.regressionRisk},
                            {"verification", s.verification}});
    return Json{{"format", "mrr-compatibility-fix-candidates"}, {"version", 1}, {"suggestions", rows}}.dump(2);
}
} // namespace mrr::compatibility
