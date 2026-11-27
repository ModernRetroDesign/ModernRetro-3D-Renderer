// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
namespace mrr {
class ProfileUi;
class GameAnalysisUi;
class ReconstructionWorkspace;
class ConsoleArt;
class ConsoleAudio;
class ConsoleCinematic;
class ConsoleEnvironment;
class ProjectWorkspace;
int projectNativeAcceptance(ICartridgeBackend &, IRenderer &, ProfileRuntime &, ReconstructionWorkspace &,
                            ProjectWorkspace &, const std::function<ConsoleAudio &()> &,
                            const std::filesystem::path &profiles,
                            const std::function<void(InputState)> &tick,
                            const std::function<RenderScene()> &scene, const std::function<void()> &changed);
} // namespace mrr
