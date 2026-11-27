// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <span>

namespace mrr::media {
// Structural import validation only. The upstream peripheral creates blank
// cards; saved-game blocks and their game-specific checksums stay opaque.
inline bool validPs1RawCard(std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() != 128 * 1024 || bytes[0] != 'M' || bytes[1] != 'C')
        return false;
    for (unsigned frame = 0; frame < 16; ++frame) {
        std::uint8_t checksum{};
        for (unsigned at = 0; at < 127; ++at)
            checksum ^= bytes[frame * 128 + at];
        if (checksum != bytes[frame * 128 + 127])
            return false;
    }
    return true;
}
} // namespace mrr::media
