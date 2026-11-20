# Homebrew testing

Signal Relay is an MIT-licensed game fixture authored for four consoles. The originals use generated tile and object art from `homebrew/console_tiles.py`. Each ROM owns its controller polling, movement, gravity, collision, animation, patrol, pickup, camera and audio behavior. Game progression consists of a single stage with a crystal and a platform. The patrol supplies motion and animation. There is no combat or level transition in these fixtures. [Earlier Game Boy fixture](HomebrewTestROM.md) · [Earlier NES fixture](NESHomebrewDemo.md)

| Build artifact | Toolchain | ROM size | CPU telemetry and commit addresses |
| --- | --- | ---: | --- |
| `relay.sms` | WLA-DX v10.7, Z80 | 32 KiB | $C100 / $C122 |
| `relay.md` | WLA-DX v10.7, 68000 | 64 KiB | $FF0100 / $FF0122 |
| `relay.sfc` | cc65 V2.19, 65816 | 32 KiB | $7E0100 / $7E0122 |
| `relay.gba` | LLVM 20.1.8, ARM7TDMI | 32 KiB | $02000100 / $02000122 |
| `mode7.sfc` | cc65 V2.19, 65816 | 32 KiB | Mode 7 hardware diagnostic with a checked reset vector |

Build the `mrr_relay_homebrew` CMake target with the ares SDK configured. The output goes to the build root's `homebrew/` directory with linker symbols/maps. The build checks `State` and `Commit` against the expected placement and rejects changes to the exact expected SHA-256. Hashes also appear in the [registry](../profiles/compatibility.json). [Build commands](Building.md)

## Telemetry protocol v1

Every fixture uses 36 bytes at offset $100 within the adapter's physical `cpu-ram` region. Multibyte fields use little-endian order across all CPU architectures.

| Offset | Field |
| --- | --- |
| 0–7 | ASCII MRR7, version 1, length 36, system code (SMS=1, MD=2, SNES=3, GBA=4), level 1 |
| 8–9 | ROM game tick |
| 10–19 | Player ID, X/Y anchor, signed X/Y velocity, facing, action, health, grounded flag, enemy count |
| 20–25 | Enemy ID, X/Y anchors, signed X velocity, visible flag, action |
| 26–31 | Camera X/Y scroll, crystal ID, visible flag, X/Y anchors |
| 32–33 | Event kind and sequence counter |
| 34–35 | Final commit, equal to the tick. It is written after graphics registers, display data and gameplay fields. |

Positions use native pixels with Y increasing down. Velocity uses pixels per game tick. Action codes 0 through 6 are idle, walk, jump, fall, land, hurt and death. The fixture currently emits pickup events. IDs 1, 2 and 3 stand for the player, enemy and crystal. The host converts them to stable scene objects after validating the signature, version, ranges, exact SHA-256, frame boundary, camera scroll and sprite anchors.

## Replay and inspection

```powershell
ctest --test-dir out/build/ninja -C Debug -V -R 'ares_headless|vulkan_(master_system|genesis|snes|gba)'
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe --console-demo gba
```

The replay holds Right for 64 host steps and taps the primary button on step 25. Expected observations include positive jump velocity, falling, landing on the deck, patrol movement, camera motion, exactly one pickup, clean reset and identical replay telemetry. Boot-frame offsets differ by model. The GPU tests render all three profiles against native pixels and verify tile and object alignment, state continuity and unmatched-ROM fallback. Inspect the completed frame through **Memory**, **Graphics**, **Alignment** and **Inspect profiles**.

The separate SNES diagnostic publishes a Mode 7 indexed map and a known shear with signed scroll. Its native test also checks the output color. GBA's Mode 3 diagnostic is part of its gameplay cartridge and takes several native frames to fill VRAM before its color bands appear. Its tests check both the observed bitmap and RGB channels in the original framebuffer.

