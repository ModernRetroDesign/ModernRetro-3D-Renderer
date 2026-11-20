#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>
#include <algorithm>

namespace mrr {
std::optional<SpritePatternImage> spritePatternImage(const GraphicsFrameState& graphics, const SpritePrimitive& sprite) {
    if (!sprite.width || !sprite.height || sprite.width > 128 || sprite.height > 128 ||
        sprite.width % 8 || sprite.height % 8 || sprite.affine || sprite.doubleAffine ||
        ((sprite.width > 8 || sprite.height > 8) && !sprite.patternRowStride)) return {};
    const auto bank = std::ranges::find(graphics.patterns, sprite.patternBank, &PatternBank::id);
    if (bank == graphics.patterns.end() || !bank->bitsPerPixel || bank->bitsPerPixel > 8 ||
        std::ranges::count(graphics.patterns, sprite.patternBank, &PatternBank::id) != 1 ||
        (sprite.patternRowStride && sprite.patternRowStride < sprite.width / 8)) return {};
    SpritePatternImage image{sprite.width, sprite.height, bank->bitsPerPixel,
                             std::vector<std::uint8_t>(sprite.width * sprite.height)};
    for (unsigned ty = 0; ty < sprite.height / 8; ++ty)
        for (unsigned tx = 0; tx < sprite.width / 8; ++tx) {
            const std::uint64_t tile = std::uint64_t(sprite.pattern) + std::uint64_t(ty) * sprite.patternRowStride + tx;
            if (tile >= bank->tileCount()) return {};
            const auto pixels = bank->pixels(unsigned(tile));
            if (!pixels) return {};
            for (unsigned y = 0; y < 8; ++y)
                for (unsigned x = 0; x < 8; ++x) {
                    const auto dx = sprite.flipX ? sprite.width - 1 - (tx * 8 + x) : tx * 8 + x;
                    const auto dy = sprite.flipY ? sprite.height - 1 - (ty * 8 + y) : ty * 8 + y;
                    image.indices[dy * sprite.width + dx] = (*pixels)[y * 8 + x];
                }
        }
    return image;
}
unsigned graphicsByte(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return offset < bytes.size() ? std::to_integer<unsigned>(bytes[offset]) : 0;
}
unsigned graphicsLe(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return graphicsByte(bytes, offset) | (graphicsByte(bytes, offset + 1) << 8);
}
unsigned graphicsBe(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return (graphicsByte(bytes, offset) << 8) | graphicsByte(bytes, offset + 1);
}
PaletteColor color555(unsigned color) noexcept {
    const auto channel = [](unsigned value) { return static_cast<std::uint8_t>((value << 3) | (value >> 2)); };
    return {channel(color & 31), channel((color >> 5) & 31), channel((color >> 10) & 31)};
}
unsigned PatternBank::tileCount() const noexcept {
    return !bitsPerPixel || bitsPerPixel > 8 ? 0 : static_cast<unsigned>(bytes.size() / (bitsPerPixel * 8));
}
std::optional<std::array<std::uint8_t, 64>> PatternBank::pixels(unsigned tile) const noexcept {
    if (tile >= tileCount()) { return {}; }
    const auto base = static_cast<std::size_t>(tile) * bitsPerPixel * 8;
    std::array<std::uint8_t, 64> result{};
    for (unsigned y = 0; y < 8; ++y) {
        for (unsigned x = 0; x < 8; ++x) {
            unsigned value{};
            switch (encoding) {
            case TileEncoding::rowPlanar: case TileEncoding::pairedPlanar: case TileEncoding::nesPlanar:
                for (unsigned plane = 0; plane < bitsPerPixel; ++plane) {
                    const unsigned byte = encoding == TileEncoding::nesPlanar ? plane * 8 + y : encoding == TileEncoding::rowPlanar ? y * bitsPerPixel + plane :
                        16 * (plane / 2) + 2 * y + plane % 2;
                    value |= ((graphicsByte(bytes, base + byte) >> (7 - x)) & 1) << plane;
                }
                break;
            case TileEncoding::packedHighFirst:
                value = (graphicsByte(bytes, base + y * 4 + x / 2) >> ((1 - x % 2) * 4)) & 15;
                break;
            case TileEncoding::packedLowFirst:
                value = (graphicsByte(bytes, base + y * 4 + x / 2) >> ((x % 2) * 4)) & 15;
                break;
            case TileEncoding::indexed8: value = graphicsByte(bytes, base + y * 8 + x); break;
            }
            result[y * 8 + x] = static_cast<std::uint8_t>(value);
        }
    }
    return result;
}
} // namespace mrr
