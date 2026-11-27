// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>
struct N64MediaInfo {
    std::vector<std::uint8_t> rom;
    std::string manifest,region,cic;
    unsigned eeprom{},sram{},flash{};
    bool rtc{};
};
// Metadata only. Uses the pinned MIA analyzer verbatim; no CPU/CIC implementation.
std::optional<N64MediaInfo> analyzeN64Media(std::span<const std::uint8_t> image);
