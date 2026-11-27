# Milestone 19 implementation and measured acceptance

November 21, 2026. Renderer-owned performance, scheduling, diagnostics and resource
work is implemented. This report distinguishes measured local acceptance from
unavailable hardware, retail semantics and process-wide leak attribution. The
[61-row audit](Milestone19CompletionAudit.md), [architecture](PerformanceArchitecture.md)
and [baseline](Milestone19Baseline.md) define the tested scope. Earlier milestone
reports remain historical evidence rather than current test totals.

## Preserved authority and baseline

The pre-change checkpoint contains 685 source files at
`out/m19-baseline-source.zip`, SHA-256
`97280bc62edf1fe73c26f9de26da1b2195299b3fd2cc6c1666bb10e204dc1b60`.
Per-file identities are retained locally in
`test-results/milestone19/baseline-source.private.json`. Pre-existing M15–18,
licensing and release work is preserved. M19 changes are A (presentation,
reconstruction, animation and assets) or B (application scheduling and read-only
diagnostics through existing interfaces). There are no emulator/adapter/overlay,
game, firmware, dependency-version or existing-license changes.

Pinned ares v148 is commit `0aafd85789215e84e1e43415c07d4c88461b7899`;
SameBoy 1.0.5 is commit `ea667ad79aa28409f034b1fd6da7304e1844750d`.
The existing observation SDK remains
`acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60`;
SameBoy's DLL remains
`1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b`.
PS1 remains experimental. No new core, upstream submission or publication occurs.

Before implementation, Release passes 54/54 in 155.80 s and preserved Debug
passes 54/54 in 552.52 s. An initial Debug build lacked the compiler's standard
library environment (`ctime` unavailable); the failed log and successful retry
are retained. These are separate from the final 59-test suites below.

## Measurement conditions

Intel Core i7-13700KF, 24 logical processors; NVIDIA GeForce RTX 5080,
driver 616.56, 16,303 MiB reported by the local driver tool. Windows reports NT
10.0.26200.9711 / 25H2. MSVC 14.44.35207, Windows SDK 10.0.19041.0,
Ninja Multi-Config. Vulkan raw API version 4211039 and raw driver version
2584608768 are stored in each report. Timestamp queries are supported;
ray-tracing extensions are advertised but hardware ray tracing is not enabled.
This is one hardware/driver configuration, not a cross-vendor certification.

Original-fixture performance uses Release, 640x400, FIFO, eight warmup frames
and 96 measured frames per workload, three independent processes at object
parameters 128 and 512. Tables are the median of the three run medians.
Nearest-rank percentiles, population variance, maximum, sample counts and
16.667 ms outliers remain in raw JSON. Input/correctness captures do not inflate
the timed frame sample. GPU values describe completed timestamps, not scanout.
The embedded Git revision alone cannot identify this already-dirty workspace;
the helper records the executable SHA and the source checkpoints qualify it.

Normal performance runs explicitly remove `VK_INSTANCE_LAYERS` and
`VK_LAYER_VALIDATE_SYNC`. Earlier forced-layer runs remain diagnostic evidence
under `baseline-128`/`baseline-512`; they are not shipping-performance claims.
The instrumented baseline executable is preserved separately with SHA-256
`5b1ab54119254fabba6307d3ff9f9bd0faf479695aa7410bec2dbe22b3c0be96`.
Normal baseline and final reports are in `baseline-clean-{128,512}` and
`final-clean-{128,512}` under the ignored local M19 results directory.
Later native-harness corrections do not change this fixture benchmark path.

Matched comparison requires the same configuration, device/driver/API,
resolution, object/frame counts, host and layer environment. Timing thresholds
remain 15% + .05 ms; variance 50% + .25 ms²; process memory 10% + 32 MiB;
upload allowance zero. `final-comparison-{128,512}` retains every improvement
and negative result. A threshold is a diagnostic flag, not permission to change
rendering accuracy or native comparisons.

## Bottlenecks and implemented changes

* The same immutable geometry publication was rehashed on every camera view.
  Shared ownership now permits prepared-instance reuse. Borrowed frames still
  revalidate; changed bytes, suppression or source ordering invalidate safely.
* Advanced rendering bound and submitted each repeated mesh separately.
  Per-frame material descriptors and valid pipeline/buffer bindings now reuse
  state. Consecutive compatible rows use indexed instancing with independent
  material/transform/UV/color/skin rows. No new sorting occurs. Explicit PS1
  source ordering bypasses merging.
