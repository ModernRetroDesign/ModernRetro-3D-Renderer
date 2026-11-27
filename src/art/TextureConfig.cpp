// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtTexture.hpp>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <stdexcept>

namespace mrr::art {
namespace {
using Json = nlohmann::json;
void demand(bool ok, std::string_view msg) {
    if (!ok)
        throw std::runtime_error("Art configuration: " + std::string(msg));
}
Json parse(std::string_view text) {
    demand(text.size() <= 65536, "document size");
    std::vector<std::set<std::string>> keys;
    unsigned nodes{};
    auto j = Json::parse(text, [&](int depth, Json::parse_event_t e, Json &v) {
        demand(depth < 24 && ++nodes < 16000, "JSON depth/node budget");
        if (e == Json::parse_event_t::object_start)
            keys.emplace_back();
        if (e == Json::parse_event_t::key)
            demand(keys.back().insert(v.get<std::string>()).second, "duplicate key");
        if (e == Json::parse_event_t::object_end)
            keys.pop_back();
        return true;
    });
    demand(j.is_object(), "expected object");
    return j;
}
void check(const Json &j, std::initializer_list<std::string_view> names) {
    for (const auto &[k, v] : j.items()) {
        (void)v;
        demand(std::find(names.begin(), names.end(), k) != names.end(), "unknown field " + k);
    }
}
unsigned integer(const Json &j, const char *key, unsigned fallback, unsigned maximum) {
    if (!j.contains(key))
        return fallback;
    const auto &v = j.at(key);
    demand(v.is_number_integer() && v.get<std::int64_t>() >= 0 && v.get<std::uint64_t>() <= maximum,
           "integer range");
    return v.get<unsigned>();
}
} // namespace
std::string textureOptionsJson(const TextureOptions &o) {
    validate(o);
    return Json{{"width", o.width},
                {"height", o.height},
                {"scale", o.scale},
                {"resample", unsigned(o.resample)},
                {"channels", unsigned(o.channels)},
                {"dither", unsigned(o.dither)},
                {"edge", unsigned(o.edge)},
                {"sharpen", o.sharpen},
                {"denoise", o.denoise},
                {"exposure", o.exposure},
                {"contrast", o.contrast},
                {"saturation", o.saturation},
                {"alphaThreshold", o.alphaThreshold},
                {"paletteLimit", o.paletteLimit},
                {"premultiplied", o.premultiplied},
                {"outline", o.outline},
                {"outlineColor", o.outlineColor},
                {"mipmaps", o.mipmaps},
                {"palette", o.palette}}
        .dump();
}
TextureOptions parseTextureOptions(std::string_view text) {
    auto j = parse(text);
    check(j, {"width", "height", "scale", "resample", "channels", "dither", "edge", "sharpen", "denoise",
              "exposure", "contrast", "saturation", "alphaThreshold", "paletteLimit", "premultiplied",
              "outline", "outlineColor", "mipmaps", "palette"});
    TextureOptions o;
    o.width = integer(j, "width", 0, 4096);
    o.height = integer(j, "height", 0, 4096);
    o.scale = integer(j, "scale", 1, 8);
    o.resample = Resample(integer(j, "resample", 0, 4));
    o.channels = Channels(integer(j, "channels", 0, 2));
    o.dither = Dither(integer(j, "dither", 0, 2));
    o.edge = Edge(integer(j, "edge", 0, 1));
    o.alphaThreshold = integer(j, "alphaThreshold", 0, 255);
    o.paletteLimit = integer(j, "paletteLimit", 0, 256);
#define READ(field)                                                                                          \
    if (j.contains(#field))                                                                                  \
    o.field = j.at(#field).get<decltype(o.field)>()
    READ(sharpen);
    READ(denoise);
    READ(exposure);
    READ(contrast);
    READ(saturation);
    READ(premultiplied);
    READ(outline);
    READ(mipmaps);
#undef READ
    if (j.contains("palette") && !j.at("palette").empty())
        o.palette =
            parsePalette(Json{{"type", "mrr-palette"}, {"version", 1}, {"colors", j.at("palette")}}.dump());
    if (j.contains("outlineColor")) {
        const auto &v = j.at("outlineColor");
        demand(v.is_array() && v.size() == 3, "outline color");
        for (unsigned c = 0; c < 3; ++c) {
            demand(v[c].is_number_integer() && v[c].get<int>() >= 0 && v[c].get<int>() <= 255,
                   "outline channel");
            o.outlineColor[c] = v[c].get<std::uint8_t>();
        }
    }
    validate(o);
    return o;
}
std::string mapOptionsJson(const MapOptions &o) {
    return Json{{"normalStrength", o.normalStrength}, {"heightAmplitude", o.heightAmplitude},
                {"heightBias", o.heightBias},         {"heightBlur", o.heightBlur},
                {"roughness", o.roughness},           {"metallic", o.metallic},
                {"aoStrength", o.aoStrength},         {"emissiveIntensity", o.emissiveIntensity},
                {"emissivePulse", o.emissivePulse},   {"invertHeight", o.invertHeight},
                {"flipNormalY", o.flipNormalY},       {"estimateHeight", o.estimateHeight},
                {"estimateAo", o.estimateAo},         {"edge", unsigned(o.edge)},
                {"emissiveColor", o.emissiveColor}}
        .dump();
}
MapOptions parseMapOptions(std::string_view text) {
    auto j = parse(text);
    check(j, {"normalStrength", "heightAmplitude", "heightBias", "heightBlur", "roughness", "metallic",
              "aoStrength", "emissiveIntensity", "emissivePulse", "invertHeight", "flipNormalY",
              "estimateHeight", "estimateAo", "edge", "emissiveColor"});
    MapOptions o;
#define READ(field)                                                                                          \
    if (j.contains(#field))                                                                                  \
    o.field = j.at(#field).get<decltype(o.field)>()
    READ(normalStrength);
    READ(heightAmplitude);
    READ(heightBias);
    READ(heightBlur);
    READ(roughness);
    READ(metallic);
    READ(aoStrength);
    READ(emissiveIntensity);
    READ(emissivePulse);
    READ(invertHeight);
    READ(flipNormalY);
    READ(estimateHeight);
    READ(estimateAo);
#undef READ
    o.edge = Edge(integer(j, "edge", 0, 1));
    if (j.contains("emissiveColor")) {
        const auto &v = j.at("emissiveColor");
        demand(v.is_array() && v.size() == 3, "emissive color");
        for (unsigned c = 0; c < 3; ++c) {
            demand(v[c].is_number_integer() && v[c].get<int>() >= 0 && v[c].get<int>() <= 255,
                   "emissive channel");
            o.emissiveColor[c] = v[c].get<std::uint8_t>();
        }
    }
    // Validate all scalar settings through the same candidate validation path.
    RgbaImage one{1, 1, {128, 128, 128, 255}};
    auto valid = o;
    valid.estimateHeight = true;
    generateMaps(one, valid);
    return o;
}
std::string scaledAtlasJson(std::string_view source, unsigned scale, std::string_view texture) {
    demand(scale >= 1 && scale <= 8 && source.size() <= 256 * 1024, "atlas scaling limits");
    std::istringstream input{std::string(source)};
    const auto atlas = readSpriteAtlas(input);
    auto j = Json::parse(source);
    j["width"] = atlas.width * scale;
    j["height"] = atlas.height * scale;
    j["texture"] = texture;
    if (j.contains("grid"))
        for (const auto *key : {"frameWidth", "frameHeight"})
            j["grid"][key] = j["grid"].at(key).get<unsigned>() * scale;
    if (j.contains("frames"))
        for (auto &f : j["frames"])
            for (const auto *key : {"x", "y", "width", "height"})
                f[key] = f.at(key).get<unsigned>() * scale;
    auto sizing = [&](Json &s) {
        if (s.contains("pixelPivot"))
            for (auto &n : s["pixelPivot"])
                n = n.get<float>() * scale;
    };
    for (auto &[name, actor] : j["actors"].items()) {
        (void)name;
        if (actor.contains("sizing"))
            sizing(actor["sizing"]);
        if (actor.contains("frameSizing"))
            for (auto &f : actor["frameSizing"])
                sizing(f["sizing"]);
    }
    auto text = j.dump(2);
    std::istringstream verify(text);
    static_cast<void>(readSpriteAtlas(verify));
    return text;
}
} // namespace mrr::art
