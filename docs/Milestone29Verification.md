# Milestone 29 verification — phased, incomplete

## Current native, hosted and production evidence at d9e5e79

These observations supersede older current-status statements below; previous
failures, counts and reports remain historical evidence. Only build requirements
46 and47 move to IMPLEMENTED_AND_VERIFIED. The matrix is now54 scoped verified
and30 partial, with IN_PROGRESS and NOT_RELEASE_READY unchanged.

| Scope | Actual result | Evidence |
|---|---|---|
| Ordinary desktop native Release and Debug builds | Both exit0; source and nine SDK identities unchanged | `test-results/milestone29/20261225-resume-without-runners-01/desktop-normal-env-20261226T002742Z-67df9561/result.private.json` |
| Native Debug PDB verification | Actual Debug flags, /FS compile rule and nonempty application/viewer PDBs; no C1902 | `test-results/milestone29/20261225-resume-without-runners-01/native-debug-pdb-verification.private.json` |
| Native Release permitted selection |163 passed,6 failed,0 skipped;169 selected of170 registered;1034.846 CTest seconds | `test-results/regression-workflow/20261226T002859Z-Release-32621133f108/result.json` |
| Native Debug permitted selection |163 passed,6 failed,0 skipped;169 selected of170 registered;1912.144 CTest seconds | `test-results/regression-workflow/20261226T004746Z-Debug-b65bd25ac9ce/result.json` |
| Current main hosted CI | Release38/38, Debug38/38; hosted Debug application/viewer/PDB probe passes | `test-results/milestone29/20261225-resume-without-runners-01/main-ci-verified.private.json` |
| Existing production Release tree | Configure/build0; BUILD_TESTING=OFF, source unchanged, no new tree or compiler/security change | `test-results/milestone29/20261225-resume-without-runners-01/production-20261226T043713Z-8c30b9ce/result.private.json` |
| Current ROM-free production archive |400 payloads plus manifest,15 binary identities; pinned DLLs/notices and older archive unchanged | `out/m29-port/20261226T044152Z-54a6f40c/archive-verification.private.json` |
| Extracted portable catalog |5/5;11.589 CTest seconds; targeted only, stable inputs | `test-results/regression-workflow/20261226T044213Z-Release-afcf281cf00f/result.json` |
| Bounded native primary UI | Owned game, Home/Settings keyboard navigation and Escape safety observed; normal exit0; app and original/copied ROM unchanged | `test-results/milestone29/20261225-resume-without-runners-01/primary-20261226T041351Z-db44fa01/desktop-observation.private.json` and sibling `result.private.json` |

Both native configurations fail the same six cases: `savestate_storage`,
`vulkan_savestate_gameboy`, `vulkan_savestate_ui`, `vulkan_savestate_audio`,
`vulkan_savestate_cinematic`, and `vulkan_savestate_ps1`. The storage case throws
`Save-state directory must be outside source checkouts`; the five presentation
cases report `Quick Save did not create a private slot: Save-state directory must
be outside the source repository`. Exact stdout for all12 failures is retained in
`test-results/milestone29/20261225-resume-without-runners-01/native-final-six-failure-classification.private.json`.
This is a confirmed test-location/privacy-policy conflict: short TEMP is within
the approved project folder, while StateFiles.cpp rejects state storage beneath
source checkouts. It does not establish an emulator continuation defect. Neither
assertions nor the production privacy boundary should change. No external
directory is created or proposed as already authorized. A narrowly scoped external
private fixture location needs explicit user authorization before use.

The prohibited `disc_native_observation` remains unrun, not skipped or passed.
Neither169-case selection is a complete170-case gate. N64 and retail/disc PS1
production states remain disabled and disc restrictions remain unchanged.

Earlier helper failures remain preserved: the first used an excessively long
temporary path and an incomplete replacement environment; the second fixed path
length but retained the incomplete environment. The final helper inherits normal
Windows runtime variables, uses the existing private firmware configuration and
passes8/8 preflight checks in each configuration. No driver override, permissions,
security settings, compiler flags or emulator behavior were changed. Old failures
are not erased by the later passes. The production build is an ordinary Release
build; it does not establish that Codex can build Debug or resume that investigation.

The portable catalog checks actual Vulkan smoke, normal missing-media reporting,
two rejected test-only entry points and four independently copied historical
captured scenes. It does not prove universal Windows support, physical hardware
coverage or all-family save/project migration. The new local archive is not
published. Initial preparation-helper errors (an incorrect helper-relative root,
then classification of LICENSE.N64 by its suffix) are preserved separately; the
final check requires the exact existing notice/owned-asset identities rather than
allowing arbitrary media. No original artifact was removed or overwritten.

The normal UI initially had no library or implicit game. Ctrl+O opened the native
picker. Two bounded automation filename-entry attempts inserted no visible text;
no equivalent retries followed. After user interaction the exact owned NES was
running and present in recents, but the successful selection mechanism/actor is
unconfirmed. The user explicitly reports: "Typing works; only paste fails".
This establishes a clipboard-specific symptom in that launch, not its cause.
Ctrl+F1, visible Tab focus through Open Game/Open Project/Scene Editor/Settings,
Enter into Settings, Escape return and two Escape presses keeping the app alive
were observed. No privacy/settings controls were changed. Native-picker clipboard
comparison in an ordinary desktop launch, firmware selection, physical controller
input and complete authoring/dialog journeys remain incomplete.

## Resumption without self-hosted runners

The owner resumed M29, withdrew the self-hosted approach and deferred M29.5
migration until completion. All three self-hosted jobs, activation inputs and
the provisioning/execution scripts are removed from the current tree. Their
Git history and all earlier evidence are preserved. No runner was registered,
started or installed as a service by this task. The out-of-workspace host was
a scope error; it must not be recreated. All new generated files stay inside
the approved project directory.

The control-only catalog passes3/3 after withdrawal, including five hosted-only
policy contracts, existing regression-coordinator contracts and package privacy
checks. Original assertions, timeouts, compiler flags, native state/disc gates,
emulator pins and test scheduling remain unchanged. Result:
`test-results/regression-workflow/20261225T234413Z-Release-caf0a806b57f/result.json`.
This is not native/GPU qualification. Hosted Debug compilation on4d3d55e succeeds;
the withdrawal commit requires its own hosted checks.

The user explicitly deferred human Spanish review indefinitely and removed it
from M29 requirements and release blockers. Spanish remains provisional-unreviewed;
technical catalog/Unicode/fallback/rendering tests and honest disclosure remain
required. Older paragraphs recording a mandatory or pending human-review gate
are historical and superseded by this scope decision. No linguistic approval is
claimed and no other release gate is waived. The acceptance counts remain
52 scoped verified/32 partial; current native/GPU full gates and actual primary
workflow qualification are still incomplete.

## December25 bounded native-picker automation follow-up

The same independently verified owned NES remains outside the repository in its
existing path containing spaces. The corrected extracted production app starts
with fresh empty preferences, no configured library and no media. Ctrl+O displays
the native Windows picker. Although its accessibility tree marks the filename
field editable, one documented desktop `set_value` request fails with
`Cannot set a value for an element that is not settable`; the field stays empty.
An indexed Cancel action also does not close the popup; the visible coordinate
Cancel does. The exact tool-mapping cause is unconfirmed. The application then
closes normally with exit0. No recent entry or preferences file is created;
original ROM bytes, filesystem identity and package executable remain unchanged.

Evidence: `test-results/milestone29/20261225-native-selection-01/native-picker-observation.private.json`
and `desktop-result.private.json` in the same directory. This is incomplete
native-selection qualification and specific supported-automation failure evidence,
not proof of a project/SDL/loader/permission defect. No repeated equivalent input
attempt, security workaround, emulator change or full regression run follows.
The current guides now describe direct opening, optional setup/library and the
encoding-corrected131-entry Spanish review identity; stale118-entry/current-library
instructions are removed from those living guides. Historical reports stay intact.