* Palettes and each attachment repeatedly traversed the same joint hierarchy.
  Tracks now calculate globals once and reuse them. The checked reference API
  remains available and is compared directly.
* Sprite identity lookup searched all objects for every actor. One frame-local
  index removes that quadratic traversal while retaining hidden-duplicate,
  despawn and ambiguity rules.
* Profile preparation blocked the application for about 21 ms. A single bounded
  CPU worker prepares immutable data. Main-thread, context-checked GPU commit
  remains transactional. Dependency-qualified reuse preserves unchanged GPU
  assets and rig phase across independent preparation managers.
* Interactive catch-up could monopolize one update. The rational scheduler now
  executes at most four source frames per update and retains at most 250 ms wall
  debt. Excess wall time is reported; native frames/instructions/events are not
  skipped. Sustained overload can still slow wall-clock progress.
* F12 adds bounded opt-in stage distributions, completed GPU/pass timing,
  memory/resource/upload counters, publication age/backlog and local report
  inspection/export. Current-update native work is accumulated rather than
  repeating stale decode/scene costs on idle presentations.

## Before and after

All entries below are milliseconds. “Record” is CPU command recording, distinct
from FIFO-containing render-call time. Logical rendered instances are unchanged.

| Workload / stage | 128 before | 128 after | 512 before | 512 after |
|---|---:|---:|---:|---:|
| Immutable geometry, camera-only update | .8245 | .0009 | .8176 | .0009 |
| Static 1,024 / 4,096 instances, prepare | .2479 | .1967 | .9625 | .7788 |
| Static instances, record | .3559 | .0728 | 1.1973 | .2198 |
| Static instances, GPU | .055904 | .056864 | .145728 | .154944 |
| Skeletal 128 / 512 actors, update | .1915 | .1742 | .8220 | .6272 |
| Skeletal actors, prepare | .2620 | .2374 | 1.1459 | 1.0185 |
| Skeletal actors, record | .2381 | .1453 | .8861 | .5085 |
| Skeletal actors, GPU | .047904 | .047456 | .144672 | .136992 |
| Sprite 512 / 2,048 actors, update | .4119 | .1439 | 6.0071 | 1.0083 |
| Sprite actors, prepare | .1206 | .0972 | .6083 | .5228 |
| Sprite actors, record | .1116 | .0283 | .3320 | .0382 |
| Sprite actors, GPU | .025344 | .024608 | .058048 | .067168 |
| Advanced graphics, record | .1010 | .0460 | .2809 | .0793 |
| Advanced graphics, GPU | .049280 | .050080 | .068864 | .071168 |

At parameter 512, static command recording falls 81.6%, sprite update 83.2%,
skeletal update 23.7%. Static submitted calls fall 2,048→2 at parameter 128 and
6,821→17 at 512, while the logical instance count is preserved. One shared
material descriptor replaces repeated per-row allocations. GPU results are
mixed: the static and sprite workloads increase by about nine microseconds at
512. These are not described as GPU speedups.

Across 104 views, immutable-frame hashed bytes fall
112,206,848→1,078,912, with 103 owned-frame hits. Texture and mesh uploads remain
five and 33 for the complete suite; dynamic invalidation remains tested.
The separate 128-node/palette/three-attachment reference measures
.0350453→.0100745 ms per actor (about 71% less CPU time). Total character GPU
render cost is measured above; isolated vertex-only skinning cost is unavailable.

Synchronous profile activation remains about 21 ms. Six asynchronous requests
measure median request costs .0037/.0058 ms at parameters 128/512; CPU workers
take 20.674/21.8426 ms and cached owner-thread commits .020/.031 ms. Twenty-five
mock gameplay frames execute during six preparation requests. The work moves
off the application thread; total decode work does not disappear. Already-running
file decoding is not forcibly interrupted, and uncached GPU commits can stall.

### Negative results and attribution

All three parameter-128 paired comparisons have no flags under the recorded
thresholds. Parameter 512 has two distinct flag types, retained without threshold
changes (`comparison-campaign.private.json` records all six comparisons):

