// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <span>

// Exact owned fixture contract: eight 24x32 solid rectangles at y=64; their
// centers show the low eight counter bits. This is not a retail visual decoder.
inline bool ps1ProgressImage(std::span<const std::uint8_t> rgba, unsigned width, unsigned height,
                             unsigned counter) {
    if (width != 320 || height != 240 || rgba.size() != std::size_t(width) * height * 4)
        return false;
    for (unsigned bit = 0; bit < 8; ++bit) {
        const auto at = (80 * width + 28 + bit * 36) * 4;
        const unsigned sum = unsigned(rgba[at]) + rgba[at + 1] + rgba[at + 2];
        if ((sum > 500) != bool(counter & (1U << bit)))
            return false;
    }
    return true;
}
