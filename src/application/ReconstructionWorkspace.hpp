// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ReconstructionProject.hpp>
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <future>
#include <set>
#include <mutex>
#include <thread>

namespace mrr {
class ReconstructionWorkspace {
  public:
    ReconstructionWorkspace(IRenderer &, std::filesystem::path root);
    ~ReconstructionWorkspace();
    void bind(analysis::Context);
    std::string projectDraft() const;
    void restoreProjectDraft(std::string_view,const std::filesystem::path& assets = {});
    void discontinuity();
    void observe(reconstruction::Observation);
    bool collecting() const {
        return visible && capture_;
    }
    bool update(ProfileRuntime &, const FrameState *, const std::function<reconstruction::Observation()> &,
                const std::function<bool(std::string_view)> &activate);
    void draw(ProfileRuntime &, const FrameState *, TextureId original, unsigned width, unsigned height);
    void preview(RenderScene &, const FrameState &, const ProfilePresentation *);
    void selectTab(unsigned index) {
        requestedTab_ = index;
    }
    void selectCharacterPreview(std::string rig,std::string clip,std::string settings) {
        characterRig_=std::move(rig);characterClip_=std::move(clip);characterJson_=std::move(settings);
        characterViewer_=true;characterBones_=true;
    }
    void closeCharacterPreview(){characterViewer_=false;}
    bool previewActive() const {return previewEnabled||characterViewer_;}
    void analyze();
    void bake();
    bool running() const {
        return running_.load();
    }
    void cancel();
    const std::vector<reconstruction::SpriteGroup> &groups() const {
        return results_.groups;
    }
    const std::vector<reconstruction::GeometryCluster> &clusters() const {
        return results_.clusters;
    }
    const std::vector<reconstruction::TileClassification> &tiles() const {
        return results_.tiles;
    }
    const std::optional<reconstruction::BakedSprites> &baked() const {
        return baked_;
    }
    bool visible{}, previewEnabled{};
    reconstruction::Project project;
    reconstruction::BakingModel model;
    reconstruction::BakeSettings bakeSettings;
    std::string message;

  private:
    struct Results {
        std::vector<reconstruction::SpriteGroup> groups;
        std::vector<reconstruction::GeometryCluster> clusters;
        std::vector<reconstruction::TileClassification> tiles;
        std::vector<reconstruction::MatchSource> sources;
        std::vector<reconstruction::AssetSuggestion> suggestions;
        std::vector<reconstruction::AnimationSuggestion> animations;
        std::optional<reconstruction::BakedSprites> baked;
        std::string error;
        std::uint64_t frame{};
        double milliseconds{};
        reconstruction::Observation observation;
    };
    IRenderer &renderer_;
    std::filesystem::path root_;
    std::vector<reconstruction::Observation> history_;
    Results results_;
    std::optional<Results> pending_;
    std::mutex mutex_;
    std::jthread worker_;
    std::atomic<bool> running_{};
    std::atomic<float> progress_{};
    reconstruction::VisualTracker tracker_;
    reconstruction::SceneReconstructor previewEngine_;
    SpriteAnimator animator_;
    std::optional<reconstruction::BakedSprites> baked_;
    reconstruction::SpriteBakeCache bakeCache_;
    TextureId bakeTexture_{};
    reconstruction::GroupSettings grouping_;
    reconstruction::Budget budget_;
    std::optional<unsigned> requestedTab_;
    unsigned source_{}, suggestion_{}, tile_{}, group_{}, targetObject_{};
    std::uint64_t trackedFrame_{};
    int historyFrame_{};
    std::size_t historyBytes_{};
    std::set<std::string> mergeGroups_;
    std::string clip_, fallbackClip_, animationFilter_, modeFilter_, collisionReference_;
    int kindFilter_ = 0;
    unsigned directionFilter_{}, reviewDirections_{};
    float animationRate_ = 1;
    bool allClips_ = true;
    std::string characterRig_, characterClip_="idle", characterJson_, characterProfileId_="local-character-draft";
    bool characterViewer_{}, characterBones_{}, characterSave_{}, characterBake_{};
    float characterTime_{},characterRate_=1,characterRootLimit_{};
    unsigned characterRule_{};
    std::string author_ = "Local developer", notes_, profileId_ = "authored-reconstruction", baseVisual_, modelPath_,
                projectPath_ = "assets/reconstruction/session.json", importPath_,
                bakeStem_ = "assets/reconstruction/workshop-robot",
                packPath_ = "assets/reconstruction/environment.rules.json", assetFilter_, licenseFilter_,
                groupName_ = "manual-composite";
    bool capture_ = true, autoAnalyze_{}, captureRequested_{}, analyzeRequested_{}, bakeRequested_{}, indexRequested_{},
         saveRequested_{}, loadRequested_{}, exportRequested_{}, exportBaked_{}, importModel_{}, savePack_{},
         loadPack_{}, activateExport_ = true;
    std::vector<std::string> unresolved_;
    void index(ProfileRuntime &);
    void publish();
    void reviewSelected(reconstruction::Status, bool lock = false);
};
} // namespace mrr
