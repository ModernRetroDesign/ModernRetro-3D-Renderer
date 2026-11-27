// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
struct SDL_Window;
namespace mrr::renderer_tests {
void recordingFixture(IRenderer &,SDL_Window &,const std::filesystem::path &);
void recordingResizeFixture(IRenderer &,SDL_Window &,const std::filesystem::path &);
}
