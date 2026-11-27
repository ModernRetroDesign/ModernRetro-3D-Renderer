// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/RemasterProject.hpp>
namespace mrr::project {
inline std::string consumerKind(const Component &c) {
    if (c.kind == "visual" || c.kind == "ui" || c.kind == "character" || c.kind == "material")
        return "visual";
    if (c.kind == "audio" || c.kind == "cinematic" || c.kind == "environment" || c.kind == "art")
        return c.kind;
    return {};
}
void publishNewFile(const Path &from, const Path &to);
void demand(bool, std::string_view);
void durableFile(const Path &);
std::string fileIdentity(const Path &);
void copyNew(const Path &, const Path &, std::uint64_t, const Operation &);
void writeNew(const Path &, std::string_view);
std::string token();
bool digest(std::string_view);
void identifier(std::string_view);
void semanticVersion(std::string_view);
void removeOwnedFile(const Path &root, std::string_view relative);
class Lease {
  public:
    explicit Lease(const Path &);
    ~Lease();
    Lease(const Lease &) = delete;

  private:
    std::intptr_t handle_ = -1;
};
} // namespace mrr::project
