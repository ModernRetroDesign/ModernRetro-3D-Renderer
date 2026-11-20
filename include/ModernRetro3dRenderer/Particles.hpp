#pragma once
#include <ModernRetro3dRenderer/Scene.hpp>
#include <deque>

namespace mrr {
enum class ParticleEffect { sparks, smoke, fire, dust, explosion, energy, impact, pickup };
struct ParticleEmitter {
    ParticleEffect effect = ParticleEffect::sparks;
    unsigned count = 24;
    float lifetime = .8F, speed = 3, size = .15F, rotation = 0;
    Vec3 acceleration{0, -5, 0}, color{1, .5F, .1F};
    Vec3 velocity{};
};
ParticleEmitter particlePreset(ParticleEffect);
struct RgbaImage;
RgbaImage particleImage();
class ParticleSystem {
  public:
    void reset() noexcept;
    bool emit(std::uint64_t event, Vec3 position, double time, const ParticleEmitter &);
    void observe(const FrameState &);
    void append(RenderScene &, TextureId, unsigned budget) const;
    std::size_t size() const noexcept {
        return bursts_.size();
    }

  private:
    struct Burst {
        std::uint64_t id;
        Vec3 position;
        double time;
        ParticleEmitter emitter;
    };
    std::deque<Burst> bursts_;
    std::uint64_t lastEvent_{}, lastFrame_{};
    double time_{};
};
} // namespace mrr
