#pragma once

#include <ModernRetro3dRenderer/Profiles.hpp>
#include <ModernRetro3dRenderer/Particles.hpp>
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>

namespace mrr {

struct AssetHandles { TextureId texture{}; MeshId mesh{}; };
using ProfileHandles = std::map<std::string, AssetHandles, std::less<>>;
struct ProfileApplyCosts { double world{}, mapping{}; }; // milliseconds

// The renderer and the profile owner retain all resources referenced by these handles.
class ProfilePresentation {
public:
    ProfilePresentation(std::shared_ptr<const PreparedProfile> profile, ProfileHandles handles,
                        const SpriteAtlas* genericAtlas, TextureId genericTexture);

    const PreparedProfile& profile() const { return *profile_; }
    const ProfileHandles& handles() const { return handles_; }
    void advance(const FrameState& frame, const CameraState& camera);
    void reset() noexcept { animation_.reset(); particles_.reset(); reconstruction_.clear(); }
    const reconstruction::ReconstructedScene& reconstructionResult() const{return reconstruction_.result();}
    void apply(RenderScene& scene, const FrameState& previous, const FrameState& current, float alpha,
               bool flat = false, const std::map<ObjectId, bool>& overrides = {}, ProfileApplyCosts* costs = nullptr) const;
    Resolution inspect(const SourceKeys& keys) const;
    const EffectProfile& effect(GameplayEventType event) const;
private:
    struct TileMeshes {
        std::optional<std::string> scene;
        TilemapState map;
        std::vector<MeshInstance> meshes;
    };
    bool ready(const Appearance& appearance) const;
    Material material(const Appearance& appearance, Material value) const;
    SpriteSelection spriteSelection(const Resolution& resolution, const SourceKeys& keys) const;
    void appendReplacement(RenderScene& scene, const Resolution& resolution, const SourceKeys& keys,
                           const ObjectState& object, Transform pose, double time) const;
    void decorate(MeshInstance& mesh, const Appearance& appearance) const;
    void world(RenderScene& scene, const FrameState& current, double time) const;
    std::shared_ptr<const PreparedProfile> profile_;
    ProfileHandles handles_;
    const SpriteAtlas* genericAtlas_;
    TextureId genericTexture_;
    SpriteAnimator animation_;
    ParticleSystem particles_;
    mutable std::vector<std::optional<TileMeshes>> tileMeshes_;
    mutable reconstruction::SceneReconstructor reconstruction_;
};
} // namespace mrr
