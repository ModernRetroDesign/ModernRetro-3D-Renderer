// SPDX-License-Identifier: MIT
#pragma once
#include "ConsoleStates.hpp"
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <functional>
namespace mrr {
class ConsoleAudio;class ConsoleCinematic;class ConsoleEnvironment;
int stateAcceptance(ConsoleStates &,ConsoleAudio &,ConsoleCinematic &,ConsoleEnvironment &,
    ICartridgeBackend &,IRenderer &,const std::filesystem::path &,std::string_view,
    const std::function<void(InputState)> &,const std::function<RenderScene()> &,
    const std::function<std::optional<FrameState>()> &,const std::function<bool()> &,
    const std::function<bool(std::string_view)> &,const std::function<std::uint64_t()> &);
}
