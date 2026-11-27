// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <filesystem>
struct SDL_Window;
namespace mrr::renderer_tests {
bool interfaceFixture(IRenderer&,SDL_Window&,const std::filesystem::path& newReport,bool readOnly);
}
