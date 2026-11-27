// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Environment.hpp>
#include <ModernRetro3dRenderer/Graphics3D.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace mrr {
namespace {
bool range(float v, float lo, float hi) { return std::isfinite(v) && v >= lo && v <= hi; }
bool vectorRange(Vec3 v, float lo, float hi) {
    return range(v.x, lo, hi) && range(v.y, lo, hi) && range(v.z, lo, hi);
}
} // namespace
void validateEnvironment(const EnvironmentMaterial &e) {
    if (unsigned(e.surface) > unsigned(EnvironmentSurface::ice) || !range(e.waveAmplitude, 0, 2) ||
        !range(e.waveFrequency, .01F, 20) || !range(e.waveSpeed, 0, 10) || !range(e.refraction, 0, .1F) ||
        !range(e.reflection, 0, 2) || !range(e.wind, 0, 2) || !range(e.wetness, 0, 1) ||
        !range(e.phase, -10000, 10000))
        throw std::invalid_argument("Invalid environment material");
}
void validateEnvironment(const EnvironmentRenderState &a) {
    if (!a.enabled)
        return;
    if (a.skyMode > 1 || !std::isfinite(a.seconds) || a.seconds < 0 || !vectorRange(a.zenith, 0, 8) ||
        !vectorRange(a.horizon, 0, 8) || !vectorRange(a.sunDirection, -1, 1) ||
        !vectorRange(a.moonDirection, -1, 1) || dot(a.sunDirection, a.sunDirection) < 1e-8F ||
        dot(a.moonDirection, a.moonDirection) < 1e-8F || !range(a.sunIntensity, 0, 20) ||
        !range(a.moonIntensity, 0, 4) || !range(a.stars, 0, 1) || !range(a.clouds, 0, 1) ||
        !range(a.cloudScale, .01F, 20) || !range(a.haze, 0, 1) || !vectorRange(a.windDirection, -1, 1) ||
        !range(a.windSpeed, 0, 50) || !range(a.gust, 0, 20) || !range(a.turbulence, 0, 10) ||
        !range(a.snowCover, 0, 1) || !range(a.lightning, 0, .5F) || !vectorRange(a.underwaterColor, 0, 8) ||
        !range(a.underwaterDensity, 0, 2) || !range(a.distortion, 0, .05F) || !range(a.caustics, 0, 1) ||
        !range(a.heightFog, 0, 1) || !range(a.fogHeight, -10000, 10000))
        throw std::invalid_argument("Invalid environment atmosphere");
}
} // namespace mrr
namespace mrr::environment {
namespace {
bool valid(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool matches(const Rule &rule, const Context &context, Confidence &confidence) {
    confidence = Confidence::authored;
    for (const auto &condition : rule.conditions) {
        const auto found = context.values.find(condition.field);
        if (found == context.values.end() || !found->second.value ||
            found->second.confidence < condition.minimumConfidence ||
            *found->second.value < condition.minimum || *found->second.value > condition.maximum)
            return false;
        confidence = std::min(confidence, found->second.confidence);
    }
    if (rule.region) {
        const auto &point = rule.region->target == "camera" ? context.camera : context.player;
        if (!context.worldAvailable || !point || context.positionConfidence < Confidence::authored ||
            !rule.region->contains(*point))
            return false;
        // Region bounds are authored, even when the measured position is verified.
        confidence = std::min(confidence, Confidence::authored);
    }
    if (rule.tier == Tier::verifiedGame) {
        if (rule.conditions.empty() || rule.region || rule.evidence.empty())
            return false;
        for (const auto &condition : rule.conditions)
            if (context.values.at(condition.field).confidence != Confidence::verified)
                return false;
        confidence = Confidence::verified;
    }
    if (rule.tier == Tier::inferred)
        confidence = Confidence::inferred;
    return true;
}
float blend(float a, float b, float t) { return a + (b - a) * t; }
Vec3 blend(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
Vec3 direction(Vec3 a, Vec3 b, float t) {
    a = a * (1 / std::sqrt(dot(a, a)));
    b = b * (1 / std::sqrt(dot(b, b)));
    const auto cosine = std::clamp(dot(a, b), -1.F, 1.F);
    if (cosine > .9995F) {
        auto v = blend(a, b, t);
        return v * (1 / std::sqrt(dot(v, v)));
    }
    if (cosine < -.9995F) {
        auto tangent = cross(a, std::abs(a.x) < .9F ? Vec3{1, 0, 0} : Vec3{0, 1, 0});
        tangent = tangent * (1 / std::sqrt(dot(tangent, tangent)));
        return a * std::cos(3.14159265F * t) + tangent * std::sin(3.14159265F * t);
    }
    const auto angle = std::acos(cosine);
    return (a * std::sin((1 - t) * angle) + b * std::sin(t * angle)) * (1 / std::sin(angle));
}
} // namespace
bool Region::contains(Vec3 p) const noexcept {
    return valid(p) && p.x >= bounds.min.x && p.x <= bounds.max.x && p.y >= bounds.min.y &&
           p.y <= bounds.max.y && p.z >= bounds.min.z && p.z <= bounds.max.z;
}
Resolution resolve(const Profile &p, const Context &context, std::optional<std::string_view> user) {
    Resolution result;
    const auto safe = p.states.find(p.safeState);
    if (safe != p.states.end())
        result.settings = &safe->second;
    result.diagnostic = "safe default: no qualified rule";
    if (!context.sourceAvailable) {
        result.diagnostic = "source frame unavailable";
        return result;
    }
    auto consider = [&](Tier tier) {
        const Rule *best = nullptr;
        Confidence confidence = Confidence::unknown;
        bool conflict = false;
        for (const auto &rule : p.rules) {
            if (rule.tier != tier || (tier == Tier::inferred && !p.allowInferred))
                continue;
            Confidence candidate;
            if (!p.states.contains(rule.state) || !matches(rule, context, candidate))
                continue;
            if (!best || rule.priority > best->priority) {
                best = &rule;
                confidence = candidate;
                conflict = false;
            } else if (rule.priority == best->priority) {
                if (rule.state != best->state)
                    conflict = true;
                else if (rule.id < best->id) {
                    best = &rule;
                    confidence = candidate;
                }
            }
        }
        if (!best)
            return false;
        if (conflict) {
            result.conflict = true;
            result.diagnostic = "conflicting rules at equal priority; safe default";
            return true;
        }
        result.rule = best;
        result.settings = &p.states.at(best->state);
        result.confidence = confidence;
        result.diagnostic = "matched " + best->id + ": " + best->evidence;
        return true;
    };
    if (consider(Tier::verifiedGame))
        return result;
    if (user) {
        const auto found = p.states.find(*user);
        if (found != p.states.end()) {
            result.settings = &found->second;
            result.confidence = Confidence::authored;
            result.diagnostic = "explicit user override";
        } else
            result.diagnostic = "unknown user override; safe default";
        return result;
    }
    if (consider(Tier::user) || consider(Tier::pack) || consider(Tier::inferred) || consider(Tier::safe))
        return result;
    return result;
}
Settings interpolate(const Settings &a, const Settings &b, float t) {
    t = std::clamp(t, 0.F, 1.F);
    auto out = b;
    auto &x = out.atmosphere;
    const auto &y = a.atmosphere;
    const auto &z = b.atmosphere;
#define MRR_ENV_SCALAR(member) out.member = blend(a.member, b.member, t)
    MRR_ENV_SCALAR(exposure);
    MRR_ENV_SCALAR(fogDensity);
    MRR_ENV_SCALAR(fogStart);
    MRR_ENV_SCALAR(lightIntensity);
    MRR_ENV_SCALAR(intensity);
    MRR_ENV_SCALAR(wetness);
    MRR_ENV_SCALAR(snowCover);
    MRR_ENV_SCALAR(wind.speed);
    MRR_ENV_SCALAR(wind.gust);
    MRR_ENV_SCALAR(wind.turbulence);
    MRR_ENV_SCALAR(audio.gain);
    MRR_ENV_SCALAR(audio.lowpass);
    MRR_ENV_SCALAR(audio.reverb);
    MRR_ENV_SCALAR(fogColor);
    MRR_ENV_SCALAR(lightColor);
    MRR_ENV_SCALAR(ambient);
    MRR_ENV_SCALAR(wind.direction);
#undef MRR_ENV_SCALAR
#define MRR_ENV_ATMOS(member) x.member = blend(y.member, z.member, t)
    MRR_ENV_ATMOS(zenith);
    MRR_ENV_ATMOS(horizon);
    MRR_ENV_ATMOS(sunDirection);
    MRR_ENV_ATMOS(moonDirection);
    MRR_ENV_ATMOS(sunIntensity);
    MRR_ENV_ATMOS(moonIntensity);
    MRR_ENV_ATMOS(stars);
    MRR_ENV_ATMOS(clouds);
    MRR_ENV_ATMOS(cloudScale);
    MRR_ENV_ATMOS(haze);
    MRR_ENV_ATMOS(underwaterColor);
    MRR_ENV_ATMOS(underwaterDensity);
    MRR_ENV_ATMOS(distortion);
    MRR_ENV_ATMOS(caustics);
    MRR_ENV_ATMOS(heightFog);
    MRR_ENV_ATMOS(fogHeight);
#undef MRR_ENV_ATMOS
    x.sunDirection = direction(y.sunDirection, z.sunDirection, t);
    x.moonDirection = direction(y.moonDirection, z.moonDirection, t);
    return out;
}
Context observe(const IEmulatorBackend &core, const FrameState *frame, std::string_view decoder,
                const Profile &p, std::uint64_t generation) {
    Context c;
    c.generation = generation;
    c.decoder = decoder;
    const auto info = core.systemInformation();
    c.rateNumerator = info.frameRateNumerator;
    c.rateDenominator = info.frameRateDenominator;
    const auto number = core.frameNumber();
    const auto *actual = std::get_if<std::uint64_t>(&number);
    c.sourceAvailable = actual && c.rateNumerator && c.rateDenominator;
    if (!c.sourceAvailable)
        return c;
    c.frame = *actual;
    bool guard = true;
    if (!p.guard.empty()) {
        std::vector<std::byte> bytes(p.guard.size());
        guard =
            std::holds_alternative<std::monostate>(core.readMemory(p.guardRegion, p.guardOffset, bytes)) &&
            bytes == p.guard;
    }
    c.sourceAvailable = guard;
    for (const auto &field : p.fields) {
        Scalar s;
        s.evidence = field.source.evidence;
        const auto &f = field.source;
        if (guard && (f.width == 1 || f.width == 2 || f.width == 4)) {
            std::array<std::byte, 4> bytes{};
            if (std::holds_alternative<std::monostate>(
                    core.readMemory(f.region, f.offset, std::span(bytes).first(f.width)))) {
                std::uint32_t value = 0;
                for (unsigned i = 0; i < f.width; ++i)
                    value |= std::to_integer<std::uint32_t>(bytes[i])
                             << ((f.bigEndian ? f.width - 1 - i : i) * 8);
                s.value = value;
                s.confidence =
                    f.verified && !f.evidence.empty() ? Confidence::verified : Confidence::inferred;
            }
        }
        c.values.emplace(field.id, std::move(s));
    }
    const bool bound = guard && frame && !p.frameDecoder.empty() && p.frameDecoder == decoder &&
                       frame->sourceFrame && *frame->sourceFrame == c.frame;
    if (bound) {
        c.sceneId = frame->sceneId;
        // A selected model or source-screen geometry does not establish a game-world context.
        const bool verifiedGeometry = frame->geometry &&
                                      frame->geometry->confidence == GraphicsConfidence::verified &&
                                      frame->geometry->camera && frame->geometry->sourceFrame == c.frame;
        const bool authoredWorld = !frame->geometry && frame->world;
        c.worldAvailable = !p.worldEvidence.empty() && frame->camera && (verifiedGeometry || authoredWorld);
        if (c.worldAvailable) {
            c.camera = verifiedGeometry ? frame->geometry->camera->eye : frame->camera->eye;
            c.positionConfidence = verifiedGeometry ? Confidence::verified : Confidence::authored;
            c.eventConfidence = c.positionConfidence;
            if (frame->player && frame->player->object)
                for (const auto &object : frame->objects)
                    if (object.id == frame->player->object && valid(object.transform.position))
                        c.player = object.transform.position;
            c.events = frame->events;
            if (frame->world)
                c.terrain = frame->world->terrain;
        }
    }
    return c;
}
void Controller::activate(std::shared_ptr<const Profile> p, const audio::Binding &binding) {
    if (!p || p->binding != binding || !p->states.contains(p->safeState))
        throw std::runtime_error("Environment binding/safe state mismatch");
    profile_ = std::move(p);
    override_.reset();
    reset();
}
void Controller::clear() {
    profile_.reset();
    override_.reset();
    reset();
}
void Controller::reset() {
    auto epoch = state_.epoch + 1;
    state_ = {};
    state_.context.sourceAvailable = false;
    state_.epoch = epoch;
    frame_.reset();
    scene_.reset();
    confirmations_ = 0;
    duration_ = 0;
    start_ = 0;
    lightningSlot_.reset();
    lightningTrigger_.reset();
    if (profile_) {
        state_.presentation = profile_->states.at(profile_->safeState);
        state_.active = profile_->safeState;
    }
}
void Controller::userOverride(std::optional<std::string> value) {
    if (value != override_) {
        override_ = std::move(value);
        overrideDirty_ = true;
    }
}
const State &Controller::advance(Context context) {
    const auto previousSeconds = state_.seconds;
    state_.changed = false;
    state_.discontinuity = false;
    state_.lightningEvent.reset();
    if (!profile_ || !profile_->enabled) {
        state_.enabled = false;
        return state_;
    }
    const bool first = !frame_;
    const bool discontinuity = !first && (context.generation != generation_ || context.frame < *frame_ ||
                                          context.sceneId != scene_ || !context.sourceAvailable ||
                                          context.rateNumerator != state_.context.rateNumerator ||
                                          context.rateDenominator != state_.context.rateDenominator);
    const bool newFrame = first || context.frame != *frame_ || discontinuity;
    if (discontinuity) {
        ++state_.epoch;
        state_.seconds = 0;
        state_.pending.clear();
        state_.active.clear();
        confirmations_ = 0;
        duration_ = 0;
        lightningSlot_.reset();
        lightningTrigger_.reset();
        state_.discontinuity = true;
    }
    if (!first && !discontinuity && !context.paused && context.rateNumerator && context.rateDenominator)
        state_.seconds += double(context.frame - *frame_) * context.rateDenominator / context.rateNumerator;
    frame_ = context.frame;
    generation_ = context.generation;
    scene_ = context.sceneId;
    state_.context = std::move(context);
    auto resolution = resolve(*profile_, state_.context,
                              override_ ? std::optional<std::string_view>(*override_) : std::nullopt);
    state_.diagnostic = resolution.diagnostic;
    state_.confidence = resolution.confidence;
    state_.enabled = resolution.settings && state_.context.sourceAvailable;
    if (!resolution.settings)
        return state_;
    const auto &target = *resolution.settings;
    if (state_.pending != target.id) {
        state_.pending = target.id;
        confirmations_ = (newFrame || (overrideDirty_ && !resolution.rule)) ? 1U : 0U;
    } else if (newFrame && confirmations_ < 0xffffffffU)
        ++confirmations_;
    overrideDirty_ = false;
    const unsigned required = resolution.rule ? resolution.rule->confirmationFrames : 1;
    // Evaluate the interrupted transition at this source frame before taking a new snapshot.
    if (const auto old = profile_->states.find(state_.active); old != profile_->states.end()) {
        auto t = duration_ <= 0 || curve_ == Curve::immediate
                     ? 1.F
                     : float(std::clamp((state_.seconds - start_) / duration_, 0., 1.));
        if (curve_ == Curve::smooth)
            t = t * t * (3 - 2 * t);
        state_.presentation = interpolate(from_, old->second, t);
    }
    if (confirmations_ >= required && state_.active != target.id) {
        from_ = state_.presentation;
        state_.active = target.id;
        state_.rule = resolution.rule ? resolution.rule->id : "";
        start_ = state_.seconds;
        duration_ = resolution.rule ? resolution.rule->duration : 0;
        curve_ = resolution.rule ? resolution.rule->curve : Curve::immediate;
        if (first || discontinuity)
            duration_ = 0;
        state_.changed = true;
        state_.event = ++events_;
    }
    const auto active = profile_->states.find(state_.active);
    if (active != profile_->states.end()) {
        const auto raw = duration_ <= 0 || curve_ == Curve::immediate
                             ? 1.F
                             : float(std::clamp((state_.seconds - start_) / duration_, 0., 1.));
        const auto t = curve_ == Curve::smooth ? raw * raw * (3 - 2 * raw) : raw;
        state_.presentation = interpolate(from_, active->second, t);
        state_.transition = raw;
    }
    auto &s = state_.presentation;
    state_.underwater = s.atmosphere.underwater;
    state_.enabled = state_.enabled && s.enabled;
    if (state_.context.worldAvailable && state_.context.camera)
        for (const auto &water : s.waters)
            if (water.region.contains(*state_.context.camera) && state_.context.camera->y < water.height)
                state_.underwater = true;
    const float immersionTarget = state_.underwater ? 1.F : 0.F;
    if (first || discontinuity || (state_.changed && !resolution.rule))
        state_.immersion = immersionTarget;
    else {
        const float step = float(std::max(0., state_.seconds - previousSeconds) / .35);
        state_.immersion += std::clamp(immersionTarget - state_.immersion, -step, step);
    }
    s.atmosphere.underwater = state_.immersion > 0;
    s.atmosphere.underwaterDensity *= state_.immersion;
    s.atmosphere.distortion *= state_.immersion;
    s.atmosphere.caustics *= state_.immersion;
    s.atmosphere.enabled = state_.enabled;
    s.atmosphere.seconds = state_.seconds;
    s.atmosphere.windDirection = s.wind.direction;
    s.atmosphere.windSpeed = s.wind.speed;
    s.atmosphere.gust = s.wind.gust;
    s.atmosphere.turbulence = s.wind.turbulence;
    s.atmosphere.windSeed = s.wind.seed;
    s.atmosphere.snowCover = s.snowCover;
    s.atmosphere.lightning = 0;
    if (s.lightning && s.weather == Weather::storm && s.intensity > 0 && s.lightningPeriod >= 1) {
        const auto slot = std::uint64_t(state_.seconds / s.lightningPeriod);
        const auto phase = std::fmod(state_.seconds, s.lightningPeriod);
        if (!lightningSlot_ || *lightningSlot_ != slot) {
            // Entering a storm or recovering establishes a slot; only a current visible flash emits thunder.
            if (lightningSlot_ && slot > *lightningSlot_ && phase < .12 && slot > 0 && !first &&
                !discontinuity && !state_.context.paused && !state_.context.fastForward) {
                state_.lightningEvent = ++events_;
                lightningTrigger_ = slot;
            }
            lightningSlot_ = slot;
        }
        if (state_.context.fastForward)
            lightningTrigger_.reset();
        if (phase < .12 && lightningTrigger_ && *lightningTrigger_ == slot)
            s.atmosphere.lightning = (s.reducedFlashes ? .06F : .5F) * s.intensity * float(1 - phase / .12);
    } else {
        lightningSlot_.reset();
        lightningTrigger_.reset();
    }
    return state_;
}
Vec3 windAt(const Wind &w, Vec3 p, double seconds) {
    const auto length = std::sqrt(dot(w.direction, w.direction));
    const auto direction = length > 1e-6F ? w.direction * (1.F / length) : Vec3{};
    seconds = std::fmod(seconds, 4096.);
    const double phase = double(w.seed & 65535U) * .713 + p.x * .17 + p.z * .23;
    const float speed = w.speed + w.gust * float(.5 + .5 * std::sin(seconds * .73 + phase));
    const float noise =
        w.turbulence * float(std::sin(seconds * 1.37 + phase) * std::sin(seconds * .41 + p.y));
    return direction * speed + Vec3{noise, 0, -noise};
}
} // namespace mrr::environment
