#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <ModernRetro3dRenderer/Gltf.hpp>
#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>
#include "../analysis/LocalPath.hpp"
#include "ProfileSchemas.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iostream>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>

namespace mrr {
namespace {
using Json = nlohmann::json;
namespace fs = std::filesystem;
constexpr unsigned jsonLimit = 512 * 1024;
constexpr unsigned imageLimit = 1024 * 1024 * 4;
constexpr unsigned catalogLimit = 192;
constexpr std::array types{"system", "game", "visual"};
constexpr std::array objectTypes{"player", "enemy", "collectible", "platform", "other", "projectile",
    "healthPickup", "gate", "checkpoint", "controlSwitch"};
constexpr std::array actorKinds{"player", "patrol", "ranged", "flying"};
constexpr std::array actions{"idle", "walk", "run", "jump", "fall", "land", "attack", "hurt", "death"};
constexpr std::array terrainKinds{"floor", "wall", "platform", "obstacle"};
constexpr std::array eventTypes{"collectiblePickedUp", "healthPickedUp", "melee", "projectileFired", "damage", "death",
    "switchActivated", "gateOpened", "checkpointReached", "respawned"};

[[noreturn]] void fail(std::string message) { throw std::runtime_error(std::move(message)); }

std::string joinText(std::span<const char* const> chunks) {
    std::string result;
    for (const auto* chunk : chunks) { result += chunk; }
    return result;
}

fs::path utf8Path(std::string_view value) { return fs::path(std::u8string(value.begin(), value.end())); }

std::string readFile(const fs::path& file, unsigned limit) {
    std::error_code error;
    if (!fs::is_regular_file(file, error)) { fail("File missing or not a regular file: " + file.string()); }
    const auto size = fs::file_size(file, error);
    if (error || size > limit) { fail("File exceeds the size limit or is unreadable: " + file.string()); }
    std::string bytes(static_cast<std::size_t>(size), '\0');
    std::ifstream input(file, std::ios::binary);
    if (!input.read(bytes.data(), static_cast<std::streamsize>(size)) || input.peek() != EOF) {
        fail("File changed or could not be read: " + file.string());
    }
    return bytes;
}

std::uint64_t fingerprint(std::string_view bytes) {
    std::uint64_t value = 14695981039346656037ULL;
    for (const unsigned char byte : bytes) { value = (value ^ byte) * 1099511628211ULL; }
    return value ? value : 1;
}

Json parse(std::string_view bytes) {
    std::array<std::set<std::string>, 33> names;
    unsigned nodes{};
    return Json::parse(bytes, [&](int depth, Json::parse_event_t event, Json& value) {
        if (depth >= 32 || ++nodes > 80'000) { fail("JSON exceeds the nesting or node limit"); }
        if (event == Json::parse_event_t::object_start) { names[depth + 1].clear(); }
        if (event == Json::parse_event_t::key && !names[depth].insert(value.get<std::string>()).second) {
            fail("Duplicate JSON key: " + value.get<std::string>());
        }
        return true;
    });
}

// Implements the Draft 2020-12 keywords used by the compiled, trusted v1 schemas.
void check(const Json& data, const Json& schema, const Json& root, const std::string& path) {
    const auto invalid = [&](std::string_view message) { fail(path + ": " + std::string(message)); };
    if (schema.contains("$ref")) {
        const auto ref = schema.at("$ref").get<std::string>();
        check(data, root.at(Json::json_pointer(ref.substr(1))), root, path);
    }
    if (schema.contains("const") && data != schema.at("const")) { invalid("wrong constant"); }
    if (schema.contains("enum") && std::ranges::find(schema.at("enum"), data) == schema.at("enum").end()) {
        invalid("unrecognized option");
    }
    const auto type = schema.value("type", std::string{});
    if ((type == "object" && !data.is_object()) || (type == "array" && !data.is_array()) ||
        (type == "string" && !data.is_string()) || (type == "number" && !data.is_number()) ||
        (type == "integer" && !data.is_number_integer()) || (type == "boolean" && !data.is_boolean())) {
        invalid("expected " + type);
    }
    if (type == "object") {
        const auto& properties = schema.at("properties");
        for (const auto& name : schema.at("required")) {
            if (!data.contains(name.get<std::string>())) { invalid("missing required property " + name.get<std::string>()); }
        }
        for (const auto& [name, value] : data.items()) {
            if (!properties.contains(name)) {
                if(schema.contains("additionalProperties")&&schema.at("additionalProperties")==true)continue;
                if(schema.contains("additionalProperties")&&schema.at("additionalProperties").is_object()) {
                    check(value,schema.at("additionalProperties"),root,path+"."+name);continue;
                }
                invalid("unknown property " + name);
            }
            check(value, properties.at(name), root, path + "." + name);
        }
    }
    if (type == "array") {
        if (data.size() < schema.value("minItems",std::size_t(0)) || data.size() > schema.value("maxItems",std::size_t(80000))) {
            invalid("array size out of range");
        }
        for (std::size_t index = 0; index < data.size(); ++index) {
            check(data[index], schema.at("items"), root, path + "[" + std::to_string(index) + "]");
            if (schema.value("uniqueItems", false) && std::find(data.begin(), data.begin() + index, data[index]) != data.begin() + index) {
                invalid("duplicate array entry");
            }
        }
    }
    if (type == "string") {
        const auto& value = data.get_ref<const std::string&>();
        if (value.find('\0') != std::string::npos) { invalid("NUL in string"); }
        const auto length = static_cast<unsigned>(std::ranges::count_if(value, [](unsigned char byte) {
            return (byte & 0xc0U) != 0x80U;
        }));
        if (length < schema.value("minLength", 0U) || length > schema.value("maxLength", 512U)) {
            invalid("string length out of range");
        }
        if (schema.contains("pattern")) {
            const auto pattern = schema.at("pattern").get<std::string>();
            static const std::regex identifier("^[a-zA-Z0-9][a-zA-Z0-9_.-]{0,63}$"), hash("^[a-f0-9]{64}$");
            if (!std::regex_match(value, pattern == "^[a-f0-9]{64}$" ? hash : identifier)) { invalid("invalid identifier"); }
        }
    }
    if (type == "integer" || type == "number") {
        const auto number = data.get<double>();
        if (!std::isfinite(number) || number < schema.at("minimum").get<double>() ||
            number > schema.at("maximum").get<double>()) { invalid("number out of range"); }
    }
}

// Future version migrations belong here, before dispatch, and must be explicit.
Json migrate(Json document) {
    if (!document.is_object() || !document.contains("version") || !document.at("version").is_number_integer()) {
        fail("$.version: required integer schema version");
    }
    if(document.at("version")!=1&&!(document.value("type",std::string{})=="visual"&&document.at("version")==2))fail("$.version: unsupported profile version");
    return document;
}

template<class Enum, std::size_t N>
Enum enumValue(const Json& json, const std::array<const char*, N>& names) {
    const auto value = json.get<std::string>();
    const auto found = std::ranges::find(names, value);
    if (found == names.end()) { fail("Unknown value: " + value); }
    return static_cast<Enum>(std::distance(names.begin(), found));
}

std::string str(const Json& json, const char* field) { return json.value(field, std::string{}); }
Vec3 vector(const Json& json) { return {json.at(0).get<float>(), json.at(1).get<float>(), json.at(2).get<float>()}; }
Vec3 vectorOr(const Json& json, const char* field, Vec3 value = {}) {
    return json.contains(field) ? vector(json.at(field)) : value;
}
const Json& array(const Json& json, std::string_view key) {
    static const Json empty = Json::array();
    const auto found = json.find(key);
    return found == json.end() ? empty : *found;
}
template<class Map, class Key, class Value>
void insertUnique(Map& map, Key&& key, Value&& value, std::string_view kind) {
    if (!map.try_emplace(std::forward<Key>(key), std::forward<Value>(value)).second) {
        fail("Duplicate " + std::string(kind));
    }
}

bool within(const fs::path& root, const fs::path& child) {
    const auto mismatch = std::mismatch(root.begin(), root.end(), child.begin(), child.end());
    return mismatch.first == root.end() && mismatch.second != child.end();
}

fs::path relativeAsset(const fs::path& root, std::string_view authored) {
    if (authored.empty() || authored.find_first_of("\\:<>|\"?*") != std::string_view::npos) {
        fail("Unsafe asset path: " + std::string(authored));
    }
    const auto path = utf8Path(authored);
    if (path.is_absolute() || path.has_root_path() || path.filename().empty()) { fail("Expected relative asset path"); }
    for (const auto& part : path) {
        const auto utf8 = part.generic_u8string();
        const std::string name(utf8.begin(), utf8.end());
        auto stem = name.substr(0, name.find('.'));
        std::ranges::transform(stem, stem.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        const bool device = stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" ||
            (stem.size() == 4 && (stem.starts_with("COM") || stem.starts_with("LPT")) && stem.back() >= '1' && stem.back() <= '9');
        if (name == "." || name == ".." || name.ends_with('.') || name.ends_with(' ') ||
            device || std::ranges::any_of(name, [](unsigned char c) { return c < 32; })) {
            fail("Unsafe path component: " + name);
        }
    }
    const auto result = (root / path).lexically_normal();
    const auto canonicalResult = analysis::detail::nativeLocalPath(
        fs::weakly_canonical(analysis::detail::nativeLocalPath(result)));
    if (!within(analysis::detail::nativeLocalPath(root), canonicalResult)) { fail("Asset escapes the configured profile root: " + result.string()); }
    return result;
}

struct Document {
    ProfileEntry entry;
    Json json;
    std::uint64_t stamp{};
    std::size_t bytes{};
};

Document openDocument(const fs::path& root, const fs::path& path, std::string_view expected = {}) {
    Document document;
    document.entry.path = path;
    try {
        const auto resolved = fs::weakly_canonical(path);
        if (!within(root, resolved)) { fail("Profile path escapes the configured root"); }
        const auto bytes = readFile(resolved, jsonLimit);
        document.bytes = bytes.size();
        document.stamp = fingerprint(bytes);
        document.json = migrate(parse(bytes));
        const auto& json = document.json;
        document.entry.type = str(json, "type");
        document.entry.id = str(json, "id");
        document.entry.name = str(json, "name");
        if (!expected.empty() && document.entry.type != expected) { fail("Profile type does not match its directory"); }
        static const std::array schemas{Json::parse(joinText(profile_schemas::system)), Json::parse(joinText(profile_schemas::game)),
            Json::parse(joinText(profile_schemas::visual))};
        const auto type = std::ranges::find(types, document.entry.type);
        if (type == types.end()) { fail("$.type: unknown profile type"); }
        const auto& schema = schemas[static_cast<std::size_t>(type - types.begin())];
        check(json, schema, schema, "$");
    } catch (const std::exception& error) { document.entry.error = error.what(); }
    return document;
}

std::vector<Document> scan(const fs::path& root, const fs::path& primary = {}) {
    std::vector<Document> documents;
    std::size_t totalBytes{};
    const auto append = [&](const fs::path& path, std::string_view type) {
        auto doc = openDocument(root, path, type);
        totalBytes += doc.bytes;
        if (totalBytes > 8 * 1024 * 1024) { fail("Profile catalog exceeds the byte limit"); }
        documents.push_back(std::move(doc));
    };
    if (!primary.empty()) { append(primary, {}); }
    for (const auto type : types) {
        const auto folder = root / (std::string(type) + "s");
        if (!fs::exists(folder)) { continue; }
        if (!within(root, fs::weakly_canonical(folder))) { fail("Profile folder escapes root: " + folder.string()); }
        std::vector<fs::path> paths;
        for (const auto& entry : fs::directory_iterator(folder)) {
            if (entry.path().extension() == ".json" && entry.path() != primary) {
                if (paths.size() + documents.size() >= catalogLimit) { fail("Profile catalog exceeds the file limit"); }
                paths.push_back(entry.path());
            }
        }
        std::ranges::sort(paths);
        for (const auto& path : paths) { append(path, type); }
    }
    std::map<std::string, unsigned> counts;
    for (const auto& document : documents) {
        if (document.entry.error.empty()) { ++counts[document.entry.id]; }
    }
    for (auto& document : documents) {
        if (document.entry.error.empty() && counts[document.entry.id] > 1) {
            document.entry.error = "Duplicate profile ID: " + document.entry.id;
        }
    }
    return documents;
}

const Document& requireProfile(const std::vector<Document>& docs, std::string_view id, std::string_view type) {
    const auto found = std::ranges::find_if(docs, [&](const Document& doc) {
        return doc.entry.id == id && doc.entry.type == type && doc.entry.error.empty();
    });
    if (found != docs.end()) { return *found; }
    for (const auto& doc : docs) {
        if (doc.entry.id == id && doc.entry.type == type) { fail(doc.entry.path.string() + ": " + doc.entry.error); }
    }
    fail("Missing or incompatible " + std::string(type) + " reference: " + std::string(id));
}

void systemFields(PreparedProfile& profile, const Json& system) {
    profile.backend = str(system, "backend");
    profile.system = str(system, "id");
    std::set<std::string> regions;
    for (const auto& region : array(system, "memoryRegions")) {
        if (!regions.insert(str(region, "id")).second) { fail("Duplicate memory region"); }
        if (region.at("start").get<std::uint64_t>() + region.at("size").get<std::uint64_t>() > (1ULL << 32)) {
            fail("Memory region address overflow");
        }
    }
    for (const auto& cap : system.at("capabilities")) {
        insertUnique(profile.capabilities, str(cap, "key"),
            enumValue<SourceStatus>(cap.at("status"), std::array{"verified", "inferred", "unsupported"}), "capability");
        profile.capabilityEvidence.emplace(str(cap, "key"), str(cap, "evidence"));
    }
}

void gameFields(PreparedProfile& profile, const Json& game) {
    profile.game = str(game, "id");
    profile.scene = str(game, "scene");
    if (std::ranges::find(game.at("backends"), Json(profile.backend)) == game.at("backends").end()) {
        fail("Game and system backend are incompatible");
    }
    if (game.at("system") != profile.system) { fail("Game and visual profile systems differ"); }
    profile.content = game.at("content").get<std::vector<std::string>>();
    profile.romHashes = array(game, "romHashes").get<std::vector<std::string>>();
    profile.coordinateOffset = vector(game.at("coordinates").at("offset"));
    profile.coordinateScale = game.at("coordinates").at("scale").get<float>();
    for (const auto& entry : game.at("objects")) {
        const auto type = enumValue<ObjectType>(entry.at("type"), objectTypes);
        std::optional<ActorKind> actor;
        if (entry.contains("actor")) { actor = enumValue<ActorKind>(entry.at("actor"), actorKinds); }
        insertUnique(profile.objects, std::pair{type, actor}, str(entry, "key"), "game object mapping");
    }
    for (const auto& entry : array(game, "terrain")) {
        insertUnique(profile.terrain, enumValue<TerrainKind>(entry.at("kind"), terrainKinds),
            std::array{str(entry, "tile"), str(entry, "group"), str(entry, "layer")}, "terrain mapping");
    }
    for (const auto& entry : array(game, "animations")) {
        insertUnique(profile.animations, enumValue<ActorAction>(entry.at("state"), actions), str(entry, "key"), "game animation mapping");
    }
    for (const auto& entry : array(game, "tiles")) {
        insertUnique(profile.tiles, entry.at("source").get<std::uint32_t>(),
            std::array{str(entry, "id"), str(entry, "group"), str(entry, "layer")}, "decoded tile mapping");
    }
}

DecoderMemory decoderMemory(const Json& game, const Json& system) {
    if (!game.contains("decoder")) { return {}; }
    if (array(game, "romHashes").empty()) { fail("A memory decoder requires exact ROM SHA-256 values"); }
    const auto& value = game.at("decoder");
    DecoderMemory memory{str(value, "id"), str(value, "region"), value.at("offset").get<std::uint64_t>(),
        value.at("size").get<std::size_t>(), value.at("version").get<unsigned>()};
    if(value.contains("rules")) {
        if(memory.id!=analysis::declarativeDecoderId||memory.version!=1)fail("Declarative rules require mrr-declarative version 1");
        memory.rules=value.at("rules").dump();analysis::validateProgram(memory.rules);
        const auto program=analysis::parseProgram(memory.rules);
        const auto checkMapping=[&](const analysis::Mapping& mapping,unsigned count,unsigned stride){
            if(mapping.constant)return;
            const auto findRegion=[&](const std::string& id)->std::uint64_t{
                const auto& list=array(system,"memoryRegions");const auto r=std::ranges::find_if(list,[&](const Json& candidate){return str(candidate,"id")==id;});
                if(r==list.end())fail("Declarative region unavailable in system profile: "+id);return r->at("size").get<std::uint64_t>();
            };
            const auto size=findRegion(mapping.location.region);const auto extra=std::uint64_t(mapping.indexed?count-1:0)*stride;
            const auto width=mapping.pointers.empty()?mapping.encoding.width:mapping.pointers.front().encoding.width;
            if(mapping.location.offset>size||extra>size-mapping.location.offset||width>size-mapping.location.offset-extra)fail("Declarative field exceeds system memory region");
            for(const auto& pointer:mapping.pointers)static_cast<void>(findRegion(pointer.targetRegion));
        };
        for(const auto& object:program.objects)for(const auto& [role,mapping]:object.fields){static_cast<void>(role);checkMapping(mapping,object.count,object.stride);}
        for(const auto& [role,mapping]:program.camera.fields){static_cast<void>(role);checkMapping(mapping,1,0);}
    } else if(memory.id==analysis::declarativeDecoderId)fail("Declarative program is missing");
    if(game.contains("compatibility")&&game.at("compatibility").contains("graphicsDecoder")) {
        const auto& graphics=game.at("compatibility").at("graphicsDecoder");
        memory.graphicsDecoder=str(graphics,"id");memory.microcodeHash=str(graphics,"imemSha256");
    }
    const auto& regions = array(system, "memoryRegions");
    const auto region = std::ranges::find_if(regions, [&](const Json& candidate) { return str(candidate, "id") == memory.region; });
    if (region == regions.end() || memory.offset + memory.size > region->at("size").get<std::uint64_t>()) {
        fail("Decoder memory exceeds the system region: " + memory.region);
    }
    return memory;
}

Appearance readAppearance(const Json& value) {
    Appearance look;
    look.kind = enumValue<AppearanceKind>(value.at("kind"), std::array{"original", "sprite", "mesh", "material", "hide"});
    look.asset = str(value, "asset");
    look.actor = str(value, "actor");
    look.material = str(value, "material");
    look.variant = str(value, "variant");
    if (value.contains("primitive")) {
        look.primitive = enumValue<Primitive>(value.at("primitive"), std::array{"box", "crystal"});
    }
    if (value.contains("billboard")) {
        look.billboard = enumValue<Billboard>(value.at("billboard"), std::array{"screen", "upright", "fixed"});
    }
    if (value.contains("blend")) {
        look.blend = enumValue<SpriteBlend>(value.at("blend"), std::array{"cutout", "alpha"});
    }
    if (value.contains("filter")) {
        look.filter = enumValue<SpriteFilter>(value.at("filter"), std::array{"nearest", "linear"});
    }
    if (value.contains("cutoff")) { look.cutoff = value.at("cutoff").get<float>(); }
    if (value.contains("spriteLighting")) {
        look.spriteLighting = enumValue<SpriteLighting>(value.at("spriteLighting"),std::array{"unlit","ambient","directional","emissive"});
    }
    if (value.contains("spriteShadow")) {
        look.spriteShadow = enumValue<SpriteShadow>(value.at("spriteShadow"),std::array{"none","contact","billboard","proxy"});
    }
    if (value.contains("proxyScale")) { look.proxyScale = vector(value.at("proxyScale")); }
    if (value.contains("proxyShape")) { look.proxyShape=enumValue<ShadowProxy>(value.at("proxyShape"),std::array{"box","crystal"}); }
    if (value.contains("shadowGround")) { look.shadowGround=value.at("shadowGround").get<float>(); }
    if (value.contains("shadowSize")) { look.shadowSize=value.at("shadowSize").get<float>(); }
    if (value.contains("tint")) { look.tint = value.at("tint").get<std::array<float, 4>>(); }
    if (value.contains("repeat")) { look.repeat = value.at("repeat").get<std::array<unsigned, 2>>(); }
    look.adjustment = {vectorOr(value, "offset"), vectorOr(value, "rotation"), vectorOr(value, "scale", {1, 1, 1})};
    look.visible = value.value("visible", true);
    look.lighting = value.value("lighting", false);
    look.animationRate = value.value("animationRate", 1.F);
    look.nativeFeet = value.value("anchor", std::string{}) == "native-feet";
    look.fallbackClip = value.value("fallbackClip", std::string{});
    look.directions = value.value("directions", 0U);
    if(value.contains("character"))look.character=character::parseSettings(value.at("character").dump());
    if(value.contains("sizing")){if(look.kind!=AppearanceKind::sprite)fail("Sprite sizing requires a sprite appearance");look.sizing=parseSpriteSizing(value.at("sizing").dump());}
    for (const auto& alias : array(value, "aliases")) {
        insertUnique(look.aliases, str(alias, "from"), str(alias, "to"), "sprite animation alias");
    }
    if (look.kind == AppearanceKind::sprite && (look.asset.empty() || look.actor.empty())) {
        fail("Sprite appearance requires atlas asset and actor");
    }
    if (look.kind == AppearanceKind::material && look.material.empty()) { fail("Material appearance requires material ID"); }
    if (look.kind != AppearanceKind::sprite && (!look.actor.empty() || !look.aliases.empty() || look.directions ||
        (value.contains("animationRate")&&!look.character) || (value.contains("anchor")&&!look.character) || value.contains("fallbackClip") || look.billboard || look.blend || look.cutoff)) {
        fail("Sprite settings require a sprite appearance");
    }
    if (look.kind != AppearanceKind::mesh && value.contains("primitive")) { fail("Primitive requires a mesh appearance"); }
    if (look.kind != AppearanceKind::mesh && look.kind != AppearanceKind::sprite && !look.asset.empty()) {
        fail("An appearance asset requires a sprite or mesh");
    }
    return look;
}

void readSettings(PreparedProfile& profile, const Json& visual, const Json& game) {
    const auto& render = visual.at("rendering");
    profile.mode = str(render, "mode");
    const bool threeD = str(game, "dimension") == "volume";
    const bool arenaMode = profile.mode == "retro3d" || profile.mode == "enhanced3d" ||
        (threeD && profile.mode == "roamingSprites");
    if (threeD != arenaMode) { fail("Rendering mode is incompatible with the decoded game"); }
    profile.presentation.mode = arenaMode ? PresentationMode::arena :
        enumValue<PresentationMode>(render.at("mode"), std::array{"spritesIn3d", "meshesIn3d", "enhanced2d", "roamingSprites"});
    profile.arena.mode = enumValue<CharacterMode>(render.at("characters"), std::array{"sprites", "meshes", "mixed"});
    profile.world = enumValue<ProfileWorld>(render.at("world"), std::array{"original", "mapped", "hidden"});
    profile.lighting = render.value("lighting", 1.F);
    if(visual.contains("display"))profile.display=parseDisplay(visual.at("display").dump());
    if (visual.contains("graphics")) {
        auto settings = visual.at("graphics");
        settings["version"] = 1;
        profile.graphics = parseGraphics(settings.dump());
    }
    for (const auto& spec : array(visual,"lights")) {
        Light light;
        light.type = enumValue<LightType>(spec.at("type"),std::array{"directional","point","spot"});
        light.position = vectorOr(spec,"position",light.position);
        light.direction = vectorOr(spec,"direction",light.direction);
        light.color = vectorOr(spec,"color",light.color);
        light.intensity = spec.value("intensity",light.intensity);
        light.range = spec.value("range",light.range);
        light.innerCone = spec.value("innerCone",light.innerCone);
        light.outerCone = spec.value("outerCone",light.outerCone);
        light.shadow = spec.value("shadow",false);
        validateLight(light);
        profile.lights.push_back(light);
    }
    profile.environment = str(visual,"environment");
    const auto spriteLighting = str(render,"spriteLighting");
    if (!spriteLighting.empty()) {
        profile.presentation.style.lighting = enumValue<SpriteLighting>(render.at("spriteLighting"),
            std::array{"unlit","ambient","directional","emissive"});
    }
    const auto spriteShadow = str(render,"spriteShadow");
    if (!spriteShadow.empty()) {
        profile.presentation.style.shadow = enumValue<SpriteShadow>(render.at("spriteShadow"),
            std::array{"none","contact","billboard","proxy"});
    }
    if (render.contains("background")) { profile.background = vector(render.at("background")); }
    profile.presentation.style.filter = str(render, "filter") == "linear" ? SpriteFilter::linear : SpriteFilter::nearest;
    profile.presentation.style.blend = str(render, "blend") == "alpha" ? SpriteBlend::alpha : SpriteBlend::cutout;
    profile.presentation.style.depthWrite = profile.presentation.style.blend == SpriteBlend::cutout;
    profile.presentation.style.alphaCutoff = render.value("cutoff", .5F);
    profile.arena.shadows = render.value("shadows", true);
    profile.arena.shadowSize = render.value("shadowSize", 1.F);
    profile.arena.shadowOpacity = render.value("shadowOpacity", .55F);
    auto& pixels = profile.presentation.pixels;
    pixels.lowResolution = profile.mode == "retro3d";
    if (visual.contains("pixels")) {
        const auto& settings = visual.at("pixels");
        pixels.lowResolution = settings.value("lowResolution", pixels.lowResolution);
        pixels.preserveAspect = settings.value("preserveAspect", true);
        pixels.integerScale = settings.value("integerScale", true);
        pixels.snapScreenSprites = settings.value("snap", true);
        if (settings.contains("resolution")) {
            pixels.width = settings.at("resolution").at(0).get<unsigned>();
            pixels.height = settings.at("resolution").at(1).get<unsigned>();
        }
    }
    const auto& camera = visual.at("camera");
    profile.decodedCamera = str(camera, "mode") == "decoded";
    if (profile.decodedCamera && str(game, "camera") != "decoded") { fail("Game does not expose a decoded camera"); }
    profile.camera.mode = profile.decodedCamera ? CameraMode::follow :
        enumValue<CameraMode>(camera.at("mode"), std::array{"follow", "side", "fixed", "free"});
    profile.camera.projection = enumValue<Projection>(camera.at("projection"), std::array{"perspective", "orthographic"});
    profile.camera.followOffset = vectorOr(camera, "offset");
    profile.camera.verticalFov = camera.value("fov", .72F);
    profile.camera.orthoHeight = camera.value("orthoHeight", 8.F);
    profile.camera.nearPlane = camera.value("near", .08F);
    profile.camera.farPlane = camera.value("far", 100.F);
    if (profile.camera.nearPlane >= profile.camera.farPlane) { fail("Camera near plane must precede far plane"); }
    profile.arenaCamera.pitch = camera.value("pitch", .48F);
    profile.arenaCamera.yaw = camera.value("yaw", 0.F);
    const auto range = [&](const char* key, float initial) {
        const auto& limits = camera.at(key);
        const Vec2 result{limits[0].get<float>(), limits[1].get<float>()};
        if (result.x > initial || initial > result.y) { fail(std::string("Initial camera angle outside ") + key); }
        return result;
    };
    if (camera.contains("pitchLimits")) { profile.arenaCamera.pitchLimits = range("pitchLimits", profile.arenaCamera.pitch); }
    if (camera.contains("yawLimits")) { profile.arenaCamera.yawLimits = range("yawLimits", profile.arenaCamera.yaw); }
    profile.arenaCamera.distance = camera.value("distance", 7.1F);
    profile.arenaCamera.smoothing = camera.value("smoothing", 13.F);
    profile.arenaCamera.avoidWalls = camera.value("avoidWalls", true);
    if (camera.contains("target")) { profile.arenaCamera.followTarget = camera.at("target").get<ObjectId>(); }
    for (const auto& entry : array(visual, "effects")) {
        EffectProfile effect;
        effect.enabled = entry.value("enabled", true);
        if (entry.contains("color")) { effect.color = vector(entry.at("color")); }
        effect.duration = entry.value("duration", .36F);
        effect.size = entry.value("size", 1.F);
        insertUnique(profile.effects, enumValue<GameplayEventType>(entry.at("event"), eventTypes), effect, "effect event");
    }
}

float bounded(const Json& value, float max) {
    if (!value.is_number() || !std::isfinite(value.get<double>()) || std::abs(value.get<double>()) > max) {
        fail("Invalid mesh coordinate");
    }
    return value.get<float>();
}

MeshData meshData(std::string_view bytes) {
    const auto json = parse(bytes);
    if (!json.is_object() || json.size() != 3 || json.value("version", Json{}) != 1) { fail("Invalid mesh header"); }
    const auto& vertices = json.at("vertices");
    const auto& indices = json.at("indices");
    if (!vertices.is_array() || vertices.size() < 3 || vertices.size() > 8192 || !indices.is_array() ||
        indices.empty() || indices.size() > 24'576 || indices.size() % 3) { fail("Invalid mesh topology or count"); }
    MeshData mesh;
    for (const auto& row : vertices) {
        if (!row.is_array() || row.size() != 8) { fail("Mesh vertex needs position, normal and UV"); }
        const Vec3 normal{bounded(row[3], 1), bounded(row[4], 1), bounded(row[5], 1)};
        if (dot(normal, normal) < .0001F) { fail("Zero mesh normal"); }
        mesh.vertices.push_back({{bounded(row[0], 32), bounded(row[1], 32), bounded(row[2], 32)},
            normalized(normal, {0, 1, 0}), {bounded(row[6], 32), bounded(row[7], 32)}});
    }
    for (const auto& index : indices) {
        if (!index.is_number_integer() || index.get<double>() < 0 || index.get<double>() >= vertices.size()) {
            fail("Mesh index outside vertex array");
        }
        mesh.indices.push_back(index.get<std::uint16_t>());
    }
    return mesh;
}

RgbaImage rgbaImage(std::string_view bytes, unsigned width, unsigned height) {
    if (!width || !height || width > 1024 || height > 1024 || bytes.size() != std::size_t(width) * height * 4) {
        fail("RGBA8 byte count does not match the declared dimensions");
    }
    return {width, height, {bytes.begin(), bytes.end()}};
}

void recordDependency(PreparedProfile& profile, const Document& document) {
    profile.dependencies[document.entry.path] = document.stamp;
}

void validateAppearance(const PreparedProfile& profile, const Appearance& look,
                        const std::map<std::string, std::string>& declared) {
    if (!look.material.empty() && !profile.materials.contains(look.material)) { fail("Unknown material: " + look.material); }
    if(look.character) {
        const auto &c=*look.character;
        if(look.kind!=AppearanceKind::mesh&&look.kind!=AppearanceKind::sprite)fail("Character settings require a mesh or sprite");
        if(look.kind==AppearanceKind::mesh&&look.asset!=c.rig)fail("Skeletal mesh appearance asset must match its rig");
        if(!declared.contains(c.rig)||declared.at(c.rig)!="skeletal")fail("Character rig must name a skeletal asset");
        if(profile.assets.contains(c.rig)) {
            const auto &rig=*profile.assets.at(c.rig)->skeleton;
            const character::SkeletalModel *clips=&rig;
            if(!c.retargetSource.empty()) {
                if(!profile.assets.contains(c.retargetSource)||!profile.assets.at(c.retargetSource)->skeleton)fail("Retarget source unavailable");
                clips=profile.assets.at(c.retargetSource)->skeleton.get();
                const auto errors=character::validateRetarget(*clips,rig,c.retarget);if(!errors.empty())fail(errors.front());
            }
            const auto hasClip=[&](const std::string &name){return std::ranges::any_of(clips->clips,[&](const auto &clip){return clip.name==name;});};
            if(!hasClip(c.fallback))fail("Unknown character fallback clip");
            for(auto &[state,request]:c.states){static_cast<void>(state);if(!hasClip(request.clip))fail("Unknown character state clip");}
            for(auto &a:c.attachments) {
                if(!declared.contains(a.asset)||(declared.at(a.asset)!="mesh"&&declared.at(a.asset)!="atlas"))fail("Attachment asset must name mesh or atlas");
                if(!character::nodeIndex(rig,a.anchor.joint))fail("Unknown character attachment joint");
                if(a.event&&std::ranges::find(eventTypes,*a.event)==eventTypes.end())fail("Unknown attachment event");
            }
        }
    }
    if (look.asset.empty()) { return; }
    const auto kind = declared.find(look.asset);
    if (kind == declared.end()) { fail("Unknown asset: " + look.asset); }
    if (kind->second != (look.kind == AppearanceKind::sprite ? "atlas" : "mesh")&&
        !(look.kind==AppearanceKind::mesh&&kind->second=="skeletal"&&look.character&&look.character->rig==look.asset)) {
        fail("Incorrect asset kind: " + look.asset);
    }
    const auto found = profile.assets.find(look.asset);
    if (found == profile.assets.end() || look.kind != AppearanceKind::sprite) { return; }
    const auto& actors = found->second->atlas->actors;
    const auto actor = actors.find(look.actor);
    if (actor == actors.end()) { fail("Unknown atlas actor: " + look.actor); }
    if (!look.fallbackClip.empty() && !actor->second.clips.contains(look.fallbackClip)) {fail("Unknown fallback clip: "+look.fallbackClip);}
    for (const auto& [from, to] : look.aliases) {
        if (!actor->second.clips.contains(to)) { fail("Unknown sprite clip in alias " + from + ": " + to); }
    }
    if (look.directions && std::ranges::any_of(actor->second.clips, [&](const auto& entry) {
        return entry.second.directions.size() < look.directions;
    })) { fail("Requested direction count exceeds an authored clip"); }
}

bool overlap(const ReplacementRule& a, const ReplacementRule& b) {
    const auto domain = [](const ReplacementRule& rule) {
        if (rule.match.contains("tile") || rule.match.contains("group") || rule.match.contains("layer")) { return 1; }
        if (rule.match.contains("objectType") || rule.match.contains("actorKind") || rule.match.contains("instance") ||
            rule.match.contains("sprite") || rule.match.contains("texture") || rule.match.contains("geometry") ||
            rule.match.contains("animation")) { return 2; }
        return 0;
    };
    if (domain(a) && domain(b) && domain(a) != domain(b)) { return false; }
    for (const auto& [key, value] : a.match) {
        const auto found = b.match.find(key);
        if (found != b.match.end() && found->second != value) { return false; }
    }
    return true;
}

void readRules(PreparedProfile& profile, const Json& visual, const std::map<std::string, std::string>& declared) {
    std::set<std::string> ids;
    for (const auto& value : visual.at("rules")) {
        ReplacementRule rule;
        rule.id = str(value, "id");
        if (!ids.insert(rule.id).second) { fail("Duplicate rule ID: " + rule.id); }
        rule.scope = enumValue<unsigned>(value.at("scope"), std::array{"system", "game", "scene", "instance"});
        rule.priority = value.value("priority", 0);
        for (const auto& [key, selector] : value.at("match").items()) {
            rule.match.emplace(key, selector.is_string() ? selector.get<std::string>() : selector.dump());
        }
        if (rule.scope == 3 && !rule.match.contains("instance")) { fail(rule.id + ": instance scope requires instance"); }
        if (rule.scope == 2 && !rule.match.contains("scene")) { fail(rule.id + ": scene scope requires scene"); }
        if ((rule.scope < 3 && rule.match.contains("instance")) || (rule.scope < 2 && rule.match.contains("scene")) ||
            (rule.scope == 0 && rule.match.contains("game"))) { fail(rule.id + ": selector exceeds rule scope"); }
        if ((rule.match.contains("system") && rule.match.at("system") != profile.system) ||
            (rule.match.contains("game") && rule.match.at("game") != profile.game)) {
            fail(rule.id + ": selector contradicts profile identity");
        }
        for (const auto& name : array(value, "requires")) { rule.requiresKeys.push_back(name.get<std::string>()); }
        for (const auto& [key, selector] : rule.match) {
            if (key != "system" && key != "game") { rule.requiresKeys.push_back(key); }
        }
        std::ranges::sort(rule.requiresKeys);
        rule.requiresKeys.erase(std::unique(rule.requiresKeys.begin(), rule.requiresKeys.end()), rule.requiresKeys.end());
        for (const auto& name : rule.requiresKeys) {
            if (!profile.capabilities.contains(name) || profile.capabilities.at(name) == SourceStatus::unsupported) {
                profile.warnings.push_back(rule.id + ": source " + name + " is unsupported");
            }
        }
        rule.appearance = readAppearance(value.at("appearance"));
        if(rule.appearance.character&&(std::ranges::find(rule.requiresKeys,"instance")==rule.requiresKeys.end()||
            rule.match.contains("tile")||rule.match.contains("group")||rule.match.contains("layer")))
            fail("Character rules require decoded instance identity and cannot target terrain");
        validateAppearance(profile, rule.appearance, declared);
        for (const auto& existing : profile.rules) {
            if (existing.scope != rule.scope) { continue; }
            if (existing.match == rule.match && existing.requiresKeys == rule.requiresKeys) {
                fail("Duplicate rule selector: " + existing.id + " and " + rule.id);
            }
            if (existing.priority == rule.priority && overlap(existing, rule)) {
                profile.warnings.push_back("Ambiguous rules " + existing.id + " and " + rule.id + "; lowest ID wins if both match");
            }
        }
        profile.rules.push_back(std::move(rule));
    }
    std::ranges::sort(profile.rules, [](const auto& a, const auto& b) {
        if (a.scope != b.scope) { return a.scope > b.scope; }
        if (a.priority != b.priority) { return a.priority > b.priority; }
        return a.id < b.id;
    });
    if (visual.contains("defaults")) {
        profile.defaults = readAppearance(visual.at("defaults"));
        if(profile.defaults->character)fail("Character settings require an explicit decoded-instance rule");
        validateAppearance(profile, *profile.defaults, declared);
    }
}
} // namespace

struct ProfileManager::State {
    struct Cached {
        std::string source, pixels;
        std::weak_ptr<const ProfileAsset> asset;
        std::map<fs::path,std::uint64_t> dependencies;
    };
    fs::path root;
    std::map<std::string, Cached> cache;
    std::map<std::string,std::weak_ptr<const ProfileAsset>> artCache;

    std::shared_ptr<const ProfileAsset> asset(const Json& spec, PreparedProfile& profile) {
        const auto kind = str(spec, "kind"), builtin = str(spec, "builtin"), name = str(spec, "file");
        auto parsed = std::make_shared<ProfileAsset>();
        parsed->kind = kind;
        parsed->builtin = builtin;
        std::string source, pixels, key;
        std::map<fs::path,std::uint64_t> loaded;
        if (!builtin.empty()) {
            key = builtin;
            source = joinText(profile_schemas::demoAtlas);
        } else {
            const auto load = [&](const fs::path& path, unsigned limit) {
                profile.dependencies[path] = 0; // Track missing assets so fixing them is observable.
                const auto resolved = fs::weakly_canonical(path);
                if (!within(root, resolved)) { fail("Asset link escapes the configured root"); }
                auto bytes = readFile(resolved, limit);
                profile.dependencies[path] = fingerprint(bytes);
                loaded[path]=profile.dependencies[path];
                return bytes;
            };
            const auto path = relativeAsset(root, name);
            key = kind + ":" + path.string();
            source = load(path, kind == "skeletal" ? 8*1024*1024 : kind == "texture" ? imageLimit : jsonLimit);
            if(kind=="skeletal") {
                if(const auto cached=cache.find(key);cached!=cache.end()&&cached->second.source==source) {
                    if(auto hit=cached->second.asset.lock()) {
                        bool unchanged=true;
                        for(const auto &[dependency,digest]:cached->second.dependencies) {
                            if(dependency==path)continue;
                            static_cast<void>(load(dependency,imageLimit));
                            unchanged&=loaded.at(dependency)==digest;
                        }
                        if(unchanged)return hit;
                    }
                }
                auto model=character::readSkeletalGltf(source,[&](std::string_view uri){
                    const auto buffer=path.parent_path()/relativeAsset(root,uri).lexically_relative(root);
                    auto bytes=load(buffer,imageLimit);
                    pixels+=std::to_string(bytes.size())+":"+bytes;
                    return bytes;
                });
                parsed->skeleton=std::make_shared<const character::SkeletalModel>(std::move(model));
            }
            if (kind == "mesh" && path.extension() == ".gltf") {
                static_cast<void>(parse(source));
                auto gltf = readGltfMesh(source,[&](std::string_view uri) {
                    const auto buffer = path.parent_path() / relativeAsset(root,uri).lexically_relative(root);
                    pixels = load(buffer,imageLimit);
                    return pixels;
                });
                parsed->mesh = std::move(gltf.mesh);
                parsed->meshMaterial = gltf.material;
            }
            if (kind == "atlas") {
                const auto atlasJson = parse(source); // Apply untrusted JSON limits before the legacy atlas parser.
                std::istringstream input(source);
                parsed->atlas = readSpriteAtlas(input);
                if (parsed->atlas->actors.empty()&&atlasJson.at("version")==1) { fail("External version 1 atlas has no actors"); }
                static_cast<void>(relativeAsset(root, atlasJson.at("texture").get<std::string>()));
                const auto atlasPath = path.parent_path() / parsed->atlas->texture;
                if (atlasPath.extension() != ".rgba") { fail("External atlas must use an uncompressed .rgba image"); }
                pixels = load(atlasPath, imageLimit);
            }
            if (kind == "texture") {
                parsed->linear = str(spec,"colorSpace") == "linear";
                key += ":" + spec.at("dimensions").dump() + (parsed->linear ? ":linear" : ":srgb");
            }
        }
        const bool mipmaps=spec.value("mipmaps",false);if(mipmaps)key+=":mipmaps";
        if(mipmaps&&parsed->atlas&&(parsed->atlas->frames.size()!=1||parsed->atlas->frames[0].x||parsed->atlas->frames[0].y||parsed->atlas->frames[0].width!=parsed->atlas->width||parsed->atlas->frames[0].height!=parsed->atlas->height))fail("Mipmaps require one complete image; packed atlas frames need level zero to prevent bleeding");
        std::erase_if(cache, [](const auto& entry) { return entry.second.asset.expired(); });
        if (const auto it = cache.find(key); it != cache.end() && it->second.source == source && it->second.pixels == pixels) {
            if (auto hit = it->second.asset.lock()) { return hit; }
        }
        if (!builtin.empty()) {
            std::istringstream input(source);
            parsed->atlas = readSpriteAtlas(input);
        } else if (kind == "atlas") {
            parsed->image = rgbaImage(pixels, parsed->atlas->width, parsed->atlas->height);
        } else if (kind == "mesh") {
            if (!parsed->meshMaterial) { parsed->mesh = meshData(source); }
        } else if(kind!="skeletal") {
            parsed->image = rgbaImage(source, spec.at("dimensions").at(0).get<unsigned>(), spec.at("dimensions").at(1).get<unsigned>());
        }
        parsed->image.mipmaps=mipmaps;
        parsed->dependencies=loaded;
        cache[key] = {std::move(source), std::move(pixels), parsed,std::move(loaded)};
        return parsed;
    }

    std::shared_ptr<const PreparedProfile> prepare(const Document& item, const std::vector<Document>& catalog) {
        if (!item.entry.error.empty()) { fail(item.entry.error); }
        const auto& visual = item.json;
        const auto& game = requireProfile(catalog, str(visual, "game"), "game");
        const auto& system = requireProfile(catalog, str(game.json, "system"), "system");
        auto profile = std::make_shared<PreparedProfile>();
        if(visual.at("version")==1){
            if(visual.contains("artDirection"))fail("Art direction requires visual profile version 2");
            if(visual.contains("ui"))fail("UI presentation requires visual profile version 2");
            if(visual.contains("defaults")&&visual["defaults"].contains("sizing"))fail("Sprite sizing requires visual profile version 2");
            for(const auto& r:array(visual,"rules"))if(r.at("appearance").contains("sizing"))fail("Sprite sizing requires visual profile version 2");
        }
        if(visual.contains("ui"))profile->ui=std::make_shared<const UIProfile>(parseUIProfile(visual.at("ui").dump()));
        if(visual.contains("artDirection"))profile->artDirection=art::parseProfile(visual.at("artDirection").dump());
        profile->id = item.entry.id;
        profile->name = item.entry.name;
        profile->path = item.entry.path;
        profile->sourceJson = visual.dump(2) + "\n";
        recordDependency(*profile, item);
        recordDependency(*profile, game);
        recordDependency(*profile, system);
        systemFields(*profile, system.json);
        gameFields(*profile, game.json);
        static_cast<void>(decoderMemory(game.json, system.json));
        if (profile->system != str(visual, "system")) { fail("Visual system does not match game system"); }
        readSettings(*profile, visual, game.json);
        profile->fallback = enumValue<Fallback>(visual.at("fallback"), std::array{"original", "genericMesh", "genericSprite", "hide", "reject"});
        std::map<std::string, std::string> declared;
        std::size_t total{};
        for (const auto& spec : array(visual, "assets")) {
            const auto id = str(spec, "id"), kind = str(spec, "kind"), file = str(spec, "file");
            const bool builtin = spec.contains("builtin");
            if(spec.contains("mipmaps")&&(visual.at("version")!=2||builtin||(kind!="texture"&&kind!="atlas")))fail("Mipmaps require a version 2 external image asset");
            insertUnique(declared, id, kind, "asset ID");
            if (builtin == !file.empty() || (builtin && kind != "atlas") ||
                (spec.contains("dimensions") != (kind == "texture"))) { fail("Incompatible fields for asset " + id); }
            if (!builtin) {
                // Path violations are profile errors under every fallback policy.
                static_cast<void>(relativeAsset(root, file));
                const auto extension = utf8Path(file).extension();
                if ((kind == "texture" && extension != ".rgba") ||
                    (kind == "atlas" && extension != ".json") ||
                    (kind == "mesh" && extension != ".json" && extension != ".gltf") ||
                    (kind == "skeletal" && extension != ".gltf" && extension != ".glb")) {
                    fail("Unsupported file extension for " + id);
                }
            }
            std::shared_ptr<const ProfileAsset> resource;
            try { resource = asset(spec, *profile); }
            catch (const std::exception& error) {
                if (profile->fallback == Fallback::reject) { throw; }
                profile->warnings.push_back("Asset " + id + ": " + error.what() + "; fallback " +
                    std::string(fallbackName(profile->fallback)));
            }
            if (resource) {
                if(profile->artDirection){
                    const auto policy=profile->artDirection->assets.find(id);
                    if(policy!=profile->artDirection->assets.end()&&policy->second.processAuthored&&!policy->second.excluded){
                        if(resource->image.rgba.empty())fail("Art texture processing requires decoded external image data: "+id);
                        auto effective=art::applyPatch(art::applyPatch(art::preset(profile->artDirection->preset),profile->artDirection->game),policy->second.override);
                        auto options=effective.texture;
                        if(resource->linear!=(options.channels!=art::Channels::srgb))fail("Art processing semantics must match registered color/data asset: "+id);
                        auto identity=resource->kind+art::imageHash(resource->image)+art::textureOptionsJson(options);
                        for(const auto &[path,hash]:resource->dependencies)identity+=path.generic_string()+":"+std::to_string(hash);
                        std::erase_if(artCache,[](const auto &entry){return entry.second.expired();});
                        if(auto hit=artCache[identity].lock())resource=std::move(hit);
                        else{
                        auto derivative=std::make_shared<ProfileAsset>(*resource);
                        if(resource->atlas){auto result=art::enhanceAtlas(resource->image,*resource->atlas,options);derivative->image=std::move(result.image);derivative->atlas=std::move(result.atlas);}
                        else derivative->image=art::enhance(resource->image,options);
                        derivative->processingIdentity=art::imageHash(derivative->image)+art::textureOptionsJson(options);
                        if(resource->atlas)derivative->textureScale=options.scale;
                        resource=std::move(derivative);artCache[identity]=resource;
                        while(artCache.size()>512)artCache.erase(artCache.begin());
                        }
                    }
                }
                total += resource->image.rgba.size() + resource->mesh.vertices.size() * sizeof(MeshVertex) +
                    resource->mesh.indices.size() * sizeof(std::uint16_t);
                if(resource->image.mipmaps){auto w=resource->image.width,h=resource->image.height;while(w>1||h>1){w=std::max(1U,w/2);h=std::max(1U,h/2);total+=std::size_t(w)*h*4;}}
                if(resource->skeleton)for(auto &p:resource->skeleton->primitives)total+=p.mesh.vertices.size()*sizeof(MeshVertex)+p.mesh.indices.size()*2;
                if(resource->skeleton)for(auto &c:resource->skeleton->clips)for(auto &ch:c.channels)total+=ch.times.size()*sizeof(float)+ch.values.size()*sizeof(std::array<float,4>);
                if (total > 32 * 1024 * 1024) { fail("Profile exceeds decoded asset memory budget"); }
                profile->assets.emplace(id, std::move(resource));
            }
        }
        std::set<std::string> layers;
        if(profile->ui){
            const auto uiAsset=[&](const std::string& id,bool font,unsigned frame){
                const auto declaredAsset=declared.find(id);
                if(declaredAsset==declared.end()||(declaredAsset->second!="atlas"&&(!(!font&&declaredAsset->second=="texture"))))fail("Unknown/incompatible UI asset: "+id);
                const auto found=profile->assets.find(id);if(found==profile->assets.end())return; // Existing fallback policy retains original.
                if(font&&(!found->second->atlas||!found->second->atlas->font))fail("UI font asset has no bitmap font metadata: "+id);
                if(!font&&found->second->atlas&&frame>=found->second->atlas->frames.size())fail("UI frame outside atlas: "+id);
            };
            for(const auto& id:profile->ui->fontFallback)uiAsset(id,true,0);
            for(const auto& b:profile->ui->bindings){if(!b.asset.empty())uiAsset(b.asset,false,b.frame);if(!b.font.empty())uiAsset(b.font,true,0);}
        }
        for (const auto& spec : array(visual, "backgroundLayers")) {
            BackgroundLayer layer;
            layer.id = str(spec, "id");
            layer.texture = str(spec, "texture");
            if (!layers.insert(layer.id).second) { fail("Duplicate background layer ID: " + layer.id); }
            if (!declared.contains(layer.texture) || declared.at(layer.texture) != "texture") {
                fail("Unknown or incompatible background texture: " + layer.texture);
            }
            layer.depth = spec.value("depth", 0);
            layer.parallax = spec.value("parallax", 0.F);
            layer.filter = str(spec, "filter") == "linear" ? SpriteFilter::linear : SpriteFilter::nearest;
            if (spec.contains("tint")) { layer.tint = spec.at("tint").get<std::array<float, 4>>(); }
            const auto pair = [&](const char* key, Vec2 fallback) {
                if (!spec.contains(key)) { return fallback; }
                return Vec2{spec.at(key)[0].get<float>(), spec.at(key)[1].get<float>()};
            };
            layer.origin = pair("origin", {});
            layer.size = pair("size", {1, 1});
            profile->backgroundLayers.push_back(std::move(layer));
        }
        std::ranges::sort(profile->backgroundLayers, [](const auto& a, const auto& b) {
            return std::tie(a.depth, a.id) < std::tie(b.depth, b.id);
        });
        for (const auto& spec : array(visual, "materials")) {
            const auto& value = spec.at("value");
            MaterialProfile material;
            material.value.color = vectorOr(value, "color", {1, 1, 1});
            material.value.pattern = value.value("pattern", 0.F);
            material.value.emission = value.value("emission", 0.F);
            material.value.emissionPulse=value.value("emissionPulse",0.F);
            material.value.emissiveColor = vectorOr(value,"emissiveColor",material.value.color);
            material.value.metallic = value.value("metallic",0.F);
            material.value.roughness = value.value("roughness",.75F);
            material.value.occlusion = value.value("occlusion",1.F);
            material.value.normalScale = value.value("normalScale",1.F);
            material.value.opacity = value.value("opacity",1.F);
            material.value.alphaCutoff = value.value("alphaCutoff",.5F);
            material.value.doubleSided = value.value("doubleSided",true);
            material.value.castShadow = value.value("castShadow",true);
            if (value.contains("alphaMode")) {
                material.value.alpha = enumValue<Material::Alpha>(value.at("alphaMode"),std::array{"opaque","mask","blend"});
            }
            if (value.contains("uvScale")) { material.value.uvScale = {value.at("uvScale")[0],value.at("uvScale")[1]}; }
            if (value.contains("uvOffset")) { material.value.uvOffset = {value.at("uvOffset")[0],value.at("uvOffset")[1]}; }
            material.value.filter = str(value, "filter") == "linear" ? SpriteFilter::linear : SpriteFilter::nearest;
            material.texture = str(value, "texture");
            material.normalTexture = str(value,"normalTexture");
            material.ormTexture = str(value,"ormTexture");
            material.emissiveTexture = str(value,"emissiveTexture");
            for (const auto& name : {material.texture,material.normalTexture,material.ormTexture,material.emissiveTexture}) {
                if (!name.empty() && (!declared.contains(name) || declared.at(name) != "texture")) {
                    fail("Unknown or incompatible material texture: " + name);
                }
            }
            for (const auto& name : {material.normalTexture,material.ormTexture}) {
                if (!name.empty() && profile->assets.contains(name) && !profile->assets.at(name)->linear) {
                    fail("Normal and ORM textures require linear color space");
                }
            }
            insertUnique(profile->materials, str(spec, "id"), material, "material ID");
        }
        if(profile->artDirection)for(const auto &[id,policy]:profile->artDirection->assets){(void)policy;if(!declared.contains(id))fail("Art policy targets an unregistered asset: "+id);}
        if (!profile->environment.empty() && (!declared.contains(profile->environment) || declared.at(profile->environment) != "texture")) {
            fail("Environment requires a texture asset");
        }
        if(visual.contains("reconstruction")){
            profile->reconstructionReference=reconstruction::validateProfileSpec(visual.at("reconstruction").dump());
            if(!profile->reconstructionReference.empty()){
                const auto path=relativeAsset(root,profile->reconstructionReference);const auto bytes=analysis::readLocalJson(path,jsonLimit);profile->dependencies[path]=fingerprint(bytes);auto pack=reconstruction::parseRulePack(bytes);
                for(const auto& rule:pack.rules){for(const auto& module:{rule.module,rule.edgeModule,rule.cornerModule})if(!module.empty()&&(!profile->assets.contains(module)||profile->assets.at(module)->kind!="mesh"))profile->warnings.push_back(rule.id+": module unavailable; native-source fallback remains available: "+module);if(rule.category==reconstruction::TileCategory::slope&&rule.module.empty()){auto asset=std::make_shared<ProfileAsset>();asset->kind="mesh";asset->mesh=reconstruction::slopeModule();profile->assets.emplace("mrr-slope",std::move(asset));}}
                profile->reconstruction=std::make_shared<reconstruction::RulePack>(std::move(pack));
            }
        }
        readRules(*profile, visual, declared);
        return profile;
    }
};

ProfileManager::ProfileManager(fs::path root) : state_(std::make_unique<State>()) {
    state_->root = fs::weakly_canonical(fs::absolute(root));
}
ProfileManager::~ProfileManager() = default;
void ProfileManager::swap(ProfileManager& other) noexcept { state_.swap(other.state_); }
const fs::path& ProfileManager::root() const noexcept { return state_->root; }
std::vector<ProfileEntry> ProfileManager::discover() const {
    std::vector<ProfileEntry> result;
    const auto docs = scan(root());
    for (const auto& doc : docs) {
        auto entry = doc.entry;
        if (entry.error.empty()) {
            try {
                PreparedProfile profile;
                const auto& game = entry.type == "visual" ? requireProfile(docs, str(doc.json, "game"), "game").json : doc.json;
                const auto& system = entry.type != "system" ? requireProfile(docs, str(game, "system"), "system").json : doc.json;
                systemFields(profile, system);
                if (entry.type != "system") {
                    gameFields(profile, game);
                    static_cast<void>(decoderMemory(game, system));
                }
                if (entry.type == "visual") {
                    if (profile.system != str(doc.json, "system")) { fail("Visual system does not match game system"); }
                    readSettings(profile, doc.json, game);
                }
                entry.backend = profile.backend;
                entry.content = std::move(profile.content);
                entry.romHashes = std::move(profile.romHashes);
            } catch (const std::exception& error) { entry.error = error.what(); }
        }
        result.push_back(std::move(entry));
    }
    return result;
}
std::optional<RomGameProfile> ProfileManager::matchRom(std::string_view system, std::string_view backend,
                                                       std::string_view sha256, std::string_view requested) const {
    if (sha256.empty()) { return {}; }
    const auto docs = scan(root());
    std::optional<RomGameProfile> result;
    for (const auto& doc : docs) {
        if (doc.entry.type != "game" || !doc.entry.error.empty() || (!requested.empty() && doc.entry.id != requested) ||
            str(doc.json, "system") != system) { continue; }
        const auto& hashes = array(doc.json, "romHashes");
        if (std::ranges::find(hashes, Json(sha256)) == hashes.end()) { continue; }
        const auto& systemDoc = requireProfile(docs, system, "system");
        if (str(systemDoc.json, "backend") != backend) { continue; }
        PreparedProfile compatibility;
        systemFields(compatibility, systemDoc.json);
        gameFields(compatibility, doc.json);
        if (result) { fail("Several game profiles match this ROM SHA-256"); }
        result = RomGameProfile{doc.entry.id, std::string(system), compatibility.content.front(),
            str(doc.json, "defaultVisual"), decoderMemory(doc.json, systemDoc.json)};
    }
    return result;
}
std::shared_ptr<const PreparedProfile> ProfileManager::prepare(std::string_view id) {
    const auto docs = scan(root());
    return state_->prepare(requireProfile(docs, id, "visual"), docs);
}
void ProfileManager::validate(const fs::path& file, std::ostream& report) {
    // Use the same canonical spelling as the catalog root. Windows drive-case
    // aliases otherwise append the primary file again during the catalog scan.
    const auto path = fs::weakly_canonical(fs::absolute(file));
    if(!within(root(),path))fail("Profile path escapes the configured root");
    const auto audioDocument=parse(readFile(path,jsonLimit));
    if(audioDocument.value("type",std::string{})=="cinematic") {
        const auto profile=cinematic::loadProfile(root(),path);
        report<<"Valid cinematic profile v1: "<<profile->id<<", sequences: "<<profile->sequences.size()<<'\n';
        return;
    }
    if(audioDocument.value("type",std::string{})=="audio") {
        const auto profile=audio::loadProfile(root(),path);
        report<<"Valid audio profile v1: "<<profile->id<<", ready assets: "<<profile->assets.size()<<'\n';
        return;
    }
    const auto docs = scan(root(), path);
    const auto& doc = docs.front();
    if (!doc.entry.error.empty()) { fail(doc.entry.error); }
    if (doc.entry.type == "visual") {
        const auto profile = state_->prepare(doc, docs);
        for (const auto& warning : profile->warnings) { report << "Warning: " << warning << '\n'; }
        report << "Game: " << profile->game << ", system: " << profile->system
               << ", rules: " << profile->rules.size() << ", ready assets: " << profile->assets.size() << '\n';
    } else {
        PreparedProfile profile;
        if (doc.entry.type == "system") { systemFields(profile, doc.json); }
        else {
            const auto& system = requireProfile(docs, str(doc.json, "system"), "system").json;
            systemFields(profile, system);
            gameFields(profile, doc.json);
            static_cast<void>(decoderMemory(doc.json, system));
            report << "System: " << profile.system << '\n';
        }
    }
    report << "Valid " << doc.entry.type << " profile v"<<doc.json.at("version")<<": " << doc.entry.id << '\n';
}
bool ProfileManager::changed(const PreparedProfile& profile) const {
    for (const auto& [path, expected] : profile.dependencies) {
        try {
            const auto resolved = fs::weakly_canonical(path);
            if (!within(root(), resolved) || fingerprint(readFile(resolved, imageLimit)) != expected) { return true; }
        } catch (const std::exception&) {
            if (expected) { return true; }
        }
    }
    return false;
}
fs::path ProfileManager::saveCopy(const PreparedProfile& profile, std::string_view id, std::optional<Vec3> background,
                                  std::optional<InstanceAppearanceEdit> edit,std::optional<UIProfile> ui) {
    auto json = parse(profile.sourceJson);
    json["id"] = id;
    if (background) { json["rendering"]["background"] = {background->x, background->y, background->z}; }
    if(ui){json["version"]=2;json["ui"]=Json::parse(serializeUIProfile(*ui));}
    if (edit) {
        const auto& change = *edit;
        if (change.kind == AppearanceKind::hide) { fail("Choose original, sprite, mesh or material"); }
        const auto kind=change.kind==AppearanceKind::sprite?"sprite":change.kind==AppearanceKind::mesh?"mesh":change.kind==AppearanceKind::material?"material":"original";
        Json appearance{{"kind",kind},
            {"scale", {change.scale, change.scale, change.scale}}, {"offset", {change.offset.x, change.offset.y, change.offset.z}}};
        if (!change.asset.empty()) { appearance["asset"] = change.asset; }
        if (change.kind == AppearanceKind::sprite) {
            appearance["actor"] = change.actor;
            if(change.nativeFeet.value_or(false)) appearance["anchor"] = "native-feet";
            if(change.sizing){json["version"]=2;appearance["sizing"]=Json::parse(serializeSpriteSizing(*change.sizing));}
        }
        if (!change.material.empty()) { appearance["material"] = change.material; }
        if (!change.classification.empty()) { appearance["variant"] = change.classification; }
        auto& rules = json.at("rules");
        const auto exists = std::ranges::find_if(rules, [&](const Json& rule) {
            return rule.at("scope") == "instance" && rule.at("match").value("instance", ObjectId{}) == change.object &&
                rule.at("match").size() == 1;
        });
        if (exists != rules.end()) { (*exists)["appearance"] = std::move(appearance); }
        else {
            const auto ruleId = "instance-" + std::to_string(change.object);
            rules.push_back({{"id", ruleId}, {"scope", "instance"}, {"match", {{"instance", change.object}}},
                {"priority", 100}, {"appearance", std::move(appearance)}});
        }
    }
    const auto schema = Json::parse(joinText(profile_schemas::visual));
    check(json, schema, schema, "$");
    const auto catalog = scan(root());
    if (std::ranges::any_of(catalog, [&](const Document& doc) { return doc.entry.id == id; })) { fail("Profile ID already exists"); }
    const auto file = relativeAsset(root(), "visuals/" + std::string(id) + ".json");
    const auto staging = relativeAsset(root(), "visuals/" + std::string(id) + ".pending");
    const auto temporary = staging / "profile.json";
    if (fs::exists(file) || fs::is_symlink(file)) { fail("Profile file already exists"); }
    if (!fs::create_directory(staging)) { fail("Profile staging directory already exists"); }
    const auto cleanup = [&] {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        fs::remove(staging, ignored);
    };
    try {
        {
            std::ofstream output(temporary, std::ios::binary);
            output << json.dump(2) << '\n';
            output.close();
            if (!output) { fail("Unable to write profile copy"); }
        }
        Document staged{{"visual", std::string(id), str(json, "name"), file, {}, {}, {}, {}}, std::move(json)};
        static_cast<void>(state_->prepare(staged, catalog));
        files::publishNewFile(temporary, file);
        cleanup();
    } catch (...) {
        cleanup();
        throw;
    }
    return file;
}
int profileValidationMain(const fs::path& file, const fs::path& suppliedRoot) {
    try {
        auto root = suppliedRoot;
        if (root.empty()) {
            root = fs::absolute(file).parent_path();
            const auto dirname = root.filename().string();
            if (dirname == "systems" || dirname == "games" || dirname == "visuals") { root = root.parent_path(); }
        }
        ProfileManager(root).validate(file, std::cout);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << file.string() << ": " << error.what() << '\n';
        return 1;
    }
}
} // namespace mrr
