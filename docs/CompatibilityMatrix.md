# Compatibility matrix

## Milestone 10 PS1 scope

PlayStation uses unchanged ares v148, its software GPU, original reset-to-EXE-loader code and an original bare-metal game. Level 2 covers the marked EXE family, native video, digital serial pad, memory and bounded GP0/GTE/DMA inspection. Level 5 applies only to **ModernRetro3dRenderer PS1 Demo**. Its scene is explicitly metadata-assisted and checked against actual GTE inputs/outputs and GPU submissions. Native pixels, recovered world geometry, modern meshes, directional sprites and hybrid profiles share the same emulated gameplay. A separate profile preserves world submission order; other world profiles use modern Z.

RGB555, 4/8-bit CLUT conversion and texture windows are supported within checked bounds. Exact PS1 affine/edge/mask/blend arithmetic, framebuffer feedback, unresolved intermediate texture versions, arbitrary world/camera recovery, BIOS services, retail discs, DualShock analog mode, memory cards and save states are unverified. Screen-only fixtures remain screen primitives and native output. Unknown marked hashes retain native video/raw diagnostics without semantic mappings. Audio is connected but the fixture is silent; the core reports a rounded 60 Hz hint. [PS1 details](PS1Integration.md) Â· [Shared architecture](Shared3DGraphicsArchitecture.md)

## Milestone 9 N64 scope

Nintendo 64 uses ares v148 plus its pinned private paraLLEl-RDP renderer. Level 2 covers the 128 KiB big-endian `MRRN64` direct-boot family, physical RDRAM/IMEM inspection and bounded RSP/RDP observations. Level 5 applies only to **ModernRetro3dRenderer N64 Demo**, whose exact digest and four presentation modes are in the machine-readable registry. It has original native video, source geometry through Vulkan, modern meshes, directional sprites and hybrid presentation with the same emulated gameplay.

Retail cartridges now use normal regional PIF boot with pinned upstream media analysis, including `.v64`/`.n64` byte orders. [Retail loading evidence and restrictions](N64RetailLoading.md) cover Mario 64 and Ocarina of Time; this does not qualify retail F3D/F3DEX or arbitrary custom microcode reconstruction. Only the controlled RGBA16 8x8 texture path is verified. Unknown or incomplete graphics preserve original video. Native N64 rendering requires a Vulkan driver supported by paraLLEl-RDP; its pinned software RDP does not render these primitives. Audio routing is connected, the fixture is silent, and private cartridge save files are now available; save states remain unavailable. [N64 details](N64Integration.md) / [Microcode matrix](N64MicrocodeSupport.md)

The earlier console rows and their content scopes below are retained. N64's four 3D presentation modes are distinct from those consoles' enhanced-2D/hybrid/full-3D themes.

The versioned [machine-readable registry](../profiles/compatibility.json) records backend revisions, console and variant IDs, content scopes, save data, graphics features, known limits and exact cartridge hashes. System level describes the infrastructure exercised for the content scope below. Level 5 applies to the indicated game profiles.

| Level | Meaning |
| --- | --- |
| 1 | Native execution and original framebuffer |
| 2 | Verified hardware inspection |
| 3 | Game-specific semantic reconstruction |
| 4 | Game-specific replacement presentation |
| 5 | Tested source alignment, deterministic replay and live presentation switching |

| Console | Backend | Level 2 scope | Level 5 game |
| --- | --- | --- | --- |
| Game Boy / Game Boy Color | SameBoy 1.0.5 | Validated DMG/CGB cartridges, physical graphics memory and conditional battery buffers | Sky Dock on Game Boy |
| NES / Famicom | ares v148 | Legacy iNES NROM, CHR ROM and regional clocks | Signal Yard on NTSC-U NES |
| Master System / Mark III | ares v148 | Raw Master System cartridge, VDP Mode 4 | Signal Relay on Master System |
| Genesis / Mega Drive | ares v148 | Raw ROM-only cartridge, Mode 5 VDP planes and objects | Signal Relay on Genesis |
| SNES / Super Famicom | ares v148 | Ordinary LoROM/HiROM and volatile SRAM; Mode 1 and controlled Mode 7 metadata | Signal Relay on SNES |
| Game Boy Advance | ares v148 | `MRRPORT` no-firmware-call ROMs, Mode 1 text and affine, Mode 3 bitmap | Signal Relay on Game Boy Advance |

All Level 5 entries have enhanced 2D, hybrid 2.5D and full 3D themes. Regional aliases start in original output. ares game audio samples are captured for these consoles, and the SNES demo's SPC stays idle. SNES/N64 now support private raw cartridge save files, with volatile compatibility-test defaults; save-state import/export remains outside the adapter. SameBoy's game-owned battery buffer APIs are exposed for supported cartridge types. The console panel reports private save status and provides Save progress now for supported media. [Graphics support states](GraphicsExtraction.md) Â· [Test procedure](HomebrewTesting.md)


## Milestone 11 analysis scope

All eight current families expose actual work-RAM snapshots for blind movement experiments: NES/GB/SMS/Genesis/SNES/GBA/PS1/N64. Scanning is independent of compiled game decoders; encoding/window/action selection remains explicit. No core/system, PS2 support or retail compatibility expansion was added.

The primary discovery-to-Vulkan authoring proof uses Signal Yard on NES. Native PS1/N64 tests also evaluate declarative camera/world mappings against independent verified graphics. Their existing provenance boundaries remain unchanged. Incomplete/invalid mappings and unavailable graphics retain native video. [Coordinates](CoordinateDiscovery.md) / [Camera](CameraDiscovery.md) / [Replay](ReplayAndDeterminism.md).

## Milestone 12 reconstruction capabilities

| Existing family | Available observation and demonstrated scope |
| --- | --- |
| NES | Real sprite descriptors, two controlled composites, decoded tilemap/camera, reviewed 3D modules and export/reload |
| Game Boy/Color | SameBoy raw sprites/patterns; decoded world requires a compatible existing decoder |
| Master System | Raw graphics/decoded map; held-out pack reuse with explicit unmatched cells |
| Genesis | Raw sprites/patterns/planes and existing decoded maps; bounded recognition/classification |
| SNES | Supported raw graphics/maps; existing Mode 7/mode limitations remain |
| GBA | Supported raw graphics/maps; affine/bitmap capability remains adapter-specific |
| N64 | Recognized original-protocol world/camera; native roaming sprite-bake/profile/depth acceptance |
| PS1 | Original-homebrew metadata-assisted world/camera; screen primitives remain screen-only; roaming sprite/depth acceptance |

Prior modes/backends remain. Unsupported assets/tiles/camera retain diagnostics/native fallback. No arbitrary retail or PS2 compatibility is added. [Verification](Milestone12Verification.md).

The [SNES retail loader](SnesRetailLoading.md) removes the former ROM-only block for Super Metroid. Its bounded native boot/menu and replay measurements do not raise retail semantic/replacement compatibility levels.

[Private save-file behavior and tests](SaveFilePersistence.md) / [Other emulator integration limitations](EmulatorIntegrationLimitations.md).
