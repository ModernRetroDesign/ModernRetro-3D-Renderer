# Milestone 25 measured verification

November 22, 2026. **Completed within the scopes below.** See the
[implementation report](Milestone25ImplementationReport.md),
[project guide](RemasterProjects.md), [capability boundaries](RemasterProjectCapabilities.md)
and [67-criterion acceptance matrix](../compatibility/remaster-project-m25-acceptance.json).

## Final executed checks

| Check | Result | Private evidence |
|---|---|---|
| Unchanged Release baseline | 106/106, 419.35 s | `baseline-release.xml` |
| Complete final Release regression | 110/110, 503.68 s | `final-release-03.xml` |
| Complete Debug regression | 110/110, 1,501.63 s | `final-debug-01.xml` |
| Final production-handler/media/input Debug checks | 6/6, 224.66 s | `production-affected-debug-01.xml` |
| Final real UI timer/startup recovery/production lifecycle | Release 1/1, 48.63 s; Debug 1/1, 110.89 s | `automatic-recovery-release-01.xml`, `automatic-recovery-debug-01.xml` |
| Application-free, decoder disabled/enabled | 31/31 and 32/32 | `headless-off-tests-01.xml`, `headless-on-tests-01.xml` |
| Final affected application-free project/performance cases | 2/2 each, 154.47 / 158.43 s | `headless-off-affected-02.xml`, `headless-on-affected-02.xml` |
| Actual 16 MiB original texture package | Release and Debug pass | `large-asset-tests-release.log`, `large-asset-tests-debug.log`; final project unit targets |
| Complete private archive, extracted CLI and application | Pass, 383 manifest files | `release-archive-03.private.json`, `release-app-smoke-03.log` |
| Final pinned source/SDK/loader review | Pass | `final-core-scope.private.json` |

Evidence above is under `test-results/milestone25`. Full suites include **47 GPU
and 21 native-state checks each**. These are full-suite checkpoints. Final
UI/test refinements were followed by the listed affected runs, rather than
claiming complete suite reruns after every final refinement. Vulkan validation is confirmed
**enabled** in the final Debug production workflow. Application render calls
fail on reported Vulkan validation errors; no such error was reported in these
passing runs. Release uses its existing validation-disabled configuration.

## Owned end-to-end acceptance

The complete package has **nine components / 53 declared files**: visual and
embedded HUD/dialogue/font/portrait resources, original rig/mesh/material/atlas
assets, audio, cinematic/movie/subtitle, environment, art, decoder/wizard,
reconstruction and reusable rules. An independent UI project additionally
contains a project-only reconstruction descriptor; reopening resolves it from
the project's private assets rather than the original application profile root.

The final run executes **16 workflow operations and 26 UI-controller operations**
through the **actual console-session editor and activation handlers**, with
**42 frozen native comparisons**. Higher/lower package order changes actual
sprite pixels and mixed authored audio preview PCM; reversing order restores
the lower/winning set as expected. The live console audio consumer uses the
winning installed asset and produces nonzero explicit preview samples (410
stereo float samples observed in final Release, 508 in Debug). These counts are
wall-clock-dependent preview blocks, not native replay equality claims.

The automatic-recovery test does not invoke Save or Autosave to create the
checkpoint: it configures the real UI idle timer, edits the real visual editor,
drives update/render, and checks the persisted editor data and unchanged saved
HEAD. It verifies that workspace destruction did not substitute another
checkpoint, then tests automatic startup interruption/candidate detection and
recovery of the edited values. This workspace restart test is separate from
**24 actual writer-subprocess terminations**: seven project, eleven earlier
registry/activation and six two-phase transaction boundaries. Both forms of
evidence are retained; neither is mislabeled as the other.

Frozen authority scope: original NES UI content
`d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b`,
ares v148 `0aafd85789215e84e1e43415c07d4c88461b7899`, **80 ordinary neutral-input
frames**, then no native execution inside the authoring/package operations.
Comparisons cover full observed physical `cpu-ram`, native RGBA/publication
frame/dimensions, published PCM/rate/channels and source frame. There are
**zero native state operations**. Hidden hardware state, running continuation,
restoration equivalence and general retail correctness are not inferred.

Audio/cinema semantic bindings remain explicitly unverified for this UI game.
Manual authored playback and resource installation do not qualify automatic
native music, dialogue or FMV detection. Original defaults/fallback remain.
A controlled controller-target change tests stale-context refusal without
loading an additional game or altering emulator initialization.

## Failure and regression findings

All superseded failure logs remain private evidence:

- A shortcut collision was corrected: the profiler retains F12; Project and
  Packages uses Ctrl+Shift+P.
- An early test injected a double and expected the real float editor to retain
  that exact double. It now compares the actual accepted editor serialization.
