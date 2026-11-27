// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <functional>
namespace mrr {
class ConsoleAudio;
int audioAcceptance(ConsoleAudio &, ICartridgeBackend &, IRenderer &, const std::filesystem::path &,
                    const std::function<void(InputState)> &, const std::function<RenderScene()> &);
} // namespace mrr
