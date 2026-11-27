// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace mrr {
using Json = nlohmann::json;
GraphicsSettings graphicsPreset(Quality quality) {
    GraphicsSettings out;
    out.enabled = true;
    out.quality = quality;
    const auto level = static_cast<unsigned>(quality);
    if (level > 3) {
        throw std::invalid_argument("Invalid graphics quality");
    }
    out.pbr = level > 0;
    out.bloom = out.fog = level > 0;
    out.ssr = level > 1;
    out.shadowResolution = std::array{256U, 512U, 1024U, 2048U}[level];
    out.shadowCascades = level > 0 ? 2 : 1;
    out.maxLights = std::array{2U, 4U, 8U, 8U}[level];
    out.particleBudget = std::array{64U, 256U, 512U, 1024U}[level];
    out.bloomIterations = level > 1 ? 3 : 1;
    return out;
}
bool visibleBounds(const Matrix &clip, const Bounds &bounds) {
    std::array<unsigned, 6> outside{};
    for (unsigned corner = 0; corner < 8; ++corner) {
        const Vec3 p{corner & 1 ? bounds.max.x : bounds.min.x, corner & 2 ? bounds.max.y : bounds.min.y,
                     corner & 4 ? bounds.max.z : bounds.min.z};
        const float x = clip[0] * p.x + clip[4] * p.y + clip[8] * p.z + clip[12];
        const float y = clip[1] * p.x + clip[5] * p.y + clip[9] * p.z + clip[13];
        const float z = clip[2] * p.x + clip[6] * p.y + clip[10] * p.z + clip[14];
        const float w = clip[3] * p.x + clip[7] * p.y + clip[11] * p.z + clip[15];
        outside[0] += x < -w;
        outside[1] += x > w;
        outside[2] += y < -w;
        outside[3] += y > w;
        outside[4] += z < 0;
        outside[5] += z > w;
    }
    return std::ranges::none_of(outside, [](unsigned count) { return count == 8; });
}
void validateGraphics(const GraphicsSettings &s) {
    const auto range = [](float value, float lo, float hi) {
        return std::isfinite(value) && value >= lo && value <= hi;
    };
    if (static_cast<unsigned>(s.quality) > 3 || static_cast<unsigned>(s.toneMap) > 2 ||
        static_cast<unsigned>(s.debug) > 8 || s.shadowResolution < 128 || s.shadowResolution > 2048 ||
        (s.shadowResolution & (s.shadowResolution - 1)) || s.shadowCascades < 1 || s.shadowCascades > 2 ||
        s.bloomIterations < 1 || s.bloomIterations > 4 || s.maxLights < 1 || s.maxLights > 8 ||
        s.particleBudget > 4096 || !range(s.exposure, .01F, 20) || !range(s.contrast, 0, 3) ||
        !range(s.saturation, 0, 3) || !range(s.bloomThreshold, 0, 20) || !range(s.bloomIntensity, 0, 3) ||
        !range(s.bloomRadius, .5F, 8) || !range(s.shadowBias, 0, .1F) || !range(s.normalBias, 0, .5F) ||
        !range(s.shadowDistance, 2, 200) || !range(s.fogDensity, 0, 1) || !range(s.fogStart, 0, 200) ||
        !range(s.reflectionIntensity, 0, 3)) {
        throw std::invalid_argument("Graphics settings outside supported ranges");
    }
    for (const auto v : {s.tint, s.fogColor, s.ambient}) {
        if (!range(v.x, 0, 8) || !range(v.y, 0, 8) || !range(v.z, 0, 8)) {
            throw std::invalid_argument("Invalid graphics color");
        }
    }
    for(const auto v:{s.gradeLift,s.gradeGamma,s.gradeGain})
        if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z))throw std::invalid_argument("Nonfinite grade");
    for(float n:{s.gradeLift.x,s.gradeLift.y,s.gradeLift.z})if(n< -1||n>1)throw std::invalid_argument("Grade lift range");
    for(float n:{s.gradeGamma.x,s.gradeGamma.y,s.gradeGamma.z})if(n<.1F||n>4)throw std::invalid_argument("Grade gamma range");
    for(float n:{s.gradeGain.x,s.gradeGain.y,s.gradeGain.z})if(n<0||n>4)throw std::invalid_argument("Grade gain range");
    if(s.gradePalette.size()>256)throw std::invalid_argument("Grade palette limit");
    for(auto c:s.gradePalette)for(float n:{c.x,c.y,c.z})if(!range(n,0,1))throw std::invalid_argument("Grade palette color");
}
void validateColorGrade(const ColorGrade &g){
    GraphicsSettings s;s.exposure=g.exposure;s.contrast=g.contrast;s.saturation=g.saturation;
    s.tint=g.tint;s.gradeLift=g.lift;s.gradeGamma=g.gamma;s.gradeGain=g.gain;s.toneMap=g.toneMap;validateGraphics(s);
    if(!std::isfinite(g.temperature)||g.temperature< -1||g.temperature>1)throw std::invalid_argument("Grade temperature range");
}
void validateLight(const Light &light) {
    const auto finite = [](Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); };
    if (static_cast<unsigned>(light.type) > 2 || !finite(light.position) || !finite(light.direction) ||
        !finite(light.color) || light.color.x < 0 || light.color.y < 0 || light.color.z < 0 ||
        !std::isfinite(light.intensity) || light.intensity < 0 || light.intensity > 10000 ||
        !std::isfinite(light.range) || light.range <= .1F || light.range > 1000 ||
        !std::isfinite(light.innerCone) || !std::isfinite(light.outerCone) || light.innerCone < 0 ||
        light.outerCone <= light.innerCone || light.outerCone > 1.5F ||
        dot(light.direction, light.direction) < .0001F) {
        throw std::invalid_argument("Invalid light");
    }
}
GraphicsSettings constrainGraphics(GraphicsSettings s, const GraphicsCapabilities &caps) {
    validateGraphics(s);
    s.enabled &= caps.hdr && caps.sampledDepth;
    s.requestRayTracing &= caps.rayTracingEnabled;
    while (s.shadowResolution * 3 > caps.maxImageDimension && s.shadowResolution > 128) {
        s.shadowResolution /= 2;
    }
    s.shadows &= caps.sampledDepth && caps.maxImageDimension >= s.shadowResolution * 3;
    return s;
}
void saveGraphics(const std::filesystem::path &path, const GraphicsSettings &s) {
    validateGraphics(s);
    Json json{{"version", 1}, {"quality", static_cast<unsigned>(s.quality)}, {"enabled", s.enabled}};
#define SAVE(key) json[#key] = s.key
    SAVE(pbr);
    SAVE(shadows);
    SAVE(bloom);
    SAVE(fog);
    SAVE(reflections);
    SAVE(ssr);
    SAVE(requestRayTracing);
    SAVE(shadowResolution);
    SAVE(shadowCascades);
    SAVE(bloomIterations);
    SAVE(maxLights);
    SAVE(particleBudget);
    SAVE(exposure);
    SAVE(contrast);
    SAVE(saturation);
    SAVE(bloomThreshold);
    SAVE(bloomIntensity);
    SAVE(bloomRadius);
    SAVE(shadowBias);
    SAVE(normalBias);
    SAVE(shadowDistance);
    SAVE(fogDensity);
    SAVE(fogStart);
    SAVE(reflectionIntensity);
#undef SAVE
    json["toneMap"] = static_cast<unsigned>(s.toneMap);
    json["gradePalette"]=Json::array();for(auto color:s.gradePalette)json["gradePalette"].push_back({color.x,color.y,color.z});
    json["debug"] = static_cast<unsigned>(s.debug);
    for (const auto &[name, value] :
         {std::pair{"tint", s.tint}, {"ambient", s.ambient}, {"fogColor", s.fogColor},
          {"gradeLift",s.gradeLift},{"gradeGamma",s.gradeGamma},{"gradeGain",s.gradeGain}}) {
        json[name] = {value.x, value.y, value.z};
    }
    // Publish in one replace operation. The temporary lives beside the destination.
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file << json.dump(2) << '\n';
    file.close();
    if (!file) {
        throw std::runtime_error("Cannot write graphics settings");
    }
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        throw std::runtime_error("Cannot publish graphics settings");
    }
