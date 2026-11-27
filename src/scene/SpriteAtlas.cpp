#include <ModernRetro3dRenderer/Sprite.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <stdexcept>

namespace mrr {
namespace {
using Json = nlohmann::json;

unsigned integer(const Json& value, unsigned min, unsigned max, const char* name) {
    if (value.is_number_integer() && value >= min && value <= max) { return value.get<unsigned>(); }
    throw std::runtime_error(std::string("Out-of-range integer: ") + name);
}

float number(const Json& value, float min, float max, const char* name) {
    if (value.is_number()) {
        const auto x = value.get<double>();
        if (std::isfinite(x) && x >= min && x <= max) { return static_cast<float>(x); }
    }
    throw std::runtime_error(std::string("Out-of-range number: ") + name);
}

Vec2 pair(const Json& values, float min, float max, const char* name) {
    if (!values.is_array() || values.size() != 2) { throw std::runtime_error(std::string("Expected pair: ") + name); }
    return {number(values[0], min, max, name), number(values[1], min, max, name)};
}

void append(SpriteAtlas& atlas, FrameRect frame) {
    if (atlas.frames.size() >= 65536 || frame.width > atlas.width || frame.height > atlas.height ||
        frame.x > atlas.width - frame.width || frame.y > atlas.height - frame.height) {
        throw std::runtime_error("Atlas frame is outside the texture or exceeds the frame limit");
    }
    atlas.frames.push_back(frame);
}

SpriteTrack readTrack(const Json& source, unsigned maxFrame) {
    SpriteTrack track;
    track.flipX = source.value("flipX", false);
    track.flipY = source.value("flipY", false);
    if (source.contains("frames")) {
        const auto& frames = source.at("frames");
        if (!frames.is_array() || frames.empty() || frames.size() > 256) { throw std::runtime_error("Invalid frame sequence"); }
        for (const auto& frame : frames) {
            track.frames.push_back({integer(frame.at("index"), 0, maxFrame, "index"),
                                    integer(frame.at("ms"), 1, 60'000, "ms")});
        }
    } else {
        const auto start = integer(source.at("start"), 0, maxFrame, "start");
        const auto stride = integer(source.value("stride", Json(1)), 0, maxFrame + 1, "stride");
        const auto& times = source.at("durationsMs");
        if (!times.is_array() || times.empty() || times.size() > 256 ||
            start + stride * (times.size() - 1) > maxFrame) { throw std::runtime_error("Invalid strided frame sequence"); }
        unsigned index = start;
        for (const auto& time : times) {
            track.frames.push_back({index, integer(time, 1, 60'000, "durationMs")});
            index += stride;
        }
    }
    return track;
}

SpriteClip readClip(const Json& source, unsigned maxFrame) {
    SpriteClip clip;
    clip.loop = source.value("loop", true);
    clip.speed = number(source.value("speed", Json(1)), 0.01F, 100, "speed");
    if(source.contains("offset"))clip.offset=pair(source.at("offset"),-16384,16384,"offset");
    const auto& directions = source.at("directions");
    if (!directions.is_array() || (directions.size() != 1 && directions.size() != 4 &&
        directions.size() != 8 && directions.size() != 16)) { throw std::runtime_error("Expected 1, 4, 8 or 16 directions"); }
    for (const auto& direction : directions) {
        if (!direction.contains("mirrorFrom")) {
            clip.directions.push_back(readTrack(direction, maxFrame));
            continue;
        }
        const auto index = integer(direction.at("mirrorFrom"), 0, static_cast<unsigned>(directions.size() - 1), "mirrorFrom");
        if (directions[index].contains("mirrorFrom")) { throw std::runtime_error("A mirror must reference a concrete track"); }
        auto mirrored = readTrack(directions[index], maxFrame);
        mirrored.flipX = !mirrored.flipX;
        clip.directions.push_back(std::move(mirrored));
    }
    return clip;
}
}  // namespace

SpriteUV SpriteAtlas::uv(unsigned index, bool flipX, bool flipY) const {
    const auto& [x, y, w, h] = frames.at(index);
    const auto tw = static_cast<float>(width), th = static_cast<float>(height);
    SpriteUV rect{static_cast<float>(x) / tw, static_cast<float>(y) / th,
                  static_cast<float>(x + w) / tw, static_cast<float>(y + h) / th};
    if (flipX) { std::swap(rect.u0, rect.u1); }
    if (flipY) { std::swap(rect.v0, rect.v1); }
    return rect;
}

SpriteAtlas readSpriteAtlas(std::istream& input) {
    const auto root = Json::parse(input);
    const auto version=integer(root.at("version"), 1, 2, "version");
    SpriteAtlas atlas;
    const auto utf8Path = root.at("texture").get<std::string>();
    atlas.texture = std::filesystem::path(std::u8string(utf8Path.begin(), utf8Path.end()));
    if (atlas.texture.has_root_path() || (atlas.texture.extension() != ".png" && atlas.texture.extension() != ".rgba") ||
        std::ranges::find(atlas.texture, std::filesystem::path("..")) != atlas.texture.end()) {
        throw std::runtime_error("Atlas texture must be a relative PNG or RGBA8 path within the asset directory");
    }
    atlas.width = integer(root.at("width"), 1, 4096, "width");
    atlas.height = integer(root.at("height"), 1, 4096, "height");
    if (root.contains("grid")) {
        const auto& grid = root.at("grid");
        const auto x = integer(grid.value("x", Json(0)), 0, atlas.width - 1, "x");
        const auto y = integer(grid.value("y", Json(0)), 0, atlas.height - 1, "y");
        const auto w = integer(grid.at("frameWidth"), 1, atlas.width, "frameWidth");
        const auto h = integer(grid.at("frameHeight"), 1, atlas.height, "frameHeight");
        const auto strideX = integer(grid.value("strideX", Json(w)), w, atlas.width, "strideX");
        const auto strideY = integer(grid.value("strideY", Json(h)), h, atlas.height, "strideY");
        const auto columns = integer(grid.at("columns"), 1, atlas.width / w, "columns");
        const auto rows = integer(grid.at("rows"), 1, atlas.height / h, "rows");
        for (unsigned row = 0; row < rows; ++row) {
            for (unsigned col = 0; col < columns; ++col) { append(atlas, {x + col * strideX, y + row * strideY, w, h}); }
        }
    }
    if (root.contains("frames")) {
        const auto& frames = root.at("frames");
        if (!frames.is_array()) { throw std::runtime_error("Expected an array of explicit atlas rectangles"); }
        for (const auto& frame : frames) {
            append(atlas, {integer(frame.at("x"), 0, atlas.width - 1, "x"), integer(frame.at("y"), 0, atlas.height - 1, "y"),
                           integer(frame.at("width"), 1, atlas.width, "width"), integer(frame.at("height"), 1, atlas.height, "height")});
        }
    }
    if (atlas.frames.empty()) { throw std::runtime_error("Atlas has no frame rectangles"); }
    if(root.contains("font")){
        if(version<2)throw std::runtime_error("Bitmap font metadata requires atlas version 2");
        atlas.font=parseBitmapFont(root.at("font").dump(),static_cast<unsigned>(atlas.frames.size()));
    }
    const auto& actors = root.at("actors");
    if (!actors.is_object()) { throw std::runtime_error("Expected an actor map"); }
    for (const auto& [name, actor] : actors.items()) {
        SpriteDefinition def;
        def.size = pair(actor.at("size"), 0.001F, 1000, "size");
        if (actor.contains("pivot")) { def.pivot = pair(actor.at("pivot"), 0, 1, "pivot"); }
        if(actor.contains("sizing")){
            if(version<2)throw std::runtime_error("Sprite sizing requires atlas version 2");
            def.sizing=parseSpriteSizing(actor.at("sizing").dump());
        }
        if(actor.contains("frameSizing")){
            if(version<2||!actor.at("frameSizing").is_array()||actor.at("frameSizing").size()>atlas.frames.size())throw std::runtime_error("Invalid per-frame sprite sizing");
            for(const auto& f:actor.at("frameSizing")){
                const auto index=integer(f.at("frame"),0,static_cast<unsigned>(atlas.frames.size()-1),"frame");
                if(!def.frameSizing.emplace(index,parseSpriteSizing(f.at("sizing").dump())).second)throw std::runtime_error("Duplicate sprite frame sizing");
            }
        }
        const auto billboard = actor.value("billboard", std::string("upright"));
        if (billboard == "screenFacing") { def.billboard = Billboard::screenFacing; }
        else if (billboard == "fixed") { def.billboard = Billboard::fixed; }
        else if (billboard != "upright") { throw std::runtime_error("Unknown billboard: " + billboard); }
        def.hysteresisRadians = number(actor.value("hysteresisDegrees", Json(0)), 0, 45, "hysteresisDegrees") *
            std::numbers::pi_v<float> / 180;
        def.defaultClip = actor.at("defaultClip").get<std::string>();
        def.directionOffsetRadians=number(actor.value("directionOffsetDegrees",Json(0)),-180,180,"directionOffsetDegrees")*std::numbers::pi_v<float>/180;
        const auto& clips = actor.at("clips");
        if (!clips.is_object()) { throw std::runtime_error("Expected an animation map"); }
        for (const auto& [clipName, clip] : clips.items()) {
            if(version<2&&clip.contains("offset"))throw std::runtime_error("Animation offsets require atlas version 2");
            def.clips.emplace(clipName, readClip(clip, static_cast<unsigned>(atlas.frames.size() - 1)));
        }
        if (!def.clips.contains(def.defaultClip)) { throw std::runtime_error("Missing default clip for actor " + name); }
        atlas.actors.emplace(name, std::move(def));
    }
    return atlas;
}

SpriteAtlas loadSpriteAtlas(const std::filesystem::path& path) {
    try {
        std::ifstream input(path);
        if (!input) { throw std::runtime_error("Could not open metadata"); }
        auto atlas = readSpriteAtlas(input);
        atlas.texture = path.parent_path() / atlas.texture;
        return atlas;
    } catch (const std::exception& error) {
        throw std::runtime_error("Sprite atlas " + path.string() + ": " + error.what());
    }
}

unsigned animationFrame(const SpriteClip& clip, unsigned direction, double seconds, std::optional<bool> loop) {
    const auto& frames = clip.directions.at(direction).frames;
    double duration = 0;
    for (const auto& frame : frames) { duration += frame.durationMs; }
    const double safeTime = std::isfinite(seconds) ? std::max(seconds, 0.0) : 0;
    const auto speed = clip.speed * 1000;
    double time = loop.value_or(clip.loop) ? std::fmod(std::fmod(safeTime, duration / speed) * speed, duration) : safeTime * speed;
    for (const auto& frame : frames) {
        if (time < frame.durationMs) { return frame.index; }
        time -= frame.durationMs;
    }
    return frames.back().index;
}

}  // namespace mrr
