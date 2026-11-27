// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <cerrno>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#include <linux/fs.h>
#endif
#endif

namespace mrr::files {
namespace fs = std::filesystem;
PublicationError::PublicationError(const char *operation, const fs::path &source,
                                   const fs::path &destination, std::error_code code,
                                   bool published)
    : fs::filesystem_error(operation, source, destination, code), published_(published) {}
namespace {
[[noreturn]] void reject(const char *why, const fs::path &source, const fs::path &destination,
                        std::error_code code, bool published = false) {
    throw PublicationError(why, source, destination, code, published);
}
void pathSyntax(const fs::path &p, const fs::path &source, const fs::path &destination) {
    if (p.empty() || p.filename().empty() || p.native().find(fs::path::value_type{}) != p.native().npos)
        reject("publication path is invalid", source, destination,
               std::make_error_code(std::errc::invalid_argument));
    for (const auto &part : p.relative_path()) {
        bool invalid = part == "." || part == "..";
#ifdef _WIN32
        const auto &s = part.native();
        invalid = invalid || s.find(L':') != s.npos || (!s.empty() && (s.back() == L'.' || s.back() == L' '));
#endif
        if (invalid)
            reject("publication path has an unsafe component", source, destination,
                   std::make_error_code(std::errc::invalid_argument));
    }
}
fs::file_status entry(const fs::path &p, const fs::path &source, const fs::path &destination) {
    std::error_code ec;
    const auto status = fs::symlink_status(p, ec);
    if (ec && ec != std::errc::no_such_file_or_directory)
        reject("publication path inspection failed", source, destination, ec);
    bool alias = fs::is_symlink(status);
#ifdef _WIN32
    const auto attributes = GetFileAttributesW(p.c_str());
    alias = alias || (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT));
#endif
    if (alias)
        reject("publication link/reparse point rejected", source, destination,
               std::make_error_code(std::errc::too_many_symbolic_link_levels));
    return status;
}
void parents(const fs::path &p, const fs::path &source, const fs::path &destination) {
    auto at = p.root_path();
    for (const auto &part : p.parent_path().relative_path()) {
        at /= part;
        if (!fs::is_directory(entry(at, source, destination)))
            reject("publication parent is not an existing directory", source, destination,
                   std::make_error_code(std::errc::not_a_directory));
    }
}
} // namespace
void publishNewFile(const fs::path &source, const fs::path &destination) {
    pathSyntax(source, source, destination);
    pathSyntax(destination, source, destination);
    const auto from = fs::absolute(source);
    const auto to = fs::absolute(destination);
    parents(from, source, destination);
    parents(to, source, destination);
    if (!fs::is_regular_file(entry(from, source, destination)))
        reject("publication source is not a regular file", source, destination,
               std::make_error_code(std::errc::invalid_argument));
    std::error_code ec;
    const auto links = fs::hard_link_count(from, ec);
    if (ec)
        reject("publication source identity inspection failed", source, destination, ec);
    if (links != 1)
        reject("publication hard-link source rejected", source, destination,
               std::make_error_code(std::errc::too_many_links));
    if (fs::exists(entry(to, source, destination)))
        reject("publication destination already exists", source, destination,
               std::make_error_code(std::errc::file_exists));
#ifdef _WIN32
    // Deny write sharing while inspecting/committing an owned closed staging
    // file. Delete sharing permits the rename; no content is written here.
    const auto h = CreateFileW(from.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        reject("publication source open failed", source, destination,
               {int(GetLastError()), std::system_category()});
    BY_HANDLE_FILE_INFORMATION info{};
    const bool inspected = GetFileInformationByHandle(h, &info) != 0;
    const auto inspectionError = GetLastError();
    if (!inspected || (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) ||
        info.nNumberOfLinks != 1) {
        CloseHandle(h);
        reject("publication source identity rejected", source, destination,
               inspected ? std::make_error_code(std::errc::invalid_argument)
                         : std::error_code(int(inspectionError), std::system_category()));
    }
    // Neither REPLACE_EXISTING nor COPY_ALLOWED: the kernel arbitrates racing
    // destinations and rejects cross-volume moves. Never copy to a visible name.
    const bool moved = MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH) != 0;
    const auto error = GetLastError();
    CloseHandle(h);
    if (!moved)
        reject("publication MoveFileExW failed", source, destination,
               {int(error), std::system_category()});
#else
#if defined(__linux__) && defined(SYS_renameat2) && defined(RENAME_NOREPLACE)
    if (::syscall(SYS_renameat2, AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE) == 0)
        return;
    const auto error = errno;
    // Unsupported operation only. Permission, conflict, cross-device and other
    // failures are returned as-is; no permission retry or generic rename.
    if (error != ENOSYS && error != EOPNOTSUPP)
        reject("publication renameat2 failed", source, destination, {error, std::generic_category()});
#endif
    // Retain the existing POSIX atomic no-replace implementation where the
    // stronger consuming rename is unavailable. link() never overwrites to.
    if (::link(from.c_str(), to.c_str()) != 0)
        reject("publication link failed", source, destination, {errno, std::generic_category()});
    if (::unlink(from.c_str()) != 0)
        reject("publication committed; staging unlink failed", source, destination,
               {errno, std::generic_category()}, true);
#endif
}
} // namespace mrr::files
