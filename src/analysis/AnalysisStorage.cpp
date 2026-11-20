#include <ModernRetro3dRenderer/AnalysisStorage.hpp>
#include "AnalysisJson.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace mrr::analysis {
using namespace detail;
namespace {
std::filesystem::path nativeLocalPath(const std::filesystem::path &path) {
#ifdef _WIN32
    auto absolute=std::filesystem::absolute(path);
    absolute.make_preferred();
    const auto text=absolute.native();
    if(text.starts_with(L"\\\\?\\"))return absolute;
    if(text.starts_with(L"\\\\"))return std::filesystem::path(std::wstring(L"\\\\?\\UNC\\")+text.substr(2));
    return std::filesystem::path(std::wstring(L"\\\\?\\")+text);
#else
    return path;
#endif
}
Json graphicsJson(const GraphicsReference &g) {
    return Json{{"kind", unsigned(g.kind)},
                {"id", g.identity},
                {"source", g.source},
                {"semanticId", g.semanticId ? Json(*g.semanticId) : Json()},
                {"position", vectorJson(g.position)},
                {"space", unsigned(g.space)},
                {"shape", g.shapeSignature},
                {"appearance", g.appearanceSignature},
                {"command", g.command},
                {"layer", g.layer}};
}
GraphicsReference graphics(const Json &j) {
    fields(j, {"kind", "id", "source", "semanticId", "position", "space", "shape", "appearance", "command", "layer"});
    GraphicsReference g;
    const auto kind = unsignedValue(j.at("kind")), space = unsignedValue(j.at("space"));
    demand(kind <= 4 && space <= 5, "Unknown graphics kind/space");
    g.kind = GraphicsReference::Kind(kind);
    g.space = CoordinateSpace(space);
    g.identity = text(j, "id");
    g.source = text(j, "source");
    if (!j.at("semanticId").is_null())
        g.semanticId = unsignedValue(j.at("semanticId"));
    g.position = vector(j.at("position"));
    g.shapeSignature = unsignedValue(j.at("shape"));
    g.appearanceSignature = unsignedValue(j.at("appearance"));
    g.command = u32(j.at("command"));
    g.layer = u32(j.at("layer"));
    return g;
}
Json decodedJson(const FrameState &frame) {
    Json objects = Json::array(), events = Json::array();
    for (const auto &object : frame.objects)
        objects.push_back(Json{{"id", object.id ? Json(*object.id) : Json()},
                               {"type", unsigned(object.type)},
                               {"position", vectorJson(object.transform.position)},
                               {"rotation", vectorJson(object.transform.rotation)},
                               {"scale", vectorJson(object.transform.scale)},
                               {"visible", object.visible},
                               {"animation", object.animation ? object.animation->clip : ""},
                               {"health", object.actor ? object.actor->health : 0}});
    for (const auto &event : frame.events)
        events.push_back(
            Json{{"type", unsigned(event.type)}, {"id", event.id}, {"position", vectorJson(event.position)}});
    Json camera;
    if (frame.camera)
        camera = Json{{"eye", vectorJson(frame.camera->eye)}, {"target", vectorJson(frame.camera->target)},
                      {"up", vectorJson(frame.camera->up)},   {"projection", unsigned(frame.camera->projection)},
                      {"fov", frame.camera->verticalFov},     {"orthoHeight", frame.camera->orthoHeight},
                      {"near", frame.camera->nearPlane},      {"far", frame.camera->farPlane}};
    return Json{{"number", frame.number}, {"seconds", frame.simulationSeconds},
                {"scene", frame.sceneId}, {"objects", objects},
                {"camera", camera},       {"events", events}};
}
FrameState decoded(const Json &j) {
    fields(j, {"number", "seconds", "scene", "objects", "camera", "events"});
    FrameState frame;
    frame.number = unsignedValue(j.at("number"));
    frame.simulationSeconds = j.at("seconds").get<double>();
    demand(std::isfinite(frame.simulationSeconds) && frame.simulationSeconds >= 0, "Invalid decoded time");
    frame.sceneId = text(j, "scene", 64);
    demand(j.at("objects").is_array() && j.at("objects").size() <= 256 && j.at("events").is_array() &&
               j.at("events").size() <= 256,
           "Decoded metadata limit exceeded");
    for (const auto &o : j.at("objects")) {
        fields(o, {"id", "type", "position", "rotation", "scale", "visible", "animation", "health"});
        ObjectState object;
        if (!o.at("id").is_null())
            object.id = unsignedValue(o.at("id"));
        const auto type = unsignedValue(o.at("type"));
        demand(type <= unsigned(ObjectType::controlSwitch), "Unknown object type");
        object.type = ObjectType(type);
        object.transform = {vector(o.at("position")), vector(o.at("rotation")), vector(o.at("scale"))};
        object.visible = o.at("visible").get<bool>();
        const auto clip = text(o, "animation", 128);
        if (!clip.empty())
            object.animation = AnimationState{clip, frame.simulationSeconds};
        const auto health = u32(o.at("health"));
        object.actor = ActorState{};
        object.actor->health = health;
        frame.objects.push_back(std::move(object));
    }
    if (!j.at("camera").is_null()) {
        const auto &c = j.at("camera");
        fields(c, {"eye", "target", "up", "projection", "fov", "orthoHeight", "near", "far"});
        CameraState camera;
        camera.eye = vector(c.at("eye"));
        camera.target = vector(c.at("target"));
        camera.up = vector(c.at("up"));
        const auto projection = unsignedValue(c.at("projection"));
        demand(projection <= 1, "Unknown projection");
        camera.projection = Projection(projection);
        camera.verticalFov = c.at("fov").get<float>();
        camera.orthoHeight = c.at("orthoHeight").get<float>();
        camera.nearPlane = c.at("near").get<float>();
        camera.farPlane = c.at("far").get<float>();
        for (auto v : {camera.verticalFov, camera.orthoHeight, camera.nearPlane, camera.farPlane})
            demand(std::isfinite(v) && v > 0 && v < 1e8, "Invalid camera metadata");
        demand(camera.farPlane > camera.nearPlane, "Invalid camera range");
        frame.camera = camera;
    }
    for (const auto &e : j.at("events")) {
        fields(e, {"type", "id", "position"});
        const auto type = unsignedValue(e.at("type"));
        demand(type <= unsigned(GameplayEventType::respawned), "Unknown event type");
        GameplayEvent event{};
        event.type = GameplayEventType(type);
        event.id = unsignedValue(e.at("id"));
        event.position = vector(e.at("position"));
        frame.events.push_back(event);
    }
    return frame;
}
std::string hex(std::span<const std::byte> bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (auto b : bytes) {
        const auto v = std::to_integer<unsigned>(b);
        out.push_back(digits[v >> 4]);
        out.push_back(digits[v & 15]);
    }
    return out;
}
std::vector<std::byte> unhex(std::string_view text) {
    demand(text.size() % 2 == 0, "Odd byte string length");
    std::vector<std::byte> bytes;
    bytes.reserve(text.size() / 2);
    for (std::size_t i = 0; i < text.size(); i += 2) {
        const auto digit = [](char c) -> unsigned {
            if (c >= '0' && c <= '9')
                return c - '0';
            if (c >= 'a' && c <= 'f')
                return c - 'a' + 10;
            throw std::runtime_error("Invalid byte hex");
        };
        bytes.push_back(std::byte(digit(text[i]) * 16 + digit(text[i + 1])));
    }
    return bytes;
}
Json candidateJson(const Candidate &c) {
    Json history = Json::array();
    for (const auto &sample : c.history)
        history.push_back(Json{{"frame", sample.frame}, {"value", scalarJson(sample.value)}});
    return Json{{"context", contextJson(c.context)},
                {"region", regionJson(c.region)},
                {"offset", c.offset},
                {"encoding", encodingJson(c.encoding)},
                {"review", unsigned(c.review)},
                {"score", c.score},
                {"meaning", c.meaning},
                {"notes", c.notes},
                {"evidence", c.evidence},
                {"contradictions", c.contradictions},
                {"history", history}};
}
Candidate candidateFromJson(const Json &j) {
    fields(j, {"context", "region", "offset", "encoding", "review", "score", "meaning", "notes", "evidence",
               "contradictions", "history"});
    Candidate c;
    c.context = context(j.at("context"));
    c.region = region(j.at("region"));
    c.offset = unsignedValue(j.at("offset"));
    c.encoding = encoding(j.at("encoding"));
    demand(c.offset <= c.region.extent && c.encoding.width <= c.region.extent - c.offset, "Candidate exceeds region");
    c.review = reviewValue(j.at("review"));
    c.score = j.at("score").get<double>();
    demand(std::isfinite(c.score), "Invalid candidate score");
    c.meaning = text(j, "meaning");
    c.notes = text(j, "notes", 512);
    for (const auto *key : {"evidence", "contradictions"}) {
        const auto &values = j.at(key);
        demand(values.is_array() && values.size() <= 64, "Candidate evidence limit exceeded");
        for (const auto &value : values)
            demand(value.is_string() && value.get_ref<const std::string &>().size() <= 1024, "Invalid evidence note");
    }
    c.evidence = j.at("evidence").get<std::vector<std::string>>();
    c.contradictions = j.at("contradictions").get<std::vector<std::string>>();
    demand(j.at("history").is_array() && j.at("history").size() <= 256, "Candidate history limit exceeded");
    for (const auto &sample : j.at("history")) {
        fields(sample, {"frame", "value"});
        const auto frame = unsignedValue(sample.at("frame"));
        demand(c.history.empty() || frame > c.history.back().frame, "Candidate history out of order");
        c.history.push_back({frame, scalar(sample.at("value"))});
    }
    if (c.review == Review::userVerified || c.review == Review::automaticallyValidated)
        demand(!c.notes.empty() || !c.evidence.empty(), "Verified candidate lacks supporting evidence");
    return c;
}
bool inside(const std::filesystem::path &root, const std::filesystem::path &file) {
    const auto nativeRoot=nativeLocalPath(root),nativeFile=nativeLocalPath(file);
    auto r = nativeRoot.begin(), f = nativeFile.begin();
    for (; r != nativeRoot.end(); ++r, ++f)
        if (f == nativeFile.end() || *r != *f)
            return false;
    return true;
}
} // namespace
void Recording::append(Observation observation) {
    demand(observation.snapshot && observation.snapshot->context == context &&
               frames.size() < std::min(4096U, frameBudget) && byteBudget <= 256 * 1024 * 1024,
           "Recording identity/frame budget exceeded");
    demand(frames.empty() || observation.snapshot->frame > frames.back().snapshot->frame,
           "Recording frame must increase");
    std::size_t bytes = observation.snapshot->byteSize();
    demand(bytes <= byteBudget, "Recording byte budget exceeded");
    for (const auto &frame : frames) {
        demand(frame.snapshot->byteSize() <= byteBudget - bytes, "Recording byte budget exceeded");
        bytes += frame.snapshot->byteSize();
    }
    demand(bytes <= byteBudget && observation.graphics.size() <= 1024 && observation.label.size() <= 512,
           "Recording resource budget exceeded");
    if (observation.decoded) {
        demand(observation.decoded->objects.size() <= 256 && observation.decoded->events.size() <= 256,
               "Recording semantic budget exceeded");
        observation.decoded->geometry.reset();
        observation.decoded->graphics.reset();
        observation.decoded->world.reset();
    }
    frames.push_back(std::move(observation));
}
std::string serializeRecording(const Recording &recording, ExportPolicy policy) {
    demand(policy.fileBytes <= 16 * 1024 * 1024 && recording.frames.size() <= 4096 && recording.selections.size() <= 64,
           "Export resource budget exceeded");
    Json selections = Json::array(), frames = Json::array();
    std::size_t bytes{};
    for (const auto &selection : recording.selections)
        selections.push_back(Json{{"region", selection.region},
                                  {"offset", selection.offset},
                                  {"size", selection.size},
                                  {"bank", selection.bank ? Json(*selection.bank) : Json()}});
    for (const auto &observation : recording.frames) {
        demand(observation.snapshot && observation.snapshot->context == recording.context,
               "Recording context mismatch");
        Json regions = Json::array(), graphicsRefs = Json::array();
        for (const auto &r : observation.snapshot->regions) {
            const auto size = r.declaredSize ? r.declaredSize : r.bytes.size();
            demand(size <= r.identity.extent && r.offset <= r.identity.extent - size,
                   "Recording region bounds invalid");
            Json regionValue{{"identity", regionJson(r.identity)},
                             {"offset", r.offset},
                             {"size", size},
                             {"digest", r.referenceDigest.value_or(contentDigest(r.bytes))}};
            if (policy.includeMemoryBytes) {
                demand(r.bytes.size() == size && r.bytes.size() <= policy.fileBytes / 2 - bytes,
                       "Raw memory export exceeds byte budget or bytes unavailable");
                bytes += r.bytes.size();
                regionValue["bytes"] = hex(r.bytes);
            }
            regions.push_back(std::move(regionValue));
        }
        for (const auto &g : observation.graphics)
            graphicsRefs.push_back(graphicsJson(g));
        frames.push_back(Json{{"frame", observation.snapshot->frame},
                              {"videoDigest", observation.snapshot->videoDigest},
                              {"regions", regions},
                              {"input", inputJson(observation.input)},
                              {"action", unsigned(observation.action)},
                              {"label", observation.label},
                              {"graphics", graphicsRefs},
                              {"decoded", observation.decoded ? decodedJson(*observation.decoded) : Json()}});
    }
    Json document{{"format", "mrr-observation"},
                  {"version", 1},
                  {"context", contextJson(recording.context)},
                  {"id", recording.id},
                  {"gameProfile", recording.gameProfile},
                  {"initialState", recording.initialState},
                  {"resetAnchored", recording.resetAnchored},
                  {"memoryBytesIncluded", policy.includeMemoryBytes},
                  {"selections", selections},
                  {"frames", frames}};
    auto text = document.dump(2);
    parseJson(text, policy.fileBytes);
    return text;
}
Recording parseRecording(std::string_view text, const Limits &limits) {
    const auto j = parseJson(text, 16 * 1024 * 1024);
    fields(j, {"format", "version", "context", "id", "gameProfile", "initialState", "resetAnchored",
               "memoryBytesIncluded", "selections", "frames"});
    demand(j.at("format") == "mrr-observation" && j.at("version") == 1, "Unsupported recording version/format");
    Recording recording;
    recording.context = context(j.at("context"));
    recording.id = detail::text(j, "id", 128);
    recording.gameProfile = detail::text(j, "gameProfile", 64);
    recording.initialState = detail::text(j, "initialState", 128);
    recording.resetAnchored = j.at("resetAnchored").get<bool>();
    recording.byteBudget = limits.historyBytes;
    const bool raw = j.at("memoryBytesIncluded").get<bool>();
    demand(j.at("selections").is_array() && j.at("selections").size() <= 64 && j.at("frames").is_array() &&
               j.at("frames").size() <= 4096,
           "Recording count limits exceeded");
    for (const auto &s : j.at("selections")) {
        fields(s, {"region", "offset", "size", "bank"});
        Selection selection{detail::text(s, "region"), unsignedValue(s.at("offset")), unsignedValue(s.at("size")), {}};
        demand(selection.size && selection.size <= limits.snapshotBytes &&
                   selection.offset <= UINT64_MAX - selection.size,
               "Invalid recorded selection");
        if (!s.at("bank").is_null())
            selection.bank = u32(s.at("bank"));
        recording.selections.push_back(std::move(selection));
    }
    for (const auto &value : j.at("frames")) {
        fields(value, {"frame", "videoDigest", "regions", "input", "action", "label", "graphics", "decoded"});
        auto snapshot = std::make_shared<Snapshot>();
        snapshot->context = recording.context;
        snapshot->frame = unsignedValue(value.at("frame"));
        snapshot->videoDigest = unsignedValue(value.at("videoDigest"));
        demand(value.at("regions").is_array() && value.at("regions").size() <= 64 && value.at("graphics").is_array() &&
                   value.at("graphics").size() <= 1024,
               "Recorded frame limit exceeded");
        for (const auto &r : value.at("regions")) {
            fields(r, {"identity", "offset", "size", "digest", "bytes"});
            RegionImage image;
            image.identity = region(r.at("identity"));
            image.offset = unsignedValue(r.at("offset"));
            image.declaredSize = unsignedValue(r.at("size"));
            image.referenceDigest = unsignedValue(r.at("digest"));
            demand(image.declaredSize <= limits.snapshotBytes && image.declaredSize <= image.identity.extent &&
                       image.offset <= image.identity.extent - image.declaredSize,
                   "Recorded window invalid");
            if (raw) {
                const auto hexBytes = detail::text(r, "bytes", limits.snapshotBytes * 2);
                demand(hexBytes.size() == image.declaredSize * 2, "Recorded hex size mismatch");
                image.bytes = unhex(hexBytes);
                demand(contentDigest(image.bytes) == image.referenceDigest, "Memory digest differs from bytes");
            } else
                demand(!r.contains("bytes"), "Undeclared embedded memory bytes");
            demand(snapshot->byteSize() + image.bytes.size() <= limits.snapshotBytes, "Snapshot byte limit exceeded");
            snapshot->regions.push_back(std::move(image));
        }
        const auto action = unsignedValue(value.at("action"));
        demand(action <= unsigned(Action::custom), "Unknown action label");
        Observation observation{snapshot, input(value.at("input")), Action(action), detail::text(value, "label", 512)};
        for (const auto &g : value.at("graphics"))
            observation.graphics.push_back(graphics(g));
        if (!value.at("decoded").is_null())
            observation.decoded = decoded(value.at("decoded"));
        recording.append(std::move(observation));
    }
    return recording;
}
Comparison compareRecordings(const Recording &a, const Recording &b) {
    Comparison result;
    result.equal = true;
    const auto differ = [&](unsigned at, std::string message) {
        if (result.differences.empty())
            result.firstDifference = at;
        result.equal = false;
        if (result.differences.size() < 32)
            result.differences.push_back(std::move(message));
    };
    if (a.context != b.context) {
        differ(0, "Backend/console/hash/revision/configuration differs");
        return result;
    }
    if (a.frames.size() != b.frames.size())
        differ(0, "Frame count differs");
    for (unsigned i = 0; i < std::min(a.frames.size(), b.frames.size()); ++i) {
        const auto &x = a.frames[i];
        const auto &y = b.frames[i];
        bool available = x.snapshot->videoDigest || !x.snapshot->regions.empty();
        if (available)
            ++result.compared;
        if (x.snapshot->frame != y.snapshot->frame || inputJson(x.input) != inputJson(y.input))
            differ(i, "Frame/input timeline differs");
        if (x.snapshot->videoDigest && x.snapshot->videoDigest != y.snapshot->videoDigest)
            differ(i, "Framebuffer digest differs");
        if (x.snapshot->regions.size() != y.snapshot->regions.size()) {
            differ(i, "Captured region count differs");
            continue;
        }
        for (unsigned r = 0; r < x.snapshot->regions.size(); ++r) {
            const auto &left = x.snapshot->regions[r];
            const auto &right = y.snapshot->regions[r];
            if (left.identity != right.identity || left.offset != right.offset ||
                (left.declaredSize ? left.declaredSize : left.bytes.size()) !=
                    (right.declaredSize ? right.declaredSize : right.bytes.size()) ||
                left.referenceDigest.value_or(contentDigest(left.bytes)) !=
                    right.referenceDigest.value_or(contentDigest(right.bytes)) ||
                (!left.bytes.empty() && !right.bytes.empty() && left.bytes != right.bytes))
                differ(i, "Memory bytes/mapping differ: " + left.identity.id);
        }
        if (x.decoded && y.decoded && decodedJson(*x.decoded) != decodedJson(*y.decoded))
            differ(i, "Decoded object/camera/event metadata differs");
    }
    if (!result.compared)
        differ(0, "No comparable output observations; inputs alone do not prove determinism");
    return result;
}
Comparison resetAndReplay(ICartridgeBackend &core, const Context &current, const Recording &recording,
                          std::function<bool()> cancelled) {
    Comparison failure;
    const auto fail = [&](std::string message) {
        failure.differences.push_back(std::move(message));
        return failure;
    };
    if (current != recording.context || !core.cartridge() || core.cartridge()->sha256 != recording.context.romHash)
        return fail("Replay identity/revision/configuration mismatch");
    if (!recording.resetAnchored || (recording.initialState != "reset" && recording.initialState != "reload") ||
        recording.frames.empty())
        return fail("Replay requires an explicit reset/cold-load anchor; save-state support is unavailable here");
    for (unsigned i = 0; i < recording.frames.size(); ++i)
        if (recording.frames[i].snapshot->frame != i + 1)
            return fail("Reset replay requires consecutive frame inputs starting at frame one");
    if (recording.initialState == "reload") {
        const auto path = core.cartridge()->path;
        if (!std::holds_alternative<std::monostate>(core.loadRom(path)) || !core.cartridge() ||
            core.cartridge()->sha256 != current.romHash)
            return fail("Cold reload failed or ROM changed");
    } else if (!std::holds_alternative<std::monostate>(core.reset()))
        return fail("Reset failed");
    Recording replay;
    replay.context = current;
    replay.byteBudget = recording.byteBudget;
    for (const auto &expected : recording.frames) {
        if (cancelled && cancelled())
            return fail("Replay cancelled");
        if (!std::holds_alternative<std::monostate>(core.setInput(expected.input)) ||
            !std::holds_alternative<std::monostate>(
                core.stepFrame(core.paused() ? StepMode::singleFrame : StepMode::running)))
            return fail("Replay step failed");
        std::vector<Selection> windows;
        for (const auto &r : expected.snapshot->regions)
            windows.push_back(
                {r.identity.id, r.offset, r.declaredSize ? r.declaredSize : r.bytes.size(), r.identity.bank});
        std::shared_ptr<Snapshot> state;
        try {
            if (!windows.empty())
                state = std::make_shared<Snapshot>(capture(core, current, windows));
            else {
                state = std::make_shared<Snapshot>();
                state->context = current;
                state->frame = std::get<std::uint64_t>(core.frameNumber());
                const auto video = core.videoFrame();
                if (expected.snapshot->videoDigest)
                    if (const auto *v = std::get_if<VideoFrame>(&video))
                        state->videoDigest = contentDigest(v->rgba8);
            }
        } catch (const std::exception &error) {
            return fail(std::string("Replay observation failed: ") + error.what());
        }
        replay.append({state, expected.input, expected.action, expected.label});
    }
    return compareRecordings(recording, replay);
}
std::string serializeCandidates(std::span<const Candidate> candidates) {
    demand(candidates.size() <= 4096, "Candidate export limit exceeded");
    Json values = Json::array();
    for (const auto &candidate : candidates)
        values.push_back(candidateJson(candidate));
    const auto text = Json{{"format", "mrr-discoveries"}, {"version", 1}, {"candidates", values}}.dump(2);
    parseJson(text, 16 * 1024 * 1024);
    return text;
}
std::vector<Candidate> parseCandidates(std::string_view text) {
    const auto j = parseJson(text, 16 * 1024 * 1024);
    fields(j, {"format", "version", "candidates"});
    demand(j.at("format") == "mrr-discoveries" && j.at("version") == 1, "Unsupported discovery format/version");
    demand(j.at("candidates").is_array() && j.at("candidates").size() <= 4096, "Candidate import limit exceeded");
    std::vector<Candidate> result;
    for (const auto &candidate : j.at("candidates"))
        result.push_back(candidateFromJson(candidate));
    return result;
}
std::string readLocalJson(const std::filesystem::path &path, std::size_t maximum, unsigned maximumNodes) {
    demand(maximum <= 16 * 1024 * 1024, "File budget exceeds limit");
    std::error_code error;
    const auto native=nativeLocalPath(path);
    demand(std::filesystem::is_regular_file(native, error) && !error, "JSON file missing");
    const auto size = std::filesystem::file_size(native, error);
    demand(!error && size <= maximum, "JSON file exceeds budget");
    std::string text(std::size_t(size), '\0');
    std::ifstream input(native, std::ios::binary);
    demand(bool(input.read(text.data(), std::streamsize(size))) && input.peek() == EOF, "JSON changed during read");
    parseJson(text, maximum, maximumNodes);
    return text;
}
void writeLocalJson(const std::filesystem::path &root, const std::filesystem::path &relative, std::string_view text,
                    unsigned maximumNodes) {
    parseJson(text, 16 * 1024 * 1024, maximumNodes);
    demand(relative.extension()==".json","Export requires a JSON path");
    writeLocalFile(root,relative,text);
}
void writeLocalFile(const std::filesystem::path &root, const std::filesystem::path &relative, std::string_view text) {
    demand(text.size()<=16*1024*1024&&!relative.empty()&&!relative.is_absolute()&&
           (relative.extension()==".json"||relative.extension()==".md"||relative.extension()==".bmp"),
           "Export requires a bounded relative diagnostic artifact path");
    for (const auto &part : relative) {
        const auto value = part.string();
        demand(!value.empty() && value != "." && value != ".." &&
                   value.find_first_of("<>:\"|?*") == std::string::npos && value.back() != '.' && value.back() != ' ',
               "Unsafe export path");
    }
    const auto canonicalRoot = nativeLocalPath(std::filesystem::canonical(nativeLocalPath(root)));
    const auto target = nativeLocalPath(canonicalRoot / relative);
    auto parent = canonicalRoot;
    for (const auto &part : relative.parent_path()) {
        parent /= part;
        demand(!std::filesystem::is_symlink(parent), "Refusing linked export directory");
        if (std::filesystem::exists(parent))
            demand(std::filesystem::is_directory(parent) && inside(canonicalRoot, std::filesystem::canonical(parent)),
                   "Export parent escapes root");
        else
            std::filesystem::create_directory(parent);
    }
    demand(inside(canonicalRoot, std::filesystem::canonical(target.parent_path())),
           "Export escapes root through linked directory");
    if (std::filesystem::exists(target) || std::filesystem::is_symlink(target))
        demand(!std::filesystem::is_symlink(target) && std::filesystem::is_regular_file(target) &&
                   std::filesystem::hard_link_count(target) == 1,
               "Refusing linked or nonregular destination");
    static std::atomic<std::uint64_t> serial{};
    auto temporary = target;
    temporary += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
                 std::to_string(++serial);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{temporary};
#ifdef _WIN32
    const auto temporaryNative=nativeLocalPath(temporary),targetNative=nativeLocalPath(target);
    HANDLE file = CreateFileW(temporaryNative.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    demand(file != INVALID_HANDLE_VALUE, "Cannot create exclusive staged export");
    DWORD written{};
    const bool success = WriteFile(file, text.data(), DWORD(text.size()), &written, nullptr) &&
                         written == text.size() && FlushFileBuffers(file);
    CloseHandle(file);
    demand(success, "Staged export write failed");
    demand(MoveFileExW(temporaryNative.c_str(), targetNative.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0,
           "Atomic export replacement failed");
#else
    int file = ::open(temporary.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_NOFOLLOW, 0600);
    demand(file >= 0, "Cannot create exclusive staged export");
    const auto written = ::write(file, text.data(), text.size());
    const auto flushed = ::fsync(file);
    ::close(file);
    demand(written == static_cast<ssize_t>(text.size()) && flushed == 0, "Staged export write failed");
    std::filesystem::rename(temporary, target);
#endif
}
} // namespace mrr::analysis
