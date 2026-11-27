// SPDX-License-Identifier: MIT
#pragma once
#include "GameProgressWorkspace.hpp"
#include <ModernRetro3dRenderer/Renderer.hpp>
namespace mrr {
int progressApplicationAcceptance(ICartridgeBackend &, GameProgressWorkspace &, IRenderer &,
                                  const std::filesystem::path &report, std::string_view mode,
                                  const std::function<void(InputState)> &tick,
                                  const std::function<const RenderScene &()> &scene,
                                  const std::function<void()> &overlay);
int discPresentationAcceptance(ICartridgeBackend &, IRenderer &, const std::filesystem::path &,
                               const std::function<void(InputState)> &,
                               const std::function<const RenderScene &()> &);
}
