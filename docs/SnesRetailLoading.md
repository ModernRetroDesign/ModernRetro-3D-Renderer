# SNES cartridge-board and save-RAM loading

The bridge supports ordinary **LoROM and HiROM**, with or without cartridge save RAM, through unchanged pinned ares v148 (`0aafd85789215e84e1e43415c07d4c88461b7899`). It removes the old ROM-only LoROM rejection that stopped Super Metroid before execution. It does not repair CPU, PPU, SPC/DSP, memory mapping, timing or gameplay.

## Media integration and boot (class B)

`SnesMedia.cpp` reuses the **unchanged** `SuperFamicom::analyze` and its 20 following metadata helpers from pinned `mia/medium/super-famicom.cpp`. CMake derives those functions and their declarations directly from the pinned file. It also includes the unchanged `mia/Database/Super Famicom Boards.bml`. The wrapper gives the analyzer ownership of its ROM exactly as MIA's normal loader does; metadata helpers read that same owned image. No general MIA file loader, automatic IPS/BPS patching, sidecar manifest override, cartridge database override, chip-firmware injection or save-file write is linked.

The resulting board attribute, region, normalized ROM, manifest and declared SRAM size become ordinary ares VFS resources. Ares's existing `Cartridge::loadBoard`, `loadROM`, `loadRAM` and bus implementation own all address mapping and mirroring. The integration adds **no bus callback, CPU-state write or mapper implementation**. Standard regional system selection and controller connection use existing upstream interfaces. Accurate PPU, original raster cropping, native video/audio delivery and existing observation boundaries remain unchanged.

Ordinary cartridges require an explicit local **64-byte SPC700 `ipl.rom`** under `--firmware-root`:

```
ModernRetro3dRenderer.exe --rom GAME.sfc --backend ares --system snes --firmware-root PRIVATE_FIRMWARE_DIRECTORY
```

This is normal sound-processor firmware, not a host substitute for emulated execution. The adapter checks size and records its SHA-256; it cannot certify authenticity by size alone. Local qualification uses the IPL already present in the pinned source checkout, SHA-256 `c95f88b299030d5afa55b1031e2b5ef2dff650c4b4e6bb6f8b1359436521278f`. That firmware remains outside public source and packages. There is no boot bypass for ordinary cartridges.

The exact original Signal Relay SNES and Mode 7 diagnostic hashes, plus the existing Signal Relay UI fallback fixture (only padding byte 0x7000 XOR 42), retain their original minimal board description and original idle-SPC program. Their bytes and previously accepted behavior are preserved; that lab bootstrap is not applied to Super Metroid or arbitrary retail media.

## Cartridge SRAM and observations

The loader allocates the exact SRAM size reported by the pinned analyzer and supplies `save.ram` through the VFS. Empty save storage is filled with `0xff`, matching upstream `mia/pak/pak.cpp` empty-media provisioning. This is ordinary cartridge-media initialization, not forced CPU/WRAM/ARAM/register/RNG state. Super Metroid receives **8 KiB** on the upstream **LOROM-RAM** board.

The game and upstream bus own SRAM reads/writes. An added `save-ram` observation uses the upstream cartridge debugger's **read** interface to copy the complete SRAM device after native boundaries. Its base is physical device offset zero, not a replacement CPU bus map. Capture disabled still publishes ordinary WRAM and SRAM snapshots; graphics regions remain unavailable under the existing policy. No debugger write callback is invoked.

The loading campaign recorded below used **cold and volatile** storage. [Private save-file loading and persistence](SaveFilePersistence.md) is now available for normal desktop play and explicit private-root runs; those later results are recorded separately. Save-state import/export remains unavailable.

## Integration restrictions

The runner reports rejected loads as `integration.load-limitation` in subsystem `integration`, with zero executed frames. Application diagnostics also carry the adapter's `INTEGRATION_LIMITATION` reason. The following are loader/integration limits, not a conclusion about upstream game compatibility:

