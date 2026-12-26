# Milestone29 current qualification — incomplete

At source commit `d9e5e79`, ordinary-desktop native Release and Debug builds both
finish with exit0, unchanged source/SDK identities and normal Debug PDB output.
Each configuration discovers170 tests, runs169 permitted cases, and records
**163 passed,6 failed,0 skipped**. The six failures are the same save-state cases
in both configurations: their temporary storage is inside this checkout, and
the existing privacy guard requires state storage outside source checkouts.
No guard or assertion is relaxed. An explicitly approved external private test
location is needed before these cases can be requalified. The prohibited
`disc_native_observation` case remains unrun; neither gate is a full pass.

Current-main hosted CI passes Release38/38, Debug38/38 and Debug application/viewer
compilation with its ordinary PDB probe. Self-hosted setup remains withdrawn.
The existing production Release tree also builds with BUILD_TESTING=OFF; its new
ROM-free400-payload archive passes5/5 bounded portable checks, including four
independent historical captured-scene copies. This is not universal clean-install
or complete migration qualification, and no release is published.

A bounded native UI observation shows the owned NES running, Ctrl+F1 Home,
keyboard focus through the primary actions into Settings, and two Escape presses
keeping the application open. The user confirms manual filename typing works
while paste fails in that launch. Successful selection occurred, but its exact
input mechanism is unconfirmed; clipboard cause and broader native-dialog,
physical-input and accessibility qualification remain open. No settings/privacy
controls or original data were changed.

The84-item matrix now records **54 scoped verified/30 partial**: only the two
build requirements are newly verified. M29 remains **NOT_RELEASE_READY** and
M29.5 migration remains deferred. See [actual evidence, failed runs and limits](docs/Milestone29Verification.md).

# Milestone29 resumed without self-hosted runners (historical checkpoint)

The owner withdrew all self-hosted runner setup and resumed M29. All three
self-hosted workflow paths and activation inputs are removed, along with the
runner preparation/execution scripts. Hosted-only policy tests guard their
absence. The prior setup code remains in Git history and all historical evidence
is preserved. No runner was registered, started or installed as a service by
this task. The out-of-workspace directory was a scope error; it is not recreated.
All new work remains inside the approved project folder. M29.5 migration is
explicitly deferred until M29 completes.

Human review of Spanish is indefinitely deferred and removed from M29 requirements
and release blockers by the user's explicit instruction. The catalog remains
provisional-unreviewed; technical localization tests and honest disclosure stay.
This change does not claim linguistic approval or alter any other release gate.
Current full native/GPU Release/Debug qualification remains incomplete. No release
is published and no emulator dependency/state/disc restriction is changed.

# Native/GPU qualification runner setup — historical, withdrawn

The approved source branch at d3dcd97 passed public-core Release38/38,
Debug38/38 and hosted Debug application/viewer compilation. Both earlier native
jobs were skipped by their conditions; no matching runner was registered.
The user approved the historical references and embedded build paths and then
authorized native/GPU runner/workflow setup with unchanged emulator/release gates.

The new owner/manual/exact-SHA lane builds native Release and Debug and routes
actual tests through the existing exclusive regression wrapper. It retains all
assertions and limits, rejects reduced core-only catalogs, keeps credentials and
private data out of child environments/public artifacts, and never publishes.
The existing prohibited diagnostic remains blocked and prevents a full-pass claim.
No emulator code, pinned SDK, native state/disc restriction or gate is changed.

The isolated Windows host is prepared with the existing pinned SDK identities;
the official Actions runner archive is verified/extracted. Registration remains
pending; no service/security setting was changed and no native/GPU qualification
was executed. All three control/workflow/package checks passed, including twelve
native-runner contracts; earlier failed attempts remain preserved. Workflow YAML
owner/concurrency guards and public-file privacy checks passed. Evidence is under
test-results/native-runner-setup/20261225-01. M29 stays NOT_RELEASE_READY;
the source changes themselves still require hosted/native verification. See
[native runner instructions](docs/GitHubDebugBuilds.md).

# Milestone29 native-picker check — qualification still partial

A bounded supported-automation check on the current production package confirms
Ctrl+O/picker opening and cancellation. The editable-field operation fails with
`Cannot set a value for an element that is not settable`; filename entry and actual
selection remain unverified. Normal exit0 creates no preferences/recent file;
the same owned ROM and executable stay unchanged. No application/security change
is inferred. The living interface/localization guides now match direct opening,
optional library/setup and the corrected 131-entry provisional catalog. Full gates,
human review and physical qualification remain pending. See
[the exact evidence](docs/Milestone29Verification.md). Nothing is uploaded.

# Milestone29 production-package follow-up — still NOT_RELEASE_READY

The existing production Release configuration now builds successfully with
BUILD_TESTING=OFF. A new ROM-free400-payload package passes independent integrity,
notice and privacy checks and **5/5** bounded portable tests. The historical installed
M26 owned NES registry/package reopens and activates through normal production
loading on independent copies; original data remains unchanged. This is scoped
migration evidence, not all-system save or project qualification.

Packaged GUI inspection exposed 47 corrupted Spanish strings. The source catalog
is corrected without changing keys, words or provisional status. Five exact
bundled Unicode assertions fail before the correction; rebuilt UI/navigation/
Vulkan/direct-opening checks pass4/4. The corrected production package repeats
5/5 portable and1/1 installed-migration checks. Actual Settings Apply and a fresh
process preserve1.24x, high-contrast-dark and provisional Spanish; both exit0.
The original failed assertions, diagnostic GUI timeout and all older archives
remain preserved. No full suite was repeated for this text-only correction.

Spanish human review, native picker selection/firmware correction, physical input,
broader migration and current complete Release/Debug qualification remain open.
The84-item matrix remains52 scoped verified/32 partial. Earlier hardlink-alias
failures and the prohibited native-disc investigation remain unresolved/excluded.
No emulator, dependency, compiler/security, save-state or disc restriction changed.
No GitHub upload or Debug verification is claimed. See
[the exact evidence and limits](docs/Milestone29Verification.md).

# Direct game opening and primary UI simplification — implemented, partial qualification

Open Game (File/Ctrl+O/Home/drop routing), optional library/setup, Play/Remaster/
Scene Editor, and bounded private recent references are implemented. Existing
identity, firmware, controller/progress and exact-remaster preflight remain in
charge. Normal startup loads no implicit game and performs no library scan.
Actual normal desktop recent activation works across two fresh processes; original
and compatible remaster presentation work. Scene Editor opens before a game,
starts at usable high-DPI size and leaves parent Home available when closed.

Default Release build08 succeeds. Its broad run records **166/169 passed, 3 failed,
0 skipped** in 1104.44 CTest seconds. Two failures explicitly deny intentional
hardlink-alias setup; private_save_storage records CreateHardLinkW returning0
without an OS error code. No production correction or security workaround is
inferred. The prohibited disc_native_observation test remains unexecuted, so this
is not a complete170-test gate. A later two-file parent-navigation correction
passes **8/8 targeted** current Release checks; earlier failures remain preserved.

Ctrl+O now displays a real native Windows picker after enabling the existing
pinned SDL dialog module. Automated filename entry still inserts nothing; native
selection and real-firmware selection remain unverified. Physical drag/controller
qualification and full final-source Release/Debug gates remain incomplete.
See [all 14 acceptance scopes and evidence](docs/DirectGameOpening.md).

The approved baseline 82a4d0c separately passed hosted Debug application compilation
and 38/38 public-core Release/Debug tests; native jobs were skipped. Those results
do not qualify the newer direct-opening code. No current Debug run is claimed,
and no C1902 environment investigation or manual compiler request was resumed.
Current 131-entry Spanish remains provisional-unreviewed. Emulator code/pins,
N64/retail-PS1 production-state gates, disc restrictions and README AI attribution
are unchanged. M29 remains **NOT_RELEASE_READY**; historical checkpoints below
retain their contemporaneous status and evidence.

# Milestone 29 resumed — December 24, 2026

Current Release historical-controller migration also passes **2/2** in a separate
two-case exclusive catalog. Independent copies of the exact old M26 owned
controller/card fixtures restore progress3 with observations on/off. Assignments,
calibration, original evidence and raw card contents survive, with zero state
calls. This is not the main project full gate, physical-controller qualification,
retail/disc restoration or all-family migration. Current Debug and the remaining
installed-package/profile-family checks remain outstanding.

The latest primary-library presentation change keeps scan, filter, game selection
and launch review prominent and places existing batch/scenario diagnostics under
**Advanced compatibility tests**. The Release application and library/preflight
targets build; seven affected checks pass with stable inputs, including actual
Vulkan handoff/input checks. Desktop Tab/Enter navigation opens/closes Advanced
and reaches the library. The complete keyboard/gamepad launch journey is not
verified. Text-edit activation in the automation check remains inconclusive;
the user reports needing Space before typing. This is not a confirmed input
defect. The new layout has not been Debug-built; earlier CI Debug success applies
to the baseline commit, not this uncommitted C++ change. See the latest section
of [Milestone 29 verification](docs/Milestone29Verification.md).

Milestone 29 is active and **NOT_RELEASE_READY**. The 84-item matrix now has
52 scoped verified entries and 32 partial entries. Existing production-shell
tests close the owned virtual-device disconnect/reconnect checks, and the actual
two-export race closes diagnostic no-replace publication. Physical-controller
qualification is separate. Spanish remains provisional; the user reconfirmed
that human review has not been completed.

The baseline main `f34b73c` builds the Release application, scene viewer and five
selected supporting targets with unchanged toolchain settings and stable source
inputs. The current targeted
`ui_experience`, `local_recording` and `ui_navigation` run passes **3/3**, with
stable inputs. This is not a complete milestone gate. Retained GitHub evidence
at that same commit verifies application Debug compilation and core Debug
38/38; its skipped native jobs establish no native/GPU qualification.

The current actual Vulkan interface and emulator-scope checks pass **2/2**.
All 16 UI edit/restart cases report validation enabled and zero native calls;
the observed 300% display supports proportional application scales through 200%.
The obsolete cap-4 blocker is removed; the existing implementation is bounded
at 12. Mixed-monitor transitions and broader physical qualification remain open.

The old complete Release 169/169 and Debug 166/169 results are preserved with
their actual inputs. Four current compilation/test files differ from that
checkpoint; the new library presentation is an additional source delta. Those
results are historical rather than fresh whole-project
qualification. The two Debug host timing failures remain unconfirmed. The
native-disc crash is preserved without rerunning or investigating M27.5.
Current full native gates, primary end-to-end workflows, broader migration,
mixed-DPI and physical-hardware qualification remain outstanding.

No emulator, dependency, compiler/security, save-state or disc restriction changed.
No libraries or test evidence were deleted on resumption. See
[the updated verification](docs/Milestone29Verification.md). Sections below
retain their historical dates and results.

# Local-only application policy and captured-scene terminology — qualification pending

November26,2026: application-facing scene/capture/photo terminology now describes
captured presentation rather than connectivity. Game Mode and Captured Scene
Editor are both local workflows; no connectivity mode was added. Existing
identifiers, CLI options, project formats, privacy exclusions, licenses and
emulator pins/restrictions remain unchanged. The decoder rejects non-file
protocols in a wrongly supplied SDK and retains the existing file whitelist.

The initial complete Release gate is **165/169, four failures**, with stable
inputs. Two are explicit foreground-focus refusals before input/source execution;
one is the old save-status wording assertion; one is an inherited bounded
Enhanced 2D smoke-route classification defect. The latter two are corrected:
strict Release targeted checks pass3/3, including original pixel comparisons at
the restored1152×720 size. Workflow preservation/policy tests pass29/29. Old
full/isolated failures and artifact snapshots remain retained; targeted success
does not qualify the failed full gate.

Both Release trees and final ordinary Debug source rebuild with unchanged
flags/settings and stable inputs. The human-confirmed internet-disconnected
ordinary-desktop checks pass13/13. Supported observations succeed there:1,269
samples cover32 application processes, with no application TCP/UDP endpoints
observed and no observation errors. This is not a complete DNS/packet/failed-
attempt trace. The earlier Codex query refusal remains recorded, not interpreted
as an empty table.

The final ordinary desktop **complete Release gate passes169/169**, zero CTest
skips, stable inputs (1005.62s). The complete ordinary Debug gate is **166/169**, stable inputs (2292.02s):
maximum-size recording fails its owned worker-drain deadline, project performance
times out at180.02s, and the existing native-disc read child exits3221225477.
One isolated, immutable-result-derived host-only comparison repeats the two
unchanged timing failures0/2; the native-disc case is not rerun/investigated.
Their causes are unconfirmed. **Complete Debug qualification remains PARTIAL**;
no thresholds, assertions, workload or core code is weakened to obtain a pass. No security/permissions changes or
restrictions bypassed. See
[the current verification report](docs/LocalOnlyVerification.md).

M29 remains **NOT_RELEASE_READY** and its earlier paused work is not resumed.
M27.5's PS1 crash investigation remains interrupted. N64 and retail/disc PS1
production save states remain disabled and existing PS1 disc limits remain.

# Milestone 29: phase5 keyboard/library corrections; qualification incomplete

Human keyboard testing found two integration defects after the phase4 checkpoint:
Escape could reach the legacy host exit handler after the central panel closed,
and a wholly nonexistent relative scan-output path was rejected despite being
outside the source library. Both reproduce in new regression coverage (0/2 before
correction); the corrected Release tests pass2/2, followed by11/11 related UI,
native-input, library, launch, project, photo and scope checks. Original failures
and every older archive/full-suite result remain preserved.

Normal interactive Escape now backs out or reopens Home, never reaches the host
quit shortcut, and still reaches active ImGui fields/popups first. Explicit window
close/Alt+F4 retain the existing owner/dirty-work guard. Three actual Escape presses
in a normal rebuilt Release window kept it open and reopened Home; explicit
Alt+F4 then exited0. Scan output is made absolute before weak canonicalization;
empty, equal-source, nested-source, traversal and case-alias outputs remain
rejected, and original fixture bytes remain unchanged. No emulator/dependency,
compiler/security, native clock or game-file change was made.

Both Release trees rebuild successfully. The ordinary developer-shell Debug
build succeeds, with565 frozen source inputs and88 verified binary identities;
the same affected Debug selection passes11/11 with stable inputs:
`20261126T202148Z-Debug-97dcba18f9e0/result.json`. Current complete gates remain outstanding.
The phase4 full168/168 runs below are historical to their exact inputs. The
human keyboard journey remains **FAILED/INCOMPLETE**, and the old launcher must
not be used to claim the corrections. **NOT_RELEASE_READY**.

The corrected phase5 ROM-free portable snapshot independently verifies399
payloads plus manifest and passes its four-case harness4/4. The same packaged
application also passes2/2 exact copied historical M26 controller/card reads
(observation on/off), including native two-port input and unchanged old raw cards,
with zero emulator-state calls. Originals are unchanged. These small harnesses
do not qualify physical devices, retail/disc continuation, all migration families
or the final complete project suite. The fresh corrected human keyboard launcher
is available under `test-results/milestone29/20261126-phase5-01/`; the actual human
journey remains pending. See the verification report for exact identities/results.

## Phase4 retained checkpoint

The current complete **Release gate passes168/168**, with no CTest failures or
skips and stable inputs: `20261126T184837Z-Release-ae3e1d2dc7bd/result.json` under
`test-results/regression-workflow/`. One nested packaging alias-creation test is
skipped in those runs because the host prohibits both symlink and junction
creation. A subsequent ordinary-Windows run of the unchanged packaging test now
passes with that exact alias subcase explicitly **ok**, with no nested skips:
`20261126T194636Z-Release-e3192b9232e5/result.json`. All three relevant test,
packager and CMake publisher source hashes match the earlier full-run inputs;
no assertion, permissions or security settings changed. The original skips stay
preserved. The genuine current **Debug gate also
passes168/168**, with stable inputs and no CTest failures/skips:
`20261126T190632Z-Debug-45b377737e6e/result.json`. Project performance passes
98.3141s Release/141.133s Debug within the unchanged180-second limit. Each full
run retains that same nested packaging skip. Earlier failures remain preserved.

The refreshed local development bundle includes corrected current guides and the
49-criterion snapshot at packing (now51 scoped criteria verified externally),
with all15 binaries unchanged from the tested second
candidate. Its399 payloads plus manifest (400 files) pass independent hashes and
the four-case private portable harness4/4. It remains **NOT_RELEASE_READY**.
Its extra inventory check initially misclassified the required `LICENSE.N64`
notice; that private-check failure is retained and the original notice is verified
unchanged. See the verification report for exact archive identity and scope.

Latest phase4 evidence, November26,2026: the corrected portable harness passes
**4/4** and the affected Release parser/native-input/scope selection passes
**3/3**. The second ROM-free production archive contains399 verified payloads
plus its manifest (400 files total);
its ZIP SHA256 is `c41ac3e5ec622696d205a10884066464848632e549a125fc6ae5ab1a5d5583f6`.
These small harnesses are not the complete168-test project gate. The earlier
portable2/4 result remains preserved. The ordinary phase4 Debug Main build now
succeeds with565 stable inputs/88 verified binaries, and affected Debug checks
pass3/3. The phase3 Debug24/24 result remains historical to its exact source.

Human input in the extracted application saved1.20x/high-contrast dark and the
test library path. An ordinary-desktop restart confirmed persistence and working
Ctrl+V in Game library. Paste previously failed in a different setup field and
launch context; its cause remains unconfirmed. First-run and warm-cache startup
timelines reached first present API return at928.8666/568.4103ms. The warm run
accepted361,843 cache bytes; OS/driver caches and setup/preferences differ, so no
controlled overall speedup or physical scanout claim is made. Both closed normally.

Historical copied GB/CGB battery progress passes. An older default-card PS1 case
fails the unchanged named-card prerequisite; a separate historical named-card
case passes, including native counter pixels and zero save-state calls. Original
files and raw copied saves/cards remain unchanged. This is owned-fixture progress,
not retail/disc restoration or all-family migration qualification.

Full primary workflows, broader migration
and performance, physical hardware and completed Spanish review remain pending.
Readiness is **NOT_RELEASE_READY**. Details and retained failures are in
[verification](docs/Milestone29Verification.md).

## Earlier phase4 checkpoint

