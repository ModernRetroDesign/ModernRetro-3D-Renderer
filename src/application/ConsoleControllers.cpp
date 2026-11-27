// SPDX-License-Identifier: MIT
#include "ConsoleControllers.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
namespace mrr {
namespace {
unsigned mods(SDL_Keymod m) {
    return ((m & SDL_KMOD_CTRL) ? 1U : 0U) | ((m & SDL_KMOD_SHIFT) ? 2U : 0U) |
           ((m & SDL_KMOD_ALT) ? 4U : 0U) | ((m & SDL_KMOD_GUI) ? 8U : 0U);
}
} // namespace
ConsoleControllers::ConsoleControllers() : router_(std::make_unique<input::Router>()) {
    draft_ = router_->preferences();
    players_ = router_->assignments();
}
void ConsoleControllers::preferencesRoot(const std::filesystem::path &root) {
    router_ = std::make_unique<input::Router>(root);
    draft_ = router_->preferences();
    players_ = router_->assignments();
}
void ConsoleControllers::context(std::string s, std::string sha) {
    router_->context(std::move(s), std::move(sha));
    draft_ = router_->preferences();
    players_ = router_->assignments();
    cancel();
    editing_ = false;
    player_ = 0;
    action_ = 0;
}
void ConsoleControllers::cancel() {
    capture_.reset();
    armed_ = false;
    router_->clear();
}
void ConsoleControllers::bindKey(Action action) {
    gamepadEditor_ = false;
    beginProfile();
    capture_ = action;
    captureGamepad_ = false;
    clear();
    armed_ = router_->neutral();
}
void ConsoleControllers::map(unsigned code, input::Source source, unsigned modifiers) {
    if (!capture_)
        return;
    auto next = profile_;
    std::erase_if(next.bindings, [&](const input::Binding &b) {
        return b.action == *capture_ &&
               (captureGamepad_ ? b.source != input::Source::key : b.source == input::Source::key);
    });
    next.bindings.push_back({*capture_, source, code, modifiers});
    try {
        input::validate(next);
        profile_ = std::move(next);
        message_ = "Mapping captured. Save the profile to use it.";
        // Ephemeral smoke mappings use the same validation and router, without private IO.
        if (!router_->persistent()) {
            std::snprintf(id_.data(), id_.size(), "%s", profile_.id.c_str());
            draft_.profiles[profile_.id] = profile_;
            (captureGamepad_ ? players_[player_].profile : players_[player_].keyboardProfile) = profile_.id;
            assignmentsTo(draft_);
            router_->apply(draft_);
        }
        capture_.reset();
        armed_ = false;
        clear();
    } catch (const std::exception &e) {
        message_ = e.what();
    }
}
bool ConsoleControllers::capture(const SDL_Event &e) {
    if (!capture_)
        return false;
    if (e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_GAMEPAD_REMOVED)
        router_->event(e, false);
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) {
        cancel();
        return true;
    }
    if (!armed_) {
        armed_ = router_->neutral();
        return true;
    }
    if (!captureGamepad_ && e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat)
        map(unsigned(e.key.scancode), input::Source::key, mods(e.key.mod));
    if (captureGamepad_ &&
        (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION)) {
        const auto instance = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? e.gbutton.which : e.gaxis.which;
        const auto &devices = router_->devices();
        auto it = std::ranges::find_if(devices, [&](const input::Device &d) {
            return d.instance == instance && !d.ambiguous && d.id == players_[player_].device;
        });
        if (it != devices.end()) {
            if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
                map(e.gbutton.button, input::Source::button);
            else if (std::abs(int(e.gaxis.value)) > 22000)
                map(e.gaxis.axis,
                    e.gaxis.value > 0 ? input::Source::positiveAxis : input::Source::negativeAxis);
        }
    }
    return true;
}
std::array<InputState, 4> ConsoleControllers::sample(bool accept) {
    if (capture_ && !armed_)
        armed_ = router_->neutral();
    return router_->sample(accept && !capture_);
}
void ConsoleControllers::assignmentsTo(input::Preferences &p) {
    {
        const auto sha = gameOnly_ ? std::string(router_->game()) : std::string{};
        auto it = std::ranges::find_if(p.games, [&](const input::GamePlayers &g) {
            return g.system == router_->system() && g.gameSha256 == sha;
        });
        if (it == p.games.end())
            p.games.push_back({std::string(router_->system()), sha, players_});
        else
            it->players = players_;
    }
}
void ConsoleControllers::commitAssignments() {
    auto next = draft_;
    assignmentsTo(next);
    router_->apply(next);
    draft_ = std::move(next);
    message_ = router_->persistent() ? "Controller preferences saved privately."
                                     : "Controller preferences applied for this session.";
}
void ConsoleControllers::assignFirstDevice() {
    for (auto &d : router_->devices())
        if (!d.ambiguous) {
            players_[0].device = d.id;
            commitAssignments();
            return;
        }
}
void ConsoleControllers::beginProfile() {
    const auto &p = players_[player_];
    const auto &explicitId = gamepadEditor_ ? p.profile : p.keyboardProfile;
    try {
        profile_ = input::select(draft_, explicitId,
                                 {std::string(router_->system()), std::string(router_->game()),
                                  gamepadEditor_ ? p.device : "keyboard", player_});
        profile_.id = std::string(router_->system()) + "-player" + std::to_string(player_ + 1) +
                      (gamepadEditor_ ? "-gamepad" : "-keyboard");
        if (gameOnly_ && !router_->game().empty())
            profile_.id += "-" + std::string(router_->game().substr(0, 8));
        if (gamepadEditor_ && !p.device.empty())
            profile_.id += "-" + p.device.substr(p.device.size() > 8 ? p.device.size() - 8 : 0);
        profile_.name = "Player " + std::to_string(player_ + 1) + (gamepadEditor_ ? " gamepad" : " keyboard");
        profile_.scope = {std::string(router_->system()), gameOnly_ ? std::string(router_->game()) : "",
                          gamepadEditor_ ? p.device : "keyboard", int(player_)};
        std::snprintf(id_.data(), id_.size(), "%s", profile_.id.c_str());
        std::snprintf(name_.data(), name_.size(), "%s", profile_.name.c_str());
        editing_ = true;
        message_.clear();
    } catch (const std::exception &e) {
        message_ = e.what();
    }
}
void ConsoleControllers::editor() {
    if (!editing_)
        return;
    ImGui::InputText("Profile ID", id_.data(), id_.size());
    ImGui::InputText("Profile name", name_.data(), name_.size());
    ImGui::TextWrapped("Scope: %s, player %u%s. Keyboard and gamepad profiles are selected separately.",
                       profile_.scope.system.c_str(), player_ + 1,
                       profile_.scope.gameSha256.empty() ? "" : "; exact game only");
    auto actions = input::actions(router_->system());
    action_ = std::min(action_, unsigned(actions.size() - 1));
    if (ImGui::BeginCombo("Map action", input::name(actions[action_]).data())) {
        for (unsigned i = 0; i < actions.size(); ++i)
            if (ImGui::Selectable(input::name(actions[i]).data(), action_ == i))
                action_ = i;
        ImGui::EndCombo();
    }
    if (ImGui::Button(gamepadEditor_ ? "Capture gamepad button or axis" : "Capture keyboard key")) {
        capture_ = actions[action_];
        captureGamepad_ = gamepadEditor_;
        armed_ = false;
        clear();
    }
    if (capture_) {
        ImGui::TextWrapped(armed_ ? "Press the new input. Esc cancels."
                                  : "Release all keys, buttons and sticks to begin capture.");
        if (ImGui::Button("Cancel capture"))
            cancel();
    }
    for (const auto &b : profile_.bindings) {
        if (gamepadEditor_ == (b.source == input::Source::key))
            continue;
        ImGui::Text("%s: %s %u%s", input::name(b.action).data(), input::name(b.source).data(), b.code,
                    b.modifiers ? " (modifier chord)" : "");
    }
    if (gamepadEditor_) {
        auto axis = [](const char *label, input::Axis &a) {
            ImGui::PushID(label);
            ImGui::TextUnformatted(label);
            int source = int(a.source);
            if (ImGui::SliderInt("SDL axis", &source, 0, 5))
                a.source = unsigned(source);
            ImGui::SliderFloat("Center", &a.center, -.5F, .5F);
            ImGui::SliderFloat("Deadzone", &a.deadzone, 0, .9F);
            ImGui::SliderFloat("Sensitivity", &a.sensitivity, .25F, 4);
            ImGui::SliderFloat("Response exponent", &a.exponent, .25F, 4);
            ImGui::Checkbox("Invert", &a.inverted);
            ImGui::PopID();
        };
        axis("Horizontal", profile_.horizontal);
        axis("Vertical", profile_.vertical);
        ImGui::SliderFloat("Digital stick threshold", &profile_.digitalThreshold, .05F, 1);
        ImGui::SliderFloat("Left trigger threshold", &profile_.leftTriggerThreshold, .05F, 1);
        ImGui::SliderFloat("Right trigger threshold", &profile_.rightTriggerThreshold, .05F, 1);
        ImGui::Checkbox("Stick also drives D-pad", &profile_.stickToDpad);
        if (ImGui::Button("Use current stick center")) {
            auto it = std::ranges::find_if(
                router_->devices(), [&](const input::Device &d) { return d.id == players_[player_].device; });
            if (it != router_->devices().end()) {
                auto next = profile_;
                next.horizontal.center = it->input.axes[next.horizontal.source];
                next.vertical.center = it->input.axes[next.vertical.source];
                try {
                    input::validate(next);
                    profile_ = next;
                } catch (const std::exception &e) {
                    message_ = e.what();
                }
            }
        }
    }
    if (ImGui::Button("Save profile")) {
        try {
            auto next = profile_;
            next.id = id_.data();
            next.name = name_.data();
            input::validate(next);
            auto prefs = draft_;
            prefs.profiles[next.id] = next;
            (gamepadEditor_ ? players_[player_].profile : players_[player_].keyboardProfile) = next.id;
            assignmentsTo(prefs);
            router_->apply(prefs);
            draft_ = std::move(prefs);
            profile_ = std::move(next);
            message_ = "Profile saved and applied privately.";
        } catch (const std::exception &e) {
            message_ = e.what();
        }
    }
    ImGui::InputText("Profile import/export path", exchangePath_.data(), exchangePath_.size());
    if (ImGui::Button("Export profile to new file"))
        try {
            auto next = profile_;
            next.id = id_.data();
            next.name = name_.data();
            input::Store::exportProfile(next, std::filesystem::u8path(exchangePath_.data()));
            message_ = "Profile exported without its device identity.";
        } catch (const std::exception &e) {
            message_ = e.what();
        }
    ImGui::SameLine();
    if (ImGui::Button("Import profile for review"))
        try {
            profile_ = input::Store::importProfile(std::filesystem::u8path(exchangePath_.data()));
            std::snprintf(id_.data(), id_.size(), "%s", profile_.id.c_str());
            std::snprintf(name_.data(), name_.size(), "%s", profile_.name.c_str());
            message_ = "Profile imported for review; Save profile applies it.";
        } catch (const std::exception &e) {
            message_ = e.what();
        }
}
void ConsoleControllers::panel(ControllerLayout, bool paused, unsigned currentMask) {
    if (!ImGui::TreeNode("Controllers and saved profiles"))
        return;
    if (!router_->diagnostic().empty())
        ImGui::TextWrapped("Input unavailable: %s", router_->diagnostic().c_str());
    if (ImGui::Button("Reload saved preferences"))
        try {
            router_->reload();
            draft_ = router_->preferences();
            players_ = router_->assignments();
            editing_ = false;
        } catch (const std::exception &e) {
            message_ = e.what();
        }
    ImGui::Checkbox("Assignments for this exact game only", &gameOnly_);
    for (unsigned i = 0; i < 4; ++i) {
        auto &p = players_[i];
        ImGui::PushID(int(i));
        ImGui::SeparatorText(("Player " + std::to_string(i + 1)).c_str());
        ImGui::Checkbox("Enabled", &p.enabled);
        ImGui::SameLine();
        ImGui::Checkbox("Owns keyboard", &p.keyboard);
        int port = int(p.port) + 1;
        if (ImGui::SliderInt("Native port", &port, 1, int(router_->portLimit())))
            p.port = unsigned(port - 1);
        std::string label = p.device.empty() ? "No gamepad" : "Saved device (disconnected)";
        for (auto &d : router_->devices())
            if (d.id == p.device)
                label = d.name;
        if (ImGui::BeginCombo("Device", label.c_str())) {
            if (ImGui::Selectable("No gamepad", p.device.empty()))
                p.device.clear();
            for (auto &d : router_->devices()) {
                ImGui::PushID(int(d.instance));
                ImGui::BeginDisabled(d.ambiguous);
                if (ImGui::Selectable(d.name.c_str(), p.device == d.id))
                    p.device = d.id;
                ImGui::EndDisabled();
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        auto selection = [&](const char *name, std::string &id) {
            if (ImGui::BeginCombo(name, id.empty() ? "Automatic/default" : id.c_str())) {
                if (ImGui::Selectable("Automatic/default", id.empty()))
                    id.clear();
                for (auto &[key, profile] : draft_.profiles) {
                    static_cast<void>(profile);
                    if (ImGui::Selectable(key.c_str(), id == key))
                        id = key;
                }
                ImGui::EndCombo();
            }
        };
        selection("Keyboard profile", p.keyboardProfile);
        selection("Gamepad profile", p.profile);
        ImGui::PopID();
    }
    if (ImGui::Button("Save player assignments"))
        try {
            commitAssignments();
        } catch (const std::exception &e) {
            message_ = e.what();
        }
    ImGui::Text("Native connected mask %u; saved requested mask %u", currentMask, router_->requestedMask());
    ImGui::BeginDisabled(!paused || router_->requestedMask() == currentMask);
    if (ImGui::Button("Apply native controller connections"))
        portRequest_ = router_->requestedMask();
    ImGui::EndDisabled();
    if (!paused)
        ImGui::TextWrapped(
            "Pause before changing native controller connections. Existing ports continue independently.");
    for (auto &d : router_->devices()) {
        if (d.ambiguous || !d.persistentIdentity) {
            ImGui::TextWrapped("%s: %s", d.name.c_str(),
                               d.ambiguous ? "Indistinguishable device identities; routing disabled."
                                           : "No stable serial/path. Save assignments to confirm this device "
                                             "for this session; reconnect requires confirmation.");
            if (!d.ambiguous) {
                ImGui::PushID(int(d.instance));
                if (ImGui::Button("Confirm saved device assignment"))
                    try {
                        router_->confirmDevice(d.instance);
                        message_ = "Device confirmed for its saved player; other players remain unchanged.";
                    } catch (const std::exception &e) {
                        message_ = e.what();
                    }
                ImGui::PopID();
            }
        }
    }
    int player = int(player_) + 1;
    if (ImGui::SliderInt("Edit player profile", &player, 1, 4)) {
        player_ = unsigned(player - 1);
        editing_ = false;
        cancel();
    }
    if (ImGui::Checkbox("Edit gamepad mappings", &gamepadEditor_)) {
        editing_ = false;
        cancel();
    }
    if (ImGui::Button("Create/edit selected profile"))
        beginProfile();
    editor();
    if (!message_.empty())
        ImGui::TextWrapped("%s", message_.c_str());
    if (router_->system() == "ps1")
        ImGui::TextWrapped("Digital PS1 controllers only. Stick input can drive the D-pad; DualShock analog "
                           "mode is unavailable.");
    ImGui::TreePop();
}
} // namespace mrr
