#include <ModernRetro3dRenderer/NesGraphics.hpp>
#include <ModernRetro3dRenderer/GraphicsExtraction.hpp>

namespace mrr {
GraphicsFrameState nesGraphicsFrame(const NesGraphics &g) {
    GraphicsFrameState frame;frame.number=g.frame;frame.nativeWidth=256;frame.nativeHeight=240;
    for(unsigned bank=0;bank<2;++bank)frame.patterns.push_back({bank,2,TileEncoding::nesPlanar,
        {g.chr.begin()+bank*4096,g.chr.begin()+(bank+1)*4096}});
    for(unsigned slot=0;slot<64;++slot)if(const auto sprite=g.sprite(slot)) {
        SpritePrimitive p;p.slot=slot;p.x=int(sprite->x);p.y=int(sprite->y);p.width=8;p.height=sprite->height;
        const bool tall=p.height==16;
        p.patternBank=tall?sprite->tile&1:g.reg(4);p.pattern=tall?sprite->tile&~1U:sprite->tile;
        p.patternRowStride=1;
        p.palette=sprite->palette;p.priority=sprite->behindBackground?1:0;p.hidden=sprite->hidden;
        p.flipX=sprite->flipX;p.flipY=sprite->flipY;frame.sprites.push_back(p);
    }
    return frame;
}
namespace {
unsigned value(std::byte b) { return std::to_integer<unsigned>(b); }
}

std::span<const std::byte> NesGraphics::nametable(unsigned logical) const noexcept {
    if (logical >= 4) { return {}; }
    if(logicalNametables)return std::span(*logicalNametables).subspan(logical*1024,1024);
    const auto physical = verticalMirroring ? logical % 2 : logical / 2;
    return std::span(ciram).subspan(physical * 1024, 1024);
}
unsigned NesGraphics::backgroundPalette(unsigned logical, unsigned x, unsigned y) const noexcept {
    const auto table = nametable(logical);
    if (table.empty() || x >= 32 || y >= 30) { return 0; }
    const unsigned attribute = value(table[960 + (y / 4) * 8 + x / 4]);
    const unsigned shift = (y & 2) * 2 + (x & 2);
    return (attribute >> shift) & 3;
}
unsigned NesGraphics::colorIndex(unsigned address) const noexcept {
    address &= 31;
    if (address >= 16 && address % 4 == 0) { address -= 16; }
    return value(palette[address]) & 63;
}
unsigned NesGraphics::patternPixel(unsigned bank, unsigned tile, unsigned x, unsigned y) const noexcept {
    if (bank >= 2 || tile >= 256 || x >= 8 || y >= 8) { return 0; }
    const auto offset = bank * 4096 + tile * 16 + y;
    return ((value(chr[offset]) >> (7 - x)) & 1) | (((value(chr[offset + 8]) >> (7 - x)) & 1) << 1);
}
std::optional<NesSprite> NesGraphics::sprite(unsigned slot) const noexcept {
    if (slot >= 64) { return {}; }
    const auto i = slot * 4;
    const auto y = value(oam[i]);
    const auto attributes = value(oam[i + 2]);
    return NesSprite{value(oam[i + 3]), y + 1, value(oam[i + 1]), attributes & 3, reg(5) == 16 ? 16U : 8U,
        (attributes & 64) != 0, (attributes & 128) != 0, (attributes & 32) != 0, y >= 239};
}
unsigned NesGraphics::spritePixel(unsigned slot, unsigned x, unsigned y) const noexcept {
    const auto info = sprite(slot);
    if (!info || x >= 8 || y >= info->height) { return 0; }
    if (info->flipX) { x = 7 - x; }
    if (info->flipY) { y = info->height - 1 - y; }
    const bool tall = info->height == 16;
    const auto bank = tall ? info->tile & 1 : reg(4);
    const auto tile = tall ? (info->tile & ~1U) + y / 8 : info->tile;
    return patternPixel(bank, tile, x, y % 8);
}
unsigned NesGraphics::reg(unsigned index) const noexcept { return index < ppu.size() ? value(ppu[index]) : 0; }

std::optional<NesGraphics> readNesGraphics(const IEmulatorBackend& backend) {
    const auto number = backend.frameNumber();
    const auto* frame = std::get_if<std::uint64_t>(&number);
    if (!frame || !*frame) { return {}; }
    NesGraphics result;
    std::array<std::byte, 1> wiring{};
    const auto read = [&](std::string_view id, std::span<std::byte> bytes) {
        return std::holds_alternative<std::monostate>(backend.readMemory(id, 0, bytes));
    };
    if (!read("ciram", result.ciram) || !read("chr-rom", result.chr) || !read("palette", result.palette) ||
        !read("oam", result.oam) || !read("ppu-state", result.ppu) || !read("cartridge-wiring", wiring)) { return {}; }
    result.frame = *frame;
    result.verticalMirroring = wiring[0] == std::byte{1};
    std::array<std::byte,4096> logical{};
    if(read("nametables",logical))result.logicalNametables=std::move(logical);
    return result;
}
} // namespace mrr