1. Sprite render-call median increases 2.74–2.78→7.44–7.59 ms in all three pairs
   while update falls about 6.01→1.01 ms. Faster CPU work reaches FIFO earlier
   and waits longer. Final measured whole-frame wall time is near 8.55 ms;
   the older harness records separate update/render costs rather than that
   combined metric. Mean update+render sums are 8.786–9.033 ms before and
   8.535–8.545 ms after. Render-call time alone would incorrectly imply a throughput
   regression. No FPS improvement is claimed.
2. In one of three pairs, mock 2D render-call variance increases .12→.64 ms². The raw
   outlier is retained; its cause was not isolated. It is not attributed to an
   emulator or removed from the comparison.

Median process memory after all fixture workloads changes by only a few MiB:
at 128 private commit 442,318,848→443,113,472 B and working set
238,075,904→239,190,016 B; at 512 commit 448,380,928→446,914,560 B and working
set 242,089,984→240,766,976 B. There is no general memory-reduction claim.
All fixture owners release back to the starting renderer map counts (zero
meshes, two renderer fallback textures), not zero driver/native memory.

The unchanged 80-frame N64 hybrid smoke, three processes, separately measures
native execution/copy/observers rather than attributing them to rendering:

| N64 component median ms | Baseline | Final |
|---|---:|---:|
| Native execution | 9.19275 | 9.16425 |
| Snapshot copy | .659752 | .652061 |
| Video copy | .0535925 | .0534900 |
| Extraction | .0458663 | .0429925 |
| Semantic decode | .0105863 | .0085575 |
| Scene | .0611638 | .0579838 |
| Render CPU | 1.03751 | 1.05816 |
| GPU | .105633 | .104862 |
| RSP read-only capture | .0013325 | .0013150 |
| RDP read-only capture | .00389125 | .00394875 |
| Texture conversion | .0013775 | .0012225 |

Peak sampled process working set is 514,121,728→513,748,992 B; private commit
1,098,727,424→1,095,651,328 B. Render targets remain 19,660,800 B. Differences
are small, not a native-core optimization claim. Required capture payloads and
observation interfaces are unchanged.

## Synchronization and extended native acceptance

Native tests use original controlled fixtures and the unchanged observation
SDK. Each normal load/reset executes 80 neutral source steps, followed by
frame-indexed ordinary direction/jump/shoulder controls, pause/render-frozen/
single-step/resume and rational source scheduling. Profiles/presets change
periodically; reset/reload, resize and supported fullscreen transitions occur.
Rendering retries on resize reuse the same scene and never execute gameplay.
F12 itself is exercised during GPU benchmark warmup, before correctness captures.

| Actual replacement run | N64 | PS1 |
|---|---:|---:|
| Duration seconds | 180.9088775 | 60.5740941 |
| Presentations | 15,687 | 6,507 |
| Scheduled source steps (excludes initialization/control steps) | 10,204 | 3,508 |
| Replacement / skeletal / sprite presentations | 15,669 / 10,332 / 5,036 | 5,739 / 3,792 / 1,872 |
| Profile switches | 131 | 55 |
| Resets / reloads | 6 / 6 | 2 / 2 |
| Resize requests / completed fullscreen roundtrips | 18 / 3 | 6 / 1 |
| Frozen full-RAM/native-RGBA/frame checks | 523 | 217 |
| RAM bytes per check | 4,194,304 RDRAM | 2,097,152 CPU RAM |
| Snapshot pair capacity | 2 | 2 |
| Maximum source-frame backlog | .999843 | .999736 |
| Peak discarded wall time since reset | 0 ms | 0 ms |

N64's source rate is 598262/10000; PS1's 600000/10000. Source steps counted
above are not simply FPS × duration because initialization, resets, reloads,
pause and synchronous control actions consume wall time separately. Every
actually executed source step still reaches the existing observation/event
path. Event deduplication and scheduler overload tests remain strict.

Reports are `native-n64-2460560951949600.json` and
`native-ps1-2460623416408200.json` under local M19 results. Content identities,
input pattern, configuration, controls, byte scope and frame counts are recorded.
Equality checks compare the same frozen instance before/after presentation;
they are not arbitrary cold-start full-RAM, save-state or whole-hardware
equivalence. The previous native acceptance suite supplies its own separately
scoped replay/capture comparisons. Instrumentation-off full-memory equivalence
is not newly established.

Last 512-sample window values are not whole-session distributions:

