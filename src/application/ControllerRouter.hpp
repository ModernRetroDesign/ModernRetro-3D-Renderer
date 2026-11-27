// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/ControllerProfiles.hpp>
#include <SDL3/SDL.h>
#include <functional>

namespace mrr::input {
struct Device {
    SDL_JoystickID instance{}; // Live event lookup only, never serialized.
    std::string id, name;
    bool ambiguous{}, persistentIdentity{};
    Gamepad input;
};
// SDL owner-thread input only. No emulator execution or machine-state access.
class Router {
  public:
    explicit Router(std::filesystem::path preferenceRoot = {});
    ~Router();
    Router(const Router &) = delete;
    void context(std::string system, std::string sha256 = {});
    void event(const SDL_Event &, bool accept);
    void clear();
    std::array<InputState, 4> sample(bool accept);
    const std::vector<Device> &devices() const noexcept;
    const Preferences &preferences() const noexcept;
    std::array<Player, 4> assignments() const;
    void apply(Preferences); // Validate/resolution first, then durable publication.
    void reload();
    void confirmDevice(SDL_JoystickID); // Explicit session confirmation of an assigned GUID-only device.
    unsigned requestedMask() const noexcept;
    unsigned portLimit() const noexcept;
    const std::string &diagnostic() const noexcept;
    bool persistent() const noexcept;
    std::string_view system() const noexcept;
    std::string_view game() const noexcept;
    bool neutral() const noexcept;
    bool deviceReady(std::string_view id) const noexcept;

  private:
    struct State;
    std::unique_ptr<State> state_;
};
} // namespace mrr::input
