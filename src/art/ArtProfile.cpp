// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/ArtDirection.hpp>
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace mrr::art {
namespace {
using J = nlohmann::json;
void need(bool b, std::string_view s) {
    if (!b)
        throw std::runtime_error("Art profile: " + std::string(s));
}
void keys(const J &j, std::initializer_list<std::string_view> allowed) {
    need(j.is_object(), "object required");
    for (const auto &[k, v] : j.items()) {
        (void)v;
        need(std::find(allowed.begin(), allowed.end(), k) != allowed.end(), "unknown field " + k);
    }
}
std::string text(const J &j, const char *k, std::string fallback = {}, std::size_t max = 512) {
    if (!j.contains(k))
        return fallback;
    need(j.at(k).is_string(), "text required");
    auto s = j.at(k).get<std::string>();
    need(s.size() <= max && s.find('\0') == s.npos, "text limit");
    return s;
}
float num(const J &j, const char *k, float fallback, float low, float high) {
    if (!j.contains(k))
        return fallback;
    need(j.at(k).is_number(), "number required");
    auto n = j.at(k).get<float>();
    need(std::isfinite(n) && n >= low && n <= high, "number range");
    return n;
}
unsigned integer(const J &j, const char *k, unsigned fallback, unsigned maximum) {
    if (!j.contains(k))
        return fallback;
    need(j.at(k).is_number_integer() && j.at(k).get<std::int64_t>() >= 0 &&
             j.at(k).get<std::uint64_t>() <= maximum,
         "integer range");
    return j.at(k).get<unsigned>();
}
Vec3 vec(const J &j, Vec3 fallback, float low, float high) {
    if (j.is_null())
        return fallback;
    need(j.is_array() && j.size() == 3, "three components required");
    float a[3]{};
    for (unsigned i = 0; i < 3; ++i) {
        need(j[i].is_number(), "vector number");
        a[i] = j[i].get<float>();
        need(std::isfinite(a[i]) && a[i] >= low && a[i] <= high, "vector range");
    }
    return {a[0], a[1], a[2]};
}
J vector(Vec3 v) { return J::array({v.x, v.y, v.z}); }
std::string identifier(const J &j, const char *k) {
    auto s = text(j, k);
    need(!s.empty() && s.size() <= 96 &&
             std::all_of(
                 s.begin(), s.end(),
                 [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-' || c == '.'; }) &&
             s != "." && s != "..",
         "identifier");
    return s;
}
Grade grade(const J &j) {
    keys(j,
         {"exposure", "contrast", "saturation", "temperature", "tint", "lift", "gamma", "gain", "toneMap"});
    Grade g;
    g.exposure = num(j, "exposure", 1, .01F, 20);
    g.contrast = num(j, "contrast", 1, 0, 3);
    g.saturation = num(j, "saturation", 1, 0, 3);
    g.temperature = num(j, "temperature", 0, -1, 1);
    if (j.contains("tint"))
        g.tint = vec(j.at("tint"), g.tint, 0, 8);
    if (j.contains("lift"))
        g.lift = vec(j.at("lift"), g.lift, -1, 1);
    if (j.contains("gamma"))
        g.gamma = vec(j.at("gamma"), g.gamma, .1F, 4);
    if (j.contains("gain"))
        g.gain = vec(j.at("gain"), g.gain, 0, 4);
    g.toneMap = ToneMap(integer(j, "toneMap", 0, 2));
    return g;
}
J gradeJson(const Grade &g) {
    return {{"exposure", g.exposure},       {"contrast", g.contrast}, {"saturation", g.saturation},
            {"temperature", g.temperature}, {"tint", vector(g.tint)}, {"lift", vector(g.lift)},
            {"gamma", vector(g.gamma)},     {"gain", vector(g.gain)}, {"toneMap", unsigned(g.toneMap)}};
}
Patch patch(const J &j) {
    keys(j, {"grade", "videoGrade", "filter", "pixelGrid", "applyMaterials", "applyFilter", "styleUi",
             "outlines", "pixelWidth", "pixelHeight", "paletteLimit", "roughness", "metallic",
             "normalStrength", "emissionLimit", "palette", "texture", "maps"});
    Patch p;
    if (j.contains("grade"))
        p.grade = grade(j.at("grade"));
    if (j.contains("videoGrade"))
        p.videoGrade = grade(j.at("videoGrade"));
    if (j.contains("filter")) {
        auto s = text(j, "filter");
        need(s == "nearest" || s == "linear", "filter");
        p.filter = s == "nearest" ? SpriteFilter::nearest : SpriteFilter::linear;
    }
#define BOOL(k)                                                                                              \
    if (j.contains(#k)) {                                                                                    \
        need(j.at(#k).is_boolean(), "boolean required");                                                     \
        p.k = j.at(#k).get<bool>();                                                                          \
    }
    BOOL(pixelGrid);
    BOOL(applyMaterials);
    BOOL(applyFilter);
    BOOL(styleUi);
    BOOL(outlines);
#undef BOOL
    if (j.contains("pixelWidth")) {
        p.pixelWidth = integer(j, "pixelWidth", 320, 4096);
        need(*p.pixelWidth >= 16, "pixel width");
    }
    if (j.contains("pixelHeight")) {
        p.pixelHeight = integer(j, "pixelHeight", 240, 4096);
        need(*p.pixelHeight >= 16, "pixel height");
    }
    if (j.contains("paletteLimit"))
        p.paletteLimit = integer(j, "paletteLimit", 0, 256);
    if (j.contains("roughness"))
        p.roughness = num(j, "roughness", .75F, 0, 1);
    if (j.contains("metallic"))
        p.metallic = num(j, "metallic", 0, 0, 1);
    if (j.contains("normalStrength"))
        p.normalStrength = num(j, "normalStrength", 1, 0, 4);
    if (j.contains("emissionLimit"))
        p.emissionLimit = num(j, "emissionLimit", 8, 0, 64);
    if (j.contains("palette"))
        p.palette =
            parsePalette(J{{"type", "mrr-palette"}, {"version", 1}, {"colors", j.at("palette")}}.dump());
    if (j.contains("texture"))
        p.texture = parseTextureOptions(j.at("texture").dump());
    if (j.contains("maps"))
        p.maps = parseMapOptions(j.at("maps").dump());
    return p;
}
J patchJson(const Patch &p) {
    J j = J::object();
    if (p.grade)
        j["grade"] = gradeJson(*p.grade);
    if (p.videoGrade)
        j["videoGrade"] = gradeJson(*p.videoGrade);
    if (p.filter)
        j["filter"] = *p.filter == SpriteFilter::nearest ? "nearest" : "linear";
#define SAVE(k)                                                                                              \
    if (p.k)                                                                                                 \
    j[#k] = *p.k
    SAVE(pixelGrid);
    SAVE(applyMaterials);
    SAVE(applyFilter);
    SAVE(styleUi);
    SAVE(outlines);
    SAVE(pixelWidth);
    SAVE(pixelHeight);
    SAVE(paletteLimit);
    SAVE(roughness);
    SAVE(metallic);
    SAVE(normalStrength);
    SAVE(emissionLimit);
    SAVE(palette);
#undef SAVE
    if (p.texture)
        j["texture"] = J::parse(textureOptionsJson(*p.texture));
    if (p.maps)
        j["maps"] = J::parse(mapOptionsJson(*p.maps));
    return j;
}
environment::Confidence confidence(std::string_view s) {
    constexpr std::array<std::string_view, 5> names{"unknown", "inferred", "authored", "derived", "verified"};
    auto it = std::find(names.begin(), names.end(), s);
    need(it != names.end(), "confidence");
    return environment::Confidence(it - names.begin());
}
std::string_view confidenceName(environment::Confidence c) {
    return std::array<std::string_view, 5>{"unknown", "inferred", "authored", "derived", "verified"}.at(
        unsigned(c));
}
} // namespace
std::shared_ptr<const Profile> parseProfile(std::string_view source) {
    need(source.size() <= 256 * 1024, "document budget");
    std::vector<std::set<std::string>> seen;
    unsigned nodes{};
    const auto j = J::parse(source, [&](int depth, J::parse_event_t e, J &v) {
        need(depth < 32 && ++nodes <= 80000, "JSON depth/node budget");
        if (e == J::parse_event_t::object_start)
            seen.emplace_back();
        if (e == J::parse_event_t::key)
            need(seen.back().insert(v.get<std::string>()).second, "duplicate key");
        if (e == J::parse_event_t::object_end)
            seen.pop_back();
        return true;
    });
    keys(j, {"version", "preset", "game", "scenes", "assets"});
    need(j.at("version").is_number_integer() && j.at("version") == 1, "version");
    auto p = std::make_shared<Profile>();
    p->preset = text(j, "preset", "original");
    static_cast<void>(preset(p->preset));
    if (j.contains("game"))
        p->game = patch(j.at("game"));
    if (j.contains("scenes")) {
        need(j.at("scenes").is_array() && j.at("scenes").size() <= 128, "scene budget");
        std::set<std::string> ids;
        for (const auto &s : j.at("scenes")) {
            keys(s, {"id", "scene", "environmentState", "evidence", "cinematicOnly", "priority",
                     "confirmationFrames", "transitionSeconds", "conditions", "region", "override"});
            ScenePolicy r;
            r.id = identifier(s, "id");
            need(ids.insert(r.id).second, "duplicate scene policy");
            r.scene = text(s, "scene");
            r.environmentState = text(s, "environmentState");
            r.evidence = text(s, "evidence");
            need(!r.evidence.empty(), "scene evidence required");
            if (s.contains("cinematicOnly")) {
                need(s.at("cinematicOnly").is_boolean(), "cinematic boolean");
                r.cinematicOnly = s.at("cinematicOnly").get<bool>();
            }
            if (s.contains("priority")) {
                const auto &v = s.at("priority");
                need(v.is_number_integer() && v.get<double>() >= -10000 && v.get<double>() <= 10000,
                     "priority");
                r.priority = v.get<int>();
            }
            r.confirmationFrames = integer(s, "confirmationFrames", 2, 120);
            need(r.confirmationFrames > 0, "confirmation frames");
            r.transitionSeconds = num(s, "transitionSeconds", .25F, 0, 30);
            r.override = patch(s.at("override"));
            if (s.contains("conditions")) {
                need(s.at("conditions").is_array() && s.at("conditions").size() <= 32, "condition budget");
                for (const auto &q : s.at("conditions")) {
                    keys(q, {"field", "min", "max", "confidence"});
                    environment::Condition c;
                    c.field = identifier(q, "field");
                    c.minimum = integer(q, "min", 0, 0xffffffffU);
                    c.maximum = integer(q, "max", 0xffffffffU, 0xffffffffU);
                    need(c.minimum <= c.maximum, "condition bounds");
                    c.minimumConfidence = confidence(text(q, "confidence", "verified"));
                    need(c.minimumConfidence >= environment::Confidence::authored,
                         "heuristic scene fields require explicit review");
                    r.conditions.push_back(c);
                }
            }
            if (s.contains("region")) {
                const auto &q = s.at("region");
                keys(q, {"min", "max", "target"});
                environment::Region region;
                region.bounds = {vec(q.at("min"), {}, -1e6F, 1e6F), vec(q.at("max"), {}, -1e6F, 1e6F)};
                region.target = text(q, "target", "player");
                need(region.target == "player" || region.target == "camera", "region target");
                need(region.bounds.min.x < region.bounds.max.x && region.bounds.min.y < region.bounds.max.y &&
                         region.bounds.min.z < region.bounds.max.z,
                     "region bounds");
                r.region = region;
            }
            need(!r.scene.empty() || !r.environmentState.empty() || r.cinematicOnly ||
                     !r.conditions.empty() || r.region,
                 "scene policy needs a contextual selector");
            p->scenes.push_back(std::move(r));
        }
    }
    if (j.contains("assets")) {
        need(j.at("assets").is_object() && j.at("assets").size() <= 512, "asset policy budget");
        for (const auto &[id, a] : j.at("assets").items()) {
            static_cast<void>(identifier(J{{"id", id}}, "id"));
            keys(a, {"classification", "override", "excluded", "processAuthored", "logicalPixels",
                     "expectedTexelsPerUnit", "exceptions", "exceptionReason", "provenance"});
            AssetPolicy policy;
            if (a.contains("override"))
                policy.override = patch(a.at("override"));
            need(!policy.override.grade && !policy.override.videoGrade && !policy.override.pixelGrid &&
                     !policy.override.pixelWidth && !policy.override.pixelHeight && !policy.override.styleUi,
                 "scene-wide grade/pixel/UI settings cannot target one asset; use texture color controls for "
                 "a local derivative");
            for (const auto *key : {"excluded", "processAuthored"})
                if (a.contains(key))
                    need(a.at(key).is_boolean(), "asset boolean");
            policy.excluded = a.value("excluded", false);
            policy.processAuthored = a.value("processAuthored", false);
            policy.logicalPixels = num(a, "logicalPixels", 1, .01F, 256);
            policy.expectedTexelsPerUnit = num(a, "expectedTexelsPerUnit", 0, 0, 16384);
            policy.exceptionReason = text(a, "exceptionReason");
            if (a.contains("provenance")) {
                const auto &q = a.at("provenance");
                keys(q, {"source", "author", "license", "game", "history", "authored",
                         "redistributionAllowed", "sourceHash", "outputHash", "generator", "texture", "maps",
                         "mapMethods", "maskHashes"});
                need(q.dump().size() <= 16384, "provenance budget");
                for (const auto *key : {"source", "author", "license", "game", "history", "sourceHash",
                                        "outputHash", "generator"})
                    if (q.contains(key))
                        static_cast<void>(text(q, key, {}, 8192));
                for (const auto *key : {"authored", "redistributionAllowed"})
                    if (q.contains(key))
                        need(q.at(key).is_boolean(), "provenance declaration boolean");
                if (q.contains("texture"))
                    static_cast<void>(parseTextureOptions(q.at("texture").dump()));
                if (q.contains("maps"))
                    static_cast<void>(parseMapOptions(q.at("maps").dump()));
                for (const auto *key : {"mapMethods", "maskHashes"})
                    if (q.contains(key)) {
                        need(q.at(key).is_object() && q.at(key).size() <= 16, "provenance map budget");
                        for (const auto &[name, value] : q.at(key).items()) {
                            need(name.size() <= 64 && value.is_string() &&
                                     value.get_ref<const std::string &>().size() <= 512,
                                 "provenance map text");
                        }
                    }
                policy.provenanceJson = q.dump();
            }
            if (a.contains("exceptions")) {
                need(a.at("exceptions").is_array() && a.at("exceptions").size() <= 64, "exception budget");
                for (const auto &e : a.at("exceptions")) {
                    need(e.is_string(), "exception code");
                    auto code = e.get<std::string>();
                    need(!code.empty() && code.size() <= 64, "exception code length");
                    need(policy.exceptions.insert(code).second, "duplicate exception");
                }
                need(policy.exceptions.empty() || !policy.exceptionReason.empty(),
                     "approved exceptions need a reason");
            }
            if (a.contains("classification")) {
                const auto &q = a.at("classification");
                keys(q, {"category", "confidence", "source", "game", "rule", "verified"});
                auto name = text(q, "category", "unknown");
                unsigned category = 0;
                while (category < 14 && categoryName(Category(category)) != name)
                    ++category;
                need(category < 14, "category");
                auto &c = policy.classification;
                c.category = Category(category);
                c.confidence = confidence(text(q, "confidence", "unknown"));
                c.source = text(q, "source");
                c.game = text(q, "game");
                c.rule = text(q, "rule");
                if (q.contains("verified"))
                    need(q.at("verified").is_boolean(), "verified boolean");
                c.verified = q.value("verified", false);
                need(!c.verified || (c.category != Category::unknown &&
                                     c.confidence == environment::Confidence::verified && !c.source.empty() &&
                                     !c.game.empty() && !c.rule.empty()),
                     "verified classification requires source, game and rule evidence");
            }
            p->assets.emplace(id, std::move(policy));
        }
    }
    return p;
}
std::string profileJson(const Profile &p) {
    J j{{"version", 1},
        {"preset", p.preset},
        {"game", patchJson(p.game)},
        {"scenes", J::array()},
        {"assets", J::object()}};
    for (const auto &r : p.scenes) {
        J q{{"id", r.id},
            {"scene", r.scene},
            {"environmentState", r.environmentState},
            {"evidence", r.evidence},
            {"cinematicOnly", r.cinematicOnly},
            {"priority", r.priority},
            {"confirmationFrames", r.confirmationFrames},
            {"transitionSeconds", r.transitionSeconds},
            {"override", patchJson(r.override)},
            {"conditions", J::array()}};
        for (const auto &c : r.conditions)
            q["conditions"].push_back({{"field", c.field},
                                       {"min", c.minimum},
                                       {"max", c.maximum},
                                       {"confidence", confidenceName(c.minimumConfidence)}});
        if (r.region)
            q["region"] = {{"min", vector(r.region->bounds.min)},
                           {"max", vector(r.region->bounds.max)},
                           {"target", r.region->target}};
        j["scenes"].push_back(std::move(q));
    }
    for (const auto &[id, a] : p.assets) {
        const auto &c = a.classification;
        j["assets"][id] = {{"classification",
                            {{"category", categoryName(c.category)},
                             {"confidence", confidenceName(c.confidence)},
                             {"source", c.source},
                             {"game", c.game},
                             {"rule", c.rule},
                             {"verified", c.verified}}},
                           {"override", patchJson(a.override)},
                           {"excluded", a.excluded},
                           {"processAuthored", a.processAuthored},
                           {"logicalPixels", a.logicalPixels},
                           {"expectedTexelsPerUnit", a.expectedTexelsPerUnit},
                           {"exceptions", a.exceptions},
                           {"exceptionReason", a.exceptionReason}};
        if (!a.provenanceJson.empty())
            j["assets"][id]["provenance"] = J::parse(a.provenanceJson);
    }
    auto result = j.dump(2);
    static_cast<void>(parseProfile(result));
    return result;
}
} // namespace mrr::art