- Complete live-plus-staged consumers exhausted the original 32 texture slots.
  The renderer now has a bounded 128-slot capacity and releases superseded
  visual resources after publication. This is renderer resource management.
- The first full Release run passed 108/110: globally enabling keyboard navigation
  captured game controls. Both existing demo tests reproduced the failure alone;
  scoping navigation to the authoring window fixed their unchanged assertions.
- The first production-preview assertion used playback counters that deliberately
  exclude paused previews. A narrow read-only view of paused authored preview
  output now checks actual nonzero samples; native/mixed playback is excluded
  from that view. No native or audio-engine comparison was relaxed.

Injected failures/cancellation before commit preserve the old registry and live
presentation. Missing/tampered resources, unsafe semantics, wrong identities,
external/stale HEAD, invalid paths/aliases/links, rights/notices and unsupported
formats are rejected. Tests cover shared ownership, retained rollback data and
preservation of unknown/preexisting files. After HEAD commit, acknowledgement/
cleanup completes against authoritative settings; changed game/decoder context
defers the unsafe handoff rather than applying stale content.

## Final isolated performance

Release workload: **200 components / 208 files**, eight shared original 2 MiB
JSON data resources. Registry measurements use the **same stage/commit/
acknowledge/cleanup API as the UI**, with no concurrent builds or GPU tests.
This is metadata/reference filesystem work, not native, GPU, video or audio
streaming throughput. Earlier developmental one-step-API samples are not
presented as final production-transaction measurements.

| Operation | Time |
|---|---:|
| Import shared resources and 200 documents | 14,146.95 ms |
| Save | 196.55 ms |
| Dirty autosave | 258.28 ms |
| Unchanged autosave | 2.83 ms |
| Twelve retained checkpoints | 3,554.31 ms |
| Open/recovery validation | 262.49 ms |
| Recover working data | 103.99 ms |
| Independent Save As | 16,048.42 ms |
| Complete export + dependency validation | 4,945.84 ms |
| Package integrity validation | 617.09 ms |
| Clean project import | 16,074.60 ms |
| Install disabled | 16,313.60 ms |
| Enable/stage/commit | 5,792.90 ms |
| Prepare active view | 1,620.55 ms |
| Registry validation | 141.61 ms |
| Registry reopen | 17.92 ms |
| 1,000 cached conflict queries | 0.34 ms |
| Uninstall owned exclusive data | 878.60 ms |

Unchanged autosave performs **zero asset-hash calls**. Thirteen autosaves grow
project storage from **16,938,631 to 17,894,378 bytes**
(**955,747 bytes**), retaining eight generations rather
than copying the shared large assets each time. Peak process working set is
**18,923,520 bytes** and peak process commit
**31,789,056 bytes**. Final fixture storage is
**68,954,505 bytes**. These memory figures are for this CPU
workload, not the native renderer or GPU residency.

## Private release and preservation

Final local archive: `out/m25-release/ModernRetro3dRenderer-0.14.0-20261123T035915Z-10ebbb3y.zip`,
**24,795,801 bytes**, SHA-256
`234555170f326c23a0c12bfa6491adc605903e69ab8356d483987afc38fdc9c7`. All **383** extracted manifest hashes match. The actual
extracted art CLI processes an original stone asset, reports expected usage,
rejects invalid source traversal and leaves source art unchanged. The extracted
application passes `--art-gpu-smoke`; all packaged public inputs still match.
The new guide and art CLI are included; private generated profiles, saves,
states, commercial media, compilers and test programs are excluded. Required
notices and optional shared FFmpeg corresponding-source materials are verified.
This is a **private local validation archive, not a published beta or separate
clean-machine certification**. Earlier archives are retained and superseded.

The final protected-source comparison checks **59 files**, including adapters,
state policy/UI, dependency configuration, license texts and legacy interchange:
all unchanged from the M25 baseline. The full review verifies **3,633 ares and
637 SameBoy upstream files**, 24 approved ares overlays, three unchanged N64
media-analysis functions, 21 unchanged SNES media-analysis functions and the
unchanged SNES board database. It is a review gate, not behavior-equivalence
proof. The executed regressions above supply separate behavior evidence.

The native SDK DLL remains SHA-256
`43c7f3b8a4d91c4be036c9b3be4175c75ad2912d68874e8dc7c6cc37c1a6f81a`.
All 18 prior M24 evidence files, six previous battery-save files and four
standalone state payloads are preserved. The 1,040-file preimplementation
source checkpoint and intermediate checkpoints remain available. Final source
and evidence identities are recorded privately alongside the final audit.

N64 and retail/disc PS1 production save/load remain disabled. The exact existing
owned-EXE exception is unchanged. No emulator code, hardware behavior, core
revision, license text or commercial game was modified. Project recovery is
private authoring recovery only. The permanent three-paragraph AI-development
attribution is present in README.
