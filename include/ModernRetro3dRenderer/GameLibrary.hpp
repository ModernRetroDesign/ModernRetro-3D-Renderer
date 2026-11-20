// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <atomic>

namespace mrr::compatibility
{
// Local configuration belongs to the compatibility subsystem. Paths are only
// persisted in the explicitly private catalog, never the sanitized projection.
struct LibraryOptions
{
    std::filesystem::path root, profiles;
    bool recursive = true;
    unsigned maximumFiles = 12000, maximumPerSystem = 5;
    std::uint64_t maximumFileBytes = 4ULL * 1024 * 1024 * 1024;
};
struct LibraryEntry
{
    std::string id, system, title, headerTitle, region, revision, sha256, format, backend, profile;
    std::string status = "not-tested", duplicateOf, revisionGroup;
    std::filesystem::path path;
    std::vector<std::filesystem::path> members;
    std::vector<std::string> issues;
    std::uint64_t bytes{};
    bool available = true, executable{}, member{};
};
struct LibraryCatalog
{
    std::filesystem::path root;
    std::vector<LibraryEntry> entries;
    unsigned files{}, hashed{}, duplicates{};
    bool cancelled{}, truncated{};
    std::vector<std::string> issues;
    std::string serialize(bool privatePaths = false) const;
    static LibraryCatalog parse(std::string_view);
};
std::string fileSha256(const std::filesystem::path &, std::uint64_t maximum,
                       const std::function<bool()> &cancelled = {});
struct DiscSet
{
    std::string sha256;
    std::vector<std::filesystem::path> members;
    std::uint64_t bytes{};
};
DiscSet inspectCue(const std::filesystem::path &, const std::function<bool()> &cancelled = {});
LibraryCatalog discoverLibrary(const LibraryOptions &, const std::function<bool()> &cancelled = {},
                               const std::function<void(unsigned)> &progress = {});
void retainMissing(LibraryCatalog &, const LibraryCatalog &previous);
std::vector<std::size_t> selectLibraryGames(const LibraryCatalog &, std::span<const std::string> systems,
                                            unsigned maximumPerSystem);
Manifest libraryScenario(const LibraryEntry &, unsigned warmup = 600, unsigned repeat = 2);
} // namespace mrr::compatibility
