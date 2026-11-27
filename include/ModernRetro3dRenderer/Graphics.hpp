#pragma once

#include <ModernRetro3dRenderer/Camera.hpp>
#include <ModernRetro3dRenderer/ColorGrade.hpp>
#include <filesystem>

namespace mrr {
enum class LightType { directional, point, spot };
struct Light {
    LightType type = LightType::directional;
    Vec3 position{0, 8, 0}, direction{-.46F, -.85F, -.55F}, color{1, 1, 1};
    float intensity = 3, range = 20, innerCone = .35F, outerCone = .6F;
    bool shadow = false;
};
enum class Quality { low, medium, high, ultra };
enum class DebugView { shaded, normal, roughness, metallic, albedo, depth, shadow, lightInfluence, hdr };
struct GraphicsSettings {
    bool enabled = false, pbr = true, shadows = true, bloom = true, fog = true, reflections = true,
         ssr = false;
    bool requestRayTracing = false;
    Quality quality = Quality::high;
    ToneMap toneMap = ToneMap::filmic;
    DebugView debug = DebugView::shaded;
    unsigned shadowResolution = 1024, shadowCascades = 2, bloomIterations = 2, maxLights = 8,
             particleBudget = 512;
    float exposure = 1, contrast = 1, saturation = 1, bloomThreshold = 1, bloomIntensity = .12F,
          bloomRadius = 2;
    float shadowBias = .002F, normalBias = .02F, shadowDistance = 40;
    float fogDensity = .025F, fogStart = 5, reflectionIntensity = .5F;
    Vec3 tint{1, 1, 1}, fogColor{.10F, .15F, .21F}, ambient{.08F, .09F, .12F};
    Vec3 gradeLift{}, gradeGamma{1,1,1}, gradeGain{1,1,1};
    std::vector<Vec3> gradePalette; // Optional scene-linear approved output colors, at most 256.
    bool operator==(const GraphicsSettings &) const = default;
};
struct GraphicsCapabilities {
    unsigned apiVersion{}, maxImageDimension{}, maxSamplers{}, maxStorageBufferRange{};
    unsigned driverVersion{}; // Opaque Vulkan vendor encoding; compare, do not decode as a display-driver string.
    unsigned maxBoundDescriptorSets{}, maxPushConstants{}, maxRayRecursionDepth{};
    std::uint64_t maxAccelerationStructureGeometries{};
    bool hdr{}, sampledDepth{}, timestamps{}, accelerationStructure{}, rayQuery{}, rayPipeline{},
        bufferAddress{};
    bool deferredHostOperations{}, rayTracingEnabled = false;
    bool independentBlend{};
};
struct RenderTimings {
    std::optional<double> frame, shadow, opaque, transparent, post;
    double preparation{};
    std::uint64_t targetBytes{};
    unsigned draws{}, lights{};
    double fenceWait{}, acquire{}, recording{}, submission{}, presentation{};
    unsigned submittedDraws{}, instances{};
    unsigned materialDescriptors{},materialReuses{};
    std::uint64_t submittedTriangles{};
    double uiPreparation{},textLayout{};
    unsigned uiDraws{},uiQuads{},uiGlyphs{},uiCulled{};
    std::uint64_t textCacheHits{},textCacheMisses{};
    std::size_t textCacheEntries{},textCacheGlyphs{};
    unsigned spriteDraws{},spriteInstances{},spriteCulled{};
    bool uiFallback{};
    std::string uiDiagnostic;
    double artDirection{};
};
GraphicsSettings graphicsPreset(Quality quality);
void validateGraphics(const GraphicsSettings &);
void validateLight(const Light &);
GraphicsSettings constrainGraphics(GraphicsSettings requested, const GraphicsCapabilities &);
void saveGraphics(const std::filesystem::path &, const GraphicsSettings &);
GraphicsSettings loadGraphics(const std::filesystem::path &);
GraphicsSettings parseGraphics(std::string_view);
bool visibleBounds(const Matrix &clipFromLocal, const Bounds &);
} // namespace mrr
