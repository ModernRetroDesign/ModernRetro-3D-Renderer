#include "Mock3D.hpp"

namespace mrr {

ArenaLayout demoArena() {
    using Kind = TerrainKind;
    ArenaLayout result;
    result.start = {0, 0, 8.5F};
    result.terrain = {
        {{{-13, -0.75F, -11}, {13, 0, 11}}, Kind::floor},
        {{{-13.4F, 0, -11.4F}, {-13, 2.5F, 11.4F}}, Kind::wall},
        {{{13, 0, -11.4F}, {13.4F, 2.5F, 11.4F}}, Kind::wall},
        {{{-13, 0, -11.4F}, {13, 2.5F, -11}}, Kind::wall},
        {{{-13, 0, 11}, {13, 1.1F, 11.4F}}, Kind::wall},

        // Stepped platforms on the west edge of the open courtyard.
        {{{-7.2F, 0, 5.2F}, {-4.6F, 0.68F, 8.4F}}, Kind::platform},
        {{{-9.7F, 0, 3.8F}, {-7.2F, 1.37F, 7.1F}}, Kind::platform},
        {{{-12.1F, 0, 1.9F}, {-9.7F, 2.05F, 6.0F}}, Kind::platform},
        {{{-9.3F, 0, -0.8F}, {-6.1F, 0.88F, 1.35F}}, Kind::platform},
        {{{-3.8F, 0, 1.4F}, {-3.15F, 1.46F, 4.25F}}, Kind::obstacle},
        {{{2.4F, 0, -1.2F}, {3.2F, 1.25F, 0.4F}}, Kind::obstacle},

        // Two lanes and an enclosed equipment bay on the east side.
        {{{5.0F, 0, -8.6F}, {5.55F, 2.15F, -0.15F}}, Kind::wall},
        {{{9.6F, 0, -8.6F}, {10.2F, 2.15F, 2.3F}}, Kind::wall},
        {{{5, 0, -9.15F}, {10.2F, 2.15F, -8.6F}}, Kind::wall},
        {{{6.55F, 0, -6.45F}, {8.2F, 0.86F, -5.2F}}, Kind::platform},
        {{{11.45F, 0, -5.0F}, {12.8F, 1.3F, -4.45F}}, Kind::obstacle},
        {{{1.0F, 0, -6.25F}, {1.55F, 1.62F, -2.8F}}, Kind::wall},
        {{{-5.15F, 0, -8.1F}, {-1.1F, 1.75F, -7.6F}}, Kind::wall},
    };
    result.enemies = {{ActorKind::patrol, {0, 0, 2.15F}}, {ActorKind::ranged, {3.6F, 0, -3.8F}},
                      {ActorKind::flying, {-3.6F, 1.7F, -2.5F}}};
    result.collectibles = {{0, 0, 6.35F}, {-10.9F, 2.05F, 4.2F}, {7.5F, 0, -7.5F}};
    result.healthPickups = {{2.25F, 0, 6.8F}, {-5.6F, 0, 0.55F}};
    result.checkpoint = Vec3{1.65F, 0, 4.15F};
    result.controlSwitch = Vec3{6.55F, 0, 1.15F};
    result.gate = Bounds{{5.55F, 0, -3.0F}, {9.6F, 2.4F, -2.60F}};
    return result;
}

}  // namespace mrr
