#pragma once
#include <ModernRetro3dRenderer/Display.hpp>

#include <ModernRetro3dRenderer/Sprite.hpp>
#include <ModernRetro3dRenderer/Graphics.hpp>
#include <ModernRetro3dRenderer/UI.hpp>

namespace mrr {
namespace art { struct Presentation; }

enum class Primitive { box, crystal };
using MeshId = std::uint32_t;
struct MeshVertex {
    Vec3 position, normal; std::array<float, 2> uv; Vec3 color{1, 1, 1};
    std::array<std::uint32_t,4> joints{};
    std::array<float,4> weights{};
};
struct MeshData { std::vector<MeshVertex> vertices; std::vector<std::uint16_t> indices; };
struct Material {
    Vec3 color;
    float pattern = 0;
    float emission = 0;
    TextureId texture{};
    SpriteFilter filter = SpriteFilter::nearest;
    float lighting = 1;
    float metallic = 0, roughness = .75F, occlusion = 1, normalScale = 1, opacity = 1, alphaCutoff = .5F;
    enum class Alpha { opaque, mask, blend } alpha = Alpha::opaque;
    bool doubleSided = true, castShadow = true;
    TextureId normalTexture{}, ormTexture{}, emissiveTexture{};
    Vec2 uvScale{1, 1}, uvOffset{};
    Vec3 emissiveColor{};
    EnvironmentMaterial environment;
    float emissionPulse{}; // Authored Hz on the presentation source clock; zero is constant.
};
void validateMaterial(const Material&);
struct MeshInstance {
    Primitive primitive;
    Transform transform;
    Material material;
    std::optional<ObjectId> source;
    MeshId mesh{};
    std::optional<std::size_t> terrainSlot{};
    std::array<unsigned, 2> uvRepeat{1, 1};
    std::shared_ptr<const std::vector<Matrix>> skin{};
    std::optional<Matrix> local{};
    std::string artAsset; // Registry identity is independent of a shared GPU texture handle.
    bool visible=true; // Presentation visibility retains captured geometry/source identity.
};
enum class SourceViewMode { original, split };
struct SourceView {
    TextureId texture{};
    unsigned width{}, height{};
    SourceViewMode mode = SourceViewMode::original;
};
struct RenderScene {
    CameraState camera;
    Vec3 clearColor;
    std::vector<MeshInstance> meshes;
    std::vector<SpriteInstance> sprites;
    PixelSettings pixels;
    std::vector<SpriteInstance> backgrounds{};
    std::optional<SourceView> sourceView{};
    GraphicsSettings graphics;
    DisplaySettings display;
    std::string displayContext; // Profile/game identity for local presentation preferences, never a path.
    std::vector<Light> lights;
    TextureId environment{};
    bool preserveMeshOrder{}; // Advanced renderer: submit in captured order without Z testing/writes.
    double presentationSeconds{};
    // Process overlay input but omit its pixels from an explicit analysis capture.
    bool captureSceneOnly{};
    std::shared_ptr<const UIPresentation> ui;
    std::optional<SourceView> originalFrame; // Read-only native surface for explicit ui fallback.
    bool preserveWorldAspect{}; // Enhanced native 2D: HD target inside the original camera viewport.
    std::optional<VideoPresentation> cinematic;
    EnvironmentRenderState atmosphere;
    std::shared_ptr<const art::Presentation> art;
    bool fixedPresentationSettings{}; // Frozen offline presentation ignores live graphics/light controls.
};

// Demo-specific reconstruction consumes only decoded state. alpha blends frames for presentation.
float presentationAlpha(const FrameState& previous, const FrameState& current, float alpha);
CameraState interpolateCamera(const FrameState& previous, const FrameState& current, float alpha);
Vec3 interpolatePosition(const FrameState& previous, const FrameState& current, const ObjectState& object, float alpha);
RenderScene reconstructPlatformer(const FrameState& previous, const FrameState& current, float alpha, bool meshCharacters = true);

}  // namespace mrr
