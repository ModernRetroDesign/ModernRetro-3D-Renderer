// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ArtBatch.hpp>
#include <ModernRetro3dRenderer/ProfileExchange.hpp>
namespace mrr::art {
struct Derivative {
    std::string asset;
    RgbaImage image;
    std::string atlasJson;
    unsigned atlasScale = 1;
    std::optional<MaterialMaps> maps;
    float emissiveIntensity = 1;
    float emissivePulse{};
    std::string provenanceJson;
};
// Existing private revision/package format, not a new registry or publication path.
// The original registered assets remain in the snapshot with -source IDs.
authoring::ProfilePackage profileSnapshot(ProfileManager &, std::string_view visual, const Profile &,
                                          std::span<const Derivative> = {});
} // namespace mrr::art