## December25 production package, installed-project migration and encoding correction

The existing documented production Release tree now configures and builds with
BUILD_TESTING=OFF and unchanged compiler flags, SDKs, source overrides and pinned
dependencies. Native Windows dialogs remain enabled.491 frozen source inputs
remain unchanged during each build. The initial default production build succeeds;
the later encoding-corrected application/viewer targets also succeed. No compiler
or security workaround is used. Earlier production binaries and archives remain
preserved independently.

| Scoped check | Actual result | Evidence |
|---|---|---|
| Initial ROM-free production package |400 payloads plus manifest; all hashes/notices/exclusions verified;15 runtime binaries | `test-results/milestone29/20261225-portable-followup-01/candidate.private.json` |
| Initial extracted portable catalog |5/5;10.422 CTest seconds | `test-results/regression-workflow/20261225T210255Z-Release-b84e4ecd7f81/result.json` |
| Historical installed registry/package |1/1;3.025 CTest seconds | `test-results/regression-workflow/20261225T210847Z-Release-6555b4452304/result.json` |
| Exact bundled Unicode negative regression | Five assertions fail in ui_experience; direct-opening case passes | `test-results/regression-workflow/20261225T211917Z-Release-f79cd1e8e0da/result.json` |
| Encoding-corrected UI/navigation/Vulkan/direct opening |4/4;29.721 CTest seconds; stable inputs | `test-results/regression-workflow/20261225T212205Z-Release-48dab2a51ac0/result.json` |
| Encoding-corrected extracted portable catalog |5/5;10.048 CTest seconds | `test-results/regression-workflow/20261225T212407Z-Release-cc78489e05d6/result.json` |
| Same historical installed fixture on corrected production app |1/1;2.957 CTest seconds | `test-results/regression-workflow/20261225T212659Z-Release-017fe3741db8/result.json` |
| Ordinary production Settings Apply/restart | Both processes exit0;1.24x/high-contrast-dark/provisional Spanish saved; exact settings bytes unchanged after restart | `test-results/milestone29/20261225-portable-followup-01/encoding-fixed-01/desktop-observation.private.json` |

The corrected archive is
`out/m29-port/20261225T212345Z-cf60a395/packages/ModernRetro3dRenderer-0.14.0-20261225T212346Z-ll_h_jwv.zip`. Archive SHA256 is
`27a7774daf49ceaa51d693a240ce1122cd38f16117fccbdce35ad8d740665d26`;
the production application SHA256 is
`4e0e28d8df5eecf8841b603a9ff7beed23de814b577d85da3f7a6fcfb6e17249`.
The receipt independently verifies400 payload files plus manifest, all15 runtime
binary identities, original archive preservation, unchanged pinned native/FFmpeg
DLLs/notices, and absence of private media. Five portable checks cover ordinary
smoke, strict missing-media failure, rejection of two test-only UI probes and
four independent historical scene copies. They use an unrelated working directory
and system-only child PATH. This is not universal clean-machine qualification.
The archive is a dated development snapshot, preceding these final report updates.

Installed migration uses independent copies of an existing completed M26 owned
NES registry/package/authoring fixture (34/10/25 files). Its successful old report,
exact ROM identity and self-validated installed data provide provenance; complete
filesystem identities were recorded now and checked before/after, not represented
as an earlier external identity baseline. The existing production launch-acceptance
interface performs normal media/preflight loading, installed activation, native
steps, original/remastered Vulkan distinction, wrong-target rejection and frozen
RAM/native-video/frame/PCM observations. Native state calls are0. Immutable copied
assets and all original inventories remain unchanged. This does not verify retail
saves, all profile families, a human menu journey or emulator-state restoration.
No validation-enabled claim is inferred merely from a clean application log;
the separate16-case Vulkan interface test explicitly enables validation.

Actual packaged desktop inspection revealed47 doubly encoded Spanish values.
The source already contained Latin-1 interpretations of UTF-8 bytes; keys,
placeholder parity and glyph availability could all pass while displaying mojibake.
43 corrected values match the pre-direct-opening catalog exactly; four newer labels
retain their words and regain intended accents.131 keys and provisional status
remain unchanged. ASCII JSON escapes and restored owned Unicode test literals
avoid terminal-codepage damage. Five exact bundled assertions fail before/pass
after correction. Actual production rendering now shows correct accents in Settings
and Home, with no game or library configured and no privacy-control changes.
The first discovery run expired at its supported diagnostic deadline without Apply;
that receipt is preserved as incomplete, not relabeled a normal exit or persistence
pass. A malformed target name in the first follow-up build command is also retained;
the corrected command builds the existing scene-viewer target without source or
compiler changes.

Current Spanish SHA256 is
`b835278fc6b4aaab989d87efa8682ead60a3eaa200f12e25ed003d1e86c9850e`.
The refreshed131-entry table is
`test-results/milestone29/20261225-portable-followup-01/spanish-review-131-encoding-fixed.html`.
No human linguistic review is claimed. Arbitrary Unicode/RTL/IME, native picker
selection/firmware correction, complete keyboard/physical-controller journeys,
other migration families and current full Release/Debug gates remain incomplete.
M29 remains NOT_RELEASE_READY with52 scoped verified entries and32 partial entries.
The earlier three hardlink-alias failures, prohibited disc-test exclusion and
all historical evidence remain unchanged. No emulator/dependency/state/disc-policy
change or M27.5/C1902 investigation occurs. Nothing is uploaded by this follow-up.

## December 25 direct-opening implementation and scoped qualification

[Direct game opening](DirectGameOpening.md) supersedes the old library-first
primary workflow. Library/setup remain optional. Complete default Release
build08 succeeds; its broad allowed selection records **166/169 passed, 3 failed,
0 skipped** in 1104.44 CTest seconds. The configured catalog contains170 tests;
`disc_native_observation` is not executed under the explicit M27.5 prohibition.
The two explicit Access Denied exceptions are intentional hardlink-alias setup
in file_publication/remaster_project. private_save_storage records only
CreateHardLinkW returning0, with its exact OS error unreported. These failures
remain preserved and do not establish a production publication defect.

The subsequent two-file UI parent-handoff correction passes **8/8 targeted**
Release tests, including actual Vulkan interface, native input, direct opening
and fresh owned capture. Its regression fails before the fix. Normal desktop
recent-game activation works across fresh processes, original/remaster display
works, and Scene Editor opens without a game and retains its parent's Home.
Native Windows picker opening/cancellation works; automated filename text entry
still inserts nothing, leaving successful selection and firmware selection
unverified. No permission error or application input root cause was established.

Original results are
`test-results/regression-workflow/20261225T162429Z-Release-ec950c1b900a/result.json`
and
`test-results/regression-workflow/20261225T164557Z-Release-93d4fd75af97/result.json`.
Private binary/source receipts and desktop evidence are preserved under
`test-results/direct-opening/20261224-01/`. Neither those targeted passes nor
baseline 82a4d0c's earlier hosted/core CI qualify a full current Debug/native gate.
Current 131-entry Spanish is provisional-unreviewed. M29 remains NOT_RELEASE_READY;
older checkpoints below keep their original historical scope.

## December 24 historical-controller migration on the current Release executable

The unchanged prior migration script revalidates the recorded directory/file
identities before copying and again after execution. Each of the two historical
M26 cases contains 14 files/402,999 bytes; originals are never supplied to the
application. The copied owned PS1 executable is the existing exact fixture, not
disc or retail media. No additional game coverage or M27.5 investigation occurs.

Both observation-on/off cases pass on the current Release application SHA256
`13ae4a58ec128387bfd923bd0c56cba9e74a56bb0af6cc04dd70a1bb3a01f998`.
Each reports progress3 at boot and continuation, 73 source steps, zero native
state calls, independent two-port input, affected-device-only disconnect,
reconnection preserving the other player, mapping-capture isolation, durable
calibration and explicit confirmation of weak virtual-device identities.
Controller preferences are semantically unchanged; copied raw cards, copied
historical evidence and original file/directory inventories are unchanged.
Vulkan readback succeeds, but this acceptance command does not request validation;
separate validated UI checks must not be conflated with these two runs.

