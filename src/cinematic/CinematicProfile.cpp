// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/FilePublication.hpp>
#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include <ModernRetro3dRenderer/Cinematic.hpp>
#include <ModernRetro3dRenderer/Media.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <regex>

namespace mrr::cinematic {
namespace {
using Json = nlohmann::json;
void demand(bool ok, std::string_view why) {
    if (!ok)
        throw std::runtime_error("Cinematic profile: " + std::string(why));
}
void keys(const Json &j, std::initializer_list<std::string_view> allowed,
          std::initializer_list<std::string_view> required = {}) {
    demand(j.is_object(), "expected object");
    for (auto k : required)
        demand(j.contains(k), "missing required key " + std::string(k));
    for (auto it = j.begin(); it != j.end(); ++it)
        demand(std::find(allowed.begin(), allowed.end(), it.key()) != allowed.end(),
               "unknown key " + it.key());
}
std::string text(const Json &j, std::string_view key, std::size_t maximum = 128) {
    const auto &v = j.at(key);
    demand(v.is_string(), "expected text");
    auto s = v.get<std::string>();
    demand(!s.empty() && s.size() <= maximum && s.find('\0') == std::string::npos, "empty/oversized text");
    return s;
}
std::string id(const Json &j, std::string_view key) {
    auto s = text(j, key, 96);
    demand(std::regex_match(s, std::regex("[A-Za-z0-9][A-Za-z0-9_.-]*")), "invalid identifier");
    return s;
}
double number(const Json &j, std::string_view key, double low, double high) {
    const auto &v = j.at(key);
    demand(v.is_number(), "expected finite number");
    const double n = v.get<double>();
    demand(std::isfinite(n) && n >= low && n <= high, "numeric value outside bounds");
    return n;
}
std::uint32_t integer(const Json &j, std::string_view key, std::uint32_t high = 0xffffffffU) {
    const auto &v = j.at(key);
    demand(v.is_number_integer() && (v.is_number_unsigned() || v.get<std::int64_t>() >= 0),
           "expected unsigned integer");
    const auto n = v.get<std::uint64_t>();
    demand(n <= high, "integer outside bounds");
    return std::uint32_t(n);
}
bool boolean(const Json &j, std::string_view key) {
    demand(j.at(key).is_boolean(), "expected boolean");
    return j.at(key).get<bool>();
}
Vec3 vec(const Json &j) {
    demand(j.is_array() && j.size() == 3, "expected three-vector");
    Vec3 out;
    float *fields[]{&out.x, &out.y, &out.z};
    for (unsigned i = 0; i < 3; ++i) {
        demand(j[i].is_number(), "invalid vector component");
        const auto v = j[i].get<double>();
        demand(std::isfinite(v) && std::abs(v) <= 100000, "vector exceeds bounds");
        *fields[i] = float(v);
    }
    return out;
}
std::filesystem::path relative(std::string value) {
    demand(value.size() <= 256 && value.find_first_of("\\:;") == std::string::npos,
           "unsafe relative asset path");
    auto path = std::filesystem::path(std::u8string(value.begin(), value.end()));
    demand(!path.is_absolute() && path.generic_u8string() == std::u8string(value.begin(), value.end()),
           "asset path must be normalized and relative");
    for (const auto &part : path)
        demand(part != ".." && part != "." && !part.empty(), "asset path traversal");
    return path;
}
std::filesystem::path confined(const std::filesystem::path &root, const std::filesystem::path &path) {
    auto current = root;
    for (const auto &part : path) {
        current /= part;
        demand(!std::filesystem::is_symlink(std::filesystem::symlink_status(current)),
               "symlink asset rejected");
    }
    const auto resolved = std::filesystem::canonical(current);
    const auto local = resolved.lexically_relative(root);
    demand(!local.empty() && !local.is_absolute() && *local.begin() != "..", "asset escapes root");
    return resolved;
}
audio::ObservationSource field(const Json &j) {
    keys(j, {"region", "offset", "width", "verified", "evidence", "byteOrder"},
         {"region", "offset", "width", "verified", "evidence"});
    audio::ObservationSource out;
    out.region = text(j, "region", 64);
    out.offset = integer(j, "offset", 16 * 1024 * 1024);
    out.width = integer(j, "width", 4);
    demand(out.width == 1 || out.width == 2 || out.width == 4, "field width must be 1, 2 or 4");
    out.verified = boolean(j, "verified");
    out.evidence = text(j, "evidence", 2048);
    demand(!out.verified || out.evidence.size() >= 12, "verified field requires specific evidence");
    if (j.contains("byteOrder")) {
        const auto order = text(j, "byteOrder");
        demand(order == "little" || order == "big", "invalid byte order");
        out.bigEndian = order == "big";
    }
    return out;
}
CameraKey camera(const Json &j) {
    keys(j, {"seconds", "eye", "target", "up", "fov", "near", "far", "exposure", "ease"},
         {"seconds", "eye", "target"});
    CameraKey out;
    out.seconds = number(j, "seconds", 0, 7200);
    out.camera.eye = vec(j.at("eye"));
    out.camera.target = vec(j.at("target"));
    if (j.contains("up"))
        out.camera.up = vec(j.at("up"));
    if (j.contains("fov"))
        out.camera.verticalFov = float(number(j, "fov", .1, 2.8));
    if (j.contains("near"))
        out.camera.nearPlane = float(number(j, "near", .001, 100));
    if (j.contains("far"))
        out.camera.farPlane = float(number(j, "far", .01, 100000));
    demand(out.camera.farPlane > out.camera.nearPlane, "camera far plane must exceed near");
    const auto forward = out.camera.target - out.camera.eye, axis = cross(forward, out.camera.up);
    demand(dot(forward, forward) > 1e-8F && dot(axis, axis) > 1e-8F, "singular camera basis");
    if (j.contains("exposure"))
        out.exposure = float(number(j, "exposure", .05, 8));
    if (j.contains("ease")) {
        const auto ease = text(j, "ease");
        demand(ease == "cut" || ease == "linear" || ease == "smooth", "invalid camera easing");
        out.ease = ease == "cut" ? Ease::cut : ease == "linear" ? Ease::linear : Ease::smooth;
    }
    return out;
}
Cue cue(const Json &j) {
    keys(j, {"begin", "end", "text", "speaker", "portrait", "locale", "dialogue", "choices"},
         {"begin", "end", "text"});
    Cue out;
    out.begin = number(j, "begin", 0, 7200);
    out.end = number(j, "end", 0, 7200);
    demand(out.end > out.begin, "subtitle end must exceed begin");
    out.text = text(j, "text", 4096);
    if (j.contains("speaker"))
        out.speaker = text(j, "speaker", 128);
    if (j.contains("portrait"))
        out.portrait = id(j, "portrait");
    if (j.contains("locale"))
        out.locale = text(j, "locale", 16);
    if (j.contains("dialogue"))
        out.dialogue = integer(j, "dialogue");
    if (j.contains("choices")) {
        demand(j.at("choices").is_array() && j.at("choices").size() <= 8, "too many dialogue choices");
        for (const auto &value : j.at("choices")) {
            demand(value.is_string() && value.get<std::string>().size() <= 256, "invalid choice label");
            out.choices.push_back(value.get<std::string>());
        }
    }
    return out;
}
Profile parse(const Json &j) {
    keys(j,
         {"type", "version", "id", "name", "binding", "mode", "detection", "assets", "sequences",
          "frameDecoder", "worldEvidence", "font", "portrait", "locale", "textScale"},
         {"type", "version", "id", "name", "binding", "detection", "assets", "sequences"});
    demand(text(j, "type") == "cinematic" && integer(j, "version") == 1,
           "unsupported cinematic type/version");
    Profile p;
    p.id = id(j, "id");
    p.name = text(j, "name", 256);
    const auto &b = j.at("binding");
    keys(b, {"system", "backend", "revision", "sha256"}, {"system", "backend", "revision", "sha256"});
    p.binding = {text(b, "system", 64), text(b, "backend", 64), text(b, "revision", 40),
                 text(b, "sha256", 64)};
    demand(std::regex_match(p.binding.revision, std::regex("[0-9a-f]{40}")) &&
               std::regex_match(p.binding.sha256, std::regex("[0-9a-f]{64}")),
           "exact content/core identity required");
    if (j.contains("mode")) {
        const auto mode = text(j, "mode");
        demand(mode == "original" || mode == "replacement" || mode == "compare", "invalid cinematic mode");
        p.mode = mode == "original" ? Mode::original : mode == "compare" ? Mode::compare : Mode::replacement;
    }
    const auto &d = j.at("detection");
    keys(d,
         {"identity", "active", "activeValue", "position", "ticksPerSecond", "skip", "scene", "dialogue",
          "guard"},
         {"identity"});
    p.detection.identity = field(d.at("identity"));
    if (d.contains("active"))
        p.detection.active = field(d.at("active"));
    if (d.contains("activeValue"))
        p.detection.activeValue = integer(d, "activeValue");
    if (d.contains("position"))
        p.detection.position = field(d.at("position"));
    if (d.contains("ticksPerSecond"))
        p.detection.ticksPerSecond = number(d, "ticksPerSecond", .001, 192000);
    if (d.contains("skip"))
        p.detection.skip = field(d.at("skip"));
    if (d.contains("scene"))
        p.detection.scene = field(d.at("scene"));
    if (d.contains("dialogue"))
        p.detection.dialogue = field(d.at("dialogue"));
    if (d.contains("guard")) {
        const auto &g = d.at("guard");
        keys(g, {"region", "offset", "bytes"}, {"region", "offset", "bytes"});
        p.detection.guardRegion = text(g, "region", 64);
        p.detection.guardOffset = integer(g, "offset", 16 * 1024 * 1024);
        demand(g.at("bytes").is_array() && !g.at("bytes").empty() && g.at("bytes").size() <= 64,
               "guard requires 1..64 bytes");
        for (const auto &value : g.at("bytes")) {
            demand(value.is_number_integer() && value >= 0 && value <= 255, "invalid guard byte");
            p.detection.guard.push_back(std::byte(value.get<unsigned>()));
        }
    }
    const auto &assets = j.at("assets");
    demand(assets.is_object() && assets.size() <= 32, "asset registry exceeds 32");
    for (auto it = assets.begin(); it != assets.end(); ++it) {
        demand(std::regex_match(it.key(), std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,95}")), "invalid asset ID");
        keys(it.value(), {"path", "license", "author"}, {"path", "license", "author"});
        Asset asset;
        asset.path = relative(text(it.value(), "path", 256));
        asset.license = text(it.value(), "license", 256);
        asset.author = text(it.value(), "author", 256);
        p.assets[it.key()] = std::move(asset);
    }
    if (j.contains("frameDecoder"))
        p.frameDecoder = id(j, "frameDecoder");
    if (j.contains("worldEvidence"))
        p.worldEvidence = text(j, "worldEvidence", 2048);
    if (j.contains("font"))
        p.font = relative(text(j, "font", 256)).generic_string();
    if (j.contains("portrait"))
        p.portrait = relative(text(j, "portrait", 256)).generic_string();
    if (j.contains("locale"))
        p.locale = text(j, "locale", 16);
    if (j.contains("textScale"))
        p.textScale = float(number(j, "textScale", .5, 3));
    const auto &sequences = j.at("sequences");
    demand(sequences.is_array() && sequences.size() <= 64, "sequence registry exceeds 64");
    std::vector<std::string> ids;
    for (const auto &q : sequences) {
        keys(q, {"id",           "name",         "sourceId",       "scene",
                 "priority",     "verified",     "evidence",       "type",
                 "video",        "sync",         "audio",          "aspect",
                 "reframe",      "offset",       "speed",          "expectedDuration",
                 "endPolicy",    "camera",       "trackObject",    "trackOffset",
                 "cues",         "subtitleFile", "subtitleOffset", "requireDialogue",
                 "requireWorld", "fadeIn",       "fadeOut",        "transition",
                 "audioAsset",   "audioLoop"},
             {"id", "sourceId", "verified", "evidence", "type", "sync"});
        Sequence sequence;
        sequence.id = id(q, "id");
        demand(std::find(ids.begin(), ids.end(), sequence.id) == ids.end(), "duplicate sequence ID");
        ids.push_back(sequence.id);
        sequence.name = q.contains("name") ? text(q, "name", 256) : sequence.id;
        sequence.sourceId = integer(q, "sourceId");
        sequence.verified = boolean(q, "verified");
        sequence.evidence = text(q, "evidence", 2048);
        demand(!sequence.verified || sequence.evidence.size() >= 12, "verified sequence requires evidence");
        if (q.contains("scene"))
            sequence.scene = integer(q, "scene");
        if (q.contains("priority")) {
            demand(q.at("priority").is_number_integer(), "priority must be integer");
            sequence.priority = int(number(q, "priority", -1000, 1000));
        }
        const auto type = text(q, "type");
        const std::map<std::string, Type> types{{"unknown", Type::unknown},      {"fmv", Type::fmv},
                                                {"in-engine", Type::inEngine},   {"dialogue", Type::dialogue},
                                                {"camera", Type::camera},        {"still", Type::still},
                                                {"transition", Type::transition}};
        demand(types.contains(type), "unknown cinematic type");
        sequence.type = types.at(type);
        const auto sync = text(q, "sync");
        demand(sync == "source" || sync == "frames" || sync == "authored", "invalid timeline policy");
        sequence.sync = sync == "source"   ? Sync::source
                        : sync == "frames" ? Sync::emulatedFrames
                                           : Sync::authored;
        if (q.contains("video")) {
            sequence.video = id(q, "video");
            demand(p.assets.contains(sequence.video), "missing video asset");
        }
        demand(sequence.type != Type::fmv || !sequence.video.empty(), "FMV mapping requires video asset");
        if (q.contains("audio")) {
            const auto policy = text(q, "audio");
            demand(policy == "original" || policy == "full-replacement" || policy == "overlay" ||
                       policy == "selective",
                   "invalid cinematic audio policy");
            sequence.audio = policy == "original"           ? audio::Mode::original
                             : policy == "full-replacement" ? audio::Mode::fullReplacement
                             : policy == "overlay"          ? audio::Mode::overlay
                                                            : audio::Mode::selective;
        }
        if (q.contains("audioAsset")) {
            sequence.audioAsset = id(q, "audioAsset");
            demand(p.assets.contains(sequence.audioAsset), "missing external audio asset");
        }
        if (q.contains("audioLoop"))
            sequence.audioLoop = boolean(q, "audioLoop");
        if (q.contains("aspect")) {
            const auto aspect = text(q, "aspect");
            demand(aspect == "preserve" || aspect == "fill" || aspect == "reframe" || aspect == "stretch",
                   "invalid aspect policy");
            sequence.aspect = aspect == "preserve"  ? Aspect::preserve
                              : aspect == "fill"    ? Aspect::fill
                              : aspect == "reframe" ? Aspect::reframe
                                                    : Aspect::stretch;
        }
        if (q.contains("reframe")) {
            const auto &rect = q.at("reframe");
            demand(rect.is_array() && rect.size() == 4, "reframe must have four components");
            Json converted = {{"x", rect[0]}, {"y", rect[1]}, {"w", rect[2]}, {"h", rect[3]}};
            sequence.reframe = {float(number(converted, "x", 0, 1)), float(number(converted, "y", 0, 1)),
                                float(number(converted, "w", .001, 1)),
                                float(number(converted, "h", .001, 1))};
            demand(sequence.reframe.x + sequence.reframe.width <= 1 &&
                       sequence.reframe.y + sequence.reframe.height <= 1,
                   "reframe outside image");
        }
        if (q.contains("offset"))
            sequence.offset = number(q, "offset", 0, 7200);
        if (q.contains("speed"))
            sequence.speed = number(q, "speed", .25, 4);
        demand(sequence.speed == 1 || sequence.audio == audio::Mode::original ||
                   sequence.audio == audio::Mode::selective,
               "Replacement cinematic audio requires unit timeline speed; time stretching is unavailable");
        if (q.contains("expectedDuration"))
            sequence.expectedDuration = number(q, "expectedDuration", 0, 7200);
        if (q.contains("subtitleOffset"))
            sequence.subtitleOffset = number(q, "subtitleOffset", -60, 60);
        if (q.contains("endPolicy")) {
            const auto end = text(q, "endPolicy");
            demand(end == "original" || end == "hold", "invalid end-of-video policy");
            sequence.endPolicy = end == "hold" ? EndPolicy::hold : EndPolicy::original;
        }
        if (q.contains("transition")) {
            sequence.transition = text(q, "transition");
            demand(sequence.transition == "black" || sequence.transition == "dissolve" ||
                       sequence.transition == "cut",
                   "invalid visual transition");
        }
        if (q.contains("fadeIn"))
            sequence.fadeIn = number(q, "fadeIn", 0, 30);
        if (q.contains("fadeOut"))
            sequence.fadeOut = number(q, "fadeOut", 0, 30);
        if (q.contains("requireDialogue"))
            sequence.requireDialogue = boolean(q, "requireDialogue");
        if (q.contains("requireWorld"))
            sequence.requireWorld = boolean(q, "requireWorld");
        if (q.contains("camera")) {
            demand(q.at("camera").is_array() && q.at("camera").size() <= 256,
                   "camera track exceeds 256 keys");
            for (const auto &key : q.at("camera")) {
                auto next = camera(key);
                demand(sequence.camera.empty() || next.seconds > sequence.camera.back().seconds,
                       "camera keys must be strictly ordered");
                sequence.camera.push_back(next);
            }
        }
        if (q.contains("trackObject"))
            sequence.trackObject = integer(q, "trackObject");
        if (q.contains("trackOffset"))
            sequence.trackOffset = vec(q.at("trackOffset"));
        if (!sequence.camera.empty() || sequence.trackObject || sequence.type == Type::inEngine ||
            sequence.type == Type::camera) {
            sequence.requireWorld = true;
            demand(!p.frameDecoder.empty() && p.worldEvidence.size() >= 12,
                   "alternative camera requires qualified decoder and world evidence");
        }
        if (q.contains("cues")) {
            demand(q.at("cues").is_array() && q.at("cues").size() <= 1024, "too many subtitle cues");
            for (const auto &c : q.at("cues"))
                sequence.cues.push_back(cue(c));
        }
        if (q.contains("subtitleFile")) {
            sequence.subtitleFile = id(q, "subtitleFile");
            demand(p.assets.contains(sequence.subtitleFile), "missing subtitle asset");
        }
        for (const auto &earlier : p.sequences)
            demand(earlier.sourceId != sequence.sourceId || earlier.scene != sequence.scene ||
                       earlier.priority != sequence.priority,
                   "ambiguous cinematic precedence");
        if (sequence.verified) {
            demand(p.detection.identity.verified, "verified mapping requires verified source ID");
            if (sequence.scene)
                demand(p.detection.scene.verified, "scene-qualified mapping requires verified scene field");
            if (sequence.requireDialogue)
                demand(p.detection.dialogue.verified,
                       "semantic dialogue requires verified original dialogue field");
            for (const auto &cue : sequence.cues)
                if (cue.dialogue || !cue.choices.empty())
                    demand(p.detection.dialogue.verified && cue.dialogue.has_value(),
                           "source dialogue/choices require a verified field and exact dialogue ID");
            if (!p.detection.active.region.empty())
                demand(p.detection.active.verified, "verified mapping requires verified active field");
            if (sequence.sync == Sync::source)
                demand(p.detection.position.verified, "source synchronization requires verified position");
        }
        p.sequences.push_back(std::move(sequence));
    }
    return p;
}
} // namespace
std::string validateProfileDocument(std::string_view text) {
    demand(text.size() <= 256 * 1024, "document exceeds 256 KiB");
    auto j = Json::parse(text);
    (void)parse(j);
    auto normalized = j.dump(2);
    demand(normalized.size() < 256 * 1024, "normalized document exceeds editor/read budget");
    return normalized;
}
std::shared_ptr<const Profile> loadProfile(const std::filesystem::path &root,
                                           const std::filesystem::path &file,
                                           const std::optional<audio::Binding> &expected) {
    const auto canonical = std::filesystem::canonical(root);
    const auto resolved = std::filesystem::canonical(file);
    const auto local = resolved.lexically_relative(canonical);
    demand(!local.empty() && !local.is_absolute() && *local.begin() != "..", "profile outside root");
    (void)confined(canonical, local);
    const auto document = analysis::readLocalJson(resolved, 256 * 1024);
    auto profile = std::make_shared<Profile>(parse(Json::parse(document)));
    demand(!expected || profile->binding == *expected, "binding differs from current content/core");
    profile->root = canonical;
    profile->file = resolved;
    profile->sourceJson = validateProfileDocument(document);
    std::uintmax_t total{};
    for (auto &[name, asset] : profile->assets) {
        (void)name;
        asset.path = confined(canonical, asset.path);
        asset.bytes = std::filesystem::file_size(asset.path);
        asset.modified = std::filesystem::last_write_time(asset.path);
        demand(asset.bytes > 0 && asset.bytes <= 1024ULL * 1024 * 1024, "asset size outside bounds");
        total += asset.bytes;
        demand(total <= 2ULL * 1024 * 1024 * 1024, "asset registry exceeds 2 GiB");
    }
    for (auto &sequence : profile->sequences) {
        if (!sequence.video.empty()) {
            media::Decoder decoder(profile->assets.at(sequence.video).path);
            media::Decoded frame;
            bool valid{};
            for (unsigned i = 0; i < 256 && decoder.next(frame); ++i)
                if (frame.video) {
                    valid = true;
                    break;
                }
            demand(valid, "replacement has no decodable video frame");
        }
        if (!sequence.audioAsset.empty()) {
            auto &asset = profile->assets.at(sequence.audioAsset);
            audio::Decoder decoder(asset.path);
            asset.audioMetadata = decoder.metadata();
        }
        if (!sequence.subtitleFile.empty()) {
            const auto &asset = profile->assets.at(sequence.subtitleFile);
            demand(asset.bytes <= 1024 * 1024, "SRT exceeds 1 MiB");
            std::ifstream input(asset.path, std::ios::binary);
            std::string text((std::istreambuf_iterator<char>(input)), {});
            auto cues = parseSubRip(text);
            sequence.cues.insert(sequence.cues.end(), cues.begin(), cues.end());
        }
        for (const auto &c : sequence.cues)
            if (!c.portrait.empty())
                demand(profile->assets.contains(c.portrait), "subtitle references missing portrait asset");
    }
    std::size_t graphicBytes{};
    auto graphic = [&](std::string name, const std::filesystem::path &metadata, bool font) {
        const auto path = confined(canonical, metadata.lexically_relative(canonical));
        demand(std::filesystem::file_size(path) <= 1024 * 1024, "atlas metadata exceeds limit");
        auto atlas = std::make_shared<SpriteAtlas>(loadSpriteAtlas(path));
        demand(atlas->width && atlas->height && atlas->width <= 1024 && atlas->height <= 1024,
               "cinematic atlas dimensions exceed bounds");
        demand(!font || atlas->font.has_value(), "subtitle font has no font metadata");
        const auto texture = confined(canonical, atlas->texture.lexically_relative(canonical));
        demand(texture.extension() == ".rgba", "cinematic UI uses existing raw RGBA atlas resources");
        const auto bytes = std::filesystem::file_size(texture);
        demand(graphicBytes + bytes <= 16 * 1024 * 1024, "cinematic UI resources exceed 16 MiB");
        graphicBytes += std::size_t(bytes);
        demand(bytes == std::size_t(atlas->width) * atlas->height * 4,
               "cinematic atlas byte count differs from dimensions");
        GraphicResource resource;
        resource.atlas = atlas;
        resource.rgba.resize(std::size_t(bytes));
        std::ifstream input(texture, std::ios::binary);
        input.read(reinterpret_cast<char *>(resource.rgba.data()), std::streamsize(bytes));
        demand(bool(input), "cinematic atlas read failed");
        profile->graphics.emplace(std::move(name), std::move(resource));
    };
    bool subtitles{};
    for (const auto &sequence : profile->sequences)
        for (const auto &cue : sequence.cues) {
            subtitles = true;
            if (!cue.portrait.empty() && !profile->graphics.contains(cue.portrait))
                graphic(cue.portrait, profile->assets.at(cue.portrait).path, false);
        }
    if (subtitles) {
        graphic("__font", canonical / relative(profile->font), true);
        if (!profile->portrait.empty())
            graphic("__portrait", canonical / relative(profile->portrait), false);
    }
    return profile;
}
std::filesystem::path saveProfileCopy(const std::filesystem::path &root, std::string_view document,
                                      std::string_view name) {
    demand(std::regex_match(std::string(name), std::regex("[A-Za-z0-9][A-Za-z0-9_.-]{0,95}")),
           "invalid private copy ID");
    auto j = Json::parse(validateProfileDocument(document));
    j["id"] = name;
    j["mode"] = "original";
    const auto canonical = std::filesystem::canonical(root);
    // Validate every asset before any commit; activating remains a separate asynchronous operation.
    auto folder = canonical;
    for (const auto *leaf : {"generated", "cinematics"}) {
        const auto next = folder / leaf;
        if (std::filesystem::exists(next)) {
            (void)confined(canonical, next.lexically_relative(canonical));
            demand(std::filesystem::is_directory(next), "private authoring directory is not a directory");
        } else
            std::filesystem::create_directory(next);
        folder = confined(canonical, next.lexically_relative(canonical));
    }
    const auto staged =
        folder /
        (".stage-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".json");
    analysis::writeLocalJson(canonical, staged.lexically_relative(canonical), j.dump(2));
    try {
        (void)loadProfile(canonical, staged);
        const auto destination = folder / (std::string(name) + ".json");
        files::publishNewFile(staged, destination);
        return destination;
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(staged, ignored);
        throw;
    }
}
} // namespace mrr::cinematic
