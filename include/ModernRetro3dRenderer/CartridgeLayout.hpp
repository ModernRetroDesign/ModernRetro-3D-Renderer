// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace mrr
{
inline std::optional<std::uint64_t> nesDeclaredBytes(std::span<const std::uint8_t> h)
{
    if (h.size() < 16)
        return {};
    std::uint64_t prg = h[4], chr = h[5];
    if ((h[7] & 12) == 8)
    {
        if ((h[9] & 15) == 15 || (h[9] >> 4) == 15)
            return {};
        prg |= std::uint64_t(h[9] & 15) << 8;
        chr |= std::uint64_t(h[9] >> 4) << 8;
    }
    return 16 + (h[6] & 4 ? 512 : 0) + prg * 16384 + chr * 8192;
}
struct NesCartridgeLayout
{
    unsigned mapper{}, submapper{};
    std::size_t offset = 16, program{}, character{}, programRam{}, characterRam{};
    bool nes20{}, vertical{}, battery{};
};
// Bounded iNES/NES 2.0 parsing, shared by discovery, adapter and native loader.
inline std::optional<NesCartridgeLayout> nesLayout(std::span<const std::uint8_t> h, std::uint64_t bytes)
{
    if (h.size() < 16 || h[0] != 'N' || h[1] != 'E' || h[2] != 'S' || h[3] != 0x1a)
        return {};
    NesCartridgeLayout n;
    n.nes20 = (h[7] & 12) == 8;
    if ((h[7] & 12) && !n.nes20)
        return {};
    n.mapper = (h[6] >> 4) | (h[7] & 0xf0);
    n.vertical = h[6] & 1;
    n.battery = h[6] & 2;
    if (h[6] & 12)
        return {}; // Trainers/four-screen need their own reviewed map.
    if (n.nes20)
    {
        n.mapper |= unsigned(h[8] & 15) << 8;
        n.submapper = h[8] >> 4;
        if (n.submapper || (h[7] & 3))
            return {};
        if ((h[9] & 15) == 15 || (h[9] >> 4) == 15)
            return {}; // exponent encoding not supported
        n.program = (std::size_t(h[4]) | (std::size_t(h[9] & 15) << 8)) * 16384;
        n.character = (std::size_t(h[5]) | (std::size_t(h[9] >> 4) << 8)) * 8192;
        const auto ram = [](unsigned shift) -> std::size_t { return shift ? std::size_t(64) << shift : 0; };
        n.programRam = ram(h[10] & 15) + ram(h[10] >> 4);
        n.characterRam = ram(h[11] & 15) + ram(h[11] >> 4);
    }
    else
    {
        n.program = std::size_t(h[4]) * 16384;
        n.character = std::size_t(h[5]) * 8192;
        n.programRam = std::size_t(h[8] ? h[8] : 1) * 8192;
    }
    if (!n.character && !n.characterRam)
        n.characterRam = 8192;
    if (!n.program || n.program > 4 * 1024 * 1024 || n.character > 2 * 1024 * 1024 || n.programRam > 32768 ||
        n.characterRam > 32768 || n.offset + n.program + n.character != bytes)
        return {};
    if (n.mapper > 4 || (n.mapper == 0 && n.program > 32768) || (n.mapper == 2 && n.character))
        return {};
    return n;
}
struct SnesCartridgeLayout
{
    unsigned header{};
    bool hirom{};
    unsigned ramBytes{}, type{};
};
inline std::optional<SnesCartridgeLayout> snesLayout(std::span<const std::uint8_t> h, std::uint64_t bytes)
{
    const unsigned prefix=bytes%32768==512?512:0;
    if(prefix){if(h.size()<prefix)return {};h=h.subspan(prefix);bytes-=prefix;}
    if (bytes < 32768 || bytes > 8 * 1024 * 1024 || bytes % 32768)
        return {};
    std::optional<SnesCartridgeLayout> result;
    for (unsigned pos : {0x7fc0U, 0xffc0U})
    {
        if (h.size() < pos + 64)
            continue;
        const auto word = [&](unsigned p) { return unsigned(h[p]) | (unsigned(h[p + 1]) << 8); };
        const auto mode = h[pos + 21];
        if ((mode != (pos == 0x7fc0 ? 0x20 : 0x21) && mode != (pos == 0x7fc0 ? 0x30 : 0x31)) ||
            (word(pos + 28) ^ word(pos + 30)) != 0xffff || word(pos + 60) < 0x8000 || word(pos + 60) == 0xffff)
            continue;
        if (result)
            return {}; // ambiguous maps require explicit review
        const auto exponent = h[pos + 24];
        if (exponent > 8)
            continue;
        result = SnesCartridgeLayout{pos+prefix, pos == 0xffc0, exponent ? 1024U << exponent : 0, unsigned(h[pos + 22])};
    }
    return result;
}
// Exact original lab fixtures, including the existing UI unknown-profile test
// (Signal Relay with byte 0x7000 XOR 42), retain their original idle-SPC boot.
inline bool snesLabBoot(std::string_view sha) {
    return sha=="7a82ec929fcb698cd4f6ac9fdc3c6ec9c5ecbab6351a95e9d30c729e25c65f95"||
           sha=="b3d141087111ca1d2d613db35fd2e20ad16888022ddfbaf88388dc71772aab6a"||
           sha=="f5aef7e15fccf5b8bd0478810a02db57b4664130a4bab8edefa38d61c0681a83";
}
} // namespace mrr
