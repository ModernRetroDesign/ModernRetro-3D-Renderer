// SPDX-License-Identifier: MIT
#pragma once
#include <filesystem>

namespace mrr::files {
// A post-commit cleanup error must not be mistaken for a failed commit or retried.
class PublicationError : public std::filesystem::filesystem_error {
    bool published_;
  public:
    PublicationError(const char *operation, const std::filesystem::path &source,
                     const std::filesystem::path &destination, std::error_code code,
                     bool published = false);
    bool published() const noexcept { return published_; }
};

// Publish an owned, fully written, closed, validated regular staging file on the
// same filesystem. Destination creation is exclusive: an existing entry is never
// replaced, including a racing writer's entry. Success consumes source. Failure
// before commit leaves source for caller-owned cleanup. POSIX link/unlink fallback
// can leave both names after interruption; a cleanup error reports published().
// Parents must already exist and must not be links/reparse points. Source must
// have exactly one hard link. Callers retain confinement, content/hash/schema,
// ownership and staging cleanup duties, and must exclude concurrent mutation of
// their staging files/ancestors. No physical power-loss durability is promised.
void publishNewFile(const std::filesystem::path &source,
                    const std::filesystem::path &destination);
} // namespace mrr::files