The wrapper passes **2/2** in 3.986 CTest seconds/5.386 wrapper seconds, stable
inputs, using an isolated two-test catalog:
`test-results/regression-workflow/20261225T023925Z-Release-968e1b14dbd6/result.json`.
Its `FULL_CONFIGURED_SUITE` label means those two private registrations only,
not the project's 169-test milestone gate. Test bodies, serial execution and
timeouts are unchanged; only the application and disposable-copy root differ
from the prior catalog. Runtime receipts are under
`out/m29-migration/current-20261224-01/` and the catalog/review/logs under
`test-results/milestone29/20261224-migration-01/`.

The initial disposable-catalog configuration failed because Ninja was absent
from the default PATH. That failure is preserved. A new build directory configured
using the same explicit existing Ninja executable used by the original catalog.
No compiler, production CMake cache, security setting or assertion changed.

Controller menu operation, physical devices, retail/disc saves, other progress
families, installed-package migration, current-source Debug and full milestone
gates remain separate incomplete qualifications. Acceptance counts remain
**52 verified / 32 partial**, **NOT_RELEASE_READY**.

## December 24 primary-library presentation follow-up

The acceptance matrix remains **52 scoped verified / 32 partial** and
**NOT_RELEASE_READY**. The current uncommitted C++ delta is confined to
`CompatibilityWorkspace::library()`: scan/filter/selection/review remain
prominent; unchanged batch/scenario diagnostics move under a collapsed Advanced
header; the results field has a clearer visible label. Existing preflight,
path/integrity checks, request handlers and emulator behavior remain unchanged.
The limited source review and original sources are preserved, rather than
claiming that a hash update proves native behavior equivalence.

The Release application, `mrr_library_tests` and `mrr_launch_tests` build with
stable inputs and unchanged toolchain settings. The new application SHA256 is
`13ae4a58ec128387bfd923bd0c56cba9e74a56bb0af6cc04dd70a1bb3a01f998`.
The exclusive diagnostic selection passes **7/7**, 10.187 CTest seconds and
11.948 wrapper seconds, with stable inputs:
`test-results/regression-workflow/20261225T021902Z-Release-0c161192d442/result.json`.
It covers `game_library`, `launch_preflight`, `ui_navigation`,
`renderer_m29_library_transition`, `renderer_m29_native_input`,
`local_only_policy` and `emulator_scope`. The renderer cases use existing owned
fixtures and Vulkan validation; they do not qualify commercial gameplay or the
complete normal welcome-to-game workflow.

Actual desktop Tab/Enter navigation reaches Home and Game library and expands/
collapses Advanced. The first launcher attempt incorrectly included an unsupported
`--validation` argument and exited 2 before UI; that is a retained harness error.
Corrected before/after runs exit normally with unchanged owned NES source/copy
bytes. Automated text entry did not visibly edit the path field; active editing
was not reliably established. The user reports pressing Space before typing.
The cause remains unconfirmed, not a proven application defect. The Explorer
copy/paste attempt was stopped before pasting, and its window was closed without
moving/deleting files. The fourth attempt was closed through the isolated app's
observed native Close control. Its final receipt records exit 0 and unchanged
source/copy media. It did not complete setup or the launch journey; no preference
file was saved. Its Git-status comparison changed because the documented review
and acceptance updates were made while this isolated UI run remained open, not
because this receipt establishes an application source change.

The normal impact plan conservatively selects all 169 tests because this file
has no reviewed cosmetic mapping. That plan was preserved, not executed; it
includes the prohibited PS1 native-disc investigation. The explicit seven-case
run is diagnostic only, not a full-gate substitute or a regression-policy change.
New-source Debug compilation and final full gates remain pending; retained CI
Debug success at `f34b73c` does not qualify this newer local C++ change.

Evidence, unchanged-handler review, before/after screenshots and build receipts
are under `test-results/milestone29/20261224-primary-flow-01/`. No emulator source,
SDK, dependency pin, compiler/security setting, test assertion/limit or production
state/disc restriction changed. Physical-device qualification, the full primary
journey and the current Spanish human review remain incomplete.

## December 24, 2026 resumption

The goal is active; readiness remains **NOT_RELEASE_READY**. The current
84-item matrix contains **52 scoped verified / 32 partial** criteria. No broad
accessibility, gameplay, physical-controller or release qualification is inferred
from a model test. Earlier sections below remain historical to their source and
binary identities.

At main `f34b73c188a8ccaf89b036c03bf1d80c330cc88e`, five selected Release
UI/recording/project targets rebuild successfully using the recorded ordinary
Release environment, with unchanged compiler/dependency settings and stable
compilation inputs. The identified binaries pass this exclusive selection:

| Check | Actual result and scope |
|---|---|
| `ui_navigation` | Pass; production shell with an owned virtual SDL device, including disconnect with held South and new-device held-axis release/focus behavior |
| `ui_experience` | Pass; includes two approved diagnostic exports competing for one destination: exactly one wins, complete winner bytes survive, no staged file remains |
| `local_recording` | Pass; existing bounded AVI/PCM/publication contracts, not renewed physical-audio or maximum-size stress qualification |

The wrapper reports **3/3**, 8.893 CTest seconds, stable inputs:
`test-results/regression-workflow/20261225T014927Z-Release-573ef59b13da/result.json`.
Build identities and unchanged settings are recorded in
`test-results/milestone29/20261224-resume-01/release-target-build.private.json`.
The result names use UTC; the user's local date is December 24.

The application and scene viewer subsequently rebuild successfully at the same
compilation inputs. The existing actual Vulkan interface and emulator-scope
selection passes **2/2**, 20.789 CTest seconds, stable inputs:
`test-results/regression-workflow/20261225T015804Z-Release-53abdfe019d4/result.json`.
The interface artifact is
`out/build/m29-release-20261126-01/q/m29-interface/20261225T015806Z-be2ba48a/result.private.json`.
All 16 edit/restart cases report validation enabled and zero native calls. Both
high-contrast themes and requested scales 1/1.25/1.5/2 at observed display scale
3 yield proportional scales 3/3.75/4.5/6 and text sizes 39/48.75/58.5/78px.
Fresh-process preference restoration and the bounded single atlas pass.
The old four-times cap in the matrix was stale: current `effectiveScale` is
bounded at 12. No new scaling code was needed. Mixed-monitor transitions,
every legacy panel and physical HDR remain separately unqualified.
Build hashes are retained in `application-release-build.private.json` beside
the targeted build receipt above. Existing C++20 `u8path` deprecation warnings
remain unsuppressed; no compiler flags were changed.

Criteria 12, 13 and 38 now reflect these actual tests instead of their stale
pending notes. Physical hot-unplug, device assignment and all-console routing
are not qualified by the shell test. This metadata reconciliation changes no
production code or assertions and does not replace the remaining full gates.

The retained GitHub receipts and log hashes at current main verify core Release
38/38, core Debug 38/38 and successful application Debug compilation with no
C1902. Native jobs were skipped. These are separately scoped CI results;
no local Debug compilation was retried. See
`test-results/github-regression-fixes-main-20261127-01/completion-verification.private.json`.

The old complete local Release 169/169 and Debug 166/169 gates predate changes
to `CMakeLists.txt`, `src/profiles/ProfileManager.cpp`, `tests/Profiles.cpp` and
`tests/RemasterProject.cpp`. Their preserved source receipts therefore do not
prove a complete gate at current main. The Debug failures remain the maximum-size
recording producer-drain deadline, project-performance 180-second timeout and
native-disc read-child crash. No native-disc reproduction or M27.5 investigation
was performed. The stored failed recording session records a 9,495.8089-ms
maximum worker interval, but does not isolate CPU conversion, file I/O or
scheduling as its cause. No timeout, workload or assertion was weakened.