| Metric ms, median / P95 / P99 / peak | N64 | PS1 |
|---|---|---|
| Published snapshot age | .1083 / 3.6252 / 3.9939 / 41.2676 | 2.2413 / 3.4348 / 4.5766 / 40.8963 |
| Native core, current executed work | 11.3227 / 12.8180 / 13.1457 / 13.7985 | 4.8247 / 5.0280 / 5.2854 / 5.4779 |
| Snapshot copy | .6467 / .7930 / .8801 / 1.2556 | .2478 / .2803 / .3436 / .3728 |
| Render call, includes waits | 3.1500 / 8.5266 / 8.5666 / 8.7839 | 2.8041 / 8.5307 / 8.5588 / 8.8271 |
| Completed GPU | .061696 / .142720 / .146816 / .323456 | .059008 / .123264 / .132160 / .284960 |

Snapshot age is application publication-to-render observation, not physical
input-to-photon latency. A matched pre-change publication-age measure was not
available; no numeric latency-improvement claim is made. Source rate is rational,
but serial emulator/render cost can still limit real-time progress under load.

Earlier 180.93 s N64 / 60.57 s PS1 runs accidentally remained in original-video
presentation. Their raw reports/logs are preserved and excluded from replacement
acceptance. The corrected harness explicitly selects replacement and requires
nonzero replacement, skeletal and sprite counts. `--native-original` is a
lighter-presentation condition retaining observers/profile updates, not an
instrumentation-off core control or a before/after optimization comparison.

### Resource observations and limits

N64 renderer resources range 2–14 meshes / 5–7 textures, peak mesh payload
29,316 B and texture payload 4,858,880 B. PS1 ranges 21–47 meshes / 8–12
textures, peak mesh payload 69,096 B and texture payload 4,868,608 B. These
application-owned maps remain bounded during repeated controls; explicit
cache-eviction/destruction and worker-join tests validate ownership release.

Process totals are less conclusive. N64 working set rises 519,884,800→649,318,400 B
(sampled peak 707,846,144 B); commit rises 1,102,442,496→1,128,742,912 B
(peak 1,808,453,632 B). PS1 working set rises 347,389,952→368,361,472 B
(peak 368,857,088 B); commit rises 573,571,072→619,933,696 B
(peak 1,260,331,008 B). Reload/fullscreen allocations fluctuate and release,
but attribution between application, native library and driver CPU caches is
not isolated. These finite runs do not prove process-wide leak freedom or
bounded usage over hours. Driver VRAM and native internal allocations are not
claimed as fully accounted. No crash occurred in the accepted runs; device-loss,
multi-hour soak and other vendors remain untested.

Reset/reload and profile transitions are counted. The controlled fixtures do
not supply independently verified commercial level-transition semantics; no
retail level-transition acceptance is inferred from those counters.

## Actual local retail comparison

Twelve existing exact-content recipes run on both preserved M18 and final
headless runners, `--repeat 2`. Each new private qualification copy changes only
its ID and SDK digest to identify the already-active observation SDK; input,
initialization, required stages, reference rules and thresholds remain unchanged.
Old recipes and failure evidence remain intact. One attempt per executable is
not a three-run retail microbenchmark, and no unavailable character/world/
animation semantics become verified.

| Exact selected revision | Both outcomes / executed steps | Native median ms before→after | Total-wall median ms before→after |
|---|---|---:|---:|
| Super Mario Bros., World | pass / 4,324 | 4.5044→4.4786 | 5.0017→4.9878 |
| Super Mario Bros. 3, USA Rev 1 | pass / 4,324 | 5.6027→5.6019 | 6.1374→6.1428 |
| Advance Wars, USA Rev 1 | pass / 4,324 | 15.2700→15.4558 | 16.4663→16.6805 |
| Castlevania Aria of Sorrow, USA | pass / 4,324 | 14.1547→14.1573 | 15.0701→15.1138 |
| Final Fantasy VII, USA Disc 1 | pass / 4,324 | 5.0594→5.0239 | 7.6433→7.5789 |
| Ridge Racer, USA | replay divergence / 4,235 | 4.9836→5.0023 | 9.6053→9.8520 |
| Super Mario 64, USA | blocked / 0 | unavailable | unavailable |
| Super Metroid, Japan/USA | blocked / 0 | unavailable | unavailable |
| Sonic 1, Japan/Europe/Korea | pass / 4,324 | 7.0820→6.9711 | 7.9687→7.8655 |
| Sonic 2, World Rev B | pass / 4,324 | 6.8724→6.8991 | 7.7555→7.7986 |
| Zelda Ocarina of Time, USA Rev 2 | blocked / 0 | unavailable | unavailable |
| Donkey Kong Country, USA Rev 2 | replay divergence / 3,963 | 6.3221→6.2443 | 7.2113→7.1619 |

