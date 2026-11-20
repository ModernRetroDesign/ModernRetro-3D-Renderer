#include "ArenaInput.hpp"

#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace mrr {
namespace {
constexpr std::array defaultKeys{SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_LSHIFT,
    SDL_SCANCODE_SPACE, SDL_SCANCODE_F, SDL_SCANCODE_X, SDL_SCANCODE_E, SDL_SCANCODE_U, SDL_SCANCODE_N,
    SDL_SCANCODE_I, SDL_SCANCODE_K, SDL_SCANCODE_C, SDL_SCANCODE_M, SDL_SCANCODE_P, SDL_SCANCODE_R};
constexpr std::array actionNames{"Left", "Right", "Forward", "Backward", "Run", "Jump", "Melee", "Shoot", "Interact",
    "Orbit left", "Orbit right", "Pitch up", "Pitch down", "Cycle camera", "Cycle representation", "Pause/resume", "Reset"};

std::optional<ArenaAction> padAction(Uint8 button) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return ArenaAction::jump;
    case SDL_GAMEPAD_BUTTON_WEST: return ArenaAction::melee;
    case SDL_GAMEPAD_BUTTON_NORTH: return ArenaAction::fire;
    case SDL_GAMEPAD_BUTTON_EAST: return ArenaAction::interact;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return ArenaAction::camera;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return ArenaAction::representation;
    case SDL_GAMEPAD_BUTTON_START: return ArenaAction::pause;
    case SDL_GAMEPAD_BUTTON_BACK: return ArenaAction::reset;
    default: return {};
    }
}

Vec2 stick(SDL_Gamepad* pad, SDL_GamepadAxis x, SDL_GamepadAxis y) {
    if (!pad) { return {}; }
    const float h = static_cast<float>(SDL_GetGamepadAxis(pad, x)) / 32768.0F;
    const float v = static_cast<float>(SDL_GetGamepadAxis(pad, y)) / 32768.0F;
    const float length = std::hypot(h, v);
    constexpr float deadzone = 0.18F;
    if (length <= deadzone) { return {}; }
    const float scale = std::min(1.0F, (length - deadzone) / (1 - deadzone)) / length;
    return {h * scale, v * scale};
}
}  // namespace

ArenaInput::ArenaInput(SDL_JoystickID preferred) : bindings_(defaultKeys), preferred_(preferred) { connect(); }
ArenaInput::~ArenaInput() { if (gamepad_) { SDL_CloseGamepad(gamepad_); } }

void ArenaInput::connect() {
    if (gamepad_) { return; }
    if (preferred_) { gamepad_ = SDL_OpenGamepad(preferred_); return; }
    int devices = 0;
    auto* ids = SDL_GetGamepads(&devices);
    for (int i = 0; ids && i < devices && !gamepad_; ++i) { gamepad_ = SDL_OpenGamepad(ids[i]); }
    SDL_free(ids);
}

void ArenaInput::gamepadEvent(const SDL_Event& event, bool acceptActions) {
    if (event.type == SDL_EVENT_GAMEPAD_ADDED) { connect(); }
    if (event.type == SDL_EVENT_GAMEPAD_REMOVED && gamepad_ && event.gdevice.which == SDL_GetGamepadID(gamepad_)) {
        SDL_CloseGamepad(gamepad_);
        gamepad_ = nullptr;
        pending_.reset();
        connect();
    }
    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && acceptActions && gamepad_ && event.gbutton.which == SDL_GetGamepadID(gamepad_)) {
        if (const auto action = padAction(event.gbutton.button)) { pending_.set(static_cast<std::size_t>(*action)); }
    }
}

