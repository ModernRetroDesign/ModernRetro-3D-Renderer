// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
namespace mrr {
// Lossless top-down RGBA8, no gamma/alpha conversion. Same encoder as sprite baking.
std::vector<std::byte> encodePng(const RgbaImage &);
} // namespace mrr
