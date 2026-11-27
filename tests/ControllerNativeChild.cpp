// SPDX-License-Identifier: MIT
#include "AresAdapter.hpp"
#include "ControllerRouter.hpp"
#include "Ps1ProgressImage.hpp"
#include <algorithm>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
using namespace mrr;
namespace {
void require(bool b, const char *why) {
    if (!b)
        throw std::runtime_error(why);
}
void ok(EmulatorResult<> r) {
    require(std::holds_alternative<std::monostate>(r), "Native operation rejected");
}
struct SDLSession {
    SDLSession() { require(SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_EVENTS), "SDL init failed"); }
    ~SDLSession() { SDL_Quit(); }
};
struct Pad {
    SDL_JoystickID id{};
    SDL_Joystick *joy{};
    explicit Pad(unsigned product) {
        SDL_VirtualJoystickDesc d{};
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.vendor_id = 0x1209;
        d.product_id = Uint16(product);
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.axis_mask = (1U << SDL_GAMEPAD_AXIS_COUNT) - 1;
        d.button_mask = (1U << SDL_GAMEPAD_BUTTON_COUNT) - 1;
        d.name = product == 0x2611 ? "MRR original player-one fixture" : "MRR original player-two fixture";
        id = SDL_AttachVirtualJoystick(&d);
        require(id, "Virtual attach failed");
        joy = SDL_OpenJoystick(id);
        require(joy, "Virtual open failed");
        require(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768),
                "Trigger neutral failed");
        require(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768),
                "Trigger neutral failed");
        SDL_UpdateJoysticks();
    }
    ~Pad() {
        if (joy)
            SDL_CloseJoystick(joy);
        if (id)
            SDL_DetachVirtualJoystick(id);
    }
    void button(SDL_GamepadButton b, bool down) {
        require(SDL_SetJoystickVirtualButton(joy, int(b), down), "Virtual button failed");
        SDL_UpdateJoysticks();
    }
    void detach() {
        SDL_CloseJoystick(joy);
        joy = nullptr;
        require(SDL_DetachVirtualJoystick(id), "Virtual detach failed");
        id = 0;
    }
};
void events(input::Router &r) {
    SDL_Event e;
    while (SDL_PollEvent(&e))
        r.event(e, true);
}
std::array<std::uint32_t, 10> telemetry(AresAdapter &c) {
    std::array<std::byte, 40> raw{};
    ok(c.readMemory("cpu-ram", 0x1000, raw));
    std::array<std::uint32_t, 10> v{};
    for (unsigned i = 0; i < 10; ++i)
        for (unsigned j = 0; j < 4; ++j)
            v[i] |= std::to_integer<unsigned>(raw[i * 4 + j]) << (j * 8);
    return v;
}
std::string identity(const input::Router &r, SDL_JoystickID id) {
    for (auto &d : r.devices())
        if (d.instance == id && !d.ambiguous)
            return d.id;
    throw std::runtime_error("Owned SDL device identity missing");
}
} // namespace
int main(int argc, char **argv) {
    try {
        require(argc == 5, "mode privateRoot originalROM capture required");
        const bool write = std::string_view(argv[1]) == "write";
        const bool capture = std::string_view(argv[4]) == "on";
        const auto root = std::filesystem::u8path(argv[2]);
        SDLSession sdl;
        // Reverse physical arrival order on the fresh process. Instance numbers never select players.
        std::unique_ptr<Pad> one, two;
        if (write) {
            one = std::make_unique<Pad>(0x2611);
            two = std::make_unique<Pad>(0x2612);
        } else {
            two = std::make_unique<Pad>(0x2612);
            one = std::make_unique<Pad>(0x2611);
        }
        AresAdapter core;
        ok(core.initialize());
        require(core.selectSystem("ps1"), "PS1 missing");
        core.configureSaveRoot(root / "progress");
        require(core.configurePeripherals({3, 3}), "Two digital ports/card configuration failed");
        ok(core.loadRom(std::filesystem::u8path(argv[3])));
        require(core.graphicsCapture(capture), "Capture configuration failed");
        input::Router router(root / "controllers");
        router.context("ps1", core.cartridge()->sha256);
        events(router);
        auto prefs = router.preferences();
        const auto idOne = identity(router, one->id), idTwo = identity(router, two->id);
        if (write) {
            prefs.players[0] = {0, true, false, idOne, "owned-player-one"};
            prefs.players[1] = {1, true, false, idTwo, "owned-player-two"};
            for (unsigned i = 0; i < 2; ++i) {
                auto p = input::defaults("ps1");
                p.id = i ? "owned-player-two" : "owned-player-one";
                p.scope = {"ps1", core.cartridge()->sha256, i ? idTwo : idOne, int(i)};
                if (!i) {
                    for (auto &b : p.bindings)
                        if (b.source == input::Source::button) {
                            if (b.code == 0)
                                b.code = 2;
                            else if (b.code == 2)
                                b.code = 0;
                        }
                    p.horizontal.deadzone = .25F;
                    p.horizontal.inverted = true;
                } else
                    p.vertical.sensitivity = 1.5F;
                prefs.profiles.emplace(p.id, p);
            }
        }
        require(prefs.players[0].device == idOne && prefs.players[1].device == idTwo,
                "Restart changed device-player ownership");
        require(prefs.profiles.at("owned-player-one").horizontal.inverted &&
                    prefs.profiles.at("owned-player-one").horizontal.deadzone == .25F &&
                    prefs.profiles.at("owned-player-two").vertical.sensitivity == 1.5F,
                "Restart lost profile calibration");
        // Virtual SDL devices expose no serial/path here. Explicitly confirm them; this limitation is
        // reported.
        const bool weak = std::ranges::any_of(router.devices(),
                                              [](const input::Device &d) { return !d.persistentIdentity; });
        router.apply(prefs);
        router.sample(true);
        unsigned steps{};
        bool independent{}, disconnect{}, captureBlocked{};
        auto step = [&](bool accept = true) {
            events(router);
            auto ports = router.sample(accept);
            ok(core.setPortInput(0, ports[0]));
            ok(core.setPortInput(1, ports[1]));
            ok(core.stepFrame());
            ++steps;
        };
        for (unsigned i = 0; i < 100; ++i) {
            step();
            auto t = telemetry(core);
            if (t[0] == 0x4336324d)
                break;
        }
        auto data = telemetry(core);
        require(data[0] == 0x4336324d && data[4] == (write ? 0U : 3U), "Fresh native progress load failed");
        if (write)
            for (unsigned press = 0; press < 3; ++press) {
                one->button(SDL_GAMEPAD_BUTTON_WEST, true);
                two->button(SDL_GAMEPAD_BUTTON_NORTH, true);
                for (unsigned i = 0; i < 18; ++i) {
                    step();
                    data = telemetry(core);
                    independent |= data[7] == (1U << 14) && data[8] == (1U << 12);
                }
                one->button(SDL_GAMEPAD_BUTTON_WEST, false);
                two->button(SDL_GAMEPAD_BUTTON_NORTH, false);
                for (unsigned i = 0; i < 6; ++i)
                    step();
            }
        one->button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
        two->button(SDL_GAMEPAD_BUTTON_NORTH, true);
        for (unsigned i = 0; i < 6; ++i)
            step();
        data = telemetry(core);
        require(data[7] == (1U << 7) && data[8] == (1U << 12), "Two native pads were merged or ignored");
        two->detach();
        for (unsigned i = 0; i < 6; ++i)
            step();
        data = telemetry(core);
        disconnect = data[7] == (1U << 7) && data[8] == 0;
        require(disconnect, "Disconnect changed another player or left a sticky input");
        two = std::make_unique<Pad>(0x2612);
        events(router);
        require(identity(router, two->id) == idTwo, "Reconnected device identity changed unexpectedly");
        router.confirmDevice(two->id);
        for (unsigned i = 0; i < 6; ++i)
            step();
        two->button(SDL_GAMEPAD_BUTTON_NORTH, true);
        for (unsigned i = 0; i < 6; ++i)
            step();
        data = telemetry(core);
        require(data[7] == (1U << 7) && data[8] == (1U << 12),
                "Reconnect changed another player or lost its saved assignment");
        two->button(SDL_GAMEPAD_BUTTON_NORTH, false);
        for (unsigned i = 0; i < 6; ++i)
            step(false);
        data = telemetry(core);
        captureBlocked = data[7] == 0 && data[8] == 0;
        require(captureBlocked, "Editor capture leaked gameplay input");
        for (unsigned i = 0; i < 3; ++i)
            step();
        require(telemetry(core)[7] == 0, "Held gamepad input leaked when capture ended");
        one->button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, false);
        for (unsigned i = 0; i < 6; ++i)
            step();
        ok(core.flushSaveData());
        data = telemetry(core);
        require(data[3] == 3 && data[6] == 0, "Game progress or protocol error");
        auto video = std::get<VideoFrame>(core.videoFrame());
        require(
            ps1ProgressImage({reinterpret_cast<const std::uint8_t *>(video.rgba8.data()), video.rgba8.size()},
                             video.width, video.height, 3),
            "Native counter pixels unusable");
        require(!core.stateCapabilities().save && !core.stateCapabilities().load,
                "Production state restriction bypassed");
        std::cout << nlohmann::json{{"format", "mrr-m26-sdl-native-controllers"},
                                    {"mode", argv[1]},
                                    {"capture", capture},
                                    {"mediaSha256", core.cartridge()->sha256},
                                    {"steps", steps},
                                    {"progress", data[3]},
                                    {"loadedAtBoot", data[4]},
                                    {"nativeCounterPixelsVerified", true},
                                    {"independentPorts", write ? independent : true},
                                    {"disconnectNeutral", disconnect},
                                    {"reconnectRestoredAssignedPlayer", true},
                                    {"otherPlayerPreservedOnReconnect", true},
                                    {"captureSuppression", captureBlocked},
                                    {"reversedArrivalOrder", !write},
                                    {"persistentProfilesVerified", true},
                                    {"weakIdentityExplicitlyConfirmed", weak},
                                    {"physicalHardwareTested", false},
                                    {"machineStateCalls", 0}}
                         .dump()
                  << '\n';
        ok(core.unloadGame());
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
