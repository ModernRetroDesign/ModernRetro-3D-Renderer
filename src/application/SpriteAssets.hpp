#pragma once

#include <ModernRetro3dRenderer/Renderer.hpp>

namespace mrr {

std::filesystem::path demoAtlasPath();
RgbaImage loadAtlasImage(const SpriteAtlas& atlas);

}  // namespace mrr
