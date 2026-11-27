// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/FrameState.hpp>
namespace mrr {
enum class ToneMap { none, reinhard, filmic };
struct ColorGrade {
    float exposure = 1, contrast = 1, saturation = 1, temperature{};
    Vec3 tint{1, 1, 1}, lift{}, gamma{1, 1, 1}, gain{1, 1, 1};
    ToneMap toneMap = ToneMap::none;
    bool operator==(const ColorGrade &) const = default;
};
void validateColorGrade(const ColorGrade &);
} // namespace mrr
