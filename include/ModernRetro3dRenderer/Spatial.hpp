#pragma once

#include <ModernRetro3dRenderer/FrameState.hpp>

namespace mrr {

constexpr bool overlaps(const Bounds& a, const Bounds& b) {
    return a.min.x < b.max.x && a.max.x > b.min.x && a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}
constexpr Bounds expanded(Bounds box, float distance) {
    const Vec3 padding{distance, distance, distance};
    return {box.min - padding, box.max + padding};
}
constexpr Bounds centeredBounds(Vec3 center, Vec3 halfSize) { return {center - halfSize, center + halfSize}; }

// First impact of a line segment against a box, measured as a fraction of its length.
std::optional<float> segmentImpact(Vec3 start, Vec3 end, const Bounds& box);

}  // namespace mrr
