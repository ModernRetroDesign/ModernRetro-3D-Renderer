# Project boundaries

"ModernRetro3dRenderer does not develop, repair, or modify emulator hardware-emulation behavior. Emulator cores are upstream dependencies. Changes are limited to integration, read-only instrumentation, and interfaces that preserve original emulation semantics. Suspected emulator defects must be documented rather than fixed within this project."

- The emulator owns CPU/hardware execution, console memory mapping and bank switching, system/audio timing, native video, gameplay, physics, collision and game AI. The renderer may observe and interpret outputs, reconstruct scenes/cameras/objects and replace presentation through profiles and Vulkan.
- Do not repair instructions, mappers, GPU/PPU/RDP accuracy, missing hardware or audio timing. Do not patch commercial games, mutate observed memory, substitute synthetic initial state/RNG seeds or change execution to manufacture compatibility or deterministic replay.
- Prefer public upstream interfaces and adapter-side observation. Every necessary source instrumentation change needs a narrow, separately reviewable patch; a documented reason the public interface is insufficient; pinned source identity; an account of all state it reads/writes; and tests of original behavior with instrumentation both enabled and disabled. Do not infer harmlessness from a patch being called a hook.
- Preserve emulator authority, existing working milestones, local evidence and user work. Checkpoint before recovery. Classify changes A (renderer/reconstruction), B (integration/read-only instrumentation), C (emulation behavior change, prohibited), or D (uncertain, isolate pending investigation). Reverse only confirmed C changes and their necessary integration plumbing.
- Record suspected upstream failures as `UPSTREAM_EMULATOR_LIMITATION`, including revision/content identity, reproduction, evidence, expected/observed behavior, instrumentation-off result, uncertainty and reconstruction impact. A replay difference alone does not establish a broken game or a confirmed upstream bug. Never silently relax comparisons or promote unavailable reconstruction to verified.
- Preserve dependency revisions unless the user separately authorizes an upgrade. No emulator-core patches, upstream submissions, new emulator integrations or commercial-data publication are authorized by a rendering milestone.
- The November 20, 2026 user request restores pinned ares PS1 as the active experimental backend after the replacement-core review. PS1 integration, read-only extraction, renderer/reconstruction work and honest local compatibility qualification may continue without waiting for another core. Preserve original output, controlled fixtures and recorded replay failures. Emulator repairs, forced initialization and comparison relaxation remain prohibited; this fallback does not authorize adding/upgrading a core. See docs/PS1CoreReview.md.
- Run the affected build/native/2D/N64/PS1/SameBoy/extraction/reconstruction/replacement tests and available Vulkan validation. Report actual results and limits. Byte-identical authority claims must name the tested configurations, frames, inputs, memory/video/state scope and initialization; unsupported save-state equivalence stays unavailable.
- Keep the project free and open source. Retain required dependency notices and license boundaries. ROMs, BIOS, private captures, local paths and experimental native binaries remain outside public source/fixtures and are never uploaded automatically.
- Follow the supplied Milestone 22 specification and docs/Milestone22Plan.md while preserving Milestone 16–21 evidence and scope rules. Cinematic/video/camera/dialogue and audio replacement are presentation only: original scripts, controls, hardware timing and native PCM remain emulator-owned. Keep original output available, require verified source identity/boundaries/clocks and verified separation for selective audio suppression, and never modify emulator execution to synchronize media. The independent optional FFmpeg 8.0.3 decoder is the only new M22 runtime dependency; preserve its narrow shared-LGPL build and corresponding-source/notices gate. Native save-state/rewind interfaces and retail cinematic/dialogue semantics remain unavailable where not actually exposed/verified. Keep measured acceptance separate from plans and renderer notification tests. Do not invent emulator work to satisfy a milestone or treat archived experiments as approved fixes.

See [scope audit](docs/Milestone15ScopeAudit.md), [initial investigation](docs/Milestone15Investigation.md) and [emulator integration](docs/EmulatorIntegration.md).

## Local-only application policy

ModernRetro3dRenderer is a local-only application. Game Mode runs a local game
through its supported emulator backend while the renderer handles presentation.
The Captured Scene Editor inspects and edits captured presentation data without
running the game. Both workflows use local resources; neither is an online or
offline connectivity mode.

Do not add runtime networking, accounts, multiplayer networking, cloud services,
telemetry/analytics transmission, automatic update checks, crash-report uploads,
remote asset downloads, network authentication, background requests or mandatory
internet access. Diagnostics are explicitly exported to local files and are never
transmitted by the application. Development-time dependency acquisition is
separate from production runtime operation; do not add network packages.

Use Captured Scene Viewer, Captured Scene Editor, Scene Capture, Captured Photo
Mode, Captured Scene Rendering and Captured Scene Library in user-facing text.
Existing internal identifiers, CLI options, schemas, project keys and historical
evidence may retain `offline` for compatibility. Do not introduce an Offline Mode.

## Regression workflow

Use tools/regression.py and docs/RegressionTestingWorkflow.md for evidence-preserving test selection. Review the actual diff and print the selected/excluded plan before execution. Small labels, help text and translations use targeted quick checks; small layout edits add affected navigation and actual UI rendering checks. Use the reviewed ui-text/ui-layout scopes and record the cosmetic diff review in --reason. Do not run full Release/Debug suites merely for wording, a small layout edit, or the addition of a focused regression test. Prefer extending existing coverage where appropriate. A cosmetic scope must not conceal changes to behavior, routing, lifecycle, persistence, validation, formats, synchronization or dependencies.

Completed features require subsystem plus transitive integration coverage. Milestones and significant integration changes still require one complete applicable Release and Debug gate. Unknown runtime paths and cross-cutting adapter, storage, serialization, security, build/compiler/dependency changes remain conservative full coverage. New or changed test definitions join targeted selections with their dependencies and fixtures; review their commands/properties without weakening assertions or limits. Exact failed-result reruns remain diagnostic and do not expand solely because unrelated registrations changed. Workflow-selection/documentation maintenance can use orchestrator contracts, owned CTest fixtures and plan-only real catalogs when application execution and resource-safety rules are unchanged; changes to the executor or shared-resource guarantees require broader validation.

Extended/repetition campaigns need a specific reason. Do not repeat a successful identical full suite without recording the actual reason; do not replace required full gates with targeted passes. For small changes, use the affected supported configuration(s); both full configurations are not an automatic per-edit requirement. Report any unavailable Debug build as unverified and do not change compiler flags/security settings to manufacture a pass.

Keep native/GPU/benchmark/shared-filesystem tests exclusive through the wrapper; raw blanket CTest parallelism is not qualified. Preserve original failures before discovery/reruns and use immutable result-based failed selection. Build affected targets in the existing supported environment first; the wrapper runs identified existing binaries and does not assert unbuilt source freshness. Do not disable/relax assertions, performance limits, compatibility/privacy gates or emulator authority to obtain passing statistics. A recorded failed full gate remains unqualified even when targeted reruns pass.
