// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/GameProgressFiles.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <chrono>
#include <doctest/doctest.h>
#include <fstream>
using namespace mrr;
namespace {
struct Temp {
    std::filesystem::path parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::filesystem::path root =
        parent / ("mrr-owned-progress-files-" +
                  std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp() { REQUIRE(std::filesystem::create_directory(root)); }
    ~Temp() {
        std::error_code ec;
        if (root.parent_path() == parent &&
            root.filename().string().starts_with("mrr-owned-progress-files-") &&
            !std::filesystem::is_symlink(root, ec))
            std::filesystem::remove_all(root, ec);
    }
};
ProgressDevice seed(const std::filesystem::path &root, unsigned value) {
    PrivateSaveStore store(root, "snes", std::string(64, 'a'), "save.ram", 16);
    store.commit(std::vector<std::uint8_t>(16, std::uint8_t(value)));
    return store.metadata();
}
std::string read(const std::filesystem::path &p) { return project::readFile(p, 200000); }
} // namespace
TEST_CASE("explicit raw-native bundle export/import retains prior files and exact identities") {
    Temp temp;
    auto d = seed(temp.root, 1);
    auto bundle = temp.root / "explicit-export";
    exportProgressFiles(d, bundle);
    CHECK(read(bundle / "save.ram") == std::string(16, 1));
    auto metadata = project::Json::parse(read(bundle / "progress.json"));
    CHECK(metadata["gameSha256"] == d.gameSha256);
    CHECK_FALSE(metadata.contains("path"));
    CHECK_THROWS(exportProgressFiles(d, bundle));
    d = seed(temp.root, 2);
    auto restored = importProgressFiles(d, bundle);
    CHECK(read(d.path) == std::string(16, 1));
    REQUIRE_FALSE(restored.backups.empty());
    bool oldRetained = false;
    for (auto &b : restored.backups)
        oldRetained |= read(d.path.parent_path() / b) == std::string(16, 2);
    CHECK(oldRetained);
    metadata["gameSha256"] = std::string(64, 'b');
    std::ofstream(bundle / "progress.json", std::ios::binary | std::ios::trunc) << metadata.dump();
    CHECK_THROWS(importProgressFiles(d, bundle));
    CHECK(read(d.path) == std::string(16, 1));
    metadata["gameSha256"] = d.gameSha256;
    std::ofstream(bundle / "progress.json", std::ios::binary | std::ios::trunc) << metadata.dump();
    std::ofstream(bundle / "save.ram", std::ios::binary | std::ios::trunc) << std::string(16, 3);
    CHECK_THROWS(importProgressFiles(d, bundle));
    CHECK(read(d.path) == std::string(16, 1));
}
TEST_CASE("raw imports need confirmation and cannot change a mounted leased device") {
    Temp temp;
    auto d = seed(temp.root, 1);
    const auto raw = temp.root / "external.ram";
    std::ofstream(raw, std::ios::binary) << std::string(16, 4);
    CHECK_THROWS(importUnidentifiedProgress(d, raw, false));
    CHECK(read(d.path) == std::string(16, 1));
    {
        PrivateSaveStore mounted(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes);
        CHECK_THROWS(importUnidentifiedProgress(d, raw, true));
        CHECK(read(d.path) == std::string(16, 1));
    }
    auto imported = importUnidentifiedProgress(d, raw, true);
    CHECK(imported.initialized);
    CHECK(read(d.path) == std::string(16, 4));
    std::ofstream(raw, std::ios::binary | std::ios::trunc) << "wrong-size";
    CHECK_THROWS(importUnidentifiedProgress(d, raw, true));
    CHECK(read(d.path) == std::string(16, 4));
    auto wrong = d;
    wrong.path = raw;
    CHECK_THROWS(exportProgressFiles(wrong, temp.root / "wrong-path"));
}
TEST_CASE("explicit backup recovery retains a damaged primary and probes storage separately") {
    Temp temp;
    auto d = seed(temp.root, 1);
    std::string backup;
    {
        PrivateSaveStore store(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes);
        backup = store.backup();
    }
    std::ofstream(d.path, std::ios::binary | std::ios::trunc) << "damaged";
    auto restored = restoreProgressBackup(d, backup);
    CHECK(read(d.path) == std::string(16, 1));
    bool damageRetained = false;
    for (auto &b : restored.backups)
        damageRetained |= read(d.path.parent_path() / b) == "damaged";
    CHECK(damageRetained);
    CHECK_THROWS(restoreProgressBackup(d, "../outside"));
    auto check = checkProgressStorage(d);
    CHECK(check.directoryWritable);
    CHECK_FALSE(check.primaryReadOnly);
    CHECK(check.availableBytes.has_value());
    CHECK(read(d.path) == std::string(16, 1));
}
TEST_CASE("immutable native device declarations permit offline recovery after a failed load") {
    Temp temp;
    auto d = seed(temp.root, 1);
    std::string backup;
    {
        PrivateSaveStore store(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes);
        backup = store.backup();
    }
    const auto identity = d.path.parent_path() / (d.device + ".progress-device.json");
    auto metadata = project::Json::parse(read(identity));
    CHECK(metadata["bytes"] == 16);
    CHECK_FALSE(metadata.contains("path"));
    std::ofstream(d.path, std::ios::binary | std::ios::trunc) << "bad";
    CHECK_THROWS(PrivateSaveStore(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes));
    auto declarations = discoverProgressFiles(temp.root, "ares", "snes", d.gameSha256);
    REQUIRE(declarations.size() == 1);
    CHECK(declarations[0].bytes == 16);
    auto offline = inspectOfflineProgress(declarations[0]);
    CHECK_FALSE(offline.initialized);
    CHECK(std::ranges::find(offline.backups, backup) != offline.backups.end());
    auto recovered = restoreProgressBackup(offline, backup);
    CHECK(recovered.initialized);
    CHECK(read(d.path) == std::string(16, 1));
    auto named = seed(temp.root / "profiles" / "owned-secondary", 2);
    static_cast<void>(named);
    declarations = discoverProgressFiles(temp.root, "ares", "snes", d.gameSha256);
    CHECK(declarations.size() == 2);
    CHECK(std::ranges::any_of(declarations, [](const auto &v) { return v.profile == "owned-secondary"; }));
    const auto goodMetadata = read(identity);
    std::ofstream(identity, std::ios::binary | std::ios::trunc) << "wrong-device-declaration";
    CHECK_THROWS(PrivateSaveStore(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes));
    CHECK_THROWS(discoverProgressFiles(temp.root, "ares", "snes", d.gameSha256));
    CHECK(read(d.path) == std::string(16, 1));
    CHECK(read(identity) == "wrong-device-declaration");
    std::ofstream(identity, std::ios::binary | std::ios::trunc) << goodMetadata;
    CHECK_NOTHROW(PrivateSaveStore(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes));
}
TEST_CASE("an external file write cannot become a reported successful native checkpoint") {
    Temp temp;
    auto d = seed(temp.root, 1);
    PrivateSaveStore store(d.root, d.backend, d.system, d.gameSha256, d.device, d.bytes);
    const auto initial = store.metadata();
    REQUIRE(initial.lastCheckpoint.has_value());
    std::ofstream(d.path, std::ios::binary | std::ios::trunc) << std::string(16, 9);
    const auto changed = store.metadata();
    CHECK_FALSE(changed.initialized);
    CHECK(changed.lastCheckpoint == initial.lastCheckpoint);
    CHECK(std::ranges::any_of(
        changed.warnings, [](const auto &s) { return s.find("outside this session") != std::string::npos; }));
    CHECK_THROWS(store.commit(std::vector<std::uint8_t>(16, 1)));
    CHECK(read(d.path) == std::string(16, 9));
}
