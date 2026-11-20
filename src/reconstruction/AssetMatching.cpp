// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Reconstruction.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/Gltf.hpp>
#include "ReconstructionJson.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
#include <sstream>

namespace mrr::reconstruction {
using namespace detail;
namespace {
bool contains(const std::vector<std::string> &values, std::string_view value) {
    return std::ranges::find(values, value) != values.end();
}
std::filesystem::path assetPath(const std::filesystem::path &root, const std::filesystem::path &relative) {
    demand(!root.empty() && !relative.empty() && !relative.is_absolute(), "Asset requires a confined relative path");
    auto current = std::filesystem::canonical(root);
    const auto canonicalRoot = current;
    for (const auto &part : relative) {
        const auto name = part.string();
        demand(!name.empty() && name != "." && name != ".." && name.find_first_of("<>:\\|?*\"") == std::string::npos,
               "Unsafe asset reference");
        current /= part;
        demand(!std::filesystem::is_symlink(current), "Linked asset reference rejected");
    }
    const auto resolved = std::filesystem::weakly_canonical(current);
    auto a = canonicalRoot.begin(), b = resolved.begin();
    for (; a != canonicalRoot.end(); ++a, ++b)
        demand(b != resolved.end() && *a == *b, "Asset escapes root");
    return resolved;
}
std::string readBytes(const std::filesystem::path &file, std::size_t maximum) {
    demand(std::filesystem::is_regular_file(file) && std::filesystem::file_size(file) <= maximum,
           "Asset missing or exceeds file budget");
    const auto size = std::filesystem::file_size(file);
    std::string bytes(std::size_t(size), '\0');
    std::ifstream input(file, std::ios::binary);
    demand(bool(input.read(bytes.data(), std::streamsize(size))) && input.peek() == EOF, "Asset changed during read");
    return bytes;
}
MeshData meshJson(const Json &j) {
    demand(j.at("version") == 1 && j.at("vertices").is_array() && j.at("vertices").size() <= 65536 &&
               j.at("indices").is_array() && j.at("indices").size() <= 98304,
           "Mesh metadata limits");
    MeshData mesh;
    for (const auto &v : j.at("vertices")) {
        demand(v.is_array() && (v.size() == 8 || v.size() == 11), "Expected mesh vertex attributes");
        MeshVertex out{{v[0], v[1], v[2]}, {v[3], v[4], v[5]}, {v[6], v[7]}};
        if (v.size() == 11)
            out.color = {v[8], v[9], v[10]};
        mesh.vertices.push_back(out);
    }
    for (const auto &v : j.at("indices")) {
        const auto index = unsignedValue(v);
        demand(index < mesh.vertices.size() && index <= UINT16_MAX, "Mesh index outside vertex bounds");
        mesh.indices.push_back(std::uint16_t(index));
    }
    static_cast<void>(geometrySignature(mesh));
    return mesh;
}
Json assetJson(const AssetMetadata &a) {
    return Json{{"id", a.id},
                {"file", a.file},
                {"actor", a.actor},
                {"author", a.author},
                {"license", a.license},
                {"source", a.source},
                {"contentHash", a.contentHash},
                {"kind", unsigned(a.kind)},
                {"dimensions", vectorJson(a.dimensions)},
                {"worldScale", a.worldScale},
                {"animations", a.animations},
                {"materialSlots", a.materialSlots},
                {"tags", a.tags},
                {"modes", a.modes},
                {"directions", a.directions},
                {"verifiedType", a.verifiedType ? Json(unsigned(*a.verifiedType)) : Json()},
                {"signature", signatureJson(a.signature)},
                {"available", a.available},
                {"material", a.material ? materialJson(*a.material) : Json()}};
}
AssetMetadata asset(const Json &j) {
    fields(j, {"id", "file", "actor", "author", "license", "source", "contentHash", "kind", "dimensions", "worldScale",
               "animations", "materialSlots", "tags", "modes", "directions", "verifiedType", "signature", "available",
               "material"});
    AssetMetadata a;
    a.id = text(j, "id", 128);
    a.file = text(j, "file", 240);
    a.actor = text(j, "actor", 128);
    a.author = text(j, "author", 128);
    a.license = text(j, "license", 128);
    a.source = text(j, "source", 1024);
    a.contentHash = text(j, "contentHash", 128);
    const auto kind = unsignedValue(j.at("kind"));
    demand(kind <= unsigned(AssetKind::particle), "Unknown asset type");
    a.kind = AssetKind(kind);
    a.dimensions = vector(j.at("dimensions"));
    a.worldScale = j.at("worldScale").get<float>();
    a.animations = strings(j.at("animations"), 64, 64);
    a.materialSlots = strings(j.at("materialSlots"), 32, 64);
    a.tags = strings(j.at("tags"), 64, 64);
    a.modes = strings(j.at("modes"), 16, 64);
    a.directions = u32(j.at("directions"));
    if (!j.at("verifiedType").is_null()) {
        const auto type = unsignedValue(j.at("verifiedType"));
        demand(type <= unsigned(ObjectType::controlSwitch), "Invalid semantic asset class");
        a.verifiedType = ObjectType(type);
    }
    a.signature = signature(j.at("signature"));
    a.available = j.at("available").get<bool>();
    if (j.contains("material") && !j.at("material").is_null())
        a.material = material(j.at("material"));
    return a;
}
Json correctionJson(const Correction &c) {
    return Json{{"key", c.key},
                {"asset", c.asset},
                {"category", c.category},
                {"animation", c.animation},
                {"rule", c.rule},
                {"notes", c.notes},
                {"author", c.author},
                {"status", unsigned(c.status)},
                {"priority", unsigned(c.priority)},
                {"locked", c.locked},
                {"animationRate", c.animationRate},
                {"directions", c.directions},
                {"fallbackClip", c.fallbackClip}};
}
Correction correction(const Json &j) {
    fields(j, {"key", "asset", "category", "animation", "rule", "notes", "author", "status", "priority", "locked",
               "animationRate", "directions", "fallbackClip"});
    Correction c;
    c.key = text(j, "key", 512);
    c.asset = text(j, "asset", 128);
    c.category = text(j, "category", 64);
    c.animation = text(j, "animation", 64);
    c.rule = text(j, "rule", 128);
    c.notes = text(j, "notes", 1024);
    c.author = text(j, "author", 128);
    c.status = status(j.at("status"));
    const auto p = unsignedValue(j.at("priority"));
    demand(p <= unsigned(Priority::fallback), "Invalid mapping precedence");
    c.priority = Priority(p);
    c.locked = j.at("locked").get<bool>();
    c.animationRate = j.value("animationRate", 1.F);
    c.directions = j.value("directions", 0U);
    c.fallbackClip = j.value("fallbackClip", std::string{});
    demand(
        std::isfinite(c.animationRate) && c.animationRate >= .1F && c.animationRate <= 8 &&
            (c.directions == 0 || c.directions == 1 || c.directions == 4 || c.directions == 8 || c.directions == 16) &&
            c.fallbackClip.size() <= 64,
        "Invalid animation review settings");
    demand(!c.key.empty() && (!accepted(c.status) || (!c.author.empty() && !c.notes.empty())),
           "Reviewed correction requires author and evidence");
    return c;
}
} // namespace
std::string SignatureDatabase::serialize() const {
    Json rows = Json::array();
    for (const auto &r : records_)
        rows.push_back(Json{{"id", r.id},
                            {"kind", r.kind},
                            {"asset", r.asset},
                            {"signature", signatureJson(r.signature)},
                            {"evidence", evidenceJson(r.evidence)},
                            {"occurrences", r.occurrences},
                            {"collision", r.collision}});
    const auto output = Json{{"format", "mrr-graphics-signatures"}, {"version", 1}, {"records", rows}}.dump(2);
    parseJson(output, 16 * 1024 * 1024);
    return output;
}
SignatureDatabase SignatureDatabase::parse(std::string_view source, const Budget &budget) {
    const auto j = parseJson(source, 16 * 1024 * 1024);
    fields(j, {"format", "version", "records"});
    demand(j.at("format") == "mrr-graphics-signatures" && j.at("version") == 1 && j.at("records").is_array() &&
               j.at("records").size() <= budget.records,
           "Signature database format/count");
    SignatureDatabase database(budget);
    for (const auto &row : j.at("records")) {
        fields(row, {"id", "kind", "asset", "signature", "evidence", "occurrences", "collision"});
        SignatureRecord r;
        r.id = text(row, "id", 128);
        r.kind = text(row, "kind", 32);
        r.asset = text(row, "asset", 128);
        r.signature = signature(row.at("signature"));
        r.evidence = evidence(row.at("evidence"));
        r.occurrences = u32(row.at("occurrences"));
        demand(r.occurrences && r.occurrences <= 1000000000, "Invalid signature occurrence count");
        r.collision = row.at("collision").get<bool>();
        database.insert(std::move(r));
    }
    return database;
}
void AssetLibrary::add(AssetMetadata a, const std::filesystem::path &root) {
    demand(assets_.size() < std::min(4096U, budget_.assets) && identifier(a.id) && a.file.size() <= 240 &&
               !a.author.empty() && !a.license.empty() && a.author.size() <= 128 && a.license.size() <= 128 &&
               a.source.size() <= 1024,
           "Asset metadata/count limits");
    demand(std::ranges::none_of(assets_, [&](const auto &asset) { return asset.id == a.id; }), "Duplicate asset ID");
    demand(std::isfinite(a.worldScale) && a.worldScale > 0 && a.worldScale <= 1000 && a.dimensions.x >= 0 &&
               a.dimensions.y >= 0 && a.dimensions.z >= 0,
           "Invalid asset size/scale");
    static_cast<void>(vectorJson(a.dimensions));
    demand(a.directions == 1 || a.directions == 4 || a.directions == 8 || a.directions == 16,
           "Unsupported direction count");
    for (const auto *values : {&a.animations, &a.materialSlots, &a.tags, &a.modes})
        demand(values->size() <= 64 && std::ranges::all_of(*values, [](const auto &v) { return v.size() <= 128; }),
               "Asset tag/animation budget");
    if (a.file.empty() && (a.kind == AssetKind::sprite || a.kind == AssetKind::atlas) &&
        a.source != "builtin:demo-robots")
        a.available = false;
    if (a.kind == AssetKind::animatedMesh)
        a.available = false;
    if (a.kind == AssetKind::particle)
        a.available = false; // Catalogued, no per-object particle replacement evaluator.
    if (a.material)
        static_cast<void>(materialJson(*a.material));
    if (a.file.empty() && (a.kind == AssetKind::mesh || a.kind == AssetKind::environment) &&
        a.source != "builtin:box" && a.source != "builtin:crystal")
        a.available = false; // Existing runtime does not evaluate skeletons.
    if (!a.file.empty()) {
        const auto relative = std::filesystem::path(a.file);
        demand(!relative.is_absolute(), "Absolute asset reference rejected");
        for (const auto &part : relative)
            demand(part != ".." && part != "." && part.string().find_first_of(":\\") == std::string::npos,
                   "Unsafe asset reference");
        if (root.empty())
            a.available = false;
        else {
            const auto path = assetPath(root, relative);
            if (!std::filesystem::is_regular_file(path))
                a.available = false;
            else {
                const auto bytes = readBytes(path, std::min<std::size_t>(budget_.bytes, 4 * 1024 * 1024));
                a.contentHash = std::to_string(analysis::contentDigest(std::as_bytes(std::span(bytes))));
                const auto extension = path.extension().string();
                if (a.kind == AssetKind::mesh || a.kind == AssetKind::environment) {
                    if (extension == ".gltf") {
                        const auto model = readGltfMesh(bytes, [&](std::string_view uri) {
                            return readBytes(assetPath(root, relative.parent_path() / std::filesystem::path(uri)),
                                             4 * 1024 * 1024);
                        });
                        a.signature = geometrySignature(model.mesh, budget_);
                    } else {
                        demand(extension == ".json", "Unsupported mesh file format");
                        a.signature = geometrySignature(meshJson(parseJson(bytes)), budget_);
                    }
                    a.dimensions = a.signature.dimensions;
                } else if (a.kind == AssetKind::atlas || a.kind == AssetKind::sprite) {
                    demand(extension == ".json", "Atlas requires bounded JSON");
                    const auto json = parseJson(bytes);
                    std::istringstream input(bytes);
                    const auto atlas = readSpriteAtlas(input);
                    const auto texture = relative.parent_path() / atlas.texture;
                    demand(texture.extension() == ".rgba", "Atlas requires raw RGBA image");
                    const auto pixels = readBytes(assetPath(root, texture), 4 * 1024 * 1024);
                    RgbaImage image{atlas.width, atlas.height, {pixels.begin(), pixels.end()}};
                    a.signature = imageSignature(image, budget_);
                    a.animations.clear();
                    a.directions = 16;
                    for (const auto &[actor, definition] : atlas.actors) {
                        if (!a.actor.empty() && actor != a.actor)
                            continue;
                        for (const auto &[clip, frames] : definition.clips) {
                            a.animations.push_back(clip);
                            const auto directions = unsigned(frames.directions.size());
                            demand(directions == 1 || directions == 4 || directions == 8 || directions == 16,
                                   "Unsupported atlas directions");
                            a.directions = std::min(a.directions, directions);
                        }
                    }
                    demand(!a.animations.empty(), "Atlas actor unavailable");
                    static_cast<void>(json);
                } else if (a.kind == AssetKind::texture) {
                    demand(extension == ".rgba" && a.dimensions.x >= 1 && a.dimensions.y >= 1 &&
                               a.dimensions.x <= 1024 && a.dimensions.y <= 1024 &&
                               std::floor(a.dimensions.x) == a.dimensions.x &&
                               std::floor(a.dimensions.y) == a.dimensions.y,
                           "Invalid raw texture dimensions/format");
                    a.signature = imageSignature(
                        {unsigned(a.dimensions.x), unsigned(a.dimensions.y), {bytes.begin(), bytes.end()}}, budget_);
                } else {
                    demand(extension == ".json", "Material/effect metadata requires JSON");
                    const auto parsed = parseJson(bytes);
                    if (a.kind == AssetKind::material)
                        a.material = material(parsed);
                }
            }
        }
    }
    if (a.kind == AssetKind::material && !a.material)
        a.available = false;
    assets_.push_back(std::move(a));
}
std::vector<const AssetMetadata *> AssetLibrary::search(const AssetQuery &q) const {
    std::vector<const AssetMetadata *> result;
    for (const auto &a : assets_) {
        if (q.kind && a.kind != *q.kind)
            continue;
        if (!q.license.empty() && a.license != q.license)
            continue;
        if (!q.mode.empty() && !contains(a.modes, q.mode))
            continue;
        if (q.directions && a.directions < q.directions)
            continue;
        if (!std::ranges::all_of(q.tags, [&](const auto &t) { return contains(a.tags, t); }) ||
            !std::ranges::all_of(q.animations, [&](const auto &t) { return contains(a.animations, t); }))
            continue;
        if (q.size) {
            const auto d = a.dimensions - *q.size;
            if (dot(d, d) > dot(*q.size, *q.size) * .5F)
                continue;
        }
        result.push_back(&a);
    }
    std::ranges::sort(result, {}, &AssetMetadata::id);
    return result;
}
std::string AssetLibrary::serialize() const {
    Json rows = Json::array();
    for (const auto &a : assets_)
        rows.push_back(assetJson(a));
    const auto source = Json{{"format", "mrr-asset-library"}, {"version", 1}, {"assets", rows}}.dump(2);
    parseJson(source, 16 * 1024 * 1024);
    return source;
}
AssetLibrary AssetLibrary::parse(std::string_view source, const std::filesystem::path &root, const Budget &budget) {
    const auto j = parseJson(source, 16 * 1024 * 1024);
    fields(j, {"format", "version", "assets"});
    demand(j.at("format") == "mrr-asset-library" && j.at("version") == 1 && j.at("assets").is_array() &&
               j.at("assets").size() <= budget.assets,
           "Asset library version/count");
    AssetLibrary library(budget);
    for (const auto &row : j.at("assets"))
        library.add(asset(row), root);
    return library;
}
std::vector<AssetSuggestion> matchAssets(const MatchSource &source, const AssetLibrary &library, unsigned maximum) {
    demand(maximum && maximum <= 128, "Asset suggestion row limit");
    std::vector<AssetSuggestion> suggestions;
    for (const auto &a : library.assets()) {
        const bool type = a.kind == source.desired ||
                          (source.desired == AssetKind::sprite && a.kind == AssetKind::atlas) ||
                          (source.desired == AssetKind::environment && a.kind == AssetKind::mesh);
        if (!type)
            continue;
        AssetSuggestion s;
        s.source = source.key;
        s.asset = a.id;
        s.evidence = source.evidence;
        s.evidence.method = "deterministic identifier/tag/shape/size/animation matching";
        s.evidence.status = Status::suggested;
        s.evidence.dependencies = {a.id};
        double score{};
        if (source.key == a.id) {
            score += 8;
            s.evidence.reasons.push_back("Exact authored asset identifier");
        }
        if (source.verifiedType && a.verifiedType == source.verifiedType) {
            score += 5;
            s.evidence.reasons.push_back("Verified semantic category agrees");
        } else if (source.verifiedType && a.verifiedType)
            s.evidence.contradictions.push_back("Asset semantic category conflicts");
        for (const auto &tag : source.tags)
            if (contains(a.tags, tag)) {
                score += 1;
                s.evidence.reasons.push_back("Shared tag: " + tag);
            }
        for (const auto &clip : source.animations)
            if (!contains(a.animations, clip)) {
                s.missing.push_back("Missing animation: " + clip);
                score -= 4;
            }
        if (source.directions > a.directions) {
            s.missing.push_back("Insufficient direction count");
            score -= 2;
        }
        if (source.signature.topology && source.signature.topology == a.signature.topology) {
            score += 3;
            s.evidence.reasons.push_back(
                "Normalized topology descriptor agrees; shape does not establish gameplay identity");
        }
        if (source.signature.exact && source.signature.exact == a.signature.exact &&
            source.signature.secondary == a.signature.secondary) {
            score += 4;
            s.evidence.reasons.push_back("Exact content descriptors agree");
        }
        const auto dimensions = source.signature.dimensions;
        double sizeScore{};
        unsigned axes{};
        for (auto pair : {std::pair(dimensions.x, a.dimensions.x), std::pair(dimensions.y, a.dimensions.y),
                          std::pair(dimensions.z, a.dimensions.z)})
            if (pair.first > 0 && pair.second > 0) {
                sizeScore += std::abs(std::log(pair.first / (pair.second * a.worldScale)));
                ++axes;
            }
        if (axes) {
            score += 2 * std::exp(-sizeScore / axes);
            s.evidence.reasons.push_back("Dimension ratio support " + std::to_string(std::exp(-sizeScore / axes)));
        }
        if (!a.available) {
            s.missing.push_back("Missing asset or unsupported runtime capability");
            s.evidence.status = Status::unsupported;
            score -= 10;
        }
        s.evidence.score = std::clamp(score / 20, .0, .95);
        s.evidence.contradictions.insert(s.evidence.contradictions.end(), s.missing.begin(), s.missing.end());
        s.evidence.reasons.push_back(
            "Suggestion requires review; dimensions/texture alone do not authorize replacement");
        suggestions.push_back(std::move(s));
    }
    std::stable_sort(suggestions.begin(), suggestions.end(), [](const auto &a, const auto &b) {
        if (a.evidence.score != b.evidence.score)
            return a.evidence.score > b.evidence.score;
        return a.asset < b.asset;
    });
    for (unsigned i = 0; i < suggestions.size(); ++i)
        if ((i && std::abs(suggestions[i].evidence.score - suggestions[i - 1].evidence.score) < .025) ||
            (i + 1 < suggestions.size() &&
             std::abs(suggestions[i].evidence.score - suggestions[i + 1].evidence.score) < .025)) {
            suggestions[i].ambiguous = true;
            suggestions[i].evidence.contradictions.push_back("Alternative assets have similar support");
        }
    if (suggestions.size() > maximum)
        suggestions.resize(maximum);
    return suggestions;
}
void ReviewLedger::set(Correction c, bool explicitReconsider) {
    static_cast<void>(correction(correctionJson(c)));
    demand(entries_.size() < 4096 || entries_.contains(c.key), "Review ledger entry limit");
    const auto found = entries_.find(c.key);
    if (found != entries_.end()) {
        const auto &prior = found->second;
        demand(explicitReconsider || (!prior.locked && prior.status != Status::rejected &&
                                      unsigned(c.priority) <= unsigned(prior.priority)),
               "Authored/locked/rejected mapping requires explicit reconsideration");
        history_.emplace_back(c.key, prior);
    } else
        history_.emplace_back(c.key, std::nullopt);
    if (history_.size() > 256)
        history_.erase(history_.begin());
    entries_[c.key] = std::move(c);
}
const Correction *ReviewLedger::find(std::string_view key) const {
    const auto i = entries_.find(std::string(key));
    return i == entries_.end() ? nullptr : &i->second;
}
bool ReviewLedger::restore(std::string_view key) {
    for (auto i = history_.rbegin(); i != history_.rend(); ++i)
        if (i->first == key) {
            if (i->second)
                entries_[i->first] = *i->second;
            else
                entries_.erase(i->first);
            history_.erase(std::next(i).base());
            return true;
        }
    return false;
}
std::string ReviewLedger::serialize() const {
    Json entries = Json::array(), history = Json::array();
    for (const auto &[key, c] : entries_) {
        static_cast<void>(key);
        entries.push_back(correctionJson(c));
    }
    for (const auto &[key, prior] : history_)
        history.push_back(Json{{"key", key}, {"previous", prior ? correctionJson(*prior) : Json()}});
    return Json{{"format", "mrr-reconstruction-review"}, {"version", 1}, {"entries", entries}, {"history", history}}
        .dump(2);
}
ReviewLedger ReviewLedger::parse(std::string_view source) {
    const auto j = parseJson(source, 4 * 1024 * 1024);
    fields(j, {"format", "version", "entries", "history"});
    demand(j.at("format") == "mrr-reconstruction-review" && j.at("version") == 1 && j.at("entries").is_array() &&
               j.at("entries").size() <= 4096 && j.at("history").is_array() && j.at("history").size() <= 256,
           "Review ledger version/count");
    ReviewLedger ledger;
    for (const auto &row : j.at("entries")) {
        auto c = correction(row);
        demand(ledger.entries_.emplace(c.key, c).second, "Duplicate review key");
    }
    for (const auto &row : j.at("history")) {
        fields(row, {"key", "previous"});
        ledger.history_.emplace_back(text(row, "key", 512), row.at("previous").is_null()
                                                                ? std::nullopt
                                                                : std::optional(correction(row.at("previous"))));
    }
    return ledger;
}
std::vector<AnimationSuggestion> suggestAnimations(const ObjectState &object, const AssetMetadata &asset, Evidence e) {
    std::vector<AnimationSuggestion> result;
    const auto suggest = [&](std::string clip, double score, std::string reason) {
        if (!contains(asset.animations, clip))
            return;
        auto evidence = e;
        evidence.score = score;
        evidence.status = Status::suggested;
        evidence.method = "observed state/event and available replacement clips";
        evidence.reasons.push_back(std::move(reason));
        evidence.dependencies = {asset.id};
        result.push_back({object.id ? std::to_string(*object.id) : "unidentified", clip, std::move(evidence)});
    };
    if (object.animation)
        suggest(object.animation->clip, .85,
                "Decoded animation label agrees with an available clip; verify state provenance");
    if (object.actor) {
        constexpr std::array names{"idle", "walk", "run", "jump", "fall", "land", "attack", "hurt", "death"};
        suggest(names.at(unsigned(object.actor->action)), .8,
                "Observed actor action supplies a candidate animation association");
    }
    if (object.velocity && dot(*object.velocity, *object.velocity) > .01F)
        suggest("walk", .35, "Motion alone is weak evidence and may represent sliding/falling");
    if (result.empty())
        suggest("idle", .1, "Explicit fallback candidate; semantic animation unavailable");
    return result;
}
} // namespace mrr::reconstruction
