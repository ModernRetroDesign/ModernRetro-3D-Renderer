# Milestone 28 implementation and qualification report

November 25, 2026. **Mandatory renderer scope and current Windows Release/Debug
qualification are verified.** The overall capability matrix remains PARTIAL for
optional physical HDR/fallback coverage. Broad regression stability is not claimed:
the earlier intermittent benchmark timeout trigger remains unconfirmed. Historical
failures are retained; unavailable hardware/platform coverage is not verified.
M27.5 remains interrupted; N64 and retail/disc PS1 production states stay disabled,
and PS1 disc visual continuation retains its existing restrictions.

## Current source and actual regression evidence

| Candidate | Complete Release | Complete Debug | Interpretation |
|---|---|---|---|
| Four original Debug corrections, plus corrected owned A/V fixture | 154/154, 0 skips, 746.22 s | 154/154, 0 skips, 1494.88 s | Preserved before the later startup recording correction |
| Recording startup correction | 154/154, 0 skips, 752.95 s | 153/154, 0 skips, 1755.29 s | All eleven M28 and GPU cases pass; only project-performance times out at 179.99 s |
| Current constant-validation optimization | **154/154, 0 skips, 753.56 s** | **154/154, 0 skips, 1508.18 s** | Current frozen code; all eleven M28 and available GPU cases pass |

The actual Debug builds use the user's working standard x64 Native Tools prompt.
The final small test rebuild and latest whole Debug build contain no warnings or
C1902. Codex's earlier compiler environment is not investigated or bypassed, and
compiler flags/security settings are unchanged. Recorded source and binary hashes
identify each candidate; the current 500-file verification code manifest is frozen.

The current project-performance case retains its **180-second** acceptance limit,
200 components, 208 files, eight original 2-MiB payloads, twelve retention saves,
eight recoverable generations and 1,000 cached conflict queries. The earlier
failure is a runtime budget failure, not a compiler/hardlink error. The recording
implementation is absent from its link graph. Exact timeout cause remains
unconfirmed. Current complete Debug passes this case at **141.76 seconds**; this
does not establish the cause of the earlier timeout or universal stability.

## Implemented features and measured limits

| Feature | Actual functionality and verification |
|---|---|
| Persistent Vulkan cache | Private bounded `MRRVKC1` envelope; app/renderer/configuration, GPU/driver/API/UUID, actual shader/layout identity, size and SHA checks; missing/corrupt/incompatible fallback, previous-generation recovery and clear. Real cross-process save/reload and actual shader invalidation preserve exact owned pixels. |
| Startup profiling | Bounded host-stage, cache, pipeline, UI/catalog/asset and first successful present-API reports. Real 90/180-entry profile discovery/preparation is measured without skipping validation. OS-loader/cold-disk/scanout costs and unopened stages are explicitly unobserved. |
| Measured startup improvement | Eight balanced fresh-process cache pairs: enabled pipeline median 2.01445 ms, disabled 17.87825 ms, median paired saving 15.76165 ms. Exact pixels/shaders/pipeline counts; OS/driver caches uncontrolled. This proves a local pipeline improvement, not a universal end-to-end startup gain. |
| CRT | Five presets/custom; scanlines, two masks, curvature, glow, softness, bleed, vignette, convergence, brightness and static interlace. Neutral bypass is exact; resize/scaling/scanline/editor-region checks use owned fixtures. Local/profile/project preferences persist. Native baked HUD remains inseparable. |
| Offline Photo Mode | Emulator-free qualified capture inspection; orbit/pan/zoom/roll, perspective/orthographic/FOV, framing/reset and existing visual controls. Named viewpoints bind capture digest, project and profile revision; history, export and fresh-process restore/delete preserve immutable capture bytes. Actual geometry photo output is 1600 × 1200. No unseen geometry or depth-of-field claim. |
| Local video | Project-owned AVI 1.0 uncompressed BGR24 plus optional 48-kHz stereo PCM16, no new runtime codec dependency. Actual runtime/offline/Photo Mode presentation is encoded and independently decoded. Short 30-FPS GPU clips and 30/60-FPS CPU boundary cases are qualified; long/60-FPS GPU throughput and physical playback latency are not. |
| Recording clocks/bounds | Host presentation-API-return CFR selection, explicit held-image duplicates only after a real observed image, two GPU readbacks using the existing fence, four queued videos and 96,000 queued audio frames. Configurable 1..120-second media bound, bounded file size up to 2047 MiB, safe stop/finalization, no-replace publication and integrity metadata. No emulator stepping/timing/state manipulation. |
| Audio | Existing selected mixed/accepted output is copied without changing native/mixer PCM or device delivery. Continuous sample clocks, output epochs, pause/resume and explicit gaps/overlaps remain. Actual short SDR/scRGB marker tests retain the unchanged 50-ms A/V bound and a separate source-audio fidelity check. |
| Optional scRGB | Actual enabled-HDR desktop selects Vulkan format 97/colorspace 1000104002. Numerical grayscale, primaries, UI white, CRT, three actual resizes and explicit SDR restart are tested. Paper-white/peak policy and SDR capture conversion are explicit. Physical panel calibration/gamut, hotplug and separate SDR-only fallback are unverified; HDR10 and HDR video are not implemented. |
| Project/privacy integration | Display/recording preferences, viewpoints/camera overrides and private output references use existing project history/recovery. Private captures, recordings, reports and machine-specific caches remain outside public remaster/release packages; recognized renamed payloads are rejected. |

