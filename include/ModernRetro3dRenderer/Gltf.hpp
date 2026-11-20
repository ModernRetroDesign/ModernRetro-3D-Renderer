#pragma once
#include <ModernRetro3dRenderer/Scene.hpp>
#include <functional>
namespace mrr {
struct GltfMesh {
    MeshData mesh;
    Material material{{1, 1, 1}};
};
// Scoped static glTF 2.0 reader. The caller validates paths and records dependencies.
GltfMesh readGltfMesh(std::string_view source, const std::function<std::string(std::string_view)> &buffer);
} // namespace mrr
