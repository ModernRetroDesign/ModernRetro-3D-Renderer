// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <atomic>
#include <stop_token>

namespace mrr::art {
using Color = std::array<std::uint8_t, 3>;
enum class Resample { nearest, bilinear, bicubic, area, scale2x };
enum class Dither { none, ordered, diffusion };
enum class Channels { srgb, linear, normal };
enum class Edge { clamp, wrap };
struct Limits {
    unsigned maximumDimension = 4096;
    std::size_t memoryBytes = 128 * 1024 * 1024;
};
struct TextureOptions {
    unsigned width{}, height{}, scale = 1;
    Resample resample = Resample::nearest;
    Channels channels = Channels::srgb;
    Dither dither = Dither::none;
    Edge edge = Edge::clamp;
    float sharpen{}, denoise{}, exposure{}, contrast = 1, saturation = 1;
    unsigned alphaThreshold{}, paletteLimit{};
    bool premultiplied{}, outline{}, mipmaps{};
    Color outlineColor{16, 16, 24};
    std::vector<Color> palette;
};
struct ColorFrequency {
    Color color;
    std::uint64_t count{};
};
std::vector<ColorFrequency> colors(const RgbaImage &);
std::vector<Color> dominantPalette(const RgbaImage &, unsigned maximum);
std::vector<Color> palettePreset(std::string_view);
std::string paletteJson(std::span<const Color>);
std::vector<Color> parsePalette(std::string_view);
void validateImage(const RgbaImage &, Limits = {});
void validate(const TextureOptions &);
RgbaImage enhance(const RgbaImage &, const TextureOptions &, Limits = {}, std::stop_token = {});
// Atlas frames are processed independently. Coordinates scale; logical sizes, pivots,
// directional indices and timing do not. Arbitrary atlas layout changes are rejected.
struct EnhancedAtlas {
    RgbaImage image;
    SpriteAtlas atlas;
};
EnhancedAtlas enhanceAtlas(const RgbaImage &, const SpriteAtlas &, const TextureOptions &, Limits = {},
                           std::stop_token = {});
std::string scaledAtlasJson(std::string_view, unsigned scale, std::string_view texture);
std::string textureOptionsJson(const TextureOptions &);
TextureOptions parseTextureOptions(std::string_view);

struct MapOptions {
    float normalStrength = 1, heightAmplitude = 1, heightBias{}, heightBlur{};
    float roughness = .75F, metallic{}, aoStrength = .5F, emissiveIntensity = 1;
    float emissivePulse{};
    bool invertHeight{}, flipNormalY{}, estimateHeight = true, estimateAo = true;
    Edge edge = Edge::clamp;
    Color emissiveColor{255, 255, 255};
};
struct MapSources {
    const RgbaImage *height{}, *roughness{}, *metallic{}, *ao{}, *emissive{};
};
struct MaterialMaps {
    RgbaImage normal, orm, height, emissive;
    std::string heightMethod, normalMethod, aoMethod, roughnessMethod, metallicMethod, emissiveMethod;
    bool reviewRequired = true;
    double milliseconds{};
};
MaterialMaps generateMaps(const RgbaImage &, const MapOptions &, MapSources = {}, Limits = {},
                          std::stop_token = {});
void validateMaps(const MaterialMaps &);
std::string mapOptionsJson(const MapOptions &);
MapOptions parseMapOptions(std::string_view);
MapOptions materialPreset(std::string_view);

// Noncryptographic FNV-1a64 content identity, including dimensions. Never a rights proof.
std::string imageHash(const RgbaImage &);
std::string bytesHash(std::string_view);
RgbaImage readRgba(const std::filesystem::path &, unsigned width, unsigned height, Limits = {});
void writeRgba(const std::filesystem::path &, const RgbaImage &);
void writeTga(const std::filesystem::path &, const RgbaImage &);
RgbaImage compare(const RgbaImage &, const RgbaImage &, bool difference, float split = .5F);
} // namespace mrr::art
