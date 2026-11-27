// SPDX-License-Identifier: MIT
#pragma once
#include "ConsoleSession.hpp"
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <functional>
namespace mrr {
class ConsoleArt;
class ConsoleStates;
class ConsoleCinematic;
int artGpuAcceptance(IRenderer &, const std::filesystem::path &);
int artCinematicAcceptance(ConsoleArt &, ConsoleCinematic &, ICartridgeBackend &, IRenderer &,
                           const std::function<void(InputState)> &, const std::function<RenderScene()> &);
int artNativeAcceptance(ConsoleArt &, ProfileRuntime &, ConsoleStates &, ICartridgeBackend &, IRenderer &,
                        const std::filesystem::path &, const std::function<void(InputState)> &,
                        const std::function<RenderScene()> &, const std::function<bool(std::string_view)> &,
                        const std::function<std::optional<FrameState>()> &);
ConsoleRunOptions artRetailOptions(const std::filesystem::path &, const std::filesystem::path &);
int artRetailAcceptance(ConsoleArt &, ProfileRuntime &, ConsoleStates &, ICartridgeBackend &, IRenderer &,
                        const std::filesystem::path &, const std::filesystem::path &,
                        const std::function<void(InputState)> &, const std::function<RenderScene()> &,
                        const std::function<std::optional<FrameState>()> &);
} // namespace mrr
