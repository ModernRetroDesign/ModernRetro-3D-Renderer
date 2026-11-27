// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Camera.hpp>
#include <string_view>

namespace mrr {
struct SpriteInstance;
struct SpritePlane;
struct Rect2D {
    float x{}, y{}, width{}, height{};
    constexpr bool operator==(const Rect2D&) const = default;
};
// Source pixels, authored logical units and texture pixels are independent.
// unitsPerLogical converts authored dimensions to the existing scene units.
struct SpriteSizing {
    Vec2 sourceSize{}, logicalSize{1,1}, visualSize{1,1};
    Vec2 pivot{.5F,1}, offset{};
    std::optional<Vec2> pixelPivot;
    float unitsPerLogical = 1;
    bool overflow = true;
    int layer{};
    std::optional<Rect2D> clip; // Authored console-screen clipping, never hardware sprite bounds.
};
SpriteSizing parseSpriteSizing(std::string_view json);
std::string serializeSpriteSizing(const SpriteSizing&);
void sizeSprite(SpriteInstance&, const SpriteSizing&, unsigned frameWidth, unsigned frameHeight,
                bool flipX = false, bool flipY = false, Vec2 animationOffset = {});
bool spriteOutsideClip(const SpritePlane&, const Matrix& clip) noexcept;
Rect2D intersectRect(Rect2D, Rect2D) noexcept;
bool validRect(Rect2D) noexcept;
} // namespace mrr
