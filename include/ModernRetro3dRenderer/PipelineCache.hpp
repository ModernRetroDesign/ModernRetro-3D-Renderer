// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace mrr::render_cache {
// Project-owned Vulkan pipelines only. Never an emulator GPU/serialization cache.
struct Identity {
    std::string applicationBuild, rendererBuild, shaders, layout;
    std::uint32_t vendor{}, device{}, driver{}, api{};
    std::array<std::uint8_t, 16> uuid{};
    bool operator==(const Identity &) const = default;
};
struct Loaded {
    std::vector<std::uint8_t> data;
    std::string status = "missing", reason;
    bool previous{};
};
struct Written {
    bool saved{};
    std::uint64_t bytes{};
    std::string reason;
};
class Store {
  public:
    static constexpr std::uint64_t payloadLimit = 32ULL * 1024 * 1024;
    static constexpr std::uint64_t directoryLimit = 128ULL * 1024 * 1024;
    explicit Store(std::filesystem::path directory);
    Loaded load(const Identity &) const;
    Written save(const Identity &, std::span<const std::uint8_t>) const;
    Written clear() const;
    const std::filesystem::path &directory() const { return directory_; }
    static std::string key(const Identity &);

  private:
    std::filesystem::path directory_;
};
} // namespace mrr::render_cache