Phase4 began after preserving the successful phase3 builds and24/24 targeted
Debug result. A ROM-free production archive and independent extraction pass all
399 allowlisted-file hashes; the packaged viewer reopens all four historical
owned project copies exactly, with a Windows-system-only executable search path.
The isolated portable harness is **2/4**, not qualified: a new test incorrectly
combined legacy standalone `--smoke` with explicit storage roots, and another
expected the ordinary missing-media UI to exit automatically. Both failures and
their original logs are retained. They do not establish an emulator defect.

A narrow host-parser enhancement now permits the original Mock smoke assertions
with explicit private roots and rejects duplicate/mixed native modes. The
missing-media harness uses the existing bounded console-smoke command. No smoke
assertion, media, emulator code, pin or restriction changes. Nine inventory entries
also had malformed character-only validation metadata; those characters were
removed while retaining every meaningful obligation and all source hashes except
the reviewed Main change. Current phase4 needs its own rebuild/tests; the earlier
24/24 Debug pass applies to phase3, not these new changes. Readiness remains
**NOT_RELEASE_READY**.

Latest phase-3 follow-up, November26,2026: the transitive Release selection is
**15/16**, retaining an actual foreground-focus readiness failure in the native
UI fixture before any source frame advanced. That occurrence is an environment
failure; earlier untraced Debug input failures remain unconfirmed. Recording
resize, unchanged M28 photo/recording/HDR/native-observation and release/scope
checks passed. A later accidentally overlapping build/test run caused a viewer
linker file lock and remains unqualified. After sequential rebuilding, typed
diagnostics and recording checks passed4/4; all original failures are retained.

Owned recording qualification exposed and corrected integer host-frame selection
at exactly4.1seconds, without altering any source/emulator/device clock. Strict
decode now passes actual120-second30/60FPS recordings (0/16.667ms A/V drift under
the unchanged50ms limit), the actual2047-MiB boundary, queue pressure, explicit
audio discontinuity, simulated write/flush failure and owned process interruption.
These are bounded recorder tests, not whole-game or physical-audio qualification.
Process CPU/working-set measurements are recorded with that restricted scope.

The normal Home menu opens recording; an actual300%DPI check prompted bounded,
scaled initial panel sizing. A64-MiB ordinary UI clip finalized26frames at
1152x720/30FPS and64,864,342bytes, passed the unchanged AVI validator, and exited
normally. This demo supplied no audio, so its PCM is explicitly silent. Oversize
rejection was also observed. Recording errors enter the typed path-free diagnostic
snapshot without arbitrary messages or paths. Explicit private storage roots now
work before media selection and through a later library handoff. A separate
BUILD_TESTING=OFF portable Release tree is configured; no archive is qualified.

The ordinary phase-3 builds have now succeeded for both regression configurations
and the separate production Release tree. All565 frozen compilation inputs match
before/after/current state, along with88 executable/DLL identities per regression
configuration and15 production identities. Compiler/toolchain/dependency settings
are unchanged and production `BUILD_TESTING` remainsOFF. This resolves that
checkpoint's build requirement, not its regression or portable-launch gates.
Evidence: `test-results/milestone29/20261126-phase3-01/phase3-build-verification.private.json`.

The first affected run of those genuine current Debug binaries passes **24/24**,
including all bounded/120-second/2047-MiB recording cases, write/flush failures,
actual resize, historical copies, primary UI/native input, photo/HDR, diagnostics
and notice/scope checks. CTest time545.366s; wrapper total548.968s. Inputs remain
stable. Packaging still contains one nested host-denied link-creation skip.
Earlier failed runs remain retained. This is **TARGETED_ONLY**, not a complete
Debug gate: `20261126T172553Z-Debug-71ceb2fd70ee/result.json` under the regression
evidence directory. The actual native-input pass does not erase the earlier
foreground-focus failure or establish the cause of untraced old failures.

Final complete Release/Debug
gates, portable clean launch, broad performance/migration, physical hardware and
completed human Spanish review remain outstanding. **NOT_RELEASE_READY**.
See [verification](docs/Milestone29Verification.md) and the84-item acceptance
matrix for exact evidence and remaining scope.

## Earlier phase-3 checkpoint

Earlier verified phase-3 checkpoint, November 26, 2026: **10/10 targeted Release
CTest entries pass**, including actual high-DPI UI/input, historical project
reopening and release/notice checks. The packaging unittest still has one nested
host-denied link-creation skip; no unskipped link-alias qualification is claimed.
The old scale cap is corrected: actual 300% desktop settings100/125/150/200%
render effective scales3/3.75/4.5/6 and text39/48.75/58.5/78px using one1024x1024
atlas. All original twelve confirmation-bounds checks remain and pass; intermediate
Spanish button overflow evidence is retained. One reproduced UI navigation failure
was traced to actual focus loss between key-down and key-up. Owned tests now
request ordinary SDL foreground focus and verify it; no synthetic focus, background
input policy or OS security change is used. The original Debug NES input failure
remains unconfirmed.

All four selected historical M27/M28 owned offline project/revision copies pass
actual rendering against independently decoded source-bound old PNGs. Old
metadata/history/blobs and every original source identity remain unchanged.
This is bounded offline upgrade evidence, not cartridge/card or every-format
migration qualification. New guides, README attribution and the acceptance matrix
are explicitly included by both release allowlists. No production portable
archive is qualified yet.

The ordinary phase-2 Release/Debug builds both succeeded. Their affected Debug
run was11/13; a single unchanged failed-only rerun passed2/2. The failure history
is retained. Current phase-3 Debug sources still require a genuine build; old
binaries and reruns do not qualify them. Full final Release/Debug, portable,
broader recording/hardware coverage, complete launch-flow and human Spanish
review remain incomplete. Readiness remains **NOT_RELEASE_READY**. See
`docs/Milestone29Verification.md` and the84-item acceptance matrix.

## Phase-2 checkpoint (historical)

Latest verified phase-2 checkpoint, November 26, 2026: a confirmed frontend
Home-to-library handoff defect retained the old project-registry writer. The
previous demo/authoring scope now ends before the library opens; existing
save/discard/cancel behavior protects dirty projects. A hidden authoring workspace
also reopens Home with one menu shortcut while keeping gameplay input blocked.
The original failures remain preserved.

The rebuilt Release application, viewer and UI model pass **4/4 targeted M29
checks** with explicit Vulkan validation in the three GPU cases. A separate
**9/9 related Release run** passes project dirty-edit cancellation, controller
routing, diagnostics, the existing cache test, scope verification and original
demo/profile rendering. The navigation model passes 9 cases/22,096 assertions;
all 28 regression-workflow contracts pass. These are targeted runs, not complete
milestone qualification. Evidence: `20261126T153748Z-Release-05d1fdc742c0` and
`20261126T153919Z-Release-0964d2eee7fd` under `test-results/regression-workflow`.

Both complete phase-1 builds succeeded in the user's ordinary developer shell,
and phase-1 targeted tests passed 3/3 per configuration. Current phase-2 Debug
compilation is still pending; a build-only helper checks 542 frozen compilation
inputs and preserves separate logs. No current complete Release/Debug gate or
portable release is qualified. Spanish review is arranged but not yet completed.
Effective UI scale still caps at 4.0, leaving proportional scaling partial on the
observed 300% display. Screen-reader, physical-controller/HDR, complete launch-flow,
portable/migration and recording stress acceptance remain incomplete or unverified.

Pinned emulator code and revisions are unchanged. N64 and retail/disc PS1 machine
states remain disabled; existing PS1 disc restrictions remain. M27.5, the Codex
compiler-environment investigation and storage cleanup are not resumed. Private
saves/projects/evidence and README attribution remain protected. Readiness remains
**NOT_RELEASE_READY**. See `docs/Milestone29Verification.md` and
`compatibility/experience-m29-acceptance.json`.

## Earlier M29 checkpoints (historical)

Phase2 update, November26,2026: the ordinary interactive phase1 Release and Debug builds both completed, with all540 frozen compilation identities stable. Targeted wrapper checks pass3/3 in each configuration. Fresh Debug initially selected Python3.14 without jsonschema; selecting the already installed qualified Python3.11 restored all157 registrations while all79 Debug executables remained byte-identical. An unintended conservatively expanded151-test Debug run was interrupted after14 reported passes and is preserved as incomplete; it is not qualification.

Actual Vulkan palette readback then found disabled-color contrast below4.5:1; only the two high-contrast disabled colors were corrected. Eight rendered theme/scale configurations and eight fresh-process restarts pass Release with Vulkan validation, including actual SDL keyboard Settings edits. These honor the existing effective-scale cap4: on the observed300% display scale, requested150/200% preferences both reach that cap; proportional high-DPI scaling remains PARTIAL. An original NES application-input case passes through source frames120–165 with explicit Vulkan validation: menu/held-release input is blocked and a fresh Right press reaches the normal game input latch. No emulator or game code is changed.

Further diagnostic corrections distinguish no previous session from clean history, retain typed settings errors and reject unsupported Windows remote/device export destinations before publication. Current independent Release checks pass9/9 core cases160 assertions and8/8 UI model cases22,058 assertions; the updated owned interruption campaign passes. New phase2 sources require another genuine Debug rebuild before final qualification. Spanish review can be arranged; no completed review is yet recorded. No complete current Release/Debug or portable-release gate has passed. Phase1 details below are retained as historical checkpoints.

November 26, 2026. Existing source/work/evidence is checkpointed before changes. Latest pre-M29 complete gates remain Release144/154 and Debug146/154, zero skips; older M28 154/154 results are historical. A fresh isolated Release build compiles the shared interface, preferences/catalogs/diagnostics and independent Vulkan viewer. Nine core cases/158 assertions and seven SDL/ImGui model cases/22,024 assertions pass. These are targeted results, not full native application or milestone qualification.

Persistent scale/themes/larger targets/reduced cursor blinking, strict English/provisional Spanish catalogs, first-run progress/cancellation and bounded reviewed local JSON diagnostics are implemented in the shared shell. Controlled model tests cover keyboard/gamepad, mapping priority/release, 12 scale/theme layouts, catalog glyphs, setup and export. A four-child owned interruption campaign passes; no emulator or native crash scenario is involved. Release privacy tests pass17/18 with one existing link-creation check skipped by the host; all28 regression-policy contracts pass. Scope review verifies87 integration identities/four negative cases;40 adapter/build-source files match the pre-M29 checkpoint exactly. These source reviews do not establish native equivalence.

Actual Vulkan desktop checks show setup cancellation, Settings access and visible focus; normal exit records a clean marker. Scale edits through the desktop tool did not establish a changed persisted value; native accessibility query returned null. Spanish has no completed human linguistic review. Native screen-reader semantics, physical controller/HDR testing, full launch navigation, portable release, copied-data compatibility and complete current Release/Debug qualification remain unverified or incomplete.

The fresh full app build hits Zig AccessDenied while generating unchanged N64/PS1 owned fixtures; this is a fixture-tool/environment build failure, not MSVC C1902 or an emulator repair. No flags/security/cache-policy changes or bypass attempts. The phase-1 ordinary Native Tools build helper is prepared and requested, with540 frozen compilation-input identities, separate logs and a new isolated Debug tree. Its actual results are pending. No new Debug compilation or complete Debug qualification is claimed.

N64 and retail/disc PS1 production states remain disabled, PS1 disc restrictions remain, M27.5 is not resumed, and emulator pins/authority/private data and attribution are preserved. No storage cleanup is authorized. See docs/Milestone29Verification.md, docs/Milestone29ScopeReview.md and compatibility/experience-m29-acceptance.json for the unfinished scope. Readiness is NOT_RELEASE_READY.

## Preserved pre-M29 development history

# Regression workflow: implemented; current complete qualification not passing

November 25, 2026. New Python/JSON orchestration provides quick and transitive subsystem selection, immutable failed-result reruns, guarded CPU parallelism, exclusive native/GPU/benchmark phases and full/extended commands. Twenty-five new workflow contracts pass; actual quick cache runs pass 3/3 Release and Debug, packaging subsystem passes 11/11, and explicit bounded repetition works. Existing registered tests/assertions/runtime sources and pins are unchanged.

The first complete Release workflow executes all 154 cases: 144 pass, 10 fail, zero skip, 958.205s total including wrapper overhead. A single isolated failed-only rerun selects exactly those ten: one passes, nine fail. Complete Debug executes all 154: 146 pass, eight fail, zero skip, 2378.602s total. Its project benchmark times out at 180.04s against the unchanged 180-second limit; controller/progress and five input-smoke cases also fail. All eleven M28 cases pass Debug; Release recording fails the strict A/V check. Original results/media remain retained. No extra complete run is launched merely to seek green.

Current full stability is not qualified. The user confirms a physical controller is connected, violating the virtual-only exact-count fixture precondition; causation for the other input failures remains unconfirmed. Recording's original 50-ms check, the generic progress check, Debug timeout and an unconfirmed Release PS1 frame-one video difference are documented without relaxed assertions, emulator fixes or resumed M27.5 work. Source/binary identities stay stable. Final pinned emulator scope verification passes, including four negative rejection cases. Targeted timing improves for the reviewed six-CPU group, not a proven full-suite acceleration. See docs/RegressionWorkflowReport.md, docs/RegressionTestingWorkflow.md and docs/RegressionTestTiming.md.

## Preserved earlier implementation/qualification checkpoints

# Current qualification: mandatory M28 renderer scope and Windows Debug verified

November 25, 2026. Current complete Release passes **154/154**, zero skips,
**753.56 seconds**; freshly user-built Debug passes **154/154**, zero skips,
**1508.18 seconds**. All eleven M28 and available GPU tests pass. Captured JUnit
contains no VUID/SYNC hazard/Validation Error. Final pinned-source verification
passes all 87 reviewed interfaces, 24 unchanged overlays, 3,633 ares and 637
SameBoy files, with four negative rejection cases.

The current Debug project-performance case passes **141.76 seconds** under the
unchanged 180-second limit. All earlier failures remain preserved; the historical
timeout trigger is unconfirmed. No universal stability or wall-time gain is claimed.
Mandatory renderer scope and Debug qualification are verified. The overall M28
matrix stays PARTIAL for optional physical HDR/calibration and SDR-only fallback.

Emulator pins/authority, saves/cards/private evidence, production state/disc gates
and README attribution are preserved. M27.5 remains incomplete and is not resumed.
See [the current report](docs/Milestone28ImplementationReport.md),
[capabilities](docs/RendererPresentationCapabilities.md) and
[acceptance matrix](compatibility/renderer-m28-acceptance.json).

## Preserved earlier qualification checkpoints

# Project validation optimization: current full regressions pending

November 25, 2026. The preceding startup-corrected full Release passes 154/154;
Debug completes **153/154**, zero skips, **1755.29 seconds**, with only the existing
project-performance case timing out at 179.99 seconds against unchanged 180.
All eleven M28 and available GPU tests pass; all failed evidence remains.

The same existing Debug benchmark passes alone in 157.3997 seconds. Ordinary
read-only own-child accounting shows 93.5 CPU seconds and 5.24 million other I/O
operations; it does not identify the exact timeout trigger. The recording library
is not linked into that benchmark. A separate diagnostic confirms redundant
fixed-grammar allocations. The narrow project-only change reuses the same regexes
and immutable reserved-name table; every input and filesystem/integrity check
still runs. All 134 corpus decisions/paths/errors match, the 130-assertion
concurrent regression passes in both builds, and seven affected Release workflows
pass 7/7. Fresh user-built Debug succeeds with no warnings/C1902.

Post-change isolated Debug passes in 168.9256 seconds. User CPU falls 9.90625
seconds, while wall time increases 11.52587 seconds in this uncontrolled pair;
no end-to-end speedup or timeout resolution is claimed. New complete Release is
running; complete Debug follows serially. **Overall stability remains unqualified.**
The 180-second acceptance limit, workload, assertions, compiler/security settings,
pins, save/disc restrictions, user data and attribution remain unchanged. No M27.5
investigation or emulator work is resumed.

See [the performance investigation](docs/Milestone28ProjectPerformanceInvestigation.md).
Earlier checkpoints below remain historical evidence, not current qualification.

# Current Debug regression: project-performance timeout under investigation

November 25, 2026. The current startup-corrected complete Release run passes
**154/154**, zero skips, **752.95 seconds**. The corresponding full Debug suite
is still running. All eleven M28 tests pass, but `remaster_project_performance`
times out at **179.99 seconds**, against the unchanged **180-second** limit.
No current complete Debug or full stability pass is claimed.

The same workload passed earlier complete Debug runs in 158.239 / 148.061 seconds
and the current Release run in 99.5816 seconds. Benchmark source and its project
validation implementation are unchanged; its exact link command contains no
recording implementation. The failed owned synthetic fixture and executable
identity are preserved. Exact cause remains **unconfirmed**. After this suite
finishes, the existing executable will be profiled in isolation with documented
read-only CPU/I/O accounting on that own child only. Extra observations after
180 seconds, if needed, remain acceptance failures. No timeout, assertion,
permissions, security setting, process priority or emulator behavior is changed.

A separate private Release micro-diagnostic measures repeated fixed-grammar
validation allocations; this establishes avoidable overhead, not the cause of
the timeout. No speculative production optimization is applied. The source is
frozen for the running suite, and every failed result remains evidence.

The checkpoints below document the recording correction and preceding runs.
N64/retail-disc PS1 states stay disabled, all pins/licences/attribution remain,
and the interrupted M27.5 investigation stays stopped.

# Recording startup correction: Release verified, new Debug qualification pending

November 25, 2026. The fixture-corrected complete suites both pass: Release
**154/154**, zero skips, **746.22 seconds**; Debug **154/154**, zero skips,
**1494.88 seconds**. All eleven M28 targets pass in both, with no VUID/SYNC hazard
diagnostics in their JUnit output. Those frozen runs and all earlier failures
are preserved; their source is checkpointed before the later correction below.

The completion audit independently finds a production recording timing defect:
when the first video is timestamped at 100 ms, the old worker writes that future
image from zero while the audio transition remains at 100 ms. The new correction
omits only unobserved leading CFR intervals from both tracks, retains the source
offset in private metadata, and permits duplication only from a prior observed
image. Source timestamps/PCM, pause accounting, encoder bounds and emulator
execution are preserved. Encoded duration starts at the first observed interval;
initial acquisition retains the existing two-second interval bound.

