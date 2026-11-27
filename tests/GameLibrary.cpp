// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/CartridgeLayout.hpp>
#include <ModernRetro3dRenderer/CartridgeSession.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <algorithm>
#include <chrono>
#include <doctest/doctest.h>
#include <fstream>

using namespace mrr;
using namespace mrr::compatibility;
namespace
{
struct Files
{
    std::filesystem::path root =
        std::filesystem::temp_directory_path() /
        ("mrr-library-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Files()
    {
        std::filesystem::create_directories(root);
    }
    ~Files()
    {
        std::error_code ec;
        std::filesystem::remove_all(root, ec);
    }
    void write(const std::string &name, std::string_view data)
    {
        const auto p = root / name;
        std::filesystem::create_directories(p.parent_path());
        std::ofstream f(p, std::ios::binary);
        f.write(data.data(), data.size());
    }
};
std::vector<std::uint8_t> nes(unsigned mapper, unsigned chr = 1)
{
    std::vector<std::uint8_t> b(16 + 32768 + chr * 8192);
    b[0] = 'N';
    b[1] = 'E';
    b[2] = 'S';
    b[3] = 0x1a;
    b[4] = 2;
    b[5] = std::uint8_t(chr);
    b[6] = std::uint8_t(mapper << 4);
    b[7] = 8;
    return b;
}
} // namespace
TEST_CASE("NES 2.0 headers preserve mapper, CHR RAM and exact size constraints")
{
    auto b = nes(0);
    auto n = nesLayout(b, b.size());
    REQUIRE(n);
    CHECK(n->nes20);
    CHECK(n->mapper == 0);
    CHECK(n->program == 32768);
    CHECK(n->character == 8192);
    b = nes(2, 0);
    b[11] = 7;
    n = nesLayout(b, b.size());
    REQUIRE(n);
    CHECK(n->mapper == 2);
    CHECK(n->characterRam == 8192);
    b[8] = 16;
    CHECK_FALSE(nesLayout(b, b.size()));
    b[8] = 0;
    b[6] |= 4;
    CHECK_FALSE(nesLayout(b, b.size()));
    b = nes(4);
    CHECK_FALSE(nesLayout(b, b.size() - 1));
    b[9] = 15;
    CHECK_FALSE(nesLayout(b, b.size()));
}
TEST_CASE("SNES content identification checks HiROM metadata and checksum")
{
    std::vector<std::uint8_t> b(0x10000);
    b[0xffd5] = 0x21;
    b[0xffdc] = 0xff;
    b[0xffdd] = 0xff;
    b[0xfffd] = 0x80;
    auto map = snesLayout(b, b.size());
    REQUIRE(map);
    CHECK(map->hirom);
    CHECK(map->header == 0xffc0);
    CHECK(std::get<CartridgeFormat>(classifyCartridge(b, b.size())) == CartridgeFormat::snes);
    b[0xffdc] = 0;
    CHECK_FALSE(snesLayout(b, b.size()));
    b[0xffdc]=0xff;b.insert(b.begin(),512,0);
    map=snesLayout(b,b.size());REQUIRE(map);CHECK(map->hirom);CHECK(map->header==0x101c0);
    CHECK(std::get<CartridgeFormat>(classifyCartridge(std::span(b).first(0x10200),b.size()))==CartridgeFormat::snes);
}
TEST_CASE("Streaming SHA256 has an independent published digest and bounded reads")
{
    Files f;
    f.write("data", "abc");
    CHECK(fileSha256(f.root / "data", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK_THROWS(fileSha256(f.root / "data", 2));
    CHECK_THROWS(fileSha256(f.root / "data", 3, [] { return true; }));
}
TEST_CASE("Discovery inspects headers recursively, retains duplicates and "
          "excludes firmware")
{
    Files f;
    auto b = nes(0);
    const std::string_view data(reinterpret_cast<const char *>(b.data()), b.size());
    f.write("renamed.dat", data);
    f.write("sub/duplicate.nes", data);
    f.write("sub/unsupported.zip", "PK\003\004bad");
    f.write("BIOS/not-a-game.bin", "firmware");
    auto catalog = discoverLibrary({f.root, {}});
    CHECK(catalog.files == 3);
    CHECK(catalog.hashed == 3);
    CHECK(catalog.duplicates == 1);
    CHECK(std::ranges::count(catalog.entries, std::string("nes-ntsc"), &LibraryEntry::system) == 2);
    const auto sanitized = catalog.serialize();
    CHECK(sanitized.find(f.root.string()) == std::string::npos);
    CHECK(sanitized.find("\"path\"") == std::string::npos);
    const auto round = LibraryCatalog::parse(catalog.serialize(true));
    CHECK(round.entries.size() == 3);
    CHECK(selectLibraryGames(catalog, {}, 1).size() == 1);
    CHECK_THROWS(selectLibraryGames(catalog, {}, 11));
    auto missing = catalog;
    missing.entries.clear();
    retainMissing(missing, catalog);
    CHECK(missing.entries.size() == 3);
    CHECK_FALSE(missing.entries[0].available);
    CHECK_FALSE(missing.entries[0].executable);
    unsigned calls{};
    const auto cancelled = discoverLibrary({f.root, {}}, [&] { return ++calls > 1; });
    CHECK(cancelled.cancelled);
}
TEST_CASE("CUE identity includes track content and rejects traversal and "
          "incomplete discs")
{
    Files f;
    f.write("track.bin", std::string(2352 * 8, 'x'));
    f.write("disc.cue", "FILE \"track.bin\" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n");
    const auto first = inspectCue(f.root / "disc.cue");
    CHECK(first.members.size() == 1);
    CHECK(first.bytes == 2352 * 8);
    f.write("track.bin", std::string(2352 * 8, 'y'));
    CHECK(inspectCue(f.root / "disc.cue").sha256 != first.sha256);
    f.write("bad.cue", "FILE \"../outside.bin\" BINARY\n TRACK 01 MODE2/2352\n");
    CHECK_THROWS(inspectCue(f.root / "bad.cue"));
    f.write("bad.cue", "FILE \"missing.bin\" BINARY\n TRACK 01 MODE2/2352\n");
    CHECK_THROWS(inspectCue(f.root / "bad.cue"));
    f.write("bad.cue", "FILE \"track.bin\" BINARY\n TRACK 01 MODE1/2048\n");
    CHECK_THROWS(inspectCue(f.root / "bad.cue"));
}
TEST_CASE("No-profile library scenarios never require fabricated semantics")
{
    LibraryEntry e;
    e.system = "nes-ntsc";
    e.backend = "ares";
    e.title = "unit fixture";
    e.sha256 = std::string(64, 'a');
    e.executable = true;
    auto m = libraryScenario(e);
    CHECK(m.frameCount() == 962);
    CHECK(m.repeat == 2);
    CHECK(m.required[0]);
    CHECK_FALSE(m.required[2]);
    CHECK_FALSE(m.required[5]);
    CHECK(m.bindings.empty());
    e.executable = false;
    CHECK_THROWS(libraryScenario(e));
}
TEST_CASE("Large catalogs use an explicit node allowance without weakening ordinary JSON limits")
{
    Files files;
    LibraryCatalog catalog;
    catalog.entries.resize(9056);
    const auto json = catalog.serialize();
    REQUIRE(json.size() < 16 * 1024 * 1024);
    CHECK_THROWS(analysis::writeLocalJson(files.root, "ordinary.json", json));
    CHECK_NOTHROW(analysis::writeLocalJson(files.root, "library.json", json, 2000000));
    const auto source = analysis::readLocalJson(files.root / "library.json", 16 * 1024 * 1024, 2000000);
    CHECK(LibraryCatalog::parse(source).entries.size() == 9056);
}

TEST_CASE("Atomic local metadata exports survive Windows paths longer than MAX_PATH")
{
    Files files;
    std::filesystem::path relative;
    for (unsigned i = 0; i < 6; ++i)
        relative /= std::string(40, char('a' + i));
    relative /= "report.json";
    CHECK_NOTHROW(analysis::writeLocalJson(files.root, relative, "{\"longPath\":true}"));
    CHECK(analysis::readLocalJson(files.root / relative) == "{\"longPath\":true}");
}

TEST_CASE("Mixed-separator reconstruction metadata paths remain confined and readable") {
    Files files;
    CHECK_NOTHROW(analysis::writeLocalJson(files.root,"assets/reconstruction/metadata.json","{}"));
    CHECK(analysis::readLocalJson(files.root/"assets/reconstruction/metadata.json")=="{}");
    CHECK_THROWS(analysis::writeLocalJson(files.root,"assets/../outside.json","{}"));
}
