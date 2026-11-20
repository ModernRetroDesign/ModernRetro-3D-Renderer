#pragma once

#include "Mock3D.hpp"
#include <ModernRetro3dRenderer/Spatial.hpp>

namespace mrr::arena {

struct Solids {
    const std::vector<TerrainSolid>& terrain;
    const Bounds* gate{};

    template<class Visitor>
    void visit(Visitor visitBox) const {
        for (const auto& solid : terrain) { visitBox(solid.bounds); }
        if (gate) { visitBox(*gate); }
    }
};

inline Bounds body(Vec3 feet, CharacterShape shape) {
    return {feet - Vec3{shape.radius, 0, shape.radius}, feet + Vec3{shape.radius, shape.height, shape.radius}};
}
bool move(const Solids& solids, CharacterShape shape, Vec3& feet, Vec3& velocity, float dt, unsigned& contacts);
std::optional<float> groundBelow(const Solids& solids, Vec3 feet);

}  // namespace mrr::arena