- Only ordinary LoROM/HiROM and their RAM variants, 32 KiB through 4 MiB, in 32-KiB units. A standard 512-byte copier prefix is accepted and removed by unchanged MIA analysis; the original file's hash remains its public adapter identity.
- At most 128 KiB of declared SRAM. Ambiguous/unsupported headers or board resources that do not connect at their declared sizes are rejected.
- Coprocessor, expansion, RTC, Super Game Boy, satellite, interleaved and other unsupported board/accessory paths need separate integration and qualification. No missing chip firmware or hardware behavior is invented.
- The SPC IPL must be available locally; ordinary SNES loading requires the 64-byte IPL even when a particular game is silent. PAL behavior needs separate retail qualification.
- Raw private SRAM files are now supported under the separate save-file scope. Foreign-format conversion and save states remain unavailable. Native loading does not establish semantic reconstruction, world/camera/animation recovery, or replacement support for retail games.

Historical Milestone 14–20 Super Metroid reports remain unchanged zero-frame measurements of the old loader. They do not establish an ares emulation error. Current bounded acceptance is recorded separately in [the integration evidence](../compatibility/integration-limitations/snes-loading.json).

## Qualification

The public original test cartridge verifies LoROM and HiROM SRAM through real CPU instructions, with both capture modes and both copier-prefix cases. The cartridge writes `0x5a` to its mapped SRAM, reads it back into WRAM, and leaves all remaining SRAM bytes at the normal empty-device value. These tests use original test code and an original idle-SPC fixture; they are mapping tests, not retail boot evidence. They also check missing firmware and unsupported DSP metadata fail without replacing the active cartridge.

The local `mrr_snes_retail_probe` accepts `ROM FIRMWARE_ROOT RECIPE OUTPUT CAPTURE_0_OR_1`. It executes the full original input recipe from ordinary cold load and records FNV-1a digests of all available 128-KiB WRAM, cartridge SRAM, native RGBA and audio buffers, together with frame boundaries and unavailable observations. It never changes emulated memory or normalizes differing bytes. Its digests do not prove full internal-state equivalence, and arbitrary cold-load RAM equality remains unqualified.

Exact results, uncertainty, reproduction and regression checks are in the linked evidence. ROMs, IPL, captures, raw state, private paths and experimental binaries remain local. Dependency revisions, licenses, original fixtures and the previous N64 SDK/evidence are preserved.

The tested Super Metroid Japan/USA En/Ja cartridge, SHA-256 `12b77c4bc9c1…`, now executes **4,324/4,324** steps of the original two-repeat recipe. Native output reaches the **SAMUS DATA** save-slot menu. This establishes bounded boot/menu and native-video replay behavior, not completed gameplay or retail reconstruction. The original comparison starts at step 1,801; no RAM selection or independent semantic reference was added to that recipe and no comparison was relaxed.

With final integration DLL SHA-256 `2aa036428e3285009e94df2d2d0df24c604f75d1f244ca2041e6e61f333916e8`, independent capture-off/on and off/off pairs each execute **2,162 steps per run** with the same original inputs. All available full WRAM (128 KiB), SRAM (8 KiB), native RGBA, audio and step digests match in those pairs. Initialization is ordinary upstream cold power with the local IPL and normal empty SRAM, without a save-state restore or forced random seed.

An earlier integration build's cold-load pair differed in WRAM and audio, while video and SRAM matched. Those traces remain preserved in the [cold-load qualification record](../compatibility/native-limitations/snes-cold-load.json). Pinned ares randomizes WRAM, APURAM and DSP registers at cold power; this does not by itself establish the cause of every audio difference. Matching final pairs do not establish an emulator fix or arbitrary initialization/full-state/save-state equivalence.

Missing IPL and a 63-byte IPL are both rejected as `integration.load-limitation` with **0/2,162** executed steps. The public controlled map tests pass **226 assertions**, including explicit rejection of unsupported extra device resources. The original unmatched-profile UI fixture still has no replacement profile and retains original video under its historical lab boot.

Final regressions: **63/63 Release** (30 GPU tests), **22/22 affected Debug** (14 GPU tests) with Khronos/synchronization validation and no recorded validation errors, and **18/18 independent headless Debug**. The first Release run's unmatched-homebrew bootstrap rejection is retained in the evidence; the final run passes its unchanged original test. The scope gate confirms all 3,633 ares and 637 SameBoy source files unchanged, all 24 existing observation overlays unchanged, all three N64 and 21 SNES derived metadata functions unchanged, and the complete SNES board database unchanged. Notices and licenses retain their pinned texts.

Rebuild the native bridge from the same pinned source when building this adapter. Historical experimental SDKs retain their historical loader behavior; qualification here applies to the integration binary identified above. The prior N64 SDK remains available for reproducing its original evidence.
