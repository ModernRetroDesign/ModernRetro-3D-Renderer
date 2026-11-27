// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Emulator.hpp>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mrr::media {
// Ordered physical discs belonging to an explicitly authored game/revision.
// compatibility::DiscSet remains the existing descriptor/track closure of ONE disc.
struct GameDisc {
    std::string label, sha256, format = "cue";
    std::filesystem::path path; // Private local configuration, omitted from public projection.
};
struct GameSet {
    unsigned version = 1, current = 0;
    std::string id, label, system = "ps1", backend = "ares", region = "unknown";
    std::vector<GameDisc> discs;
};
void validate(const GameSet &);
// Identity excludes paths, display labels and current selection. Disc order,
// exact descriptor/member identities, console and backend remain bound.
std::string identity(const GameSet &);
std::string serialize(const GameSet &, bool privatePaths = false);
GameSet parse(std::string_view);
// Rehash actual local media before native insertion. No native execution/calls.
void verifyDisc(const GameSet &, unsigned index, const std::function<bool()> &cancelled = {});
struct DiscStatus {
    bool supported{}, trayOpen{};
    std::optional<GameSet> gameSet;
    std::string gameSetSha256, currentDiscSha256, restriction;
};
class IGameDiscMedia {
  public:
    virtual ~IGameDiscMedia() = default;
    virtual DiscStatus discStatus() const = 0;
    virtual EmulatorResult<> ejectDisc() = 0;
    virtual EmulatorResult<> insertDisc(unsigned, const std::function<bool()> &cancelled = {}) = 0;
    virtual std::string discDiagnostic() const = 0;
};
} // namespace mrr::media
