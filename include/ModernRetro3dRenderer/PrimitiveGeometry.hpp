// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Scene.hpp>
namespace mrr {
// Exact existing renderer primitives, shared by GPU upload and immutable capture.
// These are renderer assets, never reconstructed native-console world geometry.
MeshData primitiveGeometry(Primitive);
} // namespace mrr