The user reconfirmed that Spanish has not been human-reviewed. The current
118-entry catalog differs from the earlier review request; a new static paired
table and exact SHA256 request are retained under
`test-results/milestone29/20261224-resume-01/`. Catalog metadata remains
`provisional-unreviewed`. Current primary workflows, high-DPI behavior, broader
copied-data migration, current-source portable/full native gates and physical
hardware still require their actual scoped qualification. Emulator authority,
pins, state/disc restrictions, project data and all historical evidence remain.

November 26, 2026. Readiness is **NOT_RELEASE_READY**. Milestone 29 remains in
progress; targeted results do not replace complete rebuilt Release/Debug gates.
The 84-item [acceptance matrix](../compatibility/experience-m29-acceptance.json)
distinguishes implemented scope from unverified integration and missing work.

## Latest phase5 findings — corrected Release and genuine Debug targeted passes

The human keyboard journey is **FAILED/INCOMPLETE**, not passed on normal exit0.
The user reported accidental exits from Escape, including after library scanning,
and a rejected relative output with a correct absolute owned-media path. The
reported output was `test-results/milestone14`; selecting an absolute sibling
produced the retained catalog without changing the source media.

New regression cases against unchanged production functions fail0/2:
`test-results/regression-workflow/20261126T200353Z-Release-073d5e074b92/result.json`.
Escape from a closed panel was unconsumed and could reach existing Mock/native
host exit handlers. A wholly nonexistent relative output can remain relative
after `weakly_canonical`, leaving the guard unable to compare it with the absolute
source. These are project frontend/path defects, not emulator defects.

The shared normal UI now consumes Escape down/up/repeat, lets active fields and
popups cancel first, and otherwise backs out or opens Home. Window-close events
still reach the unchanged owner/dirty-work checks. The scan validator resolves
output against the working directory before weak canonicalization; it rejects
empty paths and keeps the same source-exclusion condition. Equal/nested source,
traversal and Windows case-alias cases are tested; the original owned NES bytes
stay unchanged. Cross-volume output is not newly enabled or qualified.

The corrected failed-only Release run passes2/2:
`20261126T200637Z-Release-0478a5ea6ac6/result.json`.
The related Release selection passes11/11,118.630 CTest seconds,120.203 wrapper
seconds with stable inputs:
`20261126T201440Z-Release-27a03020ec88/result.json`.
All paths are under `test-results/regression-workflow/`. It includes current
actual UI rendering, native input, library handoff, launch, project protection,
photo recording, source inventory and the strengthened scan negatives.

A normal rebuilt Release window, with fresh owned private roots and no native
game/state, was inspected directly: Escape from setup opened Home, the next
closed the panel, and the next reopened Home while the window remained alive.
Alt+F4 explicitly closed it with exit0. This is actual desktop-tool input, not a
completed human fixture-launch journey. Exact build,
checkpoint and observation records are in
`test-results/milestone29/20261126-phase5-01/`.

Both Release trees rebuild. The ordinary developer-shell Debug build also succeeds:
565 frozen compilation inputs and88 binary hashes independently match. The same
affected Debug selection passes11/11 with stable inputs,261.549 CTest seconds and
263.481 wrapper seconds:
`test-results/regression-workflow/20261126T202148Z-Debug-97dcba18f9e0/result.json`.
Its build receipt is `test-results/milestone29/20261126-phase5-01/phase5-debug-build-verification.private.json`.
These are targeted passes; final complete current gates are still required.
Earlier full168/168 runs remain unchanged and
historical to phase4. No emulator, dependency, compiler/security, game media,
production state gate or PS1 disc restriction changes. The Spanish118-entry
catalog is unchanged and still awaits human linguistic review.

The corrected ROM-free production snapshot is
`out/m29-port/20261126T202855Z-cabe7d62/`, archive SHA256
`83e7bcf9142f9e1d6176d0f1c9e978edeed256f4b7c55be6f0eb00cae5d48f75`.
Its399 payloads plus manifest independently match extracted hashes. Only the
application, compatibility runner and scene-viewer binaries differ from phase4;
all pinned core/decoder DLLs and dependency notices remain identical. The
four-case private portable harness passes4/4,9.736 CTest seconds:
`test-results/regression-workflow/20261126T202955Z-Release-85f88b38bb1f/result.json`.
An additional private suffix-only precheck initially misclassified three exact
public renderer glTF `.bin` buffers as media. That failed record is retained;
their hashes match the source allowlist and old archive, and no archive content,
production assertion or security setting was changed to complete verification.
The new `test-results/milestone29/20261126-phase5-01/run-corrected-keyboard-check.cmd`
pins this package and current565 compile inputs; it creates fresh isolated roots
and never infers human workflow success from exit0. Human confirmation is pending.

During the corrected-package human retry, the reported source was the parent test
folder rather than its `media` child. The relative output resolves inside that
parent because the preserved launcher uses it as the child working directory.
Rejecting that configuration is correct and is distinct from the earlier valid
sibling-output defect. The exact media-child path was supplied without changing
the source-exclusion guard. The scan/launch journey remains pending. This also
shows that the legacy technical library/output controls need clearer recovery
guidance; passing path regressions alone does not prove a simple user journey.

The same packaged production application reads independent copies of exact old
M26 controller/card fixtures with observation on and off:2/2 passes,3.779 CTest
seconds, `test-results/regression-workflow/20261126T203039Z-Release-2e3661c6cd35/result.json`.
Existing read acceptance verifies native independent two-port inputs, disconnect,
reconnect, capture suppression, calibration, reversed arrival, explicit weak
identity confirmation and Vulkan readback. Owned fixture progress3 loads at boot
and remains3 with zero native state calls; preferences remain semantically equal,
both raw cards retain hashes and all original filesystem/content identities are
unchanged. Multiple earlier campaigns match the aggregate, so the baseline is an
exact current identity of the selected old complete case, not uniquely attributed
historical immutability. This is not a physical-controller test, retail/disc
qualification, a visual pixel oracle, a menu journey or all-family migration.
The production CLI does not request Vulkan validation; separately validated UI
tests above retain their actual scope. Acceptance56 remains PARTIAL.

## Phase4 retained findings

The complete current Release gate passes **168/168**,0 CTest failures/skips,
1043.072 CTest seconds and1044.752 wrapper seconds, with stable inputs:
`test-results/regression-workflow/20261126T184837Z-Release-ae3e1d2dc7bd/result.json`.
Its packaging output separately reports one nested unittest skip:
`test_linked_source_cannot_escape_allowlist` — `Host prohibits both symlink and
junction creation`. That subcase remains unverified; it is not a passing alias
test. Actual16-case UI probe reports validation enabled; benchmark reports
explicitly record validation disabled. Available validation and benchmark scopes
are not conflated. The genuine current Debug complete gate also passes
**168/168**,0 CTest failures/skips,1961.868 CTest seconds and1963.908 wrapper
seconds, with stable inputs:
`test-results/regression-workflow/20261126T190632Z-Debug-45b377737e6e/result.json`.
It preserves the same single nested packaging unittest skip. Source/test/binary
inputs stayed frozen during both runs, and all565 compilation inputs still match.
Project performance passes98.3141s Release/141.133s Debug under the unchanged180s
limit. Both configurations'16-case actual interface probes report validation
enabled. The combined receipt is
`test-results/milestone29/20261126-phase4-01/complete-release-debug-gates.private.json`.
There were49 scoped verified criteria at the refreshed package checkpoint;
ordinary-desktop alias coverage below brings the current count to51. Remaining partial/unverified criteria and
critical manual workflows keep the milestone **NOT_RELEASE_READY**. These single
successful complete runs do not erase older intermittent failures or establish
universal regression stability.

