#pragma once

#include <ModernRetro3dRenderer/Scene.hpp>
#include <ModernRetro3dRenderer/Performance.hpp>

#include <functional>
#include <string_view>

namespace mrr {
namespace scene_capture { struct Texture; }
namespace recording { class Session; }

struct RgbaImage {
    unsigned width{}, height{};
    std::vector<std::uint8_t> rgba;
    bool mipmaps{}; // Opt-in for complete single images; streamed/native frames stay level zero.
};
struct TextureMipLevel {unsigned width{},height{};std::size_t offset{};};
struct TextureMipChain {std::vector<std::uint8_t> bytes;std::vector<TextureMipLevel> levels;};
TextureMipChain textureMipChain(const RgbaImage&,bool linear=false);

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
    virtual std::uint64_t texturePreview(TextureId id,SpriteFilter) const noexcept { return atlasPreview(id); }
    virtual std::optional<double> gpuFrameMilliseconds() const noexcept = 0;
    virtual std::string_view deviceName() const noexcept = 0;
    virtual bool validationEnabled() const noexcept = 0;
    virtual GraphicsCapabilities graphicsCapabilities() const noexcept { return {}; }
    virtual RenderTimings renderTimings() const noexcept { return {}; }
    virtual ResourceStatistics resourceStatistics() const noexcept { return {}; }
    virtual PipelineCacheStatistics pipelineCacheStatistics() const { return {}; }
    virtual void clearPipelineCache() {} // Queued owner-thread disk-cache action.
    virtual void observePerformance(const PerformanceFrame &) {}
    virtual void instanceBatching(bool) {} // Reference path for measured correctness/diagnostics.
    virtual bool reloadShaders() { return false; }
    virtual void graphicsControls(const RenderScene&) {}
    virtual bool displayControls(DisplaySettings &) { return false; }
    virtual void recordTo(std::weak_ptr<recording::Session>) {} // Owner-thread presentation readback only.
    virtual void showRecordingControls() {}
    virtual std::string presentationPreferences() const { return "{}"; }
    virtual void restorePresentationPreferences(std::string_view) {}
    virtual DisplayOutputCapabilities displayOutputCapabilities() const { return {}; }
    // Owner-thread presentation observation. Unsupported resources remain explicit.
    virtual std::shared_ptr<const scene_capture::Texture> captureTexture(TextureId) const { return {}; }
    virtual std::shared_ptr<const MeshData> captureMesh(MeshId) const { return {}; }
    virtual RenderScene presentationSnapshot(const RenderScene& scene) const { return scene; }
    virtual std::array<unsigned,2> presentationSize() const noexcept { return {}; }
};

}  // namespace mrr