The new regression fails on the old code at 30/60 FPS (six assertions). Corrected
Release passes **11 recording cases / 20,641 assertions**, including delayed starts,
pause before first video, duration and missing-video failure. An unchanged private
producer independently decodes to one genuine first image, zero fabricated leading
frames, and matching 100-ms source offsets for video and audio. Five affected
Release workflows pass **5/5**, zero skips, **35.40 seconds**; the complete Release
build succeeds. **Fresh interactive Debug passes **5/5** affected workflows, and the warning-free
recording-test rebuild passes **11/11** cases. The complete current Release suite passes **154/154**, zero skips,
**752.95 seconds**; full current Debug is running serially afterward.**
Do not credit the preceding full suites to this later source. No compiler/security
investigation or emulator/serializer/pin change. M27.5 stays stopped; production
N64/retail-disc PS1 states and existing disc restrictions remain unchanged.

See [the two timing findings](docs/Milestone28RecordingTimingInvestigation.md)
and [acceptance evidence](compatibility/renderer-m28-acceptance.json).
Milestone 28 remains incomplete until the current candidate is qualified. The
checkpoints below describe earlier runs and remain historical evidence.

# Renderer timing correction: full Release verified; full Debug running

November 25, 2026. The user completed the ordinary incremental Debug build in
the working x64 Native Tools prompt. Its build log contains no C1902. The four
originally failing tests now pass **4/4**; the complete suite executes **154
tests: 153 passed, one failed, zero skipped**, **1583.05 seconds**. This is real
Debug evidence, not a Release substitute. All ten other M28 targets pass.

The remaining failure is `renderer_m28_recording_hdr`: the independently decoded
paused clip's first changed video frame is at 0.5666667 seconds and its audio
marker at 0.5152292 seconds, a **51.4375-ms** separation against the unchanged
**50-ms** bound. A prior Debug run of the same fixture passed. The native renderer
surface was actually scRGB; the AVI was finalized and structurally decodable.
This is not a compiler failure, a hardlink failure or a confirmed emulator issue.

Read-only traces reproduce the same error in Debug: source markers were already
**53.2365 ms** apart, before encoding. Decoded video differs from first changed
render return by 3.6635 ms and decoded audio from its source sample clock by
0.0041 ms. The owned fixture used separate sample-count and host-time events.
The confirmed fixture correction emits both changes from one accepted source
packet event. PCM, timestamps, render/pause execution, production recorder code,
all pixel comparisons and the original 50-ms bound remain intact; an additional
source-audio fidelity check is enforced.

Corrected targeted Release passes **3/3** (two HDR, one SDR). The user rebuilt
the new Debug scene viewer interactively and passes **4/4** (three HDR, one SDR);
source and executable hashes match the current candidate. The complete new Release suite passes **154/154**, zero failures/skips,
**746.22 seconds**, including all eleven M28 targets. Available validation output
contains no VUID/synchronization diagnostics. Full Debug qualification is now
running serially after Release. The original full failure and
all diagnostic failures/media are preserved; targeted passes alone do not prove
full-suite stability. The pinned-source scope gate passes. No Codex compiler
investigation is resumed.

The preceding frozen candidate's complete Release remains **154/154**, zero
failures/skips, **718.66 seconds**. All historical results/media and a pre-trace
source checkpoint remain private. **Milestone 28 Debug qualification and overall
stability remain incomplete.** N64/retail-disc PS1 states stay disabled; disc
qualifications, emulator pins and README attribution are preserved. M27.5 remains
interrupted. Physical HDR/POSIX/device limits are not promoted.

See [the four-correction report](docs/DebugRegressionCorrections.md),
[recording timing investigation](docs/Milestone28RecordingTimingInvestigation.md)
and [current acceptance](compatibility/renderer-m28-acceptance.json).
The sections below are historical checkpoints, including the earlier compiler
and publication failures; they do not describe the latest interactive result.

# Safe file publication: Windows Release verified; Debug remains blocked

November 25, 2026. Five profile/art JSON writers now use the shared lower-level
atomic no-replace publication helper. Project file publication delegates to it,
retaining its path/alias checks and POSIX flush. Windows uses MoveFileExW with
WRITE_THROUGH only, without replacement or cross-volume-copy flags. Linux uses
RENAME_NOREPLACE where supported; other POSIX paths retain safe link/unlink.

Both new publication targets and all twelve inherited failing workflows pass.
The complete Release suite passes **153/153**, zero failures/skips, **961.37
seconds**, including all eleven M28 targets. Project performance passes in
**136.33 seconds**, unchanged 180-second limit. Concurrent writers, complete-file
visibility, native move failure, cross-volume rejection and supported process
interruption boundaries pass. The explicit pinned-source scope gate passes.

Debug still fails **C1902** in the helper and existing Scene target. No stale
Debug execution is credited. POSIX execution is unavailable; Windows denies new
symlink fixture creation with error **1314**, leaving those subcases unverified.
Overall qualification and M28 remain **PARTIAL**. No permissions, security,
emulator code/dependencies, production state restrictions, PS1 disc qualifications
or README attribution change. M27.5 remains interrupted/incomplete. Historical
source/evidence is checkpointed privately. No physical power-loss claim is made.

See [the refactor report](docs/FilePublicationRefactor.md) and
[acceptance evidence](compatibility/file-publication-acceptance.json).
The M28 record below is preserved pre-refactor evidence; its twelve publication
failures are historical and superseded by the results above.

# Milestone 28 — Renderer features implemented; overall qualification PARTIAL

Independent renderer work continues from the preserved M27 source checkpoint.
**M27.5 remains interrupted/incomplete; its native PS1 crash investigation is not
resumed.** Emulator dependencies/behavior, N64 and retail/disc PS1 production
state restrictions, and PS1 disc compatibility qualifications are unchanged.

November 24, 2026. Actual evidence: private Vulkan caches pass storage tests,
19 controlled fresh-process observations (including actual shader invalidation),
and exact owned-fixture output comparisons. Startup diagnostics measure renderer
phases and successful present API return; the uncontrolled OS/driver caches and
disabled-cache controls do not establish a general startup speedup. Original CRT
fixtures pass neutral/stability/resize/scanline/editor-region checks with Vulkan
validation enabled. Named offline viewpoints pass capture/project identity,
history, export and fresh-process restore/delete. Actual owned geometry photos
render at 1600 × 1200 without rewriting the capture. Bounded raw BGR24/PCM16 AVI
files pass CPU, GPU, native-prefix and independent decode checks; measured short
SDR/scRGB A/V markers remain within the explicit 50-ms bound. Static offline
project recordings decode with audio disabled. Recording render-pass/barrier and
host PCM clock defects are corrected; all failed runs remain. Continuation
qualification also fixes a confirmed stale recorder-owned PCM tail at pause.
Decoded frame/mid-frame cuts at 30/60 FPS and actual SDR/scRGB GPU paused clips
pass. Already encoded edge audio has at most one-frame quantization. Long/60-FPS
stress and physical-device latency remain unverified.

Eight balanced fresh-process cache pairs verify a local pipeline-startup
improvement with identical output: enabled median **2.01445 ms**, disabled
**17.87825 ms**, median paired saving **15.76165 ms**. OS/driver caches remain
uncontrolled; this is not a general startup-speed claim.

Explicit scRGB output is numerically qualified on the actual HDR-enabled desktop
(format 97/colorspace 1000104002): grayscale, primaries, UI white, CRT and SDR
readback. Three actual window resizes retain exact numeric conversion; an
explicit fresh-process restart returns to SDR. Physical panel calibration/gamut and hotplug/OS HDR toggling are
unverified; HDR10 output and HDR video are not implemented. SDR remains default.
Real 90/180-entry profile catalogs are measured within unchanged bounds.

The first complete new Release run is **137/150**, no skips: twelve inherited
publication denials plus a stale seven-editor assertion. The eight-editor test
correction passes targeted native project history/undo/redo. The complete final
repeat is **138/150**, no skips, 767 seconds, with exactly the twelve pre-change
publication failures and no new failure set. All ten new M28 CTest targets pass
in both complete Release runs. Those are preserved qualification checkpoints.
A new **151-test** complete Release run after the pause correction and added
scRGB recording regression finishes **139/151**, zero skips, **748 seconds**.
All eleven new M28 targets pass; exactly the same twelve inherited publication
denials remain. No earlier pass is credited to changed code. This is not a fully
green/stable milestone.
The final ordinary Debug build again fails with **C1902**, including existing
Scene/DemoPresentation files. New Debug tests are not run against stale binaries.

Complete pre-change baselines are Release **128/140**, Debug **127/140**.
Twelve shared failures report denied hard-link publication; Debug additionally
times out in project performance. Release project performance takes 170.68 seconds
in the first final run against the existing 180-second limit; its cause remains unconfirmed.
No permission, security, compiler/debug-information or native-crash workaround
is attempted. The optional same-source FFmpeg encoder SDK could not start because
Git Bash was denied a Windows MSYS object. That unverified tooling variant was
archived privately and the decoder-only build/audit tools restored to the exact
baseline. The new AVI path adds no runtime dependency.

The pinned-source gate verifies unchanged upstream sources/overlays/media
derivations. NES owned recording prefixes match complete exposed RAM/video/PCM
off/off/on; Game Boy cold WRAM differs even off/off from step 0, while video/PCM/
boundaries and every within-step renderer authority check pass. No forced init,
RAM normalization or gameplay-defect conclusion. No new commercial game coverage.

See the [M28 report](docs/Milestone28ImplementationReport.md),
[capability matrix](docs/RendererPresentationCapabilities.md),
[64-row acceptance matrix](compatibility/renderer-m28-acceptance.json)
(60 verified / 4 partial),
[user guide](docs/RendererPresentation.md), [baseline](docs/Milestone28Baseline.md)
and [retained verification history](docs/Milestone28Verification.md).
Historical findings below remain; full M28 completion/stability is not claimed.

# Milestone 27 — Offline presentation implemented; overall qualification PARTIAL

November 24, 2026. Immutable capture/dependency closure, a separate emulator-free
inspector, compatible PNG/static-glTF editing, shared project history/recovery,
aligned comparisons, scoped coverage/usage and private screenshots are delivered.
The [acceptance matrix](compatibility/scene-capture-m27-acceptance.json) records
**79 verified / 3 partial** mandatory requirements; critical A–E are verified and
F is partial for persistent-progress availability. See the
[implementation report](docs/Milestone27ImplementationReport.md),
[verification ledger](docs/Milestone27Verification.md),
[capability matrix](docs/SceneCaptureCapabilities.md) and
[source inventory](docs/Milestone27SourceInventory.md).

Pre-change baselines pass Release **134/134** and Debug **134/134**. The complete
emulator-free build passes **27/27**. Final C++ suites record Release **139/140**
(601.04 seconds), Debug **140/140** (1,392.36 seconds), then a complete Release
repeat **140/140** (579.56 seconds), zero skips. The existing native disc/card
read child crashes in the first Release suite and isolated repeat 5; bounded
repeats pass **4/5 Release**, **3/3 Debug**. Both observation-off access violations
are in the unchanged native DLL, at different offsets, with no confirmed root
cause. Full-suite contention is not required; this child does not execute the
capture/viewer/Vulkan path. These findings do not establish an upstream defect,
a correction, or fully stable native disc/card availability. Failed evidence is
retained. Later passes do not erase it. M27 remains PARTIAL.

The final Python-only release guard screens renamed capture magic before any
output is created. Its new negative test reproduces the old defect; complete
packaging/notices/scope checks then pass **3/3** in each configuration and a fresh
local allowlisted archive verifies. A disposable original-project copy confirms
missing replacement reporting and restoration. Native/GPU C++ sources remain
unchanged after the complete-suite freeze; the new packaging test is qualified
by these separate final checks, not retroactively credited to the full runs.

Original NES/N64/PS1/SameBoy fixtures and owned 2D/2.5D/skinned-3D workflows pass
capture, file imports, screenshots, exact GPU restoration and fresh-process
reopen without ROM/BIOS/native DLL. Existing lawful Mario 64 and Ridge Racer
prefixes capture/reopen privately after 600 neutral frames, but contain only a
static native framebuffer: no retail-world geometry or gameplay restoration is
qualified. Capture-local coverage has explicit denominators; no whole-game score
is inferred. Offline peak allocator/driver VRAM remains unverified despite
measured timings/process memory, bounded budgets and balanced GPU retirement.

The final scope gate verifies **82** reviewed files, **24** unchanged overlays
and **3,633/637** unchanged pinned ares/SameBoy source files. Licenses, versions,
original fixture sources and README AI/human-supervision attribution remain.
N64 and retail/disc PS1 production emulator states stay disabled. M23.7 and
partial PS1 disc-visual restrictions remain intact. Milestone 28 priorities start
with read-only isolation of the retained fault; no emulator repair or upgrade is
authorized. Prior checkpoints below are retained historical evidence.

# Milestone 26.5 — Investigation complete; partial qualification

November 24, 2026. Complete current **Release 134/134** (586.98 seconds) and
**Debug 134/134** (1,352.91 seconds), zero skips, including 50 GPU checks in each
configuration and available Debug Vulkan validation. The preserved M26-binary
Release baseline also passes 134/134. These full results supersede reliance on
targeted reruns alone; they do not erase the historical failed runs or prove
their causes. See [verification](docs/Milestone26-5Verification.md) and the
[additive acceptance matrix](compatibility/game-progress-m265-acceptance.json).

The original two-disc bad counter image is independently reproduced without
project graphics hooks using matching media, BIOS, controllers, cards and
recorded run/input/tray boundaries, including a final quiet reproduction.
It occurs before the first tray change. Native GPU transfer mode/zero draw
bounds correlate, but the exact hardware/fixture mechanism is unconfirmed and
is not repaired. All measured actual native callback conversions equal adapter
pixels. Twelve production-session stages across Release/Debug compare every
Vulkan original-image viewport pixel exactly: zero differences, including the
bad native image. No production adapter/renderer defect is confirmed. See the
[root-cause report](docs/Milestone26-5Investigation.md).

Native eject/insertion, member identity, both sector markers, group cards and
no-reset continuation are verified separately from visuals. Complete visual
disc continuation remains PARTIAL; retail multi-disc gameplay is unverified.
Ridge Racer's original record-menu Save displays SAVE OK!, and fresh processes
display LOAD OK! with observation off/on. This qualifies an initial record-file
workflow, not earned racing progress or unlocks. Existing cartridge-file checks
pass twelve processes: Ocarina again shows AAA; Mario shows NEW; Super Metroid
is at the tested title checkpoint. File integrity alone is not restored progress.

The unchanged Release project benchmark passes at 76.37/87.32 seconds and
150.94 during actual two-worker Debug compilation, under the same 180-second
limit. Resource sensitivity is measured; the original timeout's cause remains
unconfirmed. The old direct-EXE PS1 image mismatch and unclassified disc-child
exit are not relabeled fixed. Two additional strict card campaigns pass twenty
test executions. Strict cold controls retain SNES RAM-only differences, also
old/old; no seeds, memory masks or relaxed comparisons are introduced.

The final scope audit passes 81 reviewed integration/diagnostic files,
unchanged 24 overlays and 3,633/637 upstream ares/SameBoy files plus pinned
media metadata. No emulator hardware, serializer, game, timing or dependency
revision is changed. Original sources, old SDKs/evidence, private saves/cards,
projects/packages, licenses and README AI/human-supervision disclosure are
preserved. N64 and retail/disc PS1 production states remain disabled.

**Milestone 27: conditional go for verified renderer/authoring workflows** with
all existing gates and PS1 visual/disc limitations retained. Do not claim full
M26 acceptance or unconditional regression stability. This was the historical
handoff before the M27 work recorded above.

# Milestone 26 — Partial qualification (historical completion record)

November 23, 2026. Private cartridge/battery progress, PS1 raw memory cards,
durable controller profiles/native ports, ordered disc controls and unified
launch checks are integrated. Critical desktop workflows A/B/C/E pass their
bounded owned-game campaigns. The [66-criterion ledger](compatibility/game-progress-m26-acceptance.json)
retains every mandatory item; disc visual continuation and repeatable clean
regression qualification remain PARTIAL. This is not full milestone acceptance.

Full Release runs record **132/134** and **131/134**. The first catches two
corrected diagnostic/owned-fixture setup defects. The second retains a timed
project benchmark and intermittent PS1 image/native-child findings. Later
current-source checks pass **8/8**, isolated PS1 diagnostics **2/2**, and five
unchanged strict card repetitions pass. These do not erase the failed evidence
or prove an upstream/adapter cause. Full Debug records **134/134**;
application-free decoder-off/on builds pass **32/32** and **33/33**. See the
[actual verification](docs/Milestone26Verification.md), including Vulkan scope,
resource measurements and preserved failed attempts.

Full desktop evidence: **12** progress processes (DMG/CGB/PS1 named-card restart),
**four** two-controller processes and **six** launch/package cases. Original
fixed NES/SMS/MD/GBA saves pass **24** native processes; corrected original SNES
SRAM passes **12** strict process instances in three runs. Four N64 native ports,
analog/trigger mapping and release pass with SDL virtual devices. Physical
controllers and complete manual editor sequences remain unverified. Existing
Ocarina reloads the named file AAA; Mario and Super Metroid recipes do not reach
a meaningful save point. File integrity alone is not gameplay acceptance.

PS1 raw-card data/progress is verified within the named desktop configurations;
broader native presentation remains PARTIAL. Owned disc data reads, unchanged
group cards and no-reset continuity pass in bounded runs, while native visuals
are inconsistent and a later native child fails without sufficient attribution.
No emulator workaround or comparison relaxation is applied. Dynamic GBA
EEPROM/RTC, mixed NES nonvolatile layouts and other unqualified protocols remain
explicit integration/verification limits. See the [per-system matrix](docs/GameProgressCapabilities.md),
[completion report](docs/Milestone26CompletionReport.md) and
[source inventory](docs/Milestone26Files.md).

The scope audit passes **73** reviewed integration files, unchanged **24** ares
overlays and **3,633/637** upstream ares/SameBoy files plus pinned media metadata.
Core revisions, existing license texts and notices remain unchanged. The private
**390-file** archive passes hashes/notices and extracted NES/art runtime smokes;
it is not a public release or clean-machine certification. User saves, cards,
profiles, captures and original media stay private. Prior source/SDK/evidence
checkpoints are retained.

