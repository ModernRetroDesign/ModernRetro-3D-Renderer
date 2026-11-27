// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Emulator.hpp>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mrr {
enum class ProgressKind { sram, eeprom, flash, battery, memoryCard, rtc, accessory };
enum class ProgressOpen { normal, recovery }; // Explicit offline recovery, never normal native loading.
inline bool validProgressProfile(std::string_view value) noexcept {
    const auto alnum = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'); };
    return !value.empty() && value.size() <= 64 && alnum(value.front()) &&
           std::ranges::all_of(value, [&](char c) { return alnum(c) || c == '-' || c == '_'; });
}
struct ProgressDevice {
    std::string backend, system, gameSha256, device, format, ownership;
    ProgressKind kind{};
    std::size_t bytes{};
    std::filesystem::path path, root;
    std::string profile = "default";
    bool initialized{}, persistenceActive{};
    std::optional<std::filesystem::file_time_type> lastCheckpoint;
    std::vector<std::string> backups, warnings;
};
struct ProgressAttachment {
    std::string device, profile = "default";
    bool createNew{};
};
struct ProgressMediaCapabilities {
    bool backup{}, attach{}, detach{};
    std::string restriction;
};
// Optional advanced operations on the SAME backend/store that owns the live
// device. Unsupported hot-swaps stay unavailable; no parallel file manager.
class IGameProgressMedia {
  public:
    virtual ~IGameProgressMedia() = default;
    virtual ProgressMediaCapabilities progressMediaCapabilities() const = 0;
    virtual EmulatorResult<std::string> backupProgressDevice(std::string_view) = 0;
    virtual EmulatorResult<> attachProgressDevice(const ProgressAttachment &) {
        return EmulatorError::unsupported;
    }
    virtual EmulatorResult<> detachProgressDevice(std::string_view) { return EmulatorError::unsupported; }
};

// One private host-file transaction engine for every backend. It never reads or
// writes emulator memory. Raw native payloads carry no generic gameplay checksum.
class PrivateSaveStore {
  public:
    PrivateSaveStore(const std::filesystem::path &root, std::string_view system, std::string_view sha,
                     std::string_view device, std::size_t size, ProgressOpen mode = ProgressOpen::normal);
    PrivateSaveStore(const std::filesystem::path &root, std::string_view backend, std::string_view system,
                     std::string_view sha, std::string_view device, std::size_t size,
                     ProgressOpen mode = ProgressOpen::normal);
    ~PrivateSaveStore();
    PrivateSaveStore(const PrivateSaveStore &) = delete;
    std::optional<std::vector<std::uint8_t>> read();
    void commit(std::span<const std::uint8_t>);
    ProgressDevice metadata() const;
    std::string backup();
    void restoreBackup(std::string_view name);
    // Optional per-instance host IO diagnostics, outside native execution.
    // Tests can terminate a writer at a known durable publication boundary.
    void observeTransactions(std::function<void(std::string_view)>);
    const std::filesystem::path &directory() const noexcept;
    std::size_t size() const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
} // namespace mrr
