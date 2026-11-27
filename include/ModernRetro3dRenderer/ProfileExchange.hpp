// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ProfileWorkbench.hpp>

namespace mrr::authoring {
struct Attribution {
    std::string author, license, source, attribution;
    bool redistributionAllowed{}, originalReplacement{};
};
struct QualityEvidence {
    std::string lastVerification,backendVersion,backendCommit,backendBinaryDigest,gameRevision,visualRevision;
    std::vector<std::string> modes,scenes,objects,animations,missingAssets,scenarios;
};
// Uncompressed data only: no executable plugins, scripts or external extractor.
struct ProfilePackage {
    std::string id, visual, quality="draft", limitations;
    Attribution provenance;
    std::vector<std::string> testReferences;
    std::map<std::string,std::string> files;
    std::map<std::string,Attribution> assetRights;
    QualityEvidence evidence;
};
// Attaches a bounded passing-report claim for this exact game/profile pair.
// The package/import boundary always retains localVerification=false.
void attachQualityClaim(ProfilePackage&,const compatibility::Report&);
ProfilePackage collectPackage(ProfileManager&,std::string_view visual,Attribution,
                              const std::map<std::string,Attribution>& assetRights={});
std::string serializePackage(const ProfilePackage&);
ProfilePackage collectSnapshot(ProfileManager&,std::string_view visual,std::string author);
ProfilePackage parsePackage(std::string_view);
// New isolated root only. Full profile/asset validation precedes publication;
// imported quality claims never confer local verification or activation.
void quarantinePackage(const std::filesystem::path& newRoot,const ProfilePackage&);
// Internal authoring publication primitive: canonical sibling directories,
// atomic no-replace rename, with linked/reparse ancestors rejected.
void publishNewRoot(const std::filesystem::path& staged,const std::filesystem::path& destination);
struct Revision {
    std::string id,parent,author,timestamp,validation="schema-validated";
    std::vector<std::string> testReferences,changed;
    ProfilePackage snapshot;
};
class RevisionStore {
  public:
    explicit RevisionStore(std::filesystem::path existingPrivateRoot);
    std::string head() const;
    Revision read(std::string_view id) const;
    Revision save(const ProfilePackage&,std::string author,std::string expectedHead,
                  std::vector<std::string> testReferences={});
    Revision restore(std::string_view id,std::string author,std::string expectedHead);
    std::vector<std::string> compare(std::string_view a,std::string_view b) const;
    void checkout(std::string_view id,const std::filesystem::path& newRoot) const;
  private:
    std::filesystem::path root_;
};
} // namespace mrr::authoring
