# Regression workflow implementation and verification

> November 26, 2026 policy update: small UI/text edits now have reviewed targeted selections. This supersedes the original automatic-full registration rule described in the historical November 25 report below. This workflow update does not requalify application Debug or erase any earlier failed gate.

## November 26 targeted UI/text selection

`AGENTS.md`, `RegressionTestingWorkflow.md`, the selector, its policy and its standalone contracts now distinguish cosmetic text/layout work from feature and significant integration completion. `--change-scope ui-text` requires eligible changed paths and a specific actual-diff review reason; it selects catalog/experience and local-only-policy checks. `ui-layout` adds navigation and the owned actual Vulkan interface test. These are reviewed classifications, not automatic C++ semantic analysis. They cannot waive lifecycle, routing, persistence, synchronization, validation or integration changes. Unknown/protected paths are rejected in cosmetic scopes; normal unknown/cross-cutting runtime changes retain full coverage.

New or changed configured tests join targeted selections with dependencies/fixtures, rather than automatically selecting every test. Definition review is required before execution, and drift still disables parallel permission. Exact preserved failed-result diagnostics remain exact and report unrelated registrations as unqualified. Explicit full plans still contain every live configured test. Milestones/significant integration still require one applicable Release and Debug gate. No CTest registrations, assertions, timeouts, workloads, executor/resource-lock logic, native initialization or compiler flags changed.

Verification (private evidence: `test-results/regression-ui-scope-20261126-01/`):

| Check | Actual result |
|---|---|
| Standalone orchestrator contracts | **39/39 passed**, 1.374 seconds; includes real owned CTest child execution, registration addition without unrelated execution, failure archival, failed-only rerun, fixture/dependency inclusion, process lock and full-repeat guard |
| Current Release catalog, plan only | Text **2/169**, layout **4/169**, explicit full **169/169 selected** |
| Current Debug catalog, plan only | Text **2/169**, layout **4/169**, explicit full **169/169 selected** |
| Production application tests/builds during this update | **Not run**; selection-only maintenance, no C++ rebuild required |

The initial 37-contract run passed. After adding two end-to-end/refusal checks, one owned miniature-CTest expectation failed because its fixture omitted the unchanged-definition baseline: all definitions were therefore correctly treated as unreviewed. The fixture now supplies that real configured baseline; the same assertions pass. `contracts-01.log`, the failed `contracts-02.log` and corrected `contracts-03.log` are all preserved. All six real-catalog plans are preserved; they are selections, not application test passes.

Existing application qualification remains separate: the latest ordinary-desktop Release gate passed **169/169**; Debug passed **166/169**. Recording maximum-size and project-performance failures remain, as does the native-disc failure outside the authorized investigation scope. That Debug gate remains incomplete. The prior MSVC environment comparison has no verified in-agent C1902 fix; this update does not change flags or security configuration and asks for no new manual build. Preserve M27.5's investigation restriction and all N64/retail-PS1 production save-state restrictions.

## Historical November 25 implementation report

November 25, 2026. The new workflow is implemented, with targeted selection,
resource/evidence contracts and actual quick/subsystem runs verified. **Current
complete regression is not passing.** The unchanged 154-test Release gate has
144 passes/10 failures/zero skips; Debug has 146 passes/8 failures/zero skips.
No test/assertion/timeout is disabled or relaxed to make these results green.

## Changes and verification

- New tools/regression.py and tools/regression-policy.json: four levels, immutable
  failed-result reruns, live discovery, reviewed definition checks, conservative
  unknown/change escalation, dependency/fixture closure, source-bound CPU
  parallel permission, repository-wide process lock, evidence preservation,
  explicit repetition/reason rules and accurate incomplete/targeted/full scope.
- New tests/RegressionWorkflow.py: 25 passing contracts in 1.04s, including real
  owned CTest child failure/correction/rerun, preservation of the old failure,
  cross-process lock exclusion/release and refusal of an identical successful
  full rerun. Earlier two malformed new contract assumptions were corrected;
  their failed first log remains preserved. Existing regression assertions and
  registration are unchanged.
- All 20 subsystem plans demonstrated against real discovered Release and Debug
  catalogs. New tests or configured command/property drift select complete
  conservative coverage; unknown paths and cross-cutting boundaries do too.
