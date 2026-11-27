// SPDX-License-Identifier: MIT
#include "CompatibilityJson.hpp"

namespace mrr::compatibility {
using namespace detail;
std::string_view name(Status s) {
    constexpr std::array values{
        "not-tested",          "unsupported", "partial", "experimental", "verified-for-scenarios",
        "regression-detected", "blocked"};
    return values.at(unsigned(s));
}
std::string_view name(Outcome s) {
    constexpr std::array values{"running", "passed", "failed", "skipped", "blocked", "cancelled", "diverged"};
    return values.at(unsigned(s));
}
std::string_view name(Severity s) {
    constexpr std::array values{"information", "suspicious", "invalid", "blocking"};
    return values.at(unsigned(s));
}
namespace {
Json gameJson(const Game &g) {
    Json stages = Json::array();
    for (const auto &s : g.stages)
        stages.push_back(stageJson(s));
    return Json{{"id", g.id},
                {"system", g.system},
                {"title", g.title},
                {"region", g.region},
                {"revision", g.revision},
                {"sha256", g.sha256},
                {"contentFormat", g.format},
                {"license", g.license},
                {"firmware", g.firmware},
                {"gameProfile", g.gameProfile},
                {"backend", backendJson(g.backend)},
                {"visualProfiles", g.visuals},
                {"techniques", g.techniques},
                {"rationale", g.rationale},
                {"stages", stages},
                {"redistributable", g.redistributable}};
}
Game game(const Json &j) {
    fields(j, {"id", "system", "title", "region", "revision", "sha256", "contentFormat", "license", "firmware",
               "gameProfile", "backend", "visualProfiles", "techniques", "rationale", "stages", "redistributable"});
    Game g;
    g.id = text(j, "id", 128);
    g.system = text(j, "system", 64);
    g.title = text(j, "title", 256);
    g.region = text(j, "region", 64);
    g.revision = text(j, "revision", 128);
    g.sha256 = text(j, "sha256", 64);
    g.format = text(j, "contentFormat", 64);
    g.license = text(j, "license", 128);
    g.firmware = text(j, "firmware", 512);
    g.gameProfile = text(j, "gameProfile", 64);
    g.backend = backend(j.at("backend"));
    g.visuals = strings(j.at("visualProfiles"));
    g.techniques = strings(j.at("techniques"));
    g.rationale = strings(j.at("rationale"));
    g.redistributable = j.at("redistributable").get<bool>();
    count(j.at("stages"), 6);
    demand(j.at("stages").size() == 6, "Exactly six independent compatibility stages required");
    for (unsigned i = 0; i < 6; ++i)
        g.stages[i] = stage(j.at("stages")[i]);
    demand(identifier(g.id) && identifier(g.system) && identifier(g.backend.id) && !g.title.empty() &&
               (g.sha256.empty() || digest(g.sha256)),
           "Invalid game identity/hash");
    if (g.sha256.empty())
        for (const auto &s : g.stages)
            demand(s.status == Status::notTested || s.status == Status::blocked,
                   "Unidentified planned game cannot have executed compatibility status");
    return g;
}
Json locationJson(const analysis::Location &l) {
    return Json{{"region", l.region}, {"offset", l.offset}, {"bank", optional(l.bank)}};
}
analysis::Location location(const Json &j) {
    fields(j, {"region", "offset", "bank"});
    analysis::Location l{text(j, "region", 128), unsignedValue(j.at("offset")), {}};
    demand(!l.region.empty(), "Memory rule region required");
    if (j.contains("bank") && !j.at("bank").is_null())
        l.bank = u32(j.at("bank"));
    return l;
}
Json pointerJson(const analysis::PointerStep &p) {
    return Json{{"encoding", encodingJson(p.encoding)}, {"mask", p.addressMask},    {"base", p.targetBase},
                {"displacement", p.displacement},       {"region", p.targetRegion}, {"bank", optional(p.bank)}};
}
analysis::PointerStep pointer(const Json &j) {
    fields(j, {"encoding", "mask", "base", "displacement", "region", "bank"});
    analysis::PointerStep p;
    p.encoding = encoding(j.at("encoding"));
    p.addressMask = unsignedValue(j.at("mask"));
    p.targetBase = unsignedValue(j.at("base"));
    p.displacement = signedValue(j.at("displacement"));
    p.targetRegion = text(j, "region", 128);
    if (!j.at("bank").is_null())
        p.bank = u32(j.at("bank"));
    return p;
}
Json memoryJson(const MemoryRule &r) {
    Json pointers = Json::array();
    for (const auto &p : r.pointers)
        pointers.push_back(pointerJson(p));
    return Json{{"id", r.id},
                {"location", locationJson(r.location)},
                {"encoding", encodingJson(r.encoding)},
                {"pointers", pointers},
                {"minimum", optional(r.minimum)},
                {"maximum", optional(r.maximum)},
                {"maximumDelta", optional(r.maximumDelta)},
                {"enumeration", r.enumeration},
                {"signature", optional(r.signature)},
                {"signatureBytes", r.signatureBytes},
                {"strict", r.strict}};
}
MemoryRule memoryRule(const Json &j) {
    fields(j, {"id", "location", "encoding", "pointers", "minimum", "maximum", "maximumDelta", "enumeration",
               "signature", "signatureBytes", "strict"});
    MemoryRule r;
    r.id = text(j, "id", 64);
    demand(identifier(r.id), "Invalid memory rule ID");
    r.location = location(j.at("location"));
    r.encoding = encoding(j.at("encoding"));
    if (j.contains("pointers")) {
        count(j.at("pointers"), 8);
        for (const auto &p : j.at("pointers"))
            r.pointers.push_back(pointer(p));
    }
    if (j.contains("minimum") && !j.at("minimum").is_null())
        r.minimum = finite(j.at("minimum"));
    if (j.contains("maximum") && !j.at("maximum").is_null())
        r.maximum = finite(j.at("maximum"));
    if (j.contains("maximumDelta") && !j.at("maximumDelta").is_null())
        r.maximumDelta = finite(j.at("maximumDelta"), 0);
    demand(!r.minimum || !r.maximum || *r.minimum <= *r.maximum, "Reversed memory range");
    if (j.contains("enumeration")) {
        count(j.at("enumeration"), 256);
        for (const auto &v : j.at("enumeration"))
            r.enumeration.push_back(finite(v));
    }
    if (j.contains("signature") && !j.at("signature").is_null())
        r.signature = unsignedValue(j.at("signature"));
    r.signatureBytes = j.value("signatureBytes", 0U);
    demand(r.signatureBytes <= 4096 && (!r.signature || r.signatureBytes), "Invalid structure signature window");
    r.strict = j.value("strict", false);
    return r;
}
Json referenceJson(const ReferenceObject &o) {
    return Json{{"id", o.id},
                {"type", o.type ? Json(unsigned(*o.type)) : Json()},
                {"position", vectorOptional(o.position)},
                {"rotation", vectorOptional(o.rotation)},
                {"scale", vectorOptional(o.scale)},
                {"visible", optional(o.visible)},
                {"bounds", o.bounds ? boundsJson(*o.bounds) : Json()},
                {"animation", o.animation},
                {"direction", optional(o.direction)},
                {"animationFrame", optional(o.animationFrame)},
                {"animationSeconds", optional(o.animationSeconds)}};
}
ReferenceObject reference(const Json &j) {
    fields(j, {"id", "type", "position", "rotation", "scale", "visible", "bounds", "animation", "direction",
               "animationFrame", "animationSeconds"});
    ReferenceObject o;
    o.id = unsignedValue(j.at("id"));
    if (j.contains("type") && !j.at("type").is_null())
        o.type = enumeration<ObjectType>(j.at("type"), 9);
    for (const auto &[key, value] : std::array<std::pair<const char *, std::optional<Vec3> *>, 3>{
             {{"position", &o.position}, {"rotation", &o.rotation}, {"scale", &o.scale}}})
        if (j.contains(key) && !j.at(key).is_null())
            *value = vector(j.at(key));
    if (j.contains("visible") && !j.at("visible").is_null())
        o.visible = j.at("visible").get<bool>();
    if (j.contains("bounds") && !j.at("bounds").is_null())
        o.bounds = detail::bounds(j.at("bounds"));
    o.animation = j.value("animation", std::string{});
    if (j.contains("direction") && !j.at("direction").is_null())
        o.direction = u32(j.at("direction"));
    if (j.contains("animationFrame") && !j.at("animationFrame").is_null())
        o.animationFrame = u32(j.at("animationFrame"));
    if (j.contains("animationSeconds") && !j.at("animationSeconds").is_null())
        o.animationSeconds = finite(j.at("animationSeconds"), 0, 1e9);
    demand(o.animation.size() <= 128 && (!o.direction || *o.direction < 32), "Invalid animation reference");
    return o;
}
Json bindingJson(const Binding &b) {
    return Json{{"object", optional(b.object)},
                {"type", b.type ? Json(unsigned(*b.type)) : Json()},
                {"kind", b.kind},
                {"asset", b.asset},
                {"rule", b.rule},
                {"clip", b.clip},
                {"offset", vectorJson(b.offset)},
                {"scale", b.scale},
                {"feet", b.feet},
                {"suppressOriginal", b.suppressOriginal},
                {"required", b.required},
                {"actor", b.actor}};
}
Binding binding(const Json &j) {
    fields(j, {"object", "type", "kind", "asset", "rule", "clip", "offset", "scale", "feet", "suppressOriginal",
               "required", "actor"});
    Binding b;
    if (j.contains("object") && !j.at("object").is_null())
        b.object = unsignedValue(j.at("object"));
    if (j.contains("type") && !j.at("type").is_null())
        b.type = enumeration<ObjectType>(j.at("type"), 9);
    b.kind = j.value("kind", std::string{});
    b.asset = j.value("asset", std::string{});
    b.rule = j.value("rule", std::string{});
    b.clip = j.value("clip", std::string{});
    if (j.contains("offset"))
        b.offset = vector(j.at("offset"));
    b.scale = float(finite(j.value("scale", Json(1)), .0001, 1000));
    b.feet = j.value("feet", false);
    b.suppressOriginal = j.value("suppressOriginal", true);
    b.required = j.value("required", true);
    b.actor = j.value("actor", std::string{});
    demand(b.actor.size() <= 128, "Actor expectation too long");
    demand((b.object || b.type) &&
               (b.kind.empty() || b.kind == "sprite" || b.kind == "mesh" || b.kind == "native" ||
                b.kind == "material" || b.kind == "hide") &&
               b.asset.size() <= 128 && b.rule.size() <= 128 && b.clip.size() <= 128,
           "Invalid authored replacement expectation");
    return b;
}
Json checkpointJson(const Checkpoint &c) {
    Json objects = Json::array();
    for (const auto &o : c.objects)
        objects.push_back(referenceJson(o));
    Json encoded{{"frame", c.frame},
                {"objects", objects},
                {"camera", c.camera ? cameraJson(*c.camera) : Json()},
                {"primitives", optional(c.primitives)},
                {"minimumMeshes", optional(c.minimumMeshes)},
                {"videoDigest", optional(c.videoDigest)},
                {"referenceImage", c.referenceImage},
                {"comparePresentation", c.comparePresentation}};
    if (!c.decodedObjects.empty()) {
        encoded["decodedObjects"] = Json::array();
        for (const auto &o : c.decodedObjects)
            encoded["decodedObjects"].push_back(referenceJson(o));
    }
    if(!c.scene.empty())encoded["scene"]=c.scene;
    return encoded;
}
Checkpoint checkpoint(const Json &j, const Limits &limits) {
    fields(j, {"frame", "objects", "camera", "primitives", "minimumMeshes", "videoDigest", "referenceImage",
               "comparePresentation", "decodedObjects", "scene"});
    Checkpoint c;
    c.frame = u32(j.at("frame"));
    std::set<ObjectId> ids;
    for (const auto &o : j.value("objects", Json::array())) {
        demand(c.objects.size() < limits.objects, "Reference object budget");
        auto r = reference(o);
        demand(ids.insert(r.id).second, "Duplicate reference object ID");
        c.objects.push_back(std::move(r));
    }
    if (j.contains("camera") && !j.at("camera").is_null())
        c.camera = detail::camera(j.at("camera"));
    if (j.contains("primitives") && !j.at("primitives").is_null())
        c.primitives = u32(j.at("primitives"));
    if (j.contains("minimumMeshes") && !j.at("minimumMeshes").is_null())
        c.minimumMeshes = u32(j.at("minimumMeshes"));
    if (j.contains("videoDigest") && !j.at("videoDigest").is_null())
        c.videoDigest = unsignedValue(j.at("videoDigest"));
    c.referenceImage = j.value("referenceImage", std::string{});
    demand(c.referenceImage.size() <= 240, "Image reference too long");
    c.comparePresentation = j.value("comparePresentation", true);
    c.scene=j.value("scene",std::string{});demand(c.scene.empty()||identifier(c.scene),"Invalid reference scene identifier");
    ids.clear();
    for (const auto &o : j.value("decodedObjects", Json::array())) {
        demand(c.decodedObjects.size() < limits.objects, "Decoded reference object budget");
        auto r = reference(o);
        demand(ids.insert(r.id).second, "Duplicate decoded reference object ID");
        // Directional bins and sampled sprite frames belong to presentation.
        demand(!r.direction && !r.animationFrame, "Decoded reference cannot assert presentation samples");
        c.decodedObjects.push_back(std::move(r));
    }
    return c;
}
Json tolerancesJson(const Tolerances &t) {
    return Json{{"position", t.position},
                {"rotation", t.rotation},
                {"scale", t.scale},
                {"camera", t.camera},
                {"animationSeconds", t.animationSeconds},
                {"normalizedPosition", t.normalizedPosition},
                {"imageMean", t.imageMean},
                {"maxMovement", t.maxMovement}};
}
Tolerances parseTolerances(const Json &j) {
    fields(j, {"position", "rotation", "scale", "camera", "animationSeconds", "normalizedPosition", "imageMean",
               "maxMovement"});
    Tolerances t;
    t.position = finite(j.value("position", Json(t.position)), 0, 1e6);
    t.rotation = finite(j.value("rotation", Json(t.rotation)), 0, 7);
    t.scale = finite(j.value("scale", Json(t.scale)), 0, 1e6);
    t.camera = finite(j.value("camera", Json(t.camera)), 0, 1e6);
    t.animationSeconds = finite(j.value("animationSeconds", Json(t.animationSeconds)), 0, 60);
    t.normalizedPosition = finite(j.value("normalizedPosition", Json(t.normalizedPosition)), 0, 1);
    t.imageMean = finite(j.value("imageMean", Json(t.imageMean)), 0, 255);
    t.maxMovement = finite(j.value("maxMovement", Json(t.maxMovement)), 0, 1e9);
    return t;
}
} // namespace
void Database::upsert(Game g) {
    g = game(gameJson(g));
    const auto found = std::ranges::find_if(games_, [&](const auto &old) {
        const bool untested =
            std::ranges::all_of(old.stages, [](const auto &stage) { return stage.status == Status::notTested; });
        const bool sameBackend =
            (old.backend.version == g.backend.version || (untested && old.backend.version.empty())) &&
            (old.backend.commit == g.backend.commit || (untested && old.backend.commit.empty())) &&
            (old.backend.binaryDigest == g.backend.binaryDigest || (untested && old.backend.binaryDigest.empty()));
        return old.system == g.system && old.backend.id == g.backend.id && sameBackend &&
               (!g.sha256.empty()
                    ? old.sha256 == g.sha256
                    : old.sha256.empty() && old.id == g.id && old.region == g.region && old.revision == g.revision);
    });
    if (found == games_.end()) {
        demand(games_.size() < 4096, "Compatibility database full");
        games_.push_back(std::move(g));
    } else
        *found = std::move(g);
}
void Database::setSystem(System s) {
    demand(identifier(s.id) && identifier(s.backend) && s.capabilities.size() <= 64,
           "Invalid system capability record");
    for (const auto &[key, status] : s.capabilities)
        demand(identifier(key) && unsigned(status) <= 6, "Invalid capability status");
    const auto i = std::ranges::find(systems_, s.id, &System::id);
    if (i == systems_.end()) {
        demand(systems_.size() < 32, "System database full");
        systems_.push_back(std::move(s));
    } else
        *i = std::move(s);
}
const Game *Database::find(std::string_view system, std::string_view hash, std::string_view id) const {
    if (!digest(hash))
        return nullptr;
    const auto i = std::find_if(games_.rbegin(), games_.rend(), [&](const auto &g) {
        return g.system == system && g.sha256 == hash && g.backend.id == id;
    });
    return i == games_.rend() ? nullptr : &*i;
}
const Game *Database::find(std::string_view system, std::string_view hash, const BackendIdentity &backend) const {
    if (!digest(hash))
        return nullptr;
    for (auto i = games_.rbegin(); i != games_.rend(); ++i)
        if (i->system == system && i->sha256 == hash && i->backend.id == backend.id) {
            const bool untested =
                std::ranges::all_of(i->stages, [](const auto &stage) { return stage.status == Status::notTested; });
            if ((i->backend.version == backend.version || (untested && i->backend.version.empty())) &&
                (i->backend.commit == backend.commit || (untested && i->backend.commit.empty())) &&
                (i->backend.binaryDigest == backend.binaryDigest || (untested && i->backend.binaryDigest.empty())))
                return &*i;
        }
    return nullptr;
}
std::string Database::serialize() const {
    Json games = Json::array(), systems = Json::array();
    for (const auto &g : games_)
        games.push_back(gameJson(g));
    for (const auto &s : systems_) {
        Json capabilities = Json::object();
        for (const auto &[key, status] : s.capabilities)
            capabilities[key] = unsigned(status);
        systems.push_back(
            Json{{"id", s.id}, {"backend", s.backend}, {"capabilities", capabilities}, {"evidence", s.evidence}});
    }
    return Json{{"format", "mrr-compatibility-database"}, {"version", 1}, {"systems", systems}, {"games", games}}.dump(
        2);
}
Database Database::parse(std::string_view source, const Limits &limits) {
    const auto j = parseJson(source, limits.fileBytes);
    fields(j, {"format", "version", "systems", "games"});
    demand(j.at("format") == "mrr-compatibility-database" && j.at("version") == 1,
           "Unknown compatibility database/version");
    count(j.at("games"), limits.games);
    count(j.at("systems"), 32);
    Database db;
    for (const auto &s : j.at("systems")) {
        fields(s, {"id", "backend", "capabilities", "evidence"});
        System system{text(s, "id", 64), text(s, "backend", 64), {}, strings(s.at("evidence"))};
        demand(s.at("capabilities").is_object() && s.at("capabilities").size() <= 64, "Capability count exceeded");
        for (const auto &[key, status] : s.at("capabilities").items())
            system.capabilities[key] = enumeration<Status>(status, 6);
        demand(std::ranges::none_of(db.systems_, [&](const auto &old) { return old.id == system.id; }),
               "Duplicate system capability record");
        db.setSystem(std::move(system));
    }
    for (const auto &g : j.at("games")) {
        const auto before = db.games_.size();
        db.upsert(game(g));
        demand(db.games_.size() > before, "Duplicate content/revision compatibility record");
    }
    return db;
}
unsigned Manifest::frameCount() const {
    std::uint64_t total = warmup;
    for (const auto &s : inputs)
        total += s.frames;
    demand(total <= 4096, "Scenario frame budget exceeded");
    return unsigned(total);
}
InputState Manifest::inputAt(unsigned frame) const {
    demand(frame && frame <= frameCount(), "Scenario input index out of range");
    if (frame <= warmup)
        return {};
    frame -= warmup;
    for (const auto &s : inputs) {
        if (frame <= s.frames)
            return s.input;
        frame -= s.frames;
    }
    throw std::logic_error("Invalid input timeline");
}
std::string Manifest::serialize() const {
    Json inputsJson = Json::array(), memoryJsons = Json::array(), rules = Json::array(), bindingsJson = Json::array(),
         refs = Json::array(), thresholds = Json::array();
    for (const auto &s : inputs)
        inputsJson.push_back(Json{{"frames", s.frames}, {"input", inputJson(s.input)}, {"label", s.label}});
    for (const auto &s : memory)
        memoryJsons.push_back(
            Json{{"region", s.region}, {"offset", s.offset}, {"size", s.size}, {"bank", optional(s.bank)}});
    for (const auto &r : memoryRules)
        rules.push_back(memoryJson(r));
    for (const auto &b : bindings)
        bindingsJson.push_back(bindingJson(b));
    for (const auto &c : references)
        refs.push_back(checkpointJson(c));
    for (const auto &p : performance)
        thresholds.push_back(Json{{"stage", p.stage},
                                  {"relative", p.relative},
                                  {"absoluteMs", p.absoluteMs},
                                  {"minimumSamples", p.minimumSamples},
                                  {"unit", p.unit},
                                  {"absoluteBytes", p.absoluteBytes}});
    return Json{{"format", "mrr-compatibility-test"},
                {"version", 1},
                {"id", id},
                {"title", title},
                {"system", system},
                {"sha256", sha256},
                {"contentFormat", format},
                {"backend", backend},
                {"backendVersion", backendVersion},
                {"backendCommit", backendCommit},
                {"backendBinaryDigest", backendBinaryDigest},
                {"gameProfile", gameProfile},
                {"visualProfile", visualProfile},
                {"gameRevision", gameRevision},
                {"visualRevision", visualRevision},
                {"content", content},
                {"initial", initial},
                {"configuration", configuration},
                {"mode", mode},
                {"notes", notes},
                {"warmup", warmup},
                {"comparisonStart", comparisonStart},
                {"comparisonReason", comparisonReason},
                {"repeat", repeat},
                {"width", width},
                {"height", height},
                {"inputs", inputsJson},
                {"checkpoints", checkpoints},
                {"references", refs},
                {"memory", memoryJsons},
                {"memoryRules", rules},
                {"bindings", bindingsJson},
                {"performance", thresholds},
                {"tolerances", tolerancesJson(tolerances)},
                {"cameraOffset", vectorJson(cameraOffset)},
                {"cameraProjection", cameraProjection ? Json(unsigned(*cameraProjection)) : Json()},
                {"cameraFov", optional(cameraFov)},
                {"cameraHeight", optional(cameraHeight)},
                {"required", required},
                {"compareVideo", compareVideo},
                {"compareMemory", compareMemory},
                {"compareGraphics", compareGraphics},
                {"requireDeterminism", requireDeterminism},
                {"allowSourceFallback", allowSourceFallback},
                {"captureImages", captureImages},
                {"extraction", extraction}}
        .dump(2);
}
Manifest Manifest::parse(std::string_view source, const Limits &limits) {
    const auto j = parseJson(source, std::min<std::size_t>(limits.fileBytes, 1024 * 1024));
    fields(j, {"format",
               "version",
               "id",
               "title",
               "system",
               "sha256",
               "contentFormat",
               "backend",
               "backendVersion",
               "backendCommit",
               "backendBinaryDigest",
               "gameProfile",
               "visualProfile",
               "gameRevision",
               "visualRevision",
               "content",
               "initial",
               "configuration",
               "mode",
               "notes",
               "warmup",
               "comparisonStart",
               "comparisonReason",
               "repeat",
               "width",
               "height",
               "inputs",
               "checkpoints",
               "references",
               "memory",
               "memoryRules",
               "bindings",
               "performance",
               "tolerances",
               "cameraOffset",
               "cameraProjection",
               "cameraFov",
               "cameraHeight",
               "required",
               "compareVideo",
               "compareMemory",
               "compareGraphics",
               "requireDeterminism",
               "allowSourceFallback",
               "captureImages",
               "extraction"});
    demand(j.at("format") == "mrr-compatibility-test" && j.at("version") == 1, "Unknown compatibility test/version");
    Manifest m;
    m.id = text(j, "id", 128);
    m.title = j.value("title", m.id);
    m.system = text(j, "system", 64);
    m.sha256 = text(j, "sha256", 64);
    m.format = j.value("contentFormat", std::string{});
    m.backend = text(j, "backend", 64);
    m.backendVersion = j.value("backendVersion", std::string{});
    m.backendCommit = j.value("backendCommit", std::string{});
    m.backendBinaryDigest = j.value("backendBinaryDigest", std::string{});
    demand(m.backendBinaryDigest.empty() || digest(m.backendBinaryDigest), "Invalid backend binary SHA-256");
    m.gameProfile = j.value("gameProfile", std::string{});
    m.visualProfile = j.value("visualProfile", std::string{});
    m.gameRevision = j.value("gameRevision", std::string{});
    m.visualRevision = j.value("visualRevision", std::string{});
    m.content = j.value("content", std::string{});
    m.initial = j.value("initial", m.initial);
    m.configuration = j.value("configuration", m.configuration);
    m.mode = j.value("mode", m.mode);
    m.notes = j.value("notes", std::string{});
    demand(identifier(m.id) && identifier(m.system) && identifier(m.backend) && digest(m.sha256) &&
               m.title.size() <= 256 && m.notes.size() <= 2048 && m.content.size() <= 240 &&
               m.configuration.size() <= 512,
           "Invalid scenario identity/metadata");
    for (const auto &id : {m.gameProfile, m.visualProfile})
        demand(id.empty() || identifier(id), "Invalid profile ID");
    for (const auto &v : {m.backendVersion, m.backendCommit, m.gameRevision, m.visualRevision})
        demand(v.size() <= 128, "Revision metadata too long");
    demand(m.initial == "cold-load" || m.initial == "reset" || m.initial == "save-state" || m.initial == "unavailable",
           "Unknown initial-state requirement");
    demand(m.mode == "original" || m.mode == "geometry" || m.mode == "replacement" || m.mode == "extraction",
           "Unknown rendering mode");
    m.warmup = j.value("warmup", 0U);
    m.repeat = j.value("repeat", 1U);
    m.width = j.value("width", 320U);
    m.height = j.value("height", 240U);
    demand(m.repeat && m.repeat <= 16 && m.width && m.height && m.width <= 2048 && m.height <= 2048,
           "Scenario repeat/image budget exceeded");
    count(j.at("inputs"), limits.frames);
    for (const auto &s : j.at("inputs")) {
        fields(s, {"frames", "input", "label"});
        InputSegment segment{u32(s.at("frames")), input(s.at("input")), s.value("label", std::string{})};
        demand(segment.frames && segment.frames <= limits.frames && segment.label.size() <= 512,
               "Invalid input segment");
        m.inputs.push_back(std::move(segment));
    }
    demand(!m.inputs.empty() && m.frameCount() <= limits.frames, "Empty/excessive scenario timeline");
    m.comparisonStart = j.contains("comparisonStart") ? u32(j.at("comparisonStart")) : 1;
    m.comparisonReason = j.value("comparisonReason", std::string{});
    demand(m.comparisonStart && m.comparisonStart <= m.frameCount() && m.comparisonReason.size() <= 512 &&
               (m.comparisonStart == 1 || !m.comparisonReason.empty()),
           "Invalid/unexplained comparison window");
    count(j.at("checkpoints"), limits.checkpoints);
    std::set<unsigned> steps;
    for (const auto &c : j.at("checkpoints")) {
        const auto step = u32(c);
        demand(step && step <= m.frameCount() && steps.insert(step).second, "Invalid/duplicate checkpoint");
        m.checkpoints.push_back(step);
    }
    demand(!m.checkpoints.empty(), "Scenario requires at least one checkpoint");
    std::ranges::sort(m.checkpoints);
    std::set<unsigned> references;
    for (const auto &c : j.value("references", Json::array())) {
        demand(m.references.size() < limits.checkpoints, "Reference count exceeded");
        auto reference = checkpoint(c, limits);
        demand(steps.contains(reference.frame) && references.insert(reference.frame).second,
               "Reference checkpoint is missing/duplicate");
        m.references.push_back(std::move(reference));
    }
    std::size_t selected{};
    for (const auto &s : j.value("memory", Json::array())) {
        demand(m.memory.size() < 64, "Memory window count exceeded");
        fields(s, {"region", "offset", "size", "bank"});
        analysis::Selection window{
            text(s, "region", 128), unsignedValue(s.at("offset")), unsignedValue(s.at("size")), {}};
        demand(window.size && window.size <= 16 * 1024 * 1024 && selected <= 16 * 1024 * 1024 - window.size &&
                   window.offset <= UINT64_MAX - window.size,
               "Invalid memory window budget");
        selected += std::size_t(window.size);
        if (s.contains("bank") && !s.at("bank").is_null())
            window.bank = u32(s.at("bank"));
        for (const auto &old : m.memory)
            demand(old.region != window.region || window.offset >= old.offset + old.size ||
                       old.offset >= window.offset + window.size,
                   "Overlapping compatibility capture windows");
        m.memory.push_back(window);
    }
    for (const auto &r : j.value("memoryRules", Json::array())) {
        demand(m.memoryRules.size() < 256, "Memory validation rule budget");
        m.memoryRules.push_back(memoryRule(r));
    }
    for (const auto &b : j.value("bindings", Json::array())) {
        demand(m.bindings.size() < 256, "Replacement expectation budget");
        m.bindings.push_back(binding(b));
    }
    for (const auto &p : j.value("performance", Json::array())) {
        demand(m.performance.size() < 32, "Performance threshold budget");
        fields(p, {"stage", "relative", "absoluteMs", "minimumSamples", "unit", "absoluteBytes"});
        PerformanceThreshold t{text(p, "stage", 64), finite(p.at("relative"), 0, 10),
                               finite(p.at("absoluteMs"), 0, 1e6), u32(p.at("minimumSamples"))};
        demand(t.minimumSamples >= 4 && t.minimumSamples <= 4096, "Insufficient/excessive benchmark sample policy");
        t.unit = p.value("unit", std::string("ms"));
        t.absoluteBytes = finite(p.value("absoluteBytes", Json(0)), 0, 1e15);
        demand(t.unit == "ms" || t.unit == "bytes", "Unsupported performance measurement unit");
        m.performance.push_back(t);
    }
    if (j.contains("tolerances"))
        m.tolerances = parseTolerances(j.at("tolerances"));
    if (j.contains("cameraOffset"))
        m.cameraOffset = vector(j.at("cameraOffset"));
    if (j.contains("cameraProjection") && !j.at("cameraProjection").is_null())
        m.cameraProjection = enumeration<Projection>(j.at("cameraProjection"), 1);
    if (j.contains("cameraFov") && !j.at("cameraFov").is_null())
        m.cameraFov = float(finite(j.at("cameraFov"), .01, 3.13));
    if (j.contains("cameraHeight") && !j.at("cameraHeight").is_null())
        m.cameraHeight = float(finite(j.at("cameraHeight"), .001, 1e6));
    if (j.contains("required")) {
        count(j.at("required"), 6);
        demand(j.at("required").size() == 6, "Six stage requirements required");
        for (unsigned i = 0; i < 6; ++i)
            m.required[i] = j.at("required")[i].get<bool>();
    }
    m.compareVideo = j.value("compareVideo", true);
    m.compareMemory = j.value("compareMemory", true);
    m.compareGraphics = j.value("compareGraphics", true);
    m.requireDeterminism = j.value("requireDeterminism", true);
    m.allowSourceFallback = j.value("allowSourceFallback", false);
    m.captureImages = j.value("captureImages", false);
    m.extraction = j.value("extraction", true);
    demand(!m.required[4] || (m.mode == "replacement" && !m.bindings.empty()),
           "Replacement-rendering verification requires explicit replacement bindings/mode");
    demand(!m.required[5] || (m.required[3] && m.required[4] && (!m.bindings.empty() || !m.references.empty())),
           "Verified remaster stage requires explicit reconstruction/replacement checks");
    return m;
}
std::filesystem::path confinedFile(const std::filesystem::path &root, const std::filesystem::path &relative) {
    demand(!relative.empty() && !relative.is_absolute(),
           "Manifest content/reference requires a relative confined path");
    auto current = std::filesystem::canonical(root);
    const auto base = current;
    for (const auto &part : relative) {
        const auto s = part.string();
        demand(!s.empty() && s != "." && s != ".." && s.find_first_of("<>:\\\"|?*") == std::string::npos &&
                   s.back() != '.' && s.back() != ' ',
               "Unsafe compatibility reference");
        current /= part;
        demand(!std::filesystem::is_symlink(current), "Linked compatibility reference rejected");
    }
    const auto resolved = std::filesystem::weakly_canonical(current);
    auto a = base.begin(), b = resolved.begin();
    for (; a != base.end(); ++a, ++b)
        demand(b != resolved.end() && *a == *b, "Compatibility reference escapes root");
    return resolved;
}
} // namespace mrr::compatibility
