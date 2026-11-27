# PlayStation integration

Milestone 10 adds `ps1` to the existing ares adapter and universal cartridge session. The source pin remains ares v148, commit `0aafd85789215e84e1e43415c07d4c88461b7899`. `adapters/ares/NativePs1.cpp` loads `[Sony] PlayStation (NTSC-U)`, a Digital Gamepad on Controller Port 1, and an executable Disc Tray pak. `cmake/AresNative/CMakeLists.txt` builds the PS1 unity source and m68hc05 component alongside every retained core.

The adapter identifies PS-X EXE contents, validates header/payload/entry bounds before replacing a loaded game, and restricts its public boot family to the original `MRRPS1DEMO` marker. Semantic decoding additionally requires the exact SHA-256 in `profiles/games/ps1-demo.json`. A different marked homebrew build retains native video and raw screen diagnostics, but receives no fabricated world scene.

## Legal boot boundary

The original 512 KiB reset image contains `lui t0,0x8003; jr t0; nop`, followed by zero padding. It invokes ares's existing `CPU::instructionHook` executable loader at `0x80030000`. The original executable starts at `0x80010000`, initializes SP/BSS/CP0/GTE/devices, and calls no BIOS services. This is an original fixture boot mechanism, not Sony firmware, a general replacement BIOS, or a retail disc loader. No external BIOS file is needed for the included game. Disc images, BIOS services, memory cards, save states and arbitrary commercial compatibility are unverified.

## Frame and ownership contract

The native blitter's two frame exits publish one Step observation, including blank startup output. Full VRAM is copied while holding the same upstream lock as the native display copy; CPU-owned command/GTE records are sealed there. The normal host Step snapshot then copies owned regions. The core's software GPU remains threaded and its queues are not drained or rescheduled by capture.

GPU records describe complete pre-raster submissions during the observed CPU interval. They are not claims that every queued primitive has already executed, or that one GTE operation identifies one object. The controlled game's whole frame is submitted during VBlank and checked against its committed telemetry at the next native boundary. Capture on/off tests compare the resulting RAM, framebuffer and audio. Native renderer pointers and Vulkan handles never cross the bridge.

Input, pause, single-frame stepping, reset, audio delivery and lifecycle use the existing adapter. The game is intentionally silent; the real SPU/audio callback remains connected. The upstream refresh hint is rounded to 60 Hz; this is not a new measurement of exact NTSC timing. Digital controls are verified; DualShock analog mode is not enabled.

Rebuild the private native SDK for Milestone 10: the private frame-cost ABI now includes separate PS1 GPU/GTE/VRAM counters. Older DLLs are not substitutes for the matched rebuilt bridge/application package.

Run `ModernRetro3dRenderer.exe --console-demo ps1` or `--console-smoke ps1`. See [building](Building.md), [game](PS1HomebrewDemo.md), [capture](PS1GPUCommandCapture.md), and [verified status](../DEVELOPMENT_STATUS.md).

## Milestone 14 retail-disc path

The adapter additionally accepts validated NTSC-U CUE/BIN sets with an explicit local 512 KiB PS1 BIOS. It uses the existing native disc/BIOS path and nall sector reader; Homebrew Mode remains disabled for retail discs. No firmware is packaged. CUE identity includes all tracks, and Windows paths are normalized for the upstream reader. CHD, other retail regions and arbitrary world/camera recovery remain unsupported or unverified. Boot/menu/gameplay access and repeated-load equality are separate measured checks; current local results include a framebuffer divergence. [Library guide](CommercialGameLibrary.md) / [evidence](Milestone14Verification.md).

## Active experimental backend (November 20, 2026)

The user requested a license-compatible replacement review and restoration of ares if no suitable replacement was found. The [review](PS1CoreReview.md) identified MIT candidates but no qualified replacement for the current integration. Pinned ares v148 remains the active experimental PS1 backend. The former requirement to wait for another emulator is lifted for integration, read-only extraction, renderer/reconstruction work and local compatibility qualification. The executable, library discovery and original-output path were already enabled; no runtime switch or core modification was needed.

The official ares PlayStation core remains experimental. Crash 2's suspected native repeatability limitation and failed evidence remain recorded; restoration does not certify retail compatibility or replay equality. Core repairs, synthetic initialization and relaxed comparisons remain prohibited. [Upstream cross-check and investigation](Milestone15Investigation.md).
