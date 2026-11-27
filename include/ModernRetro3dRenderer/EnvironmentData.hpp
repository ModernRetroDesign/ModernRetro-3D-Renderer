// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/FrameState.hpp>

namespace mrr {
// Presentation data only. No native memory, gameplay/collision or clock ownership.
enum class EnvironmentSurface { standard, water, glass, foliage, mirror, ice };
struct EnvironmentMaterial {
    EnvironmentSurface surface = EnvironmentSurface::standard;
    float waveAmplitude{}, waveFrequency = 1, waveSpeed = 1, refraction{}, reflection = 1;
    float wind{}, wetness{}, phase{};
    bool shoreline{};
    bool weatherResponsive{};
};
struct EnvironmentRenderState {
    bool enabled{}, sky{}, underwater{}, reducedFlashes = true;
    // 0 procedural, 1 panorama (cubemap faces may be converted during preparation).
    unsigned skyMode{};
    double seconds{};
    Vec3 zenith{.08F, .22F, .45F}, horizon{.5F, .65F, .8F};
    Vec3 sunDirection{-.4F, .7F, .3F}, moonDirection{.4F, -.7F, -.3F};
    float sunIntensity = 1, moonIntensity = .05F, stars{}, clouds{}, cloudScale = 1, haze = .1F;
    Vec3 windDirection{1, 0, 0};
    float windSpeed{}, gust{}, lightning{};
    float turbulence{}, snowCover{};
    std::uint32_t windSeed = 23;
    Vec3 underwaterColor{.025F, .2F, .25F};
    float underwaterDensity = .12F, distortion = .003F, caustics{}, heightFog{}, fogHeight{};
};
void validateEnvironment(const EnvironmentMaterial &);
void validateEnvironment(const EnvironmentRenderState &);
} // namespace mrr
