// SPDX-License-Identifier: MIT
#include "../project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/GameProgressFiles.hpp>
#include <ModernRetro3dRenderer/Ps1MemoryCard.hpp>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace mrr {
namespace {
void demand(bool b, std::string_view why) {
    if (!b)
        throw std::runtime_error("Game progress: " + std::string(why));
}
std::filesystem::path primary(const ProgressDevice &d) {
    demand(!d.root.empty() && d.bytes > 0 && d.bytes <= 132 * 1024, "invalid device size/root");
    demand(project::digest(d.gameSha256), "invalid game identity");
    project::identifier(d.backend);
    project::identifier(d.system);
    const auto relative = d.backend + "/" + d.system + "/" + d.gameSha256 + "/" + d.device;
    auto p = project::confined(d.root, relative);
    demand(std::filesystem::absolute(d.path).lexically_normal() == p, "device path/identity mismatch");
    return p;
}
std::string payload(const ProgressDevice &d, const std::filesystem::path &p) {
    const auto absolute = std::filesystem::absolute(p);
    project::safeRoot(absolute.parent_path());
    const auto bytes = project::readFile(
        project::confined(absolute.parent_path(), absolute.filename().generic_string()), d.bytes);
    demand(bytes.size() == d.bytes, "raw payload size differs from device; existing progress retained");
    if (d.kind == ProgressKind::memoryCard)
        demand(media::validPs1RawCard({reinterpret_cast<const std::uint8_t *>(bytes.data()), bytes.size()}),
               "invalid raw card structure; existing progress retained");
    return bytes;
}
std::span<const std::uint8_t> raw(std::string_view b) {
    return {reinterpret_cast<const std::uint8_t *>(b.data()), b.size()};
}
ProgressDevice commit(const ProgressDevice &d, std::string_view bytes) {
    static_cast<void>(primary(d));
    PrivateSaveStore store(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes,
                           ProgressOpen::recovery);
    store.commit(raw(bytes));
    auto result = store.metadata();
    result.profile = d.profile;
    return result;
}
} // namespace
void exportProgressFiles(const ProgressDevice &d, const std::filesystem::path &directory) {
    const auto bytes = payload(d, primary(d));
    const auto destination = std::filesystem::absolute(directory);
    project::safeRoot(destination.parent_path());
    const auto target = project::confined(destination.parent_path(), destination.filename().generic_string());
    demand(!std::filesystem::exists(target), "export directory already exists; choose a new directory");
    const auto stageName = "mrr-progress-stage-" + project::token();
    const auto stage = project::confined(destination.parent_path(), stageName);
    demand(std::filesystem::create_directory(stage), "cannot create owned export staging directory");
    struct Cleanup {
        std::filesystem::path stage;
        std::string device;
        ~Cleanup() {
            std::error_code ec;
            for (const auto &name : {device, std::string("progress.json")}) {
                try {
                    project::removeOwnedFile(stage, name);
                } catch (...) {
                }
            }
            std::filesystem::remove(stage, ec);
        }
    } cleanup{stage, d.device};
    project::writeNew(project::confined(stage, d.device), bytes);
    project::Json metadata = {
        {"format", "mrr-private-progress-export"},
        {"version", 1},
        {"backend", d.backend},
        {"system", d.system},
        {"gameSha256", d.gameSha256},
        {"device", d.device},
        {"profile", d.profile},
        {"bytes", bytes.size()},
        {"payloadSha256", project::sha256(bytes)},
        {"purpose", "Private native game progress; not a machine state or remaster asset"}};
    project::writeNew(project::confined(stage, "progress.json"), metadata.dump(2));
    demand(project::readFile(project::confined(stage, d.device), d.bytes) == bytes,
           "export verification failed");
    demand(MoveFileExW(stage.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH) != 0,
           "export publication failed; existing destination retained");
}
ProgressDevice importProgressFiles(const ProgressDevice &d, const std::filesystem::path &directory) {
    project::safeRoot(directory);
    auto doc = project::readFile(project::confined(directory, "progress.json"), 16384);
    const auto j = project::Json::parse(doc, [](int depth, project::Json::parse_event_t, project::Json &) {
        demand(depth <= 8, "invalid export metadata nesting");
        return true;
    });
    demand(j.at("format") == "mrr-private-progress-export" && j.at("version").is_number_integer() &&
               j.at("version") == 1,
           "unsupported export metadata");
    demand(j.at("backend") == d.backend && j.at("system") == d.system && j.at("gameSha256") == d.gameSha256 &&
               j.at("device") == d.device && j.at("bytes").is_number_integer() && j.at("bytes") == d.bytes,
           "export belongs to another game/backend/device; existing progress retained");
    const auto bytes = payload(d, project::confined(directory, d.device));
    demand(j.at("payloadSha256") == project::sha256(bytes),
           "export payload checksum differs; existing progress retained");
    return commit(d, bytes);
}
ProgressDevice importUnidentifiedProgress(const ProgressDevice &d, const std::filesystem::path &file,
                                          bool confirmed) {
    demand(confirmed, "raw files have no generic game identity; explicit exact-game confirmation required");
    const auto bytes = payload(d, file);
    return commit(d, bytes);
}
ProgressDevice restoreProgressBackup(const ProgressDevice &d, std::string_view name) {
    static_cast<void>(primary(d));
    demand(name.starts_with(d.device + ".save-backup-") &&
               name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") ==
                   std::string_view::npos,
           "invalid backup identity");
    static_cast<void>(payload(d, project::confined(d.path.parent_path(), name)));
    PrivateSaveStore store(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes,
                           ProgressOpen::recovery);
    store.restoreBackup(name);
    auto result = store.metadata();
    result.profile = d.profile;
    return result;
}
ProgressStorageCheck checkProgressStorage(const ProgressDevice &d) {
    ProgressStorageCheck result;
    try {
        const auto p = primary(d);
        const auto attributes = GetFileAttributesW(p.c_str());
        result.primaryReadOnly =
            attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY);
        const auto space = std::filesystem::space(p.parent_path());
        result.availableBytes = space.available;
        const auto name = "mrr-progress-probe-" + project::token();
        const auto probe = project::confined(p.parent_path(), name);
        project::writeNew(probe, "");
        project::removeOwnedFile(p.parent_path(), name);
        result.directoryWritable = true;
        result.diagnostic =
            result.primaryReadOnly
                ? "Existing payload is read-only; replacement will be refused"
                : "Directory write/flush probe passed; future IO or device failures can still occur";
    } catch (const std::exception &e) {
        result.diagnostic = e.what();
    }
    return result;
}
std::vector<ProgressDevice> discoverProgressFiles(const std::filesystem::path &root, std::string_view backend,
                                                  std::string_view system, std::string_view sha) {
    project::identifier(backend);
    project::identifier(system);
    demand(project::digest(sha), "invalid inventory game identity");
    std::vector<ProgressDevice> result;
    if (root.empty() || !std::filesystem::exists(root))
        return result;
    project::safeRoot(root);
    auto scope = [&](const std::filesystem::path &base, const std::string &profile) {
        const auto directory = base / backend / system / sha;
        if (!std::filesystem::exists(directory))
            return;
        project::safeRoot(directory);
        unsigned entries{};
        for (const auto &entry : std::filesystem::directory_iterator(directory)) {
            demand(++entries <= 4096, "private device directory has too many entries to inspect safely");
            const auto name = entry.path().filename().generic_string();
            if (!name.ends_with(".progress-device.json"))
                continue;
            auto text = project::readFile(project::confined(directory, name), 4096);
            auto j = project::Json::parse(text, [](int depth, project::Json::parse_event_t, project::Json &) {
                demand(depth <= 4, "invalid device declaration nesting");
                return true;
            });
            demand(j.at("format") == "mrr-private-progress-device" && j.at("version").is_number_integer() &&
                       j.at("version") == 1,
                   "unsupported private device declaration");
            demand(j.at("backend").get<std::string>() == backend &&
                       j.at("system").get<std::string>() == system &&
                       j.at("gameSha256").get<std::string>() == sha,
                   "private device declaration identity differs from its directory");
            demand(j.at("bytes").is_number_unsigned(), "invalid private device size");
            const auto bytes = j.at("bytes").get<std::uint64_t>();
            demand(bytes > 0 && bytes <= 132 * 1024, "private device size outside supported range");
            const std::string device = j.at("device");
            demand(name == device + ".progress-device.json",
                   "private device filename differs from declaration");
            ProgressDevice d;
            d.backend = backend;
            d.system = system;
            d.gameSha256 = sha;
            d.device = device;
            d.bytes = std::size_t(bytes);
            d.root = std::filesystem::canonical(base);
            d.path = project::confined(directory, device);
            d.profile = profile;
            result.push_back(std::move(d));
            demand(result.size() <= 256, "too many private device declarations");
        }
    };
    scope(root, "default");
    const auto profiles = root / "profiles";
    if (std::filesystem::exists(profiles)) {
        project::safeRoot(profiles);
        unsigned count{};
        for (const auto &entry : std::filesystem::directory_iterator(profiles)) {
            demand(++count <= 256, "too many private profile entries");
            const auto name = entry.path().filename().generic_string();
            if (validProgressProfile(name) && std::filesystem::is_directory(entry)) {
                project::safeRoot(entry.path());
                scope(entry.path(), name);
            }
        }
    }
    return result;
}
ProgressDevice inspectOfflineProgress(const ProgressDevice &expected) {
    static_cast<void>(primary(expected));
    PrivateSaveStore store(expected.root, expected.backend, expected.system, expected.gameSha256,
                           expected.device, expected.bytes, ProgressOpen::recovery);
    auto d = store.metadata();
    d.profile = expected.profile;
    d.persistenceActive = false;
    if (d.initialized) {
        try {
            static_cast<void>(payload(d, d.path));
        } catch (const std::exception &e) {
            d.initialized = false;
            d.warnings.push_back(e.what());
        }
    }
    return d;
}
} // namespace mrr
