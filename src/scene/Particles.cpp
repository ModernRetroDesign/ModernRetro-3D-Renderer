// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Particles.hpp>
#include <ModernRetro3dRenderer/Renderer.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace mrr {
RgbaImage particleImage() {
    RgbaImage image{32, 32, std::vector<std::uint8_t>(32 * 32 * 4, 255)};
    for (unsigned y = 0; y < 32; ++y) {
        for (unsigned x = 0; x < 32; ++x) {
            const float dx = (x + .5F) / 16 - 1, dy = (y + .5F) / 16 - 1;
            const float alpha = std::max(0.F, 1 - dx * dx - dy * dy);
            image.rgba[(y * 32 + x) * 4 + 3] = static_cast<std::uint8_t>(alpha * alpha * 255);
        }
    }
    return image;
}
ParticleEmitter particlePreset(ParticleEffect effect) {
    ParticleEmitter out;
    out.effect = effect;
    switch (effect) {
    case ParticleEffect::sparks:
        out.color = {1, .5F, .08F};
        out.speed = 5;
        out.size = .06F;
        break;
    case ParticleEffect::smoke:
        out.color = {.25F, .3F, .35F};
        out.lifetime = 2;
        out.speed = 1;
        out.size = .4F;
        out.acceleration = {0, .3F, 0};
        break;
    case ParticleEffect::fire:
        out.color = {1, .2F, .02F};
        out.lifetime = 1.2F;
        out.speed = 2;
        out.size = .25F;
        out.acceleration = {0, 1, 0};
        break;
    case ParticleEffect::dust:
        out.color = {.45F, .35F, .22F};
        out.lifetime = 1.3F;
        out.speed = 1;
        out.size = .2F;
        out.acceleration = {0, -.2F, 0};
        break;
    case ParticleEffect::explosion:
        out.color = {1, .25F, .02F};
        out.count = 64;
        out.speed = 5;
        out.size = .25F;
        break;
    case ParticleEffect::energy:
        out.color = {.05F, .45F, 1};
        out.count = 12;
        out.speed = 2;
        out.size = .12F;
        out.acceleration = {};
        break;
    case ParticleEffect::impact:
        out.color = {1, .8F, .4F};
        out.count = 16;
        out.lifetime = .3F;
        out.size = .2F;
        break;
    case ParticleEffect::pickup:
        out.color = {.15F, 1, .7F};
        out.lifetime = 1;
        out.speed = 2;
        out.acceleration = {0, 1, 0};
        break;
    default:
        throw std::invalid_argument("Unknown particle effect");
    }
    return out;
}
void ParticleSystem::reset() noexcept {
    bursts_.clear();
    lastEvent_ = lastFrame_ = 0;
    time_ = 0;
}
bool ParticleSystem::emit(std::uint64_t event, Vec3 position, double time, const ParticleEmitter &emitter) {
    if (!event || event <= lastEvent_) {
        return false;
    }
    const auto valid = [](Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); };
    if (static_cast<unsigned>(emitter.effect) > 7 || !valid(position) || !valid(emitter.acceleration) ||
        !valid(emitter.velocity) || !valid(emitter.color) || !std::isfinite(emitter.rotation) ||
        !std::isfinite(time) || !std::isfinite(emitter.lifetime) || emitter.lifetime <= 0 ||
        emitter.lifetime > 20 || emitter.count > 256 || !std::isfinite(emitter.speed) || emitter.speed < 0 ||
        emitter.speed > 100 || !std::isfinite(emitter.size) || emitter.size <= 0 || emitter.size > 10) {
        throw std::invalid_argument("Invalid particle emitter");
    }
    lastEvent_ = event;
    if (bursts_.size() == 128) {
        bursts_.pop_front();
    }
    bursts_.push_back({event, position, time, emitter});
    return true;
}
void ParticleSystem::observe(const FrameState &frame) {
    if (frame.number < lastFrame_ || frame.simulationSeconds < time_) {
        reset();
    }
    lastFrame_ = frame.number;
    time_ = frame.simulationSeconds;
    std::erase_if(bursts_, [&](const Burst &b) { return time_ - b.time >= b.emitter.lifetime; });
    for (const auto &event : frame.events) {
        auto emitter = particlePreset(ParticleEffect::impact);
        if (event.type == GameplayEventType::collectiblePickedUp) {
            emitter = particlePreset(ParticleEffect::pickup);
        } else if (event.type == GameplayEventType::death) {
            emitter = particlePreset(ParticleEffect::explosion);
        }
        emit(event.id, event.position, time_, emitter);
    }
}
void ParticleSystem::append(RenderScene &scene, TextureId texture, unsigned budget) const {
    unsigned count{};
    for (const auto &burst : bursts_) {
        const auto &e = burst.emitter;
        const auto elapsed = static_cast<float>(scene.presentationSeconds - burst.time);
        if (elapsed < 0 || elapsed >= e.lifetime) {
            continue;
        }
        const float t = elapsed / e.lifetime;
        for (unsigned i = 0; i < e.count && count < budget; ++i, ++count) {
            const float seed =
                static_cast<float>((burst.id * 1664525ULL + i * 1013904223ULL) & 65535) / 65535;
            const float angle = seed * 6.2831853F;
            const bool rising = e.effect == ParticleEffect::smoke || e.effect == ParticleEffect::fire;
            Vec3 velocity{std::cos(angle) * e.speed * (rising ? .2F : 1),
                          rising ? e.speed : (.25F + .75F * float(i % 7) / 6) * e.speed,
                          std::sin(angle) * e.speed * (rising ? .2F : 1)};
            velocity = velocity + e.velocity;
            SpriteInstance particle;
            particle.particle = true;
            particle.texture = texture;
            particle.billboard = Billboard::screenFacing;
            particle.pivot = {.5F, .5F};
            particle.position =
                burst.position + velocity * elapsed + e.acceleration * (.5F * elapsed * elapsed);
            particle.size = {e.size * (rising ? 1 + 2 * t : 1 - .5F * t),
                             e.size * (rising ? 1 + 2 * t : 1 - .5F * t)};
            particle.roll = e.rotation + angle + elapsed;
            particle.tint = {e.color.x, e.color.y, e.color.z, (1 - t) * (rising ? .45F : 1)};
            particle.style.blend = SpriteBlend::alpha;
            particle.style.depthWrite = false;
            particle.style.lighting = e.effect == ParticleEffect::smoke || e.effect == ParticleEffect::dust
                                          ? SpriteLighting::ambient
                                          : SpriteLighting::emissive;
            particle.style.emission = 3;
            scene.sprites.push_back(particle);
        }
    }
}
} // namespace mrr
