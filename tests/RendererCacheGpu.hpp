// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <filesystem>
namespace mrr::renderer_tests {
void cacheFixture(IRenderer &, const std::filesystem::path &newReport, bool clear);
}
