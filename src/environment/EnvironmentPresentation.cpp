// SPDX-License-Identifier: MIT
#include <ModernRetro3dRenderer/Environment.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace mrr::environment {
namespace {
float random(std::uint32_t seed, unsigned i, unsigned lane) {
    std::uint32_t n = seed + i * 0x9e3779b9U + lane * 0x85ebca6bU;
    n ^= n >> 16;
    n *= 0x7feb352dU;
    n ^= n >> 15;
    n *= 0x846ca68bU;
    n ^= n >> 16;
    return float(n >> 8) / 16777216.F;
}
float fract(double v) { return float(v - std::floor(v)); }
Vec3 placement(const Region &r, std::uint32_t seed, unsigned i) {
    const auto a = r.bounds.min, b = r.bounds.max;
    return {a.x + (b.x - a.x) * random(seed, i, 0), a.y + (b.y - a.y) * random(seed, i, 1),
            a.z + (b.z - a.z) * random(seed, i, 2)};
}
std::string_view eventName(GameplayEventType type) {
    constexpr std::array names{"collectible", "health", "melee", "projectile", "damage",
                               "death",       "switch", "gate",  "checkpoint", "respawn"};
    auto i = unsigned(type);
    return i < names.size() ? names[i] : "";
}
} // namespace
void Decals::observe(const State &state) {
    if (state.discontinuity || (initialized_ && (state.epoch != epoch_ || state.context.frame < frame_)))
        clear();
    if (!state.enabled || !state.context.worldAvailable) {
        clear();
        return;
    }
    if (initialized_ && frame_ == state.context.frame)
        return;
    const bool prime = !initialized_ || state.discontinuity;
    initialized_ = true;
    frame_ = state.context.frame;
    epoch_ = state.epoch;
    if (prime) {
        for (const auto &event : state.context.events)
            if (event.id && seen_.insert(event.id).second) {
                order_.push_back(event.id);
                if (order_.size() > 1024) {
                    seen_.erase(order_.front());
                    order_.pop_front();
                }
            }
        return;
    }
    std::erase_if(decals_, [&](const Decal &d) {
        return state.seconds < d.begin || state.seconds - d.begin >= d.lifetime;
    });
    const auto budget = std::min(256U, state.presentation.decalBudget);
    while (decals_.size() > budget)
        decals_.pop_front();
    for (const auto &event : state.context.events) {
        if (!event.id || seen_.contains(event.id))
            continue;
        seen_.insert(event.id);
        order_.push_back(event.id);
        if (order_.size() > 1024) {
            seen_.erase(order_.front());
            order_.pop_front();
        }
        for (const auto &rule : state.presentation.decals) {
            if (!budget || state.context.eventConfidence != Confidence::verified || !rule.verified ||
                rule.evidence.empty() || rule.event != eventName(event.type) || !state.context.terrain)
                continue;
            // Only observed horizontal terrain tops are supported. No collision ray or impact is invented.
            std::optional<float> height;
            for (const auto &solid : *state.context.terrain) {
                const auto &b = solid.bounds;
                const auto p = event.position;
                if (p.x >= b.min.x && p.x <= b.max.x && p.z >= b.min.z && p.z <= b.max.z &&
                    b.max.y <= p.y + .05F && p.y - b.max.y <= 2 && (!height || b.max.y > *height))
                    height = b.max.y;
            }
            if (!height)
                continue;
            if (decals_.size() == budget)
                decals_.pop_front();
            decals_.push_back({event.id,
                               {event.position.x, *height, event.position.z},
                               {0, 1, 0},
                               rule.color,
                               rule.size,
                               rule.opacity,
                               rule.bias,
                               state.seconds,
                               rule.lifetime});
        }
    }
}
Statistics append(RenderScene &scene, const State &state, const Resources &resources, const Decals &decals,
                  Quality quality, bool debug) {
    const auto begin = std::chrono::steady_clock::now();
    Statistics stats;
    if (!state.enabled)
        return stats;
    const auto &s = state.presentation;
    const bool world = s.space == Space::world;
    if (world && (!state.context.worldAvailable || scene.preserveMeshOrder)) {
        stats.worldFallback = true;
        return stats;
    }
    scene.atmosphere = s.atmosphere;
    scene.atmosphere.enabled = true;
    scene.presentationSeconds = state.seconds;
    scene.graphics.enabled = true;
    scene.graphics.exposure = s.exposure;
    scene.graphics.fogDensity = s.fogDensity;
    scene.graphics.fogStart = s.fogStart;
    scene.graphics.fogColor = s.fogColor;
    scene.graphics.ambient = s.ambient;
    scene.graphics.particleBudget = std::min(scene.graphics.particleBudget, s.particleBudget);
    if (resources.sky && !s.skyAsset.empty())
        scene.environment = resources.sky;
    Light sun;
    sun.shadow = true;
    sun.direction = s.atmosphere.sunDirection * -1;
    sun.color = s.lightColor;
    sun.intensity = s.lightIntensity;
    if (scene.lights.empty())
        scene.lights.push_back(sun);
    else {
        auto found = std::find_if(scene.lights.begin(), scene.lights.end(),
                                  [](const Light &l) { return l.type == LightType::directional; });
        if (found == scene.lights.end())
            scene.lights.push_back(sun);
        else
            *found = sun;
    }
    const auto length = std::sqrt(dot(s.wind.direction, s.wind.direction));
    scene.atmosphere.windDirection = length > 1e-6F ? s.wind.direction * (1 / length) : Vec3{};
    if (world) {
        for (auto &mesh : scene.meshes)
            for (const auto &override : s.materials) {
                if (!mesh.source || std::find(override.sources.begin(), override.sources.end(),
                                              *mesh.source) == override.sources.end())
                    continue;
                auto &m = mesh.material;
                m.environment = override.environment;
                m.environment.weatherResponsive = true;
                m.environment.wetness = std::max(m.environment.wetness, s.wetness);
                if (override.roughness >= 0)
                    m.roughness = override.roughness;
                if (override.metallic >= 0)
                    m.metallic = override.metallic;
                if (override.opacity >= 0) {
                    m.opacity = override.opacity;
                    m.alpha = m.opacity < 1 ? Material::Alpha::blend : m.alpha;
                }
                if (override.emission >= 0)
                    m.emission = override.emission;
                m.color = {std::min(8.F, m.color.x * override.tint.x),
                           std::min(8.F, m.color.y * override.tint.y),
                           std::min(8.F, m.color.z * override.tint.z)};
                m.uvOffset.x = fract(m.uvOffset.x + override.scroll.x * state.seconds);
                m.uvOffset.y = fract(m.uvOffset.y + override.scroll.y * state.seconds);
            }
        if (resources.plane)
            for (const auto &water : s.waters) {
                const auto &b = water.region.bounds;
                Material m{water.color};
                m.roughness = .1F;
                m.opacity = water.opacity;
                m.alpha = Material::Alpha::blend;
                m.castShadow = false;
                m.environment = {EnvironmentSurface::water, water.amplitude, water.frequency, water.speed,
                                 water.refraction,          water.reflection};
                m.environment.shoreline = water.shoreline;
                scene.meshes.push_back({Primitive::box,
                                        {{(b.min.x + b.max.x) * .5F, water.height, (b.min.z + b.max.z) * .5F},
                                         {},
                                         {b.max.x - b.min.x, 1, b.max.z - b.min.z}},
                                        m,
                                        {},
                                        resources.plane});
                ++stats.water;
            }
        const unsigned level = std::min(unsigned(quality), 3U);
        const auto foliageBudget = std::min(s.foliageBudget, std::array{64U, 256U, 1024U, 4096U}[level]);
        if (resources.foliage)
            for (const auto &patch : s.foliage)
                for (unsigned i = 0; i < patch.count; ++i) {
                    if (stats.foliage >= foliageBudget) {
                        stats.dropped += patch.count - i;
                        break;
                    }
                    Vec3 p = placement(patch.region, patch.seed, i);
                    p.y = patch.region.bounds.min.y;
                    if (state.context.player) {
                        auto d = p - *state.context.player;
                        if (d.x * d.x + d.z * d.z < patch.visibilityRadius * patch.visibilityRadius) {
                            ++stats.dropped;
                            continue;
                        }
                    }
                    const auto distance = p - scene.camera.eye;
                    const auto range = std::array{20.F, 35.F, 60.F, 100.F}[level];
                    if (dot(distance, distance) > range * range) {
                        ++stats.dropped;
                        continue;
                    }
                    SpriteInstance plant;
                    plant.texture = resources.foliage;
                    plant.position = p;
                    plant.size = {patch.scale, patch.scale * (1.2F + random(patch.seed, i, 3))};
                    plant.style.lighting = SpriteLighting::directional;
                    plant.style.shadow = SpriteShadow::billboard;
                    plant.style.filter = SpriteFilter::linear;
                    if (patch.opacity < 1) {
                        plant.style.blend = SpriteBlend::alpha;
                        plant.style.depthWrite = false;
                        plant.style.alphaCutoff = 0;
                    }
                    plant.tint = {patch.color.x, patch.color.y, patch.color.z, patch.opacity};
                    plant.environment.surface = EnvironmentSurface::foliage;
                    plant.environment.wind = patch.wind;
                    plant.environment.phase = random(patch.seed, i, 4) * 6.28F;
                    scene.sprites.push_back(plant);
                    ++stats.foliage;
                }
        if (resources.decal)
            for (const auto &decal : decals.items()) {
                if (stats.decals >= s.decalBudget)
                    break;
                SpriteInstance sprite;
                sprite.texture = resources.decal;
                sprite.position = decal.position + decal.normal * decal.bias;
                sprite.size = {decal.size, decal.size};
                sprite.pivot = {.5F, .5F};
                sprite.billboard = Billboard::fixed;
                sprite.pitch = std::numbers::pi_v<float> / 2;
                sprite.style.blend = SpriteBlend::alpha;
                sprite.style.depthWrite = false;
                sprite.style.lighting = SpriteLighting::directional;
                const auto fade =
                    float(std::clamp(1 - (state.seconds - decal.begin) / decal.lifetime, 0., 1.));
                sprite.tint = {decal.color.x, decal.color.y, decal.color.z, decal.opacity * fade};
                scene.sprites.push_back(sprite);
                ++stats.decals;
            }
    }
    const unsigned level = std::min(unsigned(quality), 3U);
    const auto existing = unsigned(
        std::count_if(scene.sprites.begin(), scene.sprites.end(), [](const auto &p) { return p.particle; }));
    const auto limit =
        std::min({s.particleBudget, scene.graphics.particleBudget, std::array{32U, 128U, 256U, 512U}[level]});
    const auto budget = existing < limit ? limit - existing : 0;
    const bool bubbles = state.underwater;
    const bool precipitation = s.weather != Weather::clear && s.intensity > 0;
    if (resources.particle && (bubbles || precipitation)) {
        const auto count = unsigned(float(budget) * (bubbles ? .4F : s.intensity));
        const auto extent = s.emission.bounds.max - s.emission.bounds.min;
        const auto anchor = world ? state.context.camera.value_or(scene.camera.eye) : Vec3{};
        for (unsigned i = 0; i < count; ++i) {
            Vec3 p = placement(s.emission, s.wind.seed, i);
            const float speed = bubbles                                                     ? 1.4F
                                : s.weather == Weather::rain || s.weather == Weather::storm ? 12.F
                                                                                            : 1.6F;
            p.y = s.emission.bounds.min.y +
                  extent.y * fract(double(p.y - s.emission.bounds.min.y) / std::max(.01F, extent.y) +
                                   (bubbles ? 1 : -1) * state.seconds * speed / std::max(.01F, extent.y));
            auto wind = windAt(s.wind, p, state.seconds);
            p.x += wind.x * .15F;
            p.z += wind.z * .15F;
            p = p + anchor;
            if (world && std::any_of(s.shelters.begin(), s.shelters.end(),
                                     [&](const Region &r) { return r.contains(p); })) {
                ++stats.dropped;
                continue;
            }
            SpriteInstance particle;
            particle.texture = resources.particle;
            particle.position = p;
            particle.particle = true;
            particle.billboard = Billboard::screenFacing;
            particle.pivot = {.5F, .5F};
            particle.style.blend = SpriteBlend::alpha;
            particle.style.alphaCutoff = 0;
            particle.style.depthWrite = false;
            particle.style.lighting = SpriteLighting::ambient;
            const bool rain = s.weather == Weather::rain || s.weather == Weather::storm;
            particle.size = bubbles ? Vec2{.05F, .05F} : rain ? Vec2{.018F, .32F} : Vec2{.065F, .065F};
            particle.tint = bubbles ? std::array<float, 4>{.45F, .8F, .9F, .35F}
                            : rain  ? std::array<float, 4>{.45F, .6F, .8F, .4F}
                                    : std::array<float, 4>{.85F, .9F, 1, .8F};
            if (!world) {
                particle.space = SpriteSpace::screen;
                particle.style.depthTest = false;
                particle.style.fog = false;
                particle.style.lighting = SpriteLighting::unlit;
                particle.size = rain ? Vec2{1, 8} : Vec2{3, 3};
            }
            scene.sprites.push_back(particle);
            ++stats.precipitation;
        }
    }
    if (debug && world) {
        auto outline = [&](const Region &region, Vec3 color) {
            const auto a = region.bounds.min, b = region.bounds.max;
            Material material{color};
            material.emission = 1;
            material.castShadow = false;
            for (unsigned axis = 0; axis < 3; ++axis)
                for (unsigned edge = 0; edge < 4; ++edge) {
                    Vec3 p{(a.x + b.x) * .5F, (a.y + b.y) * .5F, (a.z + b.z) * .5F},
                        scale{.025F, .025F, .025F};
                    if (axis == 0) {
                        scale.x = b.x - a.x;
                        p.y = edge & 1 ? b.y : a.y;
                        p.z = edge & 2 ? b.z : a.z;
                    }
                    if (axis == 1) {
                        scale.y = b.y - a.y;
                        p.x = edge & 1 ? b.x : a.x;
                        p.z = edge & 2 ? b.z : a.z;
                    }
                    if (axis == 2) {
                        scale.z = b.z - a.z;
                        p.x = edge & 1 ? b.x : a.x;
                        p.y = edge & 2 ? b.y : a.y;
                    }
                    scene.meshes.push_back({Primitive::box, {p, {}, scale}, material, {}});
                }
        };
        for (const auto &water : s.waters)
            outline(water.region, {.05F, .8F, 1});
        for (const auto &patch : s.foliage)
            outline(patch.region, {.1F, 1, .2F});
        for (const auto &shelter : s.shelters)
            outline(shelter, {1, .7F, .1F});
    }
    stats.preparationMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
    return stats;
}
MeshData planeMesh(unsigned subdivisions) {
    if (!subdivisions || subdivisions > 64)
        throw std::runtime_error("Environment plane subdivisions outside 1..64");
    MeshData mesh;
    for (unsigned z = 0; z <= subdivisions; ++z)
        for (unsigned x = 0; x <= subdivisions; ++x) {
            float u = float(x) / subdivisions, v = float(z) / subdivisions;
            mesh.vertices.push_back({{u - .5F, 0, v - .5F}, {0, 1, 0}, {u, v}});
        }
    for (unsigned z = 0; z < subdivisions; ++z)
        for (unsigned x = 0; x < subdivisions; ++x) {
            auto a = std::uint16_t(z * (subdivisions + 1) + x), b = std::uint16_t(a + subdivisions + 1);
            for (auto i : {a, b, std::uint16_t(a + 1), std::uint16_t(a + 1), b, std::uint16_t(b + 1)})
                mesh.indices.push_back(i);
        }
    return mesh;
}
RgbaImage vegetationImage() {
    RgbaImage image{32, 64, std::vector<std::uint8_t>(32 * 64 * 4, 255), true};
    for (unsigned y = 0; y < 64; ++y)
        for (unsigned x = 0; x < 32; ++x) {
            float u = (float(x) + .5F) / 32 - .5F, v = (float(y) + .5F) / 64;
            float width = .04F + .28F * v;
            bool leaf =
                std::abs(u) < width && (std::sin(v * 38 + std::abs(u) * 40) > .1F || std::abs(u) < .035F);
            image.rgba[(y * 32 + x) * 4 + 3] = leaf ? 255 : 0;
        }
    return image;
}
RgbaImage decalImage() {
    auto image = particleImage();
    image.mipmaps = true;
    return image;
}
RgbaImage cubePanorama(const std::array<RgbaImage, 6> &faces, unsigned width) {
    if (width < 16 || width > 2048 || (width % 2))
        throw std::runtime_error("Invalid panorama extent");
    const auto size = faces[0].width;
    for (const auto &face : faces)
        if (!size || size > 4096 || face.width != size || face.height != size ||
            face.rgba.size() != std::size_t(size) * size * 4)
            throw std::runtime_error("Cubemap faces must be matching square RGBA images");
    RgbaImage out{width, width / 2, std::vector<std::uint8_t>(std::size_t(width) * (width / 2) * 4), true};
    for (unsigned y = 0; y < out.height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            double longitude = (double(x) + .5) / width * 2 * std::numbers::pi - std::numbers::pi,
                   latitude = (double(y) + .5) / out.height * std::numbers::pi;
            Vec3 d{float(std::cos(longitude) * std::sin(latitude)), float(std::cos(latitude)),
                   float(std::sin(longitude) * std::sin(latitude))};
            float ax = std::abs(d.x), ay = std::abs(d.y), az = std::abs(d.z), u, v;
            unsigned f;
            if (ax >= ay && ax >= az) {
                f = d.x > 0 ? 0 : 1;
                u = (d.x > 0 ? -d.z : d.z) / ax;
                v = -d.y / ax;
            } else if (ay >= az) {
                f = d.y > 0 ? 2 : 3;
                u = d.x / ay;
                v = (d.y > 0 ? d.z : -d.z) / ay;
            } else {
                f = d.z > 0 ? 4 : 5;
                u = (d.z > 0 ? d.x : -d.x) / az;
                v = -d.y / az;
            }
            unsigned sx = std::min(size - 1, unsigned((u * .5F + .5F) * size)),
                     sy = std::min(size - 1, unsigned((v * .5F + .5F) * size));
            const auto from = (std::size_t(sy) * size + sx) * 4, to = (std::size_t(y) * width + x) * 4;
            std::copy_n(faces[f].rgba.begin() + from, 4, out.rgba.begin() + to);
        }
    return out;
}
} // namespace mrr::environment
