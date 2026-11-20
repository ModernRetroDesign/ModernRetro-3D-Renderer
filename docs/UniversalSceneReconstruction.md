# Universal 2D scene reconstruction

1. The native core supplies input timing, original pixels, audio and frame-associated hardware registers and memory.
2. The system graphics extractor reads display memory and publishes hardware observations.
3. The exact-ROM game decoder checks gameplay telemetry and aligns it with the scroll registers and physical object slots. The decoder emits a shared `FrameState` containing game object IDs, world coordinates, animation, camera, events and tilemaps.
4. The active visual profile resolves assets against those observations. The same Vulkan source, sprite and mesh passes serve every supported console.

Signal Relay uses 16 native pixels per world unit and a ground line at native Y=144. The player, drone and crystal use game-published IDs and foot or interaction anchors. The decoder checks their Sprite Attribute Table or OAM coordinates after applying the known sprite offset and camera scroll. A cell's collision role comes from Signal Relay level data and its verified demo rules. Moving among the three visual modes changes camera projection and asset rules while the same core continues running.

Geometry is cached per layer using stable tile data and profile resources. Scroll is a per-layer presentation translation, so Genesis Plane B can advance at half speed without rebuilding static tile geometry. Positions and animation are refreshed each frame. The source texture is reused while its dimensions match. Theme changes use the existing asset registry and handle lifetime rules.

The common hardware state retains transparency, flip flags, priority, affine and bitmap metadata. Signal Relay projects known flat tile layers and semantic objects. The Vulkan replacement path for these profiles omits affine/bitmap composition and other raster effects. A missing identity match, a frame with conflicting telemetry, or the GBA bitmap diagnostic uses source video. The interactive replacement-only view may interpolate poses. The split view uses matching completed frames. [Profiles](ProfileFormat.md) · [Graphics extraction](GraphicsExtraction.md)

