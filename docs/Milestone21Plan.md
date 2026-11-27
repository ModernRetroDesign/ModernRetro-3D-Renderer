# Milestone 21 implementation and qualification plan

November 21, 2026. Baseline Release build passed; all 64 existing tests passed
in 230.23 seconds, including Vulkan, native consoles, extraction, reconstruction,
replacement, profiles and packaging. Local logs are `out/m21-baseline-build.log`,
`out/m21-baseline-tests.log` and `out/m21-baseline-lasttest.log`. The 770-file
source checkpoint matches the completed save-persistence source without changes;
its archive and per-file hashes are recorded privately under
`test-results/milestone21/baseline-source.private.json`.

## Audit and decisions

The existing ConsoleSession owns one SDL3 float stereo 48 kHz AudioStream,
with a 100 ms queue ceiling. SDL performs device conversion. SameBoy's existing
sample callback returns mixed stereo at the configured 48 kHz. The pinned ares
host sums its public output streams into the existing 48 kHz stereo frame buffer.
Neither adapter exposes verified music/SFX stems. Native selective suppression
is therefore unavailable. A music ID cannot authorize suppression of mixed PCM.
Controlled separated application buses can test the capability gate; acceptance
test B on these native emulators must remain explicitly unsupported.

Original audio remains the default. Full replacement is explicit and labels
that all original sounds are muted. Overlay is a separate explicit duplicate-risk
policy. Missing/invalid replacements retain original audio. Replacement state is
independent of rendering and must never write emulator memory or change native
timing, hardware, configuration, saves or inputs.

Existing FrameState provides optional positions and a camera, but animation is
not an audio-event source. Read-only memory and verified source-owned homebrew
packets can provide music IDs and effect counters. Retail IDs remain unverified
until independently qualified. Existing analysis recordings can inform candidate
investigation but do not prove audio identity. All current native adapters lack
save-state/rewind restoration; test E remains unavailable. Presentation timeline
discontinuity tests exercise the audio policy without claiming native restoration.

The independent deterministic mixer uses bounded voices, resident SFX and two
music stream rings, smooth buses, explicit clock generations, spatial coordinates
from existing Vec3/listener conventions and optional replacement-only filters.
Disk decoding and resampling occur on producer threads; playback never opens
files. SDL remains the sole desktop output manager. Queue backpressure must
bound latency without changing execution of emulator frames.

New decoder-only dependencies are permitted by the supplied milestone. Vendor
unaltered dr_wav/dr_flac from dr_libs revision
`e381981afa52800b9a3864df548353ff67252fbc` and stb_vorbis from stb revision
`6b5799bae8a1fe3792691ef4b72ae26434c3e799`; exact file hashes and upstream license
texts accompany them. These are additions, not upgrades of existing dependencies.
Use the permissive upstream license alternatives and reproduce required notices.
No emulator SDK, overlay or hardware-emulation source changes are planned.

## Incremental verification

1. Implement and test real WAV/FLAC/Vorbis decoding, channel/rate conversion,
   bounded streaming, mixer buses, original identity, suppression gates, loops,
   fades, voices, spatial audio and generation/pause/fast-forward policies.
2. Add versioned, identity-bound audio profiles, transactional asset activation,
   verified observation mapping, safe fallback and existing ImGui authoring.
3. Add isolated original homebrew audio content and licensed replacement assets;
   exercise real pinned emulator observations and compare authority with playback
   enabled/disabled. Preserve every existing fixture digest.
4. Measure decode/mix/output queue/transition costs using the M19 statistics,
   test device changes, sustained streaming and available private retail PCM.
5. Run affected Debug/Khronos validation, headless and full Release regressions,
   the pinned-core scope gate and release/license/privacy checks. Publish measured
   results separately from unsupported capabilities and unexecuted acceptance.

This file records the implementation plan and observed baseline, not completion
of Milestone 21. Final results belong in the audio implementation report.
