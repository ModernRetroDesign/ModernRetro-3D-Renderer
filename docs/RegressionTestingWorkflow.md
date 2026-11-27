# Regression testing workflow

Use `tools/regression.py` with an existing configured build. It selects and runs
the **real registered CTest commands**; it does not build, configure, remove tests,
change assertions/timeouts, alter native initialization, or hide required failures.
Build affected targets first in the documented developer environment. Existing
binary/script hashes identify what actually ran; the wrapper does not claim that
an unbuilt source change has been tested.

## Four levels

| Level | When | Coverage |
|---|---|---|
| QUICK | Small change, including UI text or layout | Direct units and explicitly mapped necessary integration obligations. Reviewed text changes use catalog/policy checks; small layout changes add navigation and actual UI rendering. Historical timings inform estimates, never selection cutoffs. Project changes still include the original performance case where relevant. |
| SUBSYSTEM | Feature completed | Selected subsystem plus transitive integration groups. Targeted success is not milestone/project qualification. |
| FULL | Milestone/significant integration gate | Every applicable registered test in the chosen configuration. Execute one Release and one Debug gate, preserving all failures. A successful identical full rerun requires a specific additional reason. |
| EXTENDED | Explicit release/hardware/stress/intermittent investigation | Explicit cases/subsystems, reason and bounded repeat count. Never automatic after a small edit; bounded repetition is not physical hardware or long-duration certification. |

Failures: preserve original result, diagnose, correct and rerun affected cases.
Add subsystem coverage when the correction changes related behavior; complete a
full gate when the milestone/significant-integration scope requires it. A failure
or a focused regression-test addition alone does not require a new full run. Passing reruns
never erase failures. The wrapper neither resumes M27.5 nor enables N64/retail
PS1 production save states.

## Commands

Run from the repository in the established developer/test environment. Python's
standard library is sufficient. CTest is resolved from PATH or the configured
CMake cache. Optional private environment JSON may be supplied with `--env-file`;
it replaces the child's environment, is fingerprinted, and is never printed or
copied into the run report. Keep existing Vulkan validation and firmware settings.
For this workspace, the qualified private environment is recorded locally in
`test-results/regression-workflow-20261125-01/execution-env.private.json`; it is not
a public runtime input or a file to upload.

```powershell
$mrrTestArgs = @('--build-dir', 'out/build/m29-release-20261126-01', '--config', 'Release')

# A plan prints selected AND excluded tests before any execution.
python tools/regression.py @mrrTestArgs --level quick --changed src/presentation/PipelineCache.cpp

# Direct affected contracts, including real GPU cache acceptance.
python tools/regression.py @mrrTestArgs --level quick --changed src/presentation/PipelineCache.cpp --run

# After reviewing the actual diff: labels/help/translations only. Plan first;
# append --run after checking the selection and building affected targets.
python tools/regression.py @mrrTestArgs --level quick --change-scope ui-text --changed src/application/Main.cpp --changed assets/ui/locales/en.json --reason 'Reviewed diff: visible labels only; no behavior, identifiers or formats changed'

# Small layout edit: includes owned navigation and actual Vulkan UI checks.
python tools/regression.py @mrrTestArgs --level quick --change-scope ui-layout --changed src/application/ApplicationUi.cpp --reason 'Reviewed diff: spacing only; input routing, lifecycle and persistence unchanged'

# Feature regression; repeat --subsystem or --changed to take a union.
python tools/regression.py @mrrTestArgs --level subsystem --subsystem recording --run
python tools/regression.py @mrrTestArgs --level subsystem --subsystem packaging --run

# Current full gates: one per configuration, with a recorded actual reason.
python tests/RegressionWorkflow.py -v
python tools/regression.py @mrrTestArgs --level full --jobs 2 --reason 'Milestone completion after affected subsystem checks' --run
python tools/regression.py --build-dir out/build/m29-debug-interactive-20261126-01 --config Debug --level full --jobs 2 --reason 'Debug milestone completion after affected subsystem checks' --run

# Explicitly requested bounded repeat example; not a default development step.
python tools/regression.py @mrrTestArgs --level extended --tests renderer_m28_recording_hdr --repeat 3 --reason 'Investigate a specifically reproduced recording intermittency' --run
```

