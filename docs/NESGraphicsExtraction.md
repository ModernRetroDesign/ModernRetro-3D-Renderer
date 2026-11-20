# NES graphics extraction

At the start of scanline 240 the bridge snapshots the hardware state from the just-completed visible interval. The ares frame boundary supplies the raster for that interval. This scheme keeps Signal Yard's telemetry and OAM consistent even though the ROM updates them in the following vblank. Mid-frame register changes, sprite overflow, priority interactions, and split scrolling require more history. The original ares framebuffer remains the authority for the pixels.

The bridge copies the visible 256×240 raster from the ares RGB32 output and emits top-to-bottom RGBA8 with a 1024-byte stride. It takes the overscan canvas from ares and removes its horizontal margins at X=16 for NTSC and X=18 for PAL. PAL preserves the core's blanked top line and side pixels. The renderer uses the capture's raster aspect in the comparison layout. [Native adapter](AresAdapter.md)

`NesGraphics` decodes these hardware facts.

- Each 16-byte CHR tile stores eight lows and eight highs. For a selected row the leftmost pixel uses bit 7 of both bytes. The result is a two-bit palette entry.
- Each logical nametable contains 30 rows of 32 tile IDs and 64 attribute bytes. An attribute byte selects four palettes for four 2×2-tile quadrants. Horizontal mirroring resolves logical pages as `A,A,B,B`, and vertical mirroring as `A,B,A,B`.
- Palette RAM contains six-bit color indices. `$3F10/$3F14/$3F18/$3F1C` alias their background addresses. The preview displays palette and pattern indices. The ares framebuffer supplies actual RGB and emphasis.
- OAM stores X, Y−1, tile ID, subpalette, flips and the behind-background bit. In 8×16 mode the tile's low bit selects its bank, and the even/odd pair supplies the two halves. The tile preview treats sprite index 0 as transparent. Hardware sprite priority, slot identity and gameplay object identity are distinct.

The matched Signal Yard decoder checks the scroll latch and OAM slot anchors against the ROM's committed player, enemy and pickup fields. The decoder assigns stable IDs from the ROM contract, applies a Y flip and a 16-pixel-per-unit conversion, and joins two side-by-side CIRAM pages into the world map. Y=200 and Y=168 become the solid floor and deck top. The third-party core retains the original collision behavior. Profile coordinates allow an additional visual scale or offset. [ROM coordinates and game state](NESHomebrewDemo.md) · [Profile format](ProfileFormat.md)
