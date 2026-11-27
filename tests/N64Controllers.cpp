// SPDX-License-Identifier: MIT
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "AresAdapter.hpp"
#include "ControllerRouter.hpp"
#include <algorithm>
#include <doctest/doctest.h>
namespace {
struct SDLSession {
    SDLSession() { REQUIRE(SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)); }
    ~SDLSession() { SDL_Quit(); }
};
struct Pad {
    SDL_JoystickID id{};
    SDL_Joystick *joy{};
    explicit Pad(unsigned player) {
        SDL_VirtualJoystickDesc d{};
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.vendor_id = 0x1209;
        d.product_id = Uint16(0x2630 + player);
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.axis_mask = (1U << SDL_GAMEPAD_AXIS_COUNT) - 1;
        d.button_mask = (1U << SDL_GAMEPAD_BUTTON_COUNT) - 1;
        d.name = "Original N64 four-player fixture";
        id = SDL_AttachVirtualJoystick(&d);
        REQUIRE(id);
        joy = SDL_OpenJoystick(id);
        REQUIRE(joy);
        REQUIRE(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768));
        REQUIRE(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768));
    }
    ~Pad() {
        if (joy)
            SDL_CloseJoystick(joy);
        if (id)
            SDL_DetachVirtualJoystick(id);
    }
};
std::array<std::uint32_t, 18> read(mrr::AresAdapter &core) {
    std::array<std::byte, 72> bytes{};
    REQUIRE(core.readMemory("rdram", 0x1500, bytes) == mrr::EmulatorResult<>{});
    std::array<std::uint32_t, 18> out{};
    for (unsigned i = 0; i < 18; ++i)
        for (unsigned j = 0; j < 4; ++j)
            out[i] = (out[i] << 8) | std::to_integer<unsigned>(bytes[4 * i + j]);
    return out;
}
} // namespace
TEST_CASE("four SDL profiles reach four ordinary N64 native ports with calibrated analog input") {
    SDLSession sdl;
    std::array<std::unique_ptr<Pad>, 4> pads;
    for (unsigned i = 0; i < 4; ++i)
        pads[i] = std::make_unique<Pad>(i);
    for (const bool capture : {true, false}) {
        mrr::AresAdapter core;
        REQUIRE(core.initialize() == mrr::EmulatorResult<>{});
        REQUIRE(core.selectSystem("n64"));
        mrr::PeripheralConfiguration peripherals;
        peripherals.controllerMask = 15;
        REQUIRE(core.configurePeripherals(peripherals));
        REQUIRE(core.loadRom(MRR_N64_CONTROLLER_ROM) == mrr::EmulatorResult<>{});
        REQUIRE(core.graphicsCapture(capture));
        CHECK(core.controllerMask() == 15);
        mrr::input::Router router;
        router.context("n64", core.cartridge()->sha256);
        SDL_Event event;
        while (SDL_PollEvent(&event))
            router.event(event, true);
        auto prefs = router.preferences();
        for (unsigned i = 0; i < 4; ++i) {
            const auto it = std::ranges::find(router.devices(), pads[i]->id, &mrr::input::Device::instance);
            REQUIRE(it != router.devices().end());
            REQUIRE_FALSE(it->ambiguous);
            auto profile = mrr::input::defaults("n64");
            profile.id = "n64-player-" + std::to_string(i + 1);
            profile.scope = {"n64", core.cartridge()->sha256, it->id, int(i)};
            if (!i) {
                profile.horizontal.inverted = true;
                profile.horizontal.deadzone = .25F;
            }
            prefs.players[i] = {i, true, false, it->id, profile.id};
            prefs.profiles.emplace(profile.id, std::move(profile));
        }
        router.apply(prefs);
        SDL_UpdateJoysticks();
        static_cast<void>(router.sample(true));
        auto step = [&] {
            SDL_UpdateJoysticks();
            while (SDL_PollEvent(&event))
                router.event(event, true);
            const auto input = router.sample(true);
            for (unsigned i = 0; i < 4; ++i)
                REQUIRE(core.setPortInput(i, input[i]) == mrr::EmulatorResult<>{});
            REQUIRE(core.stepFrame() == mrr::EmulatorResult<>{});
        };
        auto published=[&](unsigned after){
            for(unsigned call=0;call<64;++call){
                step();std::array<std::byte,4>probe{};const auto result=core.readMemory("rdram",0x1500,probe);
                if(result==mrr::EmulatorResult<>{mrr::EmulatorError::wrongState})continue;
                REQUIRE(result==mrr::EmulatorResult<>{});
                const auto observed=read(core);
                if(observed[0]==0x4d323649&&observed[1]>after)return observed;
            }
            FAIL("Original four-controller program did not publish a later source frame");
            return std::array<std::uint32_t,18>{};
        };
        const auto boot=published(0);
        const std::array buttons{SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_START,
                                 SDL_GAMEPAD_BUTTON_LEFT_SHOULDER};
        const std::array<Sint16, 4> x{24576, 16384, 0, -12000};
        for (unsigned i = 0; i < 4; ++i) {
            REQUIRE(SDL_SetJoystickVirtualButton(pads[i]->joy, buttons[i], true));
            REQUIRE(SDL_SetJoystickVirtualAxis(pads[i]->joy, SDL_GAMEPAD_AXIS_LEFTX, x[i]));
        }
        REQUIRE(SDL_SetJoystickVirtualAxis(pads[2]->joy, SDL_GAMEPAD_AXIS_LEFTY, 24576));
        REQUIRE(SDL_SetJoystickVirtualAxis(pads[3]->joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 24576));
        const auto native = published(boot[1]+1);
        const std::array expected{0x8000U, 0x4000U, 0x1000U, 0x2020U};
        for (unsigned i = 0; i < 4; ++i) {
            CHECK(native[2 + 4 * i] == 0);
            CHECK(native[3 + 4 * i] == expected[i]);
        }
        CHECK(static_cast<std::int32_t>(native[4]) < 0);
        CHECK(static_cast<std::int32_t>(native[8]) > 0);
        CHECK(static_cast<std::int32_t>(native[12]) == 0);
        CHECK(static_cast<std::int32_t>(native[16]) < 0);
        CHECK(static_cast<std::int32_t>(native[13]) != 0);
        for (unsigned i = 0; i < 4; ++i) {
            REQUIRE(SDL_SetJoystickVirtualButton(pads[i]->joy, buttons[i], false));
            REQUIRE(SDL_SetJoystickVirtualAxis(pads[i]->joy, SDL_GAMEPAD_AXIS_LEFTX, 0));
            REQUIRE(SDL_SetJoystickVirtualAxis(pads[i]->joy, SDL_GAMEPAD_AXIS_LEFTY, 0));
            REQUIRE(SDL_SetJoystickVirtualAxis(pads[i]->joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768));
        }
        const auto neutral = published(native[1]+1);
        for (unsigned i = 0; i < 4; ++i) {
            CHECK(neutral[3 + 4 * i] == 0);
            CHECK(neutral[4 + 4 * i] == 0);
            CHECK(neutral[5 + 4 * i] == 0);
        }
        CHECK_FALSE(core.stateCapabilities().save);
        CHECK_FALSE(core.stateCapabilities().load);
        REQUIRE(core.unloadGame() == mrr::EmulatorResult<>{});
    }
}
