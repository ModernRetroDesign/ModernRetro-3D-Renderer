// SPDX-License-Identifier: MIT
#pragma once
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace mrr::ui {
enum class FileKind { game, project, firmware };
struct RecentFile {
    FileKind kind=FileKind::game;
    std::filesystem::path path,firmware;
    std::string backend,system,sha256;
    bool operator==(const RecentFile&)const=default;
};
// Local references only. Loading never probes a game/project path or searches a
// directory. Native identity/preflight is repeated when the user opens an entry.
void validateRecent(const RecentFile&);
void validateLocalReference(const std::filesystem::path&); // Text only; no IO.
void validateLocalSelection(const std::filesystem::path&); // Reject mapped remote drives before media IO.
std::string serializeRecent(const std::vector<RecentFile>&);
std::vector<RecentFile> parseRecent(std::string_view);
class RecentStore {
public:
    explicit RecentStore(std::filesystem::path existingInterfaceRoot);
    std::vector<RecentFile> load()const;
    void remember(const RecentFile&); // Merge under the existing exclusive lease.
private:
    std::filesystem::path root_;
};
}