N64 and retail/disc PS1 production save/load remain disabled under M23.7.
Ordinary game progress does not enable machine states. The existing narrow
cardless owned-EXE exception and all M25 workflows remain separate. No emulator
hardware, GPU, CD-ROM, serializer, seed or commercial game file is repaired/modified.

# Milestone 25 — Complete within measured scope

November 22, 2026. Unified remaster projects, shared authoring history, private
idle autosave/startup recovery, complete authorized packages and transactional
installed presentation are implemented and verified through the original owned
NES UI workflow. It executes 26 actual controller operations and 42 frozen
native comparisons through production session handlers, including nonzero
explicit audio preview, private project-only asset reopening, real timed
checkpoint/recovery and reversible sprite/audio package precedence.

Release and Debug regressions pass **110/110 each** (503.68 / 1,501.63 seconds).
Final production/media/input Debug checks pass **6/6**, and the final timed
recovery/native workflow passes in both configurations with Debug Vulkan
validation enabled. Application-free builds pass **31/31** without the optional
movie decoder and **32/32** with it; final affected project/performance cases
pass **2/2 each**. Separate storage tests forcibly terminate writer processes
at 24 publication boundaries. A real 16 MiB original texture package passes.

The fresh private 383-file archive passes extracted hash/notice, art CLI and
application GPU smoke checks. It is not a published beta. Final performance
uses the actual filesystem transaction API, with zero asset hashes for an
unchanged autosave and eight retained generations. See the
[measured verification](docs/Milestone25Verification.md),
[implementation/source report](docs/Milestone25ImplementationReport.md),
[67-criterion matrix](compatibility/remaster-project-m25-acceptance.json),
[capability boundaries](docs/RemasterProjectCapabilities.md) and
[project guide](docs/RemasterProjects.md).

Pinned ares v148, SameBoy 1.0.5, all existing license texts and the previous
private evidence/saves remain unchanged. N64 and retail/disc PS1 production
save/load remain disabled; the existing exact owned-EXE exception is unchanged.
Project recovery never restores emulator execution. Resource/configuration
validation and authored media previews do not qualify unverified retail gameplay,
reconstruction coverage, music/dialogue/FMV detection or hidden state equivalence.
The audit below is preserved as the historical pre-M25 baseline.

# Post-Milestone 24 — Feature completeness audit

November 22, 2026. **Audit only; no feature implementation or emulator/dependency
change.** The working renderer/reconstruction framework and scoped milestone
acceptance do not yet constitute a complete end-user remaster project/package
product. See the [prioritized gap report](docs/PostMilestone24FeatureAudit.md),
[98-feature inventory](docs/PostMilestone24FeatureInventory.md),
[milestone acceptance review](docs/PostMilestone24AcceptanceAudit.md) and
[machine-readable findings](compatibility/post-m24-feature-audit.json).

Source/API and retained-evidence review identifies 39 scoped verified features,
26 partial features, 25 missing features, six implemented but unverified entries,
one confirmed upstream limitation and one policy-only/not-applicable entry.
These counts are audit granularity, not a weighted completion percentage.
The review covers 1,136 supplied success/accepted-goal/investigation entries and
58 separate critical-test groups. The unavailable original full M15 feature
specification is not invented; its supplied recovery/accepted-goal audit is used.

Verified gaps: bounded single-visual profile exchange is not a full remaster pack
or installed-pack/conflict manager; F9 decoder checkpoints/manual revisions are
not global undo, project autosave or unsaved-project recovery; recordings and
volatile graphics history are not self-contained offline scenes; readiness/asset
registries do not provide complete game-wide remaster coverage. Runtime input
remaps are not persistent device/port profiles. Desktop cartridge-file persistence
is wired for SNES/N64, while PS1 cards/disc changes and other backend file workflows
remain integration gaps. The in-process pipeline cache has no disk persistence.
CRT and HDR monitor output are absent; existing float intermediates/scaling are
separate working features. General screenshot/video/photo workflows, product
localization/accessibility and crash-report bundles remain partial or missing.
The release executable allowlist omits the built M24 `mrr_art_batch.exe`; it is
recorded as a gap and is not fixed or packaged during this audit.

Existing focused Release checks pass **18/18 (22.58 s)**. All 1,036 M24 baseline
source files matched before the audit; native DLL identity is unchanged. Retained
M24 full Release/Debug 106/106, GPU/native and retail evidence is reviewed rather
than presented as new audit execution. No new physical-controller, HDR-display,
assistive-user, whole-game, long-session or remote-CI qualification is claimed.

Production N64 and retail/disc PS1 save/load restrictions remain unchanged. The
existing limited owned PS1 executable exception retains its M23.7 CPU-continuation
qualification caveat. Missing cards, disc swapping, save files, formats or ports
are not automatically labeled upstream defects. Only the specifically confirmed
pinned PS1 resume issue is labeled upstream in the feature inventory. No core
repair, serializer change, new emulator, game patch or dependency upgrade occurs.

Milestones 25–29 are recommendations, not started work: 25 project safety/full
packages; 26 progress/input/preflight integration; 27 offline captures/coverage/
comparison; 28 startup/cache/display/capture presentation; 29 accessibility,
localization, diagnostics and actual shipping-target qualification. Historical
milestone evidence below remains preserved with its original scope.

# Milestone 24 — Texture enhancement and art direction

Implemented and verified within the supported formats and recorded scenarios.
The [implementation report](docs/Milestone24ImplementationReport.md),
[completion audit](docs/Milestone24CompletionAudit.md),
[acceptance matrix](compatibility/art-direction-m24-acceptance.json) and
[per-system table](docs/ArtDirectionCapabilities.md) distinguish actual enhancement
from unavailable retail mappings and optional formats.

The existing profile/renderer pipeline now supports deterministic local resizing,
Scale2x, palettes/dithering, alpha/color cleanup, normal/height/ORM/emissive
candidates, contextual art profiles and explicit movie-only GPU grading.
The five-tab workspace adds asynchronous preview, analysis/approval/correction,
before/after, safe export/reload and rollback. Original images, sprite logical
sizes/anchors, native output and emulator authority are preserved.

Baseline Release passes **99/99 (331.72 s)**. Full implemented Release passes
**106/106 (356.76 s)** and full Debug **106/106 (959.21 s)**, with 46 GPU tests and
21 state tests per suite. Application-free builds pass **28/28 (20.35 s)** without
movie decoding and **29/29 (18.60 s)** with it. Final GPU reporting additions pass
affected Debug validation separately. No Vulkan validation errors are reported in
these suites. A separate Debug Ridge retail check also passes with validation;
its first attempt's local ReShade loader failure is retained, followed by the
same implicit-overlay isolation used by CTest. No emulator repair was involved.

Three owned native art scenarios each run 180 measured uninterrupted frames and
216 frozen full-selected-RAM/native-video/published-PCM/frame comparisons across
seven styles. The owned movie uses normal boot/Start and source time. Six rendering
arrangements, six material categories, five workspace tabs, material export/reload
rendering identity, palette correctness and actual consistency correction/rollback
are exercised. These results do not qualify hidden hardware state or restoration.

Eight existing retail runs execute **19,298 frames / 440 frozen comparisons** with
zero state operations. The existing Ridge title model uses its original authored
checker enhanced from 16x16 to 64x64 in eight comparisons; Release and Debug retain
closed retail state gates. Seven other prefixes preserve unchanged Original output
where verified enhancement mappings are unavailable. Those are integration
limitations, not blocked games or newly diagnosed emulator errors.

The 28-job owned benchmark takes **2299.61 ms** initially and **101.98 ms** with all
28 cache hits; it writes 68,289,016 output bytes without changing its source.
GPU/CPU rule, upload, grading and resource samples are recorded with scope limits
in the report. No universal quality, speedup, leak freedom or recovered physical
material accuracy is claimed.

All changes are scope A (renderer/presentation/authoring). The pinned v148 native
library, upstream cores/overlays, dependency versions, licenses/notices, old
profiles/media and M23.7 evidence are unchanged. Six prior battery files and four
standalone states match their recorded hashes; the baseline source checkpoint is
retained. N64 and retail PS1 production save/load restrictions remain authoritative;
the limited existing owned PS1 executable gate is unchanged. Generated commercial
data/private profiles remain local. No public beta/release packaging is initiated.

# Milestone 23.7 — Save-state divergence analysis

**Keep pinned ares v148 and all production restrictions.** No core source, game,
firmware, dependency version, profile or capability gate changes. The
[root-cause report](docs/Milestone23-7RootCauseAnalysis.md),
[boundary results](docs/Milestone23-7MeasuredResults.md) and
[scalar evidence](compatibility/save-state-root-cause-m237.json) distinguish actual
CPU/device phase differences, graphics failures and unverified gameplay impact.

Matched standalone diagnostics compile official sources without project hooks.
The six original scenarios are tested at three frontend save boundaries, with
genuine shared v148 states used for corrected cross-frontend comparisons. The
matrix and refinements execute 80 diagnostic processes, 240 measured load cycles
and 6,564 continued run calls; unmatched configurations and unavailable baselines
are explicitly excluded from qualifications. Original M23.6 evidence stays intact.

Pinned PS1 source tracing identifies a CPU resume-phase mismatch from the first
instruction: saved pending cycles reappear on restored execution while reference
execution has cleared them. FFVII/fixture trace controls match; Ridge tracing is
inconclusive, with an independently reproduced untraced failure. Disc differences
can appear later. Owned PS1 RAM/telemetry/video can match despite CPU timing
differences; this does not establish complete hardware or retail gameplay support.

Pinned owned N64 and Ocarina retain sampled CPU/RAM continuation while usable video
fails. Mario has boundary-dependent strict RAM and video differences without
established gameplay impact. Existing command capture narrows the owned graphics
failure downstream of matching subsequent RDP submissions. External ParaLLEl
state is absent from the payload; exact pending GPU state remains unavailable.

A separate official development revision `3246d77419ff926d144ff1b501181f62f1c4183f`
improves the sampled initial retail PS1 instruction/CPU prefix but still fails
continued restoration. N64 retail presentation is not qualified. Both newer owned
fixtures lack their committed telemetry baseline and cannot establish improvement.
No candidate replaces the product pin or receives production save-state enablement.

Full unchanged pinned Release passes **99/99, 306.44 s**, including 41 GPU tests
and 21 state tests with existing Khronos/synchronization validation requested and
no reported Vulkan validation errors. Scope checks verify 40 unchanged integration
files, 24 unchanged overlays, 3,633 unchanged ares files and 637 unchanged SameBoy
files. Diagnostic builds and private states/captures remain local; existing source,
state and regression checkpoints are preserved. No new full Debug run is claimed.

# Milestone 23.6 — Save-state failure classification and integration

The investigation is complete within the permitted integration scope.
[Analysis](docs/Milestone23-6Investigation.md),
[capability matrix](docs/SaveStateCapabilityMatrix.md) and
[per-cycle results](docs/Milestone23-6MeasuredResults.md) distinguish native API
success, immediate RAM restoration, continuation and presentation. N64 and PS1
disc production states remain gated; neither is claimed repaired. Untested
content, firmware and initial private battery-file configurations are
`NOT_YET_VERIFIED`, rather than definitively unsupported.

The adapter now observes fresh CPU snapshots independently of video and retains
actual restored video through missing publications. Owned accelerated N64 and
the tested Ocarina setup have matching measured RAM continuation with failed
video; Mario has actual full-RAM/video differences. The two PS1 discs have actual
RAM continuation differences. All save/load APIs and immediate RAM checks pass
in 16 raw configurations, 96 continuation cycles and 28,800 resumed calls across
same/fresh processes and graphics observation on/off. Software N64 repeats black/
garbled baseline output: its pinned RDP drawing handlers are stubs. It is not a
playable fallback. Retail checkpoints are boot/title/introductory sequences;
retail gameplay, geometry, characters, HUD and cinematic semantics are unverified.

The November 22 retry completed native standalone v148 save/load and full-RAM
comparisons without our bridge/hooks. Immediate RAM matches in all three cases.
Mario differs by 37,049 bytes and FFVII by 5 after one native Frame Advance;
Ridge matches all RAM at a three-command endpoint. These reproduce a standalone
continuation limitation for Mario/FFVII, without identifying a CPU/gameplay defect
or confirming an upstream bug. The different short intervals, checkpoints,
inputs and PS1 default private card do not settle exact longer integration/video
failure causes. Repeated/restart standalone comparisons remain unverified.
[Separate standalone evidence](compatibility/save-state-standalone-m236.json)
preserves the original integration matrix and production gates. Published
upstream history is recorded separately.
No emulator source, hardware behavior, serializer algorithm, original program,
dependency revision or existing license is changed. Original N64/experimental PS1
and existing working save-state support remain available. The own integration
ABI is now 2 at the same ares pin; older SDKs/states and matching builds are
preserved, with strict build compatibility retained.

Final Release passes **99/99 (298.71 s)**, including 41 GPU tests. Affected Debug
passes **72/72 (637.01 s)**, including 34 GPU tests. After recovery review, final
Debug state/scope passes **22/22 (51.88 s)**, including all five genuine Vulkan
state scenarios and the new real native rejection/quarantine/backup-recovery
test. An introduced capability-guard regression was caught before delivery;
its isolated failing/passing comparison uses the same native DLL and unedited
owned states. Full Release and final Debug state tests include the correction.
Khronos/synchronization validation logs report no VUID/validation errors.
All four retail application capability gates pass; native byte comparisons are
not relaxed. This is not a full 99-test Debug run.

The complete 959-file starting source checkpoint, previous SDK and failed
evidence remain preserved. Scope checks verify 3,633 unchanged ares source files,
637 unchanged SameBoy files and all 24 unchanged observation overlays. All six
prior private saves retain their hashes; native states stay outside source
checkouts and private captures/binaries are not published. No Milestone 24 work,
core upgrade or upstream submission is included. Earlier sections are historical.

# Milestone 23.5 — Native save states

Milestone 23.5 adds [native save/load states](docs/SaveStates.md), Quick Save/Load,
private numbered slots, strict compatibility checks and presentation restoration.
F2 saves, F3 loads and F4 opens the Save States panel. Full Release passes 97/97;
full Debug records one intermittent arena smoke failure (96/97), followed by
three unchanged arena passes and final affected checks at 9/9 in each build.
[Measured report](docs/Milestone23-5ImplementationReport.md) /
[28-criterion audit](docs/Milestone23-5CompletionAudit.md). SameBoy DMG/CGB and pinned
ares NES/Famicom, SMS/Mark III, Genesis/Mega Drive, SNES/Super Famicom, GBA and owned
PS1 executables have genuine native round-trip tests. N64 and PS1 disc states are
**disabled after failed continuation qualification**; original emulation remains
available. See the [per-system audit](docs/SaveStateCapabilityAudit.md).

Saved states stay private outside the source tree and separate from battery saves.
Loading invalidates tracking, camera, HUD, animation, audio, cinematics and transient
environment effects before rebuilding from actual observations. Native PCM/video
continuation limits are measured separately; full hidden-state or raw audio
identity is not promised. Bounded checkpoint history is experimental, not smooth
continuous rewind. Emulator revisions, hardware implementations, serializer
algorithms and existing licenses are unchanged. Earlier milestone statements and
counts below are preserved historical checkpoints superseded by this feature.

# Milestone 23 — Environmental presentation and scoped acceptance

November 21, 2026 local development date (final checks continue into November 22 UTC). The environment framework is implemented through the existing renderer, mixer, scene reconstruction and authoring interfaces. It includes exact-bound confidence/rules, source-time transitions, water/underwater, sky/clouds, weather/wind, foliage, bounded source-event ground decals and selected material/lighting/audio treatment. [Measured report](docs/Milestone23ImplementationReport.md) / [63-row and critical A–F audit](docs/Milestone23CompletionAudit.md) / [authoring](docs/EnvironmentProfiles.md).

Final Release passes **78/78 (262.96 s)** and full Debug **78/78 (954.39 s)**, including 36 GPU tests each. Debug Khronos/synchronization validation reports no VUID/validation errors. App-free Release passes **26/26** without decoding and **27/27** with it, after a narrow single-configuration decoder DLL staging correction. The unchanged owned N64 game qualifies 480 frames with complete exposed 4 MiB RDRAM, published native RGBA/PCM and frame comparisons; twelve reload cycles retain counted resource stability and unload safely. Its water/climate regions remain authored. Seven retail cases pass 16,898 native frames, 16,280 available full-RAM comparisons, 618 explicitly unavailable reads and 128 Original/fallback/neutral-underlay/rain/restoration image sets. No retail world/water/weather/camera semantics are promoted. Package details belong in the report.

Critical acceptance remains conditional: A uses authored pool/underwater presentation over verified native positions, D cannot exercise unavailable native save/load-state/rewind, and F lacks verified retail world/environment mappings. Generation/backward-frame policy tests do not constitute native restoration. Environment-only reflection, screen-color distortion and distance/height haze retain their documented limits. No emulator core/adapter/overlay, original game/fixture, dependency pin or existing license change is made. Private content and prior evidence remain local. Earlier milestone results below are historical checkpoints.

The 356-entry local release passes all manifest/native-library/notice/matching-decoder-source/privacy checks and seven extracted profile/native/cinematic/environment smokes. The final Release binary repeats all seven private retail cases successfully. A raw-hash source checkpoint preserves all 901 baseline paths plus 36 new files; 27 existing files change within presentation/integration/documentation scope. All six prior private save payloads retain their hashes. Nothing is uploaded or published.

# Milestone 22 — Cinematic presentation

Final frozen-source Release passes **74/74 (273.33 s; 34 GPU tests)**. Final affected Debug passes **8/8 (223.41 s)** with Khronos/synchronization validation; a prior affected Debug run passes 17/17. The broader Debug checkpoint passes 73/74 with its single software-readiness test subsequently corrected and verified. Final app-free suites pass 20/20 without decoding and 25/25 with it. No observed Vulkan validation errors; native restoration and retail cinematic semantics remain unavailable.

