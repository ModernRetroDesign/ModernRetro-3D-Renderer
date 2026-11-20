#pragma once
#include <ModernRetro3dRenderer/GameAnalysis.hpp>

namespace mrr::analysis {
struct Recording {
    Context context;
    std::string id, gameProfile, initialState = "unavailable";
    bool resetAnchored{};
    std::vector<Selection> selections;
    std::vector<Observation> frames;
    std::size_t byteBudget = 64 * 1024 * 1024;
    unsigned frameBudget = 4096;
    void append(Observation);
};
struct ExportPolicy {
    bool includeMemoryBytes = false;
    std::size_t fileBytes = 16 * 1024 * 1024;
};
std::string serializeRecording(const Recording &, ExportPolicy = {});
Recording parseRecording(std::string_view, const Limits & = {});
struct Comparison {
    bool equal{};
    unsigned compared{}, firstDifference{};
    std::vector<std::string> differences;
};
Comparison compareRecordings(const Recording &, const Recording &);
Comparison resetAndReplay(ICartridgeBackend &, const Context &current, const Recording &,
                          std::function<bool()> cancelled = {});
std::string serializeCandidates(std::span<const Candidate>);
std::vector<Candidate> parseCandidates(std::string_view);
// Relative JSON paths are confined to a canonical root. Atomic replacement
// rejects symlinks/hard links; failure preserves the last valid file.
void writeLocalJson(const std::filesystem::path &root, const std::filesystem::path &relative, std::string_view,
                    unsigned maximumNodes = 250000);
// Confined atomic diagnostic artifacts (.json/.md/.bmp), at most 16 MiB.
// JSON callers should use writeLocalJson for JSON syntax validation.
void writeLocalFile(const std::filesystem::path &root, const std::filesystem::path &relative, std::string_view bytes);
std::string readLocalJson(const std::filesystem::path &, std::size_t maximum = 16 * 1024 * 1024,
                          unsigned maximumNodes = 250000);
struct StudioImport {
    std::string originalJson, sessionId, system, romHash;
    std::vector<Candidate> candidates;
    std::vector<std::string> issues;
    bool synthetic{};
};
struct DomainMapping {
    std::string external, region;
    std::uint64_t externalBase{}, regionOffset{}, size{};
    std::optional<unsigned> bank;
    std::string externalBank;
};
StudioImport importStudio(std::string_view, std::span<const DomainMapping>, Context);
std::string exportStudio(const StudioImport &); // Lossless source/evidence round trip.
} // namespace mrr::analysis
