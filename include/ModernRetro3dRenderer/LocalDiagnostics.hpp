// SPDX-License-Identifier: MIT
#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>

namespace mrr::diagnostics {
enum class Stage { startup, interfaceReady, projectReview, recording, shutdown };
enum class Error { none, settingsUnavailable, publicationFailed, recordingFailed, rendererFailed, journalUnavailable };
enum class Outcome { active, clean, unclean, unavailable, noPrevious };
enum class Build { unverified, release, debug };
// No arbitrary text, paths, media identity, file contents or free-form logs.
struct Summary {
    std::string buildSha256; // Exactly 64 lower-case hex characters.
    std::string applicationVersion; // Explicit compiled application version required.
    Build configuration=Build::unverified;
    std::uint32_t gpuVendor{},gpuDevice{},vulkanApi{};
    bool validation{},hdrEnabled{};
    Stage stage=Stage::startup;
    Error error=Error::none;
};
struct Preview {
    std::string document,sha256; // Exact bytes reviewed; no collection at commit time.
};
Preview preview(const Summary&,Outcome prior=Outcome::unavailable);
void validatePreview(const Preview&);
void exportReviewed(const Preview&,std::string_view approvedSha256,const std::filesystem::path& newDestination);
// One app-owned local journal under an exclusive lease. At most 32 immutable
// session-start records plus clean-exit records; no automatic deletion. A stale
// start without a clean record indicates an unclean exit, never its cause.
class Session {
public:
    explicit Session(std::filesystem::path privateRoot);
    ~Session(); // Does not claim clean exit; call finish only after normal completion.
    Session(const Session&)=delete;
    Outcome previous() const noexcept;
    bool capacityAvailable() const noexcept;
    void finish();
private:
    struct State;
    std::unique_ptr<State> state_;
};
}