The Main-only host argument correction rebuilds both Release applications with
565 stable compilation inputs. It permits existing Mock smoke assertions with
explicit private roots and rejects duplicate or mixed native modes. The original
130-tick assertions remain unchanged. Scope is host integration (B), with no core,
media, dependency, timing or compatibility-gate change. Evidence:
`test-results/milestone29/20261126-phase4-01/host-parser-release-build.private.json`.

| Exact scope | Result | Preserved wrapper result under `test-results/regression-workflow/` |
|---|---|---|
| First portable harness |2/4; unsupported smoke/root invocation and incorrect ordinary missing-media exit expectation |`20261126T174215Z-Release-8e40a11ae5ca/result.json` |
| Corrected private portable harness |4/4; original smoke, bounded missing media, production rejection of test-only mode, four old project copies |`20261126T175146Z-Release-746d07aa2578/result.json` |
| Affected Release source tests |3/3; actual native input, library transition/negative command cases, scope |`20261126T175257Z-Release-dba060fd8595/result.json` |
| Historical owned progress copies |2/3; GB/CGB pass, default-card PS1 lacks required named selection |`20261126T183137Z-Release-163588ad0c77/result.json` |
| Historical named-card owned PS1 copy |1/1; unchanged production assertions including native counter pixels |`20261126T183519Z-Release-4a1ed408c5d1/result.json` |

These small harnesses are not the complete168-case project suite. The phase4
ordinary Debug Main build subsequently succeeds, independently verified against
565 inputs and88 binary receipts with only the expected Main binary changed from
phase3; affected Debug native-input/library/scope checks pass3/3. The earlier
phase3 Debug24/24 remains historical targeted evidence. Current complete Release
results for both configurations are above.

### Portable production payload and actual restart

The ordinary Windows execution of the unchanged registered `release_packaging`
passes1/1,1.490 CTest seconds, with **no nested skips**. Its previously skipped
`test_linked_source_cannot_escape_allowlist` is explicitly `ok`:
`test-results/regression-workflow/20261126T194636Z-Release-e3192b9232e5/result.json`.
The test script, production packager and CMake publication script hashes match
the full-run input identities exactly. This independently closes that specific
alias-rejection coverage gap; it does not rewrite the original two skips, replace
the full gates, change permissions or establish all arbitrary-data redaction.
The later human keyboard-only journey remains separate and in progress.

After both full gates, the corrected-guide snapshot is independently packed and
extracted under `out/m29-port/20261126T194206Z-3bd700f8`. Its399 payloads plus
manifest make400 files; all15 binaries exactly match the previously tested second
candidate. ZIP size27,171,791bytes, SHA256
`d980f998e5381169bb0e2adcdf8764524b0631b3f4b5e97ba9268f568d4e0f86`.
Its same four private portable scopes pass4/4 in9.329 CTest seconds:
`test-results/regression-workflow/20261126T194323Z-Release-31393b687695/result.json`.
This is a new package-payload qualification, not another168-test project gate or
a release-ready distribution. Earlier archives stay unchanged.

An extra one-off inventory guard initially misclassified required `LICENSE.N64`
by its `.n64` suffix and failed. The guard's defect and failure are retained as
`inventory-precheck-failed.private.json`; the exact notice is byte-identical to
the verified runtime and earlier archive. It is retained as a required notice,
with no production packager/test-assertion change and no ROM payload present.
Corrected independent integrity evidence is `archive-verification.private.json`.
The archive embeds the documented source snapshot at packing; later external
qualification records do not rewrite that immutable snapshot.

The second `BUILD_TESTING=OFF` candidate is independently extracted under
`out/m29-port/20261126T175052Z-44d34385`. All399 payload hashes match, with the
manifest making400 archive files total;
ZIP size27,165,830bytes, SHA256
`c41ac3e5ec622696d205a10884066464848632e549a125fc6ae5ab1a5d5583f6`.
It includes required notices and matching FFmpeg source/build materials,15
production binaries, no ROMs or test executables. Runtime tests used a child PATH
containing only Windows system folders; installed Windows/MSVC runtime support
remains a prerequisite. Process-module enumeration was inconclusive, not proof
of an empty module list or qualification of every Windows installation.

The actual application displayed setup with initially absent preferences. The
user physically saved1.20x/high-contrast dark, typed the empty owned library path
and advanced setup. Finishing saved its actual progress. Graphics/audio/controller
guidance alone is not proof those devices were configured. Local diagnostics
stayed at its existing default **true**; it was not toggled. The earlier assumption
that it defaulted off was incorrect and is corrected in current guides.

The user ran the ordinary desktop restart command and confirmed both readability
settings persisted and Ctrl+V worked in Home > Game library > Local game directory.
Saved preferences agree and normal exit is0. Original paste failure was in the
setup field, Mock workspace/tool-launched context; successful paste was a different
field/workspace/ordinary launch. Root cause remains **UNCONFIRMED**. No clipboard,
SDL, permission or security workaround was introduced. Evidence:
`out/m29-port/20261126T175052Z-44d34385/manual-first-run/` and
`ordinary-warm-20261126T182505Z-8d753bd8/human-observation.private.json`.
The tested archive/extraction stays immutable even when current guides improve.

### Actual startup/cache and bounded frame observations

The same extracted application and GPU produced the following existing F12
exports. They measure from application entry, exclude the OS loader and physical
scanout, and do not measure the time spent waiting for manual UI operations.

| Measurement | First run; missing project cache | Later warm project-cache run |
|---|---:|---:|
| First frame submission (ms) |896.4848 |532.7958 |
| First present API return (ms) |928.8666 |568.4103 |
| Renderer initialization (ms) |726.0411 |357.2294 |
| Reported pipeline creation;18 pipelines (ms) |367.616 |11.8001 |
| Advanced pipeline initialization (ms) |338.4451 |17.9067 |
| Cache bytes accepted |0 |361,843 |
| Render-call mean;512 samples (ms) |8.52662 |8.52655 |
| Previous-completed GPU mean;512 samples (ms) |0.14238 |0.14604 |

OS/driver caches are uncontrolled; setup/preferences differ, and this is one pair
on the observed RTX5080. Acceptance by `vkCreatePipelineCache` does not establish
a driver entry hit or a guaranteed speedup. No cache was cleared through the UI.
Selected output is SDR even though HDR surface capabilities are exposed. Physical
HDR remains unverified. Zero-valued inactive stages are not native-game/emulator
performance measurements. All14 requested performance domains are not yet qualified.
Both runs ended normally; warm preferences are byte-unchanged. Exact exports:
`manual-first-run/test-results/performance/startup-67654222399900.json` and
`manual-warm-performance/test-results/performance/startup-69925975834000.json`
under the second extraction's parent, with separate `window.json` files. Private
comparison report records hashes, cache scope and normal-exit observations.

### Historical normal progress, with fixture prerequisites kept intact

Exact currently recorded old file identities, ROM hashes and old acceptance
records are baselined before making independent private copies. No state payloads
or original save/card/controller directories are modified. Several old campaigns
match the old aggregate, so a unique aggregate-to-directory attribution cannot be
made. The baseline identifies the exact selected current originals instead of
claiming their historical immutability.

The packaged production app reads old GB/CGB battery saves: progress3 restores,
original native video hashes match, and normal host-save observation preserves
the frozen source state. The old default-card PS1 fixture reaches its named-card
requirement and fails: `Application progress acceptance: named card selection was
not created/restored through production launch preferences`. That fixture predates
the required `desktop-progress` named-selection metadata; its full visual result
is unqualified. This is a fixture-prerequisite mismatch, not established card
corruption or emulator failure. No assertion or card data was rewritten to pass.

A separate exact historical fixture already containing the named-selection
prerequisite passes the same production read assertions: progress3, native
counter pixels, actual Vulkan readback and zero save-state calls. Raw copied
cards, copied old evidence and original identities remain unchanged. These are
original owned GB/CGB/PS1 EXE fixtures, not retail/disc restoration or byte-identical
Vulkan oracle comparisons. Old controller directories contain locks rather than
authored controller profiles, so controller-profile migration is not established.
Baselines/copy receipts are in `test-results/milestone29/20261126-phase4-01/`;
runtime copies are `out/m29-migration/20261126T182401Z-6be860d1` and
`out/m29-migration/20261126T183459Z-6919f149`. Earlier failures remain preserved.

