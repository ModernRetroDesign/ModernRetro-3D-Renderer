#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>

#include <algorithm>
#include <bit>

namespace mrr {
namespace {
using enum GraphicsSupport;
constexpr std::array smsCapabilities{
    GraphicsCapability{"Pattern tiles", verified, "Mode 4, 4 bitplanes per row"},
    GraphicsCapability{"Name table", verified, "Mode 4 tile, palette, flip and priority fields"},
    GraphicsCapability{"Sprite attributes", verified, "Mode 4: split Y and X/pattern tables"},
    GraphicsCapability{"Palette", verified, "32 RGB222 entries"},
    GraphicsCapability{"Scroll", verified, "Horizontal and vertical VDP latches"},
    GraphicsCapability{"Other display modes", unsupported, "Use original framebuffer for TMS9918 modes"},
    GraphicsCapability{"Mid-frame events", unavailable, "Snapshot at the end of the visible raster"}
};
constexpr std::array genesisCapabilities{
    GraphicsCapability{"Pattern tiles", verified, "Mode 5, packed 4 bpp"},
    GraphicsCapability{"Planes and window", verified, "Mode 5 plane A/B and window tables"},
    GraphicsCapability{"Sprites", verified, "Linked SAT with size, priority, palette and flips"},
    GraphicsCapability{"Palette", verified, "64 packed RGB333 entries"},
    GraphicsCapability{"Scroll", partial, "Full-plane offsets and the line/column scroll modes"},
    GraphicsCapability{"Interlace and mid-frame events", unavailable, "Original video carries hardware raster effects"}
};
constexpr std::array snesCapabilities{
    GraphicsCapability{"Mode 1 backgrounds", verified, "Planar pattern banks, tilemaps, scroll and main/sub enable"},
    GraphicsCapability{"Sprite attributes", verified, "Low and high OAM, sizes, palettes, flips and priority"},
    GraphicsCapability{"Palette", verified, "256 BGR555 CGRAM entries"},
    GraphicsCapability{"Mode 7 affine metadata", verified, "Controlled ROM verifies matrix, center, scroll and indexed map"},
    GraphicsCapability{"Mode 7 composition", partial, "Affine metadata and indexed data are available for inspection"},
    GraphicsCapability{"Mosaic, windowing and color math", unavailable, "Inspect original output for composited behavior"},
    GraphicsCapability{"HDMA and mid-frame changes", unavailable, "One snapshot per visible frame"}
};
constexpr std::array gbaCapabilities{
    GraphicsCapability{"Text backgrounds and scrolling", verified, "Mode 1 text source and its 4bpp cells"},
    GraphicsCapability{"Affine background and OBJ", verified, "Mode 1 background matrix and OAM affine parameters"},
    GraphicsCapability{"Sprites and palettes", verified, "OAM dimensions, flips, palette, priority and BGR555 RAM"},
    GraphicsCapability{"Mode 3 bitmap", verified, "Controlled 240 by 160 direct-color frame"},
    GraphicsCapability{"Modes 4 and 5 bitmap", unverified, "Indexed 240 by 160 and direct-color 160 by 128 buffers"},
    GraphicsCapability{"Blending, windows and scanline effects", unavailable, "Use the original framebuffer"},
};
int signedBits(unsigned value, unsigned bits) {
    const unsigned sign = 1U << (bits - 1);
    return static_cast<int>((value & (2 * sign - 1)) ^ sign) - static_cast<int>(sign);
}
bool copy(const IEmulatorBackend& backend, std::string_view id, std::span<std::byte> data) {
    return std::holds_alternative<std::monostate>(backend.readMemory(id, 0, data));
}
std::optional<GraphicsFrameState> startFrame(const IEmulatorBackend& backend) {
    const auto video = backend.videoFrame();
    const auto* frame = std::get_if<VideoFrame>(&video);
    if (!frame || frame->boundary != VideoBoundary::rendered) { return {}; }
    GraphicsFrameState result;
    result.number = frame->frame;
    result.nativeWidth = frame->width;
    result.nativeHeight = frame->height;
    return result;
}

class MasterSystemGraphics final : public IGraphicsExtractor {
    std::span<const GraphicsCapability> capabilities() const noexcept override { return smsCapabilities; }
    std::optional<GraphicsFrameState> extract(const IEmulatorBackend& backend) const override {
        auto frame = startFrame(backend);
        std::array<std::byte, 12> state{};
        std::array<std::byte, 32> cram{};
        std::array<std::byte, 256> sat{};
        PatternBank patterns{0, 4, TileEncoding::rowPlanar, std::vector<std::byte>(16384)};
        if (!frame || !copy(backend, "vdp-state", state) || !copy(backend, "vram", patterns.bytes) ||
            !copy(backend, "palette", cram) || !copy(backend, "sprite-table", sat)) { return {}; }
        const auto reg = [&](unsigned id) { return graphicsByte(state, id); };
        frame->displayMode = reg(0);
        if ((reg(0) & 8) == 0) { return frame; }
        PaletteDefinition palette{{}, 16};
        for (const auto color : cram) {
            const auto v = std::to_integer<unsigned>(color);
            palette.colors.push_back({static_cast<std::uint8_t>((v & 3) * 85),
                static_cast<std::uint8_t>(((v >> 2) & 3) * 85), static_cast<std::uint8_t>(((v >> 4) & 3) * 85)});
        }
        frame->palettes.push_back(std::move(palette));
        TilemapLayer map;
        map.name = "VDP background";
        map.columns = 32;
        map.rows = reg(1) == 192 ? 28 : 32;
        map.scroll = {int((256 - reg(2)) % 256), int(reg(3)), false, false, (reg(9) & 1) != 0, (reg(9) & 2) != 0};
        map.visible = (reg(7) & 8) != 0;
        map.transparentZero = false;
        const auto base = graphicsLe(state, 4);
        for (unsigned i = 0; i < map.columns * map.rows; ++i) {
            auto address = (base + i * 2) & 16383;
            if (reg(1) == 192 && reg(10) == 1 && !(reg(11) & 1)) { address &= ~0x400U; }
            const auto cell = graphicsLe(patterns.bytes, address);
            map.cells.push_back({static_cast<std::uint16_t>(cell & 511), static_cast<std::uint8_t>((cell >> 11) & 1),
                static_cast<std::uint8_t>((cell >> 12) & 1), (cell & 0x200) != 0, (cell & 0x400) != 0});
        }
        frame->layers.push_back(std::move(map));
        frame->patterns.push_back(std::move(patterns));
        for (unsigned i = 0; i < 64; ++i) {
            const auto y = graphicsByte(sat, i);
            if (y == 0xd0 && reg(1) == 192) { break; }
            SpritePrimitive sprite;
            sprite.slot = i;
            sprite.x = int(graphicsByte(sat, 128 + i * 2)) - (reg(7) & 4 ? 8 : 0);
            sprite.y = int(y) + 1 - (y >= 240 ? 256 : 0);
            sprite.width = (reg(7) & 2) ? 16 : 8;
            sprite.height = sprite.width * ((reg(7) & 1) ? 2 : 1);
            sprite.pattern = graphicsByte(sat, 129 + i * 2) | reg(8) * 256;
            if (reg(7) & 1) { sprite.pattern &= ~1U; }
            sprite.palette = 1;
            sprite.priority = i;
            sprite.hidden = sprite.y >= int(frame->nativeHeight);
            frame->sprites.push_back(sprite);
        }
        return frame;
    }
};

class GenesisGraphics final : public IGraphicsExtractor {
    std::span<const GraphicsCapability> capabilities() const noexcept override { return genesisCapabilities; }
    std::optional<GraphicsFrameState> extract(const IEmulatorBackend& backend) const override {
        auto frame = startFrame(backend);
        std::array<std::byte, 24> state{};
        std::array<std::byte, 128> cram{};
        std::array<std::byte, 80> vsram{};
        std::array<std::byte, 640> sat{};
        PatternBank patterns{0, 4, TileEncoding::packedHighFirst, std::vector<std::byte>(65536)};
        if (!frame || !copy(backend, "vdp-state", state) || !copy(backend, "vram", patterns.bytes) ||
            !copy(backend, "palette", cram) || !copy(backend, "vsram", vsram) ||
            !copy(backend, "sprite-table", sat)) { return {}; }
        const auto reg = [&](unsigned id) { return graphicsByte(state, id); };
        frame->displayMode = reg(0);
        if (reg(0) != 5 || (reg(3) & 4)) { return frame; }
        const auto widthMode = reg(14), heightMode = reg(15);
        if (widthMode == 2 || heightMode == 2) { return frame; }
        const unsigned columns = 32U * (1 + widthMode), rows = 32U * (1 + heightMode);
        if (columns * rows > 4096) { return frame; }
        const auto packed = [](unsigned cell) {
            return TileCell{static_cast<std::uint16_t>(cell & 2047), static_cast<std::uint8_t>((cell >> 13) & 3),
                static_cast<std::uint8_t>(cell >> 15), (cell & 0x800) != 0, (cell & 0x1000) != 0};
        };
        PaletteDefinition palette{{}, 16};
        const auto channel = [](unsigned value) { return static_cast<std::uint8_t>(value * 255 / 7); };
        for (unsigned i = 0; i < cram.size(); i += 2) {
            const auto c = graphicsBe(cram, i);
            palette.colors.push_back({channel(c & 7), channel((c >> 3) & 7), channel((c >> 6) & 7)});
        }
        frame->palettes.push_back(std::move(palette));
        for (unsigned plane = 0; plane < 3; ++plane) {
            TilemapLayer map;
            map.name = std::array{"Plane A", "Plane B", "Window"}[plane];
            map.columns = plane == 2 ? ((reg(3) & 2) ? 64 : 32) : columns;
            map.rows = plane == 2 ? 32 : rows;
            map.visible = (reg(3) & 1) != 0;
            const auto base = graphicsLe(state, 4 + plane * 2);
            if (plane < 2) {
                const auto scroll = graphicsLe(state, 12);
                map.scroll = {-signedBits(graphicsBe(patterns.bytes, (scroll + plane * 2) & 65535), 10),
                    signedBits(graphicsBe(vsram, plane * 2), 10), reg(1) >= 2, reg(2) != 0};
            } else {
                const auto h = graphicsLe(state, 16), v = graphicsLe(state, 18);
                const auto dir = reg(20);
                map.window = GraphicsWindow{h, v, (dir & 1) != 0, (dir & 2) != 0};
                map.visible &= h || v || dir;
            }
            map.cells.reserve(map.columns * map.rows);
            for (unsigned i = 0; i < map.columns * map.rows; ++i) {
                map.cells.push_back(packed(graphicsBe(patterns.bytes, (base + i * 2) & 65535)));
            }
            frame->layers.push_back(std::move(map));
        }
        frame->patterns.push_back(std::move(patterns));
        const unsigned limit = (reg(3) & 2) ? 80 : 64;
        std::array<bool, 80> seen{};
        for (unsigned slot = 0; slot < limit && !seen[slot];) {
            seen[slot] = true;
            const auto off = slot * 8;
            const auto size = graphicsByte(sat, off + 2);
            const auto link = graphicsByte(sat, off + 3) & 127;
            const auto cell = packed(graphicsBe(sat, off + 4));
            SpritePrimitive sprite;
            sprite.slot = slot;
            sprite.x = static_cast<int>(graphicsBe(sat, off + 6) & 511) - 128;
            sprite.y = static_cast<int>(graphicsBe(sat, off) & 511) - 128;
            sprite.width = 8 * (1 + ((size >> 2) & 3));
            sprite.height = 8 * (1 + (size & 3));
            sprite.pattern = cell.pattern;
            sprite.palette = cell.palette;
            sprite.priority = cell.priority;
            sprite.flipX = cell.flipX;
            sprite.flipY = cell.flipY;
            sprite.hidden = sprite.x + static_cast<int>(sprite.width) <= 0 || sprite.y + static_cast<int>(sprite.height) <= 0;
            if (link) { sprite.next = link; }
            frame->sprites.push_back(sprite);
            if (!link) { break; }
            slot = link;
        }
        return frame;
    }
};
class SnesGraphics final : public IGraphicsExtractor {
    std::span<const GraphicsCapability> capabilities() const noexcept override { return snesCapabilities; }
    std::optional<GraphicsFrameState> extract(const IEmulatorBackend& backend) const override {
        auto frame = startFrame(backend);
        std::array<std::byte, 64> state{};
        std::array<std::byte, 512> cram{};
        std::array<std::byte, 544> oam{};
        std::vector<std::byte> vram(65536);
        if (!frame || !copy(backend, "ppu-state", state) || !copy(backend, "vram", vram) ||
            !copy(backend, "palette", cram) || !copy(backend, "oam", oam)) { return {}; }
        const auto reg = [&](unsigned id) { return graphicsByte(state, id); };
        const auto word = [&](unsigned id) { return graphicsLe(state, id); };
        frame->displayMode = reg(0);
        PaletteDefinition colors{{}, 16};
        for (unsigned i = 0; i < cram.size(); i += 2) { colors.colors.push_back(color555(graphicsLe(cram, i))); }
        frame->palettes.push_back(std::move(colors));

        std::vector<std::pair<unsigned, unsigned>> bases;
        const auto addBank = [&](unsigned base, unsigned bits) {
            const auto key = std::pair{base, bits};
            const auto it = std::ranges::find(bases, key);
            if (it != bases.end()) { return static_cast<unsigned>(it - bases.begin()) + (reg(0) == 7 ? 1 : 0); }
            const unsigned index = static_cast<unsigned>(frame->patterns.size());
            PatternBank pattern{index, bits, TileEncoding::pairedPlanar, {}};
            const auto count = 1024 * bits * 8;
            pattern.bytes.reserve(count);
            for (unsigned i = 0; i < count; ++i) { pattern.bytes.push_back(vram[(base + i) & 65535]); }
            frame->patterns.push_back(std::move(pattern));
            bases.push_back(key);
            return index;
        };
        if (reg(0) == 7) {
            PatternBank bank{0, 8, TileEncoding::indexed8, {}};
            bank.bytes.reserve(16384);
            TilemapLayer layer;
            layer.name = "Mode 7 BG";
            layer.columns = layer.rows = 128;
            layer.visible = (reg(1) & 1) && (reg(9) & 24);
            layer.scroll = {signedBits(word(60), 13), signedBits(word(62), 13)};
            layer.affine = GraphicsTransform{signedBits(word(48), 16), signedBits(word(50), 16),
                signedBits(word(52), 16), signedBits(word(54), 16), signedBits(word(56), 13), signedBits(word(58), 13), 8, 0};
            for (unsigned i = 0; i < 16384; ++i) {
                layer.cells.push_back({static_cast<uint16_t>(graphicsByte(vram, 2 * i))});
                bank.bytes.push_back(vram[2 * i + 1]);
            }
            frame->patterns.push_back(std::move(bank));
            frame->layers.push_back(std::move(layer));
        } else if (reg(0) == 1) {
            for (unsigned i = 0; i < 4; ++i) {
                const unsigned at = 8 + i * 10;
                const auto mode = reg(at);
                if (mode >= 3) { continue; }
                const auto flags = reg(at + 1);
                TilemapLayer layer;
                layer.name = "BG" + std::to_string(i + 1);
                layer.columns = 32 * (1 + (flags & 1));
                layer.rows = 32 * (1 + ((flags >> 1) & 1));
                layer.tileWidth = layer.tileHeight = flags & 4 ? 16 : 8;
                layer.patternBank = addBank(word(at + 4), 2U << mode);
                // The visible raster starts at hardware scanline 1.
                layer.scroll = {int(word(at + 6) & 1023), int((word(at + 8) + 1) & 1023)};
                layer.visible = (reg(1) & 1) && (flags & 24);
                const auto base = word(at + 2);
                for (unsigned y = 0; y < layer.rows; ++y) {
                    for (unsigned x = 0; x < layer.columns; ++x) {
                        const auto screen = x / 32 + (y / 32) * (layer.columns / 32);
                        const auto address = (base + 2 * (screen * 1024 + (y % 32) * 32 + x % 32)) & 65535;
                        const auto cell = graphicsLe(vram, address);
                        layer.cells.push_back({static_cast<uint16_t>(cell & 1023), static_cast<uint8_t>((cell >> 10) & 7),
                            static_cast<uint8_t>((cell >> 13) & 1), (cell & 0x4000) != 0, (cell & 0x8000) != 0});
                    }
                }
                frame->layers.push_back(std::move(layer));
            }
        }
        // OBSEL size pairs. Dimensions apply to non-interlaced OBJ geometry.
        constexpr unsigned sizes[8][4] = {
            {8,8,16,16}, {8,8,32,32}, {8,8,64,64}, {16,16,32,32}, {16,16,64,64},
            {32,32,64,64}, {16,32,32,64}, {16,32,32,32}
        };
        const auto bank0 = addBank(word(4), 4), bank1 = addBank(word(6), 4);
        for (unsigned slot = 0; slot < 128; ++slot) {
            const auto off = slot * 4;
            const auto aux = (graphicsByte(oam, 512 + slot / 4) >> ((slot % 4) * 2)) & 3;
            const auto attr = graphicsByte(oam, off + 3);
            const auto* size = sizes[reg(2) & 7] + (aux & 2);
            SpritePrimitive sprite;
            sprite.slot = slot;
            sprite.x = signedBits(graphicsByte(oam, off) | ((aux & 1) << 8), 9);
            sprite.y = int(graphicsByte(oam, off + 1));
            if (sprite.y + int(size[1]) > 256) { sprite.y -= 256; }
            sprite.width = size[0];
            sprite.height = size[1];
            sprite.patternBank = attr & 1 ? bank1 : bank0;
            sprite.pattern = graphicsByte(oam, off + 2);
            sprite.palette = 8 + ((attr >> 1) & 7);
            sprite.priority = (attr >> 4) & 3;
            sprite.flipX = (attr & 64) != 0;
            sprite.flipY = (attr & 128) != 0;
            sprite.hidden = !reg(3) || sprite.y >= int(frame->nativeHeight) || sprite.x + int(sprite.width) <= 0;
            frame->sprites.push_back(sprite);
        }
        return frame;
    }
};
class GbaGraphics final : public IGraphicsExtractor {
    std::span<const GraphicsCapability> capabilities() const noexcept override { return gbaCapabilities; }
    std::optional<GraphicsFrameState> extract(const IEmulatorBackend& backend) const override {
        auto frame = startFrame(backend);
        std::array<std::byte, 120> state{};
        std::array<std::byte, 1024> pram{}, oam{};
        std::vector<std::byte> vram(98304);
        if (!frame || !copy(backend, "ppu-state", state) || !copy(backend, "vram", vram) ||
            !copy(backend, "palette", pram) || !copy(backend, "oam", oam)) { return {}; }
        const auto reg = [&](unsigned i) { return graphicsByte(state, i); };
        const auto word = [&](unsigned i) { return graphicsLe(state, i); };
        const auto wide = [&](unsigned i) {
            return std::bit_cast<int32_t>(static_cast<uint32_t>(word(i) | (word(i + 2) << 16)));
        };
        const auto affineAt = [&](unsigned i) {
            return GraphicsTransform{signedBits(word(i + 10), 16), signedBits(word(i + 12), 16),
                signedBits(word(i + 14), 16), signedBits(word(i + 16), 16), wide(i + 18), wide(i + 22), 8, 8};
        };
        const auto mode = reg(0);
        frame->displayMode = mode;
        PaletteDefinition palette{{}, 16};
        for (unsigned i = 0; i < pram.size(); i += 2) { palette.colors.push_back(color555(graphicsLe(pram, i))); }
        frame->palettes.push_back(std::move(palette));
        if (mode >= 3 && mode <= 5 && (reg(4 + 2 * 28) & 1) && !(reg(1) & 2)) {
            BitmapSurface bitmap{mode == 5 ? 160U : 240U, mode == 5 ? 128U : 160U, {}, affineAt(4 + 2 * 28)};
            const auto offset = (mode > 3 && (reg(1) & 1)) ? 0xa000 : 0;
            for (unsigned i = 0; i < bitmap.width * bitmap.height; ++i) {
                if (mode == 4) {
                    const auto index = graphicsByte(vram, offset + i);
                    auto color = frame->palettes.front().colors[index];
                    if (!index) { color.alpha = 0; }
                    bitmap.pixels.push_back(color);
                } else { bitmap.pixels.push_back(color555(graphicsLe(vram, offset + i * 2))); }
            }
            frame->bitmaps.push_back(std::move(bitmap));
        }
        const auto addBank = [&](unsigned base, unsigned end, unsigned bits) {
            const auto index = static_cast<unsigned>(frame->patterns.size());
            frame->patterns.push_back({index, bits, bits == 8 ? TileEncoding::indexed8 : TileEncoding::packedLowFirst,
                {vram.begin() + base, vram.begin() + end}});
            return index;
        };
        for (unsigned bg = 0; bg < 4 && mode <= 2; ++bg) {
            const auto at = 4 + bg * 28;
            const bool affine = mode == 1 ? bg == 2 : mode == 2 && bg >= 2;
            const bool text = mode == 0 || (mode == 1 && bg < 2);
            if ((!affine && !text) || !(reg(at) & 1)) { continue; }
            TilemapLayer layer;
            layer.name = "BG" + std::to_string(bg);
            const auto size = reg(at + 4) & 3;
            layer.visible = !(reg(1) & 2);
            layer.mosaic = (reg(at) & 8) != 0;
            layer.priority = reg(at + 1);
            const auto address = (reg(at + 3) & 31) * 2048;
            const auto base = (reg(at + 2) & 3) * 16384;
            layer.patternBank = addBank(base, 65536, (affine || (reg(at) & 2)) ? 8 : 4);
            if (affine) {
                layer.columns = layer.rows = 16U << size;
                layer.affine = affineAt(at);
                layer.wrap = (reg(at) & 4) != 0;
                for (unsigned i = 0; i < layer.columns * layer.rows; ++i) {
                    layer.cells.push_back({static_cast<uint16_t>(graphicsByte(vram, (address + i) & 65535))});
                }
            } else {
                layer.columns = size & 1 ? 64 : 32;
                layer.rows = size & 2 ? 64 : 32;
                layer.scroll = {int(word(at + 6)), int(word(at + 8))};
                layer.wrap = true;
                for (unsigned y = 0; y < layer.rows; ++y) {
                    for (unsigned x = 0; x < layer.columns; ++x) {
                        const auto screen = x / 32 + (y / 32) * (layer.columns / 32);
                        const auto entry = (address + 2 * (screen * 1024 + (y % 32) * 32 + x % 32)) & 65535;
                        const auto cell = graphicsLe(vram, entry);
                        const auto bank = reg(at) & 2 ? 0U : cell >> 12;
                        layer.cells.push_back({static_cast<uint16_t>(cell & 1023), static_cast<uint8_t>(bank),
                            static_cast<uint8_t>(layer.priority), (cell & 0x400) != 0, (cell & 0x800) != 0});
                    }
                }
            }
            frame->layers.push_back(std::move(layer));
        }
        if (!(reg(1) & 4)) { return frame; }
        const auto fourBit = addBank(65536, 98304, 4);
        const auto eightBit = addBank(65536, 98304, 8);
        constexpr unsigned sizes[3][4][2] = {
            {{8,8},{16,16},{32,32},{64,64}}, {{16,8},{32,8},{32,16},{64,32}}, {{8,16},{8,32},{16,32},{32,64}},
        };
        for (unsigned slot = 0; slot < 128; ++slot) {
            const auto at = slot * 8;
            const auto first = graphicsLe(oam, at), second = graphicsLe(oam, at + 2), third = graphicsLe(oam, at + 4);
            const auto shape = first >> 14;
            if (shape == 3) { continue; }
            const bool affine = (first & 0x100) != 0, wideColor = (first & 0x2000) != 0;
            const auto& size = sizes[shape][second >> 14];
            SpritePrimitive sprite;
            sprite.slot = slot;
            sprite.width = size[0];
            sprite.height = size[1];
            sprite.x = signedBits(second & 511, 9);
            sprite.y = static_cast<int>(first & 255);
            sprite.patternBank = wideColor ? eightBit : fourBit;
            sprite.pattern = (third & 1023) >> (wideColor ? 1 : 0);
            sprite.priority = (third >> 10) & 3;
            sprite.palette = 16 + (wideColor ? 0 : third >> 12);
            sprite.displayEffect = (first >> 10) & 3;
            sprite.mosaic = (first & 0x1000) != 0;
            sprite.doubleAffine = affine && (first & 0x200);
            const auto height = static_cast<int>(sprite.height * (sprite.doubleAffine ? 2 : 1));
            if (sprite.y + height > 256) { sprite.y -= 256; }
            sprite.hidden = (!affine && (first & 0x200)) || sprite.y >= int(frame->nativeHeight);
            if (affine) {
                const auto offset = 32 * ((second >> 9) & 31) + 6;
                const auto coefficient = [&](unsigned i) { return signedBits(graphicsLe(oam, offset + i * 8), 16); };
                sprite.affine = GraphicsTransform{coefficient(0), coefficient(1), coefficient(2), coefficient(3), 0, 0, 8, 0};
            } else {
                sprite.flipX = (second & 0x1000) != 0;
                sprite.flipY = (second & 0x2000) != 0;
            }
            frame->sprites.push_back(sprite);
        }
        return frame;
    }
};
} // namespace

std::unique_ptr<IGraphicsExtractor> makeGraphicsExtractor(std::string_view system) {
    if (system == "master-system" || system == "mark-iii") { return std::make_unique<MasterSystemGraphics>(); }
    if (system == "genesis" || system == "mega-drive") { return std::make_unique<GenesisGraphics>(); }
    if (system == "snes" || system == "super-famicom") { return std::make_unique<SnesGraphics>(); }
    if (system == "gba") { return std::make_unique<GbaGraphics>(); }
    return {};
}
} // namespace mrr
