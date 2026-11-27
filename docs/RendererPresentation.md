# Renderer display, photos and local video

Milestone 28, November 24, 2026. These tools change presentation only. Original
game execution, video publication, audio clocks and progress remain emulator-owned.
N64 and retail/disc PS1 emulator states remain disabled. M27.5 is incomplete;
the interrupted native PS1 investigation has not been resumed.

## Cache and startup reports

The Vulkan renderer keeps a **private, machine-specific pipeline cache** in its
SDL preference directory. The F12 performance workspace shows the actual cache
status, pipeline creation host time and startup phases, can request cache clearing,
and exports a new private startup report. A missing, locked, corrupt, incompatible
or unwritable cache falls back to ordinary pipeline creation. Clearing affects
recognized files in the marked cache directory; unrelated files are retained.

Identity covers the application/renderer build, actual selected shader words,
layout, Vulkan vendor/device/driver/API and pipeline-cache UUID. Loading checks
size, digest, identity and the Vulkan header before driver submission. Saving
occurs after renderer work completes. A valid previous generation can recover
from a damaged current generation. This is not an emulator state or portable
remaster asset. Do not distribute it.

Startup reports distinguish measured host intervals from unobserved OS loading,
physical scanout and lazy game/audio initialization. First presentation means a
successful present API return. Cache acceptance is not a count of driver cache
hits. The controlled measurements show lower pipeline creation time in some warm
runs, but **do not establish a general end-to-end startup speedup** with OS and
driver caches uncontrolled. See [measurements](Milestone28Performance.md).

## CRT display controls

Open the renderer display controls, or the captured-scene viewer's Photo Mode. Clean,
consumer, arcade, professional and subtle presets expose scanlines, shadow/aperture
masks, curvature, glow, softness, color bleed, vignette, convergence, brightness
and static interlace simulation. Reduced contrast is the default. There is no
temporal flashing. Disabled or all-neutral settings bypass the CRT pass exactly.

The default game policy leaves editor controls readable. A separately authored
HUD can bypass treatment; a HUD already baked into native game pixels cannot be
separated. Entire-presentation treatment includes the editor only when explicitly
chosen. Profile defaults, local overrides and per-target project drafts are
distinct. Save a project draft through the existing project history controls;
local global display preferences are private. No per-game hardware setting changes.

## Captured Photo Mode

Open an existing `.mrrscene` capture/project with `mrr_scene_viewer`, then enter
Captured Photo Mode. Orbit, pan, zoom, roll, captured-camera reset and framing controls
operate on the derived captured-scene camera. Orthographic zoom changes ortho height.
Adjust exposure, grading, fog/weather, lights, available art/graphics settings,
CRT and object visibility. Native surfaces retain their fixed original camera;
these controls cannot recover unseen game-world geometry. Depth of field is
unavailable. Original framebuffer PNG export preserves original bytes.

Save a named viewpoint to preserve camera and presentation settings. Restore,
delete and private metadata export use the same project history/autosave system.
Bookmarks bind capture digest, profile revision and project identity. Exported
metadata is not an automatic cross-project import. At most 32 bookmarks are
accepted. Legacy M27 camera bookmarks remain readable.

Choose an output folder and screenshot dimensions, then take the photo. Actual
geometry rerendering at **1600 × 1200** is qualified on the owned fixture. Input
bounds extend to 4096 per axis, but other dimensions/aspect ratios and driver
resource limits are not universally qualified. Increasing dimensions cannot
reconstruct missing native detail. The original capture remains immutable.

For local automation, for example:

```text
mrr_scene_viewer --project PRIVATE_PROJECT --photo-mode yes --photo-move orbit-left --photo-save-viewpoint "View one" --screenshot-size 1600x1200 --screenshot-folder PRIVATE_PHOTOS --render-frames 65 --display-output sdr
```

Finite CLI workflows save project edits on ordinary completion. Fresh-process
restore/export/delete use zero-based `--photo-restore-viewpoint`,
`--photo-export-viewpoint` and `--photo-delete-viewpoint`. UI actions use the same
workspace operations. The viewer links no native emulator target.

## Local recording

Open **Local video recording** from the display controls. Select a private output
folder, 30/60 FPS, maximum duration/size, mixed audio and editor-overlay policy.
Start, pause/resume, stop/finalize and open-folder controls expose the actual
session, queue, held-frame, dropped-frame, silence, error and finalization state.
Select Original, remastered, comparison or captured presentation through its
existing controls. The recorder captures that view; it does not generate missing
native frames. Pause removes recording time while gameplay continues.

The supported format is **AVI 1.0, uncompressed lossless SDR BGR24 video and
optional 48 kHz stereo PCM16**. This project-owned encoder/muxer needs no external
codec. Files are large: 1920 × 1080 at 30 FPS is about 178 MiB/s before audio.
The actual default file bound is 1 GiB; raw clips can reach it quickly. Limits
are 1920 × 1080, 1–120 seconds, 1–2047 MiB, four queued CPU images, two renderer
readback slots and two seconds of queued PCM. Low disk space, incompatible output,
oversized render targets and file conflicts fail explicitly. Existing files are
never overwritten. Resize finalizes the old-size clip; start another afterward.