- Actual cache quick mode: 3/3 in each configuration; actual packaging subsystem:
  11/11 Release. Explicit bounded extended mode repeats display_settings twice
  successfully. This is repeat-orchestration evidence, not a stress/hardware
  certificate. Unknown-change and full-Debug plans select all 154 tests.
- Original compiled runtime/test sources, CMake definitions and emulator pins
  remain unchanged; no binary rebuild or compiler/security alteration is needed
  for this Python/JSON workflow. Existing qualified Debug executables are used.

Files added: tools/regression.py, tools/regression-policy.json,
tests/RegressionWorkflow.py, docs/RegressionTestingWorkflow.md,
docs/RegressionTestTiming.md and this report. Existing AGENTS.md, README.md and
DEVELOPMENT_STATUS.md gain workflow instructions/current evidence; their earlier
user work remains. Private inventory, contracts and acceptance records are
additional local evidence, excluded from release packages.

## Same-input serial versus two-worker measurement

| Configuration | Serial test body s | Parallel test body s | Serial wrapper total s | Parallel wrapper total s | Total saving |
| --- | --- | --- | --- | --- | --- |
| Release | 1.642 | 0.939 | 7.382 | 7.092 | 3.93% |
| Debug | 4.615 | 2.461 | 10.707 | 8.770 | 18.09% |

Both runs select the exact same six CPU tests; all pass. Recorded source and
executed-artifact identities match within each pair. One observed pair per
configuration, uncontrolled host load/caches/frequency: no universal speedup or
causal full-suite improvement is claimed. Evidence archiving, discovery and
identity checks are included in the total wrapper interval; test-body gain is
larger than end-to-end gain. No GPU/native/benchmark overlaps those CPU tests.

Measured cache quick feedback is 8.89s total Release and 10.09s Debug for 3/154 cases;
packaging is 9.71s for 11/154. These narrower checks are faster feedback, not
coverage-equivalent substitutes for 12m34/25m08 historical complete suites. The
main workflow improvement is avoiding unnecessary complete reruns between small
edits while keeping full milestone gates.

## Actual complete runs and failures

Preceding same-runtime-source full CTest: Release 154/154 in 753.56s; Debug 154/154
in 1508.18s. They remain historical qualifications. The new Release test-body
stages total 951.418s; total wrapper 958.205s. It is slower on this host and fails;
no full-suite wall-clock acceleration or current stability is claimed. Inputs
remain stable. One exclusive phase contains 148 cases; the reviewed CPU phase
contains 6. All GPU/native/benchmark and unreviewed filesystem tests are serial.

| Current gate | Passed | Failed | Skipped | Test-body stages s | Total wrapper s |
| --- | --- | --- | --- | --- | --- |
| Release | 144 | 10 | 0 | 951.418 | 958.205 |
| Debug | 146 | 8 | 0 | 2373.775 | 2378.602 |

Both configurations execute all 154 registered cases exactly once. Actual CTest
start/completion logs show maximum two concurrent cases in each six-CPU phase,
maximum one in each 148-case exclusive phase, and no scheduling violations.
The original Debug project benchmark times out at 180.04s against its unchanged
180-second limit; Release passes in 134.32s. Earlier Debug timeouts and passes
remain history, not proof of a resolved intermittent performance condition.

| Test | Recorded failure / classification |
| --- | --- |
| renderer_m28_recording | Release: Original A/V markers exceed one video frame plus one source PCM block (unchanged 50ms). Unconfirmed presentation/fixture timing cause; reproduces in isolated failed-only run. Debug passes, including all eleven M28 cases. |
| remaster_project_performance | Debug only: Timeout, 180.04s. Unconfirmed performance/resource cause; the wrapper runs it exclusively. Release passes 134.32s. No limit/workload change or repeat merely to seek green. |
| controller_sdl_routing | Three assertions: 3==2 twice, 2==1 once. One extra SDL-visible gamepad violates the fixture count precondition. User confirms a physical controller is connected; this violates the virtual-only total-count fixture precondition. |
| progress_performance | Progress measurement check failed; reproduces. Generic host/API fixture check, not a demonstrated timeout. Source includes exact virtual-device count checks; relation to extra gamepad is unconfirmed. Original limits unchanged. |
| ps1_native | Release frame 1 on/off video hashes differ, while reported RAM/audio hashes, extent, byte count and boundary match. Isolated Release rerun and full Debug pass; cause/gameplay impact unconfirmed. No upstream limitation or fix inferred; no M27.5 work. |
| vulkan_sameboy, vulkan_genesis | Both configurations: Virtual gamepad did not control the original game. Release failures reproduce in isolation; possible host-device/fixture interaction unconfirmed. |
| vulkan_snes | Release: Virtual gamepad did not control the original game; reproduces in isolation. Debug passes. Cause unconfirmed. |
| vulkan_ares, vulkan_master_system | Both configurations: SDL keyboard events did not move and jump the original game. Release reproduces in isolation; possible host-device/fixture interaction unconfirmed. |
| vulkan_gba | Release: SDL keyboard events did not move and jump the original game; reproduces in isolation. Debug: Virtual gamepad did not control the original game. Cause unconfirmed. |

