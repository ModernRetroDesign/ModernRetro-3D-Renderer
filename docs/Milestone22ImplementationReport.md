# Milestone 22 implementation and qualification report

November 21, 2026. Independent cinematic presentation is implemented on the existing
renderer, UI/dialogue and audio systems. Original scripts, native controls, game
progress, hardware timing and PCM remain emulator-owned. Qualification is specific
to the named configurations and tests below. Native save-state/rewind acceptance
and verified retail cinematic replacement remain unavailable; neither is marked
complete. See the [55-criterion audit](Milestone22CompletionAudit.md),
[guide](CinematicPresentation.md) and [owned contracts/scope review](CinematicHomebrew.md).

## Implemented behavior

The optional bounded producer decodes local video/audio independently of emulation.
Timestamped frames update one reusable Vulkan texture; existing M20 compositing
supplies aspect policy, transitions, subtitles, speakers and portraits. Existing
M21 audio buses and the sole SDL device provide Original, explicit full-bus
replacement, Overlay and capability-gated selective policy. Native mixed PCM
cannot authorize selective music suppression. Buffering, unsupported semantics,
late/short media, failure, unknown world and invalid profiles preserve Original.

Read-only source identity/active/position/skip/scene/dialogue and bounded guards
feed a pure epoch controller. Verified source clocks, rational native frames since
an observed start and explicitly approximate authored timing are distinct. Native
end/skip always wins. Pause, independent paused preview/seek, reset, fast-forward,
backward-frame/generation notifications and duplicate-event handling are covered.
An exact-contract paused profile edit may retain a previously observed start;
unknown or changed-contract starts cannot be manufactured. Native restoration is
not implemented because no public native state API exists.

Current-frame qualified geometry/camera enables authored cut/linear/smooth camera
tracks, FOV, exposure and source-object tracking. Existing mesh, skeletal and
directional-sprite character presentation and lighting remain available. Screen-only
or unqualified worlds cannot authorize alternative cameras. Dialogue remains
profile/source-ID driven; OCR, commercial semantic extraction and automatic
translation are not claimed.

Version 1 cinematic profiles have a formal structural JSON schema and stricter
typed cross-reference/evidence/finite-number/path/resource validation. The panel
offers structured fields, asset/rights metadata, source inspection, timeline table,
camera/cue/time editing, full JSON, Original/Replacement/Compare, preview and private
Save As/revert. Invalid activation retains the previous prepared profile. Optional
local evidence is bounded scalar data, not commercial frame/PCM/dialogue export.

## New decoder and license boundary

Final decoder: **FFmpeg 8.0.3**, commit
`8ae0b34901ba60a802f183ee75a250a9fc3e09a5`; official source archive SHA-256
`6136812ea6d4e68bdba27e33c2a94382711cdf4f8602ffef056ff792bd6f9818`.
The unmodified shared-library build disables GPL, nonfree, version-3-only features,
network, hardware backends, external codecs, encoders and standalone programs.
Actual library exports report LGPL 2.1 or later and exactly VP8, VP9, Vorbis, FLAC
and PCM-S16LE decoders, Matroska/WebM demuxing and file-only input protocol.
The SDK audit checks 145 runtime/import/header hashes plus source/license/build
material. All five libraries expose the same reviewed configuration.

Real tested combinations are WebM VP8/Vorbis, Matroska VP9/FLAC and Matroska
VP8/PCM16. The enabled decoder set permits other compatible combinations, but the
full cross-product is not separately qualified. H.264, PQ/BT.2020 and corrupt/missing
inputs reject. MP4/H.264/HEVC/AV1, native movie middleware, network and arbitrary
image sequences are not supported. Bounds are 1 GiB, two hours, 3840×2160 and
1–120 fps; 4K real-time performance is unmeasured.

SDR matrix/range and supported transfer conversion produce sRGB RGBA8 for the
existing sRGB GPU path. Missing metadata has visible SD-BT.601/HD-BT.709,
BT.709-primaries/transfer, limited-range assumptions. Owned final video explicitly
tags limited BT.709 matrix, sRGB transfer and BT.709 primaries. Initial encoder
metadata omission was found by the HDR test and corrected through explicit
conversion/remux; earlier assets/evidence remain private. GPU colors are compared
to the **actual final decoded** reference, not an assumed encoder color.

