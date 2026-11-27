// SPDX-License-Identifier: MIT
#pragma once
#include "ConsoleControllers.hpp"
#include "GameProgressWorkspace.hpp"
#include <ModernRetro3dRenderer/Renderer.hpp>
namespace mrr {
class ControllerApplicationAcceptance {
  public:
    explicit ControllerApplicationAcceptance(bool write);
    ~ControllerApplicationAcceptance();
    void prepare(ConsoleControllers &, std::string_view sha256);
    int run(ICartridgeBackend &, ConsoleControllers &, GameProgressWorkspace &, IRenderer &,
            const std::filesystem::path &, const std::function<void(const std::array<InputState, 4> &)> &,
            const std::function<const RenderScene &()> &, const std::function<void()> &);

  private:
    struct State;
    std::unique_ptr<State> state_;
};
} // namespace mrr
