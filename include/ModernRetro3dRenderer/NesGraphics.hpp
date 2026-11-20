#pragma once

#include <ModernRetro3dRenderer/Emulator.hpp>
#include <array>
#include <optional>

namespace mrr {
inline constexpr unsigned nesWidth = 256, nesHeight = 240;
struct NesSprite {
    unsigned x{}, y{}, tile{}, palette{}, height{};
    bool flipX{}, flipY{}, behindBackground{}, hidden{};
};
struct NesGraphics {
    std::uint64_t frame{};
    std::array<std::byte, 2048> ciram{};
    std::array<std::byte, 8192> chr{};
    std::array<std::byte, 32> palette{};
    std::array<std::byte, 256> oam{};
    std::array<std::byte, 8> ppu{};
    bool verticalMirroring{};
    std::optional<std::array<std::byte,4096>> logicalNametables;

    std::span<const std::byte> nametable(unsigned logical) const noexcept;
    unsigned backgroundPalette(unsigned logical, unsigned x, unsigned y) const noexcept;
    unsigned colorIndex(unsigned address) const noexcept;
    unsigned patternPixel(unsigned bank, unsigned tile, unsigned x, unsigned y) const noexcept;
    std::optional<NesSprite> sprite(unsigned slot) const noexcept;
    unsigned spritePixel(unsigned slot, unsigned x, unsigned y) const noexcept;
    unsigned reg(unsigned index) const noexcept;
};

std::optional<NesGraphics> readNesGraphics(const IEmulatorBackend& backend);
struct GraphicsFrameState;
GraphicsFrameState nesGraphicsFrame(const NesGraphics&);
} // namespace mrr
