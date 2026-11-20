// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ReconstructionProject.hpp>
#include "ReconstructionJson.hpp"
#include <algorithm>

namespace mrr::reconstruction {
using namespace detail;
std::string serializeProject(const Project &project) {
    const auto output = Json{{"format", "mrr-reconstruction-project"},
                             {"version", 1},
                             {"context", analysis::detail::contextJson(project.context)},
                             {"library", parseJson(project.library.serialize(), 16 * 1024 * 1024)},
                             {"signatures", parseJson(project.signatures.serialize(), 16 * 1024 * 1024)},
                             {"review", parseJson(project.review.serialize(), 4 * 1024 * 1024)},
                             {"rules", parseJson(serializeRulePack(project.rules), 1024 * 1024)}}
                            .dump(2);
    parseJson(output, 16 * 1024 * 1024);
    return output;
}
Project parseProject(std::string_view source, const analysis::Context &expected, const std::filesystem::path &root) {
    const auto j = parseJson(source, 16 * 1024 * 1024);
    fields(j, {"format", "version", "context", "library", "signatures", "review", "rules"});
    demand(j.at("format") == "mrr-reconstruction-project" && j.at("version") == 1,
           "Unsupported reconstruction workspace version");
    Project project;
    project.context = analysis::detail::context(j.at("context"));
    demand(project.context == expected, "Saved reconstruction workspace ROM/backend/revision/configuration differs; "
                                        "reuse rule packs explicitly instead");
    project.library = AssetLibrary::parse(j.at("library").dump(), root);
    project.signatures = SignatureDatabase::parse(j.at("signatures").dump());
    project.review = ReviewLedger::parse(j.at("review").dump());
    project.rules = parseRulePack(j.at("rules").dump());
    return project;
}
std::vector<SpriteGroup> correctGroups(const Observation &observation, std::span<const SpriteGroup> proposed,
                                       const ReviewLedger &ledger) {
    std::map<std::string, std::vector<std::string>> authored;
    std::map<std::string, const Correction *> decisions;
    for (const auto &sprite : observation.sprites) {
        const auto *correction = ledger.find(sprite.source);
        if (correction && accepted(correction->status) && correction->category.starts_with("group/")) {
            authored[correction->category].push_back(sprite.source);
            decisions[sprite.source] = correction;
        }
    }
    const auto build = [&](SpriteGroup group, const std::vector<std::string> &members) {
        group.members = members;
        group.evidence.graphics = members;
        group.signature = {};
        bool first = true;
        std::vector<std::uint64_t> data;
        for (const auto &id : members) {
            const auto sprite = std::ranges::find(observation.sprites, id, &SpriteSample::source);
            demand(sprite != observation.sprites.end(), "Authored group references unavailable source primitive");
            if (first) {
                group.bounds = sprite->bounds;
                first = false;
            } else {
                group.bounds.min = {std::min(group.bounds.min.x, sprite->bounds.min.x),
                                    std::min(group.bounds.min.y, sprite->bounds.min.y), 0};
                group.bounds.max = {std::max(group.bounds.max.x, sprite->bounds.max.x),
                                    std::max(group.bounds.max.y, sprite->bounds.max.y), 0};
            }
            data.push_back(sprite->signature.exact);
            data.push_back(sprite->signature.secondary);
        }
        group.signature.exact = analysis::contentDigest(std::as_bytes(std::span(data)));
        group.signature.dimensions = group.bounds.max - group.bounds.min;
        return group;
    };
    std::vector<SpriteGroup> result;
    for (const auto &group : proposed) {
        std::vector<std::string> members;
        for (const auto &member : group.members)
            if (!decisions.contains(member))
                members.push_back(member);
        if (members.empty())
            continue;
        auto kept = build(group, members);
        if (const auto *review = ledger.find(group.key); review && review->status == Status::rejected) {
            kept.evidence.status = Status::rejected;
            kept.evidence.notes = review->notes;
        }
        result.push_back(std::move(kept));
    }
    for (auto &[key, members] : authored) {
        std::sort(members.begin(), members.end());
        SpriteGroup group;
        group.key = key;
        group.evidence.context = observation.context;
        group.evidence.first = group.evidence.last = observation.frame;
        group.evidence.method = "explicit authored primitive split/merge";
        group.evidence.status = Status::accepted;
        group.evidence.score = 1;
        group.evidence.author = decisions.at(members.front())->author;
        group.evidence.notes = decisions.at(members.front())->notes;
        group.evidence.reasons = {
            "Authored composition overrides automatic candidates; gameplay identity is still separate"};
        group = build(std::move(group), members);
        result.push_back(std::move(group));
    }
    demand(result.size() <= 512, "Corrected grouping result budget exceeded");
    return result;
}
} // namespace mrr::reconstruction
