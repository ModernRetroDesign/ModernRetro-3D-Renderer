# Sega Genesis and Mega Drive

The shared ares v148 bridge accepts a raw, big-endian cartridge with a `SEGA` header within the ROM-only scope. It connects the standard three-button controller and forwards A/B/C and Start independently. `genesis` is the automatic model and profile target. `--system mega-drive` selects the Japanese model for original output.

| Snapshot ID | Storage |
| --- | --- |
| `cpu-ram` | 64 KiB 68000 work RAM at $FF0000 |
| `vram` | 64 KiB VDP VRAM |
| `palette` | 128 bytes of CRAM |
| `vsram` | 80 bytes of vertical scroll RAM |
| `sprite-table` | 640 bytes at the current VDP Sprite Attribute Table base |
| `vdp-state` | 24-byte description of mode, plane sizes and bases, scroll modes, window and display state |

Mode 5 extracts separate Plane A, Plane B and Window name tables, packed patterns, CRAM BGR bitfields, cell flips and priority. It walks linked hardware sprites using bounded slot indices and records dimensions, palette and flips. Signal Relay synchronizes to the `320×224` image, rebuilds tiles and stage geometry from Plane A, and uses separate half-speed scenery from Plane B. The fixture verifies the inactive Window's configuration. Raster-varying line or column scroll is partial and interlace composition is unavailable in the extractor. The source path renders native pixels. The ROM plays original VDP-era PSG sound effects.

Launch `ModernRetro3dRenderer.exe --console-demo genesis`. The ROM builds with WLA-DX's 68000 assembler. The keyboard initially uses Z/Space, X and C for A/B/C. [Homebrew maps and replay](HomebrewTesting.md) · [Dependency audit](DependencyAudit.md)

