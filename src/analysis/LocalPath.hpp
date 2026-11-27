// SPDX-License-Identifier: MIT
#pragma once
#include <filesystem>

namespace mrr::analysis::detail {
// Native encoding only, after caller confinement/alias validation. This is the
// same extended-path handling used by local JSON storage, not a policy change.
inline std::filesystem::path nativeLocalPath(const std::filesystem::path &path) {
#ifdef _WIN32
    auto absolute = std::filesystem::absolute(path);
    absolute.make_preferred();
    const auto text = absolute.native();
    if (text.starts_with(L"\\\\?\\")) return absolute;
    if (text.starts_with(L"\\\\"))
        return std::filesystem::path(std::wstring(L"\\\\?\\UNC\\") + text.substr(2));
    return std::filesystem::path(std::wstring(L"\\\\?\\") + text);
#else
    return path;
#endif
}
} // namespace mrr::analysis::detail
