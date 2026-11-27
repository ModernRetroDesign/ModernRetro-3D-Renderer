// SPDX-License-Identifier: MIT
#include "../project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/LaunchPreflight.hpp>
#include <algorithm>
namespace mrr::launch {
namespace {
std::filesystem::path directory(const std::filesystem::path &root, std::string_view sha, bool create) {
    project::demand(!root.empty() && project::digest(sha), "Invalid private launch selection identity");
    project::safeRoot(root);
    const auto parent = root / "launch-selections";
    if (!create && !std::filesystem::exists(parent))
        return parent / std::string(sha);
    return project::confined(root, "launch-selections/" + std::string(sha), create);
}
void validate(const CardSelection &s) {
    project::demand(!s.mask || *s.mask <= 3, "Unsupported card mask");
    for (const auto &p : s.profiles)
        project::demand(validProgressProfile(p), "Invalid card profile");
}
} // namespace
CardSelection loadCardSelection(const std::filesystem::path &root, std::string_view sha) {
    CardSelection result;
    if (root.empty() || !std::filesystem::exists(root))
        return result;
    const auto path = directory(root, sha, false) / "ps1-cards.json";
    if (!std::filesystem::exists(path))
        return result;
    const auto text = project::readFile(path, 4096);
    const auto j = project::Json::parse(text, [](int depth, project::Json::parse_event_t, project::Json &) {
        project::demand(depth <= 4, "Private launch nesting bound");
        return true;
    });
    project::demand(j.at("format") == "mrr-private-launch" && j.at("version").is_number_integer() &&
                        j.at("version") == 1 && j.at("backend") == "ares" && j.at("system") == "ps1" &&
                        j.at("gameSha256").get<std::string>() == sha,
                    "Private launch identity mismatch");
    project::demand(j.at("cardMask").is_number_unsigned() && j.at("cardMask").get<std::uint64_t>() <= 3,
                    "Invalid card mask");
    project::demand(j.at("cardProfiles").is_array() && j.at("cardProfiles").size() == 2,
                    "Invalid card profile count");
    result.mask = j.at("cardMask").get<unsigned>();
    j.at("cardProfiles").get_to(result.profiles);
    validate(result);
    result.revision = project::sha256(text);
    return result;
}
void saveCardSelection(const std::filesystem::path &root, std::string_view sha, CardSelection &selection) {
    validate(selection);
    project::demand(selection.mask.has_value(), "Explicit card mask required");
    std::filesystem::create_directories(root);
    const auto dir = directory(root, sha, true);
    std::filesystem::create_directories(dir);
    project::safeRoot(dir);
    project::Lease lease(dir / "selection.lock");
    const auto before = loadCardSelection(root, sha);
    project::demand(before.revision == selection.revision,
                    "Private card selection changed externally; reload before replacing it");
    const project::Json j = {{"format", "mrr-private-launch"},
                             {"version", 1},
                             {"backend", "ares"},
                             {"system", "ps1"},
                             {"gameSha256", sha},
                             {"cardMask", *selection.mask},
                             {"cardProfiles", selection.profiles}};
    if (before.mask == selection.mask && before.profiles == selection.profiles && !before.revision.empty())
        return;
    project::atomicJson(dir, "ps1-cards.json", j);
    selection = loadCardSelection(root, sha);
}
} // namespace mrr::launch
