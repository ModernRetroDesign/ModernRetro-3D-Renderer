# Emulator integration

The mock backends implement deterministic fixed-rate stepping and remain available as separate demos. The SameBoy adapter implements the same `IEmulatorBackend` lifecycle and uses the shared fixed-step scheduler. Hardware adapters publish frame-numbered copies of accessible data after each authoritative step and expose memory through bounds-checked reads.

## SameBoy

The optional SameBoy v1.0.5 native DLL executes DMG and CGB cartridges on the same owner thread that captures video, audio, and physical memory. Boot firmware comes from the pinned SameBoy source. ROM loads are validated and staged before replacing the current instance. [Adapter and build details](SameBoyAdapter.md)

Sky Dock is the first verified decoder. It combines original homebrew WRAM telemetry with the actual PPU tilemap and OAM data. The SHA-256 match binds the decoder and profiles to the tested revision. Unmatched ROMs retain original image, input and audio. [Game state decoding](GameStateDecoding.md) · [Memory inspection](MemoryInspection.md) · [Frame synchronization](FrameSynchronization.md)

## ares

The optional ares v148 bridge embeds Famicom, Master System, Mega Drive, Super Famicom and Game Boy Advance core families under one platform host. It validates system-specific cartridge formats, connects the matching controller, publishes RGBA8 source video and native 48 kHz audio, and copies bounded CPU and video regions. Signal Yard and each Signal Relay port require exact game-profile identity for replacement output. [Adapter and firmware scope](AresAdapter.md) · [Compatibility matrix](CompatibilityMatrix.md)

Both emulator families share the cartridge session, configurable SDL controller bindings, audio playback stream and fixed-step application. Native frame rates drive the clock. Pause, single step and reset share the same host controls. The graphics inspector uses common structured observations for the four expanded families, alongside the dedicated NES and Game Boy hardware panels. Future cores can register capabilities and supply original frames independently of semantic decoding. [Multi-system architecture](MultiSystemArchitecture.md) · [Dependency audit](DependencyAudit.md)
