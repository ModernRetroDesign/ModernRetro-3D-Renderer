// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
struct CartridgeProgressInfo {
    std::string name, mode, manufacturer;
    std::size_t size{};
    unsigned address{}, rsda{}, wsda{}, wscl{};
    bool enabled{}, mirror{}, dynamicEeprom{}, rtc{};
};
// Metadata only. Verbatim pinned MIA storage analyzers; no native execution,
// copy-protection patching, game/firmware writes or source instrumentation.
std::optional<CartridgeProgressInfo> genesisProgress(std::span<const std::uint8_t>);
std::optional<CartridgeProgressInfo> gbaProgress(std::span<const std::uint8_t>);
