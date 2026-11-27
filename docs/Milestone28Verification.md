# Milestone 28 — incremental verification ledger

November 24, 2026. Incremental history; no full milestone completion is claimed.
The [baseline audit](Milestone28Baseline.md) records complete pre-change builds,
Release 128/140 and Debug 127/140, all failed evidence, and the scope boundaries.
Milestone 27.5 remains incomplete and its native investigation is not resumed.

## Cache storage increment

Versioned bounded cache envelopes, exact application/renderer/shader/layout/
vendor/device/driver/API/UUID identities, checksum/native-header validation,
content references, previous-valid recovery, safe publication and explicit
cache clearing are implemented. Dedicated cache ownership is required; unrelated
files are protected. Access/write failures return diagnostics, not startup errors.

`cache-unit-release-03.xml/.log` passes the new storage target (five unit cases).
Fixtures use synthetic Vulkan headers **only to test storage**; they are never
submitted to a driver. The later independent GPU checks below qualify actual
driver-generated data separately. No broad startup benefit is established.

Initial compiler diagnostics (JSON/string-view overload), an incorrect lock API
argument and an overlong quarantine filename were caught and corrected. Their
build/test logs remain. Cache operations use the existing project file/lock APIs;
none of the older security-restricted publication paths or comparisons is changed.

The new Debug target fails with compiler **C1902: program database manager
mismatch** (`cache-unit-build-debug-01.log`). Debug verification of new code is
unavailable at this stage. No compiler installation, debug-info settings,
permissions or security controls are modified to bypass it. The successful old
Debug baseline build/tests are not credited as verification of new cache code.

## Startup and cache integration increment

Release startup and cache unit targets pass together (`startup-cache-unit-release-01`,
2/2). Original owned offline GPU acceptance passes (`cache-integration-owned-gpu-01`,
1/1); its preserved checks cover readback/reopening/import/history/high-resolution
output. This is regression evidence for the refactored shader selection path.

Private `cache-roundtrip-01.private.json` records 14 additional fresh processes:
three warm runs, three disabled-cache controls, corrupt-cache fallback and repair,
four simulated identity mismatches (driver/device/UUID/shaders), explicit clearing,
and restart after clearing. All completed successfully with **exactly identical**
1100 x 760 RGBA fixture hashes. The initial cold/warm reports also succeed; warm
Vulkan initialization accepts 350,534 bytes from the actual selected GPU driver.
Synthetic metadata mismatch cases reject data before submitting it to Vulkan.
These are original renderer geometry cases with no native backend/state calls.

`cache-shader-01.private.json` adds three separate processes using a private copy
of the same viewer and original shaders. Renaming only the output symbol in the
project's `advanced.frag`, compiled with the same compiler/flags, changes the
actual selected SPIR-V digest and cache key. The changed shader misses the old
cache, then accepts the newly saved cache on restart. All three images match
exactly. No game, emulator source or production shader binary was patched.

Measured host pipeline creation: initial empty project cache **449.50 ms**;
four warm runs **28.41 / 19.06 / 2.01 / 2.58 ms**; persistent cache disabled controls
**19.81 / 20.64 / 21.50 ms**. First successful present API returns:
initial **1065.30 ms**; warm **641.70 / 653.59 / 559.18 / 524.92 ms**; disabled
**572.97 / 563.81 / 561.77 ms**. OS and vendor driver caches were uncontrolled.
These samples establish persistence and some lower pipeline creation times, but
do **not** isolate a general end-to-end startup speedup. Vulkan initial-data
acceptance is not a measured driver entry hit. Shutdown publication is separately
timed and excluded from first-present measurements. Physical scanout and OS loader
time are not observed.

Main/viewer SDL, built-in assets, catalog and offline validation/upload intervals
are being wired into bounded diagnostics. Unexecuted game/audio phases are
reported as lazy/unobserved rather than assigned a fictitious zero duration.
Release/package guards now reject private cache envelopes and startup metadata.

CRT, photo, recording, codec/license, HDR and final regression qualification
remain in progress. Source or a planned interface alone is not acceptance.

