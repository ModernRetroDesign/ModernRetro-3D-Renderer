# ModernRetro3dRenderer N64 Demo

The original MIT-licensed C/MIPS program, RSP dispatcher, boot stub, level, checker texture and gameplay contain no Nintendo SDK, game assets, BIOS, IPL3 or downloaded homebrew binary. Source lives in [homebrew/n64-demo](../homebrew/n64-demo). The build-only compiler is official Zig 0.14.1's bundled Clang/LLVM 19.1.7 MIPS backend. LLD and objcopy use the existing LLVM 20.1.8 pin. MIPS II/o32 integer instructions are a VR4300-compatible subset; no libc or compiler runtime is linked. An original byte-copy routine supplies compiler-generated structure copies.

The game has a floor, three walls, a raised platform, an analog-controlled character, gravity/jump/landing, two moving patrol enemies, health/damage, melee, death/respawn, a collectible and a rotating textured prop. Camera orbit and distance are game code. Native rendering uses RGB5551 double buffering, a depth buffer, primitive colors, point-sampled RGBA16 texture, six-plane clipping and native RDP triangle commands dispatched by the emulated RSP.

## Verification telemetry

The 1024-byte window at physical 0x1000 contains big-endian 32-bit words. Positions/velocities are signed Q8 in world units, Y up; yaw indexes one turn in 256 steps. Objects have explicit stable IDs 1–10. IDs 6, 7/8, 9 and 10 are the player, enemies, collectible and prop. Invisible collected/dead objects retain IDs.

| Word | Value |
| --- | --- |
| 0–2 | `MRR9` magic, version 1, game update counter |
| 3–7 | Pickup count, native Joybus buttons, signed stick X/Y, grounded |
| 8–10 | Event, monotonic event sequence, final committed counter |
| 11–15 | Level 1, object count 10, support surface Y, vertical velocity, player action |
| 16–21 | Camera eye and target, Q8 |
| 22–25 | Focal length 240 pixels, near 64 Q8, far 25600 Q8, camera yaw |
| 32 + 16 × object | ID, XYZ, yaw, health, visibility; remaining words reserved |

Action values are idle/walk/jump/fall/attack/hurt/death. Events are jump/pickup/melee/damage, with a separate sequence. Camera telemetry is produced from game variables independently of the captured graphics task. Commit occurs after native SyncFull completion and the VI buffer swap. The decoder requires matching graphics and telemetry frames and positions/camera.

The direct-boot cartridge is 131,072 bytes. Its current digest is recorded in [the game profile](../profiles/games/n64-demo.json) and the decoder header. `build_n64_demo.py` emits ELF, map, symbols, raw payload and ROM. Rebuild and run `tools/generate_n64_profiles.py` after intentional ROM changes. This scoped emulator bootstrap does not prove stock hardware boot compatibility.

Windowless N64 tests exercise actual ROM execution, analog movement, jumping, camera movement, reset, pause/step, platform landing, pickup, enemy combat, malformed observations, unknown microcode and capture parity. The Vulkan smoke switches all four profiles without advancing gameplay during switching, then renders live motion. [Build and run](Building.md)