Detailed controls/policies: [renderer guide](RendererPresentation.md),
[capabilities](RendererPresentationCapabilities.md), [performance](Milestone28Performance.md),
[licensing](Milestone28Licensing.md), [scope](Milestone28ScopeReview.md) and the
[64-requirement matrix](../compatibility/renderer-m28-acceptance.json).

## Confirmed corrections and unresolved timing cause

| Finding | Classification and correction |
|---|---|
| Publication reader empty-content reports | Test defect: Win32 sharing violation 32 was misread as empty data. Compatible read sharing and explicit errors preserve exact bytes; the production publisher is not weakened. |
| Photo AVI exceeds test budget | Fixture/configuration defect: a valid 145,465,666-byte movie exceeded the 128-MiB decoder bound. The existing duration bound is exposed to the CLI; the fixture records one second while retaining all 65 render iterations, photo/bookmark and strict file checks. |
| Missing release license under source overrides | Project configuration defect: use five effective FetchContent source paths. Missing/ambiguous licenses still fail; no notice is fabricated or skipped. |
| Nested authoring rule-pack copy/read/cleanup | Project path-handling defect: consistently reuse native Windows path handling while retaining original canonical confinement, ownership, aliases, exact bytes and rollback. Deep paths are tested without shortening them. |
| Original HDR A/V fixture failure | Fixture defect: independently observed source markers were already 53.2365 ms apart. One owned audiovisual source event replaces separate sample/host thresholds. Actual rendering/mixing and the 50-ms oracle remain. |
| First-video startup backdating | Production presentation defect: the first image at source 100 ms filled earlier bins while audio stayed at 100 ms. Omit unobserved leading intervals from both tracks on the same source grid; record the common offset. Independent decoding gives one genuine image, no fabricated leading duplicates and matching 100-ms source offsets. Pause, duration and missing-video boundaries are tested at 30/60 FPS. |
| Project-performance timeout | Exact trigger unconfirmed. Read-only own-process profiling and a separate diagnostic confirm redundant fixed-rule construction. Reuse the same const regexes and immutable reserved-name table while preserving every input/filesystem/hash check. All 134 corpus outcomes/errors match; an eight-worker regression passes 130 assertions in Release and Debug. Allocations fall from 1.33 million to 300,000 over 30,000 calls. |

