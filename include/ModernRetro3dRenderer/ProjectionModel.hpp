// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/GameAnalysis.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>

namespace mrr::analysis {
// An explicit source-model contract, not arbitrary camera/world recovery.
struct ProjectionModelRule {
    unsigned version=1, age=1, programCounter{};
    ObjectId source=1; // Authored grouping alias, never a native gameplay ID.
    std::array<unsigned,2> axes{0,2}, grid{2,2}, viewport{320,240};
    Vec2 minimum{};
    float step=1, scale=1;
    Review review=Review::candidate;
    std::string evidence;
};
void validateProjectionModel(const ProjectionModelRule&, bool complete);
std::shared_ptr<const Graphics3DFrame> reconstructProjectionModel(const Graphics3DFrame&,const ProjectionModelRule&);
} // namespace mrr::analysis
