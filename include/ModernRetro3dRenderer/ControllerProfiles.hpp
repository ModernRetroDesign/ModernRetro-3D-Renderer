// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Emulator.hpp>
#include <array>
#include <bitset>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mrr::input {
inline constexpr unsigned keyCount = 512, buttonCount = 26, axisCount = 6;
enum class Action {
    left,
    right,
    up,
    down,
    primary,
    secondary,
    select,
    start,
    third,
    faceX,
    faceY,
    shoulderL,
    shoulderR,
    triggerZ,
    cameraUp,
    cameraDown,
    cameraLeft,
    cameraRight,
    triggerL2,
    triggerR2,
    count
};
enum class Source { key, button, positiveAxis, negativeAxis };
struct Binding {
    Action action{};
    Source source{};
    unsigned code{}, modifiers{};
    float threshold = .37F;
    bool operator==(const Binding &) const = default;
};
struct Axis {
    unsigned source{};
    float center{}, deadzone = .15F, sensitivity = 1, exponent = 1;
    bool inverted{};
    bool operator==(const Axis &) const = default;
};
struct Scope {
    std::string system, gameSha256, device;
    int player = -1;
    bool operator==(const Scope &) const = default;
};
struct Profile {
    unsigned version = 1;
    std::string id, name;
    Scope scope;
    std::vector<Binding> bindings;
    Axis horizontal{0}, vertical{1};
    float digitalThreshold = .37F, leftTriggerThreshold = .37F, rightTriggerThreshold = .37F;
    // Optional keyboard analog controls, normal SDL scancodes. Zero disables.
    unsigned analogLeft{}, analogRight{}, analogUp{}, analogDown{};
    bool stickToDpad = true;
    bool operator==(const Profile &) const = default;
};
struct Player {
    unsigned port{};
    bool enabled{}, keyboard{};
    std::string device, profile, keyboardProfile;
    bool operator==(const Player &) const = default;
};
struct GamePlayers {
    std::string system, gameSha256;
    std::array<Player, 4> players;
    bool operator==(const GamePlayers &) const = default;
};
struct Preferences {
    unsigned version = 1;
    std::map<std::string, Profile> profiles;
    std::array<Player, 4> players{{{0, true, true}, {1}, {2}, {3}}};
    std::vector<GamePlayers> games;
    bool operator==(const Preferences &) const = default;
};
struct Context {
    std::string system, gameSha256, device;
    unsigned player{};
};
struct Keyboard {
    std::bitset<keyCount> held, pressed;
    std::array<unsigned, keyCount> pressedModifiers{};
    unsigned modifiers{};
};
struct Gamepad {
    bool connected{};
    std::bitset<buttonCount> held, pressed;
    std::array<float, axisCount> axes{};
};
std::string_view name(Action) noexcept;
std::string_view name(Source) noexcept;
std::vector<Action> actions(std::string_view system);
ControllerLayout layout(std::string_view system);
Profile defaults(std::string_view system);
void validate(const Profile &);
void validate(const Preferences &);
float transform(float raw, const Axis &) noexcept;
InputState evaluate(const Profile &, const Keyboard &, const Gamepad &, bool keyboard, bool gamepad);
InputState combine(const InputState &keyboard, const InputState &gamepad) noexcept;
// Resolution is cached by the SDL owner, not performed for every polled axis.
Profile select(const Preferences &, std::string_view explicitId, const Context &);
std::array<Player, 4> players(const Preferences &, std::string_view system, std::string_view gameSha256);
std::string serialize(const Profile &, bool privateDevice = false);
Profile parseProfile(std::string_view);
std::string serialize(const Preferences &);
Preferences parsePreferences(std::string_view);

// Private preference files, using the existing confined atomic host IO. No
// emulator object, save-state API, game-memory write or native callback.
class Store {
  public:
    explicit Store(std::filesystem::path root);
    ~Store();
    Store(const Store &) = delete;
    Preferences load();
    void save(const Preferences &);
    const std::filesystem::path &root() const noexcept;
    static void exportProfile(const Profile &, const std::filesystem::path &newFile);
    static Profile importProfile(const std::filesystem::path &);

  private:
    struct State;
    std::unique_ptr<State> state_;
};
} // namespace mrr::input