For failed reruns, use the exact `result.json` printed by the original wrapper:

```powershell
# Set this to that existing result; build/configuration must match it.
$mrrFailedResult = Read-Host 'Path of preserved wrapper result.json'
python tools/regression.py @mrrTestArgs --level failed --from-result $mrrFailedResult --run
```

Anonymous JUnit alone lacks reliable build/configuration identity and is refused
by the failed-rerun command. Original JUnit remains evidence. If no failures need
rerunning, the result says `NO_CASES_TO_RERUN`, not that tests passed. Partial
stages and interruptions are retained; an interrupted/refused workflow is not a
passing result. Review partial stage reports before choosing a correction/rerun.

`--timings` accepts an existing JUnit file for this configuration and reports a
historical serial sum. Without it, duration is unknown; no timing estimate is
invented. See [the measured inventory](RegressionTestTiming.md). `--repeat-reason`
is required to repeat a matching successful full gate; it must explain an actual
need such as a repeatability investigation. This is recorded, not a way to
silently reset failures. No successful full suite is repeated by the wrapper
automatically.

## Change impact and registration coverage

`tools/regression-policy.json` maps source areas to quick obligations and
subsystem integration groups. Live `ctest --show-only=json-v1` is authoritative;
the reviewed-name list is a review baseline, **not an allowlist that drops other
tests**. New live tests and changed reviewed commands/properties are added
directly to the affected selection, with declared dependencies and fixtures.
They do not alone expand a small edit into the full suite. Their execution needs
a specific `--reason` recording review of the changed definitions. Do not accept
weakened assertions, timeouts or privacy/compatibility gates as a registration
update. Definition drift still disables reviewed CPU parallel permission.

Unknown runtime paths and cross-cutting changes select the complete configured
suite. Full execution requires a specific full-run reason. Review the plan before
`--run`; a surprising escalation requires an impact review, not an automatic
long run or a smaller passing set that conceals the real impact.

For a reviewed cosmetic diff, `--change-scope ui-text` selects `ui_experience`
and `local_only_policy`. `ui-layout` additionally selects `ui_navigation` and
`renderer_m29_interface`. These scopes require eligible changed paths and a
specific `--reason`, reject protected/unknown paths, and cannot reduce explicit
`--level full`. They classify the **actual diff**, not everything a source file
could do; the wrapper cannot prove that a C++ change is cosmetic. A label edit
inside shared application source can use text scope; control flow, input routing,
window/application lifecycle, persistence/schema, integrity checks, emulator
integration and synchronization changes must use normal impact selection.
New/changed registrations are still included in cosmetic selections. Missing
required named checks are an error, never a silently reduced configuration.

Examples include renderer/cache/display/capture/recording, audio/cinematics,
profiles/reconstruction, projects/storage, controllers/progress/UI and packaging.
Adapter, emulation, shared serialization/path integrity, build/compiler/dependency
and release/security changes take the conservative complete route. CMake changes
retain that default; inspect the actual impact rather than calling build logic a
text edit. Prefer updating an existing meaningful check for a small edit when it
already covers the behavior. Test-selection policy maintenance uses the focused
workflow verification below; it does not itself require running every emulator.
Exact `--tests` names are for intentional diagnostic subsets, not a claim of mapped impact coverage; do not combine them with `--changed`/`--subsystem` when requesting automatic impact selection. Full gates still include the complete configured catalog.

Unknown subsystem names and empty selections are errors. Declared test
dependencies and required fixture setup/cleanup are included transitively.

Full means the **configured applicable suite**, not every optional backend or
hardware capability. The discovered live catalog determines the test count;
reduced/other configurations must report their actual discovered catalog and
missing capabilities. Do not call a reduced or targeted result complete project
qualification. Localization/accessibility selections expose existing limited
font/text/scaling/controller checks; they do not invent translation-catalog,
screen-reader or comprehensive navigation acceptance.

