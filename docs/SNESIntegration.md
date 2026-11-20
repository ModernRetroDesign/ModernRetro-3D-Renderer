# SNES and Super Famicom

The shared ares v148 bridge loads a headerless ROM-only LoROM with a plausible reset vector and complementary checksums. The host connects a standard SNES controller. Signal Relay targets the North American model as `snes`. `--system super-famicom` opts into original output for the Japanese model. The demo ROM uses ca65 and ld65 from cc65 V2.19.

| Snapshot ID | Storage |
| --- | --- |
| `cpu-ram` | 128 KiB WRAM starting at CPU $7E0000 |
| `vram` | 64 KiB PPU VRAM |
| `palette` | 512-byte CGRAM |
| `oam` | 544 bytes spanning both OAM tables |
| `ppu-state` | 64-byte snapshot containing display mode, tile bases and sizes, layer enables, scroll, object settings and Mode 7 registers |

The accurate ares PPU supplies the `256×224` Mode 1 raster. Signal Relay verifies the BG1/BG2 planes, disabled BG3, planar tiles, palettes, both OAM tables, object sizes and priorities, and the floor's native scanline. The separate `mode7.sfc` diagnostic verifies signed affine coefficients, center and scroll, indexed map and pattern data, palette, and the original framebuffer. Load it using `--rom PATH/TO/mode7.sfc`, then open **Graphics**. Mode 7 replacement composition, raster changes, HDMA, windowing, mosaic and color math remain outside the verified replacement scope.

An original 64-byte SPC program loops at reset. The bridge exposes the native output stream at 48 kHz and the fixture is silent. Launch `ModernRetro3dRenderer.exe --console-demo snes`. By default Z/Space and X drive B and A, V/B drive X and Y, and Q/E drive L/R. [Homebrew maps and replay](HomebrewTesting.md) · [Licensing](Licensing.md)