November 21, 2026. The independent movie/camera/dialogue layer is implemented. The [55-criterion audit](docs/Milestone22CompletionAudit.md) separates owned native acceptance from unavailable native restoration and unverified retail semantics. [Guide](docs/CinematicPresentation.md) / [measured report](docs/Milestone22ImplementationReport.md) / [original source contracts](docs/CinematicHomebrew.md).

The separate NES sequence drives a 720p VP8/Vorbis replacement, two source-ID dialogue/portrait states, natural end and original B skips. The separate N64 script drives submitted geometry, skeletal/directional-sprite characters, authored source-tracking cameras, existing lighting and a looping external M21 audio bed. Missing/corrupt media retains pixel-identical original output and native PCM; original game progression and held-frame RAM/video/audio/frame comparisons are checked. Native save-state/rewind acceptance D is unavailable. Seven local retail configurations execute 16,898 steps with Original fallback and 16,280 available full-RAM comparisons; no verified retail cinematic mapping is promoted. Decoder-only app-free tests pass 25/25, and SDK-off app-free tests pass 20/20. Final production/Debug qualification totals are recorded in the report.

Only the new independent optional FFmpeg 8.0.3 shared LGPL subset is added. Existing emulator/SDK/adapter/old-fixture/dependency/license identities stay unchanged. A newly introduced desktop stack overflow was identified with a Windows debugger and fixed by moving the 256 KiB cinematic editor buffer to the heap, with a compile-time session-size guard; all four affected PS1 presentation recovery tests pass. This integration fix changes no emulator behavior. Earlier baseline PS1 startup-video uncertainty and failed checkpoints remain preserved.

# Milestone 21 — audio presentation and qualified original demonstrations

November 21, 2026. Implemented within the [57-criterion evidence audit](docs/Milestone21CompletionAudit.md), with explicit unavailable native capabilities. [Guide](docs/AudioRemastering.md) / [measured implementation report](docs/Milestone21ImplementationReport.md) / [source-owned audio demo](docs/AudioHomebrew.md).

The existing desktop now uses independent original/music/effects/ambience/interface/master buses, bounded WAV/FLAC/Vorbis streams, intro/loop/outro and crossfades, verified event-driven replacement, world/screen/camera spatial sources, camera/player/fixed listeners and optional filters. Version-1 exact-bound profiles, safe asynchronous activation, private Save As, structured authoring and isolated paused UI previews extend the existing workflow. Candidate waveform features stay unverified and may be saved privately without PCM.

Final production Release **69/69 (237.65 s, 32 GPU tests)**, headless Debug **19/19 (99.13 s)** and affected Debug audio/native/schema/UI **5/5 (42.48 s)** pass. The earlier complete M21 Debug checkpoint passed **69/69 (706.77 s)** before listener/coordinate/preview expansion; it is not mislabeled as a rerun of the final source. Both production configurations and that earlier Debug checkpoint have no observed VUID/validation errors. Original AU21 executes 1,200 normal-input frames with four music states and all five effect counters; existing N64 spatial qualification executes 480 steps/463 decoded frames and preserves its compared packet/video/PCM/frame scope. Actual output checks pass on five mono/stereo/six-channel devices; disconnect is simulated, not physically unplugged.

Critical A/C/D pass on the named original content. Native B is unsupported (mixed PCM only), E is unavailable (no native save-state/rewind API), and F remains PCM/manual-preview qualification rather than verified retail event replacement. Full replacement explicitly mutes all original sounds; Original is default and unsupported selective requests retain it. No renderer result grants authority over native hardware, audio timing, gameplay or initialization. No core, adapter, overlay, existing fixture, dependency revision or existing license is changed for M21. New decoder additions have pinned MIT-0/MIT notices; owned recordings and a separate owned NES program supply public content.

Final local audio qualification passes **15/15** (27,698 native steps), including Super Metroid, Mario 64 and Ocarina of Time. Ten-minute 106 MB WAV streaming uses 308,896 bytes of playback storage; Vorbis plus 30 seconds of actual-device output at 32 voices has zero measured starvation/failures/queue drops, with a 0.2126 ms p95 mixer block. These are bounded short measurements; native semantic retail mappings and acoustic latency remain unverified. Detailed scopes and limitations are recorded in the implementation report. All six prior private save payloads retain their baseline hashes. A fresh 309-entry local release verifies notices, owned asset/SDK identities and privacy exclusions; no package or commercial data is uploaded. Earlier milestones and recorded replay/load failures below remain preserved historical evidence; current loader fixes and current tests are described in their own reports.

# Milestone 20 — Enhanced 2D and source-driven HD UI

November 21, 2026. Implemented and verified within the [55-criterion audit](docs/Milestone20CompletionAudit.md), with explicit conditional native save-state acceptance and unavailable retail UI semantics. [Guide](docs/Enhanced2DPresentation.md) / [complete measured report](docs/Milestone20ImplementationReport.md).

Independent logical/visual/texture dimensions, oversized variable-frame anchors, visual culling, explicit clipping/layers, verified composite suppression, full-resolution HUD/menu/dialogue/portrait/text, source-state synchronization and safe whole-native fallback extend the existing renderer. Original bitmap fonts provide bounded UTF-8 metrics/layout/fallback; unsupported glyphs or complex shaping preserve native output. Version 2 profiles, production layout/artwork previews and protected Save As extend authoring. Single-image mipmaps are optional; packed atlas minification remains explicitly bounded.

Final complete Release **63/63 (189.84 s)** and Debug **63/63 (659.52 s)** include 30 GPU tests each; final app-free Release is **18/18 (12.78 s)**. The final affected Release subset passes 7/7 after resource-report/schema consistency updates. Debug Khronos/synchronization validation reports zero VUID/validation errors. All 77 protected baseline source/dependency/license identities and pinned native DLLs are unchanged. A pre-M20 intermittent PS1 startup-video comparison failure and three strict passing isolated reruns remain recorded; current passing tests do not erase uncertainty.

The original UI20 native run executes 400 presentations/396 decoded frames, eight profile switches and 400 frozen comparisons of all exposed 2048-byte CPU RAM, native RGBA and frame count. It observes native health 3/2/1, ammunition 9/8, menu selections, all three dialogue strings and inventory. Sixteen-component player/boss groups become single oversized actors while unrelated components remain visible. Native 32x23 hitboxes, enemy patrol and gameplay remain source-owned. The boss contact pose is authored from the native damage counter; native attack-animation phase is not claimed. Reset/frozen rendering and byte-identical semantic-off native GPU fallback pass. Current backend interfaces expose no native save/load state API, so acceptance G is unavailable rather than simulated.

Three matched normal Release processes at each original workload scale preserve every pixel digest and have zero CPU/GPU stage-median or application-resource regression flags. Three FIFO render-call variance flags remain visible. Dynamic UI stress reaches 1027 glyphs/1029 quads in two draws, with no texture uploads/growth and a bounded 63-layout/64698-glyph cache. This is short measured UI coverage, not a multi-hour stability or universal FPS claim.

Twelve exact retail prefixes yield eight passes, one retained DKC replay divergence (1801) and three existing load blocks. Ridge Racer's earlier divergence (2073) does not reproduce this time; no emulator fix or comparison relaxation is claimed. Existing SMB source/scene (1288 steps) and Ridge title-model/material (4800 steps) checks pass within earlier scope. A separate unavailable-SMB-UI scenario passes 1288 steps and its latest native/fallback viewport images match byte for byte. No semantic retail HUD, dialogue, native character phase or full-game reconstruction is promoted.

Original art/fonts, ten profiles and NES CHR regenerate byte for byte. A fresh 279-entry local release archive passes independent notices/digests/privacy checks, validates all nine new visuals and passes extracted UI/profile/N64/PS1 smokes. No dependency, existing license or notice changes, emulator fixes, commercial-data publication or uploads occur. Source checkpoints and all M1–19 evidence remain preserved. Earlier sections below are historical checkpoints.

# Development status

## Milestone 19 measured performance — November 21, 2026

Final Release passes **59/59 (175.46 s)** and Debug **59/59 (616.89 s)**, including 28 GPU-labelled tests each. App-free mock-only Release passes **17/17 (11.47 s)**. Debug Khronos/synchronization validation reports no VUID/validation errors. The source/archive gate preserves 24 integration entries/24 overlays, 3,633 ares/637 SameBoy upstream files and all 77 protected core/dependency/license files. Native DLL hashes are unchanged.

Scoped baseline/final Release and final Debug windowed recipes pass 1,288 SMB steps and 4,800 Ridge title-model/material steps each. SMB supplies display/scene references without completed GPU timing samples; Ridge supplies actual GPU timing, with Release median .017312→.017920 ms (no speedup claim). Scoped Debug logs report no validation errors. A fresh 253-entry local release passes manifest/license/notice/native-hash/privacy inspection and extracted profile/N64-character/PS1-character GPU smokes. The final source checkpoint preserves all baseline files. No archive is uploaded or published.

F12 adds bounded CPU/GPU/pass distributions, queue/publication-age diagnostics, process/application-resource counters and local report inspection/export. Rational source scheduling executes at most four steps per update, retaining up to 250 ms wall debt without skipping executed native frames or events. Immutable geometry publications reuse prepared instances; consecutive compatible meshes share per-frame descriptors/state and indexed instanced calls; character tracks reuse joint globals; sprite identity lookup is linear per frame. One bounded CPU worker prepares profiles, with context-checked transactional GPU commit on the application thread. [Architecture](docs/PerformanceArchitecture.md) / [measured report](docs/Milestone19ImplementationReport.md) / [61-row audit](docs/Milestone19CompletionAudit.md).

Three matched normal Release runs at each scale show 4,096-instance CPU recording 1.1973→.2198 ms, 512-character update .8220→.6272 ms and 2,048-sprite update 6.0071→1.0083 ms. Camera-only immutable update .8176→.0009 ms; 104-view hashing 112,206,848→1,078,912 B. GPU results are mixed, with roughly nine-microsecond static/sprite increases at the larger scale. The two retained flags are increased FIFO-containing sprite render-call time after faster CPU update and an unexplained mock-2D variance outlier. No universal FPS/GPU speedup or physical-latency improvement is claimed.

Corrected actual replacement runs last 180.9088775 s N64 / 60.5740941 s PS1, with 15,669/5,739 replacement presentations and 523/217 frozen full-exposed-RAM/native-RGBA/frame checks (4,194,304/2,097,152 B per check). They exercise ordinary scripted controls, pause/step, 131/55 profile changes, reset/reload, resize and supported fullscreen transitions. Backlog remains below one source frame in these runs, discarded wall time zero. Own GPU resource maps remain bounded. Process working set/commit rises and attribution is unisolated; multi-hour and process-wide leak freedom remain unverified. Earlier accidental original-video runs remain excluded from replacement acceptance.

The same twelve exact local retail recipes on baseline/final yield seven passed prefixes, Ridge Racer and Donkey Kong Country replay divergences at the same first frames (2,073/1,801), and both retail N64 selections plus Super Metroid blocked at load. Suspected native/integration limitations are documented with uncertainty and instrumentation-off results unavailable, never repaired or bypassed. Scoped retail GPU results are reported separately. No unavailable retail character/world/animation semantics are promoted. Pinned cores, adapters, overlays, versions and existing licenses/notices remain unchanged; all game/firmware/private evidence stays local. Earlier milestones below retain their historical totals.

## Milestone 18 character pipeline — November 20, 2026

Final Release passes **54/54 (159.38 s)** and Debug **54/54 (471.20 s)**, including 25 GPU-labelled tests each. App-free mock-only Release passes **15/15 (12.08 s)**. Debug Vulkan/synchronization validation and the two actual retail Vulkan regression logs contain zero reported validation errors. The final baking tool reproduces all fifteen public atlas export files byte for byte. A fresh 253-entry release archive passes independent manifest, notice, license, native-DLL and privacy checks; its extracted tools validate all nine character profiles, regenerate the atlases and pass three profile/N64/PS1 GPU smokes. No package is uploaded or published.

Bounded skeletal glTF/GLB import, quaternion/TRS sampling, CPU reference and Vulkan visible/shadow skinning, snapshot-driven playback/blending, compatible-rig retargeting, protected root motion, named-joint attachments and verified per-instance suppression extend the existing presentation architecture. Meshes and directional sprites share character timelines, accepted event IDs, phase, scale and facing. Original asymmetric-rig baking preserves the asset origin, with deterministic 4/8/16-direction atlases, PNG/RGBA round-trip, retro palettes and an immutable settings/source cache. Existing F10 authoring, profile schema, transactional activation and safe community package machinery are extended. Nine original profiles join the 74-profile catalog. [Guide](docs/CharacterPresentation.md) / [measured report](docs/Milestone18ImplementationReport.md) / [65-criterion audit](docs/Milestone18CompletionAudit.md).

Native N64 and PS1 original demonstrations each execute 144 input steps after normal reset/warmup: 106 skeletal and 74 baked presentations, with 198 frozen RAM/video/frame-count comparisons and zero root/feet anchor error. All 4,194,304 exposed N64 RAM bytes and 2,097,152 exposed PS1 CPU RAM bytes are preserved in those comparisons. Configured visual one-shot holds deliberately outlast short source hit flags; raw state/clip matches and holds are reported separately, with locally timed animation explicitly distinguished from observed source phase. Four GPU attack poses match the CPU reference at the documented image threshold. Retarget preview, attachments, profile round-trip, occlusion and ground shadows pass on original assets.

Exact commercial regressions pass 1,288 SMB headless steps, 644 SMB Debug Vulkan steps and 2,400 Ridge Racer Debug Vulkan steps. These qualify only existing selected display/scene and title-model evidence. Retail character identity plus clip/phase ground truth remains unavailable, so acceptance E is conditional. Crash 2's earlier replay divergence and all prior evidence remain preserved. No emulator, adapter, decoder, original game or dependency/license changes were made; PS1 remains experimental. Public release data uses the explicit allowlist and contains original character assets only. Known limits include one skin/scene, four influences, LINEAR/STEP animation, rule-based retargeting, opaque factor/vertex-color skeletal baking, and high-DPI F10 preview ergonomics. Earlier milestones below retain their historical test totals.

## Milestone 17 verified implementation — November 20, 2026

The profile workbench now inventories real catalog/profile evidence, reports six-mode required/optional readiness, generates inactive standalone drafts from bounded immutable observations, preserves candidate provenance and applies seven address-free template types with conflict/applicability checks. F9 adds a resumable six-stage wizard, current read-only preview, protected Save As and validated immutable private revisions; F11 exposes readiness and bounded batch analysis. Offline community packages validate paths, assets, dependency closure, rights metadata and scoped external quality claims before isolated no-replace import. Private history requires no redistribution assertion. [Guide](docs/ProfileWorkbench.md) / [implementation and measurements](docs/Milestone17ImplementationReport.md) / [53-criterion audit](docs/Milestone17CompletionAudit.md).

The configured library rescan retains 9,056 hashed files. Inventory contains 8,323 records in 66 shards, including historical configurations: 26 have test evidence and 18 draft rows cover nine unique selected content identities. Twelve actual commercial revisions were attempted; nine execute 962 frames each and generate inactive drafts, while both retail N64 selections and Super Metroid remain blocked at frame zero. Exact resume reuses all nine successful drafts and retries the three blocks. There are zero automatically verified semantic mappings or new commercial replacement claims. The opt-in SMB display profile adds one scoped scene selector: six frozen held-out checkpoints pass in 644-frame headless and Vulkan scenarios. Other scenes/transitions, native entity/world/camera/animation and whole-game remaster readiness remain unverified. Public metadata preserves historical evidence and adds nine actually executed native configurations (80→89 records).

Original NES/SMS/N64/PS1 fixtures pass full authoring, template reuse, mesh/directional-sprite presentation, suppression, package export/clean import/native activation and invalid-update recovery. Manual native NES F9 save/resume/preview/export/Save As/private history passes in an isolated root; its verified test program is explicitly seeded from existing native acceptance rather than described as new discovery. Optional actual RAM Discovery Studio interchange passes both renderer tests and its own existing filtered test; Profile Studio remains unavailable and unverified.

Final combined **Debug 48/48 (313.53 s)** and **Release 48/48 (136.78 s)** pass, including 23 GPU-labelled tests each. App-free mock-only Release passes **12/12 (8.72 s)**. Debug Vulkan/synchronization validation is enabled; captured output has no VUID or validation errors. Two actual native exported packages pass independent schema checks; existing compatibility QA passes six schemas, 70 public documents and 14 negative mutations. Measured nine-game analysis median is 33.167 ms, draft generation 21.197 ms; the complete bounded batch takes 67.079 s and matched resume 9.397 s. Original fixture lookup/save/activation/bake costs and payload bytes are recorded without invented productivity or RSS gains.

No emulator/adapter/overlay changes, new cores, dependency upgrades, game/firmware edits or license changes were made for M17. The gate preserves 24 integration entries/24 overlays and 3,633 ares/637 SameBoy pristine upstream files. The M16-qualified native SDK and all earlier failure evidence remain preserved; PS1 stays experimental. Private/generated data remains local and ignored. The final source archive is verified locally, with no upload, commit or release implied. Remaining limits include retail semantics, safe packaging of additional asset formats, long Windows output paths and the need for independent gameplay references. Earlier milestones below are historical checkpoints, not current test totals.

The PS1 continuation now qualifies actual Ridge Racer title geometry, a model-frame camera and original material replacement. Strict repeat passes 4,328 frames; two Release Vulkan cases and one Debug/validation case pass 2,400 frames each. All 12 held-out native silhouette edges are within two pixels. Primary Release passes 44/44; full isolated Debug passes 43/43, followed by final activation and six primary Debug checks. App-free native passes 24/24 and mock-only 9/9, each with an additional passing model-profile test. Both primary configurations now use the qualified observation SDK, with prior binaries/cache retained. [Results](docs/Milestone16Ps1ModelResults.md) / [full requirement audit](docs/Milestone16CompletionAudit.md) / [integration and retained native limits](docs/Milestone16Ps1SourceReview.md). No emulator repair or dependency upgrade was made.

## Milestone 16 measured implementation and scoped acceptance — November 20, 2026

