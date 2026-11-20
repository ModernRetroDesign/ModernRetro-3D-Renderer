#pragma once

#include <ModernRetro3dRenderer/Scene.hpp>

#include <functional>
#include <string_view>

namespace mrr {

struct RgbaImage {
    unsigned width{}, height{};
    std::vector<std::uint8_t> rgba;
};

class IRenderer {
public:
    using Overlay = std::function<void()>;
    virtual ~IRenderer() = default;
    virtual void resize() noexcept = 0;
    // False means presentation was deferred, e.g. because the window is minimized.
    virtual bool render(const RenderScene& scene, const Overlay& drawOverlay, RgbaImage* capture = nullptr) = 0;
    // Resource changes run between render calls. An uploaded texture can be reused across scenes.
    virtual TextureId uploadSpriteTexture(const RgbaImage& image) = 0;
    virtual TextureId uploadDataTexture(const RgbaImage& image) { return uploadSpriteTexture(image); }
    virtual void releaseSpriteTexture(TextureId id) = 0;
    virtual bool updateSpriteTexture(TextureId, std::span<const std::byte>) { return false; }
    virtual MeshId uploadMesh(const MeshData& mesh) = 0;
    virtual void releaseMesh(MeshId id) = 0;
    virtual std::uint64_t atlasPreview(TextureId id) const noexcept = 0; // Backend-specific UI texture token.
    virtual std::optional<double> gpuFrameMilliseconds() const noexcept = 0;
    virtual std::string_view deviceName() const noexcept = 0;
    virtual bool validationEnabled() const noexcept = 0;
    virtual GraphicsCapabilities graphicsCapabilities() const noexcept { return {}; }
    virtual RenderTimings renderTimings() const noexcept { return {}; }
    virtual bool reloadShaders() { return false; }
    virtual void graphicsControls(const RenderScene&) {}
};

}  // namespace mrr
