// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Compatibility.hpp>

namespace mrr::compatibility
{
struct FixSuggestion
{
    std::string id, problem, suspectedCause, proposedCorrection, scope, regressionRisk, verification;
    std::vector<std::string> evidence;
    double ranking{}; // A transparent heuristic ranking, not a probability.
};
// Candidates never mutate a profile or gameplay state. Accepted changes use
// existing reviewed profile copies and must be rerun against this exact scope.
std::vector<FixSuggestion> suggestCorrections(const Report &);
std::string serializeSuggestions(std::span<const FixSuggestion>);
} // namespace mrr::compatibility