The bounded campaign attempts twelve exact commercial revisions across six primary systems. Eight initial native scenarios pass; two retail N64 cases and Super Metroid are blocked. Donkey Kong Country initially diverges, then capture-disabled and captured reruns pass; its cause remains unknown. Nine tracked renderer/analysis defects are corrected, with explicit reference-availability checks and replacement decisions. [Implementation/acceptance report](docs/Milestone16ImplementationReport.md) / [campaign](docs/Milestone16Campaign.md) / [backlog](docs/Milestone16DefectBacklog.json).

On copied source observations from six NES/GBA/Genesis games, order-dependent numeric IDs fall 8,127→0. After excluding harmless renumbering, the pre-M16 policy produces 4,681 continuity differences versus zero in production; held-out walking/jumping sequences add 500→0. All eight final native/capture comparisons preserve 14,510 recorded frames' inputs, selected RAM and native pixels. These are source-candidate continuity invariants, not semantic precision/recall. The six independent held-out screen references retain .822917 mean best-box IoU and 6/6 coverage at .5, with semantic selection still unverified.

An exact-ROM experimental SMB profile adds bounded prior copied-memory association: selected display-point maximum error improves 3.605551→1 pixel on six calibration frames, and a separate frozen six-frame sequence measures maximum 1.414214 pixels. Both corrected 644-frame scenarios pass twice; the separate profile native/capture experiment preserves all 644 compared input/frame, selected-RAM and native-video observations. Coordinates, camera/depth conventions and alias identity are explicit; native ownership, full scene and animation remain unverified. The default verified profile library is unchanged.

Final Debug/Release suites each pass **42/42** (262.75/109.24 seconds); app-free native **24/24** (48.75 seconds), mock-only **9/9** (22.77 seconds). Debug Vulkan/synchronization validation runs with no reported VUID/validation errors. Strict profile/compatibility schemas and continuity/source gates pass. Native archive/source checks preserve all 3,633 ares and 637 SameBoy files, 24 reviewed integration entries and 24 overlays. No core, firmware, game binary or dependency revision changed. One earlier broad Debug PS1 native comparison mismatch and its three successful isolated reruns remain documented without comparison relaxation. A separate renderer tracking-gap failure was corrected by distinguishing unavailable observations from a decoded empty scene. Those totals describe the earlier checkpoint. The continuation qualifies selected retail model/material presentation as detailed above; general commercial entity/world and animation-clip recovery remain unverified. Whole-game compatibility is not certified.

## PS1 backend restored on November 20, 2026

The user requested a replacement within the current license, with ares restored if none was suitable. The [review](docs/PS1CoreReview.md) found MIT candidates but no qualified replacement for the existing integration. Pinned ares v148 remains the active experimental PS1 backend. The runtime and library-discovery path were already enabled; the blanket wait for another emulator is now lifted for integration, read-only extraction, renderer/reconstruction work and local compatibility qualification. Emulator repairs and forced state remain prohibited. Crash 2's recorded replay failure remains unqualified. Existing Debug PS1/library/scope regressions pass **7/7**, compatibility schema checks pass, and the observation gate verifies 24 integration files and 24 overlays.

## Milestone 15 renderer goal verified on November 19, 2026

Initial Crash 2 investigation reproduced M14's replay failure and cross-checked official ares compatibility: PS1 is experimental; Crash 2 USA is listed Completable/Unverified on v134, with a closed graphics issue. That is not a guarantee of exact replay behavior in our v148 integration. The checked failing native frame differed in 24 right-edge pixels rather than showing a different attract screen.

Scope recovery is complete: checkpoint `aca2a23` preserves prior work, root `AGENTS.md` permanently excludes emulator hardware repairs, and the reviewed source/overlay inventory guards observation boundaries. The forced PS1 initial-state and CD timing experiments were already withdrawn before checkpoint; unchanged upstream revisions were rebuilt into a separately identified observation-only SDK. Historical binaries/evidence remain local and unqualified for reuse. [Audit, classifications and completion report](docs/Milestone15ScopeAudit.md) / [Initial investigation and upstream sources](docs/Milestone15Investigation.md).

Final combined Debug and Release suites each pass **40/40**, app-free native **22/22**, mock-only **7/7**. SameBoy/all ares 2D families and existing N64/PS1 fixtures have qualified graphics-on/off coverage; randomized unused RAM is preserved and explicitly excluded from full-state equality claims. Debug Vulkan validation, extraction, reconstruction, assets and prior-milestone regressions pass. Schema/scope/reference negative checks pass. [Requirement-by-requirement completion audit](docs/Milestone15CompletionAudit.md).

The preserved complete-sprite descriptor correction measured **7,521 → 0** mismatches on original SMB3 inputs, **8,091 → 0** on held-out inputs and **433 → 0** on the second NES game. Final runs separately account for proven-transparent omissions and retain zero corrected mismatches/unavailable/filter errors, with native-control/capture observations equal over **864 / 894 / 444** frames. These are source-index measurements, not verified semantic identities or commercial replacements. [Measurements, provenance and limits](docs/Milestone15SpriteVerification.md).

F10 now exposes descriptor coverage counts/per-primitive labels and separate result frame/worker timing, with bounded display scaling. Actual NES and original GBA UI checks distinguish complete and partial descriptors. A new opt-in frozen NES benchmark records extraction, descriptor, grouping and initial-tracking median/P95/maximum times without stepping the emulator. Original, held-out and cross-game authority/signature checks remain green. [Analysis measurements and exact limits](docs/Milestone15AnalysisDiagnostics.md).

Shared Game Boy interpretation corrects flips, tall tile pairs and active CGB-mode bank/palette selection using the existing public getter and private snapshot metadata. Forty-eight original pixel-oracle combinations and native on/off checks cover DMG, CGB compatibility mode and actual CGB mode. [Interpretation and state ownership](docs/Milestone15GameBoyInterpretation.md).

Independent native-video references exposed inflated inferred-player boxes caused by complete transparent parts. Recognition-only filtering improves mean best-box IoU **.467→.883** on the initial set and **.411→.823** on held-out inputs, with fixed-threshold coverage **2/6→6/6** on each. Native/capture authority remains equal for both 644-frame sequences. Twelve strict repeated native prefixes execute 12,464 frames; actual held-out Debug Vulkan passes 1,288/1,288. [Reference method, before/after evidence and limits](docs/Milestone15SpriteReferenceVerification.md).

The active renderer-diagnostics/quality objective is verified within that tested scope. General commercial semantic identity, persistent cross-state tracking, reviewed replacements and arbitrary world/camera/animation recovery remain unverified. No commercial mapping was accepted or source fallback promoted to reconstructed-rendering verification. At this November 19 checkpoint, further PS1 retail work was deferred; the November 20 decision above supersedes that deferral. Core repairs remain prohibited; `UPSTREAM_EMULATOR_LIMITATION` preserves the suspected Crash 2 limit without asserting a confirmed stock-frontend bug or submitting anything upstream.

## Milestone 14 verified on November 19, 2026

Version **0.14.0** adds bounded read-only discovery, exact cartridge and CUE/track identities, private/sanitized catalogs, isolated local batches, timeout/cancel/resume, F11 library controls, F9/F10 handoff and ranked correction candidates. The user library scan hashed **9,056 files**, with **0 exact duplicates**, including **12 PS1 CUE sets and 40 tracks**. Commercial files and captures remain local.

A real Super Mario Bros. 3 scenario measured **724,836 legacy bank-model color-index mismatches in 962,688 samples versus zero with the corrected metadata**. All **864 input/frame, selected CPU-RAM and native-video observations** matched with capture off/on. Paired controls reduced changed-memory candidates **56 to 2**; these remain inferred, not verified semantic identities. The earlier NES scenario reduced **82 to 33** candidates and preserved 444 observations.

The final 14-game repeated campaign passed 11 declared scenarios, blocked two unsupported NES submapper variants and detected one PS1 framebuffer replay divergence. Across investigations, 35 exact-content selections were attempted and 24 executed native frames; short boot/menu passes do not establish commercial world/camera/semantic/replacement compatibility.

Final combined Debug and Release pass **38/38** each; app-free native passes **20/20**, mock-only **5/5**. Compatibility core passes **29 cases / 542 assertions** and library tests **9 cases / 55 assertions**. Six schemas, 50 public documents and 12 negative mutations pass QA. Real SMB3 Vulkan execution passes 864 frames with Debug validation enabled and no errors in the established GPU-test environment. F11 filter/selection/cancel and F9/F10 handoff, timeout recovery and matched resume were exercised. The source inventory remains unchanged. Large checked Debug catalog parsing/reload latency, unsupported NES submappers, SNES/N64 retail boot and Crash 2 repeatability remain explicit limits. [Full evidence, measurements and Milestone 15 priorities](docs/Milestone14Verification.md).

## Milestone 13 verified on November 19, 2026

Version **0.13.0** adds compatibility models/catalog, manifests, the real-emulator runner, diagnostics, scoped six-stage reports, reproduction/export, F11 workspace and CTest/CI integration. All eight original homebrew families pass native and Vulkan scenarios. Aâ€“D detects five controlled faults across fifteen real subruns and verifies corrections while preserving recorded controller/frame timelines, selected RAM windows, native pixels and decoded gameplay metadata. Sixty commercial targets remain untested.

Final combined Debug and Release each pass **37/37 tests**; app-free mock-only passes **5/5** and native **19/19**. Compatibility core coverage is **26 cases / 522 assertions**. Eight public Debug Vulkan scenarios pass with validation enabled and no errors; Release validation is disabled. Four schemas, 48 public documents and ten negative mutations pass QA. Local CI entry, Release baseline comparison, F11 panels, summary export and cancellation were exercised. Cloud CI was not dispatched.

Selected fixture source-ID precision/recall is 1.0 and maximum bound-position/camera-position error is 0; these are controlled source-reference checks, not independent retail classification. Portable save states, arbitrary retail reconstruction and long-run/isolated-overhead claims remain unsupported or unverified. No new console or distributed runtime dependency was added. [Full inventory, evidence, measurements and limits](docs/Milestone13Verification.md).

## Milestone 12 verified on November 18, 2026

Version **0.12.0** adds F10 reconstruction and asset authoring: evidence-preserving sprite grouping/tracking, qualified geometry clustering, persistent graphics signatures/assets, explainable matching, reviewed tile classification/procedural packs, authorized static/mesh-pose directional sprite baking and validated profile export/reload. Review/lock/reject/undo and bounded cancelable jobs preserve original emulator gameplay/collision authority. Existing console modes and F9 tools remain available.

Combined Debug and Release each pass **31/31 tests**; mock-only app-free passes **4/4** and native app-free **13/13**. Debug Vulkan validation reports no errors. New reconstruction core coverage is 21 cases / 2,944 assertions; six schemas/examples and twelve negative mutations also pass. All four real Vulkan workflows pass: NES 2D reconstruction, Master System pack reuse, N64 roaming sprites and metadata-assisted PS1 roaming sprites.

Native acceptance recovers 2/2 controlled composites with zero extra composite proposals, checks both tile categories, aligns generated floor/deck within 0.001 world units and preserves actual landing/scrolling. N64/PS1 retain environment pixels, original X/Y/Z motion and camera-driven directions, grounding, depth occlusion and full-main-RAM/frame continuity around export. PS1's six unqualified capture frames correctly preserve native video. These are original-fixture results rather than arbitrary-game compatibility claims.

Measured Release medians on the bounded benchmark: grouping 0.178 ms, clustering 0.069 ms, matching 0.083 ms and cached module update 0.064 ms. Actual 48-pixel three-clip directional bakes take about 4.7â€“4.9 ms. Runtime dependencies/licenses remain unchanged; new code and demonstration assets are MIT. Skeletal/glTF animation, arbitrary retail recovery and per-object particle evaluators remain unsupported.

[Full inventory, algorithms, tests, measurements, accuracy scope, limits and Milestone 13 priorities](docs/Milestone12Verification.md) / [F10 guide](docs/ReconstructionWorkspace.md) / [Original examples](examples/reconstruction/README.md).


## Milestone 11 verified on November 18, 2026

Version **0.11.0** adds the offline F9 game-analysis/profile-authoring workspace: typed incremental memory discovery, labeled controller experiments and evidence scoring, held-out numeric validation, bounded pointers/arrays, lifecycle tracking, graphics associations/composites, animation timelines/rules, recording/replay, local interchange and exact-ROM declarative game decoders. No emulator system or emulator-internal hook was added; all prior functionality remains available.

The primary real NES Vulkan acceptance discovers X/Y before consulting the known map, checks later OAM/scroll alignment, identifies the enemy and its graphics, authors animation/assets, exports/reloads valid JSON and activates replacements. The emulator frame and complete RAM remain unchanged during activation, and subsequent controller input still moves the original emulated player. The reusable post-discovery JSON is in [examples/analysis](examples/analysis/README.md).

Final combined Debug and Release builds each pass **23/23 CTest entries**; the mock-only app-free build passes **3/3**, and the native app-free build **9/9**. Sixteen combined entries are GPU-labeled. Debug Vulkan validation reports no errors; Release application validation is disabled. The core analysis executable passes 22 cases / 238 assertions in the ordinary matrix. The actual RAM Discovery Studio schema/model round-trip test passes **1/1**, using its existing external .NET 10 runtime.

Blind movement experiments retain the independently checked coordinate on all eight current families. Survivors: NES 2, SMS 2, Genesis/SNES/GBA/GB 1 each, PS1 25, N64 3,252. N64's checked X ranks 74th, so the tools retain ambiguity. Camera-only experiments are also ambiguous; reviewed declarative camera error against independent native observations is 0 for N64 and about 0.044 world units for PS1. The latter remains metadata-assisted. Real NES cold-load replay matches all 96 saved memory/video outputs; soft-reset startup video previously diverged and is not promised deterministic.

No new runtime dependency/license pin changed. Studio remains separate GPLv3 code; no implementation/fixture was linked or copied into the distributed MIT renderer. Structured Studio conversion, arbitrary retail-game recovery, portable save-state replay and automatic unfamiliar-game tile reconstruction remain unsupported. The original framebuffer is always available. Resource/path/JSON limits and exception-safe profile rollback are enforced.

[Full implementation/file inventory, algorithms, measurements, tests, limitations and Milestone 12 recommendations](docs/Milestone11Verification.md) / [Authoring guide](docs/ProfileAuthoring.md) / [Architecture](docs/GameAnalysisArchitecture.md).

## Milestone 10 verified on November 18, 2026

Version **0.10.0** executes the original PS1 homebrew in real ares, captures GPU/GTE/VRAM/DMA observations, verifies a metadata-assisted world/camera, and presents the same gameplay through the existing Vulkan geometry, modern-mesh, directional-sprite and hybrid pipeline. The original framebuffer remains available. A separate world submission-order profile disables depth and material reordering; normal world profiles use modern Z. All prior console integrations remain functional.

The ares revision remains **v148 / `0aafd85789215e84e1e43415c07d4c88461b7899`**. PS1 uses the upstream software GPU and a verified original reset-to-PS-X-EXE-loader mechanism. There is no Sony BIOS or proprietary SDK requirement. PSn00bSDK **v0.24 / `06e65bea3a778b2dae5af77a7935ae3868ddd4d3`** was pinned/audited but is not imported. The actual original freestanding game builds with pinned Zig 0.14.1 MIPS-I plus LLVM 20.1.8 LLD/objcopy/nm. Its **14,336-byte** EXE SHA-256 is **`60f61148ffd9a13fb40611509e50035348af0d4e06a02617a97a03ca7cc459dd`**. Ordinary builds verify that digest and entry/BSS layout. Compiler-generated unsupported TEQ division checks were identified and disabled; CTC2 uses explicit standard instruction words. Actual boot and GTE results validate this controlled toolchain.

The game owns movement, jump/gravity, walls/platform collision, two moving enemy types, combat/health/death, pickup, respawn and camera controls. All fourteen digital buttons were verified through actual serial JOY packets. Ten objects, 80 world RTPS transforms and an additional independent RTPT operation are observed per ordinary game frame. GPU records preserve complete flat/Gouraud triangles, textured triangles/quads, fills, rectangles/sprites, lines, colors/UVs, draw state, source order and actual linked-list DMA tags. Raw coordinates remain screen space. World association uses the exact game contract and checks real GTE input/output; normals are inferred and camera/object provenance is explicitly metadata-assisted. Recovered-camera projection error on checked initial interior vertices is **1.55887 native pixels**, below the 2.2-pixel test bound.

VRAM conversion supports direct RGB555, 4-bit and 8-bit CLUT textures, zero transparency, texture windows and palette changes. Late overlapping texel/CLUT writes, framebuffer feedback, reserved depth and unsupported transfer reconstruction are reported. Modern rendering does not claim exact PS1 edge/mask/blend arithmetic or affine interpolation. The native framebuffer is the reference for those features and for separate screen-only fixtures.

| Final validation | Result |
| --- | --- |
| Complete combined Debug suite against reproduced SDK | **19/19** CTest entries |
| Complete combined Release suite against reproduced SDK | **19/19** |
| Final focused PS1 native/Vulkan after display and inspector guards | **2/2 in both configurations** |
| PS1 native suite | **8 cases, 1,500 assertions**, including all digital buttons, true display-disable transitions, gameplay, camera, textures, malformed capture and unknown-hash fallback |
| Combined graphics-free Release, CPU-only entries | **5/5**, including real PS1; Vulkan-dependent N64 test separately labeled GPU |
| Mock-only graphics-free Release | **2/2** |
| Fresh SDK from three hash-verified archives | All retained cores, PS1/m68hc05, N64/paraLLEl-RDP, assembler/linker tools and notices built |
| Vulkan | Khronos validation and synchronization validation enabled on RTX 5080; **zero validation errors** |

The full suites passed after the fresh SDK and stale-frame/blank-capture safeguard. The final two PS1 lifecycle/input additions and inspector labels were then rebuilt and checked in both configurations with focused tests. Source-frame checks prevent stale replacement scenes, and blank displays invalidate previous graphics observations. The fresh-SDK run also exposed a parallel packaging race between targets copying a changed DLL to the same output directory; those shared copies are now serialized. The library contains **65 version-one profiles** across nine system and eight game profiles.

### Measured performance

Three Release unpaced 80-frame PS1 hybrid smokes at 1152Ãƒâ€”720 on the i7-13700KF / RTX 5080, with UI excluded, produced these medians in milliseconds per frame. Core time excludes separately measured capture/copy callbacks; texture conversion is included in extraction, rather than an additional total.

