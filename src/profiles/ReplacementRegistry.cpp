#include <ModernRetro3dRenderer/Profiles.hpp>

#include <algorithm>

namespace mrr {
namespace {
constexpr std::array objectNames{"player", "enemy", "collectible", "platform", "other", "projectile",
    "healthPickup", "gate", "checkpoint", "controlSwitch"};
constexpr std::array actorNames{"player", "patrol", "ranged", "flying"};
constexpr std::array actionNames{"idle", "walk", "run", "jump", "fall", "land", "attack", "hurt", "death"};

bool available(SourceStatus status) {
    return status == SourceStatus::verified || status == SourceStatus::inferred;
}

void supply(SourceKeys& keys, std::string_view key, std::string value) {
    const auto found = keys.find(key);
    if (found == keys.end() || found->second.status == SourceStatus::unsupported) { return; }
    found->second.value = std::move(value);
    if (found->second.value.empty()) { found->second.status = SourceStatus::invalid; }
}
}

std::string_view sourceStatusName(SourceStatus status) {
    return std::array{"verified", "inferred", "unsupported", "missing", "invalid"}[static_cast<unsigned>(status)];
}
std::string_view fallbackName(Fallback fallback) {
    return std::array{"original", "genericMesh", "genericSprite", "hide", "reject"}[static_cast<unsigned>(fallback)];
}
bool PreparedProfile::appliesTo(std::string_view backendId, std::string_view contentId, std::string_view romSha256) const {
    const bool exact = romSha256.empty() ? romHashes.empty() : std::ranges::find(romHashes, romSha256) != romHashes.end();
    return exact && backend == backendId && std::ranges::find(content, contentId) != content.end();
}

SourceKeys PreparedProfile::baseKeys() const {
    SourceKeys keys{{"system", {SourceStatus::verified, system}}, {"game", {SourceStatus::verified, game}}};
    for (const auto& [key, status] : capabilities) { keys[key].status = status; }
    supply(keys, "scene", scene);
    return keys;
}

SourceKeys PreparedProfile::identify(const FrameState& frame, const ObjectState& object) const {
    auto keys = baseKeys();
    if (frame.sceneId) { supply(keys, "scene", *frame.sceneId); }
    const auto kind = object.actor ? std::optional{object.actor->kind} : std::nullopt;
    auto type = objects.find({object.type, kind});
    if (type == objects.end() && kind) { type = objects.find({object.type, std::nullopt}); }
    supply(keys, "objectType", type == objects.end() ? objectNames.at(static_cast<unsigned>(object.type)) : type->second);
    if (kind) { supply(keys, "actorKind", actorNames.at(static_cast<unsigned>(*kind))); }
    if (object.id) {
        if (*object.id && std::ranges::count(frame.objects, object.id, &ObjectState::id) == 1) {
            supply(keys, "instance", std::to_string(*object.id));
        } else { supply(keys, "instance", {}); }
    }
    if (object.sprite) {
        if (object.sprite->atlas.empty()) { supply(keys, "sprite", {}); supply(keys, "texture", {}); }
        else {
            supply(keys, "sprite", object.sprite->atlas + ":" + std::to_string(object.sprite->cell));
            supply(keys, "texture", object.sprite->atlas);
        }
    }
    if (object.mesh) {
        supply(keys, "geometry", object.mesh->asset);
        if(object.mesh->texture) { supply(keys,"texture",*object.mesh->texture); }
    }
    if (object.actor) {
        const auto action = object.actor->action;
        const auto alias = animations.find(action);
        supply(keys, "animation", alias == animations.end() ? actionNames.at(static_cast<unsigned>(action)) : alias->second);
    } else if (object.animation) { supply(keys, "animation", object.animation->clip); }
    for (auto& [key, value] : keys) {
        if (available(value.status) && value.value.empty()) { value.status = SourceStatus::missing; }
    }
    return keys;
}

SourceKeys PreparedProfile::identify(TerrainKind kind) const {
    auto keys = baseKeys();
    if (const auto entry = terrain.find(kind); entry != terrain.end()) {
        supply(keys, "tile", entry->second[0]);
        supply(keys, "group", entry->second[1]);
        supply(keys, "layer", entry->second[2]);
    }
    for (auto& [key, value] : keys) {
        if (available(value.status) && value.value.empty()) { value.status = SourceStatus::missing; }
    }
    return keys;
}

SourceKeys PreparedProfile::identifyTile(std::uint32_t tile, unsigned layer, std::string_view decodedScene) const {
    auto keys = baseKeys();
    if (!decodedScene.empty()) { supply(keys, "scene", std::string(decodedScene)); }
    const auto found = tiles.find(tile);
    if (found != tiles.end()) {
        supply(keys, "tile", found->second[0]);
        if (!found->second[1].empty()) { supply(keys, "group", found->second[1]); }
    } else { supply(keys, "tile", std::to_string(tile)); }
    supply(keys, "layer", found != tiles.end() && !found->second[2].empty() ? found->second[2] : std::to_string(layer));
    for (auto& [key, value] : keys) {
        if (available(value.status) && value.value.empty()) { value.status = SourceStatus::missing; }
    }
    return keys;
}

Resolution PreparedProfile::resolve(const SourceKeys& keys, bool explain) const {
    Resolution result;
    result.fallback = fallback;
    const auto get = [&](std::string_view key) -> const SourceValue& {
        static const SourceValue unsupported;
        const auto it = keys.find(key);
        return it == keys.end() ? unsupported : it->second;
    };
    const auto applicable = [&](const ReplacementRule& rule) -> std::string {
        for (const auto& key : rule.requiresKeys) {
            const auto& value = get(key);
            if (!available(value.status)) { return key + " is " + std::string(sourceStatusName(value.status)); }
        }
        for (const auto& [key, expected] : rule.match) {
            const auto& value = get(key);
            if (!available(value.status)) { return key + " is " + std::string(sourceStatusName(value.status)); }
            if (value.value != expected) { return key + " differs (" + value.value + ")"; }
        }
        return {};
    };
    // prepare() sorts by descending scope and explicit priority, then ascending stable rule ID.
    for (const auto& rule : rules) {
        auto reason = applicable(rule);
        if (reason.empty() && !result.rule) {
            result.rule = &rule;
            result.appearance = &rule.appearance;
            if (explain) { result.trace.push_back(rule.id + " matched every required key and selector"); }
            if (!explain) { break; }
        } else if (explain) {
            result.trace.push_back(rule.id + " skipped: " + (reason.empty() ? "lower precedence" : reason));
        }
    }
    if (!result.appearance && defaults) {
        result.appearance = &*defaults;
        if (explain) { result.trace.emplace_back("Using default appearance"); }
    }
    if (!result.appearance && explain) { result.trace.emplace_back("Fallback: " + std::string(fallbackName(fallback))); }
    return result;
}
} // namespace mrr
