// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
struct SDL_Window;
namespace mrr {
class ConsoleCinematic;
class ConsoleAudio;
int cinematicAcceptance(ConsoleCinematic &, ConsoleAudio &, ICartridgeBackend &, IRenderer &, SDL_Window &,
                        const std::filesystem::path &, bool world, const std::function<void(InputState)> &,
                        const std::function<RenderScene()> &, const std::function<bool(std::string_view)> &);
} // namespace mrr
