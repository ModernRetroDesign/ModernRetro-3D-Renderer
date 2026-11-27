// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <ModernRetro3dRenderer/LaunchPreflight.hpp>
#include <algorithm>
#include <chrono>
#include <doctest/doctest.h>
#include <fstream>
namespace {
struct Files {
    std::filesystem::path parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::filesystem::path root =
        parent /
        ("mrr-owned-launch-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Files() { REQUIRE(std::filesystem::create_directory(root)); }
    ~Files() {
        std::error_code ec;
        if (root.parent_path() == parent && root.filename().string().starts_with("mrr-owned-launch-") &&
            !std::filesystem::is_symlink(root, ec))
            std::filesystem::remove_all(root, ec);
    }
    void write(std::string_view name, std::string_view bytes) {
        std::ofstream out(root / name, std::ios::binary);
        out.write(bytes.data(), bytes.size());
        REQUIRE(out.good());
    }
    std::filesystem::path nes() {
        std::string rom(16 + 16384 + 8192, '\0');
        rom.replace(0, 4, "NES\x1a", 4);
        rom[4] = rom[5] = 1;
        write("own.nes", rom);
        return root / "own.nes";
    }
    mrr::media::GameSet discs() {
        mrr::media::GameSet set;
        set.id = "owned";
        set.label = "Owned discs";
        for (const auto name : {"one", "two"}) {
            const std::string n = name;
            write(n + ".bin", std::string(2352 * 8, n[0]));
            write(n + ".cue", "FILE \"" + n + ".bin\" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n");
            const auto path = root / (n + ".cue");
            set.discs.push_back({n, mrr::compatibility::inspectCue(path).sha256, "cue", path});
        }
        return set;
    }
};
constexpr std::array<std::string_view, 5> systems{"nes-ntsc", "famicom", "nes-pal", "ps1", "n64"};
const std::array backends{mrr::CartridgeBackend{
    "ares", "ares", "v148", systems,
    mrr::CartridgeFormat::ines | mrr::CartridgeFormat::psxExecutable | mrr::CartridgeFormat::n64, nullptr}};
bool finding(const mrr::launch::Report &r, std::string_view code) {
    return std::ranges::any_of(r.findings, [&](const auto &f) { return f.code == code; });
}
} // namespace
TEST_CASE("unified inspection distinguishes actual identity, missing configuration and non-certification") {
    Files files;
    mrr::launch::Request request;
    request.content = files.root / "missing.nes";
    auto report = mrr::launch::preflight(request, backends);
    CHECK_FALSE(report.ok());
    CHECK(report.status == "MISSING_REQUIRED_MEDIA");
    request.content = files.nes();
    report = mrr::launch::preflight(request, backends);
    REQUIRE(report.ok());
    CHECK(report.backend == "ares");
    CHECK(report.system == "nes-ntsc");
    CHECK(report.sha256.size() == 64);
    CHECK(report.status == "READY_WITH_RESTRICTIONS");
    CHECK(finding(report, "not-certificate"));
    CHECK(finding(report, "capability-scope"));
    const auto json = mrr::project::Json::parse(report.serialize());
    CHECK(json.at("gameplayCertified") == false);
    CHECK(report.serialize().find(files.root.string()) == std::string::npos);
    request.expectedSha256 = std::string(64, 'f');
    CHECK(mrr::launch::preflight(request, backends).status == "INCOMPATIBLE");
    request.expectedSha256.clear();
    request.backend = "sameboy";
    CHECK(mrr::launch::preflight(request, backends).status == "UNSUPPORTED_INTEGRATION");
    request.backend = "ares";
    request.checkControllers = true;
    CHECK(mrr::launch::preflight(request, backends).status == "MISSING_CONTROLLER");
    request.controllers = {{0, true, true, true, "keyboard"}};
    CHECK(mrr::launch::preflight(request, backends).ok());
    request.controllers.push_back({0, true, true, true, {}});
    CHECK(mrr::launch::preflight(request, backends).status == "INCOMPATIBLE");
    request.controllers.pop_back();
    request.peripherals.controllerMask = 4;
    CHECK(mrr::launch::preflight(request, backends).status == "UNSUPPORTED_INTEGRATION");
}
TEST_CASE("disc closure, ordered revisions, firmware and production state restrictions remain distinct") {
    Files files;
    auto set = files.discs();
    mrr::launch::Request request;
    request.content = set.discs[0].path;
    request.peripherals.ps1GameSet = set;
    auto report = mrr::launch::preflight(request, backends);
    CHECK(report.status == "MISSING_FIRMWARE");
    CHECK(finding(report, "production-gate"));
    CHECK(finding(report, "visual-qualification"));
    files.write("PSX_3.0(A).bin", std::string(512 * 1024, 'x'));
    request.firmwareRoot = files.root;
    report = mrr::launch::preflight(request, backends);
    CHECK(report.ok());
    CHECK(report.status == "READY_WITH_RESTRICTIONS");
    // Size-only firmware acceptance is explicitly not authenticity or boot evidence.
    request.peripherals.ps1GameSet->current = 1;
    CHECK(mrr::launch::preflight(request, backends).status == "INCOMPATIBLE");
    request.peripherals.ps1GameSet = set;
    request.peripherals.ps1GameSet->region = "PAL";
    CHECK(mrr::launch::preflight(request, backends).status == "UNSUPPORTED_INTEGRATION");
    request.peripherals.ps1GameSet = set;
    files.write("two.bin", std::string(2352 * 8, 'z'));
    CHECK(mrr::launch::preflight(request, backends).status == "MISSING_REQUIRED_MEDIA");
}
TEST_CASE("remaster target mismatch and actual dependency validation feed the same launch report") {
    Files files;
    mrr::launch::Request request;
    request.content = files.nes();
    mrr::project::Document doc;
    doc.id = "owned";
    doc.name = "Owned";
    doc.creator = "Test";
    doc.target = {"ps1", "ares", "v148", "0aafd85789215e84e1e43415c07d4c88461b7899", {std::string(64, 'a')}};
    request.remaster = doc;
    request.remasterRoot = files.root;
    const auto report = mrr::launch::preflight(request, backends);
    CHECK_FALSE(report.ok());
    CHECK(finding(report, "target"));
}
TEST_CASE("private card selections survive reload and refuse stale, malformed or wrong-game records") {
    Files files;
    const std::string sha(64, 'a'), other(64, 'b');
    auto initial = mrr::launch::loadCardSelection(files.root, sha);
    CHECK_FALSE(initial.mask.has_value());
    CHECK_FALSE(std::filesystem::exists(files.root / "launch-selections"));
    initial.mask = 1;
    initial.profiles = {"my-card", "default"};
    mrr::launch::saveCardSelection(files.root, sha, initial);
    auto loaded = mrr::launch::loadCardSelection(files.root, sha);
    REQUIRE(loaded.mask == 1);
    CHECK(loaded.profiles[0] == "my-card");
    CHECK_FALSE(mrr::launch::loadCardSelection(files.root, other).mask.has_value());
    auto stale = loaded;
    loaded.mask = 3;
    mrr::launch::saveCardSelection(files.root, sha, loaded);
    stale.mask = 0;
    CHECK_THROWS(mrr::launch::saveCardSelection(files.root, sha, stale));
    const auto file = files.root / "launch-selections" / sha / "ps1-cards.json";
    const auto before = mrr::project::readFile(file, 4096);
    loaded.mask = 8;
    CHECK_THROWS(mrr::launch::saveCardSelection(files.root, sha, loaded));
    CHECK(mrr::project::readFile(file, 4096) == before);
    auto malformed = mrr::project::Json::parse(before);
    malformed["gameSha256"] = other;
    mrr::project::atomicJson(file.parent_path(), file.filename().string(), malformed);
    CHECK_THROWS(mrr::launch::loadCardSelection(files.root, sha));
    CHECK(mrr::project::Json::parse(mrr::project::readFile(file, 4096)).at("gameSha256") == other);
}
TEST_CASE("preflight finds damaged cartridge progress in the canonical regional namespace") {
    Files files;
    mrr::launch::Request request;
    request.content = files.nes();
    request.saveRoot = files.root / "progress";
    const auto initial = mrr::launch::preflight(request, backends);
    REQUIRE(initial.ok());
    std::filesystem::path payload;
    {
        mrr::PrivateSaveStore store(request.saveRoot, "nes", initial.sha256, "save.ram", 8192);
        store.commit(std::vector<std::uint8_t>(8192, 0x26));
        payload = store.metadata().path;
    }
    for (const auto system : {"nes-ntsc", "famicom", "nes-pal"}) {
        request.system = system;
        CHECK(mrr::launch::preflight(request, backends).ok());
    }
    {
        std::ofstream out(payload, std::ios::binary | std::ios::trunc);
        out << "damaged";
    }
    for (const auto system : {"nes-ntsc", "famicom", "nes-pal"}) {
        request.system = system;
        const auto report = mrr::launch::preflight(request, backends);
        CHECK_FALSE(report.ok());
        CHECK(finding(report, "existing-device"));
    }
    CHECK(mrr::project::readFile(payload, 8192) == "damaged");
}
