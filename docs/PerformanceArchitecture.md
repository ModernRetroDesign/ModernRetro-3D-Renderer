# Performance, scheduling and resource ownership

Milestone 19 extends the existing application, compatibility runner, Vulkan
renderer and profile machinery. Emulator execution remains on the application
thread; no upstream source, hardware timing, game logic or dependency revision
changes. [Measured baseline](Milestone19Baseline.md) /
[implementation results](Milestone19ImplementationReport.md).

## Frame ownership and overload

The selected backend supplies its rational frame rate. `FixedStep` accumulates
nanoseconds using that numerator/denominator; display refresh is not a simulation
clock. Interactive callers use `advance(elapsed, 4)`: at most four complete native
frames execute in one application update. Up to 250 ms of wall-clock debt is
retained. Larger stalls or sustained overload discard excess **wall time**, report
`discardedWallMilliseconds()`, and slow progress relative to real time. They do
not skip emulated instructions, manufacture source state or discard an executed
gameplay frame. The legacy unrestricted-burst overload remains available.

Every executed frame goes through input forwarding, native execution, copied
observations, decoding, profile/animation advancement and event observation.
Only its visual presentation may be skipped during catch-up. Previous/current
states are the bounded render pair; there is no asynchronous emulation queue.
Interpolation clamps to the latest state while debt exceeds one frame. Pause,
single-step, reset and reload clear scheduling debt appropriately. Mock pause no
longer repeats the same gameplay callback without executing a frame.

`ConsoleSession` continues to require matching geometry/video source-frame IDs
and a rendered native boundary before replacement. Geometry packets and palettes
have shared immutable ownership. Rendering retries never call the emulator.
Snapshot age denotes application publication after read-only decode, rather than
physical input latency. Publication age is reset on timeline/content clearing.

The renderer still uses one submitted frame fence, a bounded swapchain and FIFO
presentation. It waits before reusing command buffers, descriptor pools and mapped
draw/palette buffers. Compositor/display queues and scanout are not measured.
Serial native/GPU/presentation cost can still exceed the available wall-time
budget; neither a universal 60 FPS target nor unlimited catch-up is promised.

## Incremental geometry and resource reuse

`GeometryPresentation::append` accepts a `shared_ptr<const Graphics3DFrame>` for
published immutable data. Repeated views of the same owned frame, suppression
list and source-order mode reuse prepared instances without rehashing meshes or
textures. Camera changes still update rendering/culling. A new frame, changed
suppression or order recomputes content-qualified keys. The borrowed-reference
overload always revalidates content; it must not cache a caller's raw address.
`clear()` invalidates the prepared instances, releases GPU handles and drops the
frame owner. Callers must not mutate an immutable publication through an alias.

Changed vertices, image/palette bytes, dimensions and interpretation continue to
invalidate resources. Transform-only source updates reuse existing GPU mesh
buffers by content. Existing bounded source caches and safe fence/device waits
remain in force. Statistics expose hashed bytes, immutable-frame reuse and
mesh/texture lookup hits. Source reconstruction and inference thresholds are
unchanged; unavailable geometry retains its existing native fallback.

Profile assets carry their validated file/external-buffer dependency identities.
Identical immutable assets prepared by different CPU managers can reuse existing
GPU resources, with kind, image dimensions and color-space checks. Source rig
identity also preserves animation phase across asynchronous manager boundaries.
Changed file/buffer identities reset the relevant model state. Independent raw
streaming texture uploads retain independent ownership/update semantics.

## Vulkan command preparation

Each advanced frame shares material descriptors for identical four-texture and
sampler tuples, including resolved fallback images. This cache lives inside one
completed-fence cycle: dynamic image updates, released handles and resized
targets cannot leave stale descriptors across frame-pool resets. Per-instance
color, UVs, material parameters, transform and palette offsets remain separate
SSBO rows.

Consecutive compatible draws merge into indexed instanced submissions. Vertex
shaders derive a flat draw-row index from the base row plus `gl_InstanceIndex`;
both color and shadow fragment stages use that row. Pipeline/buffer/descriptor
bindings are reused while valid. No additional opaque sorting is introduced,
transparent ordering remains stable, and explicit PS1 source-order presentation
disables instance merging. Culling eligibility and pipeline state must agree
throughout a merged range. Independent-palette, material/alpha/shadow, sprite and
source-order captures are compared against unbatched rendering.

The existing 8,192 advanced draw-row and 65,536 palette-matrix capacities remain
explicit limits. Existing low/medium/high/ultra settings, lighting, particles,
fog, reflection, post-processing and capability fallbacks remain intact. Hardware
ray tracing is not enabled merely because a device advertises its extensions.

## Animation and sprites

Character tracks evaluate global joint matrices once per source update and reuse
them for skin palettes and attachments through `skinPaletteFromGlobals` and
`attachmentFromGlobals`. Existing checked pose entry points remain available as
the reference path. Controllers, local phase, priorities, root constraints,
retargeting, independent instances and accepted-event deduplication retain their
Milestone 18 behavior.

