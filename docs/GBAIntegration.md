# Game Boy Advance

The optional ares v148 bridge uses an original 16 KiB ARM bootstrap that establishes the mode expected by the demo's startup and branches to the cartridge entry. It supplies no BIOS software interrupts or BIOS IRQ handlers. The adapter accepts checksummed, raw GBA-format images marked `MRRPORT ` for the controlled bare-metal contract. The demo builds from original freestanding ARM code with LLVM 20.1.8 Clang and LLD.

| Snapshot ID | Storage |
| --- | --- |
| `cpu-ram` | 256 KiB EWRAM at $02000000 |
| `iwram` | 32 KiB IWRAM at $03000000 |
| `vram` | 96 KiB at $06000000 |
| `palette` | 1 KiB at $05000000 |
| `oam` | 1 KiB at $07000000 |
| `ppu-state` | 120-byte display register observation at $04000000 including mode, BG controls, affine coefficients, references, windows and blend registers |

Launch `ModernRetro3dRenderer.exe --console-demo gba`. Mode 1 verifies the scrolling BG0 text map and BG2 affine map, multiple animated hardware sprites, an independent affine object, and palette and priority inspection. Holding Select (Backspace by default) produces a genuine Mode 3 source frame with red, green and blue bands. Release Select to resume the same gameplay state and its replacement view. The test checks decoded RGB555 pixels and the absence of a semantic frame in bitmap mode. Modes 4 and 5 have experimental bitmap extraction. Raster-specific blending and window composition are available only in the original pixels.

SameBoy's adapter is an implementation reference and its core targets GB/GBC hardware. mGBA 0.10.5 exposes native frame, input, video/audio and memory APIs under MPL-2.0. A separate core was unnecessary for the verified GBA fixture. The selected ares path shares lifecycle and capture code with the other cartridge systems. [SameBoy](https://github.com/LIJI32/SameBoy) · [mGBA native API](https://github.com/mgba-emu/mgba/blob/0.10.5/include/mgba/core/core.h) · [mGBA license](https://github.com/mgba-emu/mgba/blob/0.10.5/LICENSE)

