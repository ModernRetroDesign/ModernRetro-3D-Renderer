# Graphics extraction

An `IGraphicsExtractor` translates an owner-thread hardware snapshot into a `GraphicsFrameState` tagged with the host frame number. It reads named, bounded regions through `IEmulatorBackend`. Observations are available on unmatched cartridges whenever the current hardware mode is supported. Each extractor reports verified, unverified, partial, unsupported, or unavailable features in the console graphics panel.

| Observation | Representation |
| --- | --- |
| Pattern tiles | `PatternBank` decodes individual 8×8 patterns from row-planar, paired-planar, packed high/low nibble, or indexed banks |
| Background and foreground | Separate `TilemapLayer` grids with pattern bank, cell size, palette, visibility, hardware priority and flips |
| Scrolling and windows | Signed scroll values, line/column flags and locks, plus Genesis window split |
| Hardware objects | `SpritePrimitive` retains physical slot, position, size, pattern, palette, priority, flips, visibility and linked successor when present |
| Palettes | RGBA entries and entries per bank. Layer metadata distinguishes transparent index zero from palette color zero. |
| Transforms | Signed coefficients and reference values with separate fixed-point precision for affine backgrounds, objects and bitmaps |
| Bitmaps | Bounded RGBA surfaces with dimensions and optional hardware transform |
| Raster events | Optional `GraphicsEvent` records can identify a scanline, dot, address and value |

Priority values use the console and mode's encoding. The extractor preserves information for inspection. A game decoder decides how to interpret it for scene composition. A sprite slot supplies a hardware primitive. Object identity and collision come from the supported game's decoder.

The native callbacks copy display and gameplay regions at the end of visible drawing, before the CPU can prepare the next frame in VBlank. The video callback presents a copy of the native raster. Both are tagged when the native scheduler returns the frame. If a startup frame has pixels but has not passed a capture point, graphics memory stays unavailable for that frame. `events()` currently returns an empty view. Mid-frame scroll, sprites, palettes, HDMA, blending and window effects should be compared using the original framebuffer. See the per-console integration notes for the verified modes. [Architecture](MultiSystemArchitecture.md) · [Compatibility](CompatibilityMatrix.md)