## Earlier phase3 findings

### Recording qualification and current failures

The later transitive Release selection passed **15/16**:
`test-results/regression-workflow/20261126T165425Z-Release-d4ab7242f3c8/result.json`.
The native-input case failed its actual foreground-focus readiness check, before
any source frames advanced. Its trace is empty and the initial/final observed
source-frame counters are zero. This establishes an environment/focus failure
for this occurrence, not native gameplay divergence. No focus assertion, source
initialization, input policy or emulator timing was changed. Earlier untraced
Debug input failures remain unconfirmed.

This selection passed the actual GPU recording-resize case, unchanged M28 photo,
recording/HDR and native-observation workflows, interface/core tests, publication
fault test and release/scope checks. Resize finalized the complete old-size AVI,
preserved exact source-reference pixels and continued actual 800x600 Vulkan
presentation. It did not invent a new-size frame inside the old-size recording.

An orchestration error subsequently started a targeted run before the incremental
build completed, causing `LNK1104: cannot open file 'Release\\mrr_scene_viewer.exe'`.
The build and 4/5 run are retained and **not fresh-build qualification**:
`typed-recording-diagnostics-release-build-01.log` and
`20261126T170257Z-Release-9db27065e9bb/result.json`.
After the runner exited, the sequential rebuild succeeded. The rebuilt diagnostic,
UI and two recording checks passed **4/4**, in 12.694 CTest seconds:
`20261126T170340Z-Release-62840aa9c12f/result.json`.
This does not erase the earlier native focus failure or qualify a complete gate.

The new boundary campaign found a real host-recording clock defect: floating-point
conversion selected index122 rather than123 at exactly4.1 seconds/30 FPS. A focused
requirement test preserved the failing123-frame result (expected124), then the
recorder's **host** timestamp indexing changed to integer whole-second/nanosecond
arithmetic. No emulator, device or native audio clock was changed. The corrected
unit, fault and five-mode bounded campaign passed **3/3**:
`20261126T163130Z-Release-00fb375b8587/result.json`.

| Owned recording case | Observed result | Limits of this evidence |
|---|---|---|
| Logical30/60 FPS | 3,600/7,200 decoded frames and5,760,000 PCM frames each; zero marker drift | Controlled timestamps; not two minutes of wall-paced execution |
| Actual wall-paced30 FPS | 120.655s child wall time;3,600 frames;56,390,774 bytes;0ms marker drift | 64x48 owned producer; no physical audio device |
| Actual wall-paced60 FPS | 122.025s child wall time;7,200 frames;438,105,974 bytes;16.667ms drift | 160x120 owned producer; same strict50ms A/V limit |
| Existing2047-MiB cap | 345 exact1920x1080 frames;2,146,184,554 bytes under2,146,435,072 | Actual file I/O, controlled11.5s video clock, audio disabled |
| Queue pressure | Queue reached4;4 drops reported; complete independently decoded output | Deliberate owned CPU-producer pressure, not native GPU performance |
| Audio epoch change | One discontinuity and32 explicit silent frames; source PCM unchanged | Recording boundary observation, not device-clock repair |
| Deliberate process interruption | Expected child exit23; nonempty incomplete staging retained; no final AVI/success metadata | Owned recorder child only; no emulator/native crash investigation |
| Simulated write/flush errors | Codes112/29; exact failure phase/message; nonempty closed partial retained; no final success | Local test translation unit substitutes its own API call sites; no OS hook, permissions or actual full disk |

The first wall-paced tests had an incorrect new producer assumption that every
timer wake must request a fresh frame. Both failures remain retained in
`20261126T163327Z-Release-33b054c7f908/result.json`; the size case passed in that
same run. The producer now follows the existing `wantsFrame` contract. Only the
two failed cases were rerun; both passed:
`20261126T163718Z-Release-34e30649e1c3/result.json`.
Duration, frame/PCM extents, byte limits, fidelity and50ms assertions remain intact.
Every AVI is independently parsed, including RIFF extents, headers, index entries,
full frame payloads, PCM format/clocks and final hash. Old failed media is retained.

Measured process CPU/peak working set are0.734375s/6,750,208 bytes for the wall30
case,2.28125s/7,397,376 bytes for wall60, and9.0s/61,722,624 bytes for the size-cap
case. These include the owned producer and recorder worker; they are **not** whole
application, native-game, GPU, system or general startup-performance measurements.

The actual normal Home menu now opens **Local video recording**, using the
existing catalog entry without changing Spanish review identity. An actual300%
desktop check exposed an undersized legacy recording window. Its initial size
now uses the application scale and its resizable bounds stay within the viewport.
The first manual run independently showed the strict1920x1080 rejection on a
3840x2093 render; that error and the unsuccessful clip attempt are retained.
After correction, the scrollable panel was usable in the ordinary1152x720 window.
A64-MiB clip started through Home, finalized at26 frames/30 FPS and64,864,342
bytes, and passed the **unchanged** M28 AVI parser. All41,600 decoded PCM frames
are silence, accurately reflecting this owned demo's absence of source audio;
this is not native-audio fidelity or a pixel-oracle comparison. Normal exit was0.
Evidence is under
`test-results/milestone29/20261126-phase3-01/recording-ui-dpi-20261126T171026Z-806b1256/observation.private.json`.
Native accessibility exposed the window frame only; no screen-reader success is
claimed. Typed recording errors now enter the path-free reviewed diagnostic
snapshot and survive renderer metadata refresh, without collecting exception text.

Explicit private project/controller/state/save roots also apply before media
selection and to a later Home-to-library handoff. Duplicate project roots and
conflicting save/no-save options still fail before creating rejected roots.
Defaults and native initialization remain unchanged. This supports isolated
normal-application and portable qualification without using existing user data.

The separate production tree configures successfully with `BUILD_TESTING=OFF`,
but its first fresh build stops generating the unchanged N64 fixture:
`homebrew/build_n64_demo.py` invokes the pinned Zig compiler and receives
`error: AccessDenied` (child exit1). This is not C1902 or an emulator failure.
The original `portable-release-build-01.log` is retained. No flags, cache/security
policy, filesystem permissions, dependency or fixture content were changed.
The supported next build runs in the user's working Native Tools environment.

The phase-3 helper's plan check succeeds with565 frozen compilation inputs. It
builds the two regression configurations plus that separate production tree,
records their executable/DLL hashes and source/settings stability, and executes
no tests or cleanup. It does not establish a build pass merely by being prepared.
Debug reconfiguration discovers168 cases, with exactly eight new names and no
changed existing160 definitions. New executable commands cannot be fully reviewed
until their binaries exist; no incomplete definitions were blessed in the policy.

The ordinary phase-3 helper subsequently completed successfully:
`interactive-phase3-20261126T172101Z-6c45dc49/result.private.json` under the private
phase-3 evidence directory. Release, Debug and the separate production Release
builds all exit0. Before/after/current565 compilation identities match, as do all
88 executable/DLL hashes per regression configuration and15 production hashes.
Selected toolchain/dependency/options remain unchanged and production testing is
OFF. Independent verification is `phase3-build-verification.private.json`.
This is genuine current Debug compilation, not Debug test qualification.

The subsequent affected Debug selection passes **24/24** with stable inputs:
`test-results/regression-workflow/20261126T172553Z-Debug-71ceb2fd70ee/result.json`.
CTest takes545.366s (548.968s including wrapper work). It includes all seven
recording cases, actual UI/native input and library handoff, both upgrade cases,
photo/HDR/display, diagnostics and release/scope checks. All four historical
projects pass with actual Debug Vulkan validation and unchanged originals. The
packaging entry still contains one nested host-denied link-creation skip; it is
not an unskipped link-alias qualification. Earlier failures remain evidence.