#else
    std::filesystem::rename(temporary, path);
#endif
}
GraphicsSettings loadGraphics(const std::filesystem::path &path) {
    if (std::filesystem::file_size(path) > 16384) {
        throw std::invalid_argument("Graphics settings file is too large");
    }
    std::ifstream file(path, std::ios::binary);
    const auto json = Json::parse(file);
    return parseGraphics(json.dump());
}
GraphicsSettings parseGraphics(std::string_view source) {
    const auto json = Json::parse(source);
    if (json.at("version") != 1) {
        throw std::invalid_argument("Unsupported graphics settings version");
    }
    auto s = graphicsPreset(static_cast<Quality>(json.value("quality", 2U)));
#define LOAD(key) s.key = json.value(#key, s.key)
    LOAD(enabled);
    LOAD(pbr);
    LOAD(shadows);
    LOAD(bloom);
    LOAD(fog);
    LOAD(reflections);
    LOAD(ssr);
    LOAD(requestRayTracing);
    LOAD(shadowResolution);
    LOAD(shadowCascades);
    LOAD(bloomIterations);
    LOAD(maxLights);
    LOAD(particleBudget);
    LOAD(exposure);
    LOAD(contrast);
    LOAD(saturation);
    LOAD(bloomThreshold);
    LOAD(bloomIntensity);
    LOAD(bloomRadius);
    LOAD(shadowBias);
    LOAD(normalBias);
    LOAD(shadowDistance);
    LOAD(fogDensity);
    LOAD(fogStart);
    LOAD(reflectionIntensity);
#undef LOAD
    s.toneMap = static_cast<ToneMap>(json.value("toneMap", 2U));
    s.debug = static_cast<DebugView>(json.value("debug",0U));
    if(json.contains("gradePalette")){const auto &palette=json.at("gradePalette");if(!palette.is_array()||palette.size()>256)throw std::invalid_argument("Grade palette limit");for(const auto &c:palette){if(!c.is_array()||c.size()!=3)throw std::invalid_argument("Grade palette color");s.gradePalette.push_back({c[0].get<float>(),c[1].get<float>(),c[2].get<float>()});}}
    for (const auto &[name, value] :
         {std::pair{"tint", &s.tint}, {"ambient", &s.ambient}, {"fogColor", &s.fogColor},
          {"gradeLift",&s.gradeLift},{"gradeGamma",&s.gradeGamma},{"gradeGain",&s.gradeGain}}) {
        if (json.contains(name)) {
            const auto &v = json.at(name);
            if (!v.is_array() || v.size() != 3) {
                throw std::invalid_argument("Invalid graphics color array");
            }
            *value = {v.at(0).get<float>(), v.at(1).get<float>(), v.at(2).get<float>()};
        }
    }
    validateGraphics(s);
    return s;
}
} // namespace mrr