## CRT and photo increments

`crt-build-release-01` caught a public JSON forward-header dependency reaching
adapter builds through scene types. JSON declarations were separated into
`DisplayJson.hpp`; no upstream source or core dependency was changed.
`crt-build-release-02` succeeds. `crt-unit-release-01` passes four CTest targets
(display settings, cache, startup, release packaging).

The first new CRT fixture stopped on its own incorrect color-count assumption
for flat geometry. Shaded geometry and the known four-color chart are now
distinguished; **all exact pixel comparisons remain exact**. The failed result
is retained. `crt-gpu-release-02` passes 13 recorded image cases with Vulkan and
synchronization validation enabled: five stable presets, exact disabled/neutral
bypass, opaque editor-region equality, explicit entire-presentation policy,
3x/noninteger/ultrawide resizes, unchanged original pixels, and a three-output-row
scanline period at 3x scaling. One preset image was visually inspected. This is
owned 2D/3D fixture evidence, not qualification of every native presentation mode,
HDR, calibrated physical CRT reproduction, or universal photosensitivity safety.

Nondefault display settings are included in the new renderer feature-2 capture
contract; feature-1 canonical captures keep their existing representation.
Original captures are not rewritten. Display settings also parse through visual
profiles and persist in project drafts/local preferences. Broader user workflows
remain under test.

`photo-unit-release-01` passes display and offline scene targets, including named
viewpoint identity, presentation restoration, undo/redo, no-overwrite metadata
export, mismatched-capture rejection, fresh workspace reopen and original capture
immutability. Release packaging initially fails because the new bookmark privacy
format was absent from the CMake mirror; the mirror is corrected and
`photo-privacy-release-02` passes. It retains one host-prohibited link-creation
subcase skip. No link permission is changed.

## Recording increment — partial, GPU qualification pending

The attempted same-source optional FFmpeg encoder build cannot launch Git Bash:
MSYS reports denied `NtCreateDirectoryObject` access. No SDK is created and no
security restriction is changed. The unverified tooling variant is archived;
the original decoder-only build/audit tools are restored byte-for-byte. The
new project-owned AVI writer uses **uncompressed BGR24 + optional PCM16** and adds
no dependency, external runtime encoder, or hardware-emulation code.

`recording-unit-release-01` passes four cases: actual exclusive AVI finalization,
CFR output duplication/PCM alignment, pause compression, invalid/no-frame failure
retention and bounded producer queues. `recording-independent-decode-02` uses an
installed local FFmpeg CLI solely as an independent diagnostic (not linked,
copied or distributed). It decodes **three exact 64 x 48 RGB frames** and
**4,800 stereo PCM frames**, with equal 0.1-second track extents. The first decode
script incorrectly required an optional audio duration tag; packet timestamps
and actual decoded sample counts supply that measurement instead. No media
comparison was weakened. The probe result is preserved privately.

`recording-audio-unit-release-02` passes six CTest targets (recording, SDL audio
output observation, display, cache, startup, packaging). Read-only observation
occurs only after accepted mixed PCM delivery; mute/pause/device rejection do not
gain invented samples. This is not yet a retail-game or long-running sync claim.

`recording-gpu-release-01` catches a **new renderer integration error**: differing
load-pass dependencies break framebuffer/pipeline compatibility, plus a missing
depth write barrier. The owned original fixture fails explicitly under Vulkan
validation; the partial file and log remain. The fix retains matching render-pass
dependencies and adds explicit renderer-owned ordering around the readback/load
boundary. Its rerun and native-authority regression are still pending. No upstream
limitation is inferred from this project-owned defect.

## Subsequent qualification (earlier failures retained)

`recording-gpu-release-02` retains an additional load-transition RAW failure.
Matching render-pass dependencies plus explicit color/depth barriers correct
the renderer-owned readback/load sequence. `recording-gpu-release-03` passes
Vulkan validation but exposes PCM timestamp-jitter gaps. Continuous accepted-PCM
epoch accounting corrects those gaps without altering source samples.
`recording-gpu-release-04` passes validation: 20 static / 35 animated frames,
zero drops/held duplicates, worker maximum approximately 1.3 ms. Independent
decode checks every static pixel, actual animated transition, PCM, AVI index,
track extents and A/V marker (2.708 ms, explicit 50 ms bound). CPU queue, pause,
epoch, exclusive-file, actual byte-limit/final-SHA and failure tests also pass.