bool ArenaInput::keyboardEvent(const SDL_KeyboardEvent& event, bool acceptActions) {
    const auto code = static_cast<std::size_t>(event.scancode);
    if (code >= heldKeys_.size()) { return false; }
    if (!event.down) { heldKeys_.reset(code); return false; }
    if (event.repeat) { return false; }
    if (rebind_) {
        if (event.scancode != SDL_SCANCODE_ESCAPE && event.scancode != SDL_SCANCODE_UNKNOWN &&
            (event.scancode < SDL_SCANCODE_F1 || event.scancode > SDL_SCANCODE_F5)) {
            const auto previous = std::ranges::find(bindings_, event.scancode);
            if (previous != bindings_.end()) { *previous = bindings_[*rebind_]; }
            bindings_[*rebind_] = event.scancode;
        }
        rebind_.reset();
        clearActions();
        return true;
    }
    if (!acceptActions) { return false; }
    const auto key = std::ranges::find(bindings_, event.scancode);
    if (key == bindings_.end()) { return false; }
    if (!heldKeys_[code]) { pending_.set(static_cast<std::size_t>(key - bindings_.begin())); }
    heldKeys_.set(code);
    return true;
}

bool ArenaInput::held(ArenaAction action) const { return heldKeys_[bindings_[static_cast<std::size_t>(action)]]; }

bool ArenaInput::take(ArenaAction action) {
    const auto index = static_cast<std::size_t>(action);
    const bool pressed = pending_[index];
    pending_.reset(index);
    return pressed;
}

void ArenaInput::clearActions() noexcept {
    heldKeys_.reset();
    pending_.reset();
    spawn_ = false;
}

InputState ArenaInput::consume(const CameraState& camera, bool relative, bool blocked) {
    InputState input;
    if (!blocked && !rebind_) {
        const auto axes = stick(gamepad_, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY);
        const float x = std::clamp(axes.x + static_cast<float>(held(ArenaAction::right)) - static_cast<float>(held(ArenaAction::left)), -1.0F, 1.0F);
        const float z = std::clamp(axes.y + static_cast<float>(held(ArenaAction::back)) - static_cast<float>(held(ArenaAction::forward)), -1.0F, 1.0F);
        const auto movement = resolveWorldInput(x, z, camera, relative);
        input.moveX = movement.x;
        input.moveZ = movement.z;
        input.run = held(ArenaAction::run) || (gamepad_ && SDL_GetGamepadButton(gamepad_, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));
        input.jumpPressed = take(ArenaAction::jump);
        input.attackPressed = take(ArenaAction::melee);
        input.shootPressed = take(ArenaAction::fire);
        input.interactPressed = take(ArenaAction::interact);
    } else {
        pending_.reset();
    }
    input.spawnEnemyPressed = spawn_; // Explicit development command, dispatched on a simulation tick.
    spawn_ = false;
    return input;
}

Vec2 ArenaInput::turn(bool blocked) const {
    if (blocked || rebind_) { return {}; }
    const auto axes = stick(gamepad_, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY);
    return {std::clamp(axes.x + static_cast<float>(held(ArenaAction::yawRight)) - static_cast<float>(held(ArenaAction::yawLeft)), -1.0F, 1.0F),
            std::clamp(-axes.y + static_cast<float>(held(ArenaAction::pitchUp)) - static_cast<float>(held(ArenaAction::pitchDown)), -1.0F, 1.0F)};
}

void ArenaInput::bindingPanel() {
    if (!ImGui::TreeNode("Arena key bindings")) { return; }
    if (gamepad_) {
        const auto* name = SDL_GetGamepadName(gamepad_);
        ImGui::Text("Controller %s", name ? name : "connected");
    }
    for (std::size_t i = 0; i < bindings_.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Button(rebind_ == i ? "Press a key" : SDL_GetScancodeName(bindings_[i]), {103, 0})) { rebind_ = i; }
        ImGui::SameLine();
        ImGui::TextUnformatted(actionNames[i]);
        ImGui::PopID();
    }
    if (ImGui::Button("Restore default keys")) { bindings_ = defaultKeys; rebind_.reset(); clearActions(); }
    ImGui::TreePop();
}

}  // namespace mrr
