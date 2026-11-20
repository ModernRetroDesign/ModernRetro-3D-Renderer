# Compatibility architecture

Milestone 13 extends the existing cartridge sessions, M11 recordings/replay, exact-ROM decoders, profile runtime and renderer. Compatibility.hpp supplies bounded data models and the incremental runner; NativeCompatibility.hpp connects real SameBoy/ares sessions. The headless CLI and F11 workspace use the same runner.

Each input frame executes on the native owner thread, then captures immutable observations. Checkpoints evaluate independent source/binding references. Repeats cold-load independently; earliest compared raw divergence stops later semantic blame. Cancellation occurs between frames.

Six independent stages cover original emulation, extraction, semantic objects, usable scene, replacement rendering and verified remaster for named scenarios. Headless GPU-resource staging cannot establish hardware rendering. Native geometry rendering cannot establish replacement rendering.

Replacement verification requires a visible, bound replacement observation; merely rendering a native fallback or untouched world cannot promote it. Required bindings must name decoded sources present at the checkpoint. Mark intentionally absent or spawned-later targets optional. Backend/profile revision changes between repeated loads block comparison before another trial is scored.

F11 queues mutations during drawing and executes native stepping/GPU work between renderer calls. Starting a scenario releases the current console cartridge; loading another cartridge releases the scenario host. Existing F9/F10 tools remain the authoring paths.

See [manifests](CompatibilityTestManifests.md), [reports](CompatibilityReporting.md) and [verification](Milestone13Verification.md).