| Phase | ms/frame |
| --- | ---: |
| PS1 core execution | 4.67398 |
| Owned snapshots | 0.202763 |
| Native RGBA copy | 0.056389 |
| GPU words/primitive/DMA observer | 0.004993 |
| GTE register observer | 0.017788 |
| VRAM/frame seal | 0.074206 |
| Graphics extraction | 0.364878 |
| Texture conversion, within extraction | 0.016886 |
| Semantic decode | 0.011964 |
| Scene preparation | 0.449001 |
| Render CPU wall time, including driver/presentation calls | 2.75054 |
| GPU timestamp interval | 0.080825 |

Median run endpoints were 8.4373Ã¢â‚¬â€œ9.9712 ms CPU frame time. Median peak working set was **331,481,088 bytes (316.125 MiB)** and peak private commit **555,151,360 bytes (529.434 MiB)**. Application render targets reported **19,660,800 bytes (18.75 MiB)**. These are small controlled workloads and process-memory samples, not a total GPU VRAM measurement. PS1 uses software rasterization; no second native Vulkan context is created for it.

Three paired 84-step capture comparisons preserved full RAM, framebuffer, audio and input timelines exactly. Measured overhead ranged **1.09%Ã¢â‚¬â€œ3.14%**, median paired percentage **1.92%** (on/off totals: 428.364/420.287, 428.694/424.090 and 440.334/426.946 ms). This is a local noisy measurement, not a zero-overhead claim. `tools/benchmark_ps1.py` writes per-run logs and a JSON report; `tests/Ps1.cpp` measures the paired steps independently.

### Files and scope

- Native/build: `adapters/ares/NativePs1.cpp`, `MrrPs1Hooks.hpp`, and changes to `AresBridge.{h,cpp}`, `NativeHost.hpp`, `AresAdapter.cpp`, `cmake/AresNative/CMakeLists.txt`, `cmake/Ares.cmake` and root `CMakeLists.txt`.
- Original game/tooling: `homebrew/ps1-demo/{start.S,executable.ld,demo.c,hardware.h,graphics.h}`, `homebrew/build_ps1_demo.py`, `tools/generate_ps1_profiles.py` and `tools/benchmark_ps1.py`.
- Shared/application code: `Ps1Graphics.hpp`, `Ps1Graphics.cpp`, `Ps1DemoDecoder.cpp`; emulator/input/format/cost interfaces; `Graphics3D.hpp`, `Scene.hpp`, `GeometryPresentation.cpp`, `VulkanAdvanced.cpp`, `ConsoleSession.cpp` and `ConsoleDebugUi.cpp`.
- Profiles/tests: PS1 system/game/six visuals, compatibility registry, `tests/Ps1.cpp` and updated `tests/Profiles.cpp`.
- Documentation: README, this status, the PS1 investigation/integration/GPU/GTE/VRAM/primitive/camera/homebrew/replacement/debugging guides, shared 3D architecture, compatibility, build, dependency/license documents and the historical M9 investigation cross-reference.

No remaining blocker exists for the scoped original demo. This is not arbitrary commercial PS1 remastering: retail/CD/BIOS-service boot, DualShock analog mode, memory cards/save states, skeletal reconstruction, generic model/view separation, exact modern PS1 raster/blend fidelity and framebuffer feedback are unavailable or unverified. Source free-camera views can expose missing culled faces. Audio is connected but silent, and ares's PS1 refresh hint is rounded to 60 Hz. Existing license notices remain required; no SDK or proprietary runtime content was added.

Milestone 11 priorities are execution-time texture/version tracking and dirty-region caching, broader original GTE/primitive/clip fixtures, improved source-order/affine/blend fidelity, persistent dynamic mesh buffers, richer original character animation, and performance/compatibility checks on more GPUs. Additional console integrations are not part of this milestone. [Integration](docs/PS1Integration.md) Ã‚Â· [Shared architecture](docs/Shared3DGraphicsArchitecture.md) Ã‚Â· [Controls/fixtures](docs/PS1HomebrewDemo.md) Ã‚Â· [Licenses](docs/DependencyAudit.md)

## Milestone 9 verified on November 18, 2026

The Milestone 8 baseline passed 15/15 tests in Debug and Release before changes. Milestone 9 adds real ares N64 execution, an original legal bare-metal 3D game, minimal RSP DMA/RDP enqueue/VI observation hooks, copied frame-associated graphics packets, a pluggable microcode decoder interface, source geometry/texture/camera reconstruction, and shared Vulkan mesh/sprite replacement. CPU projection in the ROM and its original RSP dispatcher are documented explicitly; this is not a F3DEX decoder or commercial-ROM compatibility claim.

The game executes analog movement, jump/landing, level collision, two enemy patrols, damage/melee/death/respawn, pickup and camera changes. Native RDP output has depth testing, RGB5551 color buffers, six-plane clipping and a rotating RGBA16-textured prop. The independent telemetry window and captured graphics must agree before semantic replacements are enabled. Source geometry is rendered before registry mapping; explicit IDs suppress only corresponding player/enemy meshes. Shared source buffers and content-addressed textures are cached. Modern themes reuse Milestone 8 lighting, shadows, HDR and effects.

The Console UI supports original/replacement/comparison, original/profile/free/orbit cameras, source capture diagnostics, wireframe/normals/axes/bounds/frustum, selected triangles, primitive offsets, existing memory watches and shared profile save-copy authoring. A dedicated geometry-normal profile supplements the four primary presentations. Material-only and authored classification overrides save through the existing transactional editor. Versioned game-profile metadata records the expected graphics decoder and IMEM digest. Unsupported microcode, malformed captures, unrecognized required RDP/texture state and buffer overflow reject world reconstruction and retain native output. The source API never exposes cross-renderer Vulkan handles.

| Final build | Result |
| --- | --- |
| Combined SameBoy/ares/N64 Windows x64 Debug | 17/17 CTest entries |
| Combined SameBoy/ares/N64 Windows x64 Release | 17/17 |
| Combined graphics-free Release, existing consoles | 4/4 |
| Mock-only graphics-free Release | 2/2 |
| Fresh ares SDK from hash-verified archives | Built all retained cores, native N64/paraLLEl-RDP, tools and notices |

The N64 tests execute the ROM, verify projection (maximum 1.26 pixels for tested unclipped interior native vertices, limit 2 pixels), reset/pause/step/memory bounds, analog movement/camera/jump, platform landing, pickup and enemy combat. Malformed capture tests reject reconstruction. An altered, unexecuted RSP padding word proves unknown-image fallback with identical native video. Capture enabled/disabled runs preserve telemetry and native pixels. Vulkan tests render the four primary profiles plus the debug view, assert visual switching leaves telemetry unchanged, and run moving scenes with validation enabled. After the final inspector/texture-preview layout changes, the focused N64 Vulkan test passed again in both configurations, including three actual UI frames and a diagnostic readback.

The shipped system infrastructure is level 2 within its explicit direct-boot scope; only the exact original game is level 5. Audio routing exists but this fixture is silent. Cartridge saves/save-state import/export, generic TMEM/CI/IA/I/YUV decoding, skeletal animation, retail boot and F3D/F3DEX/custom microcode decoding are not implemented. At Milestone 9 completion, PS1 had a source investigation only; the implemented M10 scope is recorded above. PS2 and new ray-tracing work remained outside M9. [N64 scope](docs/N64Integration.md) Ã‚Â· [Performance](docs/PerformanceProfiling.md) Ã‚Â· [Licensing](docs/DependencyAudit.md)

## Milestone 8 verified on November 18, 2026

The starting Milestone 7 application passed 14/14 CTest entries in Debug and Release. Virtual-controller tests required SDL background joystick events in this desktop session. The test environment now enables those events explicitly.

Milestone 8 adds an opt-in multipass forward renderer. It shares the existing scene, asset, camera and emulator interfaces. The shader path supports metallic-roughness GGX/Smith/Schlick materials, linear data maps, directional/point/spot lights, directional and spot depth maps, three sprite shadow choices, HDR composition, exposure, filmic and Reinhard tone mapping, bloom, grading, distance fog, environment reflections and initial screen-space reflections. Graphics presets and profile fields control the implementation. Existing themes retain their established presentation. [Rendering architecture](docs/RenderingArchitecture.md) Ã‚Â· [Profile precedence](docs/GraphicsPresets.md)

### Implemented rendering and demonstrations

- Materials include metallic, roughness, AO multiplier, normal scale, emissive color/intensity, opaque/mask/blend alpha, double-sided shading and UV scale/offset. Albedo and emission maps use sRGB. Normal and ORM maps use linear formats. A scoped glTF 2.0 reader imports one static triangle primitive, bounded external buffer views and supported material factors. The original barricade glTF and material maps reproduce byte-for-byte from the generator. [Material scope and provenance](docs/PBRMaterials.md)
- One directional light can use two nested orthographic shadow ranges and one spotlight can use a perspective shadow tile. Resolution, depth bias, normal bias and distance are configurable. Bounds culling applies to the scene and each light. Sprites can use contact, alpha-silhouette billboard or hidden box/crystal proxy shadows. World sprites support unlit, ambient, directional and emissive styles. [Shadow scope](docs/ShadowRendering.md) Ã‚Â· [Sprite styles](docs/SpriteLighting.md)
- Advanced targets use RGBA16F scene color and normal/roughness, sampled depth, a shadow atlas and two half-resolution bloom images. Render-pass dependencies, frame fences and explicit texture barriers govern reuse. Blended meshes and sprites share object-depth sorting. Original video and UI are composited after replacement tone mapping. [HDR and color](docs/HDRAndPostProcessing.md)
- A bounded CPU particle system samples eight effect presets. Decoded event IDs deduplicate one-shot bursts. Pause, reset and replay follow snapshot time. The material showroom uses a separate visual clock. [Particles](docs/ParticleSystem.md)
- Launch the original material showroom with `--graphics-demo`. The playable arena has `arena-modern-hybrid` and `arena-modern-mesh` themes. Live NES Signal Yard has `signal-yard-modern`, including original/replacement comparison. The Graphics panel exposes GPU support, quality, lights, materials, fog, shadows, exposure, grading, reflections, particle budgets and real diagnostic views. Validated user settings save independently of game profiles. Advanced shader reload stages replacements and retains the old pipelines when a malformed shader is rejected. [Controls and shader workflow](docs/RendererDebugging.md)

### Builds and tests actually executed

| Configuration | CTest result |
| --- | --- |
| Combined SameBoy/ares Windows x64 Debug | 15/15 |
| Combined SameBoy/ares Windows x64 Release | 15/15 |
| Combined graphics-free Release | 4/4 |
| Mock-only graphics-free Release | 2/2 |

The foundation suite passed 41 cases and 42,807 assertions. SameBoy passed six cases and 4,044 assertions. ares passed 12 cases and 5,011 assertions. All 11 Debug GPU tests used Khronos validation with synchronization checking and reported zero errors. The final builds completed without project compiler warnings.

Readback tests compare PBR factors, light combinations, shadow enablement, sprite lighting, billboard/contact/proxy choices, exposure, bloom, grading, fog, normal maps, transparency, reflection paths, legacy fallback, low-resolution targets and all four presets. Resize and successful/failed shader reload are exercised. The advanced arena themes reuse real scene objects. The modern NES theme preserves the frame number and all 36 committed telemetry bytes across rendering and split comparison. Existing mock and six console-family regression paths passed.

### Measured Release performance

Verification used Windows x64, an Intel Core i7-13700KF and NVIDIA GeForce RTX 5080. Benchmarks run at the 1152Ãƒâ€”720 initial window size with 1024-pixel shadow tiles. The following are 16-frame GPU means in milliseconds. Bloom is disabled for the six isolated benchmark variants. The reflection variant enables screen-space reflections. Forward direct lighting is included in geometry intervals.

| Workload | GPU frame | Shadow | Opaque and lighting | Transparent | Post |
| --- | ---: | ---: | ---: | ---: | ---: |
| Basic environment | 0.069 | 0.005 | 0.028 | 0.003 | 0.027 |
| Multiple lights | 0.064 | 0.005 | 0.038 | 0.004 | 0.011 |
| Shadow casters | 0.084 | 0.017 | 0.046 | 0.004 | 0.011 |
| 128 sprite characters | 0.092 | 0.021 | 0.049 | 0.004 | 0.011 |
| Particle effects | 0.088 | 0.018 | 0.045 | 0.006 | 0.011 |
| Reflections | 0.114 | 0.017 | 0.045 | 0.004 | 0.043 |

The bloom-enabled showroom sample measured 0.176 ms total GPU time and 0.014 ms CPU preparation. Its reported target allocation requirements were 33,816,576 bytes. Spawning and sampling the 512-particle benchmark took 0.058 ms CPU time. GPU intervals exclude present waits and emulator CPU work. These are small controlled workloads on this machine. [Timing definitions](docs/PerformanceProfiling.md)

### Files added and modified

Added the graphics, particle and glTF public interfaces and core implementations, `VulkanAdvanced.cpp`, the shared advanced/shadow/post shader family, the material showroom and GPU benchmark, `tests/Graphics.cpp`, the procedural material generator, original normal/ORM/environment maps and glTF fixture, three modern visual profiles and thirteen rendering guides.

Updated the scene, material, sprite and renderer interfaces, Vulkan device/capability setup, image allocation reporting, pipeline cache, shader build/copy rules, profile schema/parser/runtime/presentation, arena and console scene reset, main application entry points, profile/emulator GPU tests, README, building instructions and license/dependency inventories. [Renderer implementation](src/rendering/VulkanAdvanced.cpp) Ã‚Â· [Graphics tests](tests/Graphics.cpp) Ã‚Â· [GPU tests](src/application/GraphicsDemo.cpp) Ã‚Â· [Sample themes](profiles/visuals)

### Scope and remaining work

Hardware acceleration-structure, ray-query, ray-pipeline, buffer-address and deferred-host-operations support was detected on the test GPU. The renderer has raster fallback and exposes `rayTracingEnabled=false`. Acceleration-structure builds and ray-traced shadows/reflections remain unimplemented. Other open work includes point-light cubemap shadows, stabilized frustum-split cascades, prefiltered environment IBL, richer glTF image/scene import, HDR10 output, MSAA, volumetric fog and GPU particle simulation. Screen-space reflections and approximate sprite-plane lighting have the limits documented in their guides.

No runtime dependency was added. The project MIT license and pinned emulator/toolchain dependencies remain in force. New sample art and code are original MIT content. [Dependency audit](docs/DependencyAudit.md) Ã‚Â· [Licensing](docs/Licensing.md)

For Milestone 9, prioritize a controlled Vulkan ray-query shadow implementation with a tested raster fallback, followed by fuller glTF assets and prefiltered environment lighting. Extend performance coverage to larger scenes and additional GPU vendors.

## Milestone 7 verified on November 18, 2026

The combined Milestone 6 baseline passed all ten CTest entries in Debug and Release before changes. Milestone 7 preserves ares v148 and SameBoy v1.0.5. The shared ares platform now boots Master System and Mark III, Genesis and Mega Drive, SNES and Super Famicom, and the scoped Game Boy Advance cartridge format in addition to the existing NES models. [Architecture](docs/MultiSystemArchitecture.md) Ã‚Â· [Compatibility registry](profiles/compatibility.json)

| System | Read-only snapshot regions | Verified display data |
| --- | --- | --- |
| Master System | Work RAM, VRAM, CRAM, sprite table, VDP state | Mode 4 planar tiles, name table, palette, sprite slots, priority, flips and scroll |
| Genesis | Work RAM, VRAM, CRAM, VSRAM, sprite table, VDP state | Mode 5 Plane A/B, Window configuration, distinct plane offsets, packed patterns and linked sprites |
| SNES | WRAM, VRAM, CGRAM, both OAM tables, PPU state | Mode 1 planar backgrounds and objects, plus a controlled Mode 7 matrix, indexed map and native raster |
| GBA | EWRAM, IWRAM, VRAM, palette RAM, OAM, display state | Mode 1 text and affine backgrounds, affine OBJ, and Mode 3 bitmap and native raster |

The original Signal Relay ROM builds boot through each real core. All four decode stable actor IDs, player position and velocity, facing, animation, health, grounded state, enemy motion, level, camera, collectible visibility and a sequenced pickup. The same 64-step replay reached player (154,133), scroll X=58 and one pickup on all four consoles. Master System finished at host/ROM tick 68/65, Genesis at 67/64, SNES at 66/65 and GBA at 66/64. Each repeated cold replay matched its committed byte block. Independent build trees produced identical SHA-256 digests for all four ports, the SNES Mode 7 diagnostic, Signal Yard and Sky Dock. [Homebrew memory maps and replay](docs/HomebrewTesting.md)

Every Signal Relay profile shipped with enhanced 2D, hybrid 2.5D and full 3D themes. The readback tests exercised native/replacement/split video, platform and actor alignment, theme switching across unchanged emulator state, keyboard remapping, virtual gamepad input and original-video fallback. The Vulkan session visited all five ares core families and SameBoy. The fixed-step tests agreed at simulated 5 and 125 render updates per second. Paused stepping, reset, bounds, invalid cartridge rejection and repeated unload/load are covered by the native suites.

The combined Windows x64 build passed 14/14 CTest entries in each of Debug and Release. The ares-only Release build passed 12/12. The four graphics-free combined tests and both mock-only tests passed. All ten Debug GPU tests ran with Khronos validation on the NVIDIA GeForce RTX 5080 and reported zero validation errors. Release doctest counts were 33 foundation cases with 42,720 assertions, six SameBoy cases with 4,044 assertions and 12 ares cases with 5,011 assertions.

### Release performance

Mean milliseconds per rendered frame over each 64-frame Vulkan smoke replay. Render wall time includes presentation waits. Audio measures the native capture callback. Desktop playback is disabled in smoke runs.

| System | Native core | Snapshot | RGBA | Audio | Graphics extraction | Semantic decode | World | Asset mapping | Vulkan wall |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Master System | 1.611 | 0.025 | 0.033 | 0.013 | 0.016 | 0.010 | 0.055 | 0.021 | 6.937 |
| Genesis | 4.089 | 0.155 | 0.057 | 0.027 | 0.068 | 0.017 | 0.075 | 0.021 | 4.392 |
| SNES | 4.549 | 0.228 | 0.043 | 0.010 | 0.127 | 0.018 | 0.081 | 0.023 | 3.859 |
| GBA | 4.696 | 0.431 | 0.025 | 0.013 | 0.042 | 0.010 | 0.077 | 0.020 | 3.640 |

