// SPDX-License-Identifier: MIT
#include "ControllerAcceptance.hpp"
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <algorithm>
#include <iostream>
namespace mrr {
namespace {
void need(bool b, const char *s) {
    if (!b)
        throw std::runtime_error(std::string("Application controller acceptance: ") + s);
}
void ok(EmulatorResult<> r) { need(r == EmulatorResult<>{}, "native operation"); }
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
        d.name = "Owned application controller fixture";
        id = SDL_AttachVirtualJoystick(&d);
        need(id, "attach");
        joy = SDL_OpenJoystick(id);
        need(joy, "open");
        need(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768), "left trigger neutral");
        need(SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768),
             "right trigger neutral");
        SDL_UpdateJoysticks();
    }
    ~Pad() {
        if (joy)
            SDL_CloseJoystick(joy);
        if (id)
            SDL_DetachVirtualJoystick(id);
    }
    void button(SDL_GamepadButton b, bool value) {
        need(SDL_SetJoystickVirtualButton(joy, int(b), value), "button");
        SDL_UpdateJoysticks();
    }
};
void events(ConsoleControllers &controls) {
    SDL_Event e;
    while (SDL_PollEvent(&e))
        controls.event(e, true);
}
std::string identity(const input::Router &r, SDL_JoystickID id) {
    for (const auto &d : r.devices())
        if (d.instance == id && !d.ambiguous)
            return d.id;
    throw std::runtime_error("Unambiguous virtual device missing");
}
std::array<unsigned, 10> telemetry(ICartridgeBackend &core) {
    std::array<std::byte, 40> bytes{};
    ok(core.readMemory("cpu-ram", 0x1000, bytes));
    std::array<unsigned, 10> result{};
    for (unsigned i = 0; i < 10; ++i)
        for (unsigned j = 0; j < 4; ++j)
            result[i] |= std::to_integer<unsigned>(bytes[4 * i + j]) << (8 * j);
    return result;
}
std::string hash(std::span<const std::byte> b) {
    const auto h = cartridgeSha256({reinterpret_cast<const std::uint8_t *>(b.data()), b.size()});
    need(bool(h), "hash");
    return *h;
}
} // namespace
struct ControllerApplicationAcceptance::State {
    bool write{};
    std::unique_ptr<Pad> one, two;
};
ControllerApplicationAcceptance::ControllerApplicationAcceptance(bool write)
    : state_(std::make_unique<State>()) {
    state_->write = write;
    if (write) {
        state_->one = std::make_unique<Pad>(0x2621);
        state_->two = std::make_unique<Pad>(0x2622);
    } else {
        state_->two = std::make_unique<Pad>(0x2622);
        state_->one = std::make_unique<Pad>(0x2621);
    }
}
ControllerApplicationAcceptance::~ControllerApplicationAcceptance() = default;
void ControllerApplicationAcceptance::prepare(ConsoleControllers &controls, std::string_view sha) {
    controls.context("ps1", std::string(sha));
    events(controls);
    auto &r = controls.router();
    auto prefs = r.preferences();
    const auto one = identity(r, state_->one->id), two = identity(r, state_->two->id);
    if (state_->write) {
        prefs.players[0] = {0, true, false, one, "application-one"};
        prefs.players[1] = {1, true, false, two, "application-two"};
        for (unsigned i = 0; i < 2; ++i) {
            auto p = input::defaults("ps1");
            p.id = i ? "application-two" : "application-one";
            p.scope = {"ps1", std::string(sha), i ? two : one, int(i)};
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
            prefs.profiles.emplace(p.id, std::move(p));
        }
    }
    need(prefs.players[0].device == one && prefs.players[1].device == two, "restart device ownership");
    need(prefs.profiles.at("application-one").horizontal.inverted &&
             prefs.profiles.at("application-one").horizontal.deadzone == .25F &&
             prefs.profiles.at("application-two").vertical.sensitivity == 1.5F,
         "durable calibration");
    // This scripted action is an explicit assignment confirmation, required for
    // GUID-only virtual devices on every arrival; it is not arrival-based ownership.
    r.apply(prefs);
    controls.context("ps1", std::string(sha));
    static_cast<void>(controls.sample(true));
}
int ControllerApplicationAcceptance::run(ICartridgeBackend &core, ConsoleControllers &controls,
                                         GameProgressWorkspace &progress, IRenderer &renderer,
                                         const std::filesystem::path &report,
                                         const std::function<void(const std::array<InputState, 4> &)> &tick,
                                         const std::function<const RenderScene &()> &scene,
                                         const std::function<void()> &overlay) {
    need(core.controllerMask() == 3 && core.saveFilesActive(), "two real native ports and private cards");
    unsigned steps{};
    bool independent = false;
    auto step = [&] {
        events(controls);
        tick(controls.sample(true));
        ++steps;
    };
    for (unsigned i = 0; i < 120; ++i) {
        step();
        if (telemetry(core)[0] == 0x4336324d)
            break;
    }
    auto data = telemetry(core);
    need(data[0] == 0x4336324d && data[4] == (state_->write ? 0U : 3U), "fresh original game progress");
    if (state_->write)
        for (unsigned n = 0; n < 3; ++n) {
            state_->one->button(SDL_GAMEPAD_BUTTON_WEST, true);
            state_->two->button(SDL_GAMEPAD_BUTTON_NORTH, true);
            for (unsigned i = 0; i < 18; ++i) {
                step();
                data = telemetry(core);
                independent |= data[7] == (1U << 14) && data[8] == (1U << 12);
            }
            state_->one->button(SDL_GAMEPAD_BUTTON_WEST, false);
            state_->two->button(SDL_GAMEPAD_BUTTON_NORTH, false);
            for (unsigned i = 0; i < 6; ++i)
                step();
        }
    need(!state_->write || independent, "remapped independent native input");
    state_->one->button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    state_->two->button(SDL_GAMEPAD_BUTTON_NORTH, true);
    for (unsigned i = 0; i < 12; ++i)
        step();
    data = telemetry(core);
    need(data[7] == (1U << 7) && data[8] == (1U << 12), "independent held inputs");
    state_->two.reset();
    for (unsigned i = 0; i < 12; ++i)
        step();
    data = telemetry(core);
    need(data[7] == (1U << 7) && data[8] == 0, "disconnect only neutralizes affected player");
    state_->two = std::make_unique<Pad>(0x2622);
    events(controls);
    controls.router().confirmDevice(state_->two->id);
    static_cast<void>(controls.sample(true));
    state_->two->button(SDL_GAMEPAD_BUTTON_NORTH, true);
    for (unsigned i = 0; i < 12; ++i)
        step();
    data = telemetry(core);
    need(data[7] == (1U << 7) && data[8] == (1U << 12), "reconnect keeps other player's held control");
    state_->one->button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, false);
    state_->two->button(SDL_GAMEPAD_BUTTON_NORTH, false);
    for (unsigned i = 0; i < 12; ++i)
        step();
    controls.bindKey(input::Action::primary);
    state_->one->button(SDL_GAMEPAD_BUTTON_WEST, true);
    for (unsigned i = 0; i < 12; ++i)
        step();
    data = telemetry(core);
    need(data[3] == 3 && data[7] == 0 && data[8] == 0, "mapping capture leaked gameplay");
    state_->one->button(SDL_GAMEPAD_BUTTON_WEST, false);
    controls.cancel();
    for (unsigned i = 0; i < 12; ++i)
        step();
    data = telemetry(core);
    need(data[3] == 3 && data[6] == 0, "progress changed during non-save input checks");
    ok(core.pause());
    progress.update();
    const auto frame = core.frameNumber();
    std::vector<std::byte> ram(2 * 1024 * 1024);
    ok(core.readMemory("cpu-ram", 0, ram));
    const auto beforeRam = hash(ram), beforeVideo = hash(std::get<VideoFrame>(core.videoFrame()).rgba8),
               beforePcm = hash(std::as_bytes(std::get<AudioSamples>(core.audioSamples()).interleaved));
    progress.request({GameProgressWorkspace::Operation::save});
    progress.update();
    ok(core.readMemory("cpu-ram", 0, ram));
    need(core.frameNumber() == frame && hash(ram) == beforeRam &&
             hash(std::get<VideoFrame>(core.videoFrame()).rgba8) == beforeVideo &&
             hash(std::as_bytes(std::get<AudioSamples>(core.audioSamples()).interleaved)) == beforePcm,
         "save changed native observations");
    RgbaImage image;
    progress.visible = true;
    for (unsigned i = 0; i < 4 && image.rgba.empty(); ++i)
        static_cast<void>(renderer.render(scene(), overlay, &image));
    need(!image.rgba.empty(), "desktop Vulkan readback");
    project::Json result = {{"format", "mrr-m26-application-controllers"},
                            {"version", 1},
                            {"mode", state_->write ? "write" : "read"},
                            {"sha256", core.cartridge()->sha256},
                            {"steps", steps},
                            {"loadedAtBoot", state_->write ? 0 : 3},
                            {"progress", 3},
                            {"nativeIndependentInputs", true},
                            {"disconnectAffectedOnly", true},
                            {"reconnectPreservedOtherPlayer", true},
                            {"captureSuppressedGameplay", true},
                            {"durableCalibration", true},
                            {"reversedArrivalOnRestart", !state_->write},
                            {"explicitWeakIdentityConfirmation", true},
                            {"physicalDevicesVerified", false},
                            {"vulkanReadback", true},
                            {"nativeStateCalls", 0},
                            {"checkpointFrozenObservation", true}};
    need(!report.empty() && !std::filesystem::exists(report), "new private report required");
    std::filesystem::create_directories(report.parent_path());
    project::atomicJson(report.parent_path(), report.filename().string(), result);
    ok(core.unloadGame());
    std::cout << result.dump() << '\n';
    return 0;
}
} // namespace mrr
