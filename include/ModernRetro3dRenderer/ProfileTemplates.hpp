// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ProfileBootstrap.hpp>

namespace mrr::authoring {
struct TemplateRule {
    std::string id, target, valueJson;
    std::vector<std::string> capabilities,observations,verification;
};
struct ProfileTemplate {
    std::string id,kind,author,license,limitations;
    std::vector<std::string> systems;
    std::vector<TemplateRule> rules;
};
struct TemplateResult {
    DraftProfile draft;
    std::vector<std::string> applied,skipped,conflicts;
};
std::string serializeTemplate(const ProfileTemplate&);
ProfileTemplate parseTemplate(std::string_view);
// Only explicitly selected rule IDs participate. Existing values require
// explicit replacement approval; verified executable mappings are never copied
// or replaced. Structure/animation recipes remain unbound authoring proposals.
TemplateResult applyTemplate(const DraftProfile&,const ProfileTemplate&,
    std::span<const std::string> selected,const std::set<std::string>& capabilities,
    const std::set<std::string>& observations,const std::set<std::string>& replaceTargets={});
} // namespace mrr::authoring
