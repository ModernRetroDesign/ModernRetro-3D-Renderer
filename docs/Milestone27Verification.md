# Milestone 27 — executed verification ledger

November 24, 2026. Investigation and implementation evidence delivered;
overall qualification **PARTIAL**. All failed results are kept; later passes
do not erase a failure or establish its cause. The
[82-requirement matrix](../compatibility/scene-capture-m27-acceptance.json)
records 79 verified and 3 partial mandatory requirements, plus 5 verified
critical cases and partial critical F.

## Preserved checkpoint and baseline

The M26.5 source archive SHA-256
`34dc2a91f0eaa2c9b67df2830de2e4a4622312a0bc6c08e07e75e4a4bf61357d`
and all 1,164 source hashes matched before implementation. Fresh pre-change
Release and Debug builds and all 134 tests passed: 564.85 and 1,296.61 seconds.
Old generated reports and CTest scratch were archived before replacement.
Private baseline manifests/logs/XML are under `test-results/milestone27`.

## Current complete runs

| Run | Actual result | Evidence |
|---|---|---|
| Final emulator-free Release | 27/27; zero skips, 105.82 seconds | `headless-tests-02.xml/.log` |
| Final complete Release attempt 1 | **139/140**, 601.04 seconds; disc native read child access violation | `final-release-tests-01.xml/.log` |
| Final complete Debug | **140/140**; zero skips, 1,392.36 seconds | `final-debug-tests-01.xml/.log` |
| Complete Release repeat | **140/140**; zero skips, 579.56 seconds | `final-release-tests-02.xml/.log` |
| Fixed-size isolated disc campaign | Release **4/5**, Debug **3/3** | `disc-isolated-results.private.json`, eight separate logs/XML |
| Final release boundary / notices / scope | Release **3/3**, Debug **3/3** | `release-boundary-final-{release,debug}-01.xml/.log` |

The application-free build sets application, ares, SameBoy and optional movie
decoder roots unavailable and uses the same pinned local Json/Doctest archives.
It qualifies capture/project behavior without linking an emulator or viewer.
The complete native/GPU suites use the frozen final C++ sources. The only later
executable-source change is the Python release privacy guard described below;
its complete boundary/notices/scope tests run afterward in both configurations.
The full native suites are not represented as having executed that new negative
packaging case. No source change is inferred to have fixed the disc crashes.

## Controlled capture and private retail evidence

Sequential campaigns `scene-focused-04`, `-05` and `-07` pass 6/6. They cover
immutable dependency round trips, malformed/unsupported/incomplete input,
original native NES/N64/PS1/SameBoy startup/capture/process exit, isolated viewer
reopen, exact original/restored GPU pixels and independent PNG decoding.
The owned renderer campaign covers real 2D/2.5D/skinned-3D meshes, directional
sprites, material maps, lights/sky/static UI, camera framing/projection/bookmarks,
real PNG/static-glTF import, confined-buffer rejection, replacement undo/redo,
original capture immutability, two inventories with an added source instance,
scope-correct reviews, saved authoring revision restore, fresh edited-project
reopen, actual 1600x1200 output and balanced texture/mesh retirement.

Native capture actions compare exposed CPU RAM/WRAM, complete published video
and PCM, source/video frame and boundary before/after each action. Inputs are
20 Right + 80 neutral native ticks for owned fixtures, with no extra tick for
capture, screenshots, UI rendering, serialization or reopen. The original source
UI/geometry stages and frame identifiers remain separate. Print Screen is routed
through an actual synthetic SDL event and the same queued action as the button;
rendered controls and saved-image preview were inspected. Physical OS hotkey
interception is not certified by that test.

Existing private Mario 64 and Ridge Racer cases use ordinary startup/BIOS where
required, 600 neutral native ticks and exact known content identity. No saves or
states are loaded to accelerate a scene. `retail-mario-01` and quiet
`retail-ridge-02` pass capture/process-exit/isolated reopen and exact GPU pixels.
Both prefixes contain a static native framebuffer with **zero extracted scene
geometry**. These partial captures do not qualify whole scenes, gameplay,
native-state continuation or disc changing. Images/media/paths stay private.

## Failure history and classification

Initial capture-code builds exposed JSON string-comparison/namespace problems;
the original fixture UI profile and later UI provenance were incomplete. A GPU
test caught pointer identity incorrectly rejecting independently loaded identical
resources; validated content identity fixes that while pixel comparisons remain
strict. Separate sprite/background indices and legacy-row interpretation were
corrected. A negative actual glTF import test caught a rejected action being
reported as successful by the scripted viewer; nonzero qualification rejection
is now preserved. No unsafe buffer was activated. Those failed results remain.

One retail/focused campaign had overlapping job lifetimes; both results are
retained, followed by quiet sequential qualification. An initial compiler-tool
lookup and denied default Windows event-log read are retained separately from
product failures. The explicit read-only event query then succeeded.