`SpriteAnimator` builds one frame-local identity index instead of repeatedly
searching the entire object list. Hidden duplicates still invalidate identity;
despawn and ambiguity still discard history. Object pointers never survive the
call. Atlas resources remain shared, while every actor retains its own phase,
facing, pivot, nearest sampling, alpha/depth and shadow settings.

## CPU preparation worker

`ProfileRuntime::requestActivation(id, backend, content, sha256, gameProfile,
decodedBudget)` starts/reuses one CPU worker with one superseding pending request.
The default decoded-payload admission budget is 64 MiB; callers may choose up to
256 MiB. Existing per-file, JSON, asset and geometry limits govern reading and
decoding. This is not a cap on total process/driver memory.

The worker owns a separate `ProfileManager`, reads/decodes/validates immutable
assets, and publishes a result under a mutex. It never accesses an emulator or
Vulkan object. `pollActivation` checks current content/context and commits GPU
resources transactionally on the renderer owner. The current presentation stays
active while loading or after failure. Console selection also rechecks the loaded
decoder contract. Interactive theme selection uses this route; explicit legacy
activation/reload and authoring transactions remain available.

Cancellation invalidates pending/results by generation. It does not forcibly
interrupt a file read or decoder already executing. Destruction requests stop,
wakes the worker and joins it before shared storage is destroyed. No unbounded
task creation, GPU work on the worker, or speculative emulation thread is added.
GPU resource creation and commit can still block and are measured separately.

## Diagnostics and benchmarks

F12 opens an opt-in Performance window. It records at most 512 samples per stage
and 32 named stages, showing mean/median/P95/P99/peak, native execution and copy
cost, scene/animation, publication age, backlog, fence/acquire/record/submit/
presentation intervals, completed GPU/pass timing, process memory, resource
counts, uploads, material reuse and indexed triangles. GPU counters describe the
previous completed frame. Counts are not millisecond distributions. Target and
resource bytes exclude unexposed driver/native allocations; process RSS/commit
include them. Input-to-photon and isolated vertex-only skinning time remain
unavailable.

The window exports local history and lets users refresh, select, inspect and
export existing benchmark reports. Original fixture execution uses the CLI;
native/retail execution also reuses F11 and the existing compatibility runner.
Report scanning, parsing and history have explicit size/count limits. Export is
local, never automatic publication.

```powershell
python tools/benchmark_performance.py --exe out/build/verified/Release/ModernRetro3dRenderer.exe --out test-results/milestone19/sample --runs 3 --frames 96 --objects 512
ModernRetro3dRenderer.exe --performance-native n64 --duration 180
ModernRetro3dRenderer.exe --performance-native ps1 --duration 60
ModernRetro3dRenderer.exe --performance-native n64 --duration 10 --native-original
python tools/benchmark_performance.py --before BASELINE.json --after CURRENT.json --out test-results/milestone19/comparison
```

Fixture workloads A/B/F/G/H cover mock 2D/3D, immutable-frame camera views,
1,024/4,096 static instances, 128/512 skeletal actors, 512/2,048 sprites and
advanced graphics. The existing graphics smoke adds particles, SSR/reflections
and graphics-feature regressions. Existing native reports supply C/D/E rather
than another game configuration format. Short/medium/extended native conventions
are 10/60/180 seconds; `--duration` accepts 2–3,600. Durations and completed actions
are measured, never assumed from a mode name.

Normal performance runs remove forced validation-layer environment overrides.
Debug correctness runs enable Khronos/synchronization validation. Comparisons
require matching build configuration, hardware/driver, resolution, object/frame
counts, platform and layer environment. Report distributions use nearest-rank
percentiles and population variance; extended fixture statistics retain at most
8,192 samples per metric. Frame-wall timing includes polling/update/render, while
additional correctness captures are outside that timed sample. Relative/absolute
timing, variance, process-memory and upload tolerances are configurable. Raw
negative results are retained, including increased FIFO waiting after faster CPU
work. Median-of-three summaries do not turn microsecond noise into GPU wins.

Native timed scenarios use original fixtures, ordinary frame-indexed controls,
profile/preset switches, pause/step/resume, resets, reloads, resizing and supported
fullscreen transitions. Over-4,096 display modes are outside the existing target
budget and recorded as unavailable. Frozen full exposed RAM/native-video/frame
checks are scoped to reported configurations, frames and initialization; they
are not save-state equivalence or proof for arbitrary retail gameplay.
Replacement is selected explicitly and actual skeletal/sprite/replacement
presentation counts must be nonzero in the applicable tests. `--native-original`
provides the lighter presentation comparison while keeping the same observers,
decoder and profile updates; it is not an instrumentation-off or standalone-core
control. Native diagnostics sum work executed in the current application update,
including catch-up, and do not repeat a stale scene/decoder timer on idle updates.

Existing required capture/snapshot payloads and upstream observers are retained.
More selective capture, dirty memory, asynchronous emulation, deeper GPU pipelining
and automatic quality changes are not assumed harmless. They require their own
measurements and authority evidence. Device-loss recovery and other untested
hardware behavior remain explicitly unavailable.