Actual available hardware exposes OS/window HDR enabled and the scRGB float
surface pair. `hdr-output-gpu-release-01` checks actual selected format 97 and
colorspace 1000104002, linear grayscale values 0/1.25/2.5/10/12.5, UI white,
SDR capture and static CRT with validation. Physical luminance/calibration is
unverified. HDR10 is detected but not implemented. Later public regression
also checks RGB primaries and configurable white. No OS HDR setting is changed.

The first two HDR recording runs are retained as slow. Bulk copying mapped
readback to CPU-owned memory, then exact binary16 conversion, removes the
renderer bottleneck. `hdr-recording-gpu-release-03` and independent decode pass:
20/35 frames, no queue drops/held duplicates, 24.188 ms marker offset within
50 ms. HDR video is not claimed: the actual AVI/PNG policy is SDR normalized
at paper white with brighter highlights clipped.

`photo-native-build-release-02` and `photo-recording-unit-release-03` pass.
Actual shared offline camera actions include orthographic zoom and inverse
camera invariants. Named viewpoints retain capture/project/profile identity,
history and immutable originals. Catalog probes execute real 90/180-entry
discovery/schema validation and asset preparation, with existing bounds intact;
see [performance measurements](Milestone28Performance.md).

`native-recording-authority-02.private.json` retains six 180-step original
NES/Game Boy runs, ordinary public boot/input/step and recording pause/resume.
All within-step native frame/RAM/video/PCM checks pass. NES complete exposed
RAM and video/PCM traces match off/off/on. Game Boy WRAM differs from step 0
even in off/off controls, before recording starts; complete video, PCM, input
and publication boundaries match. No forced initialization or gameplay-bug
conclusion; see the [scope review](Milestone28ScopeReview.md).

Public `RendererM28.py` / `RendererNativeM28.py` make the owned workflows
repeatable. The initial six-test run passes five; Photo Mode restore fails
because the harness assumes a legacy bookmark at index 0, while the actual
saved final fixture has none. Reading the actual saved bookmark count corrects
that harness assumption. `renderer-m28-photo-release-02` then passes actual
1600 × 1200 photo, video-only offline AVI, fresh-process named restore/export/
delete and source immutability. No image/PCM comparison is relaxed.

The complete Release run executes all 150 tests, including those six workflows.
It catches a stale seven-editor assertion in the existing project test after
the eighth display/recording binding is added. The correction requires all
eight unique IDs and a real changed preference round trip through undo/redo;
the first run remains evidence. Final full-run and unavailable Debug results
are recorded in the implementation report and acceptance matrix.

`project-binding-release-02` passes the full original project workflow in
80.04 seconds with eight unique production bindings and real display/recording
preference undo/redo. Existing native freeze comparisons remain intact.
Final review also snapshots recording metadata under the session mutex before
file IO, preventing a concurrent stop-message update from racing serialization.

`privacy-preflight-release-02` passes the expanded release boundary checks.
Python source preflight now reads the bounded 64-KiB AVI header rather than only
the 8-byte capture magic, so a marked private AVI renamed as a public `.bin` or
`.png` is rejected **before any stage/archive directory is created**. Cache and
capture rejection and the executable-string false-positive guard remain. This
corrects a confirmed M28 packaging integration gap; there is no privacy bypass.

## First qualification checkpoint

- Complete Release 1: **137/150**, no skips, 762 seconds. Twelve inherited
  publication denials plus the stale seven-editor assertion. Full evidence retained.
- Complete Release 2: **138/150**, no skips, 767 seconds. Exactly the twelve
  pre-change publication failures. **All ten new M28 targets pass in both runs**.
  Corrected native project workflow passes in 74.40 seconds; performance passes
  in 153.01 seconds. No historical native PS1 defect is declared fixed.