Seven prefixes pass, two diverge and three block on both executables. Stage
timing is separately reported (native, snapshot, extraction, decode, scene,
tracking, optional captured graphics). This generic suite is not a reconstructed
retail GPU benchmark. Scoped mapped SMB and Ridge title-model Vulkan acceptance
is reported separately with final checks below. The windowed SMB recipe supplies
source display/scene checkpoints but no completed GPU render samples in this run;
only Ridge's mapped recipe supplies retail GPU timing. Launching a Vulkan
application alone does not establish that a particular recipe rendered a scene.

### UPSTREAM_EMULATOR_LIMITATION — suspected, not confirmed defects

Local structured records include the full content hash, backend/SDK identities,
reproduction, expected/observed behavior, uncertainty and presentation impact.

* Ridge Racer, content `5329eafe1d9456b95609cc134678e16173fb85538bab89a35ca58d1f7cdfe537`,
  first generic replay framebuffer divergence at frame 2,073 in **both** builds.
  Expected: exact configured repeated raw comparison. Observed: differing native
  video digest; later semantic comparisons stop. Native-only/instrumentation-off
  reproduction is unavailable. This does not establish a broken game or upstream
  bug, and does not invalidate independently scoped title-model checkpoints.
* Donkey Kong Country, exact revision/hash in the private inventory, first
  divergence at 1,801 in both builds: framebuffer and graphics-reference
  fingerprints differ (sprite/0). M16's intermittent evidence remains. Cause
  unknown; instrumentation-off result unavailable. No inference about gameplay
  compatibility or emulator repair follows.
* Both retail N64 revisions and Super Metroid block at load with “unsupported
  cartridge, region, or operation.” Expected: ordinary load; observed: zero
  executed steps. Upstream-vs-integration cause is not isolated; standalone
  instrumentation-off behavior is unavailable. Retail reconstruction remains
  unavailable for these cases. Controlled native fixtures continue to pass.

None is repaired, bypassed or made to pass through relaxed comparisons. Crash 2's
older unqualified replay evidence is unchanged; it was not newly benchmarked.

## End-to-end coverage

| Required test | Executed coverage and boundary |
|---|---|
| A, synchronization under load | N64/PS1 controlled native light/replacement/preset transitions, rational scheduler overload/reference tests, nonzero actual replacement counts, bounded pair/backlog, frozen RAM/video checks. Real-time headroom and physical display latency remain conditional/unmeasured. |
| B, large scene | Original immutable geometry + 1,024/4,096 static objects, camera updates, dynamic invalidation/eviction, texture/hash counters and unchanged pixels. These are controlled reconstructed fixtures, not invented retail world geometry. |
| C, animation stress | 128/512 independent skeletal actors, selected attachments/shadows, 512/2,048 directional sprites, 128-node CPU reference, independent-palette GPU captures and retained M18 playback/retarget/root/event tests. |
| D, stability | Actual 180.91 s N64 and 60.57 s PS1 replacement runs with ordinary inputs/transitions, reload/reset/profile/asset/resize/fullscreen controls, process/resource sampling, worker shutdown and destruction tests. Finite-duration application resource evidence, not multi-hour/process-wide leak certification. |
| E, regression | Preserved baseline, three matched fixture runs, strict pixels, native suites, same twelve retail attempts, explicit negative timing/variance flags and local JSON/Markdown reports. |

A–H benchmark mapping: A mock 2D, B mock 3D, C existing native 2D compatibility/
GPU fixtures, D N64, E PS1, F geometry/static scaling, G skeletal/sprite scaling,
H advanced graphics. Existing graphics smoke separately covers particles,
reflections/SSR, all presets and unsupported-feature fallbacks. No automatic
quality reduction or deeper asynchronous emulation/GPU queue is introduced.

## Final checks and local delivery

| Final configuration | Result | Actual time | GPU-labelled tests |
|---|---:|---:|---:|
| Full Release | 59/59 pass | 175.46 s | 28 |
| Full Debug, Khronos/synchronization validation | 59/59 pass | 616.89 s | 28 |
| App-free mock-only Release | 17/17 pass | 11.47 s | none |

