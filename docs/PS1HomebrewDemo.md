# Original PS1 homebrew

`homebrew/ps1-demo/{start.S,executable.ld,demo.c,hardware.h,graphics.h}` is original freestanding code under the repository MIT license. Zig 0.14.1's bundled Clang emits MIPS-I little-endian o32 code; LLVM 20.1.8 LLD, objcopy and nm link/package it. No PSn00bSDK source, Sony SDK, copyrighted game asset or BIOS is imported. [The investigation](PS1GraphicsInvestigation.md) records the independent PSn00bSDK v0.24 audit and why BIOS-dependent libraries were not selected.

The program owns X/Z movement, facing, jump/gravity, platform/wall collision, health, two enemy patrol types, melee/damage/death, a collectible, respawn and camera changes. The cyan robot uses an original face texture. The game submits actual GTE transforms and GP0 triangles through GPU linked-list DMA. Large terrain polygons precede actors, followed by painter sorting within groups; this is a deliberately simple PS1 game ordering policy, distinct from modern Z-buffer rendering. Enemy visibility changes on the update after health reaches zero. The fixture is silent.

## Controls

D-pad/arrow keys move; Cross/Z/Space jumps; Circle/X and Square/V attack. Triangle/B and Select/Backspace are connected and reported. L1/Q and R1/E rotate the camera; L2/T and R2/U change distance; Start/Enter respawns. A gamepad's left stick resolves to digital D-pad directions; analog DualShock mode is not enabled. All controller input is exchanged through emulated serial JOY registers.

## Independent telemetry and map

Physical RAM `0x1000` contains 256 little-endian words. Header words: magic `0x3153524d`, version 1, game frame, collected count, raw PS1 pad bits, submitted world polygon count, reserved, grounded, event type, event sequence, commit frame, level=1, object count=10, surface height Q8, vertical velocity Q8 and action index. Words 16–24 contain eye XYZ Q8, target XYZ Q8, focal length, near Q8 and far Q8; word 25 is camera yaw. Ten object records begin at word 32 with stride 16: stable ID, position XYZ Q8, yaw, health and game visibility. The commit frame must agree with the graphics contract.

Physical `0x4000` contains a separate 4096-byte graphics debug contract. Words 0–3 are magic/version/frame/object count. Camera eye/target/basis and projection occupy words 8–30. Ten records begin at word 32, stride 64: ID/type, position/scale Q8, yaw, color, visibility, health and eight independently recorded world vertices. Words 800 onward hold sorted polygon object IDs. Native GP0 DMA command lists begin at physical `0x20000`; these are executed by the core, not interpreted as host gameplay. The linked ELF, `demo.map` and `demo.sym` document the actual code/BSS symbols. No host decoder writes these regions.

## Fixture coverage

| Fixture | Real program path |
| --- | --- |
| Untextured triangle | GP0 20, moving screen strip fixture |
| Flat-shaded triangle | GP0 20, actual world face colors |
| Gouraud triangle | GP0 30, three distinct colors |
| Textured triangle | GP0 25, direct-color scenery and robot |
| Textured quad | GP0 2D, four vertices and 4-bit CLUT |
| Translated polygon | Screen triangle moves with game frame |
| Rotating cube | World prop yaw advances in the ROM |
| Multiple objects | Ten stable object records and actual world submissions |
| Moving character | Serial input drives the game-owned player |
| Moving camera | ROM camera responds to shoulder buttons |
| Texture replacement | Ordinary profile material rule for world prop |
| CLUT/palette change | ROM uploads changed palette before indexed draws |
| Semi-transparent primitive | GP0 62 rectangle; native exact blend, captured state |
| Sprite primitive | GP0 65 8-bit indexed textured rectangle |
| Disappear/reappear | Screen rectangle toggles every 30 frames; world pickup disappears |
| Additional GTE check | Three-input RTPT observation, independent of world IDs |

`homebrew/build_ps1_demo.py` checks pinned Zig version, ELF entry/BSS bounds, header layout and expected executable digest. It uses `-mno-check-zero-division`: otherwise bundled LLVM emits unsupported MIPS-II TEQ division guards even with the experimental MIPS-I target. CTC2 uses explicit standard R3000A instruction words because the assembler's feature table rejects that mnemonic on this target. Actual native boot, load-delay behavior and GTE results are tested. This is a verified fixture toolchain, not a claim that all LLVM MIPS-I programs are valid PS1 executables.
