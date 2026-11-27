// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ArtDirection.hpp>
#include <ModernRetro3dRenderer/DisplayJson.hpp>
#include <ModernRetro3dRenderer/SceneCapture.hpp>

namespace nlohmann {
template <class T> struct adl_serializer<std::optional<T>> {
    static void to_json(json &j, const std::optional<T> &v) {
        if (v)
            j = *v;
        else
            j = nullptr;
    }
    static void from_json(const json &j, std::optional<T> &v) {
        if (j.is_null())
            v.reset();
        else
            v = j.template get<T>();
    }
};
} // namespace nlohmann
namespace mrr {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Vec2, x, y)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Vec3, x, y, z)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Transform, position, rotation, scale)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Bounds, min, max)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Rect2D, x, y, width, height)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(CameraState, eye, target, projection, verticalFov, orthoHeight, nearPlane,
                                   farPlane, up)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PixelSettings, width, height, lowResolution, preserveAspect, integerScale,
                                   snapScreenSprites)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EnvironmentMaterial, surface, waveAmplitude, waveFrequency, waveSpeed,
                                   refraction, reflection, wind, wetness, phase, shoreline, weatherResponsive)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EnvironmentRenderState, enabled, sky, underwater, reducedFlashes, skyMode,
                                   seconds, zenith, horizon, sunDirection, moonDirection, sunIntensity,
                                   moonIntensity, stars, clouds, cloudScale, haze, windDirection, windSpeed,
                                   gust, lightning, turbulence, snowCover, windSeed, underwaterColor,
                                   underwaterDensity, distortion, caustics, heightFog, fogHeight)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Material, color, pattern, emission, texture, filter, lighting, metallic,
                                   roughness, occlusion, normalScale, opacity, alphaCutoff, alpha,
                                   doubleSided, castShadow, normalTexture, ormTexture, emissiveTexture,
                                   uvScale, uvOffset, emissiveColor, environment, emissionPulse)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Light, type, position, direction, color, intensity, range, innerCone,
                                   outerCone, shadow)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GraphicsSettings, enabled, pbr, shadows, bloom, fog, reflections, ssr,
                                   requestRayTracing, quality, toneMap, debug, shadowResolution,
                                   shadowCascades, bloomIterations, maxLights, particleBudget, exposure,
                                   contrast, saturation, bloomThreshold, bloomIntensity, bloomRadius,
                                   shadowBias, normalBias, shadowDistance, fogDensity, fogStart,
                                   reflectionIntensity, tint, fogColor, ambient, gradeLift, gradeGamma,
                                   gradeGain, gradePalette)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteUV, u0, v0, u1, v1)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteStyle, filter, blend, depthWrite, alphaCutoff, depthTest, lighting,
                                   shadow, proxyScale, proxyShape, shadowGround, shadowSize, emission,
                                   shadowOpacity, fog)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SourceView, texture, width, height, mode)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FrameRect, x, y, width, height)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteFrame, index, durationMs)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteTrack, frames, flipX, flipY)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteClip, loop, speed, directions, offset)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteSizing, sourceSize, logicalSize, visualSize, pivot, offset,
                                   pixelPivot, unitsPerLogical, overflow, layer, clip)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteDefinition, size, pivot, billboard, hysteresisRadians, defaultClip,
                                   clips, directionOffsetRadians, sizing, frameSizing)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FontGlyph, frame, advance, bearing, size)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(BitmapFont, lineHeight, glyphs, kerning, missingGlyph, identity)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(UIElementState, id, category, confidence, provenance, visible, selected,
                                   sourceFrame, value, maximum, text, textId, originalRegion, phase)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(UIFrameState, sourceFrame, width, height, scene, provenance,
                                   separableRegions, elements)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ColorGrade, exposure, contrast, saturation, temperature, tint, lift, gamma,
                                   gain, toneMap)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(VideoPresentation, texture, width, height, sampleAspect, opacity,
                                   fadeBlack, fit, reframe, compare, artGrade)
} // namespace mrr
namespace mrr::scene_capture {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Origin, id, timestamp, applicationVersion, backend, backendVersion,
                                   backendRevision, system, gameSha256, gameRevision, session, projectId,
                                   projectRevision, observationFrame, previousObservationFrame,
                                   timelineGeneration, videoFrame, videoBoundary, presentationSeconds,
                                   interpolationAlpha, observedCamera, cameraConfidence, geometryConfidence,
                                   provenance, sourceGeometryComplete, worldComplete, profileRevisions,
                                   observationEvidence)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DependencyIssue, kind, id, reason)
