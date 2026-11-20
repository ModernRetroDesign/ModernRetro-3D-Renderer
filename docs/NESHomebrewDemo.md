# ModernRetro3dRendererNESDemo

**Signal Yard** is a project-authored NES side-scroller. The 6502 program runs movement, jumping, gravity, deck and floor collisions, a patrol, stomps, damage, respawn, a crystal and the scrolling camera. Its PPU tiles, OAM sprites, animation and pulse tones are original. The runtime package contains its generated cartridge, and the repository contains its MIT-licensed assembly and linker configuration. [ROM source](../homebrew/nes-demo/demo.s) · [Linker configuration](../homebrew/nes-demo/nrom.cfg)

The ROM is a 40,976-byte legacy iNES image with 32 KiB PRG, 8 KiB CHR ROM and vertical mirroring. The build verifies SHA-256 `9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421` and checks `State=$0300`, `Commit=$031E` and `StateEnd=$0324` against the emitted linker symbols. It also writes a linker map. The assembler and linker come from the pinned cc65 V2.19 source. [Build instructions](Building.md)

## Telemetry version 1

Field offsets below are relative to CPU RAM `$0300`. Multi-byte quantities are little-endian. Positions are integer pixels. Signed velocities are two's-complement pixels per game tick. Positive screen Y is down. The decoder uses 16 pixels per world unit with positive world Y up.

| Offset | Type | Field |
| --- | --- | --- |
| `00–03` | ASCII[4] | `MRR6` signature |
| `04,05` | u8, u8 | Version 1, length 36 |
| `06–07` | u16 | ROM tick, wrapping |
| `08` | u8 | Pilot ID 1 |
| `09,0A` | u8, u8 | Pilot world X, feet Y |
| `0B,0C` | i8, i8 | Pilot X/Y velocities |
| `0D,0E` | u8, u8 | Facing (1 left), action |
| `0F,10` | u8, u8 | Pilot health (1–3), grounded |
| `11–12` | u8, u8 | Enemy count 1, drone ID 2 |
| `13,14` | u8, u8 | Drone X, feet Y |
| `15` | i8 | Drone X velocity and facing |
| `16,17` | u8, u8 | Drone alive, action |
| `18` | u8 | Camera X scroll |
| `19,1A` | u8, u8 | Crystal present, level ID 1 |
| `1B` | u8 | Last event type (0 none, 1 pickup, 2 enemy death, 3 pilot damage) |
| `1C–1D` | u16 | Event sequence, wrapping |
| `1E–1F` | u16 | Commit copy of ROM tick, written last |
| `20–22` | u8 ×3 | Crystal ID 3, X 114, Y 165 |
| `23` | u8 | Camera Y scroll, 0 for this level |

Action IDs in order are idle, walk, jump, fall, land, hurt and death. The ROM updates the block and uploads OAM during vblank after the NMI tick. Its stable IDs survive theme changes. In native video, a sprite's top is eight pixels above its feet and its left is four pixels left of its foot center. The decoder verifies those anchors and compares the temporary PPU scroll latch to the documented horizontal scroll.

The ground is at Y=200. An elevated deck starts at X=80 and ends before X=144 at Y=168. From the starting X=28, hold Right and tap A near X=76 to collect the crystal. The deterministic test begins at the first committed frame, holds Right for 64 steps, and pulses A at step index 24. Two cold runs reached host frame 68 and ROM tick 65 with a player at (154,189), drone X=207, scroll X=34 and one published crystal pickup.
