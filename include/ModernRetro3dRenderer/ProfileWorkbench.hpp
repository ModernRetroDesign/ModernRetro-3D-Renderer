// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Compatibility.hpp>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>

namespace mrr::authoring {
enum class EvidenceState { missing, unsupported, inferred, observed, reviewed, verified, conflict };
std::string_view name(EvidenceState);
struct Capability {
    std::string key, evidence, nextAction;
    EvidenceState state=EvidenceState::missing;
};
struct Requirement {
    Capability capability;
    bool required=true, semantic=true;
    bool satisfied() const noexcept;
};
struct Readiness {
    std::string mode, scope;
    std::vector<Requirement> requirements;
    bool configured{}, verified{};
};
struct Inspection {
    std::string profile, visual, decoder, gameRevision, visualRevision;
    bool draft{}, modelOnly{}, scenarioVerified{}, replacementVerified{};
    std::vector<Capability> capabilities;
    std::vector<std::string> scenarios, limitations, visuals;
};
struct CoverageRow {
    compatibility::Game game;
    Inspection inspection;
    std::string classification="no-profile", error;
    bool identified{}, tested{};
    std::vector<Readiness> modes;
    std::vector<std::string> availableDrafts;
};
struct DraftLocation {
    std::filesystem::path root;
    analysis::Context context;
    std::string id,mode,error;
};
std::vector<DraftLocation> discoverDrafts(const std::filesystem::path&,unsigned maximum=4096);
// Fingerprints use the existing native-runner convention. They are revision
// checksums, not signatures or an authenticity/security mechanism.
std::string revisionChecksum(std::string_view);
std::string visualRevision(const PreparedProfile&);
Inspection inspectProfile(ProfileManager&, const compatibility::Game&,
                          std::span<const compatibility::Report> reports={},std::string_view requestedVisual={});
Readiness readiness(const Inspection&,std::string_view mode,std::string_view scope="gameplay");
std::vector<CoverageRow> inventory(const compatibility::Database&,ProfileManager&,
                                 std::span<const compatibility::Report> reports={},unsigned maximum=4096,
                                 const std::function<bool()>& cancelled={},
                                 const std::function<void(unsigned,unsigned)>& progress={},std::span<const DraftLocation> drafts={});
std::vector<CoverageRow> inventory(std::span<const compatibility::Game>,ProfileManager&,
                                 std::span<const compatibility::Report> reports={},unsigned maximum=4096,
                                 const std::function<bool()>& cancelled={},
                                 const std::function<void(unsigned,unsigned)>& progress={},std::span<const DraftLocation> drafts={});
std::string serializeInventory(std::span<const CoverageRow>,unsigned plannedRecords=0);
} // namespace mrr::authoring
