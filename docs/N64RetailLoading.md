# Retail Nintendo 64 loading

The ares bridge now accepts ordinary `.z64`, `.v64` and `.n64` cartridge byte orders, from 4 KiB through 64 MiB in four-byte units. This removes the integration-only `MRRN64` marker/128 KiB restriction for retail cartridges. It does not change the pinned ares v148 revision, `0aafd85789215e84e1e43415c07d4c88461b7899`, or implement any CPU, RSP, RDP, CIC, timing or game fixes. The existing marked demo retains its original direct boot, four-MiB memory exposure, raster handling and rate calculation.

## Boot and media integration (class B)

`N64Media.cpp` calls the **unchanged** `Nintendo64::ipl2checksum`, `cic_detect` and `analyze` bodies from the [pinned upstream MIA source](https://github.com/ares-emulator/ares/blob/0aafd85789215e84e1e43415c07d4c88461b7899/mia/medium/nintendo-64.cpp). CMake derives those functions at build time; the scope verifier compares the generated file against the pinned source. This supplies normal byte-order normalization, region, CIC and cartridge-save metadata. The complete MIA loader is not linked: its general file loader can automatically apply neighboring IPS/BPS patches, and its frontend bundles PIF resources. Neither behavior is part of this bridge.

Retail loading requires an explicit local firmware directory:

```
ModernRetro3dRenderer.exe --rom GAME.z64 --backend ares --system n64 --firmware-root PRIVATE_FIRMWARE_DIRECTORY
```

Use `pif.ntsc.rom` for NTSC cartridges or `pif.pal.rom` for PAL cartridges, exactly 1,984 bytes each. Firmware is supplied to ares through its normal system pak. The adapter records its SHA-256 in configuration identity, but size checking does not certify firmware authenticity. No PIF firmware is embedded in the bridge or added to release assets. The local tests used the NTSC PIF already present in the pinned source checkout; that private resource remains outside public source and packages.

The bridge configures the upstream GPU renderer at SD quality, normal VI processing, eight-MiB Expansion Pak, recompiler enabled, homebrew mode disabled and weave deinterlacing disabled. It selects the corresponding upstream regional system and standard gamepad, then uses the existing normal power/run lifecycle. Retail output retains the full upstream native scanout and refresh-rate hint; the demo-specific horizontal reduction and exact demo clock are not applied to retail cartridges.

EEPROM, SRAM and flash devices use the sizes returned by the unchanged MIA analyzer. The loading campaign below used newly provisioned volatile storage initialized to `0xff`, matching upstream `mia/pak/pak.cpp`; no existing save file was loaded or written in those runs. [Private save-file loading and persistence](SaveFilePersistence.md) is now available separately. There is no host write to CPU registers, RDRAM, CIC execution, random seeds or internal power-on state. Save states remain unavailable.

All new writes are to host-owned ROM/firmware copies, metadata, VFS resources, ordinary option/controller configuration and diagnostic buffers. Existing core source instrumentation is unchanged: no new source hook is needed. Existing read-only snapshot/capture hooks remain separately inventoried; disabling graphics capture does not mean that every integration callback has been removed or establish equivalence with a stock upstream frontend.

## Integration restrictions

The following are `INTEGRATION_LIMITATION`, rather than evidence that a game or the emulator is broken:

- Missing, unreadable or incorrectly sized regional PIF firmware.
- Unsupported cartridge sizes, malformed headers or unsupported/ambiguous regional metadata.
- Disk images, RTC accessories, controller paks and other unconnected accessories. A DD-capable cartridge such as Ocarina of Time is allowed without a disk.
- Private raw cartridge files are now supported under the separate save-file scope. Foreign-format conversion, accessory saves and save-state import/export remain unavailable.
- A Vulkan driver unsuitable for the pinned paraLLEl-RDP renderer.

Unknown IPL checksum handling remains exactly the upstream analyzer's behavior; the host does not invent a boot seed or bypass authentication. PAL and accessory combinations require their own local qualification. Passing loading tests does not establish F3D/F3DEX reconstruction, camera/character/animation semantics or replacement support: unmatched games retain original output.

Failed adapter loads now propagate their diagnostic through the cartridge session, application and compatibility runner. Compatibility reports identify `integration.load-limitation` in subsystem `integration`, with zero executed frames for rejected loads. Historical Milestone 16–20 reports remain unchanged measurements of the old integration; their retail marker rejection is superseded by this loader, not an upstream emulator defect.

## Local qualification

Results, exact content and configuration identities, original input sequences, comparison scope, capture-on/off measurements and regression checks are recorded in [the retail loading evidence](../compatibility/integration-limitations/n64-loading.json). ROMs, firmware, local paths and captures are excluded from that public metadata. Neither successful boot nor a bounded replay is a full-game compatibility claim.

| Tested local cartridge | Measured result |
| --- | --- |
| Super Mario 64 (USA), SHA-256 `17ce077343c6…` | Normal boot and native title output. Original two-repeat recipe passed 4,324/4,324 steps, comparing from step 1,801 with no RAM selections. In separate 2,162-step capture-off/on runs, video, audio and step boundaries match; full eight-MiB RDRAM differs in 252 available snapshots, first at 207. A capture-off/off pair also differs in 183 RAM snapshots, first at 207. Broad RAM equality remains unqualified. |
| Ocarina of Time (USA Rev 2), SHA-256 `49acd3885f13…` | Normal boot and input reaches native name entry. The original two-repeat recipe **diverges in framebuffer at step 1,801**, with 3,963/4,324 total steps executed, both with graphics capture enabled and disabled. A separate-process off/on pair matches available RAM/video/audio digests across 2,162 steps per run; it does not overturn the repeated-load failure. |

These runs use normal upstream cold boot, NTSC PIF SHA-256 `fa7b09795ef1e54461e59f6f2d902368133e3f1cd980e34383e6a780d74beffd`, cold volatile saves and the configuration above. The direct probes have no published RAM/video at the first 49 Mario steps or first 109 Ocarina steps; missing data is recorded as unavailable. Ocarina's separate 300-step boot probe is still marked blocked at its early step-60 capability checkpoint even though later native output is available. No warmup or equality check was changed to turn a failure into a pass. Mario `.v64` and `.n64` loading also matched all tested RAM/video/audio/step digests of the corresponding `.z64` 300-step boot prefix.

Ocarina's [repeatability record](../compatibility/upstream-limitations/oot-retail-replay.json) is a suspected native-runtime limitation with **uncertain cause**, not a confirmed upstream bug or a verdict that the game is broken. The stock upstream frontend has not been tested. No emulator repair is proposed.

Regression results: Release **63/63** (including 30 GPU tests); affected Debug **22/22** with Khronos and synchronization validation (14 GPU tests, no recorded validation errors); independent headless Debug **18/18**. The scope gate confirms 3,633 ares and 637 SameBoy upstream files unchanged, all 24 existing source overlays unchanged, and the three metadata functions unchanged. Dependency notices match their pinned texts; packaging retains the existing license boundaries and excludes proprietary firmware, commercial data and private generated profiles.

The test-only `mrr_n64_retail_probe` executable accepts `ROM FIRMWARE_ROOT RECIPE OUTPUT CAPTURE_0_OR_1`. It executes the complete recipe from normal cold load and records an FNV-1a digest of every available complete exposed RDRAM snapshot, native RGBA frame and audio buffer, including explicit unavailable boundaries. It neither restores a save state nor modifies emulated state. Compare all rows strictly; differences remain failures, and missing observations remain unavailable. Digests are observational checks, not proof of byte-identical internal emulator state.

The previous SDK DLL is preserved. The new integration DLL has a different binary identity; historical recipes keep their original binary digest, while separately named local retail recipes identify the new DLL. Emulator sources, dependency revisions, licenses, original fixture ROMs and historical evidence are retained.
