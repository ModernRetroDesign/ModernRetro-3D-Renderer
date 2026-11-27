// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
struct SDL_Window;
namespace mrr::renderer_tests {
void displayFixture(IRenderer &,SDL_Window &,const std::filesystem::path &newReport);
}