Worker writes, indexing and finalization occur outside native execution. Failure
retains a partial file and an error; it does not claim a finished AVI. Wait for
**Completed** before using the final file. A successful final file has actual
track lengths/index/trailer, SHA-256 and private session metadata. The internal
cinematic decoder remains Matroska-only; it does not play these AVI files. Use an
external AVI/raw-video player. Actual files were independently decoded in tests.

Audio observes accepted final mixed output after device delivery succeeds,
including presentation replacements, without modifying source PCM. Muted,
paused or rejected output has no invented source audio. Gaps/overflow and silence
are counted. Host present return plus accepted PCM/queued-audio estimate provide
the recording clock; there is no physical display/speaker latency guarantee.
Owned short-marker qualification uses **one 30-FPS frame plus one 800-frame PCM
block = 50 ms** tolerance. Buffered pause cuts are decoded at both frame and
mid-frame boundaries for 30/60 FPS; actual paused GPU clips are decoded in SDR
and scRGB. Pause trims the recorder's unencoded queued PCM tail so it cannot mask
resumed audio. Already encoded edge audio has at most one-video-frame
quantization. Original PCM and the device queue are untouched. Long clips,
physical devices, all retail games and every 60-FPS workload remain unverified.
Performance can require explicit held images or drops; counters must
be considered before assuming native frame identity.

Entire-presentation CRT cannot exclude editor pixels already baked into that
pass; choose game/HUD treatment or include overlays. Static scene captures have
no source audio. `--record-offline PRIVATE_FILE.avi --render-frames 65` deliberately
records video only. Private project presets can retain settings and an external
recording reference; the video is not copied, imported or automatically revalidated.
An optional `--recording-seconds N` selects the existing recorder duration limit
(1–120 seconds, default 120). Render-iteration counts do not bound host-clock
recording duration. The photo regression retains its full 65-iteration workflow
and 1600 × 1200 photo while explicitly limiting its video to one second; all AVI
integrity checks and its 128 MiB validation bound remain in place.

## Optional HDR output

SDR is the default. Explicit **scRGB** output requires OS HDR enabled, the public
swapchain colorspace extension and an actual `R16G16B16A16_SFLOAT` /
`EXTENDED_SRGB_LINEAR` surface pair. Unsupported requests retain SDR and report
the reason. Detected HDR10/PQ pairs are informational: **HDR10 output is not
implemented**. Intermediate floating-point rendering alone does not prove HDR.

The display panel reports actual selected format/colorspace, observed OS/window
HDR status, white level/headroom and requested paper white/peak. Saved output
preferences apply at the **next launch**. Alternatively:

```text
ModernRetro3dRenderer --display-output scrgb --paper-white-nits 200 --peak-nits 1000
```

Paper white is bounded to 80–400 nits, peak to paper white–4000. Linear scRGB 1.0
represents nominal 80 nits; renderer SDR white is scaled by paper-white/80 and
highlights are clipped to the requested peak. The nominal scale follows the
[Windows scRGB convention](https://learn.microsoft.com/en-us/windows/win32/direct3darticles/high-dynamic-range).
The actual enabled-HDR desktop
surface was tested numerically with grayscale, RGB primaries, UI white and CRT,
and Vulkan synchronization validation. **Measured physical panel luminance,
calibration, gamut accuracy and monitor hotplug/OS HDR toggling are unverified.**
Restart after output configuration changes; refresh only updates observations.

PNG and AVI remain **8-bit SDR**: HDR readback is normalized at paper white,
brighter values clipped, then sRGB encoded. This explicit capture policy is not
HDR recording or a highlight-preserving tone mapper. Native original PNG remains
byte-preserving. No operating-system HDR setting is changed automatically.

## Privacy and current qualification

Cache envelopes, startup reports, photo metadata, local preferences and marked
recordings are private. Public release and portable-project validation reject
their recognized contents, including renamed cache/AVI payloads. Project
authoring data is stripped from portable packages. Arbitrary unrelated user media
cannot be identified solely by a filename; review redistribution rights.

M28 overall remains subject to the [acceptance report](Milestone28ImplementationReport.md),
historical failures and optional physical HDR/fallback limits. Current complete
Release and real user-built Debug each pass154/154, zero skips. Do not interpret
successful owned renderer fixtures as universal game, device or physical HDR
qualification.

The complete154-test results in this M28 history predate later failed pre-M29
gates. They are not current M29 qualification; see
[current verification](Milestone29Verification.md) for source/build identities,
targeted outcomes and outstanding full gates.

## Recording start and source time

The clip begins with the first captured image. Unobserved leading recording
intervals are omitted from both video and audio; they are never filled using a
future image. The private session report records the common source-time offset.
CFR frame-time quantization remains at most one recording frame. Pauses remove
recording time and leave game execution/output unchanged. The encoded duration
bound begins at the first observed interval; initial video acquisition is bounded
to the existing two-second interval limit. This startup correction passes current
complete Release154/154 (753.56s) and real user-built Debug154/154 (1508.18s),
zero skips. Historical results remain in the implementation/investigation reports.
