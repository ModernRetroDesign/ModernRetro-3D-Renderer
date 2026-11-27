#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <ModernRetro3dRenderer/Profiles.hpp>
#include "AnalysisJson.hpp"
#include "LocalPath.hpp"
#include <chrono>
#include <fstream>
#include <regex>
#include <sstream>

namespace mrr::analysis {
using namespace detail;
AuthoringBundle authorProfile(const DecoderProgram &input, const Context &context, std::string id, std::string name,
                              std::string replacement, unsigned nativeWidth, unsigned nativeHeight,std::string_view draftRegionDescriptor) {
    demand(nativeWidth && nativeHeight && nativeWidth <= 4096 && nativeHeight <= 4096,
           "Invalid authored native resolution");
    demand(id.size() <= 56 && std::regex_match(id, std::regex("[A-Za-z0-9][A-Za-z0-9_.-]*")) && !name.empty() &&
               name.size() <= 140,
           "Invalid authored profile ID/name");
    demand(replacement == "sprite" || replacement == "mesh" || replacement == "original", "Unknown replacement kind");
    demand(context.romHash.size() == 64 && std::regex_match(context.romHash, std::regex("[a-f0-9]{64}")),
           "Authoring requires exact ROM SHA-256");
    const auto program = parseProgram(serializeProgram(input));
    Json objectTypes = Json::array(), rules = Json::array();
    std::set<ObjectType> supplied;
    static constexpr std::array types{"player",     "enemy",        "collectible", "platform",   "other",
                                      "projectile", "healthPickup", "gate",        "checkpoint", "controlSwitch"};
    for (const auto &object : program.objects) {
        if (supplied.insert(object.type).second)
            objectTypes.push_back(Json{{"type", types[unsigned(object.type)]}, {"key", types[unsigned(object.type)]}});
        Json appearance;
        if (replacement == "sprite" && (object.type == ObjectType::player || object.type == ObjectType::enemy))
            appearance = Json{{"kind", "sprite"},
                              {"asset", "robots"},
                              {"actor", object.type == ObjectType::player ? "arenaPlayer" : "arenaPatrol"},
                              {"billboard", "upright"},
                              {"scale", Json::array({1, 1, 1})},
                              {"spriteLighting", "directional"}};
        else if (replacement == "original")
            appearance = Json{{"kind", "original"}};
        else
            appearance = Json{{"kind", "mesh"},
                              {"primitive", object.type == ObjectType::collectible ? "crystal" : "box"},
                              {"scale", Json::array({.7, 1, .7})},
                              {"tint", object.type == ObjectType::player ? Json::array({.2, .9, .8, 1})
                                                                         : Json::array({.9, .35, .25, 1})}};
        if (appearance.at("kind") == "sprite" && !object.animations.empty()) {
            appearance["animationRate"] = 1;
            appearance["directions"] = object.animations.front().directions;
        }
        // Repeated classes share an initial asset mapping. The existing profile
        // inspector can author narrower instance overrides after activation.
        if (std::ranges::none_of(
                rules, [&](const Json &r) { return r.at("match").at("objectType") == types[unsigned(object.type)]; }))
            rules.push_back(Json{{"id", object.name + "-replacement"},
                                 {"scope", "game"},
                                 {"match", Json{{"objectType", types[unsigned(object.type)]}}},
                                 {"appearance", appearance}});
    }
    std::string region;
    std::uint64_t offset{};
    for (const auto &object : program.objects)
        for (const auto &[role, m] : object.fields) {
            static_cast<void>(role);
            if (region.empty() && !m.constant) {
                region = m.location.region;
                offset = m.location.offset;
            }
        }
    for(const auto& [role,m]:program.globals){(void)role;if(region.empty()&&!m.constant){region=m.location.region;offset=m.location.offset;}}
    if(region.empty()&&program.projectionModel)region="cpu-ram"; // Descriptor only; this rule reads copied graphics, not RAM.
    if(region.empty()&&!program.complete&&!draftRegionDescriptor.empty())region=draftRegionDescriptor;
    demand(!region.empty(), "A game profile needs an observed memory mapping or reviewed source-model contract");
    Json game{{"type", "game"},
              {"version", 1},
              {"id", id},
              {"name", name},
              {"system", context.console},
              {"backends", Json::array({context.backend})},
              {"content", Json::array({"analysis:" + id})},
              {"romHashes", Json::array({context.romHash})},
              {"scene", program.scene},
              {"coordinates", Json{{"offset", Json::array({0, 0, 0})}, {"scale", 1}}},
              {"dimension", program.volume ? "volume" : "plane"},
              {"camera", "decoded"},
              {"compatibility", Json{{"systemVersion", 1}}},
              {"decoder", Json{{"id", declarativeDecoderId},
                               {"region", region},
                               {"offset", offset},
                               {"size", 1},
                               {"version", 1},
                               {"rules", parseJson(serializeProgram(program), 256 * 1024)}}},
              {"defaultVisual", id + "-visual"},
              {"objects", objectTypes}};
    Json assets = Json::array();
    if (replacement == "sprite")
        assets.push_back(Json{{"id", "robots"}, {"kind", "atlas"}, {"builtin", "demo-robots"}});
    Json visual{{"type", "visual"},
                {"version", 1},
                {"id", id + "-visual"},
                {"name", name + " · Authored"},
                {"game", id},
                {"system", context.console},
                {"fallback", "original"},
                {"rendering", Json{{"mode", program.volume          ? "enhanced3d"
                                            : replacement == "mesh" ? "meshesIn3d"
                                                                    : "spritesIn3d"},
                                   {"characters", "mixed"},
                                   {"world", "original"},
                                   {"background", Json::array({.015, .025, .045})},
                                   {"lighting", .8},
                                   {"shadows", false}}},
                {"camera", Json{{"mode", "decoded"},
                                {"projection",
                                 program.camera.projection == Projection::perspective ? "perspective" : "orthographic"},
                                {"fov", .927295218},
                                {"orthoHeight", 15}}},
                {"pixels", Json{{"lowResolution", false},
                                {"resolution", Json::array({nativeWidth, nativeHeight})},
                                {"preserveAspect", true},
                                {"integerScale", false}}},
                {"assets", assets},
                {"rules", rules}};
    return {game.dump(2) + "\n", visual.dump(2) + "\n", id};
}
AuthoringBundle assignAssets(AuthoringBundle bundle, std::span<const AssetAssignment> assignments) {
    demand(assignments.size() <= 256, "Asset assignment budget exceeded");
    auto visual = parseJson(bundle.visualJson);
    std::set<ObjectId> identities;
    for (const auto &assignment : assignments) {
        demand(identities.insert(assignment.object).second &&
                   (assignment.kind == "sprite" || assignment.kind == "mesh" || assignment.kind == "original") &&
                   std::isfinite(assignment.scale) && assignment.scale > 0 && assignment.scale <= 1000,
               "Invalid/repeated asset assignment");
        for (float v : {assignment.offset.x, assignment.offset.y, assignment.offset.z})
            demand(std::isfinite(v) && std::abs(v) <= 1e5, "Invalid asset offset");
        for(float v:{assignment.rotation.x,assignment.rotation.y,assignment.rotation.z})demand(std::isfinite(v)&&std::abs(v)<=1e5,"Invalid asset rotation");
        const auto id = "authored-asset-" + std::to_string(assignment.object);
        Json appearance{{"kind", assignment.kind},
                        {"scale", Json::array({assignment.scale, assignment.scale, assignment.scale})},
                        {"offset", Json::array({assignment.offset.x, assignment.offset.y, assignment.offset.z})}};
        if(assignment.rotation!=Vec3{})appearance["rotation"]=vectorJson(assignment.rotation);
        if (assignment.kind == "sprite" || !assignment.file.empty()) {
            Json asset{{"id", id}, {"kind", assignment.kind == "sprite" ? "atlas" : "mesh"}};
            if (assignment.file.empty())
                asset["builtin"] = "demo-robots";
            else
                asset["file"] = assignment.file;
            visual["assets"].push_back(asset);
            appearance["asset"] = id;
            if (assignment.kind == "sprite") {
                appearance["actor"] = assignment.actor;
                appearance["billboard"] = "upright";
            }
        } else if (assignment.kind == "mesh")
            appearance["primitive"] = "box";
        visual["rules"].push_back(Json{{"id", "authored-instance-" + std::to_string(assignment.object)},
                                       {"scope", "instance"},
                                       {"match", Json{{"instance", assignment.object}}},
                                       {"appearance", appearance}});
    }
    bundle.visualJson = visual.dump(2) + "\n";
    return bundle;
}
void exportProfile(const std::filesystem::path &profileRoot, const AuthoringBundle &bundle) {
    const auto game = parseJson(bundle.gameJson), visual = parseJson(bundle.visualJson);
    const auto id = text(game, "id", 64), visualId = text(visual, "id", 64);
    const std::regex safe("[A-Za-z0-9][A-Za-z0-9_.-]{0,63}");
    demand(std::regex_match(id, safe) && std::regex_match(visualId, safe) && visual.at("game") == id &&
               game.at("defaultVisual") == visualId,
           "Invalid profile bundle identity");
    const auto root = std::filesystem::canonical(profileRoot);
    const auto folder =
        ".analysis-stage-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto stage = root / folder;
    demand(stage.parent_path() == root && stage.filename().string().starts_with(".analysis-stage-"),
           "Invalid validation staging directory");
    demand(std::filesystem::create_directory(nativeLocalPath(stage)),
           "Profile validation staging directory was already claimed");
    struct Cleanup {
        std::filesystem::path path, root;
        ~Cleanup() {
            try {
                if (std::filesystem::exists(nativeLocalPath(path)) &&
                    nativeLocalPath(std::filesystem::canonical(nativeLocalPath(path))).parent_path() ==
                        nativeLocalPath(root) &&
                    path.filename().string().starts_with(".analysis-stage-"))
                    std::filesystem::remove_all(nativeLocalPath(path));
            } catch (...) {
            }
        }
    } cleanup{stage, root};
    unsigned files{};
    std::uint64_t bytes{};
    // Reuse the existing whole-root validator and asset loader, preserving all
    // declared relative paths in a bounded private staging copy.
    for (const auto *category : {"systems", "games", "visuals", "assets"}) {
        std::filesystem::create_directory(nativeLocalPath(stage / category));
        if (!std::filesystem::exists(root / category))
            continue;
        demand(!std::filesystem::is_symlink(root / category), "Linked profile category cannot be staged safely");
        for (const auto &entry : std::filesystem::recursive_directory_iterator(root / category)) {
            demand(!entry.is_symlink(), "Linked profile assets cannot be staged safely");
            const auto relative = entry.path().lexically_relative(root);
            if (entry.is_directory()) {
                std::filesystem::create_directories(nativeLocalPath(stage / relative));
                continue;
            }
            demand(entry.is_regular_file() && ++files <= 512, "Profile staging file count exceeded");
            const auto size = entry.file_size();
            demand(size <= 16 * 1024 * 1024 && bytes <= 32 * 1024 * 1024 - size,
                   "Profile staging byte budget exceeded");
            bytes += size;
            std::filesystem::copy_file(nativeLocalPath(entry.path()), nativeLocalPath(stage / relative),
                                       std::filesystem::copy_options::overwrite_existing);
        }
    }
    const auto gamePath = std::filesystem::path("games") / (id + ".json"),
               visualPath = std::filesystem::path("visuals") / (visualId + ".json");
    writeLocalJson(stage, gamePath, bundle.gameJson);
    writeLocalJson(stage, visualPath, bundle.visualJson);
    ProfileManager validator(stage);
    std::ostringstream report;
    validator.validate(stage / gamePath, report);
    validator.validate(stage / visualPath, report);
    static_cast<void>(validator.prepare(visualId));
    const auto backup = [&](const auto &relative) -> std::optional<std::string> {
        if (std::filesystem::exists(root / relative))
            return readLocalJson(root / relative, 512 * 1024);
        return {};
    };
    const auto oldGame = backup(gamePath), oldVisual = backup(visualPath);
    bool gameWritten{}, visualWritten{};
    try {
        writeLocalJson(root, gamePath, bundle.gameJson);
        gameWritten = true;
        writeLocalJson(root, visualPath, bundle.visualJson);
        visualWritten = true;
    } catch (...) {
        if (gameWritten) {
            if (oldGame)
                writeLocalJson(root, gamePath, *oldGame);
            else
                std::filesystem::remove(root / gamePath);
        }
        if (visualWritten) {
            if (oldVisual)
                writeLocalJson(root, visualPath, *oldVisual);
            else
                std::filesystem::remove(root / visualPath);
        }
        throw;
    }
}
} // namespace mrr::analysis