- Final ordinary Debug build: **C1902**, existing Scene.cpp / DemoPresentation.cpp
  database-manager mismatch. No new Debug suite runs against stale binaries.
- `scope-final-02`: **87** reviewed project files, 24 unchanged overlays,
  **3,633 ares / 637 SameBoy** source files unchanged, verbatim media derivations,
  four rejected negative scope cases.
- `portable-private-outputs-release-01`: after the production-frozen full repeat,
  the expanded CPU project target passes **1/1 in 25.33 seconds**. It checks
  specific blocking privacy findings for renamed marked AVI/cache and all nine
  new private JSON formats. Production code is unchanged after the full repeat.
- `viewer-imports-02`: existing installed binary inspection confirms no native
  ares DLL dependency; the viewer CMake target links no emulator. The first bare
  tool-name lookup was unavailable; its launch failure is retained. No PATH repair.

At this checkpoint the report/matrix record **58 IMPLEMENTED_AND_VERIFIED /
6 PARTIAL** requirements. General startup acceleration,
arbitrary buffered-pause A/V, separate SDR-only fallback qualification, physical
HDR, complete new Debug testing and fully green GPU regression coverage remain
partial. The milestone is not fully complete or stable.

## Goal continuation — buffered pause and stronger qualification

The original qualification snapshot remains in `m28-final-source-01.private.zip`
and `m28-final-evidence-01.private.zip`; its matrix, failed logs and binaries are
preserved. A new independently decoded PCM regression confirms a **recorder
integration defect** in all four cases: 30/60 FPS, frame/mid-frame pause cuts.
Pre-pause audio queued ahead of presentation masks resumed samples. The failing
`buffered-pause-before-01.log` and actual AVI outputs remain private.

The correction trims only recorder-owned unencoded PCM at/after the pause cut,
under the existing mutex, and accounts for discarded samples. It does not change
the original PCM, SDL output queue, mixer, emulator, source clock or native steps.
Already encoded edge audio has at most one video-frame quantization.
`buffered-pause-after-01` passes **7 recording cases / 18,132 assertions**,
including exact independently parsed resumed negative PCM and immutable inputs.

The real GPU fixture adds a paused animated clip while source PCM/rendering
continues. `buffered-pause-gpu-sdr-01` passes; scRGB recording is now a public
CTest target too. `output-resize-and-paused-hdr-01` passes **2/2** with validation:
the paused scRGB clip is actually decoded, and actual scRGB output survives
800×600, 997×613 and 640×480 resizes with exact numeric conversion. A separate
explicit SDR restart is also checked. Physical panel calibration remains unverified.

One attempted build overlaps the diagnostic viewer because it is started before
the build finishes: `buffered-pause-hdr-build-01` fails LNK1104 on the in-use EXE.
After that child exits, ordinary rebuild `-02` passes; no permission/toolchain
change is involved. `output-resize-build-01` catches a missing SDL_Window forward
declaration in the new test header; adding the declaration makes `-02` pass.
Both failures remain evidence, not native emulator issues.

`cache-paired-01.private.json` retains three warmups plus eight balanced fresh-
process AB/BA pairs: enabled pipeline median **2.01445 ms**, disabled **17.87825 ms**,
median paired saving **15.76165 ms**, identical images/shaders/pipeline counts.
All eight pipeline differences are positive; first-present differences include
one negative result. General/OS-cold startup speedup is not established.

Complete Release `final-release-03` executes **151 tests** after the correction.
It finishes **139/151**, zero skips, **748 seconds**. All eleven new M28 targets
pass. Exactly the twelve pre-change publication failures remain; no new native
failure appears. Earlier 150-test runs stay historical. Paused actual SDR/scRGB
movies each decode 35 frames / 56,000 stereo PCM frames, with A/V marker offsets
10.000 / 6.583 ms respectively, below the unchanged 50-ms bound.

