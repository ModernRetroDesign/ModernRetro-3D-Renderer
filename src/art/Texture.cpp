// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtTexture.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <stdexcept>

namespace mrr::art {
namespace {
void demand(bool ok, std::string_view reason) {
    if (!ok)
        throw std::runtime_error("Art texture: " + std::string(reason));
}
void cancelled(std::stop_token stop) { demand(!stop.stop_requested(), "cancelled"); }
double decode(double v) { return v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4); }
double encode(double v) { return v <= .0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - .055; }
std::uint8_t byte(double v) { return std::uint8_t(std::clamp(std::round(v * 255), 0., 255.)); }
int edge(int v, unsigned n, Edge policy) {
    return policy == Edge::wrap ? (v % int(n) + int(n)) % int(n) : std::clamp(v, 0, int(n) - 1);
}
using Pixel = std::array<std::uint8_t, 4>;
Pixel pixel(const RgbaImage &im, int x, int y, Edge e) {
    const auto at = (std::size_t(edge(y, im.height, e)) * im.width + edge(x, im.width, e)) * 4;
    return {im.rgba[at], im.rgba[at + 1], im.rgba[at + 2], im.rgba[at + 3]};
}
void put(RgbaImage &im, unsigned x, unsigned y, Pixel p) {
    std::copy(p.begin(), p.end(), im.rgba.begin() + (std::size_t(y) * im.width + x) * 4);
}
RgbaImage blank(unsigned w, unsigned h, Limits l, unsigned copies = 1) {
    demand(w && h && w <= l.maximumDimension && h <= l.maximumDimension &&
               std::uint64_t(w) * h * 4 * copies <= l.memoryBytes,
           "output extent or memory budget");
    return {w, h, std::vector<std::uint8_t>(std::size_t(w) * h * 4)};
}
double cubic(double x) {
    x = std::abs(x);
    return x < 1 ? 1.5 * x * x * x - 2.5 * x * x + 1 : x < 2 ? -.5 * x * x * x + 2.5 * x * x - 4 * x + 2 : 0;
}
RgbaImage resize(const RgbaImage &im, unsigned w, unsigned h, const TextureOptions &o, Limits l,
                 std::stop_token stop) {
    auto out = blank(w, h, l, 4);
    for (unsigned y = 0; y < h; ++y) {
        cancelled(stop);
        for (unsigned x = 0; x < w; ++x) {
            if (o.resample == Resample::nearest) {
                put(out, x, y,
                    pixel(im, int(std::uint64_t(x) * im.width / w), int(std::uint64_t(y) * im.height / h),
                          o.edge));
                continue;
            }
            const double sx = (x + .5) * im.width / w - .5, sy = (y + .5) * im.height / h - .5;
            const bool area = o.resample == Resample::area;
            const bool bicubic = o.resample == Resample::bicubic;
            const double left = double(x) * im.width / w, right = double(x + 1) * im.width / w;
            const double top = double(y) * im.height / h, bottom = double(y + 1) * im.height / h;
            const int x0 = area ? int(std::floor(left)) : int(std::floor(sx)) - int(bicubic);
            const int x1 = area ? int(std::ceil(right)) : int(std::floor(sx)) + 2 + int(bicubic);
            const int y0 = area ? int(std::floor(top)) : int(std::floor(sy)) - int(bicubic);
            const int y1 = area ? int(std::ceil(bottom)) : int(std::floor(sy)) + 2 + int(bicubic);
            double sum{}, alpha{};
            std::array<double, 3> rgb{};
            for (int yy = y0; yy < y1; ++yy)
                for (int xx = x0; xx < x1; ++xx) {
                    const double weight =
                        area ? (std::min(right, double(xx + 1)) - std::max(left, double(xx))) *
                                   (std::min(bottom, double(yy + 1)) - std::max(top, double(yy)))
                             : (bicubic ? cubic(sx - xx) * cubic(sy - yy)
                                        : std::max(0., 1 - std::abs(sx - xx)) *
                                              std::max(0., 1 - std::abs(sy - yy)));
                    const auto p = pixel(im, xx, yy, o.edge);
                    const double a = p[3] / 255.;
                    sum += weight;
                    alpha += a * weight;
                    for (unsigned c = 0; c < 3; ++c)
                        rgb[c] +=
                            (o.channels == Channels::srgb ? decode(p[c] / 255.) : p[c] / 255.) * a * weight;
                }
            Pixel p{};
            p[3] = byte(alpha / sum);
            for (unsigned c = 0; c < 3; ++c) {
                const double value = alpha > 1e-10 ? std::clamp(rgb[c] / alpha, 0., 1.) : 0;
                p[c] = byte(o.channels == Channels::srgb ? encode(value) : value);
            }
            if (o.channels == Channels::normal) {
                double len{};
                std::array<double, 3> v{};
                for (unsigned c = 0; c < 3; ++c) {
                    v[c] = p[c] / 127.5 - 1;
                    len += v[c] * v[c];
                }
                len = std::sqrt(len);
                for (unsigned c = 0; c < 3; ++c)
                    p[c] = byte((len > .001 ? v[c] / len : double(c == 2)) * .5 + .5);
            }
            put(out, x, y, p);
        }
    }
    return out;
}
// Independent scalar implementation of the published Scale2x neighborhood rule.
// No code from the GPL reference distribution is incorporated.
RgbaImage scale2(const RgbaImage &im, Edge e, Limits l, std::stop_token stop) {
    auto out = blank(im.width * 2, im.height * 2, l, 4);
    for (unsigned y = 0; y < im.height; ++y) {
        cancelled(stop);
        for (unsigned x = 0; x < im.width; ++x) {
            const auto center = pixel(im, x, y, e);
            const std::array sides{pixel(im, int(x) - 1, y, e), pixel(im, x, int(y) - 1, e),
                                   pixel(im, int(x) + 1, y, e), pixel(im, x, int(y) + 1, e)};
            for (unsigned corner = 0; corner < 4; ++corner) {
                const auto a = corner % 2 ? 2U : 0U, b = corner / 2 ? 3U : 1U;
                const auto chosen =
                    sides[a] == sides[b] && sides[0] != sides[2] && sides[1] != sides[3] ? sides[a] : center;
                put(out, 2 * x + corner % 2, 2 * y + corner / 2, chosen);
            }
        }
    }
    return out;
}
void quantize(RgbaImage &im, const TextureOptions &o, std::stop_token stop) {
    auto palette = o.palette;
    if (palette.empty() && o.paletteLimit)
        palette = dominantPalette(im, o.paletteLimit);
    if (palette.empty())
        return;
    std::vector<std::array<double, 3>> errors(im.width + 2), next(im.width + 2);
    constexpr int bayer[16]{0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (unsigned y = 0; y < im.height; ++y) {
        cancelled(stop);
        for (unsigned x = 0; x < im.width; ++x) {
            const auto at = (std::size_t(y) * im.width + x) * 4;
            if (!im.rgba[at + 3])
                continue;
            std::array<double, 3> value{};
            for (unsigned c = 0; c < 3; ++c)
                value[c] =
                    im.rgba[at + c] + (o.dither == Dither::ordered ? (bayer[(y % 4) * 4 + x % 4] - 7.5) * 2
                                       : o.dither == Dither::diffusion ? errors[x + 1][c]
                                                                       : 0);
            std::size_t best{};
            double distance = 1e30;
            for (std::size_t i = 0; i < palette.size(); ++i) {
                double d{};
                for (unsigned c = 0; c < 3; ++c)
                    d += std::pow(value[c] - palette[i][c], 2);
                if (d < distance) {
                    best = i;
                    distance = d;
                }
            }
            for (unsigned c = 0; c < 3; ++c) {
                im.rgba[at + c] = palette[best][c];
                if (o.dither == Dither::diffusion) {
                    const double d = std::clamp(value[c] - palette[best][c], -255., 255.);
                    errors[x + 2][c] += d * 7 / 16;
                    next[x][c] += d * 3 / 16;
                    next[x + 1][c] += d * 5 / 16;
                    next[x + 2][c] += d / 16;
                }
            }
        }
        errors.swap(next);
        std::fill(next.begin(), next.end(), std::array<double, 3>{});
    }
}
} // namespace
void validateImage(const RgbaImage &im, Limits l) {
    demand(l.maximumDimension && l.maximumDimension <= 4096 && im.width && im.height &&
               im.width <= l.maximumDimension && im.height <= l.maximumDimension &&
               std::uint64_t(im.width) * im.height * 4 <= l.memoryBytes &&
               im.rgba.size() == std::uint64_t(im.width) * im.height * 4,
           "invalid extent, bytes or memory budget");
}
void validate(const TextureOptions &o) {
    demand(o.scale >= 1 && o.scale <= 8 && o.width <= 4096 && o.height <= 4096 &&
               bool(o.width) == bool(o.height),
           "resize settings");
    demand(unsigned(o.resample) <= 4 && unsigned(o.channels) <= 2 && unsigned(o.edge) <= 1 &&
               unsigned(o.dither) <= 2,
           "unknown algorithm");
    demand(o.alphaThreshold <= 255 && o.paletteLimit <= 256 && o.palette.size() <= 256 &&
               (!o.paletteLimit || o.palette.size() <= o.paletteLimit),
           "palette/alpha limits");
    demand(!o.mipmaps || (o.paletteLimit == 0 && o.palette.empty() && o.channels != Channels::normal),
           "palette/normal mip generation requires a specialized chain; use level zero");
    const auto range = [](float n, float low, float high) {
        return std::isfinite(n) && n >= low && n <= high;
    };
    demand(range(o.sharpen, 0, 2) && range(o.denoise, 0, 1) && range(o.exposure, -8, 8) &&
               range(o.contrast, 0, 3) && range(o.saturation, 0, 3),
           "adjustment ranges");
    if (o.channels != Channels::srgb)
        demand(!o.outline && !o.paletteLimit && o.palette.empty() && o.dither == Dither::none &&
                   o.exposure == 0 && o.contrast == 1 && o.saturation == 1 && o.sharpen == 0 &&
                   o.denoise == 0 && !o.premultiplied,
               "color operations cannot process data maps");
}
std::vector<ColorFrequency> colors(const RgbaImage &im) {
    validateImage(im);
    std::map<Color, std::uint64_t> histogram;
    // Quantized histogram allocation is capped by the decoded image bound.
    for (std::size_t i = 0; i < im.rgba.size(); i += 4)
        if (im.rgba[i + 3]) {
            ++histogram[{im.rgba[i], im.rgba[i + 1], im.rgba[i + 2]}];
            demand(histogram.size() <= 262144,
                   "unique-color analysis exceeds 262144 colors; downsample first");
        }
    std::vector<ColorFrequency> out;
    for (const auto &[c, n] : histogram)
        out.push_back({c, n});
    std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) {
        return a.count != b.count ? a.count > b.count : a.color < b.color;
    });
    return out;
}
std::vector<Color> dominantPalette(const RgbaImage &im, unsigned maximum) {
    demand(maximum && maximum <= 256, "palette size");
    auto histogram = colors(im);
    std::vector<Color> out;
    for (std::size_t i = 0; i < std::min<std::size_t>(maximum, histogram.size()); ++i)
        out.push_back(histogram[i].color);
    return out;
}
std::vector<Color> palettePreset(std::string_view name) {
    if (name == "monochrome")
        return {{12, 24, 28}, {60, 88, 80}, {140, 170, 125}, {228, 235, 190}};
    if (name == "hd")
        return {};
    unsigned r = 4, g = 4, b = 4;
    if (name == "8bit-inspired") {
        r = 2;
        g = 4;
        b = 2;
    } else if (name == "16bit-inspired")
        b = 2;
    else if (name != "32bit-inspired")
        throw std::runtime_error("Unknown technical palette preset");
    std::vector<Color> colors;
    for (unsigned rr = 0; rr < r; ++rr)
        for (unsigned gg = 0; gg < g; ++gg)
            for (unsigned bb = 0; bb < b; ++bb)
                colors.push_back({std::uint8_t(rr * 255 / (r - 1)), std::uint8_t(gg * 255 / (g - 1)),
                                  std::uint8_t(bb * 255 / (b - 1))});
    return colors;
}
std::string paletteJson(std::span<const Color> palette) {
    demand(!palette.empty() && palette.size() <= 256, "palette size");
    return nlohmann::json{{"type", "mrr-palette"},
                          {"version", 1},
                          {"colors", std::vector<Color>(palette.begin(), palette.end())}}
        .dump(2);
}
std::vector<Color> parsePalette(std::string_view text) {
    demand(text.size() <= 16384, "palette document limit");
    std::vector<std::set<std::string>> seen;
    unsigned nodes{};
    auto j = nlohmann::json::parse(text, [&](int depth, nlohmann::json::parse_event_t e, nlohmann::json &v) {
        demand(depth < 8 && ++nodes < 4096, "palette depth/node budget");
        if (e == nlohmann::json::parse_event_t::object_start)
            seen.emplace_back();
        if (e == nlohmann::json::parse_event_t::key)
            demand(seen.back().insert(v.get<std::string>()).second, "duplicate palette key");
        if (e == nlohmann::json::parse_event_t::object_end)
            seen.pop_back();
        return true;
    });
    demand(j.is_object() && j.size() == 3 && j.at("type") == "mrr-palette" && j.at("version") == 1,
           "palette format");
    const auto &list = j.at("colors");
    demand(list.is_array() && !list.empty() && list.size() <= 256, "palette size");
    std::vector<Color> out;
    for (const auto &v : list) {
        demand(v.is_array() && v.size() == 3, "palette color");
        Color c{};
        for (unsigned i = 0; i < 3; ++i) {
            demand(v[i].is_number_integer() && v[i].get<int>() >= 0 && v[i].get<int>() <= 255,
                   "palette channel");
            c[i] = v[i].get<std::uint8_t>();
        }
        out.push_back(c);
    }
    demand(std::set<Color>(out.begin(), out.end()).size() == out.size(), "duplicate palette colors");
    return out;
}
RgbaImage enhance(const RgbaImage &input, const TextureOptions &o, Limits l, std::stop_token stop) {
    validateImage(input, l);
    validate(o);
    cancelled(stop);
    const auto w = o.width ? o.width : input.width * o.scale,
               h = o.height ? o.height : input.height * o.scale;
    demand(std::uint64_t(input.rgba.size()) * 4 + std::uint64_t(w) * h * 16 <= l.memoryBytes,
           "processing working-set budget");
    RgbaImage source = input;
    if (o.premultiplied)
        for (std::size_t i = 0; i < source.rgba.size(); i += 4)
            for (unsigned c = 0; c < 3; ++c)
                source.rgba[i + c] =
                    source.rgba[i + 3] ? byte(double(source.rgba[i + c]) / source.rgba[i + 3]) : 0;
    if (o.resample == Resample::scale2x) {
        demand(!o.width && (o.scale == 1 || o.scale == 2 || o.scale == 4 || o.scale == 8),
               "Scale2x requires 1/2/4/8 integer enlargement");
        for (unsigned n = 1; n < o.scale; n *= 2)
            source = scale2(source, o.edge, l, stop);
    } else
        source = resize(source, w, h, o, l, stop);
    if (o.sharpen || o.denoise || o.outline) {
        const auto original = source;
        for (unsigned y = 0; y < h; ++y) {
            cancelled(stop);
            for (unsigned x = 0; x < w; ++x) {
                auto p = pixel(original, x, y, o.edge);
                std::array<double, 3> average{};
                double weight{};
                bool neighbor{};
                for (int yy = -1; yy <= 1; ++yy)
                    for (int xx = -1; xx <= 1; ++xx) {
                        const auto q = pixel(original, int(x) + xx, int(y) + yy, o.edge);
                        neighbor |= q[3] > 0;
                        const double a = q[3] / 255.;
                        weight += a;
                        for (unsigned c = 0; c < 3; ++c)
                            average[c] += decode(q[c] / 255.) * a;
                    }
                if (o.outline && !p[3] && neighbor)
                    p = {o.outlineColor[0], o.outlineColor[1], o.outlineColor[2], 255};
                else if (p[3] && weight)
                    for (unsigned c = 0; c < 3; ++c) {
                        const auto v = decode(p[c] / 255.), mean = average[c] / weight;
                        p[c] = byte(
                            encode(std::clamp(v + (mean - v) * o.denoise + (v - mean) * o.sharpen, 0., 1.)));
                    }
                put(source, x, y, p);
            }
        }
    }
    for (unsigned y = 0; y < h; ++y) {
        cancelled(stop);
        for (unsigned x = 0; x < w; ++x) {
            const auto i = (std::size_t(y) * w + x) * 4;
            if (source.rgba[i + 3] < o.alphaThreshold)
                source.rgba[i + 3] = 0;
            if (o.channels == Channels::srgb && (o.exposure != 0 || o.contrast != 1 || o.saturation != 1)) {
                std::array<double, 3> v{};
                for (unsigned c = 0; c < 3; ++c)
                    v[c] = decode(source.rgba[i + c] / 255.) * std::exp2(o.exposure);
                const auto lum = v[0] * .2126 + v[1] * .7152 + v[2] * .0722;
                for (unsigned c = 0; c < 3; ++c)
                    source.rgba[i + c] = byte(encode(
                        std::clamp(((lum + (v[c] - lum) * o.saturation) - .18) * o.contrast + .18, 0., 1.)));
            }
        }
    }
    quantize(source, o, stop);
    source.mipmaps = o.mipmaps;
    return source;
}
EnhancedAtlas enhanceAtlas(const RgbaImage &im, const SpriteAtlas &atlas, const TextureOptions &o, Limits l,
                           std::stop_token stop) {
    validateImage(im, l);
    validate(o);
    demand(atlas.width == im.width && atlas.height == im.height && !o.width && !o.mipmaps,
           "atlas extent/layout/mipmap policy");
    demand(!atlas.font, "font atlases require authored font metadata; processing unavailable");
    EnhancedAtlas result{blank(im.width * o.scale, im.height * o.scale, l, 4), atlas};
    result.atlas.width *= o.scale;
    result.atlas.height *= o.scale;
    auto options = o;
    if (options.palette.empty() && options.paletteLimit)
        options.palette = dominantPalette(im, options.paletteLimit);
    for (std::size_t i = 0; i < atlas.frames.size(); ++i) {
        const auto &f = atlas.frames[i];
        demand(f.width && f.height && std::uint64_t(f.x) + f.width <= im.width &&
                   std::uint64_t(f.y) + f.height <= im.height,
               "atlas frame bounds");
        auto tile = blank(f.width, f.height, l);
        for (unsigned y = 0; y < f.height; ++y)
            for (unsigned x = 0; x < f.width; ++x)
                put(tile, x, y, pixel(im, f.x + x, f.y + y, Edge::clamp));
        auto enhanced = enhance(tile, options, l, stop);
        auto &to = result.atlas.frames[i];
        to = {f.x * o.scale, f.y * o.scale, f.width * o.scale, f.height * o.scale};
        for (unsigned y = 0; y < to.height; ++y)
            for (unsigned x = 0; x < to.width; ++x)
                put(result.image, to.x + x, to.y + y, pixel(enhanced, x, y, Edge::clamp));
    }
    auto sizing = [&](SpriteSizing &s) {
        if (s.pixelPivot) {
            s.pixelPivot->x *= o.scale;
            s.pixelPivot->y *= o.scale;
        }
    };
    for (auto &[name, actor] : result.atlas.actors) {
        (void)name;
        if (actor.sizing)
            sizing(*actor.sizing);
        for (auto &[frame, s] : actor.frameSizing) {
            (void)frame;
            sizing(s);
        }
    }
    return result;
}
std::string bytesHash(std::string_view s) {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    std::ostringstream out;
    out << std::hex << std::setfill('0') << std::setw(16) << h;
    return out.str();
}
std::string imageHash(const RgbaImage &im) {
    validateImage(im);
    return bytesHash(std::to_string(im.width) + "x" + std::to_string(im.height) + ":" +
                     std::string(reinterpret_cast<const char *>(im.rgba.data()), im.rgba.size()));
}
RgbaImage readRgba(const std::filesystem::path &p, unsigned w, unsigned h, Limits l) {
    auto im = blank(w, h, l);
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    demand(f && f.tellg() == std::streampos(im.rgba.size()), "RGBA file byte count");
    f.seekg(0);
    demand(bool(f.read(reinterpret_cast<char *>(im.rgba.data()), std::streamsize(im.rgba.size()))),
           "RGBA read");
    return im;
}
void writeRgba(const std::filesystem::path &p, const RgbaImage &im) {
    validateImage(im);
    demand(!std::filesystem::exists(p), "refusing to overwrite an asset");
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char *>(im.rgba.data()), std::streamsize(im.rgba.size()));
    f.close();
    demand(bool(f), "RGBA write");
}
void writeTga(const std::filesystem::path &p, const RgbaImage &im) {
    validateImage(im);
    demand(!std::filesystem::exists(p), "refusing to overwrite an asset");
    std::ofstream f(p, std::ios::binary);
    std::array<std::uint8_t, 18> header{};
    header[2] = 2;
    header[12] = std::uint8_t(im.width);
    header[13] = std::uint8_t(im.width >> 8);
    header[14] = std::uint8_t(im.height);
    header[15] = std::uint8_t(im.height >> 8);
    header[16] = 32;
    header[17] = 0x28;
    f.write(reinterpret_cast<char *>(header.data()), header.size());
    for (std::size_t i = 0; i < im.rgba.size(); i += 4) {
        const std::array<std::uint8_t, 4> p4{im.rgba[i + 2], im.rgba[i + 1], im.rgba[i], im.rgba[i + 3]};
        f.write(reinterpret_cast<const char *>(p4.data()), 4);
    }
    f.close();
    demand(bool(f), "TGA write");
}
RgbaImage compare(const RgbaImage &a, const RgbaImage &b, bool difference, float split) {
    validateImage(a);
    validateImage(b);
    demand(std::isfinite(split) && split >= 0 && split <= 1, "comparison split");
    TextureOptions o;
    o.width = b.width;
    o.height = b.height;
    auto source = enhance(a, o);
    for (unsigned y = 0; y < b.height; ++y)
        for (unsigned x = 0; x < b.width; ++x) {
            const auto i = (std::size_t(y) * b.width + x) * 4;
            for (unsigned c = 0; c < 4; ++c)
                source.rgba[i + c] =
                    difference
                        ? (c == 3 ? 255 : std::uint8_t(std::abs(int(source.rgba[i + c]) - b.rgba[i + c])))
                    : x >= unsigned(b.width * split) ? b.rgba[i + c]
                                                     : source.rgba[i + c];
        }
    return source;
}
} // namespace mrr::art