Isolated Debug before/after the validation change takes 157.3997 / 168.9256 s.
User CPU falls 9.90625 s, but wall time rises 11.52587 s in this uncontrolled pair.
No wall-time improvement or resolved intermittent timeout is claimed. See
[recording findings](Milestone28RecordingTimingInvestigation.md) and
[project-performance findings](Milestone28ProjectPerformanceInvestigation.md).

## Scope, licensing and remaining qualification

All emulation remains upstream-authoritative. Existing per-system observations,
progress/card/controller/disc restrictions and unsupported restoration claims are
preserved. Original NES/GB controlled prefixes use ordinary inputs/steps; renderer
observation/recording does not alter exposed native outputs within those steps.
Game Boy cold WRAM differences occur in off/off controls before recording and
remain unconfirmed variation, not a diagnosed gameplay bug or recording effect.

Pinned ares v148 and SameBoy 1.0.5 sources/revisions remain unchanged. Existing
shared narrow LGPL FFmpeg 8.0.3 decoder/source/notices requirements remain; it has
no production encoder/muxer. New raw AVI/PCM code is project-owned MIT. Official
releases remain free, no mandatory proprietary/cloud/account dependency is added,
and the three required README AI-agent/human-supervision paragraphs remain verbatim.
Private commercial data, saves/cards, captures, recordings and native experiments
are never uploaded or automatically included in releases.

Final release packaging, notices and effective-source notice tests pass **3/3**,
zero skips, **1.92 seconds** after report reconciliation. The explicit pinned-source
gate passes; current complete suites have no captured VUID/SYNC hazard/Validation
Error. Available validation runs are retained.
POSIX execution, Windows symlink-negative fixture creation denied with 1314,
physical HDR calibration, separate SDR-only hardware, long/60-FPS GPU recording
stress and physical audio/display latency remain unverified. No physical power-loss
durability, universal compatibility or corrected historical native PS1 crash claim.

M29 priorities: finish any remaining reproducible performance-budget qualification;
qualify physical HDR/fallback/hotplug on suitable hardware; measure longer/60-FPS
recording and compression needs before adding an optional licensed encoder; then
address the planned usability/accessibility gaps. No resumed M27.5 investigation,
core upgrade or speculative hardware workaround is authorized by this recommendation.

The baseline identity, cache internals, detailed initial measurements/source inventory
and historical failed runs below are preserved checkpoints. Their earlier "current"
claims are historical, superseded by the dated results above.

## Preserved original implementation checkpoint

# Milestone 28 implementation report — PARTIAL

November 24, 2026. Renderer features are implemented with scoped Release
qualification. **Overall completion/stability is withheld.** New Debug compilation
is blocked by MSVC C1902; existing host publication denials remain. Final executed
regression totals are recorded below. No unavailable test
is represented as passing. M27.5 remains interrupted/incomplete and its native
PS1 crash investigation has not been resumed.

## Baseline and preservation

Branch `master`, HEAD `bddace8792a9e1386b77d8fd4c9fc3acf229eb43`.
All 1,191 starting source files match the preserved M27 source checkpoint
SHA-256 `bdd048ff3f7c1a0688522173d06309a5d5d2051528fb97223f4ba165346d87f4`.
Starting Git state has 150 tracked modifications and 643 untracked paths; later
milestones are working-tree work, not that old HEAD. Nothing is reset, staged,
committed, deleted or uploaded. Before baseline tests, 5,254 earlier evidence/
report files are privately archived with hashes. Incremental archives preserve
subsequent overwritten generated reports and every failed result.

Complete pre-change Release: **128/140**, no skips, 693.17 seconds. Complete
pre-change Debug: **127/140**, no skips, 1833.34 seconds. Twelve shared failures
are denied `create_hard_link` publication in existing profile/authoring tests;
Debug also times out in project performance. No permission/publication workaround.
See [baseline](Milestone28Baseline.md) and [retained ledger](Milestone28Verification.md).

