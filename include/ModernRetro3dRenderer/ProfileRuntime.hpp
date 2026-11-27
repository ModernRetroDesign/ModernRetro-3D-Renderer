#pragma once

#include <ModernRetro3dRenderer/ProfilePresentation.hpp>

namespace mrr {

// Invoke mutations between renderer calls. An activation either publishes every staged handle or preserves the active set.
class ProfileRuntime {
public:
    ProfileRuntime(std::filesystem::path root, IRenderer& renderer, const SpriteAtlas* demoAtlas, TextureId demoTexture);
    ~ProfileRuntime();
    ProfileRuntime(const ProfileRuntime&) = delete;
    ProfileRuntime& operator=(const ProfileRuntime&) = delete;
    const ProfilePresentation* active() const noexcept;
    ProfilePresentation* active() noexcept;
    ProfileManager& manager() noexcept { return manager_; }
    bool activate(std::string_view id, std::string_view backend, std::string_view content, std::string_view sha256 = {},
                  std::string_view gameProfile = {});
    bool reload(std::string_view backend, std::string_view content, std::string_view sha256 = {});
    bool activateFrom(const std::filesystem::path& root, std::string_view id,
                      std::string_view backend, std::string_view content,
                      std::string_view sha256 = {}, std::string_view gameProfile = {});
    void requestActivation(std::string id,std::string backend,std::string content,std::string sha256={},std::string gameProfile={},std::size_t decodedBudget=64*1024*1024);
    bool pollActivation(std::string_view backend,std::string_view content,std::string_view sha256={},std::string_view gameProfile={});
    void cancelPreparation() noexcept;
    bool preparing() const;
    bool preparationReady()const;
    double preparationMilliseconds()const{return preparationMs_;}
    double commitMilliseconds()const{return commitMs_;}
    void deactivate() noexcept;
    // Both runtimes use the same renderer. Publish already prepared resources
    // without allocating, uploading, or touching native execution.
    void swapPrepared(ProfileRuntime&) noexcept;
    const std::string& message() const noexcept { return message_; }
    std::uint64_t texturePreview(TextureId id,SpriteFilter filter=SpriteFilter::nearest)const noexcept{return renderer_.texturePreview(id,filter);}
private:
    struct Resource;
    struct Live;
    struct Preparation;
    bool activatePrepared(std::shared_ptr<const PreparedProfile>,std::string_view id,std::string_view backend,std::string_view content,std::string_view sha256,std::string_view gameProfile);
    ProfileManager manager_;
    IRenderer& renderer_;
    const SpriteAtlas* demoAtlas_;
    TextureId demoTexture_;
    std::map<const ProfileAsset*, std::weak_ptr<Resource>> cache_;
    std::weak_ptr<Resource> particleResource_;
    std::vector<std::shared_ptr<Resource>> characterResources_;
    std::unique_ptr<Live> live_;
    std::string message_;
    double preparationMs_{},commitMs_{};
    std::unique_ptr<Preparation> preparation_;
};

} // namespace mrr
