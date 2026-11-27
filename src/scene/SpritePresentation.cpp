#include <ModernRetro3dRenderer/Sprite.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <unordered_map>

namespace mrr {
namespace {
constexpr float tau = 2 * std::numbers::pi_v<float>;

std::optional<Vec3> planarTowardCamera(const CameraState& camera, Vec3 actor) {
    const auto toward = camera.projection == Projection::orthographic ? camera.eye - camera.target : camera.eye - actor;
    const float flatSquared = toward.x * toward.x + toward.z * toward.z;
    if (!std::isfinite(flatSquared) || flatSquared <= 1e-8F || flatSquared < 0.0001F * toward.y * toward.y) {
        return std::nullopt;
    }
    return Vec3{toward.x, 0, toward.z};
}

auto currentClip(const SpriteDefinition& definition, const ObjectState& object, std::string_view overrideClip) {
    const auto clip = !overrideClip.empty() ? definition.clips.find(overrideClip) :
        object.animation ? definition.clips.find(object.animation->clip) : definition.clips.end();
    return clip == definition.clips.end() ? definition.clips.find(definition.defaultClip) : clip;
}
}  // namespace

std::optional<float> viewAngle(const CameraState& camera, Vec3 actor, float yaw) {
    const auto toward = planarTowardCamera(camera, actor);
    if (!toward || !std::isfinite(yaw)) { return std::nullopt; }
    return std::remainder(std::atan2(toward->x, toward->z) - yaw, tau);
}

unsigned selectDirection(float angle, unsigned count, float hysteresis, std::optional<unsigned> previous) {
    if (count <= 1 || !std::isfinite(angle)) { return previous.value_or(0) < count ? previous.value_or(0) : 0; }
    const float sector = tau / static_cast<float>(count);
    if (previous && *previous < count) {
        const float delta = std::remainder(angle - static_cast<float>(*previous) * sector, tau);
        if (std::abs(delta) <= sector * 0.5F + std::clamp(hysteresis, 0.0F, sector * 0.49F)) { return *previous; }
    }
    float wrapped = std::fmod(angle, tau);
    if (wrapped < 0) { wrapped += tau; }
    return static_cast<unsigned>(std::floor(wrapped / sector + 0.5F)) % count;
}

SpritePlane spritePlane(const SpriteInstance& sprite, const CameraState& camera, bool snap) {
    Vec3 right{1, 0, 0}, down{0, 1, 0};
    if (sprite.space == SpriteSpace::world) {
        const auto basis = cameraBasis(camera);
        if (sprite.billboard == Billboard::screenFacing) {
            right = basis.right;
            down = basis.up * -1;
        } else if (sprite.billboard == Billboard::upright) {
            const Vec3 facing{std::sin(sprite.yaw), 0, std::cos(sprite.yaw)};
            right = normalized(cross({0, 1, 0}, planarTowardCamera(camera, sprite.position).value_or(facing)), {1, 0, 0});
            down = {0, -1, 0};
        } else {
            const float yaw = sprite.yaw, pitch = sprite.pitch;
            const Vec3 normal{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
            right = {std::cos(yaw), 0, -std::sin(yaw)};
            down = cross(right, normal);
        }
    }

    const float c = std::cos(sprite.roll), s = std::sin(sprite.roll);
    const auto width = (right * c + down * s) * sprite.size.x;
    const auto height = (down * c - right * s) * sprite.size.y;
    SpritePlane plane{sprite.position - width * sprite.pivot.x - height * sprite.pivot.y, width, height};
    if (sprite.space == SpriteSpace::screen && snap && sprite.roll == 0) {
        const float x = std::round(plane.origin.x), y = std::round(plane.origin.y);
        plane.right.x = std::round(plane.origin.x + width.x) - x;
        plane.down.y = std::round(plane.origin.y + height.y) - y;
        plane.origin = {x, y, 0};
    }
    return plane;
}

Matrix spriteTransform(const SpritePlane& plane) {
    const auto [o, r, d] = plane;
    return {r.x, r.y, r.z, 0, d.x, d.y, d.z, 0, 0, 0, 1, 0, o.x, o.y, o.z, 1};
}

Matrix screenProjection(const PixelSettings& pixels, Viewport viewport, unsigned width, unsigned height) {
    const auto w = static_cast<float>(width), h = static_cast<float>(height);
    return {2 * viewport.width / (w * static_cast<float>(pixels.width)), 0, 0, 0,
        0, 2 * viewport.height / (h * static_cast<float>(pixels.height)), 0, 0, 0, 0, 0, 0,
        2 * viewport.x / w - 1, 2 * viewport.y / h - 1, 0, 1};
}

void SpriteAnimator::reset() noexcept {
    tracks_.clear();
    lastFrame_.reset();
}

const SpriteDefinition* spriteDefinitionFor(const ObjectState& object, std::span<const SpriteBinding> bindings) {
    const auto binding = std::ranges::find_if(bindings, [&](const SpriteBinding& candidate) {
        return candidate.type == object.type && (!candidate.kind || (object.actor && object.actor->kind == *candidate.kind));
    });
    return binding == bindings.end() ? nullptr : binding->definition;
}

void SpriteAnimator::advance(const FrameState& frame, const CameraState& camera, std::span<const SpriteBinding> bindings) {
    advance(frame, camera, [&](const ObjectState& object) {
        return SpriteSelection{spriteDefinitionFor(object, bindings), {}, 0, 1};
    });
}

void SpriteAnimator::advance(const FrameState& frame, const CameraState& camera,
                             const std::function<SpriteSelection(const ObjectState&)>& select) {
    if (lastFrame_ && frame.number < *lastFrame_) { reset(); }
    lastFrame_ = frame.number;
    // Build uniqueness once, including hidden duplicates. Pointers exist only
    // for this immutable frame and are never retained in animation tracks.
    std::unordered_map<ObjectId,const ObjectState*> unique;unique.reserve(frame.objects.size());
    for(const auto &object:frame.objects)if(object.id){auto [entry,inserted]=unique.emplace(*object.id,&object);if(!inserted)entry->second=nullptr;}
    const auto boundObject = [&](ObjectId id) -> const ObjectState* {
        const auto found=unique.find(id);return found!=unique.end()&&found->second&&found->second->visible?found->second:nullptr;
    };
    std::erase_if(tracks_, [&](const auto& entry) { return !boundObject(entry.first); });
    for (const auto& object : frame.objects) {
        if (!object.id || boundObject(*object.id) != &object) { continue; }
        const auto choice = select(object);
        const auto* binding = choice.definition;
        if (!binding) { tracks_.erase(*object.id); continue; }
        const auto& definition = *binding;
        const auto& clip = currentClip(definition, object, choice.clip)->second;
        const auto count = object.animation && object.animation->directions ? object.animation->directions : choice.directions ? choice.directions : static_cast<unsigned>(clip.directions.size());
        auto& track = tracks_[*object.id];
        const bool samePose = track.poseRevision == object.poseRevision;
        const bool carry = samePose && track.definition == &definition && track.clip && track.directionCount == count;
        const auto previous = carry ? std::optional(track.direction) : std::nullopt;
        if (track.clip != &clip || !samePose) {
            track.startTime = frame.simulationSeconds;
            track.clip = &clip;
            track.definition = &definition;
            track.poseRevision = object.poseRevision;
        }
        const auto view = viewAngle(camera, object.transform.position, object.transform.rotation.y+definition.directionOffsetRadians+choice.facingOffset);
        track.directionCount = count;
        track.direction = view ? selectDirection(*view, count,
                                                  definition.hysteresisRadians, previous) : previous.value_or(0);
    }
}

SpriteInstance SpriteAnimator::sample(const ObjectState& object, const SpriteDefinition& definition, const SpriteAtlas& atlas,
                                     TextureId texture, const CameraState& camera, double time, SpriteSelection choice) const {
    const auto& [name, clip] = *currentClip(definition, object, choice.clip);
    const auto tracked = object.id ? tracks_.find(*object.id) : tracks_.end();
    const bool matches = tracked != tracks_.end() && tracked->second.definition == &definition && tracked->second.clip == &clip &&
        tracked->second.poseRevision == object.poseRevision;
    const auto count = object.animation && object.animation->directions ? object.animation->directions : choice.directions ? choice.directions : static_cast<unsigned>(clip.directions.size());
    const auto direction = matches ? tracked->second.direction :
        selectDirection(viewAngle(camera, object.transform.position, object.transform.rotation.y+definition.directionOffsetRadians+choice.facingOffset).value_or(0), count, 0);
    const auto authored = static_cast<unsigned>(clip.directions.size());
    const auto track = ((direction * authored + count / 2) / count) % authored;
    const auto& sequence = clip.directions[track];
    const auto playback = (object.animation && object.animation->observedClock ? object.animation->seconds : matches ? time - tracked->second.startTime :
                                      object.animation ? object.animation->seconds : choice.definition ? time : 0) * choice.rate;
    const auto frame = animationFrame(clip, track, playback, object.animation ? object.animation->loop : std::nullopt);
    SpriteInstance result;
    result.texture = texture;
    result.uv = atlas.uv(frame, sequence.flipX, sequence.flipY);
    result.position = object.transform.position;
    result.size = definition.size;
    result.pivot = definition.pivot;
    result.billboard = definition.billboard;
    result.yaw = object.transform.rotation.y;
    result.pitch = object.transform.rotation.x;
    result.roll = object.transform.rotation.z;
    result.visible = object.visible;
    result.source = object.id;
    result.clip = name;
    result.direction = direction;
    result.directionCount = count;
    result.frame = frame;
    result.animationSeconds=playback;
    double durationMs{};for(const auto& sample:sequence.frames)durationMs+=sample.durationMs;
    result.animationDuration=durationMs/(clip.speed*1000);
    result.animationLoop=object.animation?object.animation->loop.value_or(clip.loop):clip.loop;
    result.animationTerminalFrame=sequence.frames.back().index;
    result.directionHysteresis=definition.hysteresisRadians;
    const auto sized=definition.frameSizing.find(frame);
    const auto* sizing=sized!=definition.frameSizing.end()?&sized->second:definition.sizing?&*definition.sizing:nullptr;
    if(sizing){const auto& rect=atlas.frames.at(frame);sizeSprite(result,*sizing,rect.width,rect.height,sequence.flipX,sequence.flipY,clip.offset);}
    else if(clip.offset!=Vec2{}){SpriteSizing fallback;fallback.logicalSize=fallback.visualSize=definition.size;fallback.pivot=definition.pivot;const auto& rect=atlas.frames.at(frame);sizeSprite(result,fallback,rect.width,rect.height,sequence.flipX,sequence.flipY,clip.offset);}
    return result;
}

}  // namespace mrr