Debug's120-second30/60-FPS recordings independently decode3,600/7,200 frames and
5,760,000 PCM frames, with0/16.667ms marker drift under the unchanged50ms limit.
They explicitly count3,633/266 silent frames. The maximum-size case has345 exact
1920x1080 frames and2,146,184,554 bytes, below the unchanged2047-MiB cap. Logical,
pressure, epoch, interruption and write/flush cases pass as well. Private
`fresh-debug-recording-summary.private.json` binds these results to the actual
Debug child executable hash. This is not a physical-audio or full-game test.
The successful current native UI case does not erase the older observed
foreground-focus refusal or establish causes for earlier untraced failures.

After those binaries existed, the eight new Debug command/property definitions
were reviewed against their Release counterparts. Only build/configuration paths
differ; all prior160 definitions remain identical. No parallel permission or
timeout changed. The earlier discovery-only plan conservatively selected all168
but executed no tests and is not a complete gate.

No portable archive/launch, complete final gate, physical controller/HDR check,
completed Spanish review or broad performance qualification is established by
these build and targeted results.

### Pending portable qualification sequence

1. Verify the ordinary build result, frozen inputs, selected settings and actual
   runtime identities. Preserve any failure; do not package a partial build.
2. Use the existing release allowlist and notice/source verification to construct
   a new local archive from the production binaries. Pass no homebrew/ROM entries.
   Exclude firmware, saves/cards/states, captures, generated profiles, journals,
   caches, test results/executables and experimental native binaries.
3. Verify every archive entry and SHA-256, including required notices and matching
   FFmpeg libraries/corresponding source. Reject unexpected paths/content. Record
   archive, binary and source/dependency identities separately from readiness.
4. Extract to a fresh short isolated directory; recheck every extracted file hash.
   Launch from an unrelated owned working directory with explicit private roots.
   The demo atlas uses `SDL_GetBasePath()/assets/demo/robots.json`; it has no
   source-checkout fallback. Actual launch is still required to establish that
   packaged resources and native dependencies are usable.
5. Observe real first-run cancellation/setup/settings/restart through the normal
   UI. A fabricated preferences file cannot qualify first-run setup. Open only
   independently verified copies of the historical owned offline projects using
   the packaged viewer, then revalidate originals. Do not load production native
   states or infer normal retail progress from metadata equality.
6. Record actual results and remaining physical/accessibility/performance limits.
   A candidate containing `NOT_RELEASE_READY` documentation is an investigation
   artifact, not a published or qualified release. No automatic upload occurs.

### Earlier phase-3 checkpoint

The ordinary phase-2 builds subsequently succeeded for Release and Debug, with
all 542 reviewed compilation inputs stable and 86 executable/DLL identities per
configuration matching the recorded results. The affected Debug run then passed
**11/13**, retaining failures in `renderer_m29_interface` and
`renderer_m29_native_input`. One unchanged failed-only rerun passed **2/2**.
That rerun does not erase the failed run or establish its original cause:
`test-results/regression-workflow/20261126T155041Z-Debug-dbf9223692e6/result.json`
and `20261126T155439Z-Debug-8c3b3a257dac/result.json`.

A later Release UI failure captured actual SDL focus gain, Tab down, focus loss
and Tab up, with the window's real input-focus flag false. This confirms a
foreground-focus failure in that reproduced UI case. The original Debug NES
failure did not record those flags and remains **UNCONFIRMED**; its unchanged
isolated pass is not proof of the same cause. New testing-only observations record
frontend/window/ImGui flags without collecting arbitrary text or key histories.
The fixture now requests window raising through ordinary `SDL_RaiseWindow`, pumps
events and requires three observed focused frames within two seconds. It never
fabricates focus, enables background gameplay input or changes OS security. A
refused request or later lost focus remains a failure. Native readiness renders
the current scene/UI without advancing source execution; the original 120–165
source-frame campaign and input assertions remain intact.

The old effective UI scale cap was also confirmed to collapse nominal 150% and
200% on a 300% desktop. A new requirement test failed five proportional-scale
checks before correction. The bounded range now extends to 12.0, with one 104-pixel
Latin-1 atlas (observed 1024x1024, one font), reused across setting changes. Actual
300% desktop cases now render effective scales 3.0, 3.75, 4.5 and 6.0, with ImGui
text sizes 39, 48.75, 58.5 and 78 pixels. Pure scale calculations also cover 400%;
that is not physical 400% desktop qualification. Large pages scroll together;
confirmation labels wrap responsively. An intermediate Spanish Reload button
extended to y=857; its failed evidence is retained. The original 760-pixel bounds
assertions remain and now pass for all twelve layout cases.

The latest Release wrapper passes **10/10 targeted CTest entries** in 37.656
seconds (39.062 including wrapper work):
`test-results/regression-workflow/20261126T161024Z-Release-c9d3317546a5/result.json`.
This includes the UI/core, actual Vulkan interface, original NES input, library
handoff, historical upgrade, upgrade-driver contracts and three release/notice
checks. The release-packaging unittest still contains **one nested skip** because
the host denies both link-creation methods. CTest's successful entry does not
qualify that skipped link-alias case. No permission or assertion was changed.

Historical upgrade qualification opens independent copies of four exact older
owned cases: a M27 project with reviews/coverage, a M27 PNG-edited project, a M28
photo project and a retained M28 bookmark revision. It checks actual output
against independently decoded historical PNGs bound to the old draft/capture,
preserves old authoring/screenshot metadata and immutable history/blobs, and
rechecks every original source identity afterward. All four pass Release; all
originals remain unchanged. Evidence is
`out/m29-upg/20261126T161032Z-ffedc5a9/result.private.json`.
Release reports validation **false** for these ordinary viewer launches; do not
infer validation from the separate explicitly validated UI probes. This is not
normal cartridge/card progress, installed-package or all-format migration evidence.
The private identity baseline is opt-in through `MRR_M29_UPGRADE_BASELINE`;
default configurations do not silently acquire historical user-data dependencies.

The public runtime allowlist now includes ten M29 guides (including upgrade guidance),
README attribution and acceptance matrix, with matching CMake/archive positive
checks. No portable production archive has yet been built or launched. Current
phase-3 Debug compilation and complete final Release/Debug gates remain pending.
Spanish review and the remaining release, hardware, recording stress and full
launch-flow acceptance remain incomplete. Earlier sections below are historical
phase checkpoints, not claims that current source was tested by old binaries.

## Latest phase-2 findings

The user completed the ordinary phase-1 Release and Debug builds successfully,
with stable compilation inputs and no C1902 in the interactive Debug build.
The phase-1 wrapper checks passed 3/3 in each configuration. A separate interrupted
Debug selection is preserved as incomplete, not a pass: its configuration initially
selected Python 3.14 without the installed schema validator and discovered only
151 tests. Explicitly selecting the already-qualified installed Python 3.11
restored 157 tests without changing any Debug executable. Fourteen reported passes
in that interrupted selection do not qualify a full suite.

Phase 2 currently has a rebuilt Release application, viewer and navigation test.
The evidence-preserving wrapper passed **4/4 targeted tests**, with all 160
configured tests discovered and the remaining 156 explicitly excluded:
`test-results/regression-workflow/20261126T153748Z-Release-05d1fdc742c0/result.json`.
This is **TARGETED_ONLY**, not milestone qualification.

| Check | Verified scope |
|---|---|
| `ui_navigation` | Actual owned ImGui keyboard/gamepad model, now including one-shortcut return from a hidden authoring handoff; no physical-controller claim |
| `renderer_m29_interface` | Eight theme/scale/language configurations, each edited with owned SDL keyboard input and checked in a fresh child process; actual Vulkan readback and validation |
| `renderer_m29_native_input` | Original Signal Yard NES, pinned ares, observed source frames 120–165, public read-only input latch, held Right blocked in menu and until release, new Right reaches source; no state API requested |
| `renderer_m29_library_transition` | Actual primary Home keyboard navigation into the existing library, same isolated project root, successful registry ownership after handoff, no game loaded, Vulkan validation enabled |

