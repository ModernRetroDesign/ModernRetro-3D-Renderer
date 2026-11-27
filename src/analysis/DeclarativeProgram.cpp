#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include "AnalysisJson.hpp"
#include <regex>

namespace mrr::analysis {
using namespace detail;
namespace {
bool identifier(std::string_view value) {
    return value.size() <= 64 && std::regex_match(value.begin(), value.end(), std::regex("[A-Za-z0-9][A-Za-z0-9_.-]*"));
}
Json locationJson(const Location &l) {
    return Json{{"region", l.region}, {"offset", l.offset}, {"bank", l.bank ? Json(*l.bank) : Json()}};
}
Location location(const Json &j) {
    fields(j, {"region", "offset", "bank"});
    Location l{text(j, "region", 64), unsignedValue(j.at("offset")), {}};
    demand(identifier(l.region), "Invalid mapping region");
    if (j.contains("bank") && !j.at("bank").is_null())
        l.bank = u32(j.at("bank"));
    return l;
}
Json mappingJson(const Mapping &mapping) {
    Json pointers = Json::array();
    for (const auto &p : mapping.pointers)
        pointers.push_back(Json{{"encoding", encodingJson(p.encoding)},
                                {"mask", p.addressMask},
                                {"targetBase", p.targetBase},
                                {"displacement", p.displacement},
                                {"region", p.targetRegion},
                                {"bank", p.bank ? Json(*p.bank) : Json()}});
    Json result{{"location", locationJson(mapping.location)},
                {"encoding", encodingJson(mapping.encoding)},
                {"pointers", pointers},
                {"constant", mapping.constant ? scalarJson(*mapping.constant) : Json()},
                {"indexed", mapping.indexed},
                {"review", unsigned(mapping.review)},
                {"evidence", mapping.evidence}};
    if (mapping.frameDelay) result["frameDelay"]=mapping.frameDelay;
    return result;
}
Mapping readMapping(const Json &j) {
    fields(j, {"location", "encoding", "pointers", "constant", "indexed", "review", "evidence", "frameDelay"});
    Mapping m;
    m.encoding = encoding(j.at("encoding"));
    m.review = reviewValue(j.at("review"));
    m.evidence = text(j, "evidence", 1024);
    m.indexed = j.at("indexed").get<bool>();
    m.frameDelay=j.contains("frameDelay")?u32(j.at("frameDelay")):0;
    demand(m.frameDelay<=8,"Memory observation delay exceeds eight frames");
    if (!j.at("constant").is_null()) {
        m.constant = scalar(j.at("constant"));
        demand(number(*m.constant).has_value(), "Decoder constants must be numeric");
        demand(!m.frameDelay,"Authored constants have no prior memory frame");
    } else
        m.location = location(j.at("location"));
    demand(j.at("pointers").is_array() && j.at("pointers").size() <= 8, "Pointer-chain budget exceeded");
    for (const auto &v : j.at("pointers")) {
        fields(v, {"encoding", "mask", "targetBase", "displacement", "region", "bank"});
        PointerStep p;
        p.encoding = encoding(v.at("encoding"));
        demand(p.encoding.kind == ValueKind::unsignedInteger && p.encoding.scale == 1 && p.encoding.bias == 0,
               "Pointer encoding must be unscaled unsigned integer");
        p.addressMask = unsignedValue(v.at("mask"));
        p.targetBase = unsignedValue(v.at("targetBase"));
        p.displacement = signedValue(v.at("displacement"));
        p.targetRegion = text(v, "region", 64);
        demand(identifier(p.targetRegion), "Invalid pointer target region");
        if (!v.at("bank").is_null())
            p.bank = u32(v.at("bank"));
        m.pointers.push_back(p);
    }
    demand(!m.constant || m.pointers.empty(), "Constants cannot follow pointers");
    return m;
}
Json conditionsJson(std::span<const Condition> conditions) {
    Json out = Json::array();
    for (const auto &c : conditions)
        out.push_back(Json{{"field", c.field}, {"op", unsigned(c.op)}, {"value", scalarJson(c.value)}});
    return out;
}
std::vector<Condition> conditions(const Json &j, const ObjectRule &object) {
    demand(j.is_array() && j.size() <= 16, "Condition budget exceeded");
    std::vector<Condition> out;
    for (const auto &value : j) {
        fields(value, {"field", "op", "value"});
        const auto field = text(value, "field", 64);
        const auto op = unsignedValue(value.at("op"));
        demand(object.fields.contains(field) && op <= unsigned(ConditionOp::greaterEqual),
               "Unknown condition field/operator");
        out.push_back({field, ConditionOp(op), scalar(value.at("value"))});
    }
    return out;
}
bool verified(Review review) {
    return review == Review::userVerified || review == Review::automaticallyValidated;
}
} // namespace
Mapping constant(double value) {
    demand(std::isfinite(value) && std::abs(value) <= 1e8, "Invalid authored constant");
    Mapping m;
    m.constant = value;
    m.review = Review::userVerified;
    m.evidence = "Authored presentation constant";
    m.indexed = false;
    return m;
}
Mapping mapping(const Candidate &candidate) {
    Mapping m;
    m.location = {candidate.region.id, candidate.offset, candidate.region.bank};
    m.encoding = candidate.encoding;
    m.review = candidate.review;
    m.evidence = candidate.notes;
    for (const auto &evidence : candidate.evidence) {
        if (m.evidence.size() + 2 >= 1024)
            break;
        if (!m.evidence.empty())
            m.evidence += "; ";
        m.evidence += evidence.substr(0, 1024 - m.evidence.size());
    }
    return m;
}
std::string serializeProgram(const DecoderProgram &program) {
    Json objects = Json::array();
    for (const auto &object : program.objects) {
        Json values = Json::object(), animations = Json::array();
        for (const auto &[role, m] : object.fields)
            values[role] = mappingJson(m);
        for (const auto &a : object.animations)
            animations.push_back(Json{{"when", conditionsJson(a.when)},
                                      {"clip", a.clip},
                                      {"action", unsigned(a.action)},
                                      {"rate", a.rate},
                                      {"directions", a.directions},
                                      {"loop", a.loop},
                                      {"oneShot", a.oneShot}});
        objects.push_back(Json{{"name", object.name},
                               {"type", unsigned(object.type)},
                               {"actor", unsigned(object.actor)},
                               {"id", object.id},
                               {"count", object.count},
                               {"stride", object.stride},
                               {"fields", values},
                               {"conditions", conditionsJson(object.conditions)},
                               {"animations", animations},
                               {"fallbackAnimation", object.fallbackAnimation},
                               {"spriteAtlas", object.spriteAtlas},
                               {"graphicsSource", object.graphicsSource ? Json(*object.graphicsSource) : Json()},
                               {"review", unsigned(object.review)},
                               {"evidence", object.evidence}});
    }
    Json cameraFields = Json::object();
    for (const auto &[role, m] : program.camera.fields)
        cameraFields[role] = mappingJson(m);
    Json encoded{{"version", program.version},
                {"scene", program.scene},
                {"complete", program.complete},
                {"existingGeometry", program.existingGeometry},
                {"dimension", program.volume || program.existingGeometry ? "volume" : "plane"},
                {"readBudget", program.readBudget},
                {"objects", objects},
                {"camera", Json{{"existing", program.camera.existing},
                                {"projection", unsigned(program.camera.projection)},
                                {"fields", cameraFields}}}};
    if(program.projectionModel) {
        const auto& r=*program.projectionModel;
        encoded["projectionModel"]={{"version",r.version},{"age",r.age},{"programCounter",r.programCounter},
            {"source",r.source},{"axes",r.axes},{"grid",r.grid},{"viewport",r.viewport},
            {"minimum",{r.minimum.x,r.minimum.y}},{"step",r.step},{"scale",r.scale},
            {"review",unsigned(r.review)},{"evidence",r.evidence}};
    }
    if(!program.globals.empty()) {
        encoded["globals"]=Json::object();for(const auto& [role,mapping]:program.globals)encoded["globals"][role]=mappingJson(mapping);
    }
    return encoded.dump(2);
}
DecoderProgram parseProgram(std::string_view source) {
    const auto j = parseJson(source, 256 * 1024);
    fields(j, {"version", "scene", "complete", "existingGeometry", "dimension", "readBudget", "objects", "camera", "projectionModel", "globals"});
    DecoderProgram program;
    demand(j.at("version") == 1, "Unsupported declarative decoder version");
    program.scene = text(j, "scene", 64);
    demand(identifier(program.scene), "Invalid decoder scene identifier");
    program.complete = j.at("complete").get<bool>();
    program.existingGeometry = j.at("existingGeometry").get<bool>();
    const auto dimension = j.value("dimension", std::string("plane"));
    demand(dimension == "plane" || dimension == "volume", "Unknown scene dimension");
    program.volume = dimension == "volume" || program.existingGeometry;
    program.readBudget = u32(j.at("readBudget"));
    demand(program.readBudget && program.readBudget <= 4096, "Decoder read budget exceeds limit");
    demand(j.at("objects").is_array() && j.at("objects").size() <= 64, "Object-rule budget exceeded");
    unsigned objects{}, reads{};
    std::set<std::string> names;
    static const std::set<std::string> roles{
        "id",        "x",      "y",      "z",        "yaw",       "pitch",        "roll",
        "sx",        "sy",     "sz",     "vx",       "vy",        "vz",           "health",
        "maxHealth", "active", "action", "grounded", "sprite",    "collectibles", "state",
        "flags",     "timer",  "lives",  "type",     "animation", "appearance",   "frame", "count", "event"};
    for (const auto &o : j.at("objects")) {
        fields(o, {"name", "type", "actor", "id", "count", "stride", "fields", "conditions", "animations",
                   "fallbackAnimation", "spriteAtlas", "graphicsSource", "review", "evidence"});
        ObjectRule object;
        object.name = text(o, "name", 64);
        demand(identifier(object.name) && names.insert(object.name).second, "Invalid/repeated object-rule name");
        const auto type = unsignedValue(o.at("type")), actor = unsignedValue(o.at("actor"));
        demand(type <= unsigned(ObjectType::controlSwitch) && actor <= unsigned(ActorKind::flying),
               "Unknown object/actor type");
        object.type = ObjectType(type);
        object.actor = ActorKind(actor);
        object.id = unsignedValue(o.at("id"));
        object.count = u32(o.at("count"));
        object.stride = u32(o.at("stride"));
        demand(object.count && object.count <= 256 && object.stride <= 65536 && (object.count == 1 || object.stride) &&
                   object.id <= UINT64_MAX - object.count,
               "Invalid object array bounds");
        objects += object.count;
        demand(objects <= 256, "Total object budget exceeded");
        object.review = reviewValue(o.at("review"));
        object.evidence = text(o, "evidence", 1024);
        object.fallbackAnimation = text(o, "fallbackAnimation", 64);
        object.spriteAtlas = text(o, "spriteAtlas", 128);
        demand(identifier(object.fallbackAnimation), "Invalid fallback animation");
        if (!o.at("graphicsSource").is_null()) {
            object.graphicsSource = unsignedValue(o.at("graphicsSource"));
            demand(*object.graphicsSource <= UINT64_MAX - object.count, "Graphics source ID overflow");
        }
        demand(o.at("fields").is_object() && o.at("fields").size() <= 32, "Field budget exceeded");
        for (const auto &[role, value] : o.at("fields").items()) {
            demand(roles.contains(role), "Unknown object field role");
            auto m = readMapping(value);
            if(role=="count") {
                demand(!m.indexed,"Array count must be a scalar independent of the object index");
                if(!m.constant)reads+=unsigned(1+m.pointers.size()); // One bounded count read before the loop.
            }
            if (!m.constant) {
                const auto delta = m.indexed ? std::uint64_t(object.count - 1) * object.stride : 0;
                demand(m.location.offset <= UINT64_MAX - delta - m.encoding.width, "Field array offset overflow");
                reads += object.count * unsigned(1 + m.pointers.size());
            }
            if (program.complete)
                demand(verified(m.review) && !m.evidence.empty(), "Complete decoder contains an unverified field");
            object.fields.emplace(role, std::move(m));
        }
        if (program.complete)
            demand(verified(object.review) && !object.evidence.empty() && object.fields.contains("x") &&
                       object.fields.contains("y"),
                   "Complete object mapping lacks verified coordinates/evidence");
        object.conditions = conditions(o.at("conditions"), object);
        demand(o.at("animations").is_array() && o.at("animations").size() <= 32, "Animation rule budget exceeded");
        for (const auto &a : o.at("animations")) {
            fields(a, {"when", "clip", "action", "rate", "directions", "loop", "oneShot"});
            AnimationRule animation;
            animation.when = conditions(a.at("when"), object);
            animation.clip = text(a, "clip", 64);
            demand(identifier(animation.clip), "Invalid animation clip");
            const auto action = unsignedValue(a.at("action"));
            demand(action <= unsigned(ActorAction::death), "Unknown actor action");
            animation.action = ActorAction(action);
            animation.rate = a.at("rate").get<float>();
            animation.directions = u32(a.at("directions"));
            animation.loop = a.at("loop").get<bool>();
            animation.oneShot = a.at("oneShot").get<bool>();
            demand(std::isfinite(animation.rate) && animation.rate > 0 && animation.rate <= 8 &&
                       (animation.directions == 1 || animation.directions == 4 || animation.directions == 8 ||
                        animation.directions == 16),
                   "Invalid animation timing/directions");
            object.animations.push_back(std::move(animation));
        }
        program.objects.push_back(std::move(object));
    }
    const auto &camera = j.at("camera");
    fields(camera, {"existing", "projection", "fields"});
    program.camera.existing = camera.at("existing").get<bool>();
    const auto projection = unsignedValue(camera.at("projection"));
    demand(projection <= 1, "Unknown camera projection");
    program.camera.projection = Projection(projection);
    static const std::set<std::string> cameraRoles{"eyeX", "eyeY", "eyeZ", "targetX",     "targetY", "targetZ", "upX",
                                                   "upY",  "upZ",  "fov",  "orthoHeight", "near",    "far"};
    demand(camera.at("fields").is_object() && camera.at("fields").size() <= 16, "Camera field budget exceeded");
    for (const auto &[role, value] : camera.at("fields").items()) {
        demand(cameraRoles.contains(role), "Unknown camera role; combined matrices are not silently decomposed");
        auto m = readMapping(value);
        if (!m.constant)
            reads += unsigned(1 + m.pointers.size());
        if (program.complete)
            demand(verified(m.review) && !m.evidence.empty(), "Unverified camera field");
        program.camera.fields.emplace(role, std::move(m));
    }
    if(j.contains("globals")) {
        fields(j.at("globals"),{"scene","event","eventObject"});
        for(const auto& [role,value]:j.at("globals").items()) {
            auto m=readMapping(value);demand(!m.indexed,"Global selectors must not be indexed");
            if(!m.constant)reads+=unsigned(1+m.pointers.size());
            if(program.complete)demand(verified(m.review)&&!m.evidence.empty(),"Complete decoder contains an unverified global selector");
            program.globals.emplace(role,std::move(m));
        }
        demand(!program.globals.contains("eventObject")||program.globals.contains("event"),"Event object selector requires an event selector");
    }
    demand(reads <= program.readBudget, "Declared reads exceed evaluation budget");
    if(j.contains("projectionModel")) {
        const auto& x=j.at("projectionModel");
        fields(x,{"version","age","programCounter","source","axes","grid","viewport","minimum","step","scale","review","evidence"});
        ProjectionModelRule r;r.version=u32(x.at("version"));r.age=u32(x.at("age"));r.programCounter=u32(x.at("programCounter"));
        r.source=unsignedValue(x.at("source"));
        const auto pair=[&](const char* key) {
            const auto& a=x.at(key);demand(a.is_array()&&a.size()==2,"Projection-model pair requires two entries");
            return std::array<unsigned,2>{u32(a[0]),u32(a[1])};
        };
        r.axes=pair("axes");r.grid=pair("grid");r.viewport=pair("viewport");
        const auto& minimum=x.at("minimum");demand(minimum.is_array()&&minimum.size()==2,"Projection-model minimum requires two values");
        r.minimum={minimum[0].get<float>(),minimum[1].get<float>()};
        r.step=x.at("step").get<float>();r.scale=x.at("scale").get<float>();r.review=reviewValue(x.at("review"));
        r.evidence=text(x,"evidence",1024);validateProjectionModel(r,program.complete);
        demand(program.existingGeometry&&program.camera.existing&&program.camera.fields.empty(),
            "A projection model needs its captured model-frame camera and geometry without camera overrides");
        program.projectionModel=std::move(r);
    }
    if (program.complete)
        demand(!program.objects.empty(), "Complete decoder requires objects");
    return program;
}
void validateProgram(std::string_view source) {
    static_cast<void>(parseProgram(source));
}
} // namespace mrr::analysis