All original 54 full registrations remain in the final suites. New performance
statistics/scheduler/cache/reference tests contain four cases; the foundation
suite now has 47 cases including asynchronous context/cancellation/phase and
sprite-ambiguity coverage. Three GPU performance registrations cover the original
fixture workload and native N64/PS1 scheduling. The existing native/2D/N64/PS1/
SameBoy/extraction/reconstruction/replacement/character tests remain included.
The complete Debug output contains no reported VUID/validation errors; the Debug
fixture report records validation enabled. This is the configured local driver
and layer, not untested hardware certification.

The source/archive gate verifies 24 integration entries, 24 ares overlays,
3,633 pristine ares files, 637 SameBoy files and four rejected negative cases.
All 77 protected core/dependency/license files match the M19 source checkpoint,
and both qualified native-library SHA-256 identities remain unchanged. All 24
private retail qualification copies preserve exact original recipe data except
the documented ID/current-SDK qualification fields.

The unchanged scoped recipes pass on preserved baseline Release, final Release
and final Debug/validation: SMB executes 1,288 steps in each configuration,
Ridge title-model/material executes 4,800 in each. SMB's six source display/scene
reference checkpoints are accepted without GPU timing samples. Ridge reports
1,200 post-warmup GPU/render samples per configuration:

| Ridge scoped retail median ms | Baseline Release | Final Release | Final Debug/validation |
|---|---:|---:|---:|
| Scene | .4550 | .4525 | .8649 |
| Render wall | .1889 | .1863 | .4428 |
| GPU | .017312 | .017920 | .019072 |
| Total wall | 11.0783 | 10.9927 | 59.2422 |

These are one invocation per executable with repeat two, not significant retail
speedup evidence. Final Debug takes 114.05 s for the Ridge recipe and 6.70 s for
SMB; scoped validation logs contain no reported VUID/validation errors. All
existing comparison flags, checkpoints and scope remain unchanged. Initial
windowed attempts used the runner's `--manifest` option, were rejected by the
application parser and are retained; accepted runs use `--compatibility-test`.

The fresh local release contains 253 entries with zero private/generated entries.
Independent inspection verifies every archive-manifest digest, notices/licenses,
unchanged original character assets and both native-library identities. Archive:
`out/build/verified/packages/Release/ModernRetro3dRenderer-0.14.0-20261121T111524Z-2jhpoesc.zip`,
SHA-256 `e222ee21ed65ba7fb8e4b46b812a0ab0cd46117bd95812b61611e27cbe8da2e9`.
An independently extracted runtime passes profile, native N64 character and
native PS1 character GPU smokes. A first shell-wrapper invocation supplied the
wrong profile arguments and received usage; direct commands pass without
changing the application. The invalid invocation log remains preserved.

The final source checkpoint and exact changed/added file inventory are recorded
locally in `test-results/milestone19/final-source.private.json`; no baseline
source file is removed. Package/acceptance/boundary records remain private and
local. No upload, commit, public release or publication occurs.

Actual command forms (compiler/SDK environment restored; native/GPU execution
uses the existing local driver and libraries):

```powershell
cmake --build out/build/verified --config Release -j 2
ctest --test-dir out/build/verified -C Release --output-on-failure
$env:VK_LAYER_PATH=(Resolve-Path out/tools/validation).Path
$env:VK_INSTANCE_LAYERS='VK_LAYER_KHRONOS_validation'
$env:VK_LAYER_VALIDATE_SYNC='1'
$env:VK_LOADER_LAYERS_DISABLE='~implicit~'
cmake --build out/build/verified --config Debug -j 2
ctest --test-dir out/build/verified -C Debug --output-on-failure
cmake --build out/build/headless --config Release -j 2
ctest --test-dir out/build/headless -C Release --output-on-failure
Remove-Item Env:VK_INSTANCE_LAYERS
Remove-Item Env:VK_LAYER_VALIDATE_SYNC
python tools/benchmark_performance.py --exe out/build/verified/Release/ModernRetro3dRenderer.exe --out test-results/milestone19/final-clean-512 --runs 3 --frames 96 --objects 512
python tools/benchmark_n64.py --exe out/build/verified/Release/ModernRetro3dRenderer.exe --out test-results/milestone19/final-native-n64 --runs 3
./out/build/verified/Release/ModernRetro3dRenderer.exe --performance-native n64 --duration 180
./out/build/verified/Release/ModernRetro3dRenderer.exe --performance-native ps1 --duration 60
python tools/verify_emulator_scope.py --self-test --ares-sdk out/m16-observation-sdk --ares-source out/ares-m10-repro/ares --ares-archive out/archives/Ares.tar.gz --sameboy-source out/tools/sameboy-src --sameboy-archive out/archives/SameBoy.tar.gz --report test-results/milestone19/emulator-scope.private.json
cmake --build out/build/verified --config Release --target mrr_release -j 2
```

