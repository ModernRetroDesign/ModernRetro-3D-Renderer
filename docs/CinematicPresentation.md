# Cinematic presentation

Milestone 22 adds independent video, camera and dialogue presentation. The emulator
continues to execute original scripts, controls, hardware/audio timing and native
video. Replacement files never schedule a native step or write observed memory.
Original is the default. Unknown identities and unavailable semantics retain it.

## Build and run

The normal build works without a video SDK. In that configuration video replacement
reports unavailable and preserves original output. The audited Windows/MSVC option is:

```powershell
python tools/build_ffmpeg_sdk.py --archive <local-ffmpeg-8.0.3.tar.xz> --out <new-output> --bash <git-bash.exe> --make <make.exe> --jobs 4
python tools/verify_ffmpeg_sdk.py --sdk <new-output>/sdk
cmake -S . -B out/build/verified -DMRR_FFMPEG_ROOT=<absolute-sdk-path>
cmake --build out/build/verified --config Release --parallel 4
```

Use an x64 MSVC developer environment, Git's shell and GNU make 4.4.1. The builder
requires the exact official source archive and an empty destination, creates no
upstream patches and records build flags/runtime hashes. Existing project and
emulator revisions are unchanged. See `third_party/ffmpeg/identity.json`.

`--cinematic-demo` runs the owned NES movie; `--cinematic-n64-demo` runs the owned
N64 scripted scene. Start begins the original game sequence; B skips through its
original code. The Cinematics authoring panel selects Original, Replacement or
Compare. Normal original controls remain in effect. `--cinematic-smoke` and
`--cinematic-n64-smoke` exercise the native acceptance scenarios in isolated copies
of public profiles/assets, without user saves or commercial captures.

## Media contract

FFmpeg **8.0.3**, revision `8ae0b34901ba60a802f183ee75a250a9fc3e09a5`, provides
software VP8/VP9 video and optional Vorbis, FLAC or signed little-endian 16-bit PCM
audio. Containers are WebM/Matroska (`.webm`/`.mkv`); exactly one video and at most
one audio stream are accepted. WebM itself normally carries Vorbis; FLAC/PCM use
Matroska. MP4/MOV/AVI, H.264/HEVC/AV1, proprietary middleware, network protocols,
multiple video/audio track selection and embedded subtitle streams are unsupported.
Use external strict UTF-8 SRT or authored cues. Still/transition type labels do not
add an arbitrary image-sequence or native movie decoder.

Files are local, root-confined, at most 1 GiB/two hours, 1–120 fps and 3840×2160.
The decoder supports changed video dimensions within those bounds; that branch is
not a claim of a qualified retail resolution-switch sequence. Audio accepts 1–8
channels at 8–192 kHz and converts to the existing 48 kHz stereo float mixer.
Unexpected midstream audio format changes fail safely. Each decoded audio frame
has at most 32,768 output stereo frames. Codec allocation requests are capped at
64 MiB; this is an individual allocation limit, not a total process memory cap.

Color is converted according to SDR matrix and range, then transfer-converted to
sRGB RGBA8 for the existing sRGB Vulkan texture path. BT.709 primaries are supported;
PQ/HLG and other primaries fail safely. Missing metadata is visible in diagnostics:
SD uses BT.601 matrix, HD uses BT.709; unspecified primaries/transfer use BT.709,
unspecified range is limited. These are explicit interpretation assumptions, not
evidence about an unlabelled commercial video. Full range and supported SDR
transfer codes are implemented; the completion report names the fixtures actually
tested. No HDR output or physical color calibration is claimed.

One producer thread owns file I/O and codec work. Consumer locks cover only bounded
queues: four RGBA frames, one held frame, 64 audio blocks and a bounded in-flight
decode result. GPU display reuses one texture until dimensions change. Decoder and
audio-stream cancellation uses at most three background retirement jobs and three
deferred bundles; starts wait when two jobs or any deferred bundle remain. The
deferred exit handles a pending audio result filling the third worker before source
end, without joining an active decoder on the hot path. Preview requests retry after cleanup. Shutdown
joins those workers and may wait for OS file operations; arbitrary unresponsive
network drives are not a supported input. No entire-movie frame cache exists.

## Detection and synchronization

A v1 cinematic profile binds exact system, backend, 40-character core revision and
64-character content SHA-256. Each memory field specifies region, offset, width,
byte order, evidence and a verified flag. Optional bounded guards reject incomplete
packets. Identity, active, skip, position, scene and dialogue have separate confidence
gates. Candidate values may appear in inspection, but cannot activate replacement,
skip native content or authorize semantic captions. Framebuffer/music changes alone
do not verify a cutscene or dialogue ID. Specific evidence remains the author's
responsibility; setting a flag does not independently prove it.

Sequences map source identity/optional scene with explicit priority. Duplicate
precedence and unsafe cross references are rejected. Native end or skip always wins,
even when replacement audio/video is late, buffering, missing or longer than source.

* **Source** follows verified source position divided by its documented ticks/sec.
* **Frames** uses rational native frame rate since an observed inactive→active
  transition. Loading an already-active scene without a known start retains Original.