## Implemented renderer work

The existing renderer owns a persistent `VkPipelineCache`. Its envelope is
`MRRVKC1\n`, little-endian metadata length, bounded versioned JSON and actual
driver data. Identity includes app/renderer build, immutable actual shader words,
layout, vendor/device/driver/API and pipeline-cache UUID. Full SHA/size/identity
and native Vulkan header are checked before driver creation. Store bounds are
32 MiB/payload, 128 MiB/directory, 128 entries. Owned-directory markers, file
lease, safe root/path checks, transactional current/previous references,
quarantine and explicit clear preserve unrelated files. A missing/invalid cache
falls back; a driver-rejected validated payload retries empty. Saving follows
device completion, clearing suppresses accidental exit repopulation.

Nineteen earlier fresh-process observations verify actual cold/warm/disabled,
corrupt/recovered, driver/device/UUID/shader rejection, clear and real changed
shader-word identity. All 1100 × 760 fixture pixels are exact. Current public
cache regression independently repeats cold/warm on the final build. Measurements
and actual 90/180-entry catalog discovery/assets are in
[performance](Milestone28Performance.md). Eight balanced fresh-process pairs
verify enabled pipeline median **2.01445 ms** versus disabled **17.87825 ms**,
median paired saving **15.76165 ms**, with exact original pixels. This is a local
pipeline-startup improvement;
**general end-to-end startup speedup is unestablished** with uncontrolled OS/
driver caches. Startup diagnostics report measured scopes and first present API
return, not physical scanout, loader time or unopened game/audio zero costs.

CRT adds scanlines, two mask patterns, curvature, glow, softness, bleed,
vignette, convergence, brightness and static interlace. Five presets plus custom,
profile/local/project settings, logical-row/content-viewport scaling and explicit
game/HUD/editor policies use the existing Vulkan renderer. Neutral bypass is
byte-exact. Static output, resize/aspects, scanline period and opaque editor
exclusion are checked on owned fixtures with synchronization validation.
Native baked HUD cannot be separated; no flashing or physical CRT accuracy claim.

Offline Photo Mode extends the emulator-free viewer and M25 project history.
Orbit/pan/zoom/roll, orthographic zoom, camera reset/framing, visual settings,
object visibility and named viewpoints operate on derived presentation only.
Bookmark identity binds capture SHA, project and profile revision. History,
autosave/reopen, restore/delete and no-overwrite private export are checked.
The full viewer workflow produces an actual **1600 × 1200** photo and preserves
the original capture SHA. Other dimensions/aspects are not universally qualified.
No hidden geometry, native game camera control or depth-of-field implementation.

Recording uses project-owned **AVI 1.0 / raw lossless BGR24 / optional 48-kHz
stereo PCM16**, no new runtime dependency. Two renderer readback slots reuse the
existing fence. Bounded CPU copies go to a worker for encoding/container IO;
completed-frame selection uses steady present-return time. Explicit CFR holds,
rate selection, queue drops, silence and clock discontinuities are counted. Four
queued images, two seconds of PCM, 1920 × 1080, 30/60 FPS, 1–120 seconds and
1–2047 MiB bounds make this a short-clip feature. Resize finalizes the prior size.
Exclusive staged output is only called complete after index/trailer/flush and
publication. Failures retain partial output. Metadata snapshots are locked;
file IO is outside that lock. See [user controls and limits](RendererPresentation.md).