Use a new output directory for a new run to preserve evidence. Parameter 128
uses the same benchmark command with `--objects 128`. Comparisons use
`tools/benchmark_performance.py --before BASELINE_RUN.json --after FINAL_RUN.json --out NEW_COMPARISON`.
Retail paths come only from the private local inventory. The existing headless
command is `mrr_compatibility_runner --manifest RECIPE --rom PRIVATE_CONTENT --profiles ROOT --firmware-root PRIVATE_FIRMWARE --output LOCAL_REPORTS --repeat 2`;
the Vulkan application uses `--compatibility-test RECIPE` with the same options.
No public sample embeds those private absolute paths.

Raw logs are `out/m19-final-{Release,Debug,headless}-{build,tests,lasttest}.log`,
with separate native, mapped-retail, scope and package logs. Local structured
evidence lives under `test-results/milestone19`; it is not added to public
fixtures or uploaded. Initial parser/build/environment failures and the earlier
unaccepted presentation-mode trials remain available rather than overwritten.

## Files and ownership

New implementation: `Performance.hpp`, `Performance.cpp`,
`PerformanceWorkspace.hpp/.cpp`, `PerformanceBenchmark.cpp`, `Performance.cpp`
tests, `PerformanceReports.py` and `tools/benchmark_performance.py`.
Documentation adds this report, the audit, plan, baseline and architecture;
README/status/profiling/regression pointers describe verified behavior.

Modified A/B files relative to the M19 checkpoint are grouped here; this list
does not attribute the workspace's older dirty files to M19:

* Build: `CMakeLists.txt` registers existing-system Threads and the new tests/UI;
  `.gitignore` excludes Python bytecode generated by the benchmark tools.
* Public interfaces: `Character.hpp`, `FixedStep.hpp`, `Graphics.hpp`,
  `Graphics3D.hpp`, `ProfilePresentation.hpp`, `ProfileRuntime.hpp`,
  `Profiles.hpp`, `Renderer.hpp`.
* Application: `ConsoleSession.cpp/.hpp`, `Main.cpp`, `ProfileUi.cpp/.hpp`.
* Profiles: `ProfileManager.cpp`, `ProfilePresentation.cpp`, `ProfileRuntime.cpp`.
* Rendering: `VulkanAdvanced.cpp`, `VulkanPipeline.cpp`, `VulkanRenderer.cpp/.hpp`,
  `VulkanSprites.cpp`; `advanced.vert/.frag`, `shadow.vert/.frag`.
* Scene: `Character.cpp`, `GeometryPresentation.cpp`, `SpritePresentation.cpp`.
* Existing tests: `Profiles.cpp`, `Sprites.cpp`.
* Documentation/guardrails: `AGENTS.md`, `README.md`, `DEVELOPMENT_STATUS.md`,
  `PerformanceProfiling.md`, `PerformanceRegression.md`.

All public code remains under existing licenses. No mandatory external runtime
or proprietary dependency is added. Release packaging retains full notices and
the explicit allowlist; private generated profiles, game/firmware/captures and
experimental native binaries remain outside the public package/source checkpoint.

## Remaining limits and recommended Milestone 20 priorities

1. Attribute process/private/driver allocation growth across many reload cycles
   with matched long-duration baselines; add a multi-hour soak on more than one
   GPU before making total-memory stability claims.
2. Measure end-to-end display latency with an independent physical reference.
   Current publication age and wait breakdown do not measure scanout.
3. Extend exact eligible retail reconstruction only where independent semantic
   references exist. Preserve replay/load blocks and upstream authority.
4. Improve cold GPU commit/resource scheduling only after measuring uncached
   costs. Required native observation payload reductions need separate scope and
   instrumentation-on/off evidence; no speculative emulator threads or fixes.
5. Investigate the retained variance flag and test additional hardware/device-loss
   behavior. GPU work is already small in these fixtures; CPU gains alone do not
   justify an advertised GPU/FPS speedup.
