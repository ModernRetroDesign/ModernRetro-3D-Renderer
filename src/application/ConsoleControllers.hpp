// SPDX-License-Identifier: MIT
#pragma once
#include "ControllerRouter.hpp"
#include <imgui.h>
#include <utility>
namespace mrr {
class ConsoleControllers {
  public:
    using Action = input::Action;
    static constexpr auto primary = Action::primary;
    ConsoleControllers();
    void preferencesRoot(const std::filesystem::path &);
    void context(std::string system, std::string sha = {});
    void bindKey(Action);
    bool capture(const SDL_Event &);
    bool capturing() const noexcept {return capture_.has_value();}
    void event(const SDL_Event &e, bool accept) { router_->event(e, accept); }
    void clear() { router_->clear(); }
    void cancel();
    std::array<InputState, 4> sample(bool accept);
    InputState consume(bool accept, ControllerLayout = ControllerLayout::unavailable) {
        return sample(accept)[0];
    }
    void panel(ControllerLayout, bool paused = true, unsigned currentMask = 1);
    std::optional<unsigned> takePortRequest() { return std::exchange(portRequest_, {}); }
    input::Router &router() { return *router_; }
    void assignFirstDevice(); // Explicit test/user selection, never arrival policy.
  private:
    void assignmentsTo(input::Preferences &);
    void commitAssignments();
    void editor();
    void beginProfile();
    void map(unsigned code, input::Source, unsigned mods = 0);
    std::unique_ptr<input::Router> router_;
    input::Preferences draft_;
    std::array<input::Player, 4> players_;
    input::Profile profile_;
    std::optional<Action> capture_;
    bool captureGamepad_{}, armed_{}, editing_{}, gameOnly_{};
    unsigned player_{}, action_{};
    bool gamepadEditor_{};
    std::array<char, 97> id_{}, name_{};
    std::array<char, 1024> exchangePath_{};
    std::string message_;
    std::optional<unsigned> portRequest_;
};
} // namespace mrr
