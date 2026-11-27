// SPDX-License-Identifier: MIT
#include "PrivateSaveStore.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <windows.h>

namespace mrr {
namespace {
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~Handle() {
        if (value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
    }
};
void demand(bool condition, const char *text) {
    if (!condition)
        throw std::runtime_error(text);
}
void privateDirectory(const std::filesystem::path &directory) {
    auto path = directory.root_path();
    for (const auto &part : directory.relative_path()) {
        path /= part;
        std::error_code ec;
        std::filesystem::create_directory(path, ec);
        const auto attr = GetFileAttributesW(path.c_str());
        demand(attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) &&
                   !(attr & FILE_ATTRIBUTE_REPARSE_POINT),
               "Private save directory unavailable or linked; no save was overwritten");
    }
}
std::optional<std::vector<std::uint8_t>> readFile(const std::filesystem::path &file, std::size_t expected,
                                                  bool recovery = false) {
    Handle h;
    h.value = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                          FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h.value == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_FILE_NOT_FOUND)
            return {};
        throw std::runtime_error("Private save could not be read; file was not changed");
    }
    BY_HANDLE_FILE_INFORMATION info{};
    LARGE_INTEGER size{};
    demand(GetFileInformationByHandle(h.value, &info) && info.nNumberOfLinks == 1 &&
               !(info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)),
           "Linked/non-file save rejected; file was not changed");
    demand(GetFileSizeEx(h.value, &size) && (recovery ? size.QuadPart >= 0 && size.QuadPart <= 4 * 1024 * 1024
                                                      : size.QuadPart == static_cast<LONGLONG>(expected)),
           "Private save size differs from cartridge device; file was not changed");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size.QuadPart));
    DWORD count{};
    demand(ReadFile(h.value, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) &&
               count == bytes.size(),
           "Private save read failed; file was not changed");
    return bytes;
}
void writeNew(const std::filesystem::path &file, std::span<const std::uint8_t> bytes) {
    Handle h;
    h.value =
        CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    demand(h.value != INVALID_HANDLE_VALUE,
           "Private save staging file could not be created; current save retained");
    DWORD count{};
    if (!(WriteFile(h.value, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) &&
          count == bytes.size() && FlushFileBuffers(h.value))) {
        CloseHandle(h.value);
        h.value = INVALID_HANDLE_VALUE;
        DeleteFileW(file.c_str());
        throw std::runtime_error("Private save write/flush failed; current save retained");
    }
}
std::string uniqueSuffix() {
    return std::to_string(GetCurrentProcessId()) + "-" +
           std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
}
} // namespace
struct PrivateSaveStore::State {
    std::filesystem::path directory, file, root;
    std::string backend, system, sha, device;
    std::size_t size{};
    Handle lease;
    std::optional<std::vector<std::uint8_t>> baseline;
    std::optional<std::filesystem::file_time_type> lastCheckpoint;
    bool recovery{};
    std::function<void(std::string_view)> observer;
    void observe(std::string_view phase) const {
        if (observer)
            observer(phase);
    }
};
PrivateSaveStore::PrivateSaveStore(const std::filesystem::path &root, std::string_view system,
                                   std::string_view sha, std::string_view device, std::size_t size,
                                   ProgressOpen mode)
    : PrivateSaveStore(root, "ares", system, sha, device, size, mode) {}
