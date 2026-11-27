// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>

namespace mrr::authoring {
struct WizardProgress {
    analysis::Context context;
    std::string id="analyzed-game",name="Analyzed game";
    unsigned stage{},replacement{};
    std::array<std::string,6> notes;
    std::array<bool,6> skipped{};
    analysis::DecoderProgram program;
    std::vector<analysis::AssetAssignment> assets;
};
std::string serializeWizard(const WizardProgress&);
WizardProgress parseWizard(std::string_view,const analysis::Context& expected);
} // namespace mrr::authoring
