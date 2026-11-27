// SPDX-License-Identifier: MIT
#pragma once
#include "ConsoleSession.hpp"
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <functional>
namespace mrr {
class ConsoleEnvironment;
class ConsoleAudio;
ConsoleRunOptions environmentRetailOptions(const std::filesystem::path &, const std::filesystem::path &);
int environmentRetailAcceptance(ConsoleEnvironment &, ConsoleAudio &, ICartridgeBackend &, IRenderer &,
                                const std::filesystem::path &, const std::filesystem::path &,
                                const std::filesystem::path &, const std::function<void(InputState)> &,
                                const std::function<RenderScene()> &);
int environmentAcceptance(ConsoleEnvironment &, ConsoleAudio &, ICartridgeBackend &, IRenderer &,
                          const std::filesystem::path &, const std::function<void(InputState)> &,
                          const std::function<RenderScene()> &, const std::function<bool(std::string_view)> &,
                          const std::function<std::optional<FrameState>()> &);
} // namespace mrr
