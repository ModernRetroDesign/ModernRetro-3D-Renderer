# Milestone 22 implementation and qualification plan

November 21, 2026. The 838-file checkpoint matches the final Milestone 21 source
inventory before any M22 edit. Its private archive and hashes are recorded under
`test-results/milestone22/baseline-source.private.json`. Baseline Release builds successfully; the full suite passes 68/69 in 256.39 s.
The unchanged `ps1_native` capture comparison differs in initial native video
while matching the logged RAM/audio; three isolated strict reruns pass. Logs
`out/m22-baseline-{build,tests,lasttest}.log` and the three named PS1 rerun logs
preserve both outcomes. This resembles earlier intermittent startup evidence,
not a confirmed new upstream defect or an authorized emulator repair. No test,
initialization or comparison has been changed.

## Scope and reuse

All changes are A (presentation/reconstruction) or B (existing read-only adapter
interfaces). No emulator/core/hardware/source instrumentation or existing game
script is to be modified. New, separately identified owned homebrew variants may
provide cinematic source contracts without changing prior fixture identities.
Native save-state/rewind interfaces remain unavailable; presentation generation
recovery tests cannot substitute for native acceptance D.

Reuse the existing Vulkan texture update/compositor, reconstructed scene and
character paths, M20 text/UI resources, M21 mixer/output, M19 measurements and
analysis recording/profile infrastructure. Original output remains default.
Only verified identity/start/end/timeline mappings with evidence may replace
presentation. Unknown retail cinematic/dialogue/camera semantics retain original
output. Skip inputs always reach the original game normally.

## Decoder candidate audit

Investigate FFmpeg 8.0.1, upstream commit
`894da5ca7d742e4429ffb2af534fcda0103ef593`, as a new optional decoder dependency.
A minimal shared LGPL-2.1-or-later build must disable GPL, nonfree, version3,
autodetected external libraries, networking, hardware APIs, encoders, filters and
unneeded demuxers. Initial target is Matroska/WebM with software VP8/VP9 video
and supported Vorbis/FLAC/PCM audio. Unsupported container/codec/HDR combinations
must fail explicitly. Do not link the installed general-purpose FFmpeg encoding
tool; it may only generate original fixture media. Preserve existing dependency
pins. Audit actual configuration/license exports and distribute matching source,
build instructions and notices with any local release using the shared libraries.
Official review sources: https://ffmpeg.org/legal.html and the pinned upstream
LICENSE.md. Licensing compliance does not establish jurisdiction-specific patent
clearance. No publication/upload is part of this task.

## Incremental work

1. Verify M21 baseline and pinned source/native/private-save identities.
2. Build/audit the selected decoder, implement bounded local media streaming and
   timestamp/color/seek/error tests using owned media.
3. Add pure cinematic state/detection/timeline/camera/subtitle/profile logic,
   with read-only observation, generation handling and safe original fallback.
4. Connect reusable Vulkan textures and M21 audio routing to emulator-frame and
   verified source clocks. Never use replacement media to schedule emulation.
5. Extend ImGui authoring/detection inspection, private validation/save/revert and
   source/replacement previews; reuse existing analysis evidence rather than
   inventing semantic detection from framebuffer/music changes.
6. Add isolated original NES FMV/skip/dialogue and N64 scripted-scene contracts;
   test actual pinned native execution, source authority, GPU presentation,
   cancellation/end/reset/failure and synchronized owned audio.
7. Attempt representative configured local PS1/N64/SNES/GBA cinematic scenarios;
   report unavailable semantics/state restoration without manufactured mappings.
8. Run affected/full regressions and available Debug Vulkan validation, measure
   A/V/decode/upload/layout/queue/memory costs, audit package/licenses/privacy,
   and document every criterion plus conditional acceptance and M23 priorities.

This is a plan, not completion evidence. Final measured results belong in the
implementation report and completion audit.


## Initial native qualification findings

The owned NES sequence publishes 120 active native frames and source ticks at the
expected cadence. Its first run passed timing, skip, pause/preview/reset and 396
frozen RAM/video/audio/frame comparisons. Visual review then found M20's native-UI
suppression safeguard correctly falling back because the new whole-video layer
had not declared its complete opaque coverage to the UI compositor. Those first
replacement counts are not accepted as HD-pixel proof. Preserve the initial log
and image; follow-up acceptance must check actual GPU pixels and UI fallback.

The initial N64 240-step observation ends at source tick 119 with its original
scene still active; a later natural scene occupies 387 native active frames for
180 game-loop ticks. That counter is not a verified fixed-frequency media clock.
This is an integration qualification fact, not a confirmed emulator defect. Use
emulated frames since verified start for the authored six-second camera track
(which tracks the actual source player and holds its final position until source
end), source dialogue IDs for cues, and source ID for end. Duration is explicitly
unknown; do not infer it from loop ticks. Controller tests must hold ordinary
buttons long enough for the original game's polling loop to read them. Do not
change emulator timing, native input interpretation or scripts to satisfy tests.


## Final decoder selection after maintenance/security review

The initial functional prototype used FFmpeg 8.0.1. Before release qualification,
review of the official maintenance/security list selects **8.0.3**, commit
`8ae0b34901ba60a802f183ee75a250a9fc3e09a5`, official source SHA-256
`6136812ea6d4e68bdba27e33c2a94382711cdf4f8602ffef056ff792bd6f9818`.
This is selection of the new M22 decoder dependency before completion, not an
upgrade to any M1–21 dependency or emulator. Keep the prototype SDK, initial
source/evidence and tests; all final claims must name the final SDK/build.
The same narrow software-codec/shared-LGPL configuration is to be rebuilt and
re-audited, including actual runtime codec/protocol/license exports. Source:
https://ffmpeg.org/security.html and the official n8.0.3 release tag. This does
not claim all possible malformed media are safe or establish patent clearance.
