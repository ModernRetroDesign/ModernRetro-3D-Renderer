// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/NativeCompatibility.hpp>
namespace mrr::compatibility {
int acceptance(IRenderer *, const std::filesystem::path &profiles, const std::filesystem::path &scenarios,
               const std::filesystem::path &content, const SpriteAtlas *, TextureId);
}
