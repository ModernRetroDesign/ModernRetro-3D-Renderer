// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/PersistentMedia.hpp>
namespace mrr {
struct ProgressStorageCheck {
    bool directoryWritable{}, primaryReadOnly{};
    std::optional<std::uintmax_t> availableBytes;
    std::string diagnostic;
};
// Explicit private file operations. Import/restore acquire the same native
// store lease, so mounted devices must be unloaded or safely detached first.
// A bundle contains one unchanged native file plus an identity/checksum sidecar.
void exportProgressFiles(const ProgressDevice &, const std::filesystem::path &newDirectory);
ProgressDevice importProgressFiles(const ProgressDevice &, const std::filesystem::path &bundleDirectory);
ProgressDevice importUnidentifiedProgress(const ProgressDevice &, const std::filesystem::path &rawFile,
                                          bool userConfirmedExactGame);
ProgressDevice restoreProgressBackup(const ProgressDevice &, std::string_view name);
ProgressStorageCheck checkProgressStorage(const ProgressDevice &);
// Read only the exact game's private device declarations, including named
// profiles. No recursive library scan, raw-size guessing or emulator execution.
std::vector<ProgressDevice> discoverProgressFiles(const std::filesystem::path &privateRoot,
                                                  std::string_view backend, std::string_view system,
                                                  std::string_view gameSha256);
ProgressDevice inspectOfflineProgress(const ProgressDevice &expected);
} // namespace mrr
