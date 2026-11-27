// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtTexture.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace mrr::art {
namespace {
void demand(bool ok, std::string_view why) {
    if (!ok)
        throw std::runtime_error("Material candidate: " + std::string(why));
}
std::uint8_t byte(float f) { return std::uint8_t(std::clamp(std::round(f * 255), 0.F, 255.F)); }
void range(float f, float a, float b) { demand(std::isfinite(f) && f >= a && f <= b, "parameter range"); }
void validateOptions(const MapOptions &o) {
    range(o.normalStrength, 0, 16);
    range(o.heightAmplitude, 0, 4);
    range(o.heightBias, -1, 1);
    range(o.heightBlur, 0, 1);
    range(o.roughness, 0, 1);
    range(o.metallic, 0, 1);
    range(o.aoStrength, 0, 1);
    range(o.emissiveIntensity, 0, 8);
    range(o.emissivePulse, 0, 20);
    demand(unsigned(o.edge) <= 1, "edge policy");
}
} // namespace
MaterialMaps generateMaps(const RgbaImage &im, const MapOptions &o, MapSources inputs, Limits limits,
                          std::stop_token stop) {
    validateImage(im, limits);
    validateOptions(o);
    const auto start = std::chrono::steady_clock::now();
    demand(std::uint64_t(im.rgba.size()) * 8 <= limits.memoryBytes, "working-set memory budget");
    for (const auto *map : {inputs.height, inputs.roughness, inputs.metallic, inputs.ao, inputs.emissive})
        if (map) {
            validateImage(*map, limits);
            demand(map->width == im.width && map->height == im.height, "source-map dimensions must match");
        }
    demand(inputs.height || o.estimateHeight,
           "height source unavailable; explicitly permit a luminance estimate");
    MaterialMaps out;
    out.normal = out.orm = out.height = out.emissive = im;
    out.heightMethod = inputs.height ? "authored-linear-height" : "heuristic-linear-luminance-height";
    out.normalMethod =
        inputs.height ? "height-derived-tangent-space" : "heuristic-image-derived-tangent-space";
    out.aoMethod = inputs.ao      ? "authored-linear-AO"
                   : o.estimateAo ? "local-height-concavity-estimate"
                                  : "constant-unoccluded";
    out.roughnessMethod = inputs.roughness ? "authored-linear-mask" : "authored-constant";
    out.metallicMethod = inputs.metallic ? "authored-linear-mask" : "authored-constant";
    out.emissiveMethod = inputs.emissive ? "authored-mask-and-sRGB-color" : "no-emission";
    std::vector<float> height(std::size_t(im.width) * im.height);
    const auto linear = [](float v) {
        return v <= .04045F ? v / 12.92F : std::pow((v + .055F) / 1.055F, 2.4F);
    };
    for (std::size_t i = 0; i < height.size(); ++i) {
        float h = inputs.height ? inputs.height->rgba[4 * i] / 255.F
                                : linear(im.rgba[4 * i] / 255.F) * .2126F +
                                      linear(im.rgba[4 * i + 1] / 255.F) * .7152F +
                                      linear(im.rgba[4 * i + 2] / 255.F) * .0722F;
        if (o.invertHeight)
            h = 1 - h;
        height[i] = std::clamp(h * o.heightAmplitude + o.heightBias, 0.F, 1.F);
    }
    const auto index = [&](int x, int y) {
        auto coord = [&](int n, unsigned size) {
            return o.edge == Edge::wrap ? (n % int(size) + int(size)) % int(size)
                                        : std::clamp(n, 0, int(size) - 1);
        };
        return std::size_t(coord(y, im.height)) * im.width + coord(x, im.width);
    };
    if (o.heightBlur) {
        const auto original = height;
        for (unsigned y = 0; y < im.height; ++y)
            for (unsigned x = 0; x < im.width; ++x) {
                float mean{};
                for (int yy = -1; yy <= 1; ++yy)
                    for (int xx = -1; xx <= 1; ++xx)
                        mean += original[index(int(x) + xx, int(y) + yy)] / 9;
                const auto i = index(x, y);
                height[i] = original[i] + (mean - original[i]) * o.heightBlur;
            }
    }
    for (unsigned y = 0; y < im.height; ++y) {
        demand(!stop.stop_requested(), "cancelled");
        for (unsigned x = 0; x < im.width; ++x) {
            const auto i = index(x, y), at = i * 4;
            const float dx =
                (height[index(int(x) + 1, y)] - height[index(int(x) - 1, y)]) * .5F * o.normalStrength;
            const float dy = (height[index(x, int(y) + 1)] - height[index(x, int(y) - 1)]) * .5F *
                             o.normalStrength * (o.flipNormalY ? -1.F : 1.F);
            const float len = std::sqrt(dx * dx + dy * dy + 1);
            out.normal.rgba[at] = byte(-dx / len * .5F + .5F);
            out.normal.rgba[at + 1] = byte(-dy / len * .5F + .5F);
            out.normal.rgba[at + 2] = byte(1 / len * .5F + .5F);
            out.normal.rgba[at + 3] = 255;
            float above{};
            for (int yy = -1; yy <= 1; ++yy)
                for (int xx = -1; xx <= 1; ++xx)
                    above += std::max(0.F, height[index(int(x) + xx, int(y) + yy)] - height[i]) / 8;
            out.orm.rgba[at] =
                inputs.ao ? inputs.ao->rgba[at]
                          : byte(o.estimateAo ? 1 - std::clamp(above * o.aoStrength * 4, 0.F, 1.F) : 1);
            out.orm.rgba[at + 1] = inputs.roughness ? inputs.roughness->rgba[at] : byte(o.roughness);
            out.orm.rgba[at + 2] = inputs.metallic ? inputs.metallic->rgba[at] : byte(o.metallic);
            out.orm.rgba[at + 3] = 255;
            for (unsigned c = 0; c < 3; ++c) {
                out.height.rgba[at + c] = byte(height[i]);
                out.emissive.rgba[at + c] =
                    inputs.emissive ? byte(o.emissiveColor[c] / 255.F * inputs.emissive->rgba[at] / 255.F)
                                    : 0;
            }
            // Intensity is a material scalar, never clipped into an 8-bit color map.
            out.height.rgba[at + 3] = 255;
            out.emissive.rgba[at + 3] = im.rgba[at + 3];
        }
    }
    out.normal.mipmaps = out.orm.mipmaps = out.height.mipmaps = out.emissive.mipmaps = false;
    out.milliseconds =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    validateMaps(out);
    return out;
}
void validateMaps(const MaterialMaps &m) {
    for (const auto *im : {&m.normal, &m.orm, &m.height, &m.emissive}) {
        validateImage(*im);
        demand(im->width == m.normal.width && im->height == m.normal.height, "map dimensions");
    }
    for (std::size_t i = 0; i < m.normal.rgba.size(); i += 4) {
        float len{};
        for (unsigned c = 0; c < 3; ++c) {
            const float n = m.normal.rgba[i + c] / 127.5F - 1;
            len += n * n;
        }
        demand(len > .96F && len < 1.04F, "normal vector length");
    }
    demand(!m.heightMethod.empty() && !m.aoMethod.empty() && !m.metallicMethod.empty(),
           "candidate provenance missing");
}
MapOptions materialPreset(std::string_view name) {
    MapOptions o;
    if (name == "stone")
        o.roughness = .85F;
    else if (name == "wood")
        o.roughness = .7F;
    else if (name == "metal") {
        o.roughness = .3F;
        o.metallic = 1;
    } else if (name == "fabric")
        o.roughness = .95F;
    else if (name == "ceramic")
        o.roughness = .25F;
    else if (name == "glass")
        o.roughness = .08F;
    else if (name == "plastic")
        o.roughness = .4F;
    else if (name == "painted")
        o.roughness = .55F;
    else if (name == "wet")
        o.roughness = .15F;
    else
        throw std::runtime_error("Unknown authored material preset");
    return o;
}
} // namespace mrr::art
