// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/PrimitiveGeometry.hpp>
#include <stdexcept>
namespace mrr {
MeshData primitiveGeometry(Primitive primitive) {
    MeshData mesh;
    auto &vertices = mesh.vertices;
    auto &indices = mesh.indices;
    if (primitive == Primitive::box) {
        const auto face = [&](Vec3 n, Vec3 u, Vec3 v) {
            const auto base = static_cast<std::uint16_t>(vertices.size());
            const auto center = n * .5F;
            vertices.push_back({center - u - v, n, {0, 0}});
            vertices.push_back({center + u - v, n, {1, 0}});
            vertices.push_back({center + u + v, n, {1, 1}});
            vertices.push_back({center - u + v, n, {0, 1}});
            for (const int index : {0, 1, 2, 0, 2, 3})
                indices.push_back(static_cast<std::uint16_t>(base + index));
        };
        face({1, 0, 0}, {0, 0, -.5F}, {0, .5F, 0});
        face({-1, 0, 0}, {0, 0, .5F}, {0, .5F, 0});
        face({0, 1, 0}, {.5F, 0, 0}, {0, 0, -.5F});
        face({0, -1, 0}, {.5F, 0, 0}, {0, 0, .5F});
        face({0, 0, 1}, {.5F, 0, 0}, {0, .5F, 0});
        face({0, 0, -1}, {-.5F, 0, 0}, {0, .5F, 0});
    } else if (primitive == Primitive::crystal) {
        for (const float x : {-.5F, .5F})
            for (const float y : {-.5F, .5F})
                for (const float z : {-.5F, .5F}) {
                    const auto n = normalized(Vec3{x, y, z}, {0, 1, 0});
                    const auto base = static_cast<std::uint16_t>(vertices.size());
                    vertices.push_back({{x, 0, 0}, n, {0, 0}});
                    vertices.push_back({{0, y, 0}, n, {.5F, 1}});
                    vertices.push_back({{0, 0, z}, n, {1, 0}});
                    for (const int index : {0, 1, 2})
                        indices.push_back(static_cast<std::uint16_t>(base + index));
                }
    } else
        throw std::runtime_error("Unsupported renderer primitive");
    return mesh;
}
} // namespace mrr
