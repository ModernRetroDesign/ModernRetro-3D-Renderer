// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Reconstruction.hpp>
#include <ModernRetro3dRenderer/Character.hpp>

namespace mrr::reconstruction {
struct MeshPose {
    double time{};
    MeshData mesh;
};
struct ModelClip {
    std::string name;
    bool loop = true;
    std::vector<MeshPose> poses;
    double duration{}; // zero retains legacy mesh-pose inferred duration
};
struct BakingModel {
    std::string id, author, license, source;
    std::vector<ModelClip> clips;
    Material material{{1, 1, 1}};
    std::optional<RgbaImage> texture;
    bool skeletal{};
    std::shared_ptr<const character::SkeletalModel> rig;
    character::RootPolicy root;
    std::uint64_t rigIdentity{};
    bool sampledFrames{};
};
struct PixelProcessing {
    unsigned levels = 8, upscale = 1;
    bool dither{}, cleanEdges{};
    unsigned alphaThreshold = 128;
    std::vector<std::array<std::uint8_t, 3>> palette;
    bool outline{};
    std::array<std::uint8_t,3> outlineColor{16,16,24};
};
struct BakeSettings {
    unsigned directions = 8, resolution = 64, frames = 4, durationMs = 400;
    float elevation = .18F, margin = .15F, ambient = .35F;
    Vec3 light{.5F, 1, 1};
    PixelProcessing pixels;
    std::vector<std::string> clips;
    unsigned maximumAtlas = 1024;
    float startAngle{};
    unsigned shadingBands{};
    double sampleFps{},startSeconds{},endSeconds{}; // zero end selects clip end
    bool keyframeAligned{};
    unsigned padding=1;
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
BakingModel skeletalModel(const character::SkeletalModel &,std::string id,std::string author,
                         std::string license,std::string source,unsigned samples=16,
                         const std::vector<std::string> &clips={},character::RootPolicy root={});
PixelProcessing pixelPreset(std::string_view style);
BakingModel sampleSkeletalFrames(const BakingModel &,const BakeSettings &);
std::uint64_t bakeFingerprint(const BakingModel &,const BakeSettings &);
// Worker-owned, bounded cache. Immutable results may outlive eviction.
class SpriteBakeCache {
  public:
    std::shared_ptr<const BakedSprites> get(const BakingModel &,const BakeSettings &,
        std::stop_token = {},std::atomic<float> *progress=nullptr);
    unsigned hits() const { return hits_; }
    void clear() { entries_.clear();hits_=0; }
  private:
    std::map<std::uint64_t,std::shared_ptr<const BakedSprites>> entries_;
    unsigned hits_{};
};
} // namespace mrr::reconstruction