namespace detail {
using J = nlohmann::json;
struct SpriteWire : SpriteInstance {
    std::string clipName;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SpriteWire, texture, uv, position, size, pivot, yaw, pitch, roll,
                                   billboard, space, style, tint, visible, source, direction, directionCount,
                                   frame, particle, animationSeconds, animationDuration, animationLoop,
                                   animationTerminalFrame, directionHysteresis, sourceSize, logicalSize,
                                   clipRect, layer, environment, artAsset, clipName)
struct MeshWire : MeshInstance {
    std::optional<std::vector<Matrix>> pose;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MeshWire, primitive, transform, material, source, mesh, terrainSlot,
                                   uvRepeat, local, artAsset, pose)
inline J spriteJson(const SpriteInstance &s) {
    SpriteWire w;
    static_cast<SpriteInstance &>(w) = s;
    w.clipName = s.clip;
    return w;
}
inline SpriteInstance sprite(const J &j, Packet &p) {
    auto w = j.get<SpriteWire>();
    SpriteInstance s = w;
    s.clip = p.intern(w.clipName);
    return s;
}
inline J meshJson(const MeshInstance &m) {
    MeshWire w;
    static_cast<MeshInstance &>(w) = m;
    if (m.skin)
        w.pose = *m.skin;
    J j=w;if(!m.visible)j["visible"]=false;return j;
}
inline MeshInstance mesh(const J &j) {
    auto w = j.get<MeshWire>();
    MeshInstance m = w;
    if(j.contains("visible"))m.visible=j.at("visible").get<bool>();
    if (w.pose)
        m.skin = std::make_shared<const std::vector<Matrix>>(*w.pose);
    return m;
}
inline J atlasJson(const std::shared_ptr<const SpriteAtlas> &a) {
    if (!a)
        return nullptr;
    return J{{"width", a->width},
             {"height", a->height},
             {"frames", a->frames},
             {"actors", a->actors},
             {"font", a->font}};
}
inline std::shared_ptr<const SpriteAtlas> atlas(const J &j) {
    if (j.is_null())
        return {};
    auto a = std::make_shared<SpriteAtlas>();
    a->width = j.at("width");
    a->height = j.at("height");
    a->frames = j.at("frames").get<std::vector<FrameRect>>();
    a->actors = j.at("actors").get<decltype(a->actors)>();
    a->font = j.at("font").get<std::optional<BitmapFont>>();
    return a;
}
inline J uiJson(const std::shared_ptr<const UIPresentation> &u) {
    if (!u)
        return nullptr;
    J textures = J::object(), fonts = J::array();
    if (u->resources) {
        for (const auto &[id, t] : u->resources->textures)
            textures[id] = {{"texture", t.texture},
                            {"width", t.width},
                            {"height", t.height},
                            {"atlas", atlasJson(t.atlas)}};
        for (const auto &f : u->resources->fonts)
            fonts.push_back({{"id", f.id}, {"texture", f.texture}, {"atlas", atlasJson(f.atlas)}});
    }
    return J{{"sourceFrame", u->sourceFrame},
             {"profile", u->profile ? J::parse(serializeUIProfile(*u->profile)) : J()},
             {"state", u->state ? J(*u->state) : J()},
             {"textures", textures},
             {"fonts", fonts}};
}
inline std::shared_ptr<const UIPresentation> ui(const J &j) {
    if (j.is_null())
        return {};
    auto u = std::make_shared<UIPresentation>();
    u->sourceFrame = j.at("sourceFrame");
    if (!j.at("profile").is_null())
        u->profile = std::make_shared<const UIProfile>(parseUIProfile(j.at("profile").dump()));
    if (!j.at("state").is_null())
        u->state = std::make_shared<const UIFrameState>(j.at("state").get<UIFrameState>());
    auto resources = std::make_shared<UIResources>();
    for (const auto &[id, t] : j.at("textures").items())
        resources->textures[id] = {t.at("texture").get<TextureId>(), t.at("width").get<unsigned>(),
                                   t.at("height").get<unsigned>(), atlas(t.at("atlas"))};
    for (const auto &f : j.at("fonts"))
        resources->fonts.push_back(
            {f.at("id").get<std::string>(), atlas(f.at("atlas")), f.at("texture").get<TextureId>()});
    u->resources = resources;
    return u;
}
inline J sceneJson(const RenderScene &s) {
    J meshes = J::array(), sprites = J::array(), backgrounds = J::array();
    for (const auto &m : s.meshes)
        meshes.push_back(meshJson(m));
    for (const auto &v : s.sprites)
        sprites.push_back(spriteJson(v));
    for (const auto &v : s.backgrounds)
        backgrounds.push_back(spriteJson(v));
    J result{{"camera", s.camera},
             {"clearColor", s.clearColor},
             {"meshes", meshes},
             {"sprites", sprites},
             {"backgrounds", backgrounds},
             {"pixels", s.pixels},
             {"sourceView", s.sourceView},
             {"graphics", s.graphics},
             {"lights", s.lights},
             {"environment", s.environment},
             {"preserveMeshOrder", s.preserveMeshOrder},
             {"seconds", s.presentationSeconds},
             {"ui", uiJson(s.ui)},
             {"originalFrame", s.originalFrame},
             {"preserveWorldAspect", s.preserveWorldAspect},
             {"cinematic", s.cinematic},
             {"atmosphere", s.atmosphere},
             {"fixedPresentationSettings", s.fixedPresentationSettings}};
    // Preserve canonical v1 documents byte-for-byte when the new optional setting is absent.
    if(s.display!=DisplaySettings{})result["display"]=s.display;
    return result;
}
inline RenderScene scene(const J &j, Packet &p) {
    RenderScene s;
    s.camera = j.at("camera").get<CameraState>();
    s.clearColor = j.at("clearColor").get<Vec3>();
    for (const auto &m : j.at("meshes"))
        s.meshes.push_back(mesh(m));
    for (const auto &v : j.at("sprites"))
        s.sprites.push_back(sprite(v, p));
    for (const auto &v : j.at("backgrounds"))
        s.backgrounds.push_back(sprite(v, p));
    s.pixels = j.at("pixels").get<PixelSettings>();
    s.sourceView = j.at("sourceView").get<std::optional<SourceView>>();
    s.graphics = j.at("graphics").get<GraphicsSettings>();
    if(j.contains("display"))s.display=j.at("display").get<DisplaySettings>();
    s.lights = j.at("lights").get<std::vector<Light>>();
    s.environment = j.at("environment");
    s.preserveMeshOrder = j.at("preserveMeshOrder");
    s.presentationSeconds = j.at("seconds");
    s.ui = ui(j.at("ui"));
    s.originalFrame = j.at("originalFrame").get<std::optional<SourceView>>();
    s.preserveWorldAspect = j.at("preserveWorldAspect");
    s.cinematic = j.at("cinematic").get<std::optional<VideoPresentation>>();
    s.atmosphere = j.at("atmosphere").get<EnvironmentRenderState>();
    s.fixedPresentationSettings = j.at("fixedPresentationSettings");
    return s;
}
void check(bool, std::string_view);
void limits(const Limits &);
void validateTree(const J &, std::size_t &nodes, unsigned depth = 0);
// Remap every texture-bearing node, including fonts/UI/cinematic surfaces.
void remap(RenderScene &, const std::function<TextureId(TextureId)> &, const std::function<MeshId(MeshId)> &);
} // namespace detail
} // namespace mrr::scene_capture