* **Authored** is an explicitly approximate wall-clock presentation, capped per poll.

Pause holds the source timeline. An explicit asset preview can play/seek while the
game is paused, through the same audio mixer/device, without advancing native frames
or the game's audio sample counter. Preview completion/stop restores source mode.
Fast-forward uses Original and cancels replacement; resume reconciles to observed
source time. Rewind/generation/frame-back/source-position-back notifications clear
the presentation epoch, queues, event history and stale overlays. Source-clock
position can reconcile; frame-clock sequences require a new verified start.
Duplicate observations of one frame do not replay events. A paused profile edit
may carry an already observed frame anchor only for the exact same binding, read
contract and source conditions. A changed contract cannot borrow that anchor.

Current native interfaces expose no save/load-state or rewind API. The above is
tested presentation notification policy; native end-to-end save-state acceptance
remains **unavailable**, with no fabricated serialization or initial state.

Video selection never displays a future frame. Late frames older than 150 ms retain
Original; short video defaults to Original at EOF. Explicit hold-last is available,
but native end still stops it. Audio is indexed in canonical samples from the same
source time; held source positions do not repeatedly emit historical audio.
Replacement cinematic audio requires unit mapping speed; time stretching is unavailable. Non-unit speed mappings are video-only with native Original/selective fallback audio. Seeks flush codecs, resampler, queued samples and SDL presentation PCM. Digital
timestamp/quantization and queue-plus-device-period estimates are measured separately
from unmeasured physical display/acoustic latency.

## Audio, camera and dialogue

The M21 mixer and sole SDL output remain the only audio path. Original keeps the
native mixed bus. Full replacement explicitly mutes **all** native sounds during
the sequence. Overlay adds replacement and may duplicate music. Selective requires
verified separate music/effect buses; current native adapters expose only final PCM,
so native selective requests retain Original. No guessed stem separation or native
audio timing change is permitted. External M21 WAV/FLAC/Vorbis assets may supply a
looped cinematic bed independently of embedded movie audio.

In-engine/camera sequences require an exact qualified frame decoder, verified
geometry/camera at the current source frame and authored world evidence. Screen-only
extraction cannot authorize free-camera views. Camera keys contain seconds, eye,
target, up, FOV, planes, exposure and cut/linear/smooth easing; optional object
tracking follows actual published positions. Camera changes affect only the copied
render scene. Existing mesh, skeletal and directional-sprite presentation remains
source synchronized. Owned N64 verification concerns published object transforms
and authored pose mappings, not native retail skeleton/bone extraction.

Captions, speaker labels, portraits, choices and wrapping reuse M20 UI/font/layout
and Vulkan compositing. Choices are labels; input remains game-owned. Unsupported
source dialogue IDs retain whole Original when dialogue is required. Locale/font
fallback is bounded by the existing bitmap-font system; arbitrary shaping/OCR or
automatic commercial text translation is not provided. Order is world/video,
transition/fade, caption UI, then authoring/debug UI. A whole-frame dissolve keeps
native UI during partial opacity and shows replacement captions once opaque.

Preserve letterboxes/pillarboxes, fill crops, reframe uses an explicit normalized
crop, and stretch is an explicit distortion choice. Source sample aspect ratio is
included; Compare preserves Original on the left and replacement on the right.

## Authoring and privacy

`profiles/schemas/cinematic-profile.schema.json` describes structural v1 fields.
The typed loader additionally validates finite/bounded values, strictly ordered
camera keys, non-singular camera basis, evidence requirements, reference/precedence
uniqueness, source confidence, root confinement, actual media and resource limits.
Schema success alone does not establish reconstruction or cinematic compatibility.

The Cinematics panel provides observation inspection, asset/path/author/license
selection, Original/Replacement/Compare, preview play/pause/seek/stop, a timeline
table, camera/cue/timing editors and complete JSON editing. Validate/Save As prepares
a private copy before activation; failed activation keeps the previous profile.
Revert restores the last validated profile. This is a structured authoring workflow,
not a nonlinear video editor or automatic retail movie detector. Existing F9
analysis tools remain available. Optional evidence records only declared scalar
observations, capped at 256 frames; commercial frames, PCM, extracted dialogue and
memory dumps are not exported automatically.

Release packaging selects named public files. Private generated profiles, analysis,
saves, ROMs/BIOS, captures and experimental emulator binaries remain excluded.
Decoder-enabled packages require all five audited shared DLLs, their matching source
archive, build script/configuration/changes and full LGPL terms. The application is
MIT; FFmpeg retains LGPL-2.1-or-later. Users may replace/debug those shared libraries;
no reverse-engineering restriction is imposed. See [FFmpeg legal guidance](https://ffmpeg.org/legal.html).
Software license compliance does not establish jurisdiction-specific patent clearance.

See [owned source contracts](CinematicHomebrew.md),
[measured implementation report](Milestone22ImplementationReport.md) and
[criterion audit](Milestone22CompletionAudit.md) for actual tested limits.