An ordinary latest-candidate `continuation-debug-build-01` revalidates the blocker:
**C1902** recurs in Scene.cpp and DemoPresentation.cpp. No toolchain/debug-format/
permission repair or stale-binary testing. `scope-final-03` again verifies all
87 interfaces, 24 overlays, 3,633 ares / 637 SameBoy files and pinned derivations.

Read-only publication review confirms four publisher files are byte-identical
to M27; ProfileManager's publication tail is text-identical after line-ending
normalization (the intentional M28 CRT parser extension is elsewhere). Streams
close before publication. Failed source paths are 127–189 characters. No missing-
close defect or exact OS cause is established, and no substitute commit API is
used to bypass denied hard links. The initial audit incorrectly demands whole
ProfileManager equality, then initially compares archive CRLF against normalized
text; its failed result remains and the corrected narrow source audit passes.

Actual read-only Win32 inventory finds **one active monitor**. Current SDL/Vulkan
observations report HDR enabled; a separate active SDR-only configuration is not
available. Physical luminance/calibration is not established and OS HDR is not
changed for a test. The matrix now records **60 verified / 4 partial** criteria:
separate SDR-only fallback, physical HDR, complete new Debug testing and fully
green GPU coverage remain partial. Overall milestone completion is withheld.

## November 25 interactive Debug and source-event follow-up

The four original Debug corrections pass 4/4 after a real interactive Native
Tools build with no C1902. Full Debug then executes 153/154, one paused HDR A/V
marker failure, zero skips. The failed AVI is valid and structurally decoded;
its marker offset is 51.4375 ms against unchanged 50 ms.

Read-only owned fixture traces reproduce that assertion in a six-run Debug
series (5/6). Actual source marker separation is already 53.2365 ms. Independent
movie decoding differs from those source timings by 3.6635 ms video and
0.0041 ms audio, identifying a source-event scheduling defect in the fixture.
The scene/tone change now originates from the same accepted source packet.
Production recorder, upstream code, original mixed PCM and the 50-ms comparison
are unchanged. A new source-audio fidelity check is enforced; the saved bad movie
still fails the original oracle. Full root-cause evidence and all failures are in
[the investigation](Milestone28RecordingTimingInvestigation.md).

Corrected targeted Release passes 3/3; rebuilt interactive Debug passes 4/4,
including three HDR and one SDR run. Complete new Release passes **154/154**,
zero failures/skips, **746.22 seconds**, all eleven M28 targets. No VUID/SYNC
hazard diagnostics occur in its test output. Full current Debug is now running
serially after Release, using the verified interactive executable. Code hashes
remain frozen and old CTest histories are archived before replacement. The scope
gate again verifies 87 integration files, 24 overlays, 3,633 ares and 637 SameBoy
files. No full Debug stability or optional physical HDR qualification is claimed.

## Final November 25 current-source qualification

Frozen 500-code-file manifest matches throughout both complete runs. Release
passes **154/154**, zero skips, **753.56 seconds**; actual freshly user-built Debug
passes **154/154**, zero skips, **1508.18 seconds**. All eleven M28 and available
GPU cases pass; captured JUnit has no VUID/SYNC hazard/Validation Error. Historical
CTest directories are archived before further testing. Both suites and exact
source/binary hashes are private under `test-results/m28-hdr-av-20261125-01/`:
`validation-full-release-01.private.xml`, `validation-full-debug-01.private.xml`,
`validation-final-code.private.json` and the interactive-validation source/binary
manifests. No Debug build is claimed from the Codex compiler environment.

The current Debug benchmark passes **141.76 s** under unchanged **180 s**. Earlier
timeout/failure media remain retained; its exact trigger and a general wall-time
improvement are unconfirmed. Final scope verification passes87 interfaces,
24 overlays, 3,633 ares /637 SameBoy files and four negative cases. Mandatory
renderer scope/Windows Debug qualification is verified; optional physical HDR and
SDR-only fallback remain partial, with no universal stability claim.

Final package/privacy/notices recheck passes **3/3**, zero skips, **1.92 seconds**
(`validation-final-packaging-01.private.xml`). Later prose-only reconciliation
does not change the frozen verification code. Original evidence and required
README attribution are verified unchanged before final checkpoint.
