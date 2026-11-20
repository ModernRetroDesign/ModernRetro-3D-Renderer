# Emulator integration

The emulator owns original CPU/hardware execution, memory mapping, timing, video/audio and gameplay. This project owns integration, read-only observation, interpretation and presentation. Hardware-emulation repairs, forced native initial state and commercial-game patches are outside scope. See the permanent [AGENTS.md rules](../AGENTS.md) and [Milestone 15 scope audit](Milestone15ScopeAudit.md).

`graphicsCapture(false)` disables private graphics observation while native stepping, input, CPU snapshots, original video and audio continue. Disabled graphics data is unavailable. It does not remove all integration callbacks or promise stock-frontend/full-state equivalence. Tests preserve native randomized unused memory and state their measured scope. Suspected native limitations use `UPSTREAM_EMULATOR_LIMITATION`, with reproduction and uncertainty recorded; [Crash 2's record](../compatibility/upstream-limitations/crash2-replay.json) is suspected, not a confirmed upstream bug. Further PS1 retail work remains deferred.

The reviewed integration/overlay inventory is `compatibility/emulator-observation-policy.json`. Run `python tools/verify_emulator_scope.py --self-test`, adding `--ares-sdk SDK` and paired source/archive options to check generated overlays and exact pinned upstream files. Hash agreement is a review gate; the documented native on/off regressions remain necessary.

The mock backends implement deterministic fixed-rate stepping and remain available as separate demos. The SameBoy adapter implements the same `IEmulatorBackend` lifecycle and uses the shared fixed-step scheduler. Hardware adapters publish frame-numbered copies of accessible data after each authoritative step and expose memory through bounds-checked reads.

## SameBoy

The optional SameBoy v1.0.5 native DLL executes DMG and CGB cartridges on the same owner thread that captures video, audio, and physical memory. Boot firmware comes from the pinned SameBoy source. ROM loads are validated and staged before replacing the current instance. [Adapter and build details](SameBoyAdapter.md)

Sky Dock is the first verified decoder. It combines original homebrew WRAM telemetry with the actual PPU tilemap and OAM data. The SHA-256 match binds the decoder and profiles to the tested revision. Unmatched ROMs retain original image, input and audio. [Game state decoding](GameStateDecoding.md) · [Memory inspection](MemoryInspection.md) · [Frame synchronization](FrameSynchronization.md)

## ares

The optional ares v148 bridge embeds Famicom, Master System, Mega Drive, Super Famicom and Game Boy Advance core families under one platform host. It validates system-specific cartridge formats, connects the matching controller, publishes RGBA8 source video and native 48 kHz audio, and copies bounded CPU and video regions. Signal Yard and each Signal Relay port require exact game-profile identity for replacement output. [Adapter and firmware scope](AresAdapter.md) · [Compatibility matrix](CompatibilityMatrix.md)

Both emulator families share the cartridge session, configurable SDL controller bindings, audio playback stream and fixed-step application. Native frame rates drive the clock. Pause, single step and reset share the same host controls. The graphics inspector uses common structured observations for the four expanded families, alongside the dedicated NES and Game Boy hardware panels. Future cores can register capabilities and supply original frames independently of semantic decoding. [Multi-system architecture](MultiSystemArchitecture.md) · [Dependency audit](DependencyAudit.md)
