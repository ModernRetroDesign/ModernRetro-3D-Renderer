# Milestone 28 — renderer performance, display and capture

November 24, 2026. Implementation plan, not completion evidence. The current
working source matches all 1,191 files in the preserved M27 source checkpoint.
Git baseline: `master`, `bddace8792a9e1386b77d8fd4c9fc3acf229eb43`, with
150 modified tracked files and 643 untracked source/assets/documents before M28.
Those changes belong to earlier work and must not be reset or omitted.

## Scope and preservation

Milestone 27's offline functionality is implemented and qualified in its named
configurations. Its broader native/regression ledger remains PARTIAL.
**Milestone 27.5 remains incomplete and is not resumed.** Its private records,
earlier failures and known PS1 restrictions are retained without invasive crash
diagnosis, native memory manipulation or security workarounds.

N64 and retail/disc PS1 production native states remain disabled. Complete PS1
multi-disc visual continuation stays unqualified. No upstream emulator source,
serializer, original media, timing, initialization or dependency pin is changed.
Ordinary required regression runs may record existing failures; they do not
authorize another native investigation or comparison relaxation.

The baseline campaign preserves the entire existing private test-evidence tree
and generated CTest reports before replacement, then retains incremental report
versions after each configuration. The old M27/M27.5 source/evidence archives,
projects, installed packages, captures, private saves and cards remain in place.
No private outputs are automatically published or put into source packages.

## Existing implementation to reuse

- One shared in-memory `VkPipelineCache` already feeds graphics pipeline creation.
  It currently has no persistence or device/shader metadata envelope.
- The renderer already provides GPU readback, resource counts/bytes and F12
  performance history. Existing timing distinguishes submission/present calls
  from physical display scanout; M28 must retain that distinction.
- The M27 standalone viewer owns renderer-only scene inspection, camera controls,
  bookmarks, shared project history/recovery and high-resolution PNG output.
- Existing advanced/post-processing, lighting, grading and UI composition remain
  the renderer; CRT is an optional display treatment with a strict neutral bypass.
- The existing final presentation mixer/output is the recording audio source.
  Recording observes its selected mixed PCM and never creates a second mixer or
  claims original music/effects can be separated.
- The audited FFmpeg 8.0.3 SDK is decoder-only: VP8/VP9/Vorbis/FLAC/PCM-S16LE,
  Matroska input, file protocol, no encoders/muxers/network/GPL/nonfree components.
  Playback support alone does not establish recording support.

## Ordered implementation and evidence

1. Complete fresh Release/Debug baseline builds and existing tests, preserve all
   outcomes, and finish the rendering/settings/startup/audio/storage audit before
   modifying production code. Do not pursue native failure causes.
2. Reuse the existing Vulkan cache with bounded validated storage in the host's
   private cache directory. Bind payloads to application/renderer build, shader
   content/layout, vendor/device/driver and Vulkan cache UUID. Validate file size,
   integrity and native cache header before API use. Errors fall back to an empty
   in-memory cache; safe publication protects existing valid data. Test actual
   process restarts, invalidation, corruption, deletion and pixel preservation.
3. Extend existing F12 instrumentation with bounded startup phases and private
   reports. Measure cache/pipeline/shader/assets/catalogs and first submission/
   present separately, distinguishing application and selected-game startup.
   Define clean-project-cache and warm restart without claiming an OS cold disk.
   Optimize only measured host-side bottlenecks without skipping integrity checks.
4. Add original configurable CRT presets and a documented post-process order.
   Handle source-framebuffer/2D/3D, authored HUD versus editor UI, scaling, resize,
   transparency and captured output. Disabled effects preserve prior pixels;
   effects never change native hardware, clocks or source publication.
5. Add a dedicated offline Photo Mode by extending the existing viewer and camera
   operations. Save identity-bound viewpoints and presentation settings through
   the same project/Vault/Session history. Retain immutable captures and qualify
   real geometry re-rendering, output resolution, cleanup and fresh-process reopen.
6. Audit a separate optional recording configuration of the **same unmodified
   pinned FFmpeg 8.0.3 source**. Target FFV1/FLAC in Matroska, retaining required
   decoders and shared LGPL/source/notices gates. Preserve the old SDK. Enumerate
   actual codecs/muxers/protocols; do not assume the new build succeeds or support
   MP4/H.264/H.265 by implication. No new emulator dependency is authorized.
   **Observed outcome:** Git Bash cannot create its MSYS named object (access
   denied). No security/toolchain repair is attempted. The unverified helper
   changes are preserved in a private diagnostic archive and baseline tools are
   restored exactly. The independent project-owned fallback uses bounded AVI
   1.0 uncompressed lossless BGR24 and PCM16, adding no runtime dependency. It
   requires explicit short-clip/file-size limits; no compressed-codec support is
   claimed. The installed external decoder is a local verification tool only.
7. Reuse GPU readback with bounded completed-frame queues and an encoding worker.
   Record presentation/mixer timestamps separately from emulator time. Declare
   frame selection/duplication/drop policy, pause compression, drift tolerance,
   resolution/format/queue/duration/disk limits and errors. Never block native
   execution on encoding or step an emulator to fill video frames. Finalize safe
   local output before publication and independently decode real video/audio.
8. Inspect actual Vulkan surface formats/color spaces and accessible OS display
   capabilities. Keep SDR verified fallback. Implement/qualify optional HDR only
   to the available evidence; synthetic transfer-function tests cannot certify
   physical monitor luminance or an untested active output mode.
9. Save display/photo/recording preferences through existing projects and profiles;
   exclude private recordings, cache files and machine-specific data from portable
   remaster/release packages. Preserve existing notices and README attribution.
10. Execute new headless, renderer/GPU, cache restart, CRT, photo, real recording,
    synchronization and available display tests. Run complete final Release and
    Debug suites, available Vulkan validation, scope and license gates. Retain
    every failed result and state actual limitations in the 64-requirement matrix
    and completion report, with measured performance and M29 priorities.

## Standards references

Cache handling follows the public
[Khronos pipeline-cache header contract](https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineCacheHeaderVersionOne.html)
and [pipeline cache APIs](https://docs.vulkan.org/spec/latest/chapters/pipelines.html),
using the project's pinned headers and actual device properties. Cache data is
driver-specific, not a universal portable shader binary.
The [FFmpeg muxing lifecycle](https://ffmpeg.org/doxygen/7.1/group__lavf__encoding.html)
describes header/packet/trailer responsibilities; the exact pinned 8.0.3 source,
headers, build flags and runtime capabilities remain the implementation authority.

No feature is verified by a UI control or enum alone. Unavailable physical HDR
and other unexecuted workflows stay explicitly unverified or not applicable.