Audio observes the already selected final mixed output only after successful
SDL delivery, preserving original PCM. It does not create an extra mixer,
native step, source clock or selective audio stem. Owned SDR/scRGB short movies
are actually independently decoded: all static pixels exact, animated/video and
440-to-880-Hz audio markers within **50 ms**, exact rational track extents.
Measured offsets include 2.708 / 24.188 ms. A continuation corrects a confirmed
recorder-owned queued PCM tail masking resumed audio. Four decoded 30/60-FPS
frame/mid-frame cut cases pass, preserving original samples/device output.
Paused SDR/scRGB GPU clips pass the unchanged 50-ms marker bound; already encoded
edge audio has at most one-frame quantization. Physical devices and long/60-FPS
throughput stress remain unverified. Offline project/Photo Mode video is reopened
and decoded; static captures deliberately have no audio. The internal cinematic
decoder is Matroska-only; AVI playback uses an external compatible player.

The actual HDR-enabled desktop exposes scRGB and HDR10 pairs. Explicit scRGB
selects **R16G16B16A16_SFLOAT / EXTENDED_SRGB_LINEAR (97 / 1000104002)** only
with observed OS HDR and support. Default/unsupported requests retain SDR.
Default SDR is actually tested here; an unavailable-HDR request on a separate
SDR-only physical configuration is implemented but unverified.
Numeric target tests verify grayscale, primaries, UI white, CRT and readback:
default paper white 200 / peak 1000 nits maps linear 0/.5/1/4/8 to
0/1.25/2.5/10/12.5 scRGB. HDR startup selection and next-launch preference save
are implemented. Three actual resizes retain numeric conversion and an explicit
fresh-process restart returns to SDR. **Physical luminance/gamut/calibration and hotplug/HDR-toggle
continuation are unverified. HDR10/PQ is not implemented.** PNG/AVI normalize at
paper white, clip brighter values and encode SDR; there is no HDR recording or
highlight-preserving tone mapper. No OS HDR setting is changed.

## Native authority and compatibility

All pinned-source checks pass: ares v148 and SameBoy 1.0.5 unchanged, 24 overlays
unchanged, verbatim pinned media derivations retained. Host changes are class B
read-only observation/integration; renderer/photo/cache/recording are class A.
The isolated failed optional FFmpeg tooling attempt is class D, never production.
See [scope](Milestone28ScopeReview.md) and [licensing](Milestone28Licensing.md).

Owned NES and Game Boy fixtures each run two off controls and one recording
on/pause/resume process for 180 ordinary public input/step calls. Every within-step
native frame/RAM/video/PCM check passes. NES complete exposed RAM and publication/
audio/input traces match all three. GB WRAM differs at step 0 even off/off, before
recording activation; native video/PCM/IDs/boundaries/input match. This is a strict
byte difference without established gameplay impact or recording cause; cold
initialization variation remains unconfirmed. No forced RNG/RAM normalization.
No additional commercial games, native save states or extra steps are used.

Existing offline captures, original screenshot output, controller routing,
cartridge/card progress and disc tests are retained. **N64 and retail/disc PS1
production states stay disabled.** The narrow owned PS1 exception and partial
disc visual qualification are not expanded. Historical native PS1 failures stay
unconfirmed; passing normal tests cannot establish their correction.

## Regression and acceptance

| Run | Actual result | Scope |
|---|---|---|
| Baseline complete Release | 128/140, 0 skipped, 693.17 s | Twelve publication denials |
| Baseline complete Debug | 127/140, 0 skipped, 1833.34 s | Same twelve plus project-performance timeout |
| Final complete Release 1 | 137/150, 0 skipped, 762 s | Same twelve plus stale seven-editor assertion |
| Corrected project workflow | 1/1, 80.04 s | Eight unique bindings, actual changed display/recording undo/redo; existing native freeze checks |
| Final complete Release 2 | **138/150**, 0 skipped, 767 s | Exactly the twelve pre-change publication failures; all ten new targets pass |
| Continuation complete Release 3 | **139/151**, 0 skipped, **748 s** | Buffered-pause correction and new scRGB recording target; all eleven new targets pass; same twelve pre-change publication failures |
| Final ordinary Debug build | **Failed C1902** | Scene.cpp / DemoPresentation.cpp program database manager mismatch; no current new Debug suite |

