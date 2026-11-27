#pragma once

#include <ModernRetro3dRenderer/FrameState.hpp>

#include <array>

namespace mrr {

struct Vec2 { float x{}, y{}; constexpr bool operator==(const Vec2&) const = default; };
using Matrix = std::array<float, 16>; // Column-major, column vectors.

Vec3 normalized(Vec3 v, Vec3 fallback);

struct CameraBasis { Vec3 right, up, forward; };
CameraBasis cameraBasis(const CameraState& camera);
Matrix multiply(const Matrix& a, const Matrix& b);
Matrix modelFromTransform(const Transform&);
Matrix clipFromWorld(const CameraState& camera, float aspect);
std::optional<Vec3> projectToNdc(const Matrix& clip, Vec3 point);

struct PixelSettings {
    unsigned width = 320, height = 200;
    bool lowResolution = false;
    bool preserveAspect = true;
    bool integerScale = true;
    bool snapScreenSprites = true;
};
struct Viewport { float x, y, width, height; };
Viewport pixelViewport(const PixelSettings& settings, unsigned width, unsigned height);

}  // namespace mrr
