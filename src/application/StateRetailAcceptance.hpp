// SPDX-License-Identifier: MIT
#pragma once
#include "StateAcceptance.hpp"
namespace mrr {
int stateRetailAcceptance(ConsoleStates &,ICartridgeBackend &,IRenderer &,
    const std::filesystem::path &caseFile,const std::filesystem::path &reportFile,
    const std::function<void(InputState)> &,const std::function<RenderScene()> &,
    const std::function<bool()> &);
}