The failed-only command selected exactly those 10 cases: 1 passed, 9 failed,
zero skipped. This validates real failed-mode selection/reporting; it does not
repair the failures or erase the original 144/154 result. All original XML/logs, failed movies and the original source/binary
identities remain private and preserved. No extra complete Release run is
launched merely to seek green results. The Debug gate records the other
configuration; it is not a repeat of a successful full suite. No extra Debug
rerun is needed to demonstrate this workflow. Neither failed gate qualifies
current project stability.

Final scope verification passes 87 reviewed integration files, 24 unchanged ares
overlays, 3,633 unchanged upstream ares files, 637 unchanged SameBoy files and four
negative rejection cases. Available GPU tests execute in the full gates; Debug
reports validation enabled. The captured JUnit contains no reported VUID,
SYNC-HAZARD or Validation Error. That observation does not convert failed input
or recording workflows into passes or establish exhaustive Vulkan correctness.

Final preservation checks match all 500 original runtime/CMake/test/tool hashes,
all five qualified Debug executable hashes, both active CMake cache hashes and
the three original README attribution paragraphs. Among the 1,252-file earlier
source/config/report checkpoint, only the three intentional existing documents
above differ. All 345 archived evidence copies from these gates/rerun verify
against their preservation manifests. This is scoped evidence, not an exhaustive
hash assertion over all private user data. The 14 workflow acceptance criteria
and their limits are recorded in the private workflow-acceptance matrix; complete
project qualification is explicitly FAILED there.

## Scope, limitations and next actions

No native state reuse, synthetic RNG/init, new emulator integration, core patch,
game patch or dependency/version change. N64/retail-disc PS1 production states
remain disabled; PS1 disc restrictions and interrupted M27.5 stay unchanged.
Private saves/cards/projects and all historical evidence remain protected. The
storage Phase2A batch stays excluded: no quarantine or cleanup operation occurs.
Licenses, free/open-source status and README attribution remain intact.

The coordinator excludes other wrapper invocations, not external/manual tests,
user programs or physical/virtual devices. The user confirms a physical controller is connected. The exact-count fixture
host precondition is not met; other input-smoke causation is not independently
proved. Host conditions need explicit qualification before calling the current
full regression stable. The original
A/V failure remains strict and unresolved. The PS1 single-frame difference is
recorded only; it is not a crash investigation or a gameplay/restoration claim.

Priorities for separate failure work: (1) qualify controller-fixture ownership
and routing with a physical device present, preserving all multi-device
assertions; localize the generic progress check before assigning its cause;
(2) investigate the retained Release A/V media against the same strict timing
limit; (3) measure the unchanged Debug project workload and host contention at
the existing deadline. The intermittent native comparison remains recorded and
restricted to its existing evidence; it does not authorize emulator or crash
investigation work. Correct an established defect, then use affected/subsystem
checks before a justified new full milestone gate.

The deliberately small CPU parallel permission is guarded by reviewed sources
and configured definitions. Other platforms/configurations, new safe resource
classes, actual long stress/hardware certification and unavailable localization/
accessibility acceptance remain unverified. No broad safe-parallel claim.

See [developer workflow](RegressionTestingWorkflow.md),
[all 154 timings/resources](RegressionTestTiming.md), and the maintainable
[impact policy](../tools/regression-policy.json). Private inventory, all plans,
measured pairs, failures and immutable result paths are under
`test-results/regression-workflow-20261125-01/` and
`test-results/regression-workflow/`.