PrivateSaveStore::PrivateSaveStore(const std::filesystem::path &root, std::string_view backend,
                                   std::string_view system, std::string_view sha, std::string_view device,
                                   std::size_t size, ProgressOpen mode)
    : state_(std::make_unique<State>()) {
    const bool ares = backend == "ares" &&
                      (system == "snes" || system == "n64" || system == "nes" || system == "master-system" ||
                       system == "mega-drive" || system == "gba" || system == "ps1");
    const bool sameboy = backend == "sameboy" && (system == "gameboy" || system == "gameboy-color");
    demand((ares || sameboy) && !root.empty() && sha.size() == 64 &&
               std::all_of(sha.begin(), sha.end(),
                           [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }),
           "Unsupported private save identity");
    const bool cartridge = ares && system != "ps1" &&
                           (device == "save.ram" || device == "save.eeprom" || device == "save.flash");
    const bool card =
        ares && system == "ps1" && (device == "card-1.mcd" || device == "card-2.mcd") && size == 128 * 1024;
    demand((cartridge || card || (sameboy && device == "battery.sav")) && size && size <= 132 * 1024,
           "Unsupported private save device");
    auto &s = *state_;
    demand(mode == ProgressOpen::normal || mode == ProgressOpen::recovery,
           "Unknown private progress open mode");
    s.recovery = mode == ProgressOpen::recovery;
    s.backend = backend;
    s.system = system;
    s.sha = sha;
    s.device = device;
    s.root = std::filesystem::absolute(root).lexically_normal();
    s.directory = (s.root / backend / system / sha).lexically_normal();
    s.file = s.directory / device;
    s.size = size;
    privateDirectory(s.directory);
    const auto lockFile = s.directory / (card ? ".mrr-save-lock-" + std::string(device) : ".mrr-save-lock");
    const auto attr = GetFileAttributesW(lockFile.c_str());
    demand(attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_REPARSE_POINT),
           "Linked save lock rejected");
    s.lease.value = CreateFileW(
        lockFile.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
        FILE_ATTRIBUTE_HIDDEN | FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    demand(s.lease.value != INVALID_HANDLE_VALUE,
           "Private save is in use or unavailable; a second writer was not opened");
    const auto ignore = s.directory / ".gitignore";
    if (GetFileAttributesW(ignore.c_str()) == INVALID_FILE_ATTRIBUTES) {
        const std::uint8_t text[]{'*', '\n'};
        writeNew(ignore, text);
    }
    // Immutable host-side device identity for offline management after a failed
    // normal load. It declares the native-provided device size, never game RAM
    // contents, and does not convert or replace an existing raw save.
    const auto identityFile=s.directory/(s.device+".progress-device.json");
    const std::string identity="{\"format\":\"mrr-private-progress-device\",\"version\":1,\"backend\":\""+
        s.backend+"\",\"system\":\""+s.system+"\",\"gameSha256\":\""+s.sha+"\",\"device\":\""+
        s.device+"\",\"bytes\":"+std::to_string(s.size)+"}\n";
    const std::vector<std::uint8_t> identityBytes(identity.begin(),identity.end());
    if(const auto previous=readFile(identityFile,0,true)){
        demand(*previous==identityBytes,"Private device identity metadata differs; payload was not changed");
    }else{
        const auto staged=s.directory/(s.device+".metadata-tmp-"+uniqueSuffix());
        struct Cleanup {std::filesystem::path path;~Cleanup(){DeleteFileW(path.c_str());}} cleanup{staged};
        writeNew(staged,identityBytes);
        demand(readFile(staged,identityBytes.size())==std::optional(identityBytes),"Private device metadata verification failed");
        demand(MoveFileExW(staged.c_str(),identityFile.c_str(),MOVEFILE_WRITE_THROUGH)!=0,
            "Private device metadata publication failed; payload was not changed");
    }
    s.baseline = readFile(s.file, s.size, s.recovery);
    if(s.baseline&&s.baseline->size()==s.size)s.lastCheckpoint=std::filesystem::last_write_time(s.file);
}
PrivateSaveStore::~PrivateSaveStore() = default;
const std::filesystem::path &PrivateSaveStore::directory() const noexcept { return state_->directory; }
std::size_t PrivateSaveStore::size() const noexcept { return state_->size; }
std::optional<std::vector<std::uint8_t>> PrivateSaveStore::read() {
    auto &s = *state_;
    s.baseline = readFile(s.file, s.size);
    s.lastCheckpoint=s.baseline?std::optional(std::filesystem::last_write_time(s.file)):std::nullopt;
    return s.baseline;
}
void PrivateSaveStore::commit(std::span<const std::uint8_t> bytes) {
    auto &s = *state_;
    demand(bytes.size() == s.size, "Native save export size differs from cartridge; current save retained");
    privateDirectory(s.directory);
    const auto current = readFile(s.file, s.size, s.recovery);
    demand(current == s.baseline,
           "Private save changed outside this session; external file was not overwritten");
    if (current && current->size() == bytes.size() &&
        std::equal(bytes.begin(), bytes.end(), current->begin()))
        return;
    s.observe("before-save-stage");
    const auto suffix = uniqueSuffix();
    const auto temporary = s.directory / (s.file.filename().string() + ".save-tmp-" + suffix);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { DeleteFileW(path.c_str()); }
    } cleanup{temporary};
    writeNew(temporary, bytes);
    const auto verified = readFile(temporary, s.size);
    demand(verified && std::equal(bytes.begin(), bytes.end(), verified->begin()),
           "Staged private save verification failed; current save retained");
    s.observe("save-staged");
    if (current) {
        const auto backup = s.directory / (s.file.filename().string() + ".save-backup-" + suffix);
        writeNew(backup, *current);
        demand(readFile(backup, current->size()) == current,
               "Previous private payload backup verification failed; current save retained");
        s.observe("backup-published");
    }
    s.observe("before-save-publish");
    demand(MoveFileExW(temporary.c_str(), s.file.c_str(),
                       MOVEFILE_WRITE_THROUGH | (current ? MOVEFILE_REPLACE_EXISTING : 0)),
           "Atomic private save replacement failed; previous save retained");
    s.baseline = std::vector<std::uint8_t>(bytes.begin(), bytes.end());
    s.recovery = false;
    s.lastCheckpoint=std::filesystem::last_write_time(s.file);
    s.observe("save-published");
}
void PrivateSaveStore::observeTransactions(std::function<void(std::string_view)> observer) {
    state_->observer = std::move(observer);
}
ProgressDevice PrivateSaveStore::metadata() const {
    const auto &s = *state_;
    ProgressDevice result;
    result.backend = s.backend;
    result.system = s.system;
    result.gameSha256 = s.sha;
    result.device = s.device;
    result.bytes = s.size;
    result.path = s.file;
    result.root = s.root;
    result.ownership = "Private game progress; excluded from remaster packages";
    result.kind = s.device == "save.eeprom"       ? ProgressKind::eeprom
                  : s.device == "save.flash"      ? ProgressKind::flash
                  : s.device.starts_with("card-") ? ProgressKind::memoryCard
                  : s.device == "battery.sav"     ? ProgressKind::battery
                                                  : ProgressKind::sram;
    result.format = result.kind == ProgressKind::battery      ? "SameBoy native battery buffer"
                    : result.kind == ProgressKind::memoryCard ? "Raw PlayStation memory card"
                                                              : "Raw native cartridge device";
    result.persistenceActive = !s.recovery;
    result.initialized = s.baseline && s.baseline->size() == s.size;
    if (s.recovery)
        result.warnings.push_back("Explicit offline recovery session; normal native loading remains blocked "
                                  "for an invalid current size");
    result.lastCheckpoint = s.lastCheckpoint;
    try{
        if(readFile(s.file,s.size,s.recovery)!=s.baseline){result.initialized=false;
            result.warnings.push_back("Private file changed outside this session; saving will refuse to overwrite it");}
    }catch(const std::exception&e){result.initialized=false;result.warnings.push_back(e.what());}
    const auto prefix = s.device + ".save-backup-";
    for (const auto &entry : std::filesystem::directory_iterator(s.directory)) {
        const auto name = entry.path().filename().string();
        if (name.starts_with(prefix))
            result.backups.push_back(name);
    }
    std::ranges::sort(result.backups);
    result.warnings.push_back(
        "Size validation does not establish game-level integrity or ownership of an imported raw payload");
    return result;
}
std::string PrivateSaveStore::backup() {
    auto &s = *state_;
    privateDirectory(s.directory);
    const auto current = readFile(s.file, s.size);
    demand(current && current == s.baseline, "No unchanged committed private save is available to back up");
    const auto name = s.device + ".save-backup-" + uniqueSuffix();
    writeNew(s.directory / name, *current);
    demand(readFile(s.directory / name, s.size) == current, "Private backup verification failed");
    return name;
}
void PrivateSaveStore::restoreBackup(std::string_view name) {
    auto &s = *state_;
    const std::string token(name);
    demand(token.starts_with(s.device + ".save-backup-") &&
               token.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") ==
                   std::string::npos,
           "Backup identity/path rejected; current save retained");
    privateDirectory(s.directory);
    const auto bytes = readFile(s.directory / token, s.size);
    demand(bool(bytes), "Private backup unavailable; current save retained");
    commit(*bytes);
}
} // namespace mrr