`continuation-debug-build-01` repeats the ordinary full Debug build after the
pause/resize changes and confirms the same C1902 failures. No compiler/PDB/debug-
format/security repair is attempted. Current Debug code remains unverified.

The 12 final failures are `vulkan_savestate_gameboy`, `vulkan_savestate_ui`,
`vulkan_savestate_audio`, `vulkan_savestate_cinematic`, `vulkan_savestate_ps1`,
`vulkan_audio`, `vulkan_cinematic`, `vulkan_cinematic_n64`,
`compatibility_vulkan_acceptance`, `vulkan_art`, `vulkan_character_n64` and
`vulkan_character_ps1`. Each reports the inherited denied hard-link publication.
No permissions or comparisons are changed. Project performance passes in
170.68 / 153.01 seconds against its existing 180-second limit. The corrected
project workflow passes again in 74.40 seconds inside the full repeat. Ordinary
disc observation passes in 38.95 seconds; that does not fix the historical
unconfirmed native failure or qualify broader PS1 visual gameplay.

Current cache, CRT, recording and HDR owned probes explicitly enable available
Vulkan validation/synchronization validation. Final logs contain no new VUID or
synchronization diagnostics. Generic Release smoke tests that report validation
disabled are not relabeled as validated. New Debug code remains unverified;
the pre-change Debug run is historical evidence only.

The first complete Release run and all earlier failed attempts remain retained.
The 64-row matrix `compatibility/renderer-m28-acceptance.json` and final
source/evidence catalogs distinguish Release qualification, partial scope and
unavailable Debug/physical-device validation. New tests include four CPU targets
and six public renderer/native workflows; all image/audio comparisons remain
strict. A stale seven-editor assertion is corrected to eight unique production
bindings and actual display/recording edits through undo/redo, preserving all
existing native freeze comparisons. No test is removed to manufacture green.

After the production-frozen full repeat, an additional CPU-only package test
checks actual blocking privacy findings for a marked AVI/cache renamed as
`.webm`, and rejection of all nine new private JSON formats (**1/1, 25.33 seconds**). This is additional
affected-test coverage, not another full-suite pass. The successful local runtime
package is separately validated by its complete allowlist/hash/source/notices
gate; the private manifest and archive SHA are retained and nothing is uploaded.

## Files and Milestone 29 recommendation

New implementation: `PipelineCache.hpp/.cpp`, `Startup.hpp/.cpp`,
`Display.hpp`, `DisplayJson.hpp`, `Display.cpp`, `DisplayColor.cpp`,
`VulkanCache.cpp`, `VulkanDisplay.cpp`, `VulkanDisplayOutput.cpp`, CRT shaders,
`Photo.cpp`, `Recording.hpp/.cpp`, `Avi.hpp/.cpp`, `VulkanRecording.cpp`.
Integration touches existing renderer/pipeline/swapchain/readback, scene/profile
JSON, offline viewer/history, host mixed-output observation and project bindings.
CMake build identity/test registration, private-content guards, new CPU/GPU/
workflow tests and public docs complete the increment. The final source manifest
lists every exact changed/added path against M27; earlier work is preserved.
See [the complete source inventory](Milestone28SourceInventory.md). The 64-row
matrix records **60 IMPLEMENTED_AND_VERIFIED / 4 PARTIAL** requirements, scoped
to the named evidence rather than universal emulator/device qualification.

M29 should prioritize an authorized healthy Debug build environment and a full
green regression campaign, honest measurement of remaining publication/timeout
constraints, physical HDR calibration/hotplug and separate SDR-only fallback
qualification, and long/60-FPS recording stress, then measured codec/compression needs. No automatic
compiler/security repair or resumed M27.5 crash investigation is authorized by
this recommendation. Native emulator defects remain upstream-owned. Independent
renderer work may continue with these gates and limitations visible; overall
stability and M28 full completion must not be claimed.