### Implementation files

- [Shared ares bridge and native console modules](adapters/ares), [native target](cmake/AresNative/CMakeLists.txt), [application build integration](cmake/Ares.cmake), and [Windows SDK builder](tools/build_ares.ps1).
- [Graphics observations and capability types](include/ModernRetro3dRenderer/GraphicsExtraction.hpp), [ares extractors](src/emulation/AresGraphics.cpp), [Signal Relay decoder](src/emulation/RelayDecoder.cpp), [layer-aware scene updates](src/profiles/ProfilePresentation.cpp), [console controls and capture](src/application/ConsoleSession.cpp), and [memory, graphics and alignment panels](src/application/ConsoleDebugUi.cpp).
- [Original ROM sources and tile generator](homebrew), [system profiles](profiles/systems), [game profiles](profiles/games), [visual themes](profiles/visuals), [native integration tests](tests/Relay.cpp), and [profile validation tests](tests/Profiles.cpp).

The native package preserves the pinned ISC, BSD and MIT notices. Sega ROMs use WLA-DX v10.7 as a build tool. SNES uses cc65 and GBA uses LLVM. The original GBA bootstrap covers bare-metal programs in the tested family. The original SNES SPC idle program yields a silent demo. Audio capture was checked in software for the other ports. Physical controllers and speaker playback were outside this verification. [Toolchain and firmware audit](docs/DependencyAudit.md) Ã‚Â· [Redistribution](docs/Licensing.md)

Remaining scope includes raster event capture, Mode 7 and GBA affine or bitmap replacement composition, verified GBA Modes 4/5, and ares save persistence. Controller changes are session-local. For Milestone 8, prioritize reproducible input replay files and versioned storage, followed by controlled raster-effect fixtures and more efficient read-only snapshot capture.

## Milestone 6 verified on November 18, 2026

- The SameBoy-enabled Milestone 5 baseline passed all eight CTest entries before changes. The combined Windows x64 Debug and Release builds each passed all ten entries, including six Vulkan tests. The graphics-free combined build passed all four entries, the ares-only Release build passed all eight, and the graphics-free mock build passed both entries. The foundation suite passed 32 cases and 42,608 assertions. SameBoy passed six cases and 4,044 assertions. The ares suite passed five cases and 1,259 assertions.
- Integrated ares v148 at `0aafd85789215e84e1e43415c07d4c88461b7899` as a private in-process C ABI DLL. It initializes NTSC-U, NTSC-J and PAL, executes mapper 0 cartridges, polls a port-one gamepad, captures 256Ãƒâ€”240 RGBA8 and 48 kHz APU output, and pairs each image with a read-only snapshot of CPU RAM, CIRAM, CHR ROM, CGRAM, OAM, PPU latches and cartridge wiring. Tests verified pause, single-step, reset, unload, frame consistency and the reported rates of 60.0985 Hz for both NTSC variants and 50.0070 Hz for PAL. [Native host and build scope](docs/AresAdapter.md) Ã‚Â· [Licenses and components](docs/DependencyAudit.md)
- The original 40,976-byte Signal Yard ROM matched byte-for-byte across independent build trees. Its SHA-256 is `9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421`. Builds verified the telemetry start, commit and end symbols. Two cold native replays matched at host frame 68 and ROM tick 65 with player (154,189), enemy X=207, scroll X=34 and one crystal pickup. The replay exercised locomotion, jump, gravity, deck collision and event decoding. [Exact telemetry and inputs](docs/NESHomebrewDemo.md)
- Vulkan readback on an NVIDIA GeForce RTX 5080 verified native pixels, original/replacement/split views, all three Signal Yard themes and ground/deck alignment. Live theme changes preserved the core frame counter and the entire committed telemetry block. SDL keyboard and virtual gamepad tests moved the original game. An unknown but supported NROM image used framebuffer-only mode. The combined build switched ares Ã¢â€ â€™ SameBoy Ã¢â€ â€™ ares without restarting the app and rendered both native resolutions. Debug used Khronos synchronization validation and reported zero validation errors. A live desktop check exercised pause, original/split switching, and opening the PPU inspector and pattern table.
- Across 64 Release smoke frames, mean wall time per frame was 2.93 ms for native emulation, 0.005 ms for memory capture and handoff, 0.028 ms for RGBA conversion, 0.013 ms for core audio delivery, 0.011 ms for decoding, 0.029 ms for world reconstruction, 0.019 ms for asset mapping and animation selection, and 5.69 ms for rendering including present waits. Measurements are from the verification machine. The smoke uses core audio capture with desktop playback disabled.

### Implementation files

- [ares adapter and C ABI](adapters/ares), [native target](cmake/AresNative/CMakeLists.txt), [app build integration](cmake/Ares.cmake), [pinned bootstrap](tools/build_ares.ps1), [ROM assembly and linker configuration](homebrew/nes-demo), and [ROM verification](cmake/VerifyNesHomebrew.cmake).
- [Cartridge session, common hashing, and NES graphics and game decoding](src/emulation), their [public interfaces](include/ModernRetro3dRenderer), [shared console loop](src/application/ConsoleSession.cpp) and [debug UI](src/application/ConsoleDebugUi.cpp). The adapters reuse the Vulkan mesh, sprite and framebuffer passes.
- [Three system profiles](profiles/systems), [exact Signal Yard game profile](profiles/games/signal-yard.json), [three replacement themes](profiles/visuals), [headless ares tests](tests/Ares.cpp), shared profile catalog tests, build guides, architecture and license notices.

The Windows x64 host exposes legacy iNES NROM with CHR ROM and one standard gamepad. Semantic replacement is verified for the packaged Signal Yard hash on NTSC-U. PAL, Famicom and unknown supported images use original video and inspection. Save states, additional mapper and cartridge RAM support, physical controllers and speaker output remain open or unverified. Priorities for Milestone 7 are reproducible replay files, versioned save-state support, and CHR-RAM and mapper coverage with independently verified open homebrew. [NES support details](docs/NESIntegration.md)

## Milestone 5 verified on November 17, 2026

- The Milestone 4 baseline passed all six CTest entries before changes. The final Windows x64 Debug and Release builds each passed all eight entries, including five Vulkan tests. A separate graphics-free build with SameBoy passed all three entries. The graphics-free mock-only build passed both entries.
- The foundational suite passed 32 cases and 42,587 assertions. The SameBoy suite passed six cases and 4,044 assertions covering native boot, ROM validation, pause, single-step, reset, repeated load, exact hash matching, malformed telemetry, DMG and CGB banked snapshots, battery-buffer round trip, ROM gameplay, and synchronized replay.
- The upstream SameBoy v1.0.5 native DLL and both open boot ROMs built twice from the pinned source. Two independent application build trees produced the same original 32 KiB Sky Dock ROM and verified the telemetry addresses in the linker symbols. [Build details](docs/SameBoyAdapter.md) Ã‚Â· [ROM provenance and layout](docs/HomebrewTestROM.md)
- The running app showed the original image beside enhanced 2D and then switched to the full 3D theme. The memory inspector displayed a frame-associated snapshot. Vulkan readback confirmed source pixel orientation and values, all three rendered themes, aligned ground and deck heights, keyboard and virtual SDL gamepad input, and original-video fallback for an unknown ROM. The replay compared two independent SameBoy instances with identical controls across theme changes. Source pixels, actor motion, visibility, collection and events matched, including the stomp.
- The GeForce RTX 5080 passed Debug GPU tests with Khronos synchronization validation and no errors. Tests disabled implicit overlays. Across 54 Release smoke frames, mean times were 0.57 ms for emulation and capture, 0.009 ms for decode, 0.014 ms for scene composition, and 8.41 ms for render wall time including presentation waits.

### Implementation files

- Added the [SameBoy adapter and native C bridge](adapters/sameboy), [common decoder interface](include/ModernRetro3dRenderer/GameStateDecoder.hpp), [Sky Dock decoder](src/emulation/HomebrewDecoder.cpp), [RGBDS source](homebrew/gb-demo), [native build tooling](tools/build_sameboy.ps1), and [headless SameBoy tests](tests/SameBoy.cpp).
- Added the Game Boy session and Vulkan smoke test, now in the [shared console session](src/application/ConsoleSession.cpp), the [memory, graphics and alignment panel](src/application/ConsoleDebugUi.cpp), Game Boy system and game definitions, three Sky Dock themes, and two original replacement models under [profiles](profiles). Extended the emulator interface, profile compatibility, scene tile caching, and Vulkan source texture updates.
- Updated build commands, rendering modes, adapter and snapshot documentation, and the [dependency audit](docs/DependencyAudit.md). The package preserves the SameBoy Expat notice and uses build-only Clang, RGBDS, GNU Make, Git Bash and cppp.

For Game Boy, the semantic decoder matches the exact Sky Dock ROM revision. Compatible unmatched games use the native framebuffer. Cartridge battery data supports byte-buffer import and export. Automatic save files, save states, physical controller and device playback verification, other host platforms, and stock physical Game Boy boot remain open. [Roadmap](docs/DevelopmentRoadmap.md)

## Milestone 4 verified on November 17, 2026

- Windows x64 Debug and Release each passed **all six CTest entries**, including four windowed Vulkan tests. The separate graphics-free build passed both CTest entries. The headless suite passed **32 cases and 42,569 assertions**.
- The profile validator accepted the two system profiles, two game profiles and seven visual profiles. Tests exercised malformed JSON, unknown fields, versions, incompatible references, duplicate mappings, precedence, unsupported source keys, local asset bounds, all five fallbacks, and saved overrides.
- A 210-frame arena replay switched among all three themes, reloaded one, and rejected an activation while comparing snapshots to an independent run. Object poses, velocities, health, AI, attacks, projectiles, events, collection, gates, terrain and checkpoints matched.
- Vulkan framebuffer comparisons on the RTX 5080 verified directional sprite replacement, changed pixels from the external barricade geometry and sampled wall materials, and a background layer. The Vulkan profile test also confirmed GPU handle reuse on reload and preservation after a failed activation. A simulated partial GPU allocation failure exercised cleanup and rollback. Debug used Khronos validation with synchronization validation enabled and reported zero errors in the test suite. Tests disabled implicit layers on this host because the installed ReShade layer failed to initialize.
- The running arena's theme selector, inspector, reload and save-copy controls were exercised on the desktop. The headless validator accepted the UI-saved file. Automated tests also verified copy saves with background and instance edits.

### Implementation files

- [Profile schemas and sample library](profiles), [profile, presentation and runtime interfaces](include/ModernRetro3dRenderer), [validation, replacement resolution and staging](src/profiles), [theme UI](src/application/ProfileUi.cpp), [headless profile tests](tests/Profiles.cpp), and [Vulkan profile test](src/application/ProfileGpuTest.cpp).
- Updated [application integration](src/application/Main.cpp), [arena and platformer presentation](src/scene), [Vulkan mesh and texture paths](src/rendering), [scene shaders](shaders), CMake, and the [profile authoring guide](docs/ProfileFormat.md). The new mesh and texture are original MIT-licensed project assets. Profile parsing reuses the existing MIT-licensed JSON dependency. [Dependency audit](docs/DependencyAudit.md)

Reload is manual with change detection. The asset formats cover uncompressed RGBA8, atlas JSON and static indexed mesh JSON. Skeletal animation, model importers, automatic reload, palette remapping, and real decoder extraction remain outside this milestone. The next milestone is SameBoy lifecycle, input, and framebuffer validation using original or license-compatible homebrew, followed by verified game-specific decoder keys. [Roadmap](docs/DevelopmentRoadmap.md)

## Milestone 3 verified on November 17, 2026

- Built Windows x64 Debug and Release with MSVC 19.44, CMake 4.4.4 and Ninja Multi-Config. Both configurations passed all four CTest entries. The graphics-free Ninja developer workflow passed independently.
- The headless suite passed **24 cases and 21,832 assertions**. It tests normalized diagonal movement, running, jumping, gravity, wall and platform collision, all three enemy archetypes, melee and projectile hits, obstruction, damage, health pickup, checkpoint respawn, gate collision, reset, immutable snapshots, event uniqueness, and deterministic replay. A second replay changes cameras and character representations, compares gameplay against a separate backend, and checks events from a skipped draw.
- The windowed arena test presented **146 frames** on an RTX 5080 with driver 616.56. It verified keyboard movement, jump, projectile and melee input, collection, all camera modes, sprite direction changes, sprite/mesh/mixed modes, airborne shadow placement, pause/step/reset, and resize. The SDL virtual controller test passed movement, camera axis, action edges, and UI capture. The earlier 130-frame windowed test still passed.
- Vulkan framebuffer readback verified sprite depth, alpha and filtering, and sampled darkened floor and elevated platform pixels below an airborne actor. Debug ran with Khronos validation enabled and reported zero errors. The live arena, mesh switch, side camera and prior hybrid platformer were also inspected in the running app.

### Implementation files

- **Created** the [3D backend and its arena collision, layout, and combat modules](adapters/mock), [shared spatial operations](include/ModernRetro3dRenderer/Spatial.hpp), [arena camera and presentation](src/scene/ArenaPresentation.cpp), [SDL arena input](src/application/ArenaInput.cpp), [virtual controller test](src/application/ArenaInputTest.cpp), [headless arena tests](tests/Arena.cpp), and the [arena guide](docs/Arena.md).
- **Updated** the [backend input and snapshot interfaces](include/ModernRetro3dRenderer), [fixed-step application](src/application/Main.cpp), [diagnostic UI](src/application/PresentationUi.cpp), [sprite animator](src/scene/SpritePresentation.cpp), [GPU readback](src/application/SpriteGpuTest.cpp), [atlas generator and assets](tools/generate_demo_atlas.py), CMake, and the build, architecture, rendering, license, and roadmap documentation. The arena reuses the existing Vulkan mesh and sprite pipelines.

Verification covers one Windows 11 GPU and SDL's virtual gamepad. Physical controller models remain unverified. The arena uses axis-aligned collision and simple steering, and actors can overlap. Contact shadows use a single horizontal surface and intersecting transparent quads retain the earlier sorting limitation. Keyboard rebindings apply to the current app session.

## Milestone 2 verified on November 17, 2026

- Windows x64 Debug and Release built with MSVC 19.44, CMake 4.4.4 and Ninja Multi-Config. Both configurations passed all three CTest entries. The graphics-free Ninja workflow also passed.
- The headless suite passed **13 cases and 3,508 assertions**. It covers atlas validation, UVs and flips, variable-duration and one-shot playback, 4/8/16-view selection with hysteresis, camera projection and pole behavior, billboard anchors, object mappings, and a 105-frame replay that switches presentations while matching a separate reference simulation.
- The windowed test presented **130 frames** in each configuration on a GeForce RTX 5080 with driver 616.56. It exercised the original input and pause controls, jump and collection, hybrid and mesh switching, a snapped 2D view, courtyard movement on X/Z, both projections, free-camera motion, resize and the overlay.
- Vulkan readback tests passed for loaded PNG animation frames, atlas release, mesh occlusion from two camera angles, alpha holes and threshold, sorted blending, depth policies, nearest/linear filtering and virtual-target resize. Debug ran with Khronos validation enabled and reported zero validation errors. The hybrid, mesh, screen-space and courtyard views were inspected in the running app, including partial courtyard wall occlusion.

### Implementation files

- **Created** the [camera and sprite interfaces](include/ModernRetro3dRenderer), [atlas parser](src/scene/SpriteAtlas.cpp), [billboard and animation code](src/scene/SpritePresentation.cpp), [demo scene presentation](src/scene/DemoPresentation.cpp), [sampled Vulkan sprite pass](src/rendering/VulkanSprites.cpp), [sprite shaders](shaders), [original atlas assets](assets/demo), and [asset generator](tools/generate_demo_atlas.py). Added the [PNG loader](src/application/SpriteAssets.cpp), [diagnostics UI](src/application/PresentationUi.cpp), [headless sprite tests](tests/Sprites.cpp), [GPU readback tests](src/application/SpriteGpuTest.cpp) and [atlas format documentation](docs/SpriteAtlasFormat.md).
- **Updated** the [mock decoder](adapters/mock/MockEmulator.cpp), [fixed-step application](src/application/Main.cpp), [scene reconstruction](src/scene/Scene.cpp), and the existing [renderer, pipeline and swapchain](src/rendering). Updated CMake, shader embedding, the README, and the build, rendering, architecture, roadmap and license documentation.

The Milestone 2 courtyard used scripted actor transforms. Blended sprites sort by quad-center depth and intersecting transparent geometry can still sort imperfectly. PNG loading targets trusted local assets. The editor and hot reload remain future work.

## Milestone 1 verified on November 17, 2026

- Built the Windows x64 Debug and Release application with MSVC 19.44, the 10.0.19041.0 Windows SDK, CMake 4.4.4 and Ninja 1.12.1. A separate headless build compiled with graphics dependencies disabled. Dependency archives were read from a local cache with hash verification.
- Both application configurations passed CTest's headless foundation suite and the windowed Vulkan smoke test. The headless suite passed 5 cases and 1,115 assertions spanning fixed-step timing, lifecycle, deterministic replay, movement, jumping, platform landing, enemy movement, collection, camera follow, coordinate mapping, snapshot isolation, and missing or ambiguous object identity.
- Both Vulkan smoke runs presented 130 frames on the NVIDIA GeForce RTX 5080 with driver 616.56 and passed SDL input, movement, jump, patrol, collection, camera tracking, both projection modes, resize, overlay, pause, step, reset and resume assertions. Debug ran with Khronos validation enabled and reported zero validation errors. The live Debug window visibly rendered the scene and overlay.
- The stock Visual Studio project generator on this host could not resolve the SDK's UCRT libraries and headers. The verified builds used Ninja Multi-Config with the installed SDK's include and library paths configured. The headless PowerShell workflow and direct Release launch also passed. See [Building](docs/Building.md).

Milestone 1 established indexed procedural geometry, UV-patterned materials, basic directional lighting, depth testing, and two camera projections.
