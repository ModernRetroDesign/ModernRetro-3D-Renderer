// SPDX-License-Identifier: MIT
#include "../project/ProjectIo.hpp"
#include <ModernRetro3dRenderer/ControllerProfiles.hpp>
#include <algorithm>
#include <cmath>
#include <set>
#include <tuple>

namespace mrr::input {
namespace {
using Json = project::Json;
constexpr std::array actionNames{"left",        "right",       "up",           "down",  "primary",
                                 "secondary",   "select",      "start",        "third", "face-x",
                                 "face-y",      "shoulder-l",  "shoulder-r",   "z",     "camera-up",
                                 "camera-down", "camera-left", "camera-right", "l2",    "r2"};
constexpr std::array sourceNames{"key", "button", "positive-axis", "negative-axis"};
void need(bool ok, std::string_view why) {
    if (!ok)
        throw std::runtime_error("Controller profile: " + std::string(why));
}
bool systemKnown(std::string_view s) { return layout(s) != ControllerLayout::unavailable; }
void text(std::string_view s, std::size_t max, bool empty = false) {
    need((empty || !s.empty()) && s.size() <= max, "invalid text length");
    need(std::ranges::none_of(s, [](unsigned char c) { return c < 32 || c == 127; }),
         "control character in text");
}
bool keyAllowed(unsigned k) {
    return k > 0 && k < keyCount && k != 41 && !(k >= 58 && k <= 69) && k != 19 && k != 21 && k != 55;
}
bool finite(float v) { return std::isfinite(v); }
unsigned number(const Json &j, unsigned maximum) {
    need(j.is_number_unsigned() || (j.is_number_integer() && j.get<std::int64_t>() >= 0),
         "expected nonnegative integer");
    const auto value = j.get<std::uint64_t>();
    need(value <= maximum, "integer outside supported range");
    return unsigned(value);
}
int scopePlayer(const Json &j) {
    need(j.is_number_integer(), "expected integer player scope");
    if (j.is_number_unsigned())
        return int(number(j, 3));
    const auto value = j.get<std::int64_t>();
    need(value >= -1 && value <= 3, "invalid player scope");
    return int(value);
}
Json parse(std::string_view bytes) {
    return Json::parse(bytes, [](int depth, Json::parse_event_t, Json &) {
        need(depth <= 16, "document nesting too deep");
        return true;
    });
}
void axisValid(const Axis &a) {
    need(a.source < axisCount && finite(a.center) && std::abs(a.center) <= .5F && finite(a.deadzone) &&
             a.deadzone >= 0 && a.deadzone < .95F && finite(a.sensitivity) && a.sensitivity > 0 &&
             a.sensitivity <= 4 && finite(a.exponent) && a.exponent >= .25F && a.exponent <= 4,
         "invalid axis calibration");
}
void threshold(float v) { need(finite(v) && v >= .05F && v <= 1, "invalid threshold"); }
template <class T, std::size_t N>
T enumValue(std::string_view value, const std::array<const char *, N> &names) {
    for (unsigned i = 0; i < N; ++i)
        if (value == names[i])
            return static_cast<T>(i);
    throw std::runtime_error("Controller profile: unknown enum");
}
Json axisJson(const Axis &a) {
    return {{"source", a.source},           {"center", a.center},     {"deadzone", a.deadzone},
            {"sensitivity", a.sensitivity}, {"exponent", a.exponent}, {"inverted", a.inverted}};
}
Axis readAxis(const Json &j) {
    return {number(j.at("source"), 5),        j.at("center").get<float>(),   j.at("deadzone").get<float>(),
            j.at("sensitivity").get<float>(), j.at("exponent").get<float>(), j.at("inverted").get<bool>()};
}
Json profileJson(const Profile &p, bool device) {
    Json bindings = Json::array();
    for (auto &b : p.bindings)
        bindings.push_back({{"action", name(b.action)},
                            {"source", name(b.source)},
                            {"code", b.code},
                            {"modifiers", b.modifiers},
                            {"threshold", b.threshold}});
    return {{"format", "mrr-controller-profile"},
            {"version", p.version},
            {"id", p.id},
            {"name", p.name},
            {"scope",
             {{"system", p.scope.system},
              {"gameSha256", p.scope.gameSha256},
              {"device", device ? p.scope.device : ""},
              {"player", p.scope.player}}},
            {"bindings", bindings},
            {"horizontal", axisJson(p.horizontal)},
            {"vertical", axisJson(p.vertical)},
            {"digitalThreshold", p.digitalThreshold},
            {"leftTriggerThreshold", p.leftTriggerThreshold},
            {"rightTriggerThreshold", p.rightTriggerThreshold},
            {"analogKeys", {p.analogLeft, p.analogRight, p.analogUp, p.analogDown}},
            {"stickToDpad", p.stickToDpad}};
}
Profile readProfile(const Json &j) {
    need(j.at("format") == "mrr-controller-profile", "wrong profile format");
    Profile p;
    p.version = number(j.at("version"), 1);
    p.id = j.at("id");
    p.name = j.at("name");
    auto &s = j.at("scope");
    p.scope = {s.at("system"), s.at("gameSha256"), s.at("device"), scopePlayer(s.at("player"))};
    const auto &bs = j.at("bindings");
    need(bs.is_array() && bs.size() <= 96, "too many bindings");
    for (auto &b : bs)
        p.bindings.push_back({enumValue<Action>(b.at("action").get<std::string>(), actionNames),
                              enumValue<Source>(b.at("source").get<std::string>(), sourceNames),
                              number(b.at("code"), 511), number(b.at("modifiers"), 15), b.at("threshold")});
    p.horizontal = readAxis(j.at("horizontal"));
    p.vertical = readAxis(j.at("vertical"));
    p.digitalThreshold = j.at("digitalThreshold");
    p.leftTriggerThreshold = j.at("leftTriggerThreshold");
    p.rightTriggerThreshold = j.at("rightTriggerThreshold");
    auto &keys = j.at("analogKeys");
    need(keys.is_array() && keys.size() == 4, "invalid analog keys");
    p.analogLeft = number(keys[0], 511);
    p.analogRight = number(keys[1], 511);
    p.analogUp = number(keys[2], 511);
    p.analogDown = number(keys[3], 511);
    p.stickToDpad = j.at("stickToDpad");
    validate(p);
    return p;
}
Json playerJson(const Player &p) {
    return {{"port", p.port},     {"enabled", p.enabled}, {"keyboard", p.keyboard},
            {"device", p.device}, {"profile", p.profile}, {"keyboardProfile", p.keyboardProfile}};
}
std::array<Player, 4> readPlayers(const Json &j) {
    need(j.is_array() && j.size() == 4, "four player slots required");
    std::array<Player, 4> result;
    for (unsigned i = 0; i < 4; ++i) {
        auto &p = j[i];
        result[i] = {number(p.at("port"), 3), p.at("enabled"), p.at("keyboard"),
                     p.at("device"),          p.at("profile"), p.at("keyboardProfile")};
    }
    return result;
}
Json playerArray(const std::array<Player, 4> &a) {
    Json j = Json::array();
    for (auto &p : a)
        j.push_back(playerJson(p));
    return j;
}
void playersValid(const std::array<Player, 4> &a, const Preferences &p) {
    std::set<unsigned> ports;
    std::set<std::string> devices;
    unsigned keyboards = 0;
    for (auto &s : a) {
        need(s.port < 4, "invalid native port");
        text(s.device, 256, true);
        text(s.profile, 96, true);
        text(s.keyboardProfile, 96, true);
        if (!s.profile.empty())
            need(p.profiles.contains(s.profile), "missing gamepad profile");
        if (!s.keyboardProfile.empty())
            need(p.profiles.contains(s.keyboardProfile), "missing keyboard profile");
        if (!s.enabled)
            continue;
        need(ports.insert(s.port).second, "two players assigned one port");
        if (s.keyboard)
            ++keyboards;
        if (!s.device.empty())
            need(devices.insert(s.device).second, "one device assigned to two players");
    }
    need(keyboards <= 1, "keyboard must have one player owner");
}
void put(InputState &o, Action a, bool v) {
    switch (a) {
    case Action::left:
        o.left |= v;
        break;
    case Action::right:
        o.right |= v;
        break;
    case Action::up:
        o.up |= v;
        break;
    case Action::down:
        o.down |= v;
        break;
    case Action::primary:
        o.primary |= v;
        break;
    case Action::secondary:
        o.secondary |= v;
        break;
    case Action::select:
        o.select |= v;
        break;
    case Action::start:
        o.start |= v;
        break;
    case Action::third:
        o.tertiary |= v;
        break;
    case Action::faceX:
        o.faceX |= v;
        break;
    case Action::faceY:
        o.faceY |= v;
        break;
    case Action::shoulderL:
        o.shoulderL |= v;
        break;
    case Action::shoulderR:
        o.shoulderR |= v;
        break;
    case Action::triggerZ:
        o.triggerZ |= v;
        break;
    case Action::cameraUp:
        o.cameraUp |= v;
        break;
    case Action::cameraDown:
        o.cameraDown |= v;
        break;
    case Action::cameraLeft:
        o.cameraLeft |= v;
        break;
    case Action::cameraRight:
        o.cameraRight |= v;
        break;
    case Action::triggerL2:
        o.triggerL2 |= v;
        break;
    case Action::triggerR2:
        o.triggerR2 |= v;
        break;
    default:
        break;
    }
}
bool matches(const Scope &s, const Context &c) {
    return (s.system.empty() || s.system == c.system) &&
           (s.gameSha256.empty() || s.gameSha256 == c.gameSha256) &&
           (s.device.empty() || s.device == c.device) && (s.player < 0 || unsigned(s.player) == c.player);
}
} // namespace
std::string_view name(Action a) noexcept {
    return unsigned(a) < actionNames.size() ? actionNames[unsigned(a)] : "invalid";
}
std::string_view name(Source s) noexcept {
    return unsigned(s) < sourceNames.size() ? sourceNames[unsigned(s)] : "invalid";
}
ControllerLayout layout(std::string_view s) {
    if (s == "gameboy" || s == "gameboy-color")
        return ControllerLayout::gameBoy;
    if (s == "nes" || s == "nes-ntsc" || s == "nes-pal" || s == "famicom")
        return ControllerLayout::nes;
    if (s == "master-system" || s == "mark-iii")
        return ControllerLayout::masterSystem;
    if (s == "mega-drive" || s == "genesis")
        return ControllerLayout::megaDriveThreeButton;
    if (s == "snes" || s == "super-famicom")
        return ControllerLayout::snes;
    if (s == "gba")
        return ControllerLayout::gba;
    if (s == "n64")
        return ControllerLayout::n64;
    if (s == "ps1")
        return ControllerLayout::playStation;
    return ControllerLayout::unavailable;
}
std::vector<Action> actions(std::string_view s) {
    need(systemKnown(s), "unknown console");
    const auto kind = layout(s);
    std::vector<Action> a{Action::left,    Action::right,     Action::up,   Action::down,
                          Action::primary, Action::secondary, Action::start};
    if (kind != ControllerLayout::masterSystem && kind != ControllerLayout::megaDriveThreeButton)
        a.push_back(Action::select);
    if (kind == ControllerLayout::megaDriveThreeButton)
        a.push_back(Action::third);
    if (kind == ControllerLayout::snes || s == "ps1") {
        a.push_back(Action::faceX);
        a.push_back(Action::faceY);
    }
    if (kind == ControllerLayout::snes || s == "gba" || s == "n64" || s == "ps1") {
        a.push_back(Action::shoulderL);
        a.push_back(Action::shoulderR);
    }
    if (s == "n64") {
        a.push_back(Action::triggerZ);
        a.push_back(Action::cameraUp);
        a.push_back(Action::cameraDown);
        a.push_back(Action::cameraLeft);
        a.push_back(Action::cameraRight);
    }
    if (s == "ps1") {
        a.push_back(Action::triggerL2);
        a.push_back(Action::triggerR2);
    }
    return a;
}
Profile defaults(std::string_view s) {
    Profile p;
    p.id = "default-" + std::string(s);
    p.name = "Default " + std::string(s);
    p.scope.system = s;
    constexpr std::array<unsigned, 20> keys{80, 79, 82, 81,  29, 27, 42, 40, 6,  25,
                                            5,  20, 8,  225, 12, 14, 13, 15, 23, 24};
    constexpr std::array<unsigned, 20> buttons{13, 14, 11, 12, 0, 1, 4, 6, 2, 2,
                                               3,  9,  10, 9,  3, 1, 2, 0, 9, 10};
    for (auto a : actions(s)) {
        p.bindings.push_back({a, Source::key, keys[unsigned(a)]});
        // C buttons and analog triggers use their own axes, not shared face buttons.
        if (a >= Action::cameraUp && a <= Action::cameraRight)
            continue;
        if (a == Action::triggerZ || a == Action::triggerL2 || a == Action::triggerR2)
            continue;
        p.bindings.push_back({a, Source::button, buttons[unsigned(a)]});
    }
    if (s == "n64") {
        p.analogLeft = 4;
        p.analogRight = 7;
        p.analogUp = 26;
        p.analogDown = 22;
        p.stickToDpad = false;
        p.bindings.push_back({Action::triggerZ, Source::positiveAxis, 4});
        p.bindings.push_back({Action::cameraUp, Source::negativeAxis, 3});
        p.bindings.push_back({Action::cameraDown, Source::positiveAxis, 3});
        p.bindings.push_back({Action::cameraLeft, Source::negativeAxis, 2});
        p.bindings.push_back({Action::cameraRight, Source::positiveAxis, 2});
    }
    if (s == "ps1") {
        p.bindings.push_back({Action::triggerL2, Source::positiveAxis, 4});
        p.bindings.push_back({Action::triggerR2, Source::positiveAxis, 5});
    }
    validate(p);
    return p;
}
void validate(const Profile &p) {
    need(p.version == 1, "unsupported profile version");
    project::identifier(p.id);
    text(p.name, 96);
    need(p.scope.system.empty() || systemKnown(p.scope.system), "unknown console scope");
    need(p.scope.gameSha256.empty() || project::digest(p.scope.gameSha256), "invalid game identity");
    need(p.scope.gameSha256.empty() || !p.scope.system.empty(), "game scope requires a console");
    text(p.scope.device, 256, true);
    need(p.scope.player >= -1 && p.scope.player < 4, "invalid player scope");
    need(p.bindings.size() <= 96, "too many bindings");
    axisValid(p.horizontal);
    axisValid(p.vertical);
    need(p.horizontal.source != p.vertical.source, "horizontal and vertical axes conflict");
    threshold(p.digitalThreshold);
    threshold(p.leftTriggerThreshold);
    threshold(p.rightTriggerThreshold);
    std::set<std::tuple<Source, unsigned, unsigned>> used;
    auto allowed = p.scope.system.empty()
                       ? std::vector<Action>{Action::left,    Action::right,     Action::up,   Action::down,
                                             Action::primary, Action::secondary, Action::start}
                       : actions(p.scope.system);
    for (auto &b : p.bindings) {
        need(std::ranges::find(allowed, b.action) != allowed.end(), "action unavailable for console scope");
        need(unsigned(b.source) < sourceNames.size(), "unknown source");
        threshold(b.threshold);
        need(b.modifiers <= 15 && (b.source == Source::key || b.modifiers == 0), "invalid binding modifiers");
        need(b.source == Source::key      ? keyAllowed(b.code)
             : b.source == Source::button ? b.code < buttonCount
                                          : b.code < axisCount,
             "invalid or reserved input");
        need(used.emplace(b.source, b.code, b.modifiers).second, "input binding conflict");
    }
    std::set<unsigned> analogKeys;
    for (auto k : {p.analogLeft, p.analogRight, p.analogUp, p.analogDown})
        if (k) {
            need(keyAllowed(k) && analogKeys.insert(k).second, "invalid or duplicate analog key");
            need(!used.contains({Source::key, k, 0}), "analog key conflicts with a button");
        }
}
void validate(const Preferences &p) {
    need(p.version == 1 && p.profiles.size() <= 128 && p.games.size() <= 256,
         "unsupported or oversized preferences");
    for (auto &[id, profile] : p.profiles) {
        need(id == profile.id, "profile key mismatch");
        validate(profile);
    }
    playersValid(p.players, p);
    std::set<std::pair<std::string, std::string>> games;
    for (auto &g : p.games) {
        need(systemKnown(g.system) && (g.gameSha256.empty() || project::digest(g.gameSha256)),
             "invalid console/game override");
        need(games.emplace(g.system, g.gameSha256).second, "duplicate game override");
        playersValid(g.players, p);
    }
}
float transform(float raw, const Axis &a) noexcept {
    if (!finite(raw))
        return 0;
    float v = std::clamp(raw, -1.F, 1.F) - a.center;
    const float range = v >= 0 ? 1 - a.center : 1 + a.center;
    v = std::clamp(v / range, -1.F, 1.F);
    if (std::abs(v) <= a.deadzone)
        return 0;
    v = std::copysign(std::pow((std::abs(v) - a.deadzone) / (1 - a.deadzone), a.exponent) * a.sensitivity, v);
    return std::clamp(a.inverted ? -v : v, -1.F, 1.F);
}
InputState evaluate(const Profile &p, const Keyboard &k, const Gamepad &g, bool keyboard, bool gamepad) {
    InputState out;
    gamepad = gamepad && g.connected;
    const auto key = [&](unsigned code, unsigned required) {
        const auto matches = [&](unsigned mods) {
            mods &= 15U;
            return required ? mods == required : (mods & 13U) == 0;
        };
        return keyboard && ((k.held[code] && matches(k.modifiers)) ||
                            (k.pressed[code] && matches(k.pressedModifiers[code])));
    };
    for (auto &b : p.bindings) {
        bool held = false;
        if (b.source == Source::key && keyboard) {
            held = key(b.code, b.modifiers);
        }
        if (b.source == Source::button && gamepad)
            held = g.held[b.code] || g.pressed[b.code];
        if ((b.source == Source::positiveAxis || b.source == Source::negativeAxis) && gamepad) {
            auto value = g.axes[b.code];
            const float t = b.code == 4   ? p.leftTriggerThreshold
                            : b.code == 5 ? p.rightTriggerThreshold
                                          : b.threshold;
            held = finite(value) && (b.source == Source::positiveAxis ? value >= t : value <= -t);
        }
        put(out, b.action, held);
    }
    float x = gamepad ? transform(g.axes[p.horizontal.source], p.horizontal) : 0;
    float y = gamepad ? -transform(g.axes[p.vertical.source], p.vertical) : 0;
    if (keyboard) {
        if (p.analogLeft && key(p.analogLeft, 0))
            x -= 1;
        if (p.analogRight && key(p.analogRight, 0))
            x += 1;
        if (p.analogUp && key(p.analogUp, 0))
            y += 1;
        if (p.analogDown && key(p.analogDown, 0))
            y -= 1;
    }
    if (p.scope.system == "n64") {
        out.analogX = std::clamp(x, -1.F, 1.F);
        out.analogY = std::clamp(y, -1.F, 1.F);
    }
    if (p.stickToDpad) {
        out.left |= x <= -p.digitalThreshold;
        out.right |= x >= p.digitalThreshold;
        out.up |= y >= p.digitalThreshold;
        out.down |= y <= -p.digitalThreshold;
    }
    out.jumpPressed = out.primary;
    return out;
}
InputState combine(const InputState &a, const InputState &b) noexcept {
    InputState o;
    for (unsigned i = 0; i < unsigned(Action::count); ++i) {
        const auto action = Action(i);
        InputState one = a, two = b;
        // Explicit fields avoid padding, aliasing and layout assumptions.
        bool value = false;
        switch (action) {
#define MRR_INPUT_FIELD(A, F)                                                                                \
    case Action::A:                                                                                          \
        value = one.F || two.F;                                                                              \
        break
            MRR_INPUT_FIELD(left, left);
            MRR_INPUT_FIELD(right, right);
            MRR_INPUT_FIELD(up, up);
            MRR_INPUT_FIELD(down, down);
            MRR_INPUT_FIELD(primary, primary);
            MRR_INPUT_FIELD(secondary, secondary);
            MRR_INPUT_FIELD(select, select);
            MRR_INPUT_FIELD(start, start);
            MRR_INPUT_FIELD(third, tertiary);
            MRR_INPUT_FIELD(faceX, faceX);
            MRR_INPUT_FIELD(faceY, faceY);
            MRR_INPUT_FIELD(shoulderL, shoulderL);
            MRR_INPUT_FIELD(shoulderR, shoulderR);
            MRR_INPUT_FIELD(triggerZ, triggerZ);
            MRR_INPUT_FIELD(cameraUp, cameraUp);
            MRR_INPUT_FIELD(cameraDown, cameraDown);
            MRR_INPUT_FIELD(cameraLeft, cameraLeft);
            MRR_INPUT_FIELD(cameraRight, cameraRight);
            MRR_INPUT_FIELD(triggerL2, triggerL2);
            MRR_INPUT_FIELD(triggerR2, triggerR2);
#undef MRR_INPUT_FIELD
        default:
            break;
        }
        put(o, action, value);
    }
    o.analogX = std::clamp(a.analogX + b.analogX, -1.F, 1.F);
    o.analogY = std::clamp(a.analogY + b.analogY, -1.F, 1.F);
    o.jumpPressed = a.jumpPressed || b.jumpPressed;
    return o;
}
Profile select(const Preferences &p, std::string_view explicitId, const Context &c) {
    need(systemKnown(c.system) && c.player < 4, "invalid selection context");
    if (!explicitId.empty()) {
        auto it = p.profiles.find(std::string(explicitId));
        need(it != p.profiles.end(), "profile missing");
        need(matches(it->second.scope, c), "profile scope does not match player");
        return it->second;
    }
    const Profile *best = nullptr;
    int bestScore = -1;
    bool ambiguous = false;
    for (auto &[id, v] : p.profiles) {
        static_cast<void>(id);
        if (!matches(v.scope, c))
            continue;
        const int score = (!v.scope.system.empty() ? 1 : 0) + (!v.scope.gameSha256.empty() ? 8 : 0) +
                          (!v.scope.device.empty() ? 4 : 0) + (v.scope.player >= 0 ? 2 : 0);
        if (score == bestScore)
            ambiguous = true;
        if (score > bestScore) {
            best = &v;
            bestScore = score;
            ambiguous = false;
        }
    }
    need(!ambiguous, "ambiguous matching profiles; select one explicitly");
    return best ? *best : defaults(c.system);
}
std::array<Player, 4> players(const Preferences &p, std::string_view s, std::string_view sha) {
    for (auto &g : p.games)
        if (g.system == s && g.gameSha256 == sha)
            return g.players;
    for (const auto &g : p.games)
        if (g.system == s && g.gameSha256.empty())
            return g.players;
    return p.players;
}
std::string serialize(const Profile &p, bool device) {
    validate(p);
    return profileJson(p, device).dump(2);
}
Profile parseProfile(std::string_view bytes) {
    need(bytes.size() <= 65536, "profile too large");
    return readProfile(parse(bytes));
}
std::string serialize(const Preferences &p) {
    validate(p);
    Json profiles = Json::array(), games = Json::array();
    for (auto &[id, v] : p.profiles) {
        static_cast<void>(id);
        profiles.push_back(profileJson(v, true));
    }
    for (auto &g : p.games)
        games.push_back(
            {{"system", g.system}, {"gameSha256", g.gameSha256}, {"players", playerArray(g.players)}});
    Json j = {{"format", "mrr-controller-preferences"},
              {"version", p.version},
              {"profiles", profiles},
              {"players", playerArray(p.players)},
              {"games", games}};
    auto bytes = j.dump(2);
    need(bytes.size() <= 384000, "preferences too large");
    return bytes;
}
Preferences parsePreferences(std::string_view bytes) {
    need(bytes.size() <= 384000, "preferences too large");
    auto j = parse(bytes);
    need(j.at("format") == "mrr-controller-preferences", "wrong preference format");
    Preferences p;
    p.version = number(j.at("version"), 1);
    auto &ps = j.at("profiles");
    auto &gs = j.at("games");
    need(ps.is_array() && ps.size() <= 128 && gs.is_array() && gs.size() <= 256, "oversized preferences");
    for (auto &v : ps) {
        auto profile = readProfile(v);
        need(p.profiles.emplace(profile.id, profile).second, "duplicate profile id");
    }
    p.players = readPlayers(j.at("players"));
    for (auto &g : gs)
        p.games.push_back({g.at("system"), g.at("gameSha256"), readPlayers(g.at("players"))});
    validate(p);
    return p;
}
struct Store::State {
    std::filesystem::path root;
    std::optional<std::string> head;
    bool loaded{};
};
Store::Store(std::filesystem::path root) : state_(std::make_unique<State>()) {
    need(!root.empty(), "private preference root required");
    std::filesystem::create_directories(root);
    project::safeRoot(root);
    state_->root = std::filesystem::canonical(root);
}
Store::~Store() = default;
const std::filesystem::path &Store::root() const noexcept { return state_->root; }
Preferences Store::load() {
    state_->loaded = false;
    auto path = project::confined(state_->root, "controllers.json");
    project::Lease lease(project::confined(state_->root, "controllers.lock"));
    Preferences p;
    std::optional<std::string> head;
    if (std::filesystem::exists(path)) {
        const auto bytes = project::readFile(path, 384000);
        p = parsePreferences(bytes);
        head = project::sha256(bytes);
    }
    state_->head = head;
    state_->loaded = true;
    return p;
}
void Store::save(const Preferences &p) {
    const auto bytes = serialize(p);
    need(state_->loaded, "load preferences before saving");
    project::Lease lease(project::confined(state_->root, "controllers.lock"));
    auto path = project::confined(state_->root, "controllers.json");
    std::optional<std::string> head;
    if (std::filesystem::exists(path))
        head = project::sha256(project::readFile(path, 384000));
    need(head == state_->head, "preferences changed in another window; reload first");
    if (head && *head == project::sha256(Json::parse(bytes).dump()))
        return;
    project::atomicJson(state_->root, "controllers.json", Json::parse(bytes));
    // atomicJson uses compact canonical JSON; record the bytes actually published.
    state_->head =
        project::sha256(project::readFile(project::confined(state_->root, "controllers.json"), 384000));
}
void Store::exportProfile(const Profile &p, const std::filesystem::path &file) {
    auto absolute = std::filesystem::absolute(file);
    project::safeRoot(absolute.parent_path());
    auto target = project::confined(absolute.parent_path(), absolute.filename().generic_string());
    project::writeNew(target, serialize(p, false));
}
Profile Store::importProfile(const std::filesystem::path &file) {
    auto absolute = std::filesystem::absolute(file);
    project::safeRoot(absolute.parent_path());
    return parseProfile(project::readFile(
        project::confined(absolute.parent_path(), absolute.filename().generic_string()), 65536));
}
} // namespace mrr::input
