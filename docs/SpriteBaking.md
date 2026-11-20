# Authorized model-to-sprite baking

The CPU baker accepts validated static meshes or explicitly supplied mesh-pose sequences. Orthographic z-buffered triangle rasterization uses vertex/material diffuse color, opacity, basic directional/ambient lighting and optional nearest-sampled CPU RGBA texture. It runs as cancelable copied-data work without Vulkan. It is not a PBR or skeletal animation renderer.

Select only declared clips. Pose times start at zero and increase; matching topology interpolates, otherwise declared poses are sampled. Static import supplies idle only. Existing glTF loading rejects skins/animations, so unavailable skeletal clips are never invented. The original MIT robot supplies idle/walk/attack mesh-pose sequences.

Shared bounds across poses/directions define framing and feet pivot. Controls include 4/8/16 directions, resolution, samples, timing, elevation/margin, lighting and pixel processing. Atlas dimensions are capped at 1,024; source bytes and estimated raster work are bounded. Invalid/invisible/excessive output fails visibly.

Exports include native raw RGBA, atlas JSON, provenance/settings metadata and transparent 32-bit TGA with staged writes/rollback. Source JSON preserves diffuse color/opacity and optional CPU texture; advanced shader material effects are outside its bake format. Baking never grants redistribution rights. [Directions](DirectionalSpriteGeneration.md) / [pixels](PixelArtProcessing.md).
