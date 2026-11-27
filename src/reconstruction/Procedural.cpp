// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ProceduralReconstruction.hpp>
#include "ReconstructionJson.hpp"
#include <algorithm>
#include <chrono>
#include <charconv>
#include <deque>
#include <set>

namespace mrr::reconstruction {
using namespace detail;
std::string_view categoryName(TileCategory category) {
    constexpr std::array names{"ground", "wall",   "platform", "ceiling",    "background", "foreground", "water",
                               "door",   "ladder", "hazard",   "decoration", "unknown",    "slope"};
    return names.at(unsigned(category));
}
std::vector<TileClassification> classifyTiles(const Observation &observation, const Budget &budget) {
    demand(observation.maps.size() <= 16, "Tile layer budget exceeded");
    std::vector<TileClassification> result;
    unsigned total{};
    for (unsigned layer = 0; layer < observation.maps.size(); ++layer) {
        const auto &map = observation.maps[layer];
        demand(map.columns && map.rows && std::uint64_t(map.columns) * map.rows == map.tiles.size() &&
                   map.tiles.size() <= budget.tiles,
               "Invalid tilemap layout");
        total += unsigned(map.tiles.size());
        demand(total <= budget.tiles, "Frame tile budget exceeded");
        struct Stats {
            unsigned count{}, bottom{}, horizontal{}, vertical{};
        };
        std::map<std::uint32_t, Stats> stats;
        for (unsigned y = 0; y < map.rows; ++y)
            for (unsigned x = 0; x < map.columns; ++x) {
                const auto at = std::size_t(y) * map.columns + x;
                auto &s = stats[map.tiles[at]];
                ++s.count;
                if (y < map.rows / 4)
                    ++s.bottom;
                if (x && map.tiles[at - 1] == map.tiles[at])
                    ++s.horizontal;
                if (y && map.tiles[at - map.columns] == map.tiles[at])
                    ++s.vertical;
            }
        for (const auto &[tile, s] : stats) {
            TileClassification c;
            c.tile = tile;
            c.layer = layer;
            c.evidence.context = observation.context;
            c.evidence.first = c.evidence.last = observation.frame;
            c.evidence.method = "tile repetition/neighborhood/layer position";
            c.evidence.graphics = {"layer/" + std::to_string(layer) + "/tile/" + std::to_string(tile)};
            c.evidence.reasons = {std::to_string(s.count) + " occurrences; horizontal neighbors " +
                                  std::to_string(s.horizontal) + ", vertical neighbors " + std::to_string(s.vertical)};
            c.evidence.score = .2;
            if (tile && layer > 0) {
                c.category = TileCategory::background;
                c.evidence.score = .4;
            } else if (tile && s.bottom * 2 >= s.count && s.horizontal) {
                c.category = TileCategory::ground;
                c.evidence.score = .55;
            } else if (tile && s.vertical > s.horizontal * 2) {
                c.category = TileCategory::wall;
                c.evidence.score = .45;
            } else if (tile && s.horizontal >= 2 && s.horizontal > s.vertical) {
                c.category = TileCategory::platform;
                c.evidence.score = .4;
            } else
                c.category = TileCategory::unknown;
            c.evidence.contradictions = {
                "Visual repetition does not establish collision; classification requires review"};
            c.collisionVerified = false;
            result.push_back(std::move(c));
        }
    }
    return result;
}
std::string serializeRulePack(const RulePack &pack) {
    Json rules = Json::array();
    for (const auto &r : pack.rules)
        rules.push_back(Json{{"id", r.id},
                             {"category", unsigned(r.category)},
                             {"tiles", r.tiles},
                             {"layer", r.layer ? Json(*r.layer) : Json()},
                             {"module", r.module},
                             {"edgeModule", r.edgeModule},
                             {"cornerModule", r.cornerModule},
                             {"depth", r.depth},
                             {"z", r.z},
                             {"thickness", r.thickness},
                             {"slopeRise", r.slopeRise},
                             {"color", vectorJson(r.color)},
                             {"uvRepeat", r.uvRepeat},
                             {"merge", r.merge},
                             {"requireCollision", r.requireCollision},
                             {"evidence", evidenceJson(r.evidence)}});
    return Json{{"format", "mrr-environment-rules"},
                {"version", pack.version},
                {"id", pack.id},
                {"author", pack.author},
                {"license", pack.license},
                {"source", pack.source},
                {"structures", pack.structures},
                {"seed", pack.seed},
                {"requireCamera", pack.requireCamera},
                {"alignmentTolerance", pack.alignmentTolerance},
                {"fallback", pack.fallback},
                {"rules", rules}}
        .dump(2);
}
RulePack parseRulePack(std::string_view source) {
    const auto j = parseJson(source, 1024 * 1024);
    fields(j, {"format", "version", "id", "author", "license", "source", "structures", "seed", "requireCamera",
               "alignmentTolerance", "fallback", "rules"});
    demand(j.at("format") == "mrr-environment-rules" && j.at("version") == 1, "Unsupported environment rule pack");
    RulePack pack;
    pack.id = text(j, "id", 64);
    pack.author = text(j, "author", 128);
    pack.license = text(j, "license", 128);
    pack.source = text(j, "source", 512);
    pack.structures = text(j, "structures", 32);
    pack.seed = u32(j.at("seed"));
    pack.requireCamera = j.at("requireCamera").get<bool>();
    pack.alignmentTolerance = j.at("alignmentTolerance").get<float>();
    pack.fallback = text(j, "fallback", 16);
    demand(identifier(pack.id) && !pack.author.empty() && !pack.license.empty() && pack.structures == "tilemap" &&
               pack.fallback == "original" && std::isfinite(pack.alignmentTolerance) && pack.alignmentTolerance >= 0 &&
               pack.alignmentTolerance <= 1,
           "Invalid rule pack metadata/capability");
    demand(j.at("rules").is_array() && j.at("rules").size() <= 128, "Rule evaluation count limit");
    std::set<std::string> ids;
    for (const auto &value : j.at("rules")) {
        fields(value, {"id", "category", "tiles", "layer", "module", "edgeModule", "cornerModule", "depth", "z",
                       "thickness", "slopeRise", "color", "uvRepeat", "merge", "requireCollision", "evidence"});
        EnvironmentRule r;
        r.id = text(value, "id", 64);
        demand(identifier(r.id) && ids.insert(r.id).second, "Invalid/duplicate environment rule ID");
        const auto category = unsignedValue(value.at("category"));
        demand(category <= unsigned(TileCategory::slope), "Unknown tile category");
        r.category = TileCategory(category);
        demand(value.at("tiles").is_array() && !value.at("tiles").empty() && value.at("tiles").size() <= 256,
               "Rule tile selector count limit");
        for (const auto &tile : value.at("tiles"))
            r.tiles.push_back(u32(tile));
        demand(std::set<std::uint32_t>(r.tiles.begin(), r.tiles.end()).size() == r.tiles.size(),
               "Repeated tile selector");
        if (!value.at("layer").is_null()) {
            r.layer = u32(value.at("layer"));
            demand(*r.layer < 16, "Rule layer out of range");
        }
        r.module = text(value, "module", 128);
        r.edgeModule = text(value, "edgeModule", 128);
        r.cornerModule = text(value, "cornerModule", 128);
        for (const auto &module : {r.module, r.edgeModule, r.cornerModule})
            demand(module.empty() || identifier(module), "Module reference is not an asset ID");
        r.depth = value.at("depth").get<float>();
        r.z = value.at("z").get<float>();
        r.thickness = value.at("thickness").get<float>();
        r.slopeRise = value.at("slopeRise").get<float>();
        r.color = vector(value.at("color"));
        r.uvRepeat = u32(value.at("uvRepeat"));
        r.merge = value.at("merge").get<bool>();
        r.requireCollision = value.at("requireCollision").get<bool>();
        r.evidence = evidence(value.at("evidence"));
        demand(std::isfinite(r.depth) && r.depth > 0 && r.depth <= 128 && std::isfinite(r.z) && std::abs(r.z) <= 1000 &&
                   std::isfinite(r.thickness) && r.thickness > 0 && r.thickness <= 128 && std::isfinite(r.slopeRise) &&
                   r.slopeRise >= 0 && r.slopeRise <= 128 && r.uvRepeat && r.uvRepeat <= 256,
               "Invalid authored depth/geometry parameters");
        for (float color : {r.color.x, r.color.y, r.color.z})
            demand(color >= 0 && color <= 1, "Invalid rule material color");
        if (accepted(r.evidence.status))
            demand(!r.evidence.author.empty() && !r.evidence.notes.empty(),
                   "Accepted procedural rules require explicit author/evidence");
        pack.rules.push_back(std::move(r));
    }
    return pack;
}
std::vector<std::string> ruleConflicts(const RulePack& input) {
    const auto pack=parseRulePack(serializeRulePack(input));std::vector<std::string> conflicts;
    std::vector<std::vector<std::uint32_t>> tiles;tiles.reserve(pack.rules.size());
    for(const auto& rule:pack.rules){auto sorted=rule.tiles;std::ranges::sort(sorted);tiles.push_back(std::move(sorted));}
    for(std::size_t a=0;a<pack.rules.size()&&conflicts.size()<128;++a)for(std::size_t b=a+1;b<pack.rules.size()&&conflicts.size()<128;++b) {
        const auto& first=pack.rules[a];const auto& second=pack.rules[b];
        if(!accepted(first.evidence.status)||!accepted(second.evidence.status)||(first.layer&&second.layer&&first.layer!=second.layer))continue;
        auto x=tiles[a].begin(),y=tiles[b].begin();bool overlap{};
        while(x!=tiles[a].end()&&y!=tiles[b].end()){if(*x==*y){overlap=true;break;}if(*x<*y)++x;else ++y;}
        if(overlap)
            conflicts.push_back("Overlapping environment rules "+first.id+" and "+second.id+"; the first accepted matching rule retains precedence. Review category, module, depth and collision requirements.");
    }
    return conflicts;
}
const ReconstructedScene &SceneReconstructor::update(const Observation &observation, const RulePack &input,
                                                     std::stop_token stop) {
    const auto start = std::chrono::steady_clock::now();
    const auto packText = serializeRulePack(input);
    const auto pack = parseRulePack(packText);
    result_ = {};
    result_.frame = observation.frame;
    result_.scene = observation.scene;
    const auto issue = [&](std::string message) {
        if (result_.issues.size() < 128)
            result_.issues.push_back(std::move(message));
    };
    if(diagnosedPack_!=packText){conflicts_=ruleConflicts(pack);diagnosedPack_=packText;}
    for(const auto& conflict:conflicts_)issue(conflict);
    if (pack.requireCamera && !observation.camera) {
        issue("Camera unavailable: preserve original framebuffer; no world reconstruction published");
        return result_;
    }
    if (observation.camera) {
        const auto &c = *observation.camera;
        static_cast<void>(vectorJson(c.eye));
        static_cast<void>(vectorJson(c.target));
        demand(c.nearPlane > 0 && c.farPlane > c.nearPlane && c.orthoHeight > 0, "Invalid reconstruction camera");
    }
    demand(observation.maps.size() <= 16, "Layer limit exceeded");
    cache_.resize(observation.maps.size());
    unsigned total{};
    for (unsigned layer = 0; layer < observation.maps.size(); ++layer) {
        if (stop.stop_requested()) {
            result_.modules.clear();
            issue("Reconstruction cancelled");
            return result_;
        }
        const auto &map = observation.maps[layer];
        demand(map.columns && map.rows && std::uint64_t(map.columns) * map.rows == map.tiles.size() &&
                   map.tiles.size() <= budget_.tiles,
               "Invalid reconstruction tile map");
        total += unsigned(map.tiles.size());
        demand(total <= budget_.tiles && map.cellSize.x > 0 && map.cellSize.y > 0 && map.cellSize.x <= 128 &&
                   map.cellSize.y <= 128,
               "Tile grid budget/scale exceeded");
        static_cast<void>(vectorJson(map.origin));
        static_cast<void>(vectorJson(map.cellSize));
        static_cast<void>(vectorJson(map.scrollOffset));
        auto &cache = cache_[layer];
        const bool reuse = cache && cache->scene == observation.scene && cache->pack == packText &&
                           cache->map.columns == map.columns && cache->map.rows == map.rows &&
                           cache->map.origin == map.origin && cache->map.cellSize == map.cellSize &&
                           cache->map.tiles == map.tiles;
        if (reuse) {
            ++result_.reused;
        } else {
            CachedLayer built;
            built.map = map;
            built.scene = observation.scene;
            built.pack = packText;
            std::vector<int> labels(map.tiles.size(), -1);
            std::vector<bool> visited(map.tiles.size());
            for (std::size_t cell = 0; cell < map.tiles.size(); ++cell) {
                for (unsigned ri = 0; ri < pack.rules.size(); ++ri) {
                    const auto &r = pack.rules[ri];
                    if (!accepted(r.evidence.status) || (r.layer && *r.layer != layer) ||
                        std::ranges::find(r.tiles, map.tiles[cell]) == r.tiles.end())
                        continue;
                    if (r.category == TileCategory::unknown)
                        continue;
                    if ((r.requireCollision || r.category == TileCategory::slope) &&
                        ((r.evidence.status != Status::verified && r.evidence.status != Status::validated) ||
                         r.evidence.memory.empty())) {
                        issue(r.id + ": verified collision evidence unavailable; visual appearance is insufficient");
                        continue;
                    }
                    if (r.category == TileCategory::slope && r.slopeRise <= 0) {
                        issue(r.id + ": slope rise unavailable");
                        continue;
                    }
                    labels[cell] = int(ri);
                    break;
                }
                if (labels[cell] < 0)
                    ++built.unknown;
            }
            for (unsigned y = 0; y < map.rows; ++y)
                for (unsigned x = 0; x < map.columns; ++x) {
                    if (stop.stop_requested()) {
                        result_.modules.clear();
                        issue("Reconstruction cancelled");
                        return result_;
                    }
                    const auto at = std::size_t(y) * map.columns + x;
                    if (visited[at] || labels[at] < 0)
                        continue;
                    const auto ruleIndex = labels[at];
                    const auto &r = pack.rules[ruleIndex];
                    unsigned width = 1, height = 1;
                    if (r.merge && r.category != TileCategory::slope) {
                        while (x + width < map.columns && !visited[at + width] && labels[at + width] == ruleIndex)
                            ++width;
                        bool next = true;
                        while (next && y + height < map.rows) {
                            for (unsigned dx = 0; dx < width; ++dx)
                                if (visited[at + std::size_t(height) * map.columns + dx] ||
                                    labels[at + std::size_t(height) * map.columns + dx] != ruleIndex) {
                                    next = false;
                                    break;
                                }
                            if (next)
                                ++height;
                        }
                    }
                    GeneratedModule module;
                    module.key = pack.id + "/" + std::to_string(layer) + "/" + std::to_string(at);
                    module.rule = r.id;
                    module.asset = r.category == TileCategory::slope && r.module.empty() ? "mrr-slope" : r.module;
                    module.category = r.category;
                    module.layer = layer;
                    module.cells = width * height;
                    module.repeat = {r.uvRepeat * width, r.uvRepeat * height};
                    module.evidence = r.evidence;
                    module.evidence.context = observation.context;
                    module.evidence.first = module.evidence.last = observation.frame;
                    module.evidence.graphics = {"layer/" + std::to_string(layer) + "/cells/" + std::to_string(at) +
                                                "+" + std::to_string(width) + "x" + std::to_string(height)};
                    module.evidence.method = "authored classification + deterministic rectangular region extrusion";
                    module.evidence.reasons.push_back(
                        "Depth is authored, not recovered; generated mesh never supplies gameplay collision");
                    module.transform.position =
                        map.origin + Vec3{(float(x) + float(width - 1) * .5F) * map.cellSize.x,
                                          (float(y) + float(height - 1) * .5F) * map.cellSize.y, r.z};
                    module.transform.scale = {width * map.cellSize.x, height * map.cellSize.y, r.depth};
                    if (r.category == TileCategory::platform || r.category == TileCategory::ceiling ||
                        r.category == TileCategory::water) {
                        const float top = module.transform.position.y + module.transform.scale.y * .5F;
                        module.transform.scale.y = std::min(r.thickness, module.transform.scale.y);
                        module.transform.position.y = top - module.transform.scale.y * .5F;
                    }
                    if (r.category == TileCategory::slope)
                        module.transform.scale.y = r.slopeRise;
                    module.material.color = r.color;
                    module.material.filter = SpriteFilter::nearest;
                    module.material.roughness = .9F;
                    if (r.category == TileCategory::water) {
                        module.material.opacity = .6F;
                        module.material.alpha = Material::Alpha::blend;
                        module.material.castShadow = false;
                    }
                    const auto random = (std::uint64_t(pack.seed) * 1664525 + at * 1013904223ULL + layer * 7919) % 17;
                    module.material.color = module.material.color * (.96F + float(random) * .005F);
                    for (unsigned dy = 0; dy < height; ++dy)
                        for (unsigned dx = 0; dx < width; ++dx) {
                            const auto index = at + std::size_t(dy) * map.columns + dx;
                            visited[index] = true;
                            const unsigned cx = x + dx, cy = y + dy;
                            const bool left = cx == 0 || labels[index - 1] != ruleIndex,
                                       right = cx + 1 == map.columns || labels[index + 1] != ruleIndex,
                                       down = cy == 0 || labels[index - map.columns] != ruleIndex,
                                       up = cy + 1 == map.rows || labels[index + map.columns] != ruleIndex;
                            module.edges += left + right + down + up;
                            module.corners += (left || right) && (down || up);
                        }
                    if (module.corners && !r.cornerModule.empty())
                        module.asset = r.cornerModule;
                    else if (module.edges && !r.edgeModule.empty())
                        module.asset = r.edgeModule;
                    built.modules.push_back(std::move(module));
                    demand(built.modules.size() <= budget_.modules && built.modules.size() <= 16384,
                           "Generated module limit exceeded");
                }
            cache = std::move(built);
            ++result_.rebuilt;
        }
        result_.unknown += cache->unknown;
        for (auto module : cache->modules) {
            module.transform.position = module.transform.position + map.scrollOffset;
            module.evidence.last = observation.frame;
            result_.modules.push_back(std::move(module));
            demand(result_.modules.size() <= budget_.modules, "Frame module budget exceeded");
        }
    }
    if (result_.unknown)
        issue(std::to_string(result_.unknown) +
              " unclassified/unaccepted cells omitted; original framebuffer comparison remains available");
    result_.milliseconds = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return result_;
}
MeshData slopeModule() {
    MeshData m;
    const std::array<Vec3, 6> p{Vec3{-.5F, -.5F, -.5F}, Vec3{.5F, -.5F, -.5F}, Vec3{.5F, .5F, -.5F},
                                Vec3{-.5F, -.5F, .5F},  Vec3{.5F, -.5F, .5F},  Vec3{.5F, .5F, .5F}};
    constexpr unsigned triangles[]{0, 2, 1, 3, 4, 5, 0, 1, 4, 0, 4, 3, 1, 2, 5, 1, 5, 4, 0, 3, 5, 0, 5, 2};
    for (unsigned i = 0; i < std::size(triangles); i += 3) {
        const auto a = p[triangles[i]], b = p[triangles[i + 1]], c = p[triangles[i + 2]];
        const auto n = normalized(cross(b - a, c - a), {0, 1, 0});
        for (unsigned j = 0; j < 3; ++j) {
            m.indices.push_back(std::uint16_t(m.vertices.size()));
            m.vertices.push_back({p[triangles[i + j]], n, {float(j == 1), float(j == 2)}});
        }
    }
    return m;
}
std::string validateProfileSpec(std::string_view source) {
    const auto j = parseJson(source, 512 * 1024);
    fields(j, {"version", "rulePack", "mappings"});
    demand(j.at("version") == 1, "Unsupported reconstruction profile version");
    const auto pack = text(j, "rulePack", 240);
    if (!pack.empty()) {
        const auto path = std::filesystem::path(pack);
        demand(!path.is_absolute() && path.extension() == ".json", "Rule pack must be a relative JSON reference");
        for (const auto &part : path)
            demand(part != ".." && part != "." && part.string().find_first_of(":\\") == std::string::npos,
                   "Unsafe rule-pack path");
    }
    demand(j.at("mappings").is_array() && j.at("mappings").size() <= 256, "Profile mapping budget exceeded");
    std::set<std::string> selectors;
    for (const auto &row : j.at("mappings")) {
        fields(row, {"source", "asset", "status", "author", "notes", "evidence"});
        const auto key = text(row, "source", 512);
        demand(selectors.insert(key).second && key.starts_with("object/"),
               "Duplicate/unsupported accepted runtime selector");
        const auto value = std::string_view(key).substr(7);
        std::uint64_t id{};
        const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), id);
        demand(error == std::errc{} && end == value.data() + value.size(), "Invalid object selector");
        demand(identifier(text(row, "asset", 128)) && accepted(status(row.at("status"))) &&
                   !text(row, "author", 128).empty() && !text(row, "notes", 1024).empty(),
               "Unreviewed mapping cannot enter a runtime profile");
        static_cast<void>(evidence(row.at("evidence")));
    }
    return pack;
}
GeneratedProfile generateProfile(std::string_view base, std::string id, std::span<const MatchSource> sources,
                                 const AssetLibrary &library, const ReviewLedger &ledger, std::string pack) {
    auto visual = parseJson(base);
    demand(visual.at("type") == "visual" && visual.at("version") == 1 && identifier(id) && id.size() <= 64,
           "Expected valid visual profile template/ID");
    visual["id"] = id;
    visual["name"] = id + " authored reconstruction";
    GeneratedProfile result;
    Json metadata = Json::array();
    demand(sources.size() <= 256, "Profile source budget exceeded");
    std::set<std::string> processed;
    for (const auto &source : sources) {
        demand(processed.insert(source.key).second, "Duplicate runtime source mapping");
        const auto *correction = ledger.find(source.key);
        if (!correction || !accepted(correction->status)) {
            result.unresolved.push_back(source.key + (correction && correction->status == Status::rejected
                                                          ? ": rejected"
                                                          : ": unresolved suggestion"));
            continue;
        }
        const auto asset = std::ranges::find(library.assets(), correction->asset, &AssetMetadata::id);
        if (asset == library.assets().end() || !asset->available) {
            result.unresolved.push_back(source.key + ": accepted asset unavailable");
            continue;
        }
        if (!source.key.starts_with("object/")) {
            result.unresolved.push_back(source.key + ": graphics candidate has no reviewed runtime object selector");
            continue;
        }
        std::uint64_t object{};
        const auto digits = std::string_view(source.key).substr(7);
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), object);
        demand(error == std::errc{} && end == digits.data() + digits.size(), "Invalid stable object selector");
        Json appearance;
        const bool sprite = asset->kind == AssetKind::sprite || asset->kind == AssetKind::atlas;
        const bool mesh = asset->kind == AssetKind::mesh || asset->kind == AssetKind::environment;
        const bool material = asset->kind == AssetKind::material || asset->kind == AssetKind::texture;
        if (!sprite && !mesh && !material) {
            result.unresolved.push_back(source.key + ": unsupported runtime replacement capability");
            continue;
        }
        const auto hasId = [](const Json &rows, const std::string &name) {
            return std::ranges::any_of(rows, [&](const auto &row) { return row.at("id") == name; });
        };
        if (sprite || mesh) {
            appearance = Json{{"kind", sprite ? "sprite" : "mesh"},
                              {"scale", Json::array({asset->worldScale, asset->worldScale, asset->worldScale})}};
            if (mesh && asset->file.empty()) {
                demand(asset->source == "builtin:box" || asset->source == "builtin:crystal",
                       "Unknown file-free primitive");
                appearance["primitive"] = asset->source.substr(8);
            } else {
                appearance["asset"] = asset->id;
                if (!hasId(visual["assets"], asset->id)) {
                    Json definition{{"id", asset->id}, {"kind", sprite ? "atlas" : "mesh"}};
                    if (asset->file.empty())
                        definition["builtin"] = "demo-robots";
                    else
                        definition["file"] = asset->file;
                    visual["assets"].push_back(definition);
                }
            }
            if (sprite) {
                demand(!asset->actor.empty(), "Sprite replacement needs an atlas actor");
                appearance["actor"] = asset->actor;
                appearance["billboard"] = "upright";
                appearance["anchor"] = "native-feet";
                appearance["offset"] = vectorJson({source.anchorOffset.x, 0, source.anchorOffset.z});
                const auto dirs = correction->directions ? correction->directions : asset->directions;
                demand(dirs <= asset->directions, "Reviewed direction count exceeds available frames");
                appearance["directions"] = dirs;
                appearance["animationRate"] = correction->animationRate;
                const auto containsClip = [&](const std::string &clip) {
                    return std::ranges::find(asset->animations, clip) != asset->animations.end();
                };
                if (!correction->animation.empty()) {
                    demand(containsClip(correction->animation), "Reviewed animation unavailable");
                    Json aliases = Json::array();
                    for (const auto &clip : source.animations)
                        aliases.push_back(Json{{"from", clip}, {"to", correction->animation}});
                    appearance["aliases"] = aliases;
                }
                if (!correction->fallbackClip.empty()) {
                    demand(containsClip(correction->fallbackClip), "Reviewed fallback animation unavailable");
                    appearance["fallbackClip"] = correction->fallbackClip;
                }
            }
        } else {
            const auto materialName = asset->kind == AssetKind::material ? asset->id : asset->id + "-material";
            appearance = Json{{"kind", "material"}, {"material", materialName}};
            if (!visual.contains("materials"))
                visual["materials"] = Json::array();
            if (!hasId(visual["materials"], materialName)) {
                Json value;
                if (asset->kind == AssetKind::texture) {
                    if (!hasId(visual["assets"], asset->id))
                        visual["assets"].push_back(Json{{"id", asset->id},
                                                        {"kind", "texture"},
                                                        {"file", asset->file},
                                                        {"dimensions", Json::array({unsigned(asset->dimensions.x),
                                                                                    unsigned(asset->dimensions.y)})}});
                    value = Json{{"color", Json::array({1, 1, 1})}, {"texture", asset->id}, {"roughness", .95}};
                } else {
                    demand(asset->material.has_value(), "Reviewed material unavailable");
                    value = materialJson(*asset->material);
                }
                visual["materials"].push_back(Json{{"id", materialName}, {"value", value}});
            }
        }
        const auto ruleId = "reconstruction-" + std::to_string(object);
        for (auto i = visual["rules"].begin(); i != visual["rules"].end();) {
            if (i->at("id") == ruleId)
                i = visual["rules"].erase(i);
            else
                ++i;
        }
        visual["rules"].push_back(Json{{"id", ruleId},
                                       {"scope", "instance"},
                                       {"priority", 100},
                                       {"match", Json{{"instance", object}}},
                                       {"appearance", appearance}});
        metadata.push_back(Json{{"source", source.key},
                                {"asset", asset->id},
                                {"status", unsigned(correction->status)},
                                {"author", correction->author},
                                {"notes", correction->notes},
                                {"evidence", evidenceJson(source.evidence)}});
    }
    visual["reconstruction"] = Json{{"version", 1}, {"rulePack", pack}, {"mappings", metadata}};
    result.json = visual.dump(2) + "\n";
    return result;
}
} // namespace mrr::reconstruction
