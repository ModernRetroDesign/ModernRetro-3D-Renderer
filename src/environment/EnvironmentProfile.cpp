// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <ModernRetro3dRenderer/Environment.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace mrr::environment {
namespace {
using Json = nlohmann::json;
void demand(bool ok, std::string_view message) {
    if (!ok)
        throw std::runtime_error("Environment profile: " + std::string(message));
}
void keys(const Json &j, std::initializer_list<std::string_view> allowed,
          std::initializer_list<std::string_view> required = {}) {
    demand(j.is_object(), "expected object");
    for (auto k : required)
        demand(j.contains(k), "missing " + std::string(k));
    for (const auto &[k, v] : j.items()) {
        static_cast<void>(v);
        demand(std::find(allowed.begin(), allowed.end(), k) != allowed.end(), "unknown field " + k);
    }
}
std::string text(const Json &j, std::string_view key, std::size_t max = 512) {
    demand(j.contains(key) && j.at(key).is_string(), "expected string " + std::string(key));
    auto s = j.at(key).get<std::string>();
    demand(!s.empty() && s.size() <= max && s.find('\0') == s.npos, "invalid text " + std::string(key));
    return s;
}
bool identifier(std::string_view s) {
    return !s.empty() && s.size() <= 64 && std::isalnum(static_cast<unsigned char>(s.front())) &&
           std::all_of(s.begin(), s.end(),
                       [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_' || c == '.'; }) &&
           s != "." && s != "..";
}
std::string id(const Json &j, std::string_view k) {
    auto s = text(j, k, 64);
    demand(identifier(s), "invalid identifier " + std::string(k));
    return s;
}
double number(const Json &j, std::string_view k, double fallback, double low, double high) {
    if (!j.contains(k))
        return fallback;
    demand(j.at(k).is_number(), "expected number " + std::string(k));
    auto n = j.at(k).get<double>();
    demand(std::isfinite(n) && n >= low && n <= high, "number out of range " + std::string(k));
    return n;
}
std::uint64_t integer(const Json &j, std::string_view k, std::uint64_t fallback, std::uint64_t max) {
    if (!j.contains(k))
        return fallback;
    demand(j.at(k).is_number_unsigned() || (j.at(k).is_number_integer() && j.at(k).get<std::int64_t>() >= 0),
           "expected integer " + std::string(k));
    auto n = j.at(k).get<std::uint64_t>();
    demand(n <= max, "integer out of range " + std::string(k));
    return n;
}
bool boolean(const Json &j, std::string_view k, bool fallback = false) {
    if (!j.contains(k))
        return fallback;
    demand(j.at(k).is_boolean(), "expected boolean " + std::string(k));
    return j.at(k).get<bool>();
}
void list(const Json &j, std::size_t max) {
    demand(j.is_array() && j.size() <= max, "invalid or excessive array");
}
Vec3 vec(const Json &j, float limit = 1e6F) {
    demand(j.is_array() && j.size() == 3, "expected three components");
    Vec3 v;
    float *parts[] = {&v.x, &v.y, &v.z};
    for (unsigned i = 0; i < 3; ++i) {
        demand(j[i].is_number(), "expected vector number");
        auto n = j[i].get<double>();
        demand(std::isfinite(n) && std::abs(n) <= limit, "vector component out of range");
        *parts[i] = float(n);
    }
    return v;
}
Vec3 optionalVec(const Json &j, std::string_view k, Vec3 fallback, float limit = 1e6F) {
    return j.contains(k) ? vec(j.at(k), limit) : fallback;
}
Vec3 color(const Json &j, std::string_view k, Vec3 fallback) {
    auto v = optionalVec(j, k, fallback, 8);
    demand(v.x >= 0 && v.y >= 0 && v.z >= 0, "negative color");
    return v;
}
Region region(const Json &j) {
    keys(j, {"min", "max", "target"}, {"min", "max"});
    Region r;
    r.bounds = {vec(j.at("min")), vec(j.at("max"))};
    if (j.contains("target"))
        r.target = text(j, "target");
    demand(r.target == "player" || r.target == "camera", "invalid region target");
    demand(r.bounds.min.x < r.bounds.max.x && r.bounds.min.y < r.bounds.max.y &&
               r.bounds.min.z < r.bounds.max.z,
           "region must have positive volume");
    return r;
}
Confidence confidence(std::string_view s) {
    if (s == "verified")
        return Confidence::verified;
    if (s == "derived")
        return Confidence::derived;
    if (s == "authored")
        return Confidence::authored;
    if (s == "inferred")
        return Confidence::inferred;
    throw std::runtime_error("Environment profile: invalid confidence");
}
std::filesystem::path relativePath(std::string_view s) {
    auto p = std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(s.data()), s.size()));
    demand(!p.empty() && !p.is_absolute() && !p.has_root_name(), "asset path must be relative");
    for (const auto &part : p)
        demand(part != "..", "asset path cannot traverse parents");
    return p;
}
std::filesystem::path confined(const std::filesystem::path &root, const std::filesystem::path &path) {
    auto base = std::filesystem::weakly_canonical(root), resolved = std::filesystem::weakly_canonical(path);
    auto relative = resolved.lexically_relative(base);
    demand(!relative.empty() && !relative.is_absolute() && *relative.begin() != "..",
           "path escapes profile root");
    return resolved;
}
EnvironmentMaterial surface(const Json &j) {
    keys(j,
         {"type", "waveAmplitude", "waveFrequency", "waveSpeed", "refraction", "reflection", "wind",
          "wetness", "phase", "shoreline"},
         {"type"});
    EnvironmentMaterial m;
    auto type = text(j, "type");
    constexpr std::array names{"standard", "water", "glass", "foliage", "mirror", "ice"};
    auto it = std::find(names.begin(), names.end(), type);
    demand(it != names.end(), "unknown material surface");
    m.surface = EnvironmentSurface(it - names.begin());
    m.waveAmplitude = float(number(j, "waveAmplitude", 0, 0, 2));
    m.waveFrequency = float(number(j, "waveFrequency", 1, .01, 20));
    m.waveSpeed = float(number(j, "waveSpeed", 1, 0, 10));
    m.refraction = float(number(j, "refraction", 0, 0, .1));
    m.reflection = float(number(j, "reflection", 1, 0, 2));
    m.wind = float(number(j, "wind", 0, 0, 2));
    m.wetness = float(number(j, "wetness", 0, 0, 1));
    m.phase = float(number(j, "phase", 0, -10000, 10000));
    m.shoreline = boolean(j, "shoreline");
    return m;
}
EnvironmentRenderState atmosphere(const Json &j) {
    keys(j, {"sky", "mode", "zenith", "horizon", "sunDirection", "moonDirection", "sunIntensity",
             "moonIntensity", "stars", "clouds", "cloudScale", "haze", "underwater", "underwaterColor",
             "underwaterDensity", "distortion", "caustics", "heightFog", "fogHeight"});
    EnvironmentRenderState a;
    a.sky = boolean(j, "sky");
    auto mode = j.contains("mode") ? text(j, "mode") : "procedural";
    demand(mode == "procedural" || mode == "panorama" || mode == "cubemap", "invalid sky mode");
    a.skyMode = mode == "procedural" ? 0U : 1U;
    a.zenith = color(j, "zenith", a.zenith);
    a.horizon = color(j, "horizon", a.horizon);
    a.sunDirection = optionalVec(j, "sunDirection", a.sunDirection, 1);
    a.moonDirection = optionalVec(j, "moonDirection", a.moonDirection, 1);
    demand(dot(a.sunDirection, a.sunDirection) > 1e-8F && dot(a.moonDirection, a.moonDirection) > 1e-8F,
           "sky directions cannot be zero");
    a.sunIntensity = float(number(j, "sunIntensity", 1, 0, 20));
    a.moonIntensity = float(number(j, "moonIntensity", .05, 0, 4));
    a.stars = float(number(j, "stars", 0, 0, 1));
    a.clouds = float(number(j, "clouds", 0, 0, 1));
    a.cloudScale = float(number(j, "cloudScale", 1, .01, 20));
    a.haze = float(number(j, "haze", .1, 0, 1));
    a.underwater = boolean(j, "underwater");
    a.underwaterColor = color(j, "underwaterColor", a.underwaterColor);
    a.underwaterDensity = float(number(j, "underwaterDensity", .12, 0, 2));
    a.distortion = float(number(j, "distortion", .003, 0, .05));
    a.caustics = float(number(j, "caustics", 0, 0, 1));
    a.heightFog = float(number(j, "heightFog", 0, 0, 1));
    a.fogHeight = float(number(j, "fogHeight", 0, -10000, 10000));
    return a;
}
Settings settings(const Json &j, std::string name) {
    keys(j, {"name",          "enabled",        "space",      "atmosphere",     "weather",
             "intensity",     "wetness",        "snowCover",  "wind",           "emission",
             "shelters",      "waters",         "foliage",    "materials",      "decals",
             "skyAsset",      "exposure",       "fogDensity", "fogStart",       "fogColor",
             "lightColor",    "lightIntensity", "ambient",    "audio",          "particleBudget",
             "foliageBudget", "decalBudget",    "lightning",  "reducedFlashes", "lightningPeriod"},
         {"name"});
    Settings s;
    s.id = std::move(name);
    s.name = text(j, "name");
    s.enabled = boolean(j, "enabled", true);
    auto space = j.contains("space") ? text(j, "space") : "world";
    demand(space == "world" || space == "enhanced2d", "invalid environment space");
    s.space = space == "world" ? Space::world : Space::enhanced2d;
    if (j.contains("atmosphere"))
        s.atmosphere = atmosphere(j.at("atmosphere"));
    auto weather = j.contains("weather") ? text(j, "weather") : "clear";
    constexpr std::array weathers{"clear", "rain", "snow", "storm", "dust"};
    auto wi = std::find(weathers.begin(), weathers.end(), weather);
    demand(wi != weathers.end(), "invalid weather");
    s.weather = Weather(wi - weathers.begin());
    s.intensity = float(number(j, "intensity", 0, 0, 1));
    s.wetness = float(number(j, "wetness", 0, 0, 1));
    s.snowCover = float(number(j, "snowCover", 0, 0, 1));
    if (j.contains("wind")) {
        const auto &w = j.at("wind");
        keys(w, {"direction", "speed", "gust", "turbulence", "seed"});
        s.wind.direction = optionalVec(w, "direction", s.wind.direction, 1);
        s.wind.speed = float(number(w, "speed", 0, 0, 50));
        s.wind.gust = float(number(w, "gust", 0, 0, 20));
        s.wind.turbulence = float(number(w, "turbulence", 0, 0, 10));
        s.wind.seed = std::uint32_t(integer(w, "seed", 23, 0xffffffffU));
    }
    if (j.contains("emission"))
        s.emission = region(j.at("emission"));
    if (j.contains("shelters")) {
        list(j.at("shelters"), 64);
        for (const auto &r : j.at("shelters"))
            s.shelters.push_back(region(r));
    }
    std::set<std::string> ids;
    if (j.contains("waters")) {
        list(j.at("waters"), 32);
        for (const auto &w : j.at("waters")) {
            keys(w,
                 {"id", "evidence", "region", "height", "amplitude", "frequency", "speed", "refraction",
                  "reflection", "opacity", "color", "shoreline"},
                 {"id", "evidence", "region", "height"});
            Water a;
            a.id = id(w, "id");
            demand(ids.insert(a.id).second, "duplicate feature id");
            a.evidence = text(w, "evidence", 2048);
            a.region = region(w.at("region"));
            a.height = float(number(w, "height", 0, -10000, 10000));
            a.amplitude = float(number(w, "amplitude", .06, 0, 2));
            a.frequency = float(number(w, "frequency", 1, .01, 20));
            a.speed = float(number(w, "speed", 1, 0, 10));
            a.refraction = float(number(w, "refraction", .015, 0, .1));
            a.reflection = float(number(w, "reflection", .8, 0, 2));
            a.opacity = float(number(w, "opacity", .65, 0, 1));
            a.color = color(w, "color", a.color);
            a.shoreline = boolean(w, "shoreline", true);
            s.waters.push_back(a);
        }
    }
    if (j.contains("foliage")) {
        list(j.at("foliage"), 32);
        for (const auto &f : j.at("foliage")) {
            keys(f,
                 {"id", "evidence", "region", "count", "seed", "scale", "wind", "opacity", "visibilityRadius",
                  "color"},
                 {"id", "evidence", "region"});
            Vegetation v;
            v.id = id(f, "id");
            demand(ids.insert(v.id).second, "duplicate feature id");
            v.evidence = text(f, "evidence", 2048);
            v.region = region(f.at("region"));
            v.count = unsigned(integer(f, "count", 32, 4096));
            v.seed = std::uint32_t(integer(f, "seed", 23, 0xffffffffU));
            v.scale = float(number(f, "scale", 1, .01, 100));
            v.wind = float(number(f, "wind", .2, 0, 2));
            v.opacity = float(number(f, "opacity", 1, 0, 1));
            v.visibilityRadius = float(number(f, "visibilityRadius", 1, 0, 100));
            v.color = color(f, "color", v.color);
            s.foliage.push_back(v);
        }
    }
    if (j.contains("materials")) {
        list(j.at("materials"), 128);
        for (const auto &m : j.at("materials")) {
            keys(m, {"sources", "surface", "roughness", "metallic", "opacity", "emission", "scroll", "tint"},
                 {"sources", "surface"});
            MaterialOverride o;
            list(m.at("sources"), 256);
            demand(!m.at("sources").empty(), "material selection cannot be empty");
            for (const auto &source : m.at("sources")) {
                Json n = {{"id", source}};
                o.sources.push_back(integer(n, "id", 0, 0x1fffffffffffffULL));
            }
            o.environment = surface(m.at("surface"));
            o.roughness = float(number(m, "roughness", -1, 0, 1));
            o.metallic = float(number(m, "metallic", -1, 0, 1));
            o.opacity = float(number(m, "opacity", -1, 0, 1));
            o.emission = float(number(m, "emission", -1, 0, 20));
            o.tint = color(m, "tint", o.tint);
            if (m.contains("scroll")) {
                const auto &a = m.at("scroll");
                demand(a.is_array() && a.size() == 2, "scroll requires two components");
                Json n = {{"x", a[0]}, {"y", a[1]}};
                o.scroll = {float(number(n, "x", 0, -10, 10)), float(number(n, "y", 0, -10, 10))};
            }
            s.materials.push_back(o);
        }
    }
    if (j.contains("decals")) {
        list(j.at("decals"), 32);
        for (const auto &d : j.at("decals")) {
            keys(d, {"event", "evidence", "verified", "size", "lifetime", "opacity", "bias", "color"},
                 {"event", "evidence", "verified"});
            DecalRule r;
            r.event = text(d, "event");
            constexpr std::array events{"collectible", "health", "melee", "projectile", "damage",
                                        "death",       "switch", "gate",  "checkpoint", "respawn"};
            demand(std::find(events.begin(), events.end(), r.event) != events.end(),
                   "unsupported decal event");
            r.evidence = text(d, "evidence", 2048);
            r.verified = boolean(d, "verified");
            r.size = float(number(d, "size", .4, .01, 10));
            r.lifetime = float(number(d, "lifetime", 4, .01, 60));
            r.opacity = float(number(d, "opacity", .6, 0, 1));
            r.bias = float(number(d, "bias", .012, 0, .1));
            r.color = color(d, "color", r.color);
            s.decals.push_back(r);
        }
    }
    if (j.contains("skyAsset"))
        s.skyAsset = id(j, "skyAsset");
    s.exposure = float(number(j, "exposure", 1, .05, 10));
    s.fogDensity = float(number(j, "fogDensity", .02, 0, 1));
    s.fogStart = float(number(j, "fogStart", 5, 0, 200));
    s.lightIntensity = float(number(j, "lightIntensity", 3, 0, 100));
    s.fogColor = color(j, "fogColor", s.fogColor);
    s.lightColor = color(j, "lightColor", s.lightColor);
    s.ambient = color(j, "ambient", s.ambient);
    if (j.contains("audio")) {
        const auto &a = j.at("audio");
        keys(a, {"ambience", "thunder", "gain", "lowpass", "reverb", "thunderDelay", "policy"});
        if (a.contains("ambience"))
            s.audio.ambience = id(a, "ambience");
        if (a.contains("thunder"))
            s.audio.thunder = id(a, "thunder");
        s.audio.gain = float(number(a, "gain", 1, 0, 2));
        s.audio.lowpass = float(number(a, "lowpass", 1, .01, 1));
        s.audio.reverb = float(number(a, "reverb", 0, 0, .6));
        s.audio.thunderDelay = float(number(a, "thunderDelay", .2, 0, 10));
        auto policy = a.contains("policy") ? text(a, "policy") : "overlay";
        demand(policy == "original" || policy == "overlay",
               "environment audio supports original/overlay; replacement requires the existing explicit "
               "audio profile policy");
        s.audio.policy = policy == "original" ? audio::Mode::original : audio::Mode::overlay;
    }
    s.particleBudget = unsigned(integer(j, "particleBudget", 256, 4096));
    s.foliageBudget = unsigned(integer(j, "foliageBudget", 512, 4096));
    s.decalBudget = unsigned(integer(j, "decalBudget", 64, 256));
    s.lightning = boolean(j, "lightning");
    s.reducedFlashes = boolean(j, "reducedFlashes", true);
    s.lightningPeriod = number(j, "lightningPeriod", 8, 1, 3600);
    return s;
}
std::shared_ptr<Profile> parse(std::string_view document) {
    demand(document.size() <= 256 * 1024, "document exceeds 256 KiB");
    unsigned depth = 0;
    std::map<int, std::set<std::string>> objectKeys;
    auto j = Json::parse(document, [&](int level, Json::parse_event_t event, Json &value) {
        demand(level <= 32, "excessive nesting");
        if (event == Json::parse_event_t::object_start)
            objectKeys[level + 1].clear();
        if (event == Json::parse_event_t::key)
            demand(objectKeys[level].insert(value.get<std::string>()).second, "duplicate object key");
        if (event == Json::parse_event_t::object_end)
            objectKeys.erase(level + 1);
        ++depth;
        demand(depth <= 32768, "excessive document complexity");
        return true;
    });
    keys(j,
         {"type", "version", "id", "name", "binding", "enabled", "allowInferred", "frameDecoder",
          "worldEvidence", "safeState", "fields", "guard", "states", "rules", "assets"},
         {"type", "version", "id", "name", "binding", "enabled", "safeState", "states", "rules", "assets"});
    demand(text(j, "type") == "mrr-environment" && integer(j, "version", 0, 1) == 1,
           "unsupported profile type/version");
    auto p = std::make_shared<Profile>();
    p->id = id(j, "id");
    p->name = text(j, "name");
    p->enabled = boolean(j, "enabled");
    p->allowInferred = boolean(j, "allowInferred");
    p->safeState = id(j, "safeState");
    const auto &b = j.at("binding");
    keys(b, {"system", "backend", "revision", "sha256"}, {"system", "backend", "revision", "sha256"});
    p->binding = {text(b, "system", 64), text(b, "backend", 128), text(b, "revision", 128),
                  text(b, "sha256", 64)};
    demand(p->binding.sha256.size() == 64 &&
               std::all_of(p->binding.sha256.begin(), p->binding.sha256.end(),
                           [](unsigned char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }),
           "sha256 must be 64 lowercase hexadecimal characters");
    if (j.contains("frameDecoder"))
        p->frameDecoder = text(j, "frameDecoder", 128);
    if (j.contains("worldEvidence"))
        p->worldEvidence = text(j, "worldEvidence", 2048);
    if (j.contains("fields")) {
        list(j.at("fields"), 64);
        std::set<std::string> names;
        for (const auto &f : j.at("fields")) {
            keys(f, {"id", "region", "offset", "width", "verified", "evidence", "byteOrder"},
                 {"id", "region", "offset", "width", "verified", "evidence"});
            Field field;
            field.id = id(f, "id");
            demand(names.insert(field.id).second, "duplicate field id");
            auto &s = field.source;
            s.region = text(f, "region", 64);
            s.offset = integer(f, "offset", 0, 16 * 1024 * 1024);
            s.width = unsigned(integer(f, "width", 1, 4));
            demand(s.width == 1 || s.width == 2 || s.width == 4, "unsupported field width");
            s.verified = boolean(f, "verified");
            s.evidence = text(f, "evidence", 2048);
            demand(!s.verified || s.evidence.size() >= 12, "verified field requires specific evidence");
            auto order = f.contains("byteOrder") ? text(f, "byteOrder") : "little";
            demand(order == "little" || order == "big", "unsupported byte order");
            s.bigEndian = order == "big";
            p->fields.push_back(field);
        }
    }
    if (j.contains("guard")) {
        const auto &g = j.at("guard");
        keys(g, {"region", "offset", "bytes"}, {"region", "offset", "bytes"});
        p->guardRegion = text(g, "region", 64);
        p->guardOffset = integer(g, "offset", 0, 16 * 1024 * 1024);
        list(g.at("bytes"), 64);
        demand(!g.at("bytes").empty(), "empty guard");
        for (const auto &byte : g.at("bytes")) {
            Json n = {{"byte", byte}};
            p->guard.push_back(std::byte(integer(n, "byte", 0, 255)));
        }
    }
    const auto &states = j.at("states");
    demand(states.is_object() && !states.empty() && states.size() <= 64, "invalid state count");
    for (const auto &[name, s] : states.items()) {
        demand(identifier(name), "invalid state identifier");
        p->states.emplace(name, settings(s, name));
    }
    demand(p->states.contains(p->safeState), "safeState reference missing");
    list(j.at("rules"), 256);
    std::set<std::string> ruleIds;
    for (const auto &r : j.at("rules")) {
        keys(r,
             {"id", "state", "evidence", "tier", "priority", "conditions", "region", "confirmationFrames",
              "duration", "curve"},
             {"id", "state", "evidence", "tier"});
        Rule rule;
        rule.id = id(r, "id");
        demand(ruleIds.insert(rule.id).second, "duplicate rule id");
        rule.state = id(r, "state");
        demand(p->states.contains(rule.state), "unknown rule state");
        rule.evidence = text(r, "evidence", 2048);
        auto tier = text(r, "tier");
        constexpr std::array tiers{"verified-game", "user", "pack", "inferred", "safe"};
        auto it = std::find(tiers.begin(), tiers.end(), tier);
        demand(it != tiers.end(), "invalid rule tier");
        rule.tier = Tier(it - tiers.begin());
        rule.priority = int(number(r, "priority", 0, -10000, 10000));
        demand(!r.contains("priority") ||
                   std::floor(r.at("priority").get<double>()) == r.at("priority").get<double>(),
               "priority must be integer");
        rule.confirmationFrames = unsigned(integer(r, "confirmationFrames", 1, 600));
        demand(rule.confirmationFrames > 0, "confirmationFrames must be positive");
        rule.duration = number(r, "duration", 1, 0, 60);
        auto curve = r.contains("curve") ? text(r, "curve") : "smooth";
        demand(curve == "immediate" || curve == "linear" || curve == "smooth", "unknown transition curve");
        rule.curve = curve == "immediate" ? Curve::immediate
                     : curve == "linear"  ? Curve::linear
                                          : Curve::smooth;
        if (r.contains("conditions")) {
            list(r.at("conditions"), 32);
            for (const auto &c : r.at("conditions")) {
                keys(c, {"field", "minimum", "maximum", "confidence"}, {"field", "minimum", "maximum"});
                Condition condition;
                condition.field = id(c, "field");
                demand(std::any_of(p->fields.begin(), p->fields.end(),
                                   [&](const Field &f) { return f.id == condition.field; }),
                       "rule references unknown field");
                condition.minimum = std::uint32_t(integer(c, "minimum", 0, 0xffffffffU));
                condition.maximum = std::uint32_t(integer(c, "maximum", 0xffffffffU, 0xffffffffU));
                demand(condition.minimum <= condition.maximum, "invalid condition interval");
                if (c.contains("confidence"))
                    condition.minimumConfidence = confidence(text(c, "confidence"));
                rule.conditions.push_back(condition);
            }
        }
        if (r.contains("region"))
            rule.region = region(r.at("region"));
        demand(rule.tier != Tier::verifiedGame || (!rule.conditions.empty() && !rule.region),
               "verified game rule needs actual verified fields, not authored bounds");
        for (const auto &c : rule.conditions)
            if (rule.tier == Tier::verifiedGame) {
                const auto f = std::find_if(p->fields.begin(), p->fields.end(),
                                            [&](const Field &value) { return value.id == c.field; });
                demand(f->source.verified && c.minimumConfidence == Confidence::verified,
                       "verified rule uses unverified field");
            }
        p->rules.push_back(rule);
    }
    const auto &assets = j.at("assets");
    demand(assets.is_object() && assets.size() <= 128, "invalid assets");
    for (const auto &[name, a] : assets.items()) {
        demand(identifier(name), "invalid asset id");
        keys(a, {"path", "faces", "author", "license"}, {"author", "license"});
        Asset asset;
        asset.author = text(a, "author");
        asset.license = text(a, "license", 2048);
        demand(a.contains("path") != a.contains("faces"), "asset needs one path or six faces");
        if (a.contains("path"))
            asset.path = relativePath(text(a, "path", 1024));
        else {
            list(a.at("faces"), 6);
            demand(a.at("faces").size() == 6, "cubemap needs six ordered faces");
            for (const auto &f : a.at("faces")) {
                demand(f.is_string(), "invalid face path");
                asset.faces.push_back(relativePath(f.get<std::string>()));
            }
        }
        p->assets.emplace(name, asset);
    }
    for (const auto &[name, s] : p->states) {
        static_cast<void>(name);
        for (const auto &asset : {s.skyAsset, s.audio.ambience, s.audio.thunder})
            demand(asset.empty() || p->assets.contains(asset), "unknown state asset");
        demand(s.atmosphere.skyMode == 0 || !s.skyAsset.empty(), "panorama/cubemap sky needs an asset");
        if (!s.waters.empty() || !s.foliage.empty() || !s.decals.empty() || !s.materials.empty())
            demand(s.space == Space::world, "world features require declared world coordinates");
    }
    p->sourceJson = j.dump(2);
    demand(p->sourceJson.size() < 256 * 1024, "normalized document exceeds editor budget");
    return p;
}
} // namespace
std::string validateProfileDocument(std::string_view document) {
    try {
        parse(document);
        return {};
    } catch (const std::exception &e) {
        return e.what();
    }
}
std::shared_ptr<const Profile> loadProfile(const std::filesystem::path &root,
                                           const std::filesystem::path &file,
                                           const std::optional<audio::Binding> &expected) {
    auto path = confined(root, file);
    demand(std::filesystem::is_regular_file(path) && std::filesystem::file_size(path) <= 256 * 1024,
           "missing/excessive profile file");
    std::ifstream input(path, std::ios::binary);
    demand(bool(input), "cannot open profile");
    std::string bytes(std::istreambuf_iterator<char>{input}, {});
    auto p = parse(bytes);
    demand(!expected || *expected == p->binding, "binding does not match current source");
    p->root = std::filesystem::weakly_canonical(root);
    p->file = path;
    for (auto &[name, a] : p->assets) {
        static_cast<void>(name);
        auto prepare = [&](std::filesystem::path &asset) {
            asset = confined(root, p->root / asset);
            demand(std::filesystem::is_regular_file(asset) &&
                       std::filesystem::file_size(asset) <= 64 * 1024 * 1024,
                   "missing/excessive asset");
        };
        if (!a.path.empty())
            prepare(a.path);
        for (auto &face : a.faces)
            prepare(face);
    }
    return p;
}
std::filesystem::path saveProfileCopy(const std::filesystem::path &root, std::string_view document,
                                      std::string_view name) {
    demand(identifier(name), "invalid copy id");
    auto parsed = parse(document);
    auto j = Json::parse(parsed->sourceJson);
    j["id"] = name;
    auto directory = confined(root, root / "generated" / "environment");
    std::filesystem::create_directories(directory);
    auto path = confined(root, directory / (std::string(name) + ".json"));
    demand(!std::filesystem::exists(path), "copy exists; choose a new private id");
    auto staging = confined(
        root, directory / (".pending-" + std::string(name) + "-" +
                           std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())));
    demand(std::filesystem::create_directory(staging), "cannot reserve private staging directory");
    auto staged = staging / "profile.json";
    try {
        std::ofstream output(staged, std::ios::binary);
        output << j.dump(2) << '\n';
        output.flush();
        demand(bool(output), "cannot write profile");
        output.close();
        demand(bool(output), "cannot close profile");
        (void)environment::loadProfile(root, staged, parsed->binding);
        files::publishNewFile(staged, path);
        std::filesystem::remove(staging);
    } catch (...) {
        std::error_code error;
        std::filesystem::remove(staged, error);
        std::filesystem::remove(staging, error);
        throw;
    }
    return path;
}
} // namespace mrr::environment
