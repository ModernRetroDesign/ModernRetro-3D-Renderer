// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Reconstruction.hpp>

namespace mrr::reconstruction {
struct MeshPose {
    double time{};
    MeshData mesh;
};
struct ModelClip {
    std::string name;
    bool loop = true;
    std::vector<MeshPose> poses;
};
struct BakingModel {
    std::string id, author, license, source;
    std::vector<ModelClip> clips;
    Material material{{1, 1, 1}};
    std::optional<RgbaImage> texture;
};
struct PixelProcessing {
    unsigned levels = 8, upscale = 1;
    bool dither{}, cleanEdges{};
    unsigned alphaThreshold = 128;
    std::vector<std::array<std::uint8_t, 3>> palette;
};
struct BakeSettings {
    unsigned directions = 8, resolution = 64, frames = 4, durationMs = 400;
    float elevation = .18F, margin = .15F, ambient = .35F;
    Vec3 light{.5F, 1, 1};
    PixelProcessing pixels;
    std::vector<std::string> clips;
    unsigned maximumAtlas = 1024;
};
struct BakedSprites {
    RgbaImage image;
    SpriteAtlas atlas;
    std::string atlasJson, metadataJson;
    std::uint64_t digest{};
    double milliseconds{};
    bool cancelled{};
};
BakedSprites bakeSprites(const BakingModel &, const BakeSettings & = {}, std::stop_token = {},
                         std::atomic<float> *progress = nullptr);
void exportSprites(const std::filesystem::path &root, std::string_view relativeStem, const BakedSprites &);
BakingModel staticModel(std::string id, const MeshData &, Material, std::string author, std::string license,
                        std::string source);
std::string serializeModel(const BakingModel &);
BakingModel parseModel(std::string_view);
BakingModel originalRobotModel(); // Original MIT mesh-pose demonstration, not skeletal/glTF animation.
} // namespace mrr::reconstruction
