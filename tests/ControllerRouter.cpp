// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "ControllerRouter.hpp"
#include <chrono>
#include <doctest/doctest.h>
using namespace mrr::input;
namespace {
struct Sdl {
    Sdl() { REQUIRE(SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)); }
    ~Sdl() { SDL_Quit(); }
};
struct Virtual {
    SDL_JoystickID id{};
    SDL_Joystick *joy{};
    explicit Virtual(unsigned product) {
        SDL_VirtualJoystickDesc d{};
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.axis_mask = (1U << SDL_GAMEPAD_AXIS_COUNT) - 1;
        d.button_mask = (1U << SDL_GAMEPAD_BUTTON_COUNT) - 1;
        d.vendor_id = 0x1209;
        d.product_id = Uint16(product);
        d.name = "MRR owned virtual input fixture";
        id = SDL_AttachVirtualJoystick(&d);
        REQUIRE(id);
        joy = SDL_OpenJoystick(id);
        REQUIRE(joy);
        // SDL virtual joystick defaults use signed trigger axes. Center triggers at rest.
        REQUIRE(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768));
        REQUIRE(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768));
        SDL_UpdateJoysticks();
    }
    void button(SDL_GamepadButton b, bool held) {
        REQUIRE(SDL_SetJoystickVirtualButton(joy, int(b), held));
        SDL_UpdateJoysticks();
    }
    void detach() {
        if (joy)
            SDL_CloseJoystick(std::exchange(joy, nullptr));
        if (id) {
            REQUIRE(SDL_DetachVirtualJoystick(id));
            id = 0;
        }
    }
    ~Virtual() {
        if (joy)
            SDL_CloseJoystick(joy);
        if (id)
            SDL_DetachVirtualJoystick(id);
    }
};
void events(Router &r) {
    SDL_Event e;
    while (SDL_PollEvent(&e))
        r.event(e, true);
}
struct Temp {
    std::filesystem::path parent = std::filesystem::canonical(std::filesystem::temp_directory_path());
    std::filesystem::path root =
        parent /
        ("mrr-sdl-input-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    ~Temp() {
        std::error_code ec;
        if (root.parent_path() == parent && root.filename().string().starts_with("mrr-sdl-input-") &&
            !std::filesystem::is_symlink(root, ec))
            std::filesystem::remove_all(root, ec);
    }
};
} // namespace
TEST_CASE("a complete shortcut chord between frames does not become an unmodified gameplay press") {
    Sdl sdl;
    Router router;
    router.context("ps1");
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_Z;
    e.key.mod = SDL_KMOD_CTRL;
    router.event(e, true);
    e.type = SDL_EVENT_KEY_UP;
    e.key.mod = SDL_KMOD_NONE;
    router.event(e, true);
    CHECK_FALSE(router.sample(true)[0].primary);
    e.type = SDL_EVENT_KEY_DOWN;
    router.event(e, true);
    e.type = SDL_EVENT_KEY_UP;
    router.event(e, true);
    CHECK(router.sample(true)[0].primary);
    CHECK_FALSE(router.sample(true)[0].primary);
    auto prefs = router.preferences();
    auto profile = defaults("ps1");
    profile.id = "explicit-chord";
    for (auto &b : profile.bindings)
        if (b.source == Source::key && b.action == Action::primary)
            b.modifiers = 1;
    prefs.profiles.emplace(profile.id, profile);
    prefs.players[0].keyboardProfile = profile.id;
    router.apply(prefs);
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.mod = SDL_KMOD_CTRL;
    router.event(e, true);
    e.type = SDL_EVENT_KEY_UP;
    e.key.mod = SDL_KMOD_NONE;
    router.event(e, true);
    CHECK(router.sample(true)[0].primary);
    CHECK_FALSE(router.sample(true)[0].primary);
}
TEST_CASE("two SDL gamepads remain independent through disconnect and capture") {
    Sdl sdl;
    Virtual one(0x2601), two(0x2602);
    Router router;
    router.context("ps1");
    events(router);
    REQUIRE(router.devices().size() == 2);
    CHECK(router.devices()[0].id != router.devices()[1].id);
    auto prefs = router.preferences();
    prefs.players[0] = {0, true, false, router.devices()[0].id};
    prefs.players[1] = {1, true, false, router.devices()[1].id};
    router.apply(prefs);
    events(router);
    router.sample(true);
    one.button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    two.button(SDL_GAMEPAD_BUTTON_NORTH, true);
    events(router);
    auto ports = router.sample(true);
    CHECK(ports[0].left);
    CHECK_FALSE(ports[0].faceY);
    CHECK(ports[1].faceY);
    CHECK_FALSE(ports[1].left);
    router.sample(false);
    CHECK_FALSE(router.sample(true)[0].left); // Held input cannot leak from editor capture.
    one.button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, false);
    two.button(SDL_GAMEPAD_BUTTON_NORTH, false);
    events(router);
    router.sample(true);
    one.button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    two.button(SDL_GAMEPAD_BUTTON_NORTH, true);
    events(router);
    REQUIRE(router.sample(true)[0].left);
    const auto removed = two.id;
    two.detach();
    events(router);
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_REMOVED;
    e.gdevice.which = removed;
    router.event(e, true);
    ports = router.sample(true);
    CHECK(ports[0].left);
    CHECK_FALSE(ports[1].faceY);
}
TEST_CASE("saved assignments survive router restart without serializing instance numbers") {
    Sdl sdl;
    Virtual one(0x2603), two(0x2604);
    Temp temp;
    std::string idOne, idTwo;
    {
        Router router(temp.root);
        router.context("n64");
        events(router);
        REQUIRE(router.devices().size() == 2);
        idOne = router.devices()[0].id;
        idTwo = router.devices()[1].id;
        auto p = router.preferences();
        p.players[0] = {0, true, false, idOne};
        p.players[1] = {1, true, false, idTwo};
        auto profile = defaults("n64");
        profile.horizontal.inverted = true;
        profile.horizontal.deadzone = .25F;
        p.profiles.emplace(profile.id, profile);
        p.players[0].profile = profile.id;
        router.apply(p);
    }
    Router fresh(temp.root);
    fresh.context("n64");
    events(fresh);
    CHECK(fresh.assignments()[0].device == idOne);
    CHECK(fresh.assignments()[1].device == idTwo);
    CHECK(fresh.requestedMask() == 3);
    CHECK(fresh.preferences().profiles.begin()->second.horizontal.inverted);
    // Devices without a serial/path require an explicit selection after every arrival.
    fresh.apply(fresh.preferences());
    fresh.sample(true);
    one.button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    events(fresh);
    auto ports = fresh.sample(true);
    CHECK(ports[0].primary);
    CHECK_FALSE(ports[1].primary);
}
TEST_CASE("indistinguishable devices cannot steal a disconnected player's assignment") {
    Sdl sdl;
    Virtual one(0x2605);
    Router router;
    router.context("ps1");
    events(router);
    REQUIRE(router.devices().size() == 1);
    auto p = router.preferences();
    p.players[0] = {0, true, false, router.devices()[0].id};
    router.apply(p);
    router.sample(true);
    Virtual two(0x2605);
    events(router);
    REQUIRE(router.devices().size() == 2);
    // Some SDL backends expose distinct stable paths, in which case normal stable routing is possible.
    if (router.devices()[0].ambiguous) {
        one.detach();
        events(router);
        two.button(SDL_GAMEPAD_BUTTON_SOUTH, true);
        events(router);
        CHECK_FALSE(router.sample(true)[0].primary);
    }
}
