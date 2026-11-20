# Sega Master System and Mark III

The shared ares v148 bridge connects a two-button pad and loads a raw Master System cartridge with a `TMR SEGA` header. The adapter checks size and Master System region bits. `master-system` is the automatic model and the Signal Relay profile target. `--system mark-iii` selects the Japanese hardware variant for original output. The original demo builds with the Z80 assembler and linker from WLA-DX v10.7.

| Snapshot ID | Storage |
| --- | --- |
| `cpu-ram` | 8 KiB work RAM at CPU $C000 |
| `vram` | 16 KiB VDP RAM |
| `palette` | 32-byte RGB222 CRAM |
| `sprite-table` | 256-byte window at the VDP's current Sprite Attribute Table base |
| `vdp-state` | 12-byte snapshot of mode, table offsets, sprite size, scroll and mask state |

The `256×192` Mode 4 fixture verifies planar four-bit tiles, name-table tile indices, palette selection, horizontal/vertical flips, priority, two-part sprite entries, scrolling and rendered source alignment. The source VDP handles sprite limits, clipping and other display modes. The extractor reports the additional display modes as unsupported. The game generates original PSG audio for play events.

Launch `ModernRetro3dRenderer.exe --console-demo master-system`. Move with the arrows or A/D and jump with Z or Space. Return supplies the console's Pause button by default and P controls host emulation. The three Signal Relay presentations are available under **Theme**. [Homebrew maps and replay](HomebrewTesting.md) · [Build setup](Building.md)

