// SPDX-License-Identifier: MIT
#include "ControllerRouter.hpp"
#include <ModernRetro3dRenderer/RemasterProject.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace mrr::input {
namespace {
unsigned modifiers(SDL_Keymod mods) {
    return ((mods & SDL_KMOD_CTRL) ? 1U : 0U) | ((mods & SDL_KMOD_SHIFT) ? 2U : 0U) |
           ((mods & SDL_KMOD_ALT) ? 4U : 0U) | ((mods & SDL_KMOD_GUI) ? 8U : 0U);
}
bool idle(const Gamepad &g) {
    return g.held.none() && std::ranges::all_of(g.axes, [](float a) { return std::abs(a) < .2F; });
}
unsigned limit(std::string_view s) {
    return s == "n64" ? 4 : s == "gameboy" || s == "gameboy-color" || s == "gba" ? 1 : 2;
}
} // namespace
struct Router::State {
    struct Open {
        SDL_Gamepad *pad{};
        bool quarantine = true;
        std::bitset<buttonCount> pressed;
        std::string base;
    };
    std::map<SDL_JoystickID, Open> open;
    std::set<SDL_JoystickID> confirmedWeak;
    std::vector<Device> devices;
    Preferences prefs;
    std::unique_ptr<Store> store;
    std::string system = "gameboy", sha, diagnostic;
    Keyboard keys;
    std::array<Player, 4> players;
    std::array<Profile, 4> keyboardProfiles, gamepadProfiles;
    std::array<bool, 4> previousPrimary{};
    bool valid = true;
    void resolve(const Preferences &p, std::array<Player, 4> &ps, std::array<Profile, 4> &kb,
                 std::array<Profile, 4> &gp) {
        validate(p);
        ps = input::players(p, system, sha);
        for (unsigned i = 0; i < 4; ++i) {
            if (!ps[i].enabled)
                continue;
            if (ps[i].port >= limit(system))
                throw std::runtime_error("Configured player port is unavailable for this console");
            kb[i] = select(p, ps[i].keyboardProfile, {system, sha, "keyboard", i});
            gp[i] = select(p, ps[i].profile, {system, sha, ps[i].device, i});
        }
    }
    void bind() {
        try {
            resolve(prefs, players, keyboardProfiles, gamepadProfiles);
            valid = true;
            diagnostic.clear();
        } catch (const std::exception &e) {
            valid = false;
            diagnostic = e.what();
        }
    }
    void identities() {
        for (auto &d : devices) {
            const auto &base = open.at(d.instance).base;
            d.ambiguous = std::ranges::count_if(
                              devices, [&](const Device &v) { return open.at(v.instance).base == base; }) > 1;
            // Ambiguous devices are deliberately unrouteable, never identified by enumeration order.
            d.id = d.ambiguous ? std::string{} : base;
        }
        for (auto &d : devices)
            if (d.ambiguous)
                confirmedWeak.erase(d.instance);
    }
    void add(SDL_JoystickID id) {
        if (open.contains(id) || !SDL_IsGamepad(id))
            return;
        auto *pad = SDL_OpenGamepad(id);
        if (!pad)
            return;
        char guid[33]{};
        SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof(guid));
        const char *serial = SDL_GetGamepadSerial(pad);
        const char *path = SDL_GetGamepadPath(pad);
        std::string identity = "guid:" + std::string(guid);
        bool strong = false;
        if (serial && *serial) {
            identity += "/serial:" + std::string(serial);
            strong = true;
        } else if (path && *path) {
            identity += "/path:" + std::string(path);
            strong = true;
        }
        // A GUID alone can be used only while unique; duplicate GUIDs disable both assignments.
        const auto stable = "sdl-" + project::sha256(identity);
        open.emplace(id, Open{pad, true, {}, stable});
        const auto *name = SDL_GetGamepadName(pad);
        devices.push_back({id, stable, name ? name : "Gamepad", false, strong, {}});
        identities();
    }
    void remove(SDL_JoystickID id) {
        auto it = open.find(id);
        if (it == open.end())
            return;
        const auto removedIdentity = it->second.base;
        SDL_CloseGamepad(it->second.pad);
        open.erase(it);
        confirmedWeak.erase(id);
        std::erase_if(devices, [&](const Device &d) { return d.instance == id; });
        identities();
        // Clear edge history only for this device's assigned player.
        for (unsigned i = 0; i < players.size(); ++i)
            if (players[i].device == removedIdentity)
                previousPrimary[i] = false;
    }
    void poll() {
        for (auto &d : devices) {
            auto &v = open.at(d.instance);
            Gamepad next;
            next.connected = SDL_GamepadConnected(v.pad);
            if (next.connected) {
                for (unsigned i = 0; i < buttonCount; ++i)
                    next.held[i] = SDL_GetGamepadButton(v.pad, SDL_GamepadButton(i));
                for (unsigned i = 0; i < axisCount; ++i) {
                    const int raw = SDL_GetGamepadAxis(v.pad, SDL_GamepadAxis(i));
                    next.axes[i] = std::clamp(raw / (raw < 0 ? 32768.F : 32767.F), i >= 4 ? 0.F : -1.F, 1.F);
                }
            }
            next.pressed = v.pressed;
            v.pressed.reset();
            if (v.quarantine) {
                if (idle(next))
                    v.quarantine = false;
                next = {};
            }
            d.input = next;
        }
    }
};
Router::Router(std::filesystem::path root) : state_(std::make_unique<State>()) {
    if (!root.empty()) {
        try {
            state_->store = std::make_unique<Store>(std::move(root));
            state_->prefs = state_->store->load();
        } catch (const std::exception &e) {
            state_->valid = false;
            state_->diagnostic = e.what();
        }
    }
    if (state_->valid)
        state_->bind();
    int count{};
    auto *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; ++i)
        state_->add(ids[i]);
    SDL_free(ids);
}
Router::~Router() {
    for (auto &[id, v] : state_->open) {
        static_cast<void>(id);
        SDL_CloseGamepad(v.pad);
    }
}
void Router::context(std::string system, std::string sha) {
    state_->system = std::move(system);
    state_->sha = std::move(sha);
    clear();
    // A corrupt persisted file remains an explicit load failure until Reload succeeds.
    if (state_->store && !state_->valid && !state_->diagnostic.empty()) {
        try {
            state_->prefs = state_->store->load();
        } catch (const std::exception &e) {
            state_->diagnostic = e.what();
            return;
        }
    }
    state_->bind();
}
void Router::event(const SDL_Event &e, bool accept) {
    auto &s = *state_;
    if (e.type == SDL_EVENT_GAMEPAD_ADDED)
        s.add(e.gdevice.which);
    if (e.type == SDL_EVENT_GAMEPAD_REMOVED)
        s.remove(e.gdevice.which);
    if (e.type == SDL_EVENT_GAMEPAD_REMAPPED) {
        clear();
        s.remove(e.gdevice.which);
        s.add(e.gdevice.which);
    }
    if (e.type == SDL_EVENT_KEY_UP || e.type == SDL_EVENT_KEY_DOWN) {
        const int code = e.key.scancode;
        if (code > 0 && code < int(keyCount)) {
            if (e.type == SDL_EVENT_KEY_UP)
                s.keys.held.reset(unsigned(code));
            else if (accept && !e.key.repeat) {
                s.keys.held.set(unsigned(code));
                s.keys.pressed.set(unsigned(code));
                s.keys.pressedModifiers[unsigned(code)] = modifiers(e.key.mod);
            }
        }
        s.keys.modifiers = modifiers(e.key.mod);
    }
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && accept) {
        auto it = s.open.find(e.gbutton.which);
        if (it != s.open.end() && e.gbutton.button < buttonCount && !it->second.quarantine)
            it->second.pressed.set(e.gbutton.button);
    }
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST)
        clear();
}
void Router::clear() {
    state_->keys = {};
    state_->previousPrimary.fill(false);
    for (auto &[id, v] : state_->open) {
        static_cast<void>(id);
        v.quarantine = true;
        v.pressed.reset();
    }
    for (auto &d : state_->devices)
        d.input = {};
}
std::array<InputState, 4> Router::sample(bool accept) {
    auto &s = *state_;
    if (!accept || !s.valid) {
        clear();
        return {};
    }
    s.poll();
    std::array<InputState, 4> result;
    auto keys = s.keys;
    s.keys.pressed.reset();
    for (unsigned i = 0; i < 4; ++i) {
        const auto &p = s.players[i];
        if (!p.enabled)
            continue;
        Gamepad gamepad;
        auto it = std::ranges::find_if(s.devices, [&](const Device &d) {
            return !d.ambiguous && (d.persistentIdentity || s.confirmedWeak.contains(d.instance)) &&
                   !p.device.empty() && d.id == p.device;
        });
        if (it != s.devices.end()) {
            gamepad = it->input;
        }
        auto kb = evaluate(s.keyboardProfiles[i], keys, {}, p.keyboard, false);
        auto gp = evaluate(s.gamepadProfiles[i], {}, gamepad, false, true);
        auto input = combine(kb, gp);
        input.jumpPressed = input.primary && !s.previousPrimary[i];
        s.previousPrimary[i] = input.primary;
        result[p.port] = input;
    }
    return result;
}
const std::vector<Device> &Router::devices() const noexcept { return state_->devices; }
const Preferences &Router::preferences() const noexcept { return state_->prefs; }
std::array<Player, 4> Router::assignments() const { return state_->players; }
void Router::apply(Preferences p) {
    std::array<Player, 4> ps;
    std::array<Profile, 4> kb, gp;
    state_->resolve(p, ps, kb, gp);
    if (state_->store)
        state_->store->save(p);
    state_->prefs = std::move(p);
    state_->players = std::move(ps);
    state_->keyboardProfiles = std::move(kb);
    state_->gamepadProfiles = std::move(gp);
    state_->valid = true;
    state_->diagnostic.clear();
    for (auto &d : state_->devices)
        if (!d.ambiguous && !d.persistentIdentity &&
            std::ranges::any_of(state_->players,
                                [&](const Player &v) { return v.enabled && v.device == d.id; }))
            state_->confirmedWeak.insert(d.instance);
    clear();
}
void Router::reload() {
    if (state_->store)
        state_->prefs = state_->store->load();
    state_->bind();
    clear();
}
void Router::confirmDevice(SDL_JoystickID instance) {
    auto &s = *state_;
    auto it = std::ranges::find(s.devices, instance, &Device::instance);
    if (!s.valid || it == s.devices.end() || it->ambiguous)
        throw std::runtime_error("Cannot confirm a missing or ambiguous device");
    bool assigned = false;
    for (unsigned i = 0; i < 4; ++i)
        if (s.players[i].enabled && s.players[i].device == it->id) {
            assigned = true;
            s.previousPrimary[i] = false;
        }
    if (!assigned)
        throw std::runtime_error("Save this device's explicit player assignment before confirming it");
    s.confirmedWeak.insert(instance);
    s.open.at(instance).quarantine = true;
    s.open.at(instance).pressed.reset();
    it->input = {};
}
bool Router::deviceReady(std::string_view id) const noexcept {
    return state_->valid&&std::ranges::any_of(state_->devices,[&](const Device&d){
        return d.id==id&&!d.ambiguous&&(d.persistentIdentity||state_->confirmedWeak.contains(d.instance));
    });
}
unsigned Router::requestedMask() const noexcept {
    if (!state_->valid)
        return 0;
    unsigned mask = 0;
    for (auto &p : state_->players)
        if (p.enabled)
            mask |= 1U << p.port;
    return mask;
}
unsigned Router::portLimit() const noexcept { return limit(state_->system); }
const std::string &Router::diagnostic() const noexcept { return state_->diagnostic; }
bool Router::persistent() const noexcept { return state_->store != nullptr; }
std::string_view Router::system() const noexcept { return state_->system; }
std::string_view Router::game() const noexcept { return state_->sha; }
bool Router::neutral() const noexcept {
    int count{};
    const auto *keys = SDL_GetKeyboardState(&count);
    for (int i = 0; keys && i < count; ++i)
        if (keys[i])
            return false;
    for (const auto &[id, v] : state_->open) {
        static_cast<void>(id);
        for (unsigned i = 0; i < buttonCount; ++i)
            if (SDL_GetGamepadButton(v.pad, SDL_GamepadButton(i)))
                return false;
        for (unsigned i = 0; i < axisCount; ++i) {
            const int axis = SDL_GetGamepadAxis(v.pad, SDL_GamepadAxis(i));
            if (i < 4 ? std::abs(axis) > 6500 : axis > 6500)
                return false;
        }
    }
    return true;
}
} // namespace mrr::input
