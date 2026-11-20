# Procedural scene generation

SceneReconstructor labels decoded map cells with accepted rules, merges compatible rectangles and emits deterministic modules with authored depth/layer Z. Platforms/ceilings/water use authored thickness; water is translucent. Verified slopes use a wedge. Explicit edge/corner selectors choose modules, UV repeats follow cell counts and seeded color variation is deterministic.

Map origin, cell scale and scroll are preserved. The layer cache compares scene, pack and map content/shape; scrolling reuses modules and adjusts transforms. Transitions/map/rule changes rebuild affected layers. Budgets bound layers/cells/modules; cancellation discards incomplete output.

Camera-required packs publish no generated world when camera data is absent; application native-video fallback remains available. Missing modules and unknown cells report issues. Custom modules reuse existing asset handles on the owner thread. Depth is an authored presentation choice. There is no hidden-area extrapolation, navmesh/physics generation, arbitrary tilemap recovery or visual-only slope inference. [Rule packs](EnvironmentRulePacks.md) / [camera](CameraAwareReconstruction.md).