**Complete Release attempt 1 disc failure:** the observation-off `read` child
exited `3221225477` (`0xC0000005`). Windows reports `mrr_ares_native.dll` at RVA
`0x125a2`. Its log includes the unchanged native memory-control diagnostics and
`[unimplemented] ShadedLine`; those messages do **not** establish causation.
The nearest exported symbol from a stripped image is not a source-level stack.
At this stage the root cause is **unconfirmed**: a native-module fault is measured,
but upstream hardware, integration lifetime, original-fixture behavior and other
causes are not distinguished. No emulator fix, forced initialization, timing
change, pixel relaxation or RAM mask is introduced. This is not relabeled a
confirmed upstream defect merely because the DLL contains the faulting address.

**Isolated reproduction:** Release disc repeats 1–4 pass; repeat 5 again fails
in `off/read` with `0xC0000005`. That run logs `[unimplemented] GP0(03)` rather
than the first run's ShadedLine message. Neither log message is a demonstrated
cause. Full-suite contention is not necessary to trigger the fault. The existing
child links ares/projects/JSON only and does not use the scene-capture library,
viewer or Vulkan. This excludes the new capture workflow as an executed code
path in that reproduction, not every possible shared integration influence.
The fixed-size campaign completes **4/5 Release** and **3/3 Debug** passes. It
does not stop at the first pass or erase either failure. The second Windows
event identifies native RVA `0x40d40`, distinct from the complete-run `0x125a2`;
the different offsets do not supply a source-level stack or a confirmed cause.
A subsequent complete Release run is recorded separately. Mandatory requirements
65, 67 and 74 and critical F's persistent-progress reliability remain PARTIAL;
ordinary native capture/reopen and disabled-state checks keep their narrower
successful evidence.

The old M26.5 presentation limitations remain separately documented. No M27
capture pass upgrades them or establishes gameplay correctness from RAM equality.

## Final release and missing-resource checks

Review found a real A/integration privacy-boundary defect: an allowlisted capture
renamed to `.bin` or `.png` was rejected by archive verification only after a
local stage/archive had been created. The new synthetic pre-publication test
fails in both suffix cases (`release-prepublication-red-01.log`). The packager
now checks capture magic for **every** input suffix before creating any output;
full JSON privacy checks and final archive verification remain in place. No
commercial data was used in the reproduction. All release-boundary tests,
unchanged notice checks and scope checks pass afterward in Release and Debug.
No C++ source, dependency, license or native comparison changed for this fix.

`release-package-01.log` records a fresh, verified local allowlisted runtime
archive including the separate viewer and reviewed guide. It is not published.
The archive's complete file hashes and unchanged native DLL are independently
audited in `release-archive.private.json`; private captures and evidence are not
package inputs. Existing FFmpeg corresponding source/notices remain required.

A separate emulator-free diagnostic opens a **disposable copy** of the owned
renderer fixture project. It temporarily renames only that copy's active
replacement blob, confirms usage reports `missing-or-modified`, retains the
loaded draft, protects unknown/external dependencies, exposes no deletion, then
restores and hash-verifies the copied original. The source fixture and user
projects are untouched (`missing-replacement-result.private.json`). Its first
link attempt omitted the optional decoder libraries; that diagnostic setup
failure is retained. Linking the already tested headless libraries succeeds and
the check passes. It neither executes nor links an emulator or viewer.

## Scope, privacy and resource evidence

The executed full scope gate verifies 82 reviewed integration/diagnostic files,
24 unchanged SDK overlays, 3,633 unchanged ares files, 637 unchanged SameBoy files
and verbatim pinned cartridge metadata. The separate viewer's PE dependency
table lists Windows/C++ runtime dependencies, with no native core import.

Captured file/resource/manifest bounds, topology/joints/finite values, source
associations, hashes/offsets, versions, cancellation and no-overwrite publication
are tested before GPU activation. Existing project revision/lease/recovery and
rights/package tests remain required in complete suites. New project tests keep
private capture/screenshot/replacement/usage references out of projection and
retain unknown/shared/older dependencies without exposing orphan deletion.

Configuration-specific owned-fixture measurements from the complete final
runs are preserved in `resource-measurements.private.json`:

| Operation | Release, validation off | Debug, validation on |
|---|---:|---:|
| Immutable snapshot | 0.6292 ms | 7.1676 ms |
| Hash and durable write | 2.3036 ms | 8.9097 ms |
| Read and integrity validation | 5.2640 ms | 19.1617 ms |
| GPU resource upload | 1.5388 ms | 4.1224 ms |
| Image comparison | 6.1119 ms | 546.5314 ms |
| Coverage and usage inspection | 16.1702 ms | 135.0344 ms |
| Whole-process private commit | 399,380,480 bytes | 406,081,536 bytes |

The process figures include graphics/runtime allocations, not only capture data.
Mesh and texture counts return to their pre-test baselines in both campaigns.
Existing native-UI Vulkan counters record a maximum 9,035,264 application texture
bytes and 10 textures in their ten samples; that is a separate native-UI scope,
**not an offline peak VRAM measurement**. Complete offline allocator/driver peak
GPU memory remains unverified. Typed budgets, bounded caches and transactional
failures are tested without converting counts or process memory into VRAM claims.
These values are fixture measurements, not a universal performance guarantee or
subtraction from the historical application baseline. The exact source delta is
in [the source inventory](Milestone27SourceInventory.md). Raw failure logs and
image artifacts are not public payloads.
