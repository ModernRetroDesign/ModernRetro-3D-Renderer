#include "ArenaInput.hpp"

#include <iostream>
#include <memory>
#include <stdexcept>

namespace mrr {
namespace {

struct VirtualPad {
    VirtualPad() {
        SDL_VirtualJoystickDesc desc{};
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.axis_mask = (1U << SDL_GAMEPAD_AXIS_COUNT) - 1;
        desc.button_mask = (1U << SDL_GAMEPAD_BUTTON_COUNT) - 1;
        desc.name = "ModernRetro3dRenderer test controller";
        id = SDL_AttachVirtualJoystick(&desc);
        if (!id) { throw std::runtime_error(std::string("Attaching virtual controller: ") + SDL_GetError()); }
    }
    ~VirtualPad() { SDL_DetachVirtualJoystick(id); }
    SDL_JoystickID id{};
};
}  // namespace

void testArenaControllerInput() {
    const VirtualPad device;
    ArenaInput input(device.id);
    const std::unique_ptr<SDL_Joystick, decltype(&SDL_CloseJoystick)> joystick(SDL_OpenJoystick(device.id), SDL_CloseJoystick);
    if (!joystick || !SDL_SetJoystickVirtualAxis(joystick.get(), SDL_GAMEPAD_AXIS_LEFTY, -23000) ||
        !SDL_SetJoystickVirtualAxis(joystick.get(), SDL_GAMEPAD_AXIS_RIGHTX, 21000) ||
        !SDL_SetJoystickVirtualButton(joystick.get(), SDL_GAMEPAD_BUTTON_SOUTH, true)) {
        throw std::runtime_error(std::string("Sending virtual controller input: ") + SDL_GetError());
    }
    SDL_UpdateJoysticks();
    SDL_Event event;
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_UP) == 1) {
        input.gamepadEvent(event, true);
    }
    const auto controls = input.consume({}, false, false);
    if (controls.moveZ > -0.5F || !controls.jumpPressed || input.turn(false).x < 0.45F ||
        input.consume({}, false, false).jumpPressed || input.consume({}, false, true).moveZ != 0) {
        throw std::runtime_error("Virtual controller axes, action edges or UI capture did not reach the input mapping");
    }
    std::cout << "SDL virtual gamepad passed: movement, camera axis, one-shot jump and UI capture.\n";
}

}  // namespace mrr
