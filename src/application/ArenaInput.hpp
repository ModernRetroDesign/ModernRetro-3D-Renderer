#pragma once

#include <ModernRetro3dRenderer/ArenaPresentation.hpp>
#include <ModernRetro3dRenderer/Emulator.hpp>
#include <SDL3/SDL.h>

#include <bitset>

namespace mrr {

enum class ArenaAction {
    left, right, forward, back, run, jump, melee, fire, interact, yawLeft, yawRight, pitchUp, pitchDown,
    camera, representation, pause, reset, count
};

class ArenaInput {
public:
    explicit ArenaInput(SDL_JoystickID preferred = 0);
    ~ArenaInput();
    ArenaInput(const ArenaInput&) = delete;
    ArenaInput& operator=(const ArenaInput&) = delete;
    void gamepadEvent(const SDL_Event& event, bool acceptActions);
    bool keyboardEvent(const SDL_KeyboardEvent& event, bool acceptActions);
    InputState consume(const CameraState& camera, bool relative, bool blocked);
    Vec2 turn(bool blocked) const;
    bool take(ArenaAction action);
    void clearActions() noexcept;
    void requestSpawn() noexcept { spawn_ = true; }
    void bindingPanel();

private:
    static constexpr std::size_t count = static_cast<std::size_t>(ArenaAction::count);
    void connect();
    bool held(ArenaAction action) const;
    std::array<SDL_Scancode, count> bindings_;
    std::bitset<SDL_SCANCODE_COUNT> heldKeys_;
    std::bitset<count> pending_;
    SDL_Gamepad* gamepad_{};
    SDL_JoystickID preferred_{};
    std::optional<std::size_t> rebind_;
    bool spawn_{};
};

void testArenaControllerInput();

}  // namespace mrr
