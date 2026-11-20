#include <ModernRetro3dRenderer/ProfileRuntime.hpp>

#include <iostream>
#include <stdexcept>

namespace mrr {

struct ProfileRuntime::Resource {
    IRenderer& renderer;
    std::shared_ptr<const ProfileAsset> asset;
    AssetHandles handles;
    ~Resource() {
        try {
            if (handles.mesh) { renderer.releaseMesh(handles.mesh); }
            if (handles.texture) { renderer.releaseSpriteTexture(handles.texture); }
        } catch (const std::exception& e) { std::cerr << "Releasing profile asset: " << e.what() << '\n'; }
    }
};

struct ProfileRuntime::Live {
    std::vector<std::shared_ptr<Resource>> resources;
    std::optional<ProfilePresentation> presentation;
};

ProfileRuntime::ProfileRuntime(std::filesystem::path root, IRenderer& renderer, const SpriteAtlas* demoAtlas,
                               TextureId demoTexture)
    : manager_(std::move(root)), renderer_(renderer), demoAtlas_(demoAtlas), demoTexture_(demoTexture) {}
ProfileRuntime::~ProfileRuntime() = default;
ProfilePresentation* ProfileRuntime::active() noexcept { return live_ ? &*live_->presentation : nullptr; }
const ProfilePresentation* ProfileRuntime::active() const noexcept { return live_ ? &*live_->presentation : nullptr; }

bool ProfileRuntime::activate(std::string_view id, std::string_view backend, std::string_view content, std::string_view sha256,
                              std::string_view gameProfile) {
    try {
        auto profile = manager_.prepare(id);
        if ((!gameProfile.empty() && profile->game != gameProfile) || !profile->appliesTo(backend, content, sha256)) {
            throw std::runtime_error("Profile targets a different game or ROM revision");
        }
        auto staged = std::make_unique<Live>();
        ProfileHandles handles;
        std::erase_if(cache_, [](const auto& entry) { return entry.second.expired(); });
        for (const auto& [name, asset] : profile->assets) {
            if (!asset->builtin.empty()) {
                if (demoTexture_) { handles.emplace(name, AssetHandles{demoTexture_}); }
                else if (profile->fallback == Fallback::reject) { throw std::runtime_error("Packaged robot atlas unavailable"); }
                continue;
            }
            auto resource = cache_[asset.get()].lock();
            if (!resource) {
                resource = std::shared_ptr<Resource>(new Resource{renderer_, asset, {}});
                if (asset->kind == "mesh") {
                    resource->handles.mesh = renderer_.uploadMesh(asset->mesh);
                    if (!resource->handles.mesh) { throw std::runtime_error("Renderer returned an invalid mesh handle"); }
                } else {
                    resource->handles.texture = asset->linear ? renderer_.uploadDataTexture(asset->image) :
                        renderer_.uploadSpriteTexture(asset->image);
                    if (!resource->handles.texture) { throw std::runtime_error("Renderer returned an invalid texture handle"); }
                }
                cache_[asset.get()] = resource;
            }
            handles.emplace(name, resource->handles);
            staged->resources.push_back(std::move(resource));
        }
        TextureId genericTexture = demoTexture_;
        if (!genericTexture && profile->fallback == Fallback::genericSprite) {
            auto resource = std::shared_ptr<Resource>(new Resource{renderer_, {}, {}});
            resource->handles.texture = renderer_.uploadSpriteTexture({1, 1, {255, 255, 255, 255}});
            if (!resource->handles.texture) { throw std::runtime_error("Renderer returned an invalid placeholder texture"); }
            genericTexture = resource->handles.texture;
            staged->resources.push_back(std::move(resource));
        }
        if (profile->graphics.enabled && profile->graphics.particleBudget) {
            auto resource=particleResource_.lock();
            if (!resource) {
                resource=std::shared_ptr<Resource>(new Resource{renderer_,{},{}});
                resource->handles.texture=renderer_.uploadSpriteTexture(particleImage());
                if (!resource->handles.texture) { throw std::runtime_error("Invalid particle texture handle"); }
                particleResource_=resource;
            }
            handles.emplace("$particles",resource->handles);
            staged->resources.push_back(std::move(resource));
        }
        staged->presentation.emplace(profile, std::move(handles), demoAtlas_, genericTexture);
        // Build all potentially throwing status text before publishing the candidate.
        message_ = "Active: " + profile->name;
        live_.swap(staged);
        return true;
    } catch (const std::exception& error) {
        message_ = "Profile " + std::string(id) + ": " + error.what();
        return false;
    }
}

bool ProfileRuntime::reload(std::string_view backend, std::string_view content, std::string_view sha256) {
    if (!live_) { return false; }
    const auto id = active()->profile().id;
    return activate(id, backend, content, sha256);
}
void ProfileRuntime::deactivate() noexcept {
    live_.reset();
    message_.clear();
}

} // namespace mrr
