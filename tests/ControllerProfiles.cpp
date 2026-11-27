// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <ModernRetro3dRenderer/ControllerProfiles.hpp>
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <cmath>
#include <doctest/doctest.h>
#include <fstream>
using namespace mrr;
using namespace mrr::input;
namespace {
struct Temp {
    std::filesystem::path parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::filesystem::path root =
        parent /
        ("mrr-input-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Temp() { std::filesystem::create_directories(root); }
    ~Temp() {
        std::error_code ec;
        if (root.parent_path() == parent && root.filename().string().starts_with("mrr-input-test-") &&
            !std::filesystem::is_symlink(root, ec))
            std::filesystem::remove_all(root, ec);
    }
};
} // namespace
TEST_CASE("all supported console defaults are valid and round trip") {
    for (auto system : {"gameboy", "gameboy-color", "nes", "nes-ntsc", "nes-pal", "famicom", "master-system",
                        "mark-iii", "mega-drive", "genesis", "snes", "super-famicom", "gba", "n64", "ps1"}) {
        auto p = defaults(system);
        CHECK_NOTHROW(validate(p));
        CHECK(parseProfile(serialize(p)) == p);
    }
    auto p = defaults("ps1");
    p.scope.device = "private-device-identity";
    CHECK(parseProfile(serialize(p)).scope.device.empty());
    CHECK(parseProfile(serialize(p, true)) == p);
    p.version = 2;
    CHECK_THROWS(validate(p));
}
TEST_CASE("untrusted profile integers and nesting cannot wrap into valid controls") {
    auto j = project::Json::parse(serialize(defaults("ps1")));
    j["version"] = 1.5;
    CHECK_THROWS(parseProfile(j.dump()));
    j["version"] = 1;
    j["bindings"][0]["code"] = -4294967216LL;
    CHECK_THROWS(parseProfile(j.dump()));
    j = project::Json::parse(serialize(defaults("ps1")));
    j["scope"]["player"] = 18446744073709551615ULL;
    CHECK_THROWS(parseProfile(j.dump()));
    CHECK_THROWS(parseProfile(std::string(30, '[') + "0" + std::string(30, ']')));
}
TEST_CASE("console assignments do not change other consoles and exact-game overrides win") {
    Preferences p;
    auto two = p.players;
    two[1] = {1, true, false, "pad-two"};
    p.games.push_back({"ps1", "", two});
    auto one = two;
    one[1].enabled = false;
    p.games.push_back({"ps1", std::string(64, 'a'), one});
    validate(p);
    CHECK(players(p, "ps1", std::string(64, 'b'))[1].enabled);
    CHECK_FALSE(players(p, "ps1", std::string(64, 'a'))[1].enabled);
    CHECK_FALSE(players(p, "gameboy", std::string(64, 'a'))[1].enabled);
    CHECK(parsePreferences(serialize(p)) == p);
}
TEST_CASE("calibrated axes and triggers are bounded and configurable") {
    Axis a;
    a.center = .1F;
    a.deadzone = .2F;
    CHECK(transform(.1F, a) == 0);
    CHECK(transform(.2F, a) == 0);
    CHECK(transform(1, a) == doctest::Approx(1));
    CHECK(transform(-1, a) == doctest::Approx(-1));
    a.inverted = true;
    CHECK(transform(1, a) == doctest::Approx(-1));
    CHECK(transform(std::nanf(""), a) == 0);
    auto p = defaults("n64");
    Gamepad g;
    g.connected = true;
    g.axes[0] = .5F;
    g.axes[1] = -.75F;
    auto state = evaluate(p, {}, g, false, true);
    CHECK(state.analogX > 0);
    CHECK(state.analogY > 0);
    CHECK_FALSE(state.right);
    p.horizontal.deadzone = .6F;
    CHECK(evaluate(p, {}, g, false, true).analogX == 0);
    p = defaults("ps1");
    p.leftTriggerThreshold = .8F;
    g.axes[4] = .7F;
    CHECK_FALSE(evaluate(p, {}, g, false, true).triggerL2);
    g.axes[4] = .85F;
    CHECK(evaluate(p, {}, g, false, true).triggerL2);
    CHECK(evaluate(p, {}, g, false, true).analogX == 0);
    g.connected = false;
    CHECK_FALSE(evaluate(p, {}, g, false, true).triggerL2);
}
TEST_CASE("keyboard modifiers, channel isolation, and conflicts") {
    auto p = defaults("snes");
    Keyboard k;
    k.held[29] = true;
    Gamepad g;
    g.connected = true;
    g.held[1] = true;
    CHECK(evaluate(p, k, g, true, false).primary);
    CHECK_FALSE(evaluate(p, k, g, true, false).secondary);
    CHECK(evaluate(p, k, g, false, true).secondary);
    CHECK_FALSE(evaluate(p, k, g, false, true).primary);
    k.modifiers = 1;
    CHECK_FALSE(evaluate(p, k, g, true, false).primary);
    k.modifiers = 2;
    CHECK(evaluate(p, k, g, true, false).primary);
    p.bindings.push_back({Action::secondary, Source::key, 29});
    CHECK_THROWS(validate(p));
    p = defaults("snes");
    p.bindings[0].code = 58;
    CHECK_THROWS(validate(p));
    p = defaults("snes");
    p.horizontal.deadzone = 1;
    CHECK_THROWS(validate(p));
    p = defaults("snes");
    p.horizontal.sensitivity = std::nanf("");
    CHECK_THROWS(validate(p));
}
TEST_CASE("scope selection is explicit and ambiguous configurations fail") {
    Preferences prefs;
    auto p = defaults("ps1");
    p.id = "console";
    prefs.profiles.emplace(p.id, p);
    auto game = p;
    game.id = "game";
    game.scope.gameSha256 = std::string(64, 'a');
    prefs.profiles.emplace(game.id, game);
    Context c{"ps1", std::string(64, 'a'), "device-a", 1};
    CHECK(select(prefs, "", c).id == "game");
    CHECK(select(prefs, "console", c).id == "console");
    auto duplicate = p;
    duplicate.id = "duplicate";
    prefs.profiles.emplace(duplicate.id, duplicate);
    CHECK(select(prefs, "", c).id == "game");
    c.gameSha256 = std::string(64, 'b');
    CHECK_THROWS(select(prefs, "", c));
    CHECK_THROWS(select(prefs, "game", c));
    prefs.players[1] = {1, true, false, "same-device"};
    prefs.players[0].device = "same-device";
    CHECK_THROWS(validate(prefs));
    prefs.players[1].device = "other-device";
    prefs.players[1].keyboard = true;
    CHECK_THROWS(validate(prefs));
    prefs.players[1].keyboard = false;
    CHECK_NOTHROW(validate(prefs));
}
TEST_CASE("private preferences persist and refuse stale writers or corruption") {
    Temp temp;
    Preferences prefs;
    auto profile = defaults("n64");
    profile.scope.device = "stable-host-device";
    prefs.profiles.emplace(profile.id, profile);
    prefs.players[0].device = "stable-host-device";
    prefs.players[0].profile = profile.id;
    Store writer(temp.root);
    CHECK(writer.load() == Preferences{});
    writer.save(prefs);
    Store fresh(temp.root);
    CHECK(fresh.load() == prefs);
    auto changed = prefs;
    changed.profiles.begin()->second.horizontal.sensitivity = 1.5F;
    writer.save(changed);
    CHECK_THROWS(fresh.save(prefs));
    CHECK(fresh.load() == changed);
    Store::exportProfile(profile, temp.root / "profile.json");
    CHECK(Store::importProfile(temp.root / "profile.json").scope.device.empty());
    CHECK_THROWS(Store::exportProfile(profile, temp.root / "profile.json"));
    std::ofstream(temp.root / "controllers.json", std::ios::binary | std::ios::trunc)
        << "damaged-private-preferences";
    CHECK_THROWS(writer.load());
    CHECK_THROWS(writer.save(prefs));
    CHECK(project::readFile(temp.root / "controllers.json", 384000) == "damaged-private-preferences");
}
