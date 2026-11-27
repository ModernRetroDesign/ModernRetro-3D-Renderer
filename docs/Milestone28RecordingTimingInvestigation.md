# Milestone 28 recording timing investigation — two distinct confirmed findings

November 25, 2026. Scope A: owned renderer fixture correction, production
recording-start correction, read-only observations and qualification records. No
emulator code, pinned dependency, compiler flags, security settings, pixel/PCM
comparisons or timing tolerance is changed. M27.5 remains interrupted. N64 and retail/disc PS1 states stay disabled;
existing disc qualifications remain unchanged.

## Final current-source qualification

Complete Release passes **154/154**, zero skips, **753.56 seconds**; real
user-built Debug passes **154/154**, zero skips, **1508.18 seconds**. All eleven
M28 and available GPU cases pass, with no captured VUID/SYNC hazard/Validation
Error. Current Debug benchmark141.76s passes unchanged180; the preserved earlier
timeout trigger remains unconfirmed. Optional physical HDR/fallback is partial.
Earlier running/pending entries below describe preserved candidate checkpoints.

## Completion audit: delayed first video publication — correction verified

An isolated ordinary **Release** diagnostic links the unchanged production
recording libraries, without renderer/core execution or compiler/environment
changes. It supplies PCM with a transition at 100 ms, then its first actual video
image at exactly 100 ms. The source events match. Independent RIFF/AVI decoding
finds **four frames**, all that image, starting at **0 ms**, while audio still
changes at **100 ms**. Both stream headers have zero start offsets. Statistics
report one source publication and three duplicates. No earlier video image was
provided; these earlier slots therefore use a future image.

This confirms a **production presentation timing defect**, distinct from the
owned fixture's previously corrected scheduling error. A passing normal full
suite does not cover this boundary and cannot establish complete timing support.
The reproducer exits normally because finalization succeeds; its independent
content/timestamp check establishes the defect, not a compiler or container error.

Private source, exact ordinary Release build command/log, executable, actual AVI,
metadata and independent decoded measurements are retained in
`test-results/m28-hdr-av-20261125-01/delayed-first-frame/`.
No project source was changed for this reproduction. The frozen full Debug suite
then finishes **154/154**, zero skips, **1494.88 seconds**, with no VUID/SYNC hazard
diagnostics. All code hashes match its starting candidate before production edits.

The correction now omits leading intervals for which no actual video publication
exists and rebases **both tracks** by that same whole source-time bin. It records
`omittedLeadingVideoIntervals`, `timelineOffsetSeconds` and
`firstVideoSourceActiveSeconds` in private session metadata. The existing CFR
sub-frame quantization remains. No source timestamp or original PCM is changed;
only recorder-owned leading samples are trimmed. Later duplicates require an
already observed prior image. Media duration is bounded from that first interval;
initial acquisition retains the prior two-second source-interval bound.

The 30/60-FPS regression fails against the old code with six assertions. The
corrected complete recording unit target passes **11 cases / 20,641 assertions**,
including delay, pause-before-first, configured duration and unavailable first
video. An unchanged isolated producer, relinked against the new Release library,
now independently decodes to **one genuine frame**, zero leading duplicates, and
matching **100-ms source offsets** for both tracks. The actual PCM transition is
at media time zero, correctly corresponding to source time 100 ms. The original
before executable/file and the new after files are separate preserved artifacts.

The full ordinary Release build succeeds; five affected Release workflows pass
**5/5**, zero skips, **35.40 seconds**, including actual SDR/scRGB recording, photo
and native observation. The Python oracle additionally checks the new source
origin and subtracts the same declared offset when testing original audio fidelity;
the independent final A/V comparison remains the original **50 ms**. No timing
assertion is relaxed. The ordinary interactive Debug rebuild passes **5/5** affected workflows and
**11/11** recording cases. Two malformed test-diagnostic macros are corrected
without assertion changes; the last small Debug rebuild has no warnings/C1902.
Complete current Release is running; complete current Debug follows serially.
Preceding full passes do not cover later code.
See `delayed-unit-before-01.log`, `delayed-unit-after-02.log`,
`delayed-target-release-01.private.xml` and `delayed-first-frame/*after*` in the
private investigation directory. Source changes are limited to `Recording.cpp`,
its unit tests and the independent Python fixture checks.