Release packaging requires matching five shared DLLs, source archive, full LGPL
terms, build script/configuration, changes record and SDK hashes. A decoder-linked
application lacking corresponding source is rejected. Notices and the in-app panel
identify FFmpeg; users may replace/debug its shared libraries. Existing project
and upstream license texts are unchanged. The separate local FFmpeg 8.0 encoder is
only a fixture build tool and is never linked or shipped. This is a software-license
audit, not jurisdiction-specific patent clearance. Primary references:
[FFmpeg legal guidance](https://ffmpeg.org/legal.html),
[8.0.3 source identity](https://github.com/FFmpeg/FFmpeg/commit/8ae0b34901ba60a802f183ee75a250a9fc3e09a5),
[maintenance/security list](https://ffmpeg.org/security.html).

The initial functional prototype used 8.0.1. Before release qualification the
official maintenance/security review selected 8.0.3 for this **new** dependency.
Prototype SDK/source/logs are retained. No M1–21 dependency or emulator was upgraded.

## Native owned acceptance

Acceptance A/B uses a separate original NES cartridge with a source-owned 120-frame
tile movie and two dialogue IDs. This proves replacement of a verified pre-rendered
source sequence; it is not proof of native compressed retail FMV decoding. Native
Start/B controls begin/skip it. The HD replacement, embedded audio, captions and
portraits follow source ticks and stop on native end. Four skip timings, pause,
independent preview/seek, reset, Save As/invalid activation/revert and real 4:3/wide
window changes are tested. Actual native completion counters must advance exactly
once per natural end or skip.

Acceptance C uses the separate original N64 MRR9 scripted scene with exact hash
`2d8621a350371b7215571856c964791c318b14a33b3024770e89136446ecd088`.
It reuses submitted geometry, source object transforms, existing replacement
skeletal/directional-sprite profiles, lighting and M20 captions/portraits. The
authored camera tracks the actual published player; source root X/Z is checked
for skeletal instances. Paused camera authoring/revert preserves the known frame
anchor, and absent reconstructed world falls back to the original framebuffer.
Native retail skeleton/bone extraction is not claimed; animation is the existing
owned source-action-to-authored-pose mapping.

The first N64 timing probe found 119 game-loop ticks after 240 native steps; the
180-tick script naturally occupies 387 active native frames in these runs. That
counter is not a verified fixed-frequency media clock. The final profile uses
native frames since verified start and source dialogue/end, declares unknown
duration, and holds the six-second camera's final key until actual native end.
No timing repair or input interpretation change was made. Held original buttons
cover the game's polling cadence; one-frame pulse failures remain in earlier logs.

Acceptance E removes and separately corrupts the isolated copied owned video after
valid profile preparation. Both preserve Original PCM and produce GPU pixels
identical to explicit Original mode at the same held native frame. Original B
still skips. Texture/mesh counts and texture bytes must return to the pre-failure
baseline. Public assets are untouched, and exception-safe restoration protects the
unique test copy. A 24-cycle decoder cancellation test separately exercises CPU
producer cleanup. Preview retries are bounded while cancelled workers retire.

Every native acceptance render compares selected RAM (NES all 2048 CPU-RAM bytes;
N64 the 1024-byte packet at RDRAM 4096), complete published RGBA and float PCM bytes,
and frame count before/after presentation at a held native frame. Initialization is
fresh exact owned cartridge load; normal original input is supplied through existing
interfaces. No native serialized state, registers, unpublished hardware or independent
replay equivalence is claimed. Full RAM/video/state equivalence cannot be inferred
from the packet-only N64 scope.

Acceptance D is **unavailable**: no native save/load-state API. Controlled
notification tests verify only presentation epochs, source-position reconciliation,
queues/cues/camera invalidation and missing-frame-anchor fallback. They are not
substitutes for native save-state restoration.

## Digital timing and bounded streaming

An isolated actual-decoder benchmark reads the final 60-frame 720p opening and a
125-second 720p/30 fps owned stream. All **3,750** long-file target timestamps pass
non-future frame selection. Video quantization reaches **33.6667 ms**, not zero
latency. Decoded first video/audio PTS are both **0 s**; audio timestamps are
continuous (measured maximum gap **0 s**). Tone windows at 0.1–0.9 and 1.1–1.9 s
measure **440/880 Hz**. Vorbis padding extends the final decoded audio to 2.01733 s;
last video PTS is 1.967 s. Original source end still stops output at its own boundary.
Replacement audio requires unit mapping speed; time stretching is unavailable.

Actual decoder call cost across video/audio/drain calls: mean **0.5071 ms**, p95
**1.4613 ms**, max **2.576 ms** on this local run. It is not a pure video-frame cost.
Queue maxima: **4 video / 8 audio**; held-plus-queued RGBA **18,432,000 bytes**,
queued float PCM **65,536 bytes**. These exclude the bounded in-flight decode and
codec/GPU allocation state. Process working set was **14,577,664 bytes** before,
**38,805,504 bytes** sampled maximum, and **15,486,976 bytes** after closing and 24
cancellation cycles; sampled private commit maximum **52,465,664 bytes**.
This is accelerated logical-time streaming, not a 125-second wall-clock soak.

The native reports separately measure video upload/update, UI preparation/text
layout, producer decode, queue and queue-plus-device-period estimate. SDL dummy
output verifies digital routing in automated cinematic tests; M21/current audio
output regressions cover available real devices separately. Physical display,
acoustic latency, real cable/device unplug and long-duration hardware A/V drift
remain unmeasured. No queue estimate is presented as acoustic latency.

## Local commercial qualification

Seven explicit user-supplied cases execute **16,898** native steps through pinned
cores. Every step compares complete published RGBA/PCM bytes and native frame
count around read-only cinematic inspection and Original mixer fallback. Available
full selected RAM snapshots compare exactly **16,280** times. The remaining **618**
boundaries report RAM unavailable; no bytes or state are synthesized. Initial
qualification assumed every boundary exposed RAM and failed early. Those logs are
retained; final reports explicitly count availability and compare the same status
before/after each observation, without relaxing any available-data comparison.

| Local title | Steps / output comparisons | RAM comparisons / unavailable | Nonzero video / audio frames |
|---|---:|---:|---:|
| Advance Wars (USA) (Rev 1), GBA | 1800 | 1799 / 1 | 1779 / 1520 |
| Castlevania: Aria of Sorrow (USA), GBA | 1800 | 1799 / 1 | 1766 / 1496 |
| Final Fantasy VII (USA) Disc 1, experimental PS1 | 1800 | 1571 / 229 | 1349 / 852 |
| Ridge Racer (USA), experimental PS1 | 1800 | 1571 / 229 | 1398 / 1451 |
| Super Mario 64 (USA), N64 | 3482 | 3433 / 49 | 3194 / 2893 |
| Super Metroid (Japan, USA), SNES | 3122 | 3122 / 0 | 2212 / 2442 |
| Ocarina of Time (USA) Rev 2, N64 | 3094 | 2985 / 109 | 2955 / 2068 |

Initialization is fresh native load using each recorded exact content identity,
firmware and ordinary input recipe/default controls; no private save root is
configured. Native configuration identities remain in private reports. Nonzero
video/audio means output was published, not that gameplay or a movie was reached.
The tool is `mrr_cinematic_retail_probe`; the explicit local campaign runner is
`tools/run_cinematic_qualification.py`. Private cases/recipes and scalar result logs
remain under ignored `test-results/milestone22` and reproduce the available checks.

F is **partial**: no verified retail cinematic identity/start/end, dialogue or movie
timeline was established. No authorized replacement was assigned to a guessed
sequence, no retail skip/replacement synchronization was claimed, and no semantic
retail profile was promoted. These are **INTEGRATION_LIMITATION** records rather
than emulator defects. Retail original fallback passing does not establish full
cinematic compatibility. Original video/audio, commercial movies, BIOS, RAM,
dialogue and saves are not exported/uploaded. Six prior private save payloads are
hash-checked separately.

## Source boundary and preserved baseline

The 838-file pre-M22 checkpoint matches final M21. All files remain present. All
73 protected existing adapter, owned-homebrew, vendored-code, dependency-pin and
root-license files remain byte-identical to that checkpoint. The current source
gate verifies **39** reviewed integration entries, **24** overlays, **3,633** pristine
ares files, **637** SameBoy files, three N64 MIA functions, 21 SNES MIA functions and
the unchanged SNES board database. Hash agreement is a review gate, not proof of
emulator correctness.

ares remains v148 `0aafd85789215e84e1e43415c07d4c88461b7899`; SameBoy remains
1.0.5 `ea667ad79aa28409f034b1fd6da7304e1844750d`. Native SDK DLL SHA-256 identities:
ares `5cb2f8669a59fdd21c4df27f634cae49a34329a0d5a9128874e132bab86a393f`;
SameBoy `1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b`.
No emulator source, adapter, overlay, old fixture, initialization, RNG, game script,
comparison or native audio timing is changed for M22. The sole owned N64 decoder
hash extension is B; independent presentation and new fixtures are A; native
restoration remains D/unavailable. No C change is introduced.

Baseline Release builds successfully and passes **68/69 (256.39 s)**. Unchanged
`ps1_native` capture-on/off compares different published startup video at indices
1–14 of its original 84-step recipe while logged RAM/PCM match. Three strict
isolated reruns pass. The owned PS1 content is
`60f61148ffd9a13fb40611509e50035348af0d4e06a02617a97a03ca7cc459dd`, freshly
loaded with unchanged defaults. Capture-disabled output participates in the
recorded mismatch; a standalone pristine upstream reproduction is not available.
It remains a suspected **UPSTREAM_EMULATOR_LIMITATION**, uncertain between native
and integration causes, not a confirmed upstream bug. Initial logs and all reruns
are retained. No repair, forced state or comparison relaxation follows from this.

The first full M22 Release run passes **69/74 (269.42 s)**. One failure is the
catalog test's old count (84 versus the three added owned profiles); it is corrected
to require exactly 87 and explicitly require each new ID while validating all old
entries. Four PS1 windowed paths crash. A local Windows debugger identifies
**0xC00000FD stack overflow** during native loading, after the new session object
added a 256 KiB embedded editor buffer. This is an integration regression, not an
emulator defect. The new buffer is moved to heap storage and a compile-time
16 KiB cinematic-session size guard prevents recurrence. No emulator code, stack
reservation, hardware behavior, initialization or comparison is changed. The
failed run/backtrace and strict recovery tests remain preserved separately from
the earlier uncertain startup-video mismatch.

Final review also bounds the **normalized** JSON document before activation. A
compact input can fit 256 KiB but expand beyond the editor/read budget when pretty
printed; that case now rejects before any profile/resource commit. A dedicated
1024-cue compact-versus-normalized negative test covers this boundary. Final
affected checks follow the complete-suite checkpoint rather than mislabeling it
as a run of source that had not yet received this last guard.

The complete Debug checkpoint also exposed an asynchronous test assumption:
two buffered video frames do not guarantee that the next video/audio consumer
can acquire its nonblocking lock or that its audio window is ready. The test now
waits with a bounded deadline for actual frame/window delivery and still requires
both successful results. Runtime behavior is unchanged: unready media safely retains Original.
The failed assertion and final strict readiness reruns are retained.

Retirement review also reserves bounded deferred exits when a pending audio result
occupies the third cleanup worker before native end. Up to three worker jobs and
three deferred bundles are retained; new producers wait while congested. Active
decoders are cancelled immediately and joined outside the hot path. Final native
NES acceptance includes 24 rapid preview/cancel cycles with explicit bounds, while
the original source remains paused. This is presentation resource management only.

An unsupported type without a prepared movie or qualified reconstructed world
retains both Original picture and audio. Native acceptance explicitly loads that
case rather than allowing a type label to clear the native surface or mute it.

Out-of-budget logical positions (including valid offsets plus source progress
exceeding two hours) retain Original before reaching the bounded media consumer.
The pure controller test covers that boundary; fallback polling cannot submit an
unsupported target. Paused same-contract source-clock edits also re-evaluate the
known immutable position, while unknown frame starts remain unavailable.

## Remaining scope / Milestone 23 priorities

First prioritize native public state/rewind interfaces through separately authorized
integration review, and verified per-game cinematic contracts/fixtures. Qualify
actual retail identity/boundary/skip/dialogue before assigning authorized media.
Do not invent emulator work to achieve it. Further presentation-only priorities are
broader malformed-media/VFR/resolution-switch/color fixtures, 4K throughput and
long real-device A/V measurement, cancellation/device-change stress, richer camera
curve tooling, subtitle accessibility/localization within available font shaping,
and explicit profile-exchange support for cinematic packages. Native PS1 remains
experimental, with previous replay/startup uncertainty preserved. Advanced water,
weather and environmental rendering are outside this milestone.


## Final measured qualification

The frozen production source passes the following checks. Full Release includes **34 GPU tests**. Final affected Debug uses installed Khronos/synchronization validation; all eight checks pass. Earlier broader Debug covers all 34 GPU paths; its single failed software-readiness assertion is preserved and resolved by the final strict readiness test. No VUID/validation errors were observed in these recorded GPU runs. The local GPU is **NVIDIA GeForce RTX 5080**.

| Configuration | Passed | Seconds | Evidence |
|---|---:|---:|---|
| Final complete Release | 74/74 | 273.33 | `out/m22-source-freeze-release-tests.log` |
| Final affected Debug | 8/8 | 223.41 | `out/m22-source-freeze-debug-tests-2.log` |
| Final app-free / decoder off | 20/20 | 15.76 | `out/m22-source-freeze-headless-off-tests.log` |
| Final app-free / decoder on | 25/25 | 19.53 | `out/m22-source-freeze-headless-on-tests.log` |
| Reviewed affected Debug checkpoint | 17/17 | 358.94 | `out/m22-final-reviewed-debug-tests.log` |
| Earlier complete Debug checkpoint | 73/74 | 886.48 | `out/m22-final-debug-tests.log`; only asynchronous readiness test fails, then corrected. |
| Earlier complete reviewed Release | 74/74 | 270.70 | `out/m22-final-reviewed-release-tests.log`; before final clock-boundary and measurement checks. |

The nonblocking video/audio readiness test also passes 20 consecutive final Debug repetitions (`out/m22-final-readiness-stress.log`). Two final boundary-check checkpoints retain their failed test evidence before correction.

One parallel headless attempt collided in an existing shared M17 temporary fixture (staged-draft lock). The final two headless configurations run sequentially, preserving the strict lock behavior and every comparison. The out-of-budget test also caught a misplaced initial guard; the corrected guard is exercised on every observation. Both failed checkpoints remain available. No emulator or comparison change follows from these test/integration findings.

| Native configuration | Active frames / natural ends | Replacement / submitted-caption frames | Frozen native checks | Additional measured assertions |
|---|---:|---:|---:|---|
| Release NES | 120 / 1 | 264 / 238 | 479 | 4 skips; 2 resizes; completed source sequences 8; 3 GPU colors; 2 exact fallback images; 2 cleanup checks; 1 unsupported-layer fallback; 24 rapid cancels |
| Release N64 | 387 / 1 | 818 / 818 | 926 | 4 skips; 2 resizes; completed source sequences 6; 818 source transform checks; 2 character representations; paused camera edit/revert |
| Debug NES | 120 / 1 | 278 / 244 | 479 | 4 skips; 2 resizes; completed source sequences 8; 3 GPU colors; 2 exact fallback images; 2 cleanup checks; 1 unsupported-layer fallback; 24 rapid cancels |
| Debug N64 | 387 / 1 | 819 / 819 | 926 | 4 skips; 2 resizes; completed source sequences 6; 819 source transform checks; 2 character representations; paused camera edit/revert |

Submitted-caption frames require actual GPU glyphs; partially transparent movie fades intentionally retain native UI instead. Counts vary with decoder readiness and safe Original fallback, while native progression/skip counters and frozen-byte assertions remain strict. Native save-state restoration and native selective suppression remain unavailable in every report.

Final Release movie update-call samples are recorded **only when the upload counter changes**, preventing stale idle values from being counted twice. CPU upload-call time includes any transfer/fence waiting and is not an isolated GPU-copy timestamp. `gpu-frame` is the renderer's available GPU frame query, not physical display latency. Other stage costs include the named scene/cinematic work and authoring/capture cases; bounded histories retain at most 512 samples per stage.

| Release workload / stage | Samples | Mean ms | p95 ms | Max ms |
|---|---:|---:|---:|---:|
| Release NES / gpu-frame | 478 | 0.0451 | 0.1205 | 0.2713 |
| Release NES / render-call | 479 | 0.9191 | 1.1571 | 34.8228 |
| Release NES / scene-and-cinematic-apply | 479 | 0.0960 | 0.2619 | 1.9999 |
| Release NES / text-layout | 479 | 0.0030 | 0.0076 | 0.0189 |
| Release NES / ui-preparation | 479 | 0.0179 | 0.0396 | 0.5033 |
| Release NES / video-upload | 132 | 0.2937 | 0.5996 | 1.9729 |
| Release N64 / gpu-frame | 512 | 0.0834 | 0.0996 | 0.2645 |
| Release N64 / render-call | 512 | 1.0203 | 1.0004 | 28.1369 |
| Release N64 / scene-and-cinematic-apply | 512 | 0.0752 | 0.0910 | 0.5394 |
| Release N64 / text-layout | 512 | 0.0051 | 0.0071 | 0.0200 |
| Release N64 / ui-preparation | 512 | 0.0290 | 0.0408 | 0.1500 |

Release NES: maximum measured SDL queue **50.000 ms**, queue-plus-device-period estimate **71.333 ms**, maximum application textures **8**. Release N64: maximum measured SDL queue **16.729 ms**, queue-plus-device-period estimate **38.062 ms**, maximum application textures **10**. The 24-cancel test peaks at 2 worker task slots and 0 deferred bundles. The third-worker deferred-exit invariant is implemented and bounded; this short test does not claim exhaustive scheduler interleaving coverage.

## Release, privacy and final inventory

A fresh **340-entry**, **23,357,795-byte** local archive verifies all digests, 289 source allowlist entries, matching native DLLs, five audited FFmpeg DLLs, exact corresponding source, build instructions and full notices. An independent scan checks 238 packaged text/data files for private absolute paths; known owned cartridge binaries (including Genesis `.md`) are classified as binaries. Private generated profiles/evidence, saves, commercial media/BIOS and developer tools are excluded. Nothing is uploaded. Archive SHA-256: `6c253893bee216e48ac97285752d26055238b4ba91b1ec91485e16eb332bdf32`.

The extracted package is independently exercised by both cinematic native smokes and typed cinematic profile checks; exact output is retained in the final package-smoke log. All six prior private save payload hashes remain unchanged. Scope/SDK/source integrity records and source archive hashes remain in ignored `test-results/milestone22`.

**29 baseline files modified; 63 new public source/asset/document files.** All 838 baseline files remain present; protected old adapters/fixtures/vendors/dependency pins/root license remain unchanged. The final private checkpoint records all current source hashes after documentation completion.

Modified baseline files:

- `AGENTS.md`
- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `README.md`
- `THIRD_PARTY_LICENSES.md`
- `THIRD_PARTY_NOTICES.txt`
- `cmake/Release.cmake`
- `cmake/ReleaseFiles.txt`
- `docs/EmulatorIntegration.md`
- `docs/Licensing.md`
- `docs/ReleasePackaging.md`
- `include/ModernRetro3dRenderer/Audio.hpp`
- `include/ModernRetro3dRenderer/AudioProfile.hpp`
- `include/ModernRetro3dRenderer/N64Graphics.hpp`
- `include/ModernRetro3dRenderer/Scene.hpp`
- `include/ModernRetro3dRenderer/UI.hpp`
- `src/application/ConsoleAudio.cpp`
- `src/application/ConsoleAudio.hpp`
- `src/application/ConsoleSession.cpp`
- `src/application/ConsoleSession.hpp`
- `src/application/Main.cpp`
- `src/audio/AudioEngine.cpp`
- `src/emulation/N64Graphics.cpp`
- `src/profiles/ProfileManager.cpp`
- `src/rendering/UICompositor.cpp`
- `src/rendering/VulkanRenderer.cpp`
- `tests/Profiles.cpp`
- `tests/ReleasePackaging.py`
- `tools/release_package.py`

New files:

- `cmake/CinematicHomebrew.cmake`
- `cmake/Media.cmake`
- `cmake/VerifyCinematicHomebrew.cmake`
- `docs/CinematicHomebrew.md`
- `docs/CinematicPresentation.md`
- `docs/Milestone22CompletionAudit.md`
- `docs/Milestone22ImplementationReport.md`
- `docs/Milestone22Plan.md`
- `homebrew/build_cinematic_n64.py`
- `homebrew/cinematic-n64/cartridge.ld`
- `homebrew/cinematic-n64/demo.c`
- `homebrew/cinematic-n64/start.S`
- `homebrew/cinematic-nes/demo.s`
- `homebrew/cinematic-nes/glyphs.chr`
- `homebrew/cinematic-nes/movie.bin`
- `homebrew/cinematic-nes/nrom.cfg`
- `include/ModernRetro3dRenderer/Cinematic.hpp`
- `include/ModernRetro3dRenderer/Media.hpp`
- `profiles/assets/cinematic/LICENSE.txt`
- `profiles/assets/cinematic/guide.json`
- `profiles/assets/cinematic/guide.rgba`
- `profiles/assets/cinematic/identity.json`
- `profiles/assets/cinematic/opening.srt`
- `profiles/assets/cinematic/opening.webm`
- `profiles/assets/cinematic/pilot.json`
- `profiles/assets/cinematic/pilot.rgba`
- `profiles/assets/cinematic/signal-bed.wav`
- `profiles/cinematics/n64-cinematic.json`
- `profiles/cinematics/signal-cinematic.json`
- `profiles/games/n64-cinematic.json`
- `profiles/schemas/cinematic-profile.schema.json`
- `profiles/visuals/n64-cinematic-skeletal.json`
- `profiles/visuals/n64-cinematic-sprites.json`
- `src/application/CinematicAcceptance.cpp`
- `src/application/CinematicAcceptance.hpp`
- `src/application/CinematicPanel.cpp`
- `src/application/ConsoleCinematic.cpp`
- `src/application/ConsoleCinematic.hpp`
- `src/cinematic/Cinematic.cpp`
- `src/cinematic/CinematicProfile.cpp`
- `src/cinematic/MediaDecoder.cpp`
- `src/cinematic/MediaPlayer.cpp`
- `tests/Cinematic.cpp`
- `tests/CinematicBenchmark.cpp`
- `tests/CinematicRetail.cpp`
- `tests/CinematicSchemas.py`
- `tests/fixtures/cinematic/LICENSE.txt`
- `tests/fixtures/cinematic/codecs/codec-rejected.mkv`
- `tests/fixtures/cinematic/codecs/hdr-rejected.mkv`
- `tests/fixtures/cinematic/codecs/identity.json`
- `tests/fixtures/cinematic/codecs/vp8-pcm.mkv`
- `tests/fixtures/cinematic/codecs/vp9-flac.mkv`
- `tests/fixtures/cinematic/invalid.webm`
- `tests/fixtures/cinematic/opening.webm`
- `third_party/ffmpeg/COPYING.LGPLv2.1`
- `third_party/ffmpeg/LICENSE.md`
- `third_party/ffmpeg/README.txt`
- `third_party/ffmpeg/identity.json`
- `tools/build_cinematic_assets.py`
- `tools/build_cinematic_fixtures.py`
- `tools/build_ffmpeg_sdk.py`
- `tools/run_cinematic_qualification.py`
- `tools/verify_ffmpeg_sdk.py`
