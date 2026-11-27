// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ProfileWorkbench.hpp>

namespace mrr::authoring {
struct MappingProposal {
    std::string role, source, evidence;
    analysis::Candidate candidate;
    bool ambiguous{};
};
struct DraftProfile {
    analysis::Context context;
    analysis::DecoderProgram program;
    analysis::AuthoringBundle bundle;
    std::string systemJson, metadataJson;
    std::vector<MappingProposal> proposals;
    std::map<std::string,std::string> supplementaryJson;
};
// No observation is classified as player/camera/animation merely because of its
// address, motion or name. Proposals remain separate from executable mappings.
DraftProfile bootstrap(ProfileManager&,analysis::Context,std::string id,std::string title,
                       std::string_view targetMode,std::span<const analysis::Candidate> candidates={});
// Creates a new standalone root; never merges into/overwrites verified profiles.
void saveDraft(const std::filesystem::path& outputRoot,const DraftProfile&);
} // namespace mrr::authoring
