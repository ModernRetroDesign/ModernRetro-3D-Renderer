// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>
struct SnesMediaInfo {
    std::vector<std::uint8_t> rom;
    std::string manifest,board,region;
    unsigned ramBytes{};
};
std::optional<SnesMediaInfo> analyzeSnesMedia(std::span<const std::uint8_t>);
std::string_view snesBoards();
