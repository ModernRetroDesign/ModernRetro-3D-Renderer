#include <ModernRetro3dRenderer/DeclarativeDecoder.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace mrr::analysis {
namespace {
void demand(bool condition, std::string_view error) {
    if (!condition)
        throw std::runtime_error(std::string(error));
}
bool conditions(std::span<const Condition> tests, const std::map<std::string, Value, std::less<>> &values) {
    for (const auto &test : tests) {
        const auto value = values.find(test.field);
        demand(value != values.end(), "Condition field is unavailable");
        const auto c = compare(value->second, test.value, 1e-7);
        bool matched{};
        switch (test.op) {
        case ConditionOp::equal:
            matched = c == 0;
            break;
        case ConditionOp::notEqual:
            matched = c != 0;
            break;
        case ConditionOp::less:
            matched = c < 0;
            break;
        case ConditionOp::lessEqual:
            matched = c <= 0;
            break;
        case ConditionOp::greater:
            matched = c > 0;
            break;
        case ConditionOp::greaterEqual:
            matched = c >= 0;
            break;
        }
        if (!matched)
            return false;
    }
    return true;
}
double numeric(const Value &value) {
    const auto numberValue = number(value);
    demand(numberValue && std::isfinite(*numberValue) && std::abs(*numberValue) <= 1e8,
           "Decoder value is not a bounded number");
    return *numberValue;
}
std::uint64_t integer(const Value &value) {
    if (const auto *u = std::get_if<std::uint64_t>(&value))
        return *u;
    if (const auto *s = std::get_if<std::int64_t>(&value)) {
        demand(*s >= 0, "Negative object identity");
        return std::uint64_t(*s);
    }
    const auto v = numeric(value);
    demand(v >= 0 && v <= 9007199254740991.0 && std::floor(v) == v, "ID must be an exact nonnegative integer");
    return std::uint64_t(v);
}
} // namespace
DeclarativeDecoder::DeclarativeDecoder(const ICartridgeBackend &backend, Context context, const DecoderMemory &memory)
    : backend_(backend), context_(std::move(context)), program_(parseProgram(memory.rules)) {
    demand(memory.id == declarativeDecoderId && memory.version == 1 && backend_.cartridge() &&
               backend_.cartridge()->sha256 == context_.romHash &&
               backend_.systemInformation().systemId == context_.console,
           "Declarative decoder identity/version mismatch");
    reset();
}
void DeclarativeDecoder::reset() noexcept {
    status_ = DecodeStatus::waiting;
    diagnostic_ = "Waiting for a frame; mappings are authored interpretations";
    cached_.reset();
    frame_.reset();
    animationClocks_.clear();
    milliseconds_ = 0;
}
std::optional<FrameState> DeclarativeDecoder::decode() const {
    const auto start = std::chrono::steady_clock::now();
    const auto finish = [&] {
        milliseconds_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    };
    try {
        demand(backend_.cartridge() && backend_.cartridge()->sha256 == context_.romHash &&
                   backend_.systemInformation().systemId == context_.console,
               "ROM/system changed");
        if (!program_.complete) {
            status_ = DecodeStatus::incompatible;
            diagnostic_ = "Incomplete mappings remain candidates and cannot drive replacement rendering";
            finish();
            return {};
        }
        const auto current = backend_.frameNumber();
        demand(std::holds_alternative<std::uint64_t>(current), "Frame number unavailable");
        const auto frameNumber = std::get<std::uint64_t>(current);
        if (frame_ && *frame_ == frameNumber) {
            finish();
            return cached_;
        }
        if (frame_ && frameNumber < *frame_)
            animationClocks_.clear();
        frame_ = frameNumber;
        cached_.reset();
        const auto descriptors = backend_.memoryRegions();
        demand(std::holds_alternative<std::span<const MemoryRegion>>(descriptors), "Memory snapshots unavailable");
        const auto regions = std::get<std::span<const MemoryRegion>>(descriptors);
        struct Window {
            std::uint64_t first = UINT64_MAX, last{};
            std::optional<unsigned> bank;
        };
        std::map<std::string, Window> windows;
        const auto include = [&](const std::string &name, std::uint64_t at, std::uint64_t size,
                                 std::optional<unsigned> bank, bool full) {
            const auto r = std::ranges::find(regions, name, &MemoryRegion::id);
            demand(r != regions.end() && (!bank || *bank == r->selectedBank), "Mapped region/bank unavailable");
            demand(at <= r->size && size <= r->size - at, "Mapping exceeds actual adapter region");
            auto &window = windows[name];
            if (window.first != UINT64_MAX)
                demand(window.bank == bank, "Conflicting bank qualifiers");
            window.bank = bank;
            window.first = std::min(window.first, full ? 0 : at);
            window.last = std::max(window.last, full ? std::uint64_t(r->size) : at + size);
        };
        const auto addMapping = [&](const Mapping &mapping, unsigned count, unsigned stride) {
            if (mapping.constant)
                return;
            const auto size =
                mapping.pointers.empty() ? mapping.encoding.width : mapping.pointers.front().encoding.width;
            include(mapping.location.region, mapping.location.offset,
                    std::uint64_t(mapping.indexed ? count - 1 : 0) * stride + size, mapping.location.bank, false);
            for (const auto &step : mapping.pointers)
                include(step.targetRegion, 0, 1, step.bank, true);
        };
        for (const auto &object : program_.objects)
            for (const auto &[role, m] : object.fields) {
                static_cast<void>(role);
                addMapping(m, object.count, object.stride);
            }
        for (const auto &[role, m] : program_.camera.fields) {
            static_cast<void>(role);
            addMapping(m, 1, 0);
        }
        std::vector<Selection> selections;
        for (const auto &[name, window] : windows)
            selections.push_back({name, window.first, window.last - window.first, window.bank});
        std::optional<Snapshot> snapshot;
        if (!selections.empty())
            snapshot = capture(backend_, context_, selections);
        unsigned reads{};
        const auto evaluate = [&](const Mapping &mapping, unsigned index, unsigned stride) -> Value {
            if (mapping.constant)
                return *mapping.constant;
            demand(snapshot.has_value(), "Missing mapped snapshot");
            auto location = mapping.location;
            if (mapping.indexed)
                location.offset += std::uint64_t(index) * stride;
            if (!mapping.pointers.empty()) {
                reads += unsigned(mapping.pointers.size());
                demand(reads <= program_.readBudget, "Pointer read budget exhausted");
                const auto pointer = follow(*snapshot, location, mapping.pointers);
                demand(pointer.location.has_value(), "Validated pointer resolution failed: " + pointer.reason);
                location = *pointer.location;
            }
            demand(++reads <= program_.readBudget, "Scalar read budget exhausted");
            const auto value =
                interpret(snapshot->view(location.region, location.offset, mapping.encoding.width, location.bank),
                          mapping.encoding);
            demand(value.has_value(), "Invalid/nonfinite mapped value");
            return *value;
        };
        FrameState frame;
        frame.number = frameNumber;
        frame.sourceFrame = frameNumber;
        frame.sceneId = program_.scene;
        const auto system = backend_.systemInformation();
        demand(system.frameRateNumerator && system.frameRateDenominator, "Frame rate unavailable");
        frame.simulationSeconds = double(frameNumber) * system.frameRateDenominator / system.frameRateNumerator;
        if (program_.existingGeometry || program_.camera.existing) {
            demand(graphics_ && graphics_->sourceFrame == frameNumber &&
                       graphics_->confidence == GraphicsConfidence::verified,
                   "Verified current 3D observation unavailable; native framebuffer retained");
            if (program_.existingGeometry)
                frame.geometry = graphics_;
        }
        CameraState camera;
        camera.eye = {0, 0, 21};
        camera.target = {0, 0, 0};
        camera.projection = program_.camera.projection;
        camera.orthoHeight = 15;
        if (program_.camera.existing) {
            demand(graphics_->camera.has_value(), "Existing graphics camera unavailable");
            camera = *graphics_->camera;
        }
        const auto cameraField = [&](const char *role, float &target) {
            if (const auto value = program_.camera.fields.find(role); value != program_.camera.fields.end())
                target = float(numeric(evaluate(value->second, 0, 0)));
        };
        cameraField("eyeX", camera.eye.x);
        cameraField("eyeY", camera.eye.y);
        cameraField("eyeZ", camera.eye.z);
        cameraField("targetX", camera.target.x);
        cameraField("targetY", camera.target.y);
        cameraField("targetZ", camera.target.z);
        cameraField("upX", camera.up.x);
        cameraField("upY", camera.up.y);
        cameraField("upZ", camera.up.z);
        cameraField("fov", camera.verticalFov);
        cameraField("orthoHeight", camera.orthoHeight);
        cameraField("near", camera.nearPlane);
        cameraField("far", camera.farPlane);
        demand(camera.verticalFov > .01F && camera.verticalFov < 3.1F && camera.orthoHeight > 0 &&
                   camera.nearPlane > 0 && camera.farPlane > camera.nearPlane &&
                   dot(camera.eye - camera.target, camera.eye - camera.target) > .00001F &&
                   dot(camera.up, camera.up) > .00001F,
               "Invalid mapped camera/projection");
        frame.camera = camera;
        std::set<ObjectId> identities;
        for (const auto &rule : program_.objects)
            for (unsigned index = 0; index < rule.count; ++index) {
                std::map<std::string, Value, std::less<>> values;
                for (const auto &[role, m] : rule.fields)
                    values.emplace(role, evaluate(m, index, rule.stride));
                if (!conditions(rule.conditions, values))
                    continue;
                const auto field = [&](std::string_view role, double fallback) {
                    const auto v = values.find(role);
                    return v == values.end() ? fallback : numeric(v->second);
                };
                const auto id = values.contains("id") ? integer(values.at("id")) : rule.id + index;
                demand(identities.insert(id).second, "Duplicate object IDs are ambiguous; mapping rejected");
                ObjectState object;
                object.id = id;
                object.type = rule.type;
                object.transform.position = {float(field("x", 0)), float(field("y", 0)), float(field("z", 0))};
                object.transform.rotation = {float(field("pitch", 0)), float(field("yaw", 0)), float(field("roll", 0))};
                object.transform.scale = {float(field("sx", 1)), float(field("sy", 1)), float(field("sz", 1))};
                for (auto scale : {object.transform.scale.x, object.transform.scale.y, object.transform.scale.z})
                    demand(scale > .00001 && scale <= 1e5, "Invalid mapped scale");
                object.visible = field("active", 1) != 0;
                if (values.contains("vx") || values.contains("vy") || values.contains("vz"))
                    object.velocity = Vec3{float(field("vx", 0)), float(field("vy", 0)), float(field("vz", 0))};
                const auto health = field("health", 1), maximum = field("maxHealth", std::max(1.0, health));
                demand(health >= 0 && health <= 65535 && maximum >= 0 && maximum <= 65535 &&
                           health == std::floor(health) && maximum == std::floor(maximum),
                       "Invalid mapped integer health");
                const auto *selected = static_cast<const AnimationRule *>(nullptr);
                for (const auto &animation : rule.animations)
                    if (conditions(animation.when, values)) {
                        selected = &animation;
                        break;
                    }
                const auto clip = selected ? selected->clip : rule.fallbackAnimation;
                auto &clock = animationClocks_[id];
                if (clock.clip != clip) {
                    clock.clip = clip;
                    clock.start = frameNumber;
                }
                object.animation =
                    AnimationState{clip,
                                   double(frameNumber - clock.start) * system.frameRateDenominator /
                                       system.frameRateNumerator * (selected ? selected->rate : 1),
                                   true, selected ? selected->directions : 0,
                                   selected ? std::optional(selected->loop && !selected->oneShot) : std::nullopt};
                object.actor = ActorState{
                    rule.actor,
                    selected ? selected->action : ActorAction::idle,
                    health ? AiState::patrol : AiState::dead,
                    unsigned(health),
                    unsigned(maximum),
                    field("grounded", 0) != 0,
                    {},
                    {object.transform.position - Vec3{.25F, 0, .25F}, object.transform.position + Vec3{.25F, 1, .25F}}};
                if (!rule.spriteAtlas.empty()) {
                    const auto sprite = field("sprite", 0);
                    demand(sprite >= 0 && sprite <= 65535 && sprite == std::floor(sprite),
                           "Invalid mapped sprite identifier");
                    object.sprite = SpriteState{rule.spriteAtlas, unsigned(sprite)};
                }
                if (rule.graphicsSource) {
                    demand(graphics_ && graphics_->sourceFrame == frameNumber &&
                               graphics_->confidence == GraphicsConfidence::verified,
                           "Graphics association requires verified current geometry");
                    const auto source = *rule.graphicsSource + index;
                    const auto draw = std::ranges::find(graphics_->draws, source, &GeometryDraw::source);
                    demand(draw != graphics_->draws.end() && id == source &&
                               dot(draw->model.position - object.transform.position,
                                   draw->model.position - object.transform.position) < .01F,
                           "Authored graphics association fails world alignment/identity check");
                    object.mesh =
                        MeshState{draw->geometry, draw->texture.empty() ? std::nullopt : std::optional(draw->texture)};
                    object.actor->bounds = draw->bounds;
                }
                if (object.type == ObjectType::player)
                    frame.player = PlayerState{id, object.actor->grounded,
                                               unsigned(std::clamp(field("collectibles", 0), 0.0, 65535.0))};
                frame.objects.push_back(std::move(object));
            }
        std::erase_if(animationClocks_, [&](const auto &value) { return !identities.contains(value.first); });
        status_ = DecodeStatus::ready;
        diagnostic_ = "Exact-ROM declarative scene from user-reviewed mappings; gameplay remains emulated";
        cached_ = frame;
        finish();
        return cached_;
    } catch (const std::exception &error) {
        status_ = DecodeStatus::invalid;
        diagnostic_ = error.what();
        cached_.reset();
        finish();
        return {};
    }
}
} // namespace mrr::analysis