## Corrected owned-fixture scheduling defect

A further controlled Debug run reproduces the same assertion failure. Its
source visual marker already follows the continuous audio marker by **53.2365
ms**, before CFR encoding. The independently decoded movie preserves those
source timings within **3.6635 ms for video** and **0.0041 ms for audio**. The
movie's total marker separation is 56.8958 ms. This confirms a **test-fixture
scheduling defect** in the reproduction; it does not establish a production
recorder defect. The original full-suite clip lacks these source traces, so its
exact pre-encoding phase cannot retrospectively be proved.

The fixture correction emits the owned geometry change from the accepted audio
packet carrying the tone transition. These are now one authored audiovisual
event. The original sample values, mixer/output path, immutable PCM checks,
rendering/pause lifecycle, duration, real Vulkan capture, encoding and timestamps
are unchanged. No sleeps, retries, synthetic frames or post-encoding alignment
are introduced. Production `Recording.cpp`, `AudioOutput.cpp` and Vulkan
recording code remain byte-identical to the checkpoint.

The count of authored source events must be exactly one per animated case (zero
for static). Independent decoding additionally checks that the PCM marker remains
within one source block of its original continuous clock with no discontinuity;
it cannot be shifted to manufacture an A/V match. The original final **50-ms**
A/V comparison, pixel equality, AVI budget/integrity and stereo amplitude checks
remain intact.

Corrected Release recordings pass **3/3** (two HDR and one SDR); the ordinary
interactive Debug rebuild also passes **4/4** (three HDR and one SDR). Source
hashes and the resulting Debug executable match the tested candidate. Complete new Release passes **154/154**, zero skips, **746.22 seconds**,
including all eleven M28 targets; no VUID/synchronization diagnostics occur in
its JUnit output. The current full Debug suite is running next, using the
interactively rebuilt executable. Full Debug stability remains pending. No compiler investigation or security change is resumed.

New evidence: `reproduced-debug-markers.private.json`,
`reproduced-debug-failure.private.zip`, `before-event-fix.private.json`,
`RendererRecordingGpu.before-event-fix.private.cpp`, `event-release-01..03.log`,
`interactive-trace-1795659226957366800/`, `final-code.private.json` and
`scope-01.private.json` under the private investigation directory. The latter
verifies 87 project integration files, 24 overlays, 3,633 unchanged ares files
and 637 unchanged SameBoy files, plus four rejected negative cases. All earlier
failures and media remain preserved. The pre-correction repeat series is **5/6**;
its failing run is retained, not replaced by the later passing runs.

The sections below describe the earlier observations and how the discriminating
check was selected; statements about an unconfirmed cause or a pending trace
build are historical checkpoints, superseded by the evidence above.

## Full Debug qualification before the fixture correction

The user executed the prepared incremental build in the working x64 Native Tools
prompt. `interactive-run-01/build.log` contains no C1902. The four original Debug
corrections pass **4/4**. Complete Debug: **154 tests, 153 passed, one failed,
zero skipped, 1583.05 seconds**. Ten of eleven M28 targets pass.

Evidence is retained under
`test-results/debug-regression-corrections-20261125-01/interactive-run-01/`.
The complete frozen four-correction Release result remains **154/154**, zero
skips, 718.66 seconds. Subsequent read-only fixture traces are a distinct candidate;
those older full-suite results are not credited to the new source.

Only `renderer_m28_recording_hdr` fails, at `tests/RendererM28.py:142`:

```
RuntimeError: Original A/V markers exceed one video frame plus one source PCM block
```

The unchanged tolerance is 1/30 + 800/48000 = **50 ms**. Independent decoding of
the retained movies gives:

| Actual Debug run | Clip | First changed video | Audio marker | Video minus audio |
|---|---|---:|---:|---:|
| Original 147-test run | Animated | 0.500000 s | 0.501667 s | -1.667 ms |
| Original 147-test run | Paused | 0.533333 s | 0.527604 s | +5.729 ms |
| Latest 154-test run | Animated | 0.500000 s | 0.501438 s | -1.438 ms |
| Latest 154-test run | Paused | 0.566667 s | 0.515229 s | **+51.438 ms** |

Both runs actually select the HDR-enabled desktop scRGB surface (format 97,
colorspace 1000104002). AVI output is the documented SDR normalization of that
presentation. The failing file exists, is finalized, passes independent container,
index, dimensions and track-extent checks, and contains the expected changing
pixels and mixed PCM. Its failure is timing, not malformed/missing media.

This is neither a compiler failure nor a hardlink publication failure. It does
not involve native PS1 execution. It is **unconfirmed** whether the fault is in
the owned fixture, presentation selection, or recording; a prior pass does not
establish stability.

## Read-only source timing evidence

The original fixture creates a frequency marker at source sample 24000 (animated)
or 36000 (paused), while changing geometry at a separately polled host threshold
of 0.5 or 0.75 seconds. Audio is queued up to 1600 source frames ahead of elapsed
host time. Recording pause removes its own elapsed interval, while the original
mixer/output and renderer continue. The visual transition becomes presented only
after its render call; recording selects actual presentations at 30 FPS.

These are distinct event clocks. Source scheduling is a plausible contributor,
not a confirmed explanation for the failed Debug clip. Neither its exact first
changed render return nor its per-packet observer anchors were in the old report.
RAM comparisons and emulator state are irrelevant to this owned fixture.

`tests/RendererRecordingGpu.cpp` now reports accepted audio-observer source
cursors, estimated first-sample host times, observation times, output epochs,
recording acceptance at pause, actual pause/resume boundaries, per-render begin
and return times, and the first changed render return. It derives a source marker
estimate from the observed continuous sample clock; this estimate is diagnostic,
not an independent measurement of speaker playback. The ordinary mixed-audio
observer still receives the original PCM and timestamps exactly once. Rendering
is not paced or retried, timestamps are not rewritten, and all comparisons stay
intact. The finite fixture bounds these reports.

Four fresh instrumented Release HDR runs pass with no audio discontinuities.
Their independently decoded animated marker offsets range from -3.000 to
-2.646 ms; paused offsets range from -13.708 to +7.979 ms. Actual first changed
render returns differ from estimated source audio marker times by -2.933 to
+18.440 ms. These observations show variation between source event clocks, but
do **not** reproduce or resolve the Debug failure. Source render-return times are
not physical scanout measurements and not necessarily the selected AVI frame.

## Preserved artifacts and next discriminating check

Private evidence under `test-results/m28-hdr-av-20261125-01/` includes:

- `before-source.private.zip` and `baseline.private.json`: pre-trace source and
  hashes of original results/media; no original files removed or overwritten.
- `original-debug-hdr-evidence.private.zip`: both Debug HDR media sets and actual
  interactive build/test logs.
- `decoded-baseline-markers.private.json`: independently decoded original marker
  measurements.
- `trace-hdr-01.log` through `trace-hdr-04.log` and
  `release-trace-markers.private.json`: four actual instrumented Release runs.
- `run-interactive-trace.cmd` / `.py`: reviewable ordinary incremental Debug
  viewer build followed by three HDR and one SDR direct fixture runs. Unique
  evidence folders and original CTest history are retained. Source and executable
  hashes identify the tested candidate; build failure prevents stale tests.

The further per-render observation fields are not yet compiled or tested in Debug.
The requested interactive trace run is needed to compare the actual source
marker separation with the independently decoded movie. A larger tolerance,
synthetic frame, forced event alignment or recorder timestamp adjustment is not
an acceptable diagnostic substitute. No production correction is justified yet.

**Milestone 28 remains PARTIAL.** The current acceptance matrix marks timing,
A/V synchronization, pause qualification, new-test and GPU-test passing status
PARTIAL. Full Release and Debug execution is now established; fully passing Debug
qualification is not. Physical HDR calibration, separate SDR-only hardware,
long/60-FPS GPU stress and physical playback latency remain unverified.
