// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/DiscGameSet.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <chrono>
#include <doctest/doctest.h>
#include <fstream>
#include <nlohmann/json.hpp>

namespace {
struct Files {
    std::filesystem::path parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::filesystem::path root =
        parent /
        ("mrr-owned-discsets-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Files() { REQUIRE(std::filesystem::create_directory(root)); }
    ~Files() {
        std::error_code ec;
        if (root.parent_path() == parent && root.filename().string().starts_with("mrr-owned-discsets-") &&
            !std::filesystem::is_symlink(root, ec))
            std::filesystem::remove_all(root, ec);
    }
    void write(std::string_view name, std::string_view bytes) {
        std::ofstream out(root / name, std::ios::binary);
        out.write(bytes.data(), bytes.size());
        REQUIRE(out.good());
    }
    mrr::media::GameSet set() {
        write("one.bin", std::string(2352 * 8, 'x'));
        write("two.bin", std::string(2352 * 8, 'y'));
        write("one.cue", "FILE \"one.bin\" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n");
        write("two.cue", "FILE \"two.bin\" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n");
        mrr::media::GameSet result;
        result.id = "owned-two-disc";
        result.label = "Two original discs";
        for (const auto name : {"one", "two"}) {
            const auto path = root / (std::string(name) + ".cue");
            result.discs.push_back({name, mrr::compatibility::inspectCue(path).sha256, "cue", path});
        }
        return result;
    }
};
} // namespace
TEST_CASE("an authored ordered game set remains distinct from each disc's CUE track closure") {
    Files files;
    auto set = files.set();
    mrr::media::validate(set);
    const auto group = mrr::media::identity(set);
    CHECK(group.size() == 64);
    CHECK(group != set.discs[0].sha256);
    CHECK(group != set.discs[1].sha256);
    CHECK(mrr::compatibility::inspectCue(set.discs[0].path).members.size() == 1);
    CHECK_NOTHROW(mrr::media::verifyDisc(set, 0));
    CHECK_NOTHROW(mrr::media::verifyDisc(set, 1));
    auto copy = set;
    copy.label = "Renamed local display";
    copy.current = 1;
    copy.discs[0].label = "First";
    copy.discs[0].path.clear();
    CHECK(mrr::media::identity(copy) == group);
    CHECK_THROWS(mrr::media::verifyDisc(copy, 0));
    std::swap(copy.discs[0], copy.discs[1]);
    CHECK(mrr::media::identity(copy) != group);
}
TEST_CASE("public game-set projection omits paths and private roundtrip retains exact identities") {
    Files files;
    const auto set = files.set();
    const auto publicText = mrr::media::serialize(set);
    const auto json = nlohmann::json::parse(publicText);
    CHECK_FALSE(json["privatePaths"].get<bool>());
    for (const auto &disc : json["discs"])
        CHECK_FALSE(disc.contains("path"));
    const auto projected = mrr::media::parse(publicText);
    CHECK(projected.discs[0].path.empty());
    CHECK_THROWS(mrr::media::verifyDisc(projected, 0));
    const auto privateSet = mrr::media::parse(mrr::media::serialize(set, true));
    CHECK(privateSet.discs[0].path == set.discs[0].path);
    CHECK(mrr::media::identity(privateSet) == mrr::media::identity(set));
    auto altered = json;
    altered["discs"][0]["path"] = "unexpected.cue";
    CHECK_THROWS(mrr::media::parse(altered.dump()));
    altered = json;
    altered["identity"] = std::string(64, 'f');
    CHECK_THROWS(mrr::media::parse(altered.dump()));
}
TEST_CASE(
    "wrong missing changed duplicate oversized and cancelled disc requests fail before any native action") {
    Files files;
    auto set = files.set();
    CHECK_THROWS(mrr::media::verifyDisc(set, 2));
    CHECK_THROWS(mrr::media::verifyDisc(set, 0, [] { return true; }));
    files.write("one.bin", std::string(2352 * 8, 'z'));
    CHECK_THROWS(mrr::media::verifyDisc(set, 0));
    auto bad = set;
    bad.discs[0].path = files.root / "missing.cue";
    CHECK_THROWS(mrr::media::verifyDisc(bad, 0));
    bad = set;
    bad.discs[1].sha256 = bad.discs[0].sha256;
    CHECK_THROWS(mrr::media::validate(bad));
    bad = set;
    bad.current = 2;
    CHECK_THROWS(mrr::media::validate(bad));
    bad = set;
    bad.discs[0].format = "iso";
    CHECK_THROWS(mrr::media::validate(bad));
    bad = set;
    bad.id = "../foreign";
    CHECK_THROWS(mrr::media::validate(bad));
    bad = set;
    bad.version = 2;
    CHECK_THROWS(mrr::media::validate(bad));
    CHECK_THROWS(mrr::media::parse(std::string(64 * 1024 + 1, 'x')));
    auto json = nlohmann::json::parse(mrr::media::serialize(set));
    json["version"] = 1.5;
    CHECK_THROWS(mrr::media::parse(json.dump()));
    json["version"] = 4294967297ULL;
    CHECK_THROWS(mrr::media::parse(json.dump()));
    json["version"] = 1;
    json["current"] = -4294967296LL;
    CHECK_THROWS(mrr::media::parse(json.dump()));
    CHECK_THROWS(mrr::media::parse(std::string(30, '[') + "0" + std::string(30, ']')));
}
