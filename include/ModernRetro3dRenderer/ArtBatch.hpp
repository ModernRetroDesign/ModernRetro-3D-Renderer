// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ArtDirection.hpp>

namespace mrr::art {
struct Provenance {
    std::string source, author, license, game, history;
    bool authored{}, redistributionAllowed{};
};
struct BatchAsset {
    std::string id;
    RgbaImage image;
    std::string atlasJson;
    Provenance provenance;
    TextureOptions texture;
    std::optional<MapOptions> maps;
    std::optional<RgbaImage> height, roughness, metallic, ao, emissive;
};
struct BatchResult {
    std::string manifest;
    unsigned processed{}, cacheHits{};
    std::uint64_t generatedBytes{};
    double milliseconds{};
};
// Publishes one immutable content-addressed folder per asset. A cancelled batch
// retains completed cache entries; incomplete owned staging folders are removed.
BatchResult processBatch(const std::filesystem::path &generatedRoot, std::span<const BatchAsset>, Limits = {},
                         std::stop_token = {}, std::atomic<float> *progress = nullptr);
// Loads only confined raw RGBA/atlas sources. No network, executable plugins or game loaders.
std::vector<BatchAsset> loadBatch(const std::filesystem::path &sourceRoot, std::string_view job);
int batchMain(int argc, char **argv);
} // namespace mrr::art
