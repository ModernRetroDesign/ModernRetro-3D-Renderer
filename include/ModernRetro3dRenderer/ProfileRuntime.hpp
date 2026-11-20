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
    void deactivate() noexcept;
    const std::string& message() const noexcept { return message_; }
private:
    struct Resource;
    struct Live;
    ProfileManager manager_;
    IRenderer& renderer_;
    const SpriteAtlas* demoAtlas_;
    TextureId demoTexture_;
    std::map<const ProfileAsset*, std::weak_ptr<Resource>> cache_;
    std::weak_ptr<Resource> particleResource_;
    std::unique_ptr<Live> live_;
    std::string message_;
};

} // namespace mrr
