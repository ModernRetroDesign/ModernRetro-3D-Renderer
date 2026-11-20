# Mesh replacement

Source geometry enters the existing `RenderScene` before `ProfilePresentation::apply`. The normal registry resolves game/scene/instance/geometry/texture rules, stages assets, suppresses only matching source IDs, decorates retained geometry for material-only rules, then appends replacement meshes or sprites. A missing asset or unmatched rule preserves the original source geometry under the N64 profiles' `original` fallback.

N64 semantic replacements are enabled only by the exact homebrew digest and matching graphics/telemetry frame. Explicit IDs distinguish the player and both enemies from scenery sharing the same cube topology. Geometry signatures serve resource reuse and authoring; shared geometry or texture does not identify a character. The rotating prop uses a material-only rule for instance 10, demonstrating texture/material replacement without deleting its mesh.

`n64-meshes` uses the existing original static replacement mesh; `n64-hybrid` uses it for enemies while keeping a directional player sprite. Profile offsets/scales, visibility fallback, scene/instance selectors and original texture keys use the established schema and save-copy workflow. Existing shared animation/presentation transforms remain available. General skeletal mesh animation/skinning is not implemented and is not claimed by this milestone.

Modern themes reuse Milestone 8's PBR, directional/point/spot lighting, raster shadow maps, HDR, bloom, fog, particles and reflection path. Source primitives are never host collision shapes. Changing profile, material, camera or mesh handles does not alter ROM memory, native collision, AI or health. Vulkan smoke tests compare telemetry before/after all profile switches.

[Geometry ownership](GeometryReconstruction.md) · [Authoring](GraphicsAuthoring.md) · [Profile format](ProfileFormat.md)