## Controlled parallelism and shared files

The default is one worker. With `--jobs 2`, only six reviewed CPU tests may share
two workers: audio, cinematic, character, display_settings, enhanced2d and
performance (the scheduling/statistics unit, not a benchmark). Their original
fixtures are readonly or use distinct owned temporary paths. Their permission
is bound to reviewed runtime/test source hashes and configured definitions.
Changed inputs disable parallelism automatically. New tests are never assumed
parallel-safe. Update review hashes only after an actual resource/fixture review
and verification; do not refresh them merely to force parallel execution.

All remaining GPU, native, SDL/device, benchmark and filesystem/unreviewed tests
run in a separate **single-worker** phase. A test's RUN_SERIAL, resource lock,
timeout and environment are preserved. If any selected test has dependencies or
fixtures, the selection uses one serial phase to preserve cross-test ordering.
No test runs while the other phase is active. This is deliberately conservative;
more workers are not automatically faster.

One repository-wide OS file lock covers **all wrapper invocations and both
configurations**, including discovery and archival. A second wrapper fails before
touching CTest history. The lock is released by the OS when its process exits;
the owned lock file remains and is not deleted/replaced to bypass contention.
This does not control raw CTest, external builds, user programs or other repos.
Do not mix raw/manual CTest or builds with a running wrapper. In particular, raw
`ctest -j` is not qualified: several existing GPU/native registrations have no
serial property. No OS security settings, permissions or process protections are
changed to coordinate tests.

## Evidence and maintenance

Every invocation gets an exclusive new directory under
`test-results/regression-workflow/`. It contains the exact inventory and plan,
selected/excluded cases/reasons, configuration, source and executed artifact
identities, immutable per-stage logs/JUnit/results, actual durations and final
targeted-versus-configured-full scope. Failure, skip or missing expected case
makes an executed gate fail/incomplete, even if CTest exits zero. No assertions
or skip codes are changed. Inputs drifting during execution prevent a passing
qualification.

Before discovery/stages, previous CTest history and known fixed summaries are
copied and verified; before/after records preserve overwritten reports. Existing
test cwd/output behavior is retained, including uniquely named native/work/media
directories. No user save/card/project, old failure evidence or build tree is
cleaned. The wrapper does not create repeated source ZIPs, archive whole mutable
test-work trees, deduplicate existing files or substitute hardlinks. New run
records remain private and outside the release allowlist.

Keep the mapping and source review baseline alongside changes, add meaningful
workflow contract cases, and review the discovered selected/excluded plan. The
standalone orchestrator contracts are run with `python tests/RegressionWorkflow.py`;
they are additional to the unchanged CTest registration. Fake owned children in
those contracts test orchestration/failure preservation only; real native and
GPU acceptance remains in the complete suites.

For selection-policy/documentation maintenance, run those contracts (including
the owned real-CTest child/failure-preservation cases) and plan-only discovery
against current Release and Debug catalogs. Confirm text/layout selection,
dependency inclusion, protected-path rejection and complete explicit full plans.
This does not need a C++ rebuild or either complete application suite when the
executor, application binaries and resource-safety guarantees are unchanged.
Changes to execution, preservation or shared-resource safety need broader
validation of the affected workflows. Use affected supported configurations for
small application edits; both full configurations are mandatory at the milestone
or significant integration gate. A compiler/environment block remains unverified,
not grounds to change Debug flags or claim a Debug pass.

An approved storage cleanup is a separate operation. This workflow neither
approves nor executes the excluded Phase2A quarantine batch.

The resource/dependency policy preserves CTest's documented
[serial execution](https://cmake.org/cmake/help/v4.4/prop_test/RUN_SERIAL.html),
[resource lock](https://cmake.org/cmake/help/v4.4/prop_test/RESOURCE_LOCK.html) and
[fixture](https://cmake.org/cmake/help/v4.4/prop_test/FIXTURES_REQUIRED.html)
semantics. The tested local CTest version is 4.4.4; no tool upgrade is performed.