The original library-entry failure remains at
`test-results/milestone29/20261126-phase2-01/library-transition-before-01/20261126T153436Z-868b91c0`.
Its exact frontend message was `Remaster project: project/registry is already open
for writing`. The old workspace was still alive during recursive library entry.
The corrected lifetime releases that owner before opening the new workspace and
uses the existing project exit/save/discard/cancel workflow. The original
shortcut regression also remains preserved separately.

Actual GPU swatches exposed disabled-text contrast failures that numeric source
palette checks had missed: minimum ratios 4.075 and 2.269. Two palette colors were
corrected; measured minima became 4.933 and 6.205 with the unchanged 4.5 threshold.
This verifies opaque palette samples, not every widget or physical display.

Nominal UI settings persist, but effective scale still saturates at 4.0. On this
host's reported 300% display scale, nominal 150% and 200% both reach that cap.
Full proportional high-DPI scaling remains **PARTIAL**. UI palette probes use
`--no-cache` to isolate that subsystem. Early long-path probes with the cache
enabled recorded a soft `MoveFileExW` path-not-found error; its cause remains
unconfirmed and is not a passing cache result.

Diagnostics now distinguish no prior journal from a clean previous exit, preserve
typed settings errors across renderer metadata refresh and reject Windows remote
or device export paths. Direct current Release checks passed 9 cases/160
assertions and four expected journal child-process outcomes. The latest navigation
case, project cancellation check and integration changes still need genuine Debug
recompilation. Broad persistent logs and assistive-technology support are not
claimed.

Spanish remains provisional. The user can arrange review of the exact 118-entry
paired HTML and catalog identity, but no completed linguistic review has been
received. The remaining sections below preserve the earlier phase-1 checkpoint;
their pending build observations are historical, not the current build result.

The related Release wrapper subsequently passed **9/9 targeted tests** in
81.924 seconds of CTest execution (84.345 seconds including wrapper work):
`test-results/regression-workflow/20261126T153919Z-Release-0964d2eee7fd/result.json`.
These are `ui_experience`, `renderer_m28_cache`, `controller_sdl_routing`,
`vulkan_project_native`, `diagnostics_process`, `emulator_scope`, `vulkan_smoke`,
`vulkan_arena` and `vulkan_profiles`. The project case includes the new exact
dirty-project request/cancel preservation check. The current navigation model
passes 9 cases and 22,096 assertions. All 28 regression-workflow contracts pass.
The cache success is the existing short-root acceptance case; it does not resolve
the distinct earlier long-path soft error. Older smoke registrations report
validation disabled; explicit validation is confirmed in the new M29 GPU cases,
not inferred for every test in this related run.

A build-only helper is prepared at
`test-results/milestone29/20261126-phase2-01/run-interactive-phase2-builds.cmd`.
Its reviewed plan rebuilds the existing Release and Debug trees with the existing
CMake/Ninja configuration and flags, checks 542 frozen compilation identities
before/after, records toolchain/dependency/test-interpreter settings and hashes
executables/DLLs. It preserves every run in a new private directory and runs no
tests. The request identity is
`a67fd92116f8c97da1fd82d3c66cf3e6bd59ff355c58f1de266dd1c01f717c9a`.
Actual interactive phase-2 results have not been received. Do not run the final
Debug gate against the old phase-1 binaries.

## Baseline and evidence preservation

The pre-change checkpoint records HEAD
`bddace8792a9e1386b77d8fd4c9fc3acf229eb43`, 1,382 source/configuration/report
identities and 867 pre-existing dirty Git entries. The latest same-runtime-source
full gates were Release **144/154** and Debug **146/154**, zero skips. Earlier M28
154/154 results remain historical; they do not erase those later failed gates.
No existing assertion, 50-ms A/V comparison, 180-second project benchmark,
save-state gate or native initialization is relaxed.

Private phase-1 evidence is under
`test-results/milestone29/20261126-baseline-01`. Every failed build/test attempt is
retained, including translation-key, slider-input, test-diagnostic, gamepad timing,
release-staging parity and scope-review failures. Corrected results remain
separate files. No storage cleanup or quarantine is performed.

## Executed phase-1 checks

| Check | Actual result | Scope |
|---|---|---|
| Fresh isolated Release UI/experience/viewer build | Passed | Independent targets, not the linked native application |
| Preference/localization/diagnostic executable | 9/9 cases, 158 assertions passed | Strict parsing, stale writers, palettes, persistence, catalogs, privacy, bounded journal/export |
| Owned SDL/ImGui navigation executable | 7/7 cases, 22,024 assertions passed | Tab/confirm/back, scale reload, 12 layouts, both catalog glyph sets, virtual pad/release/mapping, setup and reviewed export |
| Owned diagnostic child process campaign | 4/4 expected outcomes | Normal exit, deliberate `_Exit(23)`, fresh-process unclean detection, later clean exit; interrupted evidence retained |
| Release boundary Python tests | 17 passed, 1 skipped, no failures | Both staging/archive format exclusions, integrity/notices and original packaging contracts |
| Regression selection/evidence contracts | 28/28 passed | New tests remain exclusive; privacy/project obligations retained |
| Emulator source/interface review gate | 87 files and 4 negative cases passed | Review/hash gate only, not hardware equivalence |
| Adapter/build-source checkpoint comparison | 40/40 unchanged | Exact bytes against the pre-M29 workspace, not a new upstream archive comparison |

The packaging skip reports: `Host prohibits both symlink and junction creation`.
It remains unverified in this execution environment; no policy/permission change
or alternate security path was attempted.

The navigation model explicitly uses a hidden owned window, controlled 1100x760
layout/focus and a manually selected original virtual gamepad. Its background-input
hint is test-local and restored. Pinned SDL holds Guide release for at least
250 ms; the test respects that boundary instead of clearing the ownership latch.
It is not a physical-controller or real gameplay-input qualification.

## Desktop observations and accessibility

The actual owned Vulkan viewer showed first-run setup, keyboard cancellation,
Settings navigation and visible focus. A normal exit returned 0 and wrote the
separate clean marker. Its native accessibility query returned null. The recorded
scale-edit attempts did not establish a changed persisted value through the
desktop tool. A cropped 369x283 capture with an intermittent left strip does not
establish its cause or physical display quality. Broader desktop persistence,
GPU contrast, human screen-reader and physical-controller checks are unverified.

Spanish is a provisional 118-key primary-shell draft with no completed human
review. All bundled glyphs exist in the atlas, but arbitrary Unicode/RTL and full
legacy-workspace localization are not qualified.

## Build boundary and outstanding gates

The fresh complete application build failed in unchanged N64/PS1 owned-fixture
generation with Zig `error: AccessDenied`. Supported object-target compilation
also retained those dependencies and failed at the same boundary. No fixture,
cache, dependency graph, security setting or compiler option was changed to get
past it. This is not MSVC C1902, an upstream emulator failure or a linked-build
success. The independent renderer/UI targets compile normally.

The ordinary-shell phase-1 helper is prepared for the user. It finishes the
isolated Release tree and configures/builds a new isolated Debug tree using the
same documented toolchain and dependency-source overrides. It records commands,
exit codes, binary identities and before/after source hashes. No tests execute in
that helper. Until its actual results are inspected, native menu integrations and
Debug remain unverified.

Still required: actual primary library/preflight/launch/menu-return acceptance,
broader dialogs/hotplug/reconnect and hardware reporting, scoped human language
review, portable archive/clean-install and copied-data compatibility checks,
required recording/display campaigns, and complete rebuilt Release/Debug gates
with available Vulkan validation. Existing physical-controller-sensitive failures
must be recorded, not hidden by changed device-count expectations. M27.5 remains
interrupted; N64 and retail/disc PS1 production states and PS1 disc restrictions
remain unchanged.
