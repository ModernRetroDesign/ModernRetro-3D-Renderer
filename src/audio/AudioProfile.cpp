// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <ModernRetro3dRenderer/AudioProfile.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <regex>
#include <stdexcept>

namespace mrr::audio {
namespace {
using Json = nlohmann::json;
void demand(bool ok, std::string_view message) {
    if (!ok)
        throw std::runtime_error(std::string("Audio profile: ") + std::string(message));
}
void keys(const Json &j, std::initializer_list<std::string_view> allowed,
          std::initializer_list<std::string_view> required = {}) {
    demand(j.is_object(), "expected object");
    for (auto key : required)
        demand(j.contains(key), "missing required field " + std::string(key));
    for (const auto &[key, v] : j.items()) {
        static_cast<void>(v);
        demand(std::find(allowed.begin(), allowed.end(), key) != allowed.end(), "unknown field " + key);
    }
}
std::string text(const Json &j, std::string_view key, std::size_t maximum = 512) {
    demand(j.contains(key) && j.at(key).is_string(), "expected string " + std::string(key));
    auto value = j.at(key).get<std::string>();
    demand(!value.empty() && value.size() <= maximum && value.find('\0') == std::string::npos,
           "invalid string " + std::string(key));
    return value;
}
bool identifier(std::string_view id) {
    return !id.empty() && id.size() <= 64 && std::isalnum(static_cast<unsigned char>(id.front())) &&
           std::all_of(id.begin(), id.end(),
                       [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-' || c == '.'; }) &&
           id != "." && id != "..";
}
double number(const Json &j, std::string_view key, double fallback, double low, double high) {
    if (!j.contains(key))
        return fallback;
    demand(j.at(key).is_number(), "expected numeric field " + std::string(key));
    const auto n = j.at(key).get<double>();
    demand(std::isfinite(n) && n >= low && n <= high, "number out of range " + std::string(key));
    return n;
}
std::uint64_t integer(const Json &j, std::string_view key, std::uint64_t fallback, std::uint64_t maximum) {
    if (!j.contains(key))
        return fallback;
    demand(j.at(key).is_number_unsigned() ||
               (j.at(key).is_number_integer() && j.at(key).get<std::int64_t>() >= 0),
           "expected nonnegative integer " + std::string(key));
    const auto n = j.at(key).get<std::uint64_t>();
    demand(n <= maximum, "integer exceeds bound " + std::string(key));
    return n;
}
bool boolean(const Json &j, std::string_view key, bool fallback = false) {
    if (!j.contains(key))
        return fallback;
    demand(j.at(key).is_boolean(), "expected boolean " + std::string(key));
    return j.at(key).get<bool>();
}
Vec3 vec(const Json &j) {
    demand(j.is_array() && j.size() == 3, "position must have three components");
    Vec3 v;
    float *parts[] = {&v.x, &v.y, &v.z};
    for (unsigned i = 0; i < 3; ++i) {
        demand(j[i].is_number(), "invalid position");
        const auto n = j[i].get<double>();
        demand(std::isfinite(n) && std::abs(n) <= 1e6, "invalid position");
        *parts[i] = float(n);
    }
    return v;
}
Spatial spatial(const Json &j, bool requirePosition = false) {
    keys(j, {"enabled", "position", "minimumDistance", "maximumDistance", "rolloff", "space"}, {"enabled"});
    Spatial s;
    s.enabled = boolean(j, "enabled");
    if (requirePosition)
        demand(j.contains("position"), "authored ambience position required");
    if (j.contains("position"))
        s.position = vec(j.at("position"));
    s.minimumDistance = float(number(j, "minimumDistance", 1, .01, 1e6));
    s.maximumDistance = float(number(j, "maximumDistance", 50, .01, 1e6));
    demand(s.maximumDistance > s.minimumDistance, "invalid spatial distance range");
    s.rolloff = float(number(j, "rolloff", 1, 0, 4));
    if (j.contains("space")) {
        const auto space = text(j, "space");
        demand(space == "world" || space == "screen" || space == "camera", "invalid spatial coordinate mode");
        s.space = space == "screen" ? Space::screen : space == "camera" ? Space::camera : Space::world;
    }
    return s;
}
Listener fixedListener(const Json &j) {
    keys(j, {"position", "forward", "up"}, {"position", "forward", "up"});
    Listener listener{vec(j.at("position")), vec(j.at("forward")), vec(j.at("up"))};
    const auto axis = cross(listener.forward, listener.up);
    demand(dot(axis, axis) > 1e-10F, "listener facing/up must be nonzero and independent");
    return listener;
}
ObservationSource source(const Json &j) {
    keys(j, {"region", "offset", "width", "verified", "evidence", "byteOrder"},
         {"region", "offset", "width", "verified", "evidence"});
    ObservationSource s;
    s.region = text(j, "region", 64);
    s.offset = integer(j, "offset", 0, 16 * 1024 * 1024);
    s.width = unsigned(integer(j, "width", 1, 4));
    demand(s.width == 1 || s.width == 2 || s.width == 4, "observation width must be 1, 2 or 4");
    s.verified = boolean(j, "verified");
    if (j.contains("byteOrder")) {
        const auto order = text(j, "byteOrder");
        demand(order == "little" || order == "big", "invalid observation byte order");
        s.bigEndian = order == "big";
    }
    s.evidence = text(j, "evidence", 2048);
    demand(!s.verified || s.evidence.size() >= 12, "verified observation requires specific evidence");
    return s;
}
Mode policy(const Json &j) {
    const auto name = text(j, "mode");
    if (name == "original")
        return Mode::original;
    if (name == "full-replacement")
        return Mode::fullReplacement;
    if (name == "selective-music")
        return Mode::selective;
    if (name == "overlay")
        return Mode::overlay;
    throw std::runtime_error("Audio profile: unknown suppression policy");
}
std::filesystem::path confined(const std::filesystem::path &root, const std::filesystem::path &path) {
    const auto base = std::filesystem::weakly_canonical(root),
               resolved = std::filesystem::weakly_canonical(path);
    const auto relative = resolved.lexically_relative(base);
    demand(!relative.empty() && !relative.is_absolute() && *relative.begin() != "..",
           "path escapes profile root");
    return resolved;
}
Json parse(std::string_view document) {
    demand(document.size() <= 256 * 1024, "document exceeds 256 KiB");
    auto j = Json::parse(document);
    keys(j,
         {"type",
          "version",
          "id",
          "name",
          "binding",
          "mode",
          "assets",
          "musicSource",
          "music",
          "effects",
          "gains",
          "environment",
          "ambience",
          "listener",
          "guard",
          "ambienceSpatial",
          "frameDecoder",
          "frameEvents",
          "authoredListener",
          "listenerEvidence"},
         {"type", "version", "id", "name", "binding", "mode", "assets", "music", "effects"});
    if (j.contains("guard")) {
        const auto &g = j.at("guard");
        keys(g, {"region", "offset", "bytes"}, {"region", "offset", "bytes"});
        text(g, "region", 64);
        integer(g, "offset", 0, 16 * 1024 * 1024);
        demand(g.at("bytes").is_array() && !g.at("bytes").empty() && g.at("bytes").size() <= 64,
               "guard size must be 1–64 bytes");
        for (const auto &v : g.at("bytes"))
            demand(v.is_number_integer() && v.get<int>() >= 0 && v.get<int>() <= 255, "invalid guard byte");
    }
    demand(text(j, "type") == "audio" && integer(j, "version", 0, 1) == 1, "unsupported schema type/version");
    demand(identifier(text(j, "id", 64)), "invalid profile id");
    text(j, "name");
    policy(j);
    const auto &binding = j.at("binding");
    keys(binding, {"system", "backend", "revision", "sha256"}, {"system", "backend", "revision", "sha256"});
    text(binding, "system", 64);
    text(binding, "backend", 64);
    demand(identifier(text(binding, "system", 64)) && identifier(text(binding, "backend", 64)),
           "invalid binding identifier");
    const auto revision = text(binding, "revision", 40), hash = text(binding, "sha256", 64);
    auto hex = [](const auto &s) {
        return std::all_of(s.begin(), s.end(),
                           [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
    };
    demand(revision.size() == 40 && hex(revision) && hash.size() == 64 && hex(hash),
           "binding requires exact source revision and content SHA-256");
    const auto &assets = j.at("assets");
    demand(assets.is_object() && assets.size() <= 64, "asset registry limit");
    for (const auto &[id, a] : assets.items()) {
        demand(identifier(id), "invalid asset id");
        keys(a, {"path", "license", "author", "stream"}, {"path", "license", "author", "stream"});
        const auto path = std::filesystem::u8path(text(a, "path"));
        demand(!path.is_absolute() && !path.has_root_name(), "asset path must be relative");
        for (const auto &part : path)
            demand(part != "..", "asset traversal is forbidden");
        text(a, "license", 256);
        text(a, "author", 256);
        boolean(a, "stream");
    }
    if (j.contains("musicSource"))
        source(j.at("musicSource"));
    const auto &tracks = j.at("music");
    demand(tracks.is_object() && tracks.size() <= 128, "music mapping limit");
    for (const auto &[id, t] : tracks.items()) {
        demand(!id.empty() && id.size() <= 10 && id.find_first_not_of("0123456789") == std::string::npos &&
                   std::stoull(id) <= 0xffffffffULL && std::to_string(std::stoull(id)) == id,
               "invalid music ID");
        keys(t, {"asset", "loop", "fade", "curve", "gain", "stop", "intro", "outro", "ambience", "spatial"});
        if (t.contains("spatial"))
            static_cast<void>(spatial(t.at("spatial")));
        if (t.contains("ambience")) {
            const auto name = text(t, "ambience");
            demand(assets.contains(name) && !boolean(assets.at(name), "stream"),
                   "ambience mapping requires resident asset");
        }
        if (!boolean(t, "stop")) {
            demand(assets.contains(text(t, "asset")), "unresolved music asset");
            demand(boolean(assets.at(text(t, "asset")), "stream"), "music requires streaming asset");
        }
        number(t, "fade", .1, 0, 30);
        number(t, "gain", 1, 0, 2);
        if (t.contains("curve"))
            demand(text(t, "curve") == "linear" || text(t, "curve") == "equal-power", "invalid fade curve");
        if (t.contains("loop")) {
            const auto &l = t.at("loop");
            keys(l, {"begin", "end", "repeats", "unit"}, {"begin", "end", "repeats", "unit"});
            const auto begin = number(l, "begin", 0, 0, 1e12), end = number(l, "end", 0, 0, 1e12);
            demand(end > begin, "loop end must exceed start");
            demand(l.at("repeats").is_number_integer(), "loop repeats must be integer");
            const auto repeats = l.at("repeats").get<int>();
            demand(repeats >= -1 && repeats <= 1000000, "loop repeat limit");
            const auto unit = text(l, "unit");
            demand(unit == "samples" || unit == "seconds" || unit == "milliseconds", "unknown loop unit");
        }
    }
    const auto &effects = j.at("effects");
    demand(effects.is_array() && effects.size() <= 64, "effect mapping limit");
    std::vector<std::string> ids;
    for (const auto &e : effects) {
        keys(e,
             {"id", "asset", "source", "gain", "pitch", "priority", "maxInstances", "cooldownFrames",
              "spatial", "bus", "loop", "variants", "positionSource"},
             {"id", "asset", "source"});
        const auto id = text(e, "id", 64);
        demand(identifier(id) && std::ranges::find(ids, id) == ids.end(), "invalid or duplicate effect id");
        ids.push_back(id);
        const auto a = text(e, "asset");
        demand(assets.contains(a) && !boolean(assets.at(a), "stream"), "SFX requires resident asset");
        source(e.at("source"));
        number(e, "gain", 1, 0, 2);
        number(e, "pitch", 1, .25, 4);
        number(e, "priority", 0, -1000, 1000);
        demand(!e.contains("priority") || e.at("priority").is_number_integer(),
               "effect priority must be an integer");
        demand(integer(e, "maxInstances", 8, 32) > 0, "invalid instance limit");
        integer(e, "cooldownFrames", 0, 36000);
        if (e.contains("bus")) {
            const auto bus = text(e, "bus");
            demand(bus == "effects" || bus == "ui" || bus == "ambience", "invalid SFX bus");
        }
        if (e.contains("spatial"))
            static_cast<void>(spatial(e.at("spatial")));
    }
    for (const auto &[id, t] : tracks.items()) {
        static_cast<void>(id);
        for (auto key : {"intro", "outro"})
            if (t.contains(key)) {
                const auto name = text(t, key);
                demand(assets.contains(name) && boolean(assets.at(name), "stream"),
                       "intro/outro requires streaming asset");
            }
    }
    for (const auto &e : effects) {
        boolean(e, "loop");
        if (e.contains("variants")) {
            demand(e.at("variants").is_array() && !e.at("variants").empty() && e.at("variants").size() <= 8,
                   "variant limit");
            for (const auto &v : e.at("variants")) {
                demand(v.is_string(), "variant must reference an asset");
                const auto name = v.get<std::string>();
                demand(assets.contains(name) && !boolean(assets.at(name), "stream"),
                       "variant must reference resident asset");
            }
        }
        if (e.contains("positionSource")) {
            const auto &position = e.at("positionSource");
            keys(position, {"x", "y", "z", "scale", "origin", "subtractX", "subtractY", "subtractZ"});
            demand(position.contains("x") || position.contains("y") || position.contains("z"),
                   "position source needs a verified axis");
            for (auto axis : {"x", "y", "z", "subtractX", "subtractY", "subtractZ"})
                if (position.contains(axis))
                    source(position.at(axis));
            if (position.contains("scale"))
                vec(position.at("scale"));
            if (position.contains("origin"))
                vec(position.at("origin"));
        }
    }
    if (j.contains("gains")) {
        const auto &g = j.at("gains");
        keys(g, {"original", "music", "effects", "ambience", "ui", "master"});
        for (const auto &[id, v] : g.items()) {
            static_cast<void>(v);
            number(g, id, 1, 0, 2);
        }
    }
    if (j.contains("environment")) {
        const auto &e = j.at("environment");
        keys(e, {"lowpass", "reverb"});
        number(e, "lowpass", 1, .01, 1);
        number(e, "reverb", 0, 0, .6);
    }
    if (j.contains("listener")) {
        const auto l = text(j, "listener");
        demand(l == "camera" || l == "authored" || l == "player", "unknown listener policy");
        if (l == "player") {
            text(j, "frameDecoder", 64);
            demand(text(j, "listenerEvidence", 2048).size() >= 12,
                   "player listener requires verified decoder evidence");
        }
    }
    if (j.contains("authoredListener"))
        static_cast<void>(fixedListener(j.at("authoredListener")));
    if (j.contains("frameDecoder"))
        text(j, "frameDecoder", 64);
    if (j.contains("listenerEvidence"))
        text(j, "listenerEvidence", 2048);
    if (j.contains("ambienceSpatial"))
        static_cast<void>(spatial(j.at("ambienceSpatial"), true));
    if (j.contains("frameEvents")) {
        text(j, "frameDecoder", 64);
        demand(j.at("frameEvents").is_array() && j.at("frameEvents").size() <= 32,
               "frame-event mapping limit");
        for (const auto &e : j.at("frameEvents")) {
            keys(e,
                 {"type", "asset", "verified", "evidence", "useEventPosition", "gain", "pitch",
                  "maxInstances"},
                 {"type", "asset", "verified", "evidence", "useEventPosition"});
            const auto type = text(e, "type");
            demand(type == "melee" || type == "projectileFired" || type == "damage" ||
                       type == "collectiblePickedUp" || type == "healthPickedUp" || type == "death" ||
                       type == "gateOpened" || type == "checkpointReached",
                   "unsupported frame-event type");
            const auto asset = text(e, "asset");
            demand(assets.contains(asset) && !boolean(assets.at(asset), "stream"),
                   "frame event needs resident asset");
            const auto verified = boolean(e, "verified");
            demand(!verified || text(e, "evidence", 2048).size() >= 12,
                   "verified event requires specific evidence");
            text(e, "evidence", 2048);
            boolean(e, "useEventPosition");
            number(e, "gain", 1, 0, 2);
            number(e, "pitch", 1, .25, 4);
            demand(integer(e, "maxInstances", 8, 32) > 0, "frame-event instance bound");
        }
    }
    if (j.contains("ambience")) {
        const auto a = text(j, "ambience");
        demand(assets.contains(a) && !boolean(assets.at(a), "stream"),
               "ambience requires bounded resident asset");
    }
    return j;
}
} // namespace
std::string validateProfileDocument(std::string_view document) { return parse(document).dump(2) + "\n"; }
std::shared_ptr<const Profile> loadProfile(const std::filesystem::path &root,
                                           const std::filesystem::path &file,
                                           const std::optional<Binding> &expected) {
    const auto path = confined(root, file);
    demand(std::filesystem::file_size(path) <= 256 * 1024, "document size");
    std::ifstream input(path, std::ios::binary);
    std::string document((std::istreambuf_iterator<char>(input)), {});
    auto j = parse(document);
    auto p = std::make_shared<Profile>();
    p->file = path;
    p->root = std::filesystem::weakly_canonical(root);
    p->sourceJson = j.dump(2) + "\n";
    p->id = text(j, "id");
    p->name = text(j, "name");
    const auto &b = j.at("binding");
    p->binding = {text(b, "system"), text(b, "backend"), text(b, "revision"), text(b, "sha256")};
    demand(!expected || *expected == p->binding,
           "profile binding differs from current system/backend/revision/content");
    p->mode = policy(j);
    std::size_t resident{};
    std::uint64_t encoded{};
    for (const auto &[id, a] : j.at("assets").items()) {
        Asset asset;
        asset.path = confined(root, p->root / std::filesystem::u8path(text(a, "path")));
        asset.license = text(a, "license");
        asset.author = text(a, "author");
        asset.streaming = boolean(a, "stream");
        asset.encodedBytes = std::filesystem::file_size(asset.path);
        asset.modified = std::filesystem::last_write_time(asset.path);
        encoded += asset.encodedBytes;
        demand(encoded <= 512ULL * 1024 * 1024, "encoded asset registry exceeds 512 MiB");
        Decoder decoder(asset.path);
        asset.metadata = decoder.metadata();
        if (!asset.streaming) {
            asset.clip = decodeClip(asset.path);
            resident += asset.clip->stereo.size() * sizeof(float);
            demand(resident <= 16 * 1024 * 1024, "SFX registry exceeds 16 MiB");
        }
        demand(asset.encodedBytes == std::filesystem::file_size(asset.path) &&
                   asset.modified == std::filesystem::last_write_time(asset.path) &&
                   std::filesystem::weakly_canonical(asset.path) == asset.path,
               "asset changed during preparation");
        asset.identityBound = true;
        p->assets.emplace(id, std::move(asset));
    }
    if (j.contains("guard")) {
        const auto &g = j.at("guard");
        p->guardRegion = text(g, "region");
        p->guardOffset = integer(g, "offset", 0, 16 * 1024 * 1024);
        for (const auto &v : g.at("bytes"))
            p->guardBytes.push_back(std::byte(v.get<unsigned>()));
    }
    if (j.contains("musicSource"))
        p->musicSource = source(j.at("musicSource"));
    for (const auto &[id, t] : j.at("music").items()) {
        MusicMapping track;
        track.stop = boolean(t, "stop");
        if (!track.stop)
            track.asset = text(t, "asset");
        track.fade = number(t, "fade", .1, 0, 30);
        track.gain = float(number(t, "gain", 1, 0, 2));
        track.curve =
            t.value("curve", std::string("equal-power")) == "linear" ? Curve::linear : Curve::equalPower;
        if (t.contains("loop")) {
            demand(!track.stop, "stop cannot loop");
            const auto &l = t.at("loop");
            const auto &info = p->assets.at(track.asset).metadata;
            const auto unit = text(l, "unit");
            const double factor =
                unit == "samples" ? 1.0 : double(info.rate) / (unit == "milliseconds" ? 1000.0 : 1.0);
            track.loop = {std::uint64_t(std::llround(l.at("begin").get<double>() * factor)),
                          std::uint64_t(std::llround(l.at("end").get<double>() * factor)),
                          l.at("repeats").get<int>()};
            demand(track.loop.begin < track.loop.end && track.loop.end <= info.frames,
                   "loop exceeds decoded source frames");
        }
        p->music.emplace(std::uint32_t(std::stoul(id)), std::move(track));
    }
    for (const auto &e : j.at("effects")) {
        EffectMapping m;
        m.id = text(e, "id");
        m.asset = text(e, "asset");
        m.source = source(e.at("source"));
        m.cooldownFrames = unsigned(integer(e, "cooldownFrames", 0, 36000));
        m.voice.gain = float(number(e, "gain", 1, 0, 2));
        m.voice.pitch = float(number(e, "pitch", 1, .25, 4));
        m.voice.priority = int(number(e, "priority", 0, -1000, 1000));
        m.voice.maxInstances = unsigned(integer(e, "maxInstances", 8, 32));
        const auto bus = e.value("bus", std::string("effects"));
        m.voice.bus = bus == "ui" ? Bus::ui : bus == "ambience" ? Bus::ambience : Bus::effects;
        if (e.contains("spatial"))
            m.voice.spatial = spatial(e.at("spatial"));
        p->effects.push_back(std::move(m));
    }
    for (const auto &[id, t] : j.at("music").items()) {
        auto &mapping = p->music.at(std::uint32_t(std::stoul(id)));
        mapping.intro = t.value("intro", std::string{});
        mapping.outro = t.value("outro", std::string{});
        mapping.ambience = t.value("ambience", std::string{});
        if (t.contains("spatial"))
            mapping.spatial = spatial(t.at("spatial"));
        if (!mapping.intro.empty()) {
            demand(!mapping.stop, "stop mapping cannot have intro");
            const auto &intro = p->assets.at(mapping.intro).metadata;
            const auto &loop = p->assets.at(mapping.asset).metadata;
            demand(intro.rate == loop.rate && intro.channels == loop.channels,
                   "separate intro/loop rate or channel mismatch");
        }
    }
    for (std::size_t i = 0; i < p->effects.size(); ++i) {
        auto &mapping = p->effects[i];
        const auto &e = j.at("effects")[i];
        mapping.voice.loop = boolean(e, "loop");
        if (e.contains("variants"))
            for (const auto &value : e.at("variants"))
                mapping.variants.push_back(value.get<std::string>());
        if (e.contains("positionSource")) {
            const auto &position = e.at("positionSource");
            PositionSource sourcePosition;
            if (position.contains("x"))
                sourcePosition.x = source(position.at("x"));
            if (position.contains("y"))
                sourcePosition.y = source(position.at("y"));
            if (position.contains("z"))
                sourcePosition.z = source(position.at("z"));
            if (position.contains("subtractX"))
                sourcePosition.subtractX = source(position.at("subtractX"));
            if (position.contains("subtractY"))
                sourcePosition.subtractY = source(position.at("subtractY"));
            if (position.contains("subtractZ"))
                sourcePosition.subtractZ = source(position.at("subtractZ"));
            if (position.contains("scale"))
                sourcePosition.scale = vec(position.at("scale"));
            if (position.contains("origin"))
                sourcePosition.origin = vec(position.at("origin"));
            mapping.positionSource = std::move(sourcePosition);
        }
    }
    constexpr std::array names{"original", "music", "effects", "ambience", "ui", "master"};
    if (j.contains("gains"))
        for (unsigned i = 0; i < names.size(); ++i)
            p->gains[i] = float(number(j.at("gains"), names[i], 1, 0, 2));
    if (j.contains("environment")) {
        p->lowpass = float(number(j.at("environment"), "lowpass", 1, .01, 1));
        p->reverb = float(number(j.at("environment"), "reverb", 0, 0, .6));
    }
    p->ambience = j.value("ambience", std::string{});
    p->cameraListener = j.value("listener", std::string("authored")) == "camera";
    p->playerListener = j.value("listener", std::string("authored")) == "player";
    p->listenerEvidence = j.value("listenerEvidence", std::string{});
    p->frameDecoder = j.value("frameDecoder", std::string{});
    if (j.contains("authoredListener"))
        p->authoredListener = fixedListener(j.at("authoredListener"));
    if (j.contains("ambienceSpatial"))
        p->ambienceSpatial = spatial(j.at("ambienceSpatial"), true);
    if (j.contains("frameEvents")) {
        p->frameDecoder = text(j, "frameDecoder");
        for (const auto &e : j.at("frameEvents")) {
            FrameEventMapping m;
            m.type = text(e, "type");
            m.asset = text(e, "asset");
            m.evidence = text(e, "evidence");
            m.verified = boolean(e, "verified");
            m.useEventPosition = boolean(e, "useEventPosition");
            m.voice.gain = float(number(e, "gain", 1, 0, 2));
            m.voice.pitch = float(number(e, "pitch", 1, .25, 4));
            m.voice.maxInstances = unsigned(integer(e, "maxInstances", 8, 32));
            m.voice.spatial.enabled = m.useEventPosition;
            p->frameEvents.push_back(std::move(m));
        }
    }
    return p;
}
std::filesystem::path saveProfileCopy(const std::filesystem::path &root, std::string_view document,
                                      std::string_view id) {
    demand(identifier(id), "invalid copy id");
    auto j = parse(document);
    j["id"] = id;
    const auto directory = confined(root, root / "generated" / "audio");
    std::filesystem::create_directories(directory);
    const auto path = confined(root, directory / (std::string(id) + ".json"));
    demand(!std::filesystem::exists(path), "copy exists; choose a new private id");
    const auto staging = confined(
        root, directory / (".pending-" + std::string(id) + "-" +
                           std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())));
    demand(std::filesystem::create_directory(staging), "cannot reserve private staging directory");
    const auto staged = staging / "profile.json";
    try {
        std::ofstream output(staged, std::ios::binary);
        output << j.dump(2) << '\n';
        output.flush();
        demand(bool(output), "cannot write profile");
        output.close();
        demand(bool(output), "cannot close staged profile");
        // Atomic no-replace commit, including concurrent writers and dangling
        // destination links. Unsupported filesystems reject safely.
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
} // namespace mrr::audio
