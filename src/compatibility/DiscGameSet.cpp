// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/CartridgeBackend.hpp>
#include <ModernRetro3dRenderer/DiscGameSet.hpp>
#include <ModernRetro3dRenderer/GameLibrary.hpp>
#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mrr::media {
namespace {
using Json = nlohmann::json;
void require(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(std::string("Game disc set: ") + message);
}
bool digest(std::string_view text) {
    return text.size() == 64 &&
           std::ranges::all_of(text, [](char c) { return (c >= 'a' && c <= 'f') || (c >= '0' && c <= '9'); });
}
unsigned integer(const Json &j, unsigned maximum) {
    require(j.is_number_unsigned() || (j.is_number_integer() && j.get<std::int64_t>() >= 0),
            "expected a nonnegative integer");
    const auto value = j.get<std::uint64_t>();
    require(value <= maximum, "integer outside supported range");
    return unsigned(value);
}
void label(std::string_view value) {
    require(!value.empty() && value.size() <= 200 &&
                std::ranges::none_of(value, [](unsigned char c) { return c < 32 || c == 127; }),
            "invalid label");
}
std::string utf8(const std::filesystem::path &path) {
    const auto value = path.generic_u8string();
    return {value.begin(), value.end()};
}
} // namespace
void validate(const GameSet &set) {
    require(set.version == 1, "unsupported version");
    require(!set.id.empty() && set.id.size() <= 96 &&
                std::ranges::all_of(set.id,
                                    [](char c) {
                                        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' ||
                                               c == '_';
                                    }),
            "invalid identifier");
    label(set.label);
    require(set.system == "ps1" && set.backend == "ares",
            "only the existing pinned PS1 backend is integrated");
    require(set.region == "unknown" || set.region == "NTSC-U" || set.region == "NTSC-J" ||
                set.region == "PAL",
            "unknown region tag");
    require(set.discs.size() >= 2 && set.discs.size() <= 16 && set.current < set.discs.size(),
            "expected 2..16 ordered discs and a valid current index");
    std::set<std::string> hashes;
    for (const auto &disc : set.discs) {
        label(disc.label);
        require(digest(disc.sha256) && hashes.insert(disc.sha256).second, "invalid/duplicate disc identity");
        require(disc.format == "cue", "unsupported disc format");
        const auto path = utf8(disc.path);
        require(path.size() <= 32768 && path.find('\0') == path.npos, "invalid local path");
    }
}
std::string identity(const GameSet &set) {
    validate(set);
    Json data = {{"format", "mrr-game-set-identity"},
                 {"version", 1},
                 {"system", set.system},
                 {"backend", set.backend},
                 {"discs", Json::array()}};
    for (const auto &disc : set.discs)
        data["discs"].push_back({{"sha256", disc.sha256}, {"format", disc.format}});
    const auto text = data.dump();
    const auto hash = cartridgeSha256({reinterpret_cast<const std::uint8_t *>(text.data()), text.size()});
    require(bool(hash), "identity hash unavailable");
    return *hash;
}
std::string serialize(const GameSet &set, bool paths) {
    validate(set);
    Json data = {{"format", "mrr-game-set"}, {"version", 1},           {"id", set.id},
                 {"label", set.label},       {"system", set.system},   {"backend", set.backend},
                 {"region", set.region},     {"current", set.current}, {"identity", identity(set)},
                 {"privatePaths", paths},    {"discs", Json::array()}};
    for (const auto &disc : set.discs) {
        Json d = {{"label", disc.label}, {"sha256", disc.sha256}, {"format", disc.format}};
        if (paths)
            d["path"] = utf8(disc.path);
        data["discs"].push_back(std::move(d));
    }
    const auto text = data.dump(2);
    require(text.size() <= 64 * 1024, "metadata exceeds 64 KiB");
    return text;
}
GameSet parse(std::string_view text) {
    require(text.size() <= 64 * 1024, "metadata exceeds 64 KiB");
    const auto d = Json::parse(text, [](int depth, Json::parse_event_t, Json &) {
        require(depth <= 12, "metadata nesting exceeds bound");
        return true;
    });
    require(d.at("format") == "mrr-game-set", "unexpected document type");
    GameSet set;
    set.version = integer(d.at("version"), 1);
    set.id = d.at("id").get<std::string>();
    set.label = d.at("label").get<std::string>();
    set.system = d.at("system").get<std::string>();
    set.backend = d.at("backend").get<std::string>();
    set.region = d.at("region").get<std::string>();
    set.current = integer(d.at("current"), 15);
    require(d.at("discs").is_array() && d.at("discs").size() <= 16, "disc count exceeds bound");
    const bool paths = d.value("privatePaths", false);
    for (const auto &entry : d.at("discs")) {
        GameDisc disc;
        disc.label = entry.at("label").get<std::string>();
        disc.sha256 = entry.at("sha256").get<std::string>();
        disc.format = entry.at("format").get<std::string>();
        require(paths || !entry.contains("path"), "path in public projection");
        if (paths && entry.contains("path")) {
            const auto path = entry.at("path").get<std::string>();
            require(path.size() <= 32768 && path.find('\0') == path.npos, "invalid local path");
            disc.path = std::filesystem::path(std::u8string(path.begin(), path.end()));
        }
        set.discs.push_back(std::move(disc));
    }
    validate(set);
    require(d.at("identity") == identity(set), "metadata identity mismatch");
    return set;
}
void verifyDisc(const GameSet &set, unsigned index, const std::function<bool()> &cancelled) {
    validate(set);
    require(index < set.discs.size(), "disc selection outside the authored set");
    const auto &disc = set.discs[index];
    require(!disc.path.empty(), "missing local disc path");
    require(std::filesystem::is_regular_file(disc.path) && !std::filesystem::is_symlink(disc.path),
            "missing or linked descriptor");
#ifdef _WIN32
    const auto attr = GetFileAttributesW(disc.path.c_str());
    require(attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_REPARSE_POINT), "linked descriptor");
#endif
    const auto actual = compatibility::inspectCue(disc.path, cancelled);
    require(actual.sha256 == disc.sha256, "disc content differs from the selected authored identity");
}
} // namespace mrr::media
