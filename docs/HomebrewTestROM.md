# Sky Dock homebrew ROM

Sky Dock is the original `ModernRetro3dRendererGBDemo`. Its SM83 program implements movement, gravity, jumping, a raised deck, an enemy patrol, health, stomping, an original crystal pickup, scrolling and two synthesized Game Boy sound effects. SameBoy runs the program and its PPU. The C++ application reconstructs the published state.

The MIT-licensed [RGBDS source](../homebrew/gb-demo/demo.asm) builds with RGBDS **1.0.4**. CMake assembles it, links a map and symbol file, and fixes the header and global checksum. It generates a 32 KiB `skydock.gb` with SHA-256 `f6fc0e55aca0c710e3c9164aae56682be885495c13d8c0b954de678223a64ca9` and copies it under `assets/homebrew/` for the executable. The logo bytes are left blank. The build and boot are verified with SameBoy's open firmware. Stock physical firmware may require the manufacturer logo and physical hardware has not been verified.

```powershell
rgbasm -Wall -Werror -o skydock.o homebrew/gb-demo/demo.asm
rgblink -p 0 -m skydock.map -n skydock.sym -o skydock.gb skydock.o
rgbfix -f hg -p 0 -t MRR5-SKYDOCK skydock.gb
Get-FileHash -Algorithm SHA256 skydock.gb
```

## Telemetry v1

The linker places `wTelemetry` at `00:c100`, `wCommit` at `00:c11e`, and `wTelemetryEnd` at `00:c124`. These are verified from the generated symbol file on every build. The contract is 36 bytes within physical WRAM bank 0. Multi-byte fields are little-endian and positions are integer pixels.

| Offset (hex) | Width | Type and meaning |
| --- | --- | --- |
| `00` | 4 | ASCII `MRR5` |
| `04`, `05` | 1 each | Unsigned version and byte length |
| `06` | 2 | Unsigned game tick, wraps at 65536 |
| `08`–`0a` | 1 each | Player ID, world X, world feet Y |
| `0b`, `0c` | 1 each | Signed X and Y velocity, pixels per game tick |
| `0d`–`10` | 1 each | Facing left flag, action, health, grounded flag |
| `11`–`14` | 1 each | Enemy slot count, ID, X, feet Y |
| `15`–`17` | 1 each | Signed enemy X velocity, alive flag, action |
| `18`–`1a` | 1 each | SCX, crystal present flag, level ID |
| `1b` | 1 | Latest event kind, 1 pickup, 2 stomp, 3 damage |
| `1c` | 2 | Unsigned event sequence, increments on events |
| `1e` | 2 | Committed copy of the game tick |
| `20`–`23` | 1 each | Crystal ID, X, feet Y, reserved zero |

Action values are 0 idle, 1 walk, 2 jump, 3 fall, 4 land, 5 hurt and 6 death. The ROM writes the starting tick before updating the world, updates OAM and scroll in VBlank, then writes the commit value. The decoder requires both tick words to match and checks values and observed SCX before publishing. Each frame's committed telemetry describes the OAM state drawn in the corresponding LCD frame.

The automated route moves right, jumps onto the platform, collects the crystal, and tests enemy motion and a stomp in a separate replay. Alignment is checked against hardware OAM and the VRAM background map. [Game state decoding](GameStateDecoding.md)
