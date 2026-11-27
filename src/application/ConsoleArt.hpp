// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ArtBatch.hpp>
#include <ModernRetro3dRenderer/ProfileRuntime.hpp>
#include <algorithm>
#include <future>

namespace mrr {
class ConsoleArt {
  public:
    ConsoleArt(IRenderer &, std::filesystem::path);
    ~ConsoleArt();
    void clear();
    void presentationRoot(std::filesystem::path root) { root_=std::move(root); }
    std::string projectDraft() const;
    void restoreProjectDraft(std::string_view);
    void resetTimeline() { controller_.reset(); }
    void poll(ProfileRuntime *runtime = nullptr); // Resource installation only between render calls.
    void panel(ProfileRuntime &, std::string_view game, std::string_view scene);
    void apply(RenderScene &, const FrameState *, const environment::State &, bool cinematic);
    void choose(std::shared_ptr<const art::Profile>);
    void followProfile();
    void requestPreview(art::BatchAsset, TextureId sourceTexture = 0);
    void cancel();
    bool preparing() const { return worker_.valid(); }
    bool previewReady() const { return preview_.has_value(); }
    bool failed() const { return failed_; }
    std::string_view message() const { return message_; }
    const art::BatchResult &batchResult() const { return batch_; }
    const RgbaImage *enhancedImage() const { return preview_ ? &preview_->enhanced : nullptr; }
    const art::MaterialMaps *materialMaps() const {
        return preview_ && preview_->maps ? &*preview_->maps : nullptr;
    }
    void enablePreview(bool value) { previewEnabled_ = value; }
    const std::vector<art::Finding> &findings() const { return findings_; }
    void analyze(ProfileRuntime &, std::string_view);
    void approveFinding(std::size_t, std::string_view reason);
    void correctFinding(ProfileRuntime &, std::size_t);
    std::filesystem::path saveStyle(std::string_view id);
    std::filesystem::path saveRevision(ProfileRuntime &, std::string_view id);
    void loadStyle(const std::filesystem::path &);
    void revert();
    void previewMode(unsigned v) { previewMode_ = int(std::min(v, 7U)); }
    void openTab(unsigned v) { requestedTab_ = int(std::min(v, 4U)); }
    bool visible{};

  private:
    struct Prepared {
        art::BatchAsset source;
        RgbaImage enhanced, difference, split;
        std::optional<art::MaterialMaps> maps;
        std::shared_ptr<const SpriteAtlas> atlas;
        art::BatchResult batch;
        TextureId target{};
        double milliseconds{};
    };
    struct Preview : Prepared {
        std::array<TextureId, 8> textures{};
    };
    static Prepared prepare(art::BatchAsset, TextureId, std::filesystem::path, bool, std::stop_token);
    void release();
    void inspector(ProfileRuntime &);
    void edit(std::string_view);
    void runSelected(ProfileRuntime &, bool all);
    void mapInput(ProfileRuntime &, const char *, std::string &);
    IRenderer &renderer_;
    std::filesystem::path root_;
    std::future<Prepared> worker_;
    std::future<art::BatchResult> batchWorker_;
    std::stop_source stop_;
    std::optional<Preview> preview_;
    art::BatchResult batch_;
    art::Controller controller_;
    std::shared_ptr<const art::Profile> selected_, queued_, previous_;
    const PreparedProfile *profileIdentity_{};
    std::shared_ptr<const art::Profile> boundArt_;
    std::map<TextureId, std::string> textureAssets_;
    std::map<MeshId, std::string> meshAssets_;
    std::set<std::string, std::less<>> registryAssets_;
    std::string asset_, message_, height_, roughness_, metallic_, ao_, emissive_;
    std::vector<art::Finding> findings_;
    std::vector<char> editor_ = std::vector<char>(256 * 1024), paletteEditor_ = std::vector<char>(16384);
    std::array<char, 512> path_{};
    std::array<char, 64> saveId_{};
    art::TextureOptions options_;
    art::MapOptions mapOptions_;
    std::atomic<float> progress_{};
    bool userOverride_{}, followRequested_{}, previewEnabled_ = true, makeMaps_ = true, failed_{};
    bool neutralLighting_{}, exportRequested_{}, analysisRequested_{};
    int previewMode_{};
    int requestedTab_ = -1;
    float zoom_ = 3;
};
} // namespace mrr
