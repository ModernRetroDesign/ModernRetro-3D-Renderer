# Milestone 15: shared Game Boy sprite interpretation

This continuation removes a renderer-side discrepancy: F10's duplicated Game Boy conversion dropped OAM flips, and neither conversion established complete tall-sprite pairs or active color-mode bank/palette selection. Both F10 and compatibility diagnostics now use the same immutable conversion. This does not establish arbitrary Game Boy game semantics or final PPU composition accuracy.

## Source and state ownership

`gameBoyGraphicsFrame` reads copied OAM, VRAM, LCDC and an explicit active-mode snapshot. It supplies both 4 KiB OBJ pattern banks in CGB mode, masks the ignored low tile bit for 8×16 pairs, establishes consecutive tile rows, preserves whole-object flips, distinguishes DMG/CGB palette selection and records disabled/off-screen objects as hidden. Unknown mode or incomplete physical VRAM is unavailable. The interpretation follows the primary [Pan Docs OAM description](https://raw.githubusercontent.com/gbdev/pandocs/master/src/OAM.md); native scanline selection, pixel priority, timing and original output remain upstream responsibilities.

Physical VRAM capacity and palette availability identify color hardware, not whether a DMG program is currently running in compatibility mode. Pinned SameBoy already provides `GB_is_cgb_in_cgb_mode`; its [implementation](https://github.com/LIJI32/SameBoy/blob/ea667ad79aa28409f034b1fd6da7304e1844750d/Core/gb.c#L1413) reads the existing mode flag. No upstream hook, patch, private structure access or new hardware behavior is needed.

| Component | Class / purpose | State read and written |
| --- | --- | --- |
| `SameBoyBridge.c/.h`, `SameBoyAdapter.cpp` | **B**: public getter exposed as `graphics-mode` snapshot metadata | Reads the public native mode; writes one adapter-owned byte and its existing private cache/descriptor. Capture-off skips this getter and reports metadata unavailable. No native state is written. |
| `GameStateDecoder.hpp`, `HomebrewDecoder.cpp` | **A**: qualified source interpretation | Reads copied arrays/mode; constructs a new `GraphicsFrameState`. Missing/invalid mode remains unknown. |
| `NativeHost.cpp`, `ConsoleSession.cpp` | **A**: remove duplicate conversion | Routes runner and F10 through the shared conversion; existing persistent extractors for other families remain in use. |
| `tests/SameBoy.cpp` | **A/B**: interpretation and authority regressions | Original synthetic graphics/pixel oracle, existing original ROM fixtures and identical controller sequences. No commercial program patch or native initial-state override. |

Three reviewed integration entries were updated in `compatibility/emulator-observation-policy.json`, with the precise public-interface rationale and validation scope. All other integration hashes and the 24 ares overlays remain unchanged. The upstream SameBoy DLL remains SHA-256 `1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b`; revision 1.0.5 / `ea667ad79aa28409f034b1fd6da7304e1844750d` remains pinned.

## Executed focused evidence

The new original pixel oracle covers **48 combinations**: DMG, CGB hardware in DMG compatibility mode, and CGB operation; 8×8/8×16; all flips; and both bank-attribute values. It independently specifies distinct upper/lower pixels in the two physical banks, checks every oriented source index and resulting signature, verifies palette/priority, and checks disabled display plus unknown mode/missing-bank/invalid-size rejection. This is source-index interpretation evidence, not a full scanline renderer comparison.

Release SameBoy tests pass **8 cases / 12,305 assertions**. The original CGB test program verifies the mode is actually CGB. The original DMG program verifies the mode becomes non-CGB even on CGB hardware. Capture-on/off runs compare 96 initialized 36-byte fixture-state, original framebuffer, audio and input/frame observations per model; readiness occurs at frame 86 for DMG and 190 on CGB hardware in these runs. Full unused WRAM differs in 96/96 cold-run frames for each model and remains diagnostic; it was not seeded, overwritten or declared equal. Toggle tests confirm the new metadata is unavailable when capture is disabled.

The four focused checks passed (`sameboy_headless`, `reconstruction_native`, `compatibility_gameboy`, `emulator_scope`), followed by full Release and Debug suites **39/39** each. Logs: `out/m15-gameboy-focused-tests.log`, `out/m15-gameboy-{release,debug}-tests.log`. Subsequent finalized source, including transparent-part recognition and the reference-metric gate, passes **40/40** in both configurations, **22/22** app-free native and **7/7** mock-only. [Final acceptance and exact limits](Milestone15CompletionAudit.md).
