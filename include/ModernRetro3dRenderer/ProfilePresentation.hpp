#pragma once

#include <ModernRetro3dRenderer/Profiles.hpp>
#include <ModernRetro3dRenderer/Particles.hpp>
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>

namespace mrr {

struct AssetHandles { TextureId texture{}; MeshId mesh{}; std::vector<MeshId> primitives; };
struct CharacterTrack {
    character::Controller playback;
    character::Pose pose;
    std::vector<Matrix> globals;
    std::shared_ptr<const std::vector<Matrix>> palette;
    std::shared_ptr<const character::SkeletalModel> model;
    std::shared_ptr<const ProfileAsset> sourceAsset;
    std::string state, confidence;
    std::map<std::string,double> events;
    std::map<std::string,std::uint64_t> eventIds;
};
struct CharacterTimeline {
    std::map<ObjectId,CharacterTrack> tracks;
    character::EventLedger ledger;
    std::optional<std::uint64_t> frame;
    std::optional<std::string> scene;
    double evaluationMs{},retargetMs{},attachmentMs{};
};
using ProfileHandles = std::map<std::string, AssetHandles, std::less<>>;
struct ProfileApplyCosts { double world{}, mapping{}; }; // milliseconds
struct ReplacementDecision {
    std::optional<ObjectId> source;
    std::string rule, asset, action, reason;
};

// The renderer and the profile owner retain all resources referenced by these handles.
class ProfilePresentation {
public:
    ProfilePresentation(std::shared_ptr<const PreparedProfile> profile, ProfileHandles handles,
                        const SpriteAtlas* genericAtlas, TextureId genericTexture);

    const PreparedProfile& profile() const { return *profile_; }
    const ProfileHandles& handles() const { return handles_; }
    std::span<const ReplacementDecision> replacementDecisions() const { return decisions_; }
    void advance(const FrameState& frame, const CameraState& camera);
    void reset() noexcept { animation_.reset(); particles_.reset(); reconstruction_.clear(); decisions_.clear(); art_.reset(); *characters_=CharacterTimeline{}; }
    void preservePlaybackFrom(const ProfilePresentation &other) { characters_=other.characters_;animation_=other.animation_;particles_=other.particles_; }
    const CharacterTimeline &characters() const { return *characters_; }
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
    SpriteSelection spriteSelection(const Resolution& resolution, const SourceKeys& keys, std::optional<ObjectId> = {}) const;
    void appendReplacement(RenderScene& scene, const Resolution& resolution, const SourceKeys& keys,
                           const ObjectState& object, Transform pose, double time) const;
    void decorate(MeshInstance& mesh, const Appearance& appearance) const;
    void appendAttachments(RenderScene &,const Appearance &,const ObjectState &,Transform,double) const;
    void world(RenderScene& scene, const FrameState& current, double time) const;
    std::shared_ptr<const PreparedProfile> profile_;
    ProfileHandles handles_;
    const SpriteAtlas* genericAtlas_;
    TextureId genericTexture_;
    SpriteAnimator animation_;
    ParticleSystem particles_;
    std::shared_ptr<CharacterTimeline> characters_=std::make_shared<CharacterTimeline>();
    mutable std::vector<std::optional<TileMeshes>> tileMeshes_;
    mutable reconstruction::SceneReconstructor reconstruction_;
    mutable std::vector<ReplacementDecision> decisions_;
    std::shared_ptr<const UIResources> interfaceResources_;
    art::Controller art_;
};
} // namespace mrr
