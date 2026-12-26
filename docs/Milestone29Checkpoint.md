# Milestone 29 work-in-progress checkpoint

Milestone 29 is **incomplete, paused and NOT_RELEASE_READY**. This document records
the controlled checkpoint requested by the owner. It does not authorize continued
implementation, repairs, repeated regression suites, workspace migration or a
GitHub Release. No emulator dependency or hardware behavior is changed.

## Preserved state

The inspected source baseline is `d9e5e791855859fc8ac2804a3c3d3ecb5442f775` on
`codex/m29-qualification-followup`. Local `main` and its last-fetched `origin/main`
both point to that baseline. There are no unmerged index entries or merge conflicts,
no staged changes and no non-ignored untracked files before this checkpoint document.
Three tracked files have existing evidence-only changes:

- `DEVELOPMENT_STATUS.md`
- `compatibility/experience-m29-acceptance.json`
- `docs/Milestone29Verification.md`

Those changes and all current source are preserved. Private results, reports,
working-tree patch, saves, projects, captures, packages, SDKs and build outputs
remain local and ignored. They are not part of a source-only Git checkpoint and
must be retained separately. No reset, cleanup, history rewrite or release occurs.

The latest ordinary-desktop native Release and Debug builds both succeed with
unchanged source/SDK identities. Debug generates real PDBs with ordinary Debug
flags. The existing production Release tree also builds with BUILD_TESTING=OFF.
This does not establish that the restricted Codex environment can build Debug.
No build/test/renderer process with the inspected names was visible at checkpoint;
that observation is not a complete open-handle or writer-ownership audit.

## Current failures and smallest safe next actions

| Tests/operation | Exact message or observed failure | Cause, provenance and recorded repair scope | Smallest later action |
|---|---|---|---|
| `savestate_storage` | `Save-state directory must be outside source checkouts` | Existing privacy guard in `src/emulation/StateFiles.cpp:69-75`; the M29 helper selects TEMP inside source. Fails in both current configurations. Three retained failed occurrences, including the invalidated helper run. Zero production repair attempts. | Leave guard/assertions intact. Obtain explicit authorization for an external private fixture root before rerunning this case. |
| `vulkan_savestate_gameboy`, `vulkan_savestate_ui`, `vulkan_savestate_audio`, `vulkan_savestate_cinematic`, `vulkan_savestate_ps1` | `Quick Save did not create a private slot: Save-state directory must be outside the source repository` | Same location conflict; three failed occurrences per test, including both current configurations. Existing narrow owned PS1 executable case does not enable retail/disc states. Zero production repair attempts. | Same bounded location decision; no workaround or new run at checkpoint. |
| First final-qualification helper | Excessive-path errors, Vulkan/other initialization failures and missing SNES input | M29 helper defects:132-character TEMP and override-only environment JSON replacing normal Windows variables. Two corrective helper revisions are recorded. The first bad broad run is preserved as87 passed/81 failed/1 skipped. | No additional repair: corrected normal-environment preflight passes8/8 in both configurations. Do not attribute every invalidated-batch symptom to an emulator defect. |
| `file_publication`, `remaster_project`, `private_save_storage` historical alias setup | `create_hard_link: Access is denied.` / failed `CreateHardLinkW` requirement | Execution-context restriction in intentional alias-rejection fixtures; hardlink denial predates M29. Some logs lack an exact OS error code. Zero permission or production-code repairs for these failures. Current ordinary-desktop cases pass. | Preserve the tests and original failures; no security or assertion changes. |
| Historical `remaster_project_performance`, `recording_m29_maxsize` | `Timeout` at180s / `Owned recorder child failed; original evidence retained` | Timing cause remains unconfirmed. Project timeout occurs in the pre-M29 baseline; the later maximum-size recorder failure is during M29. Current permitted runs pass. No dedicated repair of these intermittent failures in this resumption. | Preserve worker/deadline evidence. No repeated timing campaign now. |
| Historical `disc_native_observation` | `RuntimeError: on/read: exit=3221225477; session` | Unconfirmed native child failure. No crash-repair attempts or reproductions in this resumption. The diagnostic is prohibited and unrun in current selections. | Do not investigate or execute it. Preserve PS1 restrictions. |
| Native picker clipboard | User: `Typing works; only paste fails`; an earlier automation attempt returned `Cannot set a value for an element that is not settable` | Clipboard/automation symptom; application cause unconfirmed. Owned game was observed running, but successful selection mechanism is unconfirmed. Zero clipboard-code repairs; two bounded filename-entry attempts in the latest observation. | If separately requested later, compare one ordinary-desktop picker interaction. No permission or clipboard-security changes. |
| Earlier MSVC/PDB and Zig builds | `C1902`; unchanged fixture compiler `error: AccessDenied` | Codex execution-context limitations. C1902 predates M29; unchanged Zig prerequisite failures were observed during M29. Current ordinary builds and production Release build succeed. No compiler/security workaround. Exact lifetime retry count is unavailable. | Use retained ordinary-environment results; do not reopen Codex Debug investigation. |
| Earlier overlapping build/test | `LNK1104: cannot open file 'Release\\mrr_scene_viewer.exe'` | One documented scheduling incident during M29; testing overlapped linking. Subsequent sequential build/test succeeds. | Keep operations exclusive; no automatic repair/retry. |

Confirmed project/test defects corrected earlier include Escape exiting the app,
relative scan-output resolution, Scene Editor parent navigation, Spanish encoding,
portable command composition and owned recording-producer assumptions. The public
CI notice-byte and canonical-profile defects were corrected in `f34b73c`; current
hosted Release/Debug core checks pass38/38. Their failed results remain preserved.
Two later package-preparation helper errors (wrong helper-relative root and
classifying LICENSE.N64 by its suffix) are also retained; final verification uses
the exact historical notice/owned-asset identities and passes.

The historical record has no reliable per-issue lifetime repair-attempt counter.
The local private index records exact messages, registered commands, source
references and failure occurrences for97 test names (94 occur during M29).
It contains165 failure occurrences including27 pre-M29 occurrences;138 occur during
M29. These are failed test executions, **not** repair-attempt counts. Unknown repair
counts and causes must remain unknown rather than being inferred from reruns.

## Conflict classification

- **Git merge/source-edit:** no current merge conflict or unmerged index entry;
  no competing source version was overwritten.
- **Dependencies:** no version conflict or upgrade; emulator pins and restrictions
  remain unchanged. External SDK acquisition is a separate fresh-workspace prerequisite.
- **Build/test configuration:** confirmed state-location/privacy conflict and the
  corrected helper path/environment defects above.
- **Filesystem permissions:** historical hardlink/Zig denials in the execution
  context, not evidence that the user lacks ownership. No permissions changed.
- **Concurrency:** historical overlapping link/test incident; no matching active
  named build/test process observed now. Process observation is not proof that all
  possible file writers or open handles have been enumerated.
- **Runner setup:** withdrawn after the owner's rejection. It must not be revived.

## Audit of existing test execution

The local audit reads retained wrapper results only. The boundary is the goal's
creation time,2026-11-26T08:16:21Z. Discovery-only plans are not executed runs.

| Milestone 29 category | Runs | Recorded CTest stage wall time |
|---|---:|---:|
| Complete application Release selections |3 | Included in complete-run total below |
| Complete application Debug selections |2 | Combined complete-run total7401.879s |
| Broad but incomplete application selections |4 (3 Release,1 Debug) |4749.139s |
| Targeted/small portable or migration catalogs |79 |2966.477s |
| **Total local wrapper executions** |**88** |**15117.495s =4h11m57.495s** |

Including wrapper overhead gives15279.085s (4h14m39.085s). This excludes builds,
early direct unit invocations, CI, GUI/manual work and waits; it is not an exact
account of the entire approximately17.5-hour goal. The unexplained remainder must
not all be called test time. Fourteen pre-M29 baseline/workflow runs are separate:
one complete Release, one complete Debug and12 targeted runs,3378.452 stage seconds.
Across all retained local records there are102 executed result files and54
discovery/plan-only directories without a final result or standalone executed stage.

The five complete M29 application runs are:

- Phase4 Release168/168 and Debug168/168.
- Local-only Release165/169, followed by ordinary-foreground Release169/169.
- Local-only Debug166/169 (recording deadline, project timeout and native-disc child).

Later four broad runs exclude the prohibited diagnostic and are not full gates.
The latest Release and Debug selections each record163/169 passed,6 failed,0 skipped,
out of170 registered. Earlier failures never become passes retroactively.

No exact recorded source-and-artifact-identical full rerun group was established.
That does not prove every run was necessary: failed-context broad runs were
avoidable with an initial helper preflight, and five successive passing alias
reruns have the same reason with no documented new need (7.342s total). Full
selections also become expensive when significant later requests invalidate the
earlier final gate. This checkpoint starts no new test or build.

## Major-feature completion matrix

These labels describe major-feature scope; they do not replace the detailed
84-item matrix, currently54 scoped verified/30 partial.

| Feature | Checkpoint classification | Evidence and remaining limit |
|---|---|---|
| Keyboard accessibility | PARTIAL | Home/Settings/Tab/Enter/Ctrl+F1/Escape and owned input isolation observed; complete native-dialog/legacy-authoring journey unverified. |
| UI scaling | COMPLETE_AND_VERIFIED | Persistent scale and real rendered100/125/150/200% cases pass; all legacy panels/mixed-monitor hardware remain outside that measured scope. |
| High-contrast themes | PARTIAL | Both high-contrast palettes and rendered contrast tests pass; complete primary-screen/default-theme audit remains incomplete. |
| Reduced motion | PARTIAL | Persistent preference disables UI cursor blinking; complete decorative-motion audit is not established. Original animation remains authoritative. |
| Screen-reader integration | PARTIAL | Read-only semantic layer exists; no verified native UIA provider or real screen-reader support. |
| Controller UI navigation | PARTIAL | Owned virtual-pad navigation/hotplug/input isolation passes; complete physical-controller journey unqualified. |
| Localization | PARTIAL |131-key English/Spanish primary scope, fallback/Unicode/persistence checked; specialist English remains. Spanish provisional; human review indefinitely removed as a requirement by owner. |
| First-run setup | PARTIAL | Cancel/back/skip/progress/finish and settings persistence exist; graphics/audio stages mainly provide guidance rather than full selectors. |
| Direct ROM opening | PARTIAL | Implemented and integrated later by783d3ae: File/Open Game,Ctrl+O,Home/drop routing,recents/preflight; actual picker/firmware/drop/physical-input qualification incomplete. |
| Compatibility dashboard | PARTIAL | Existing statuses/preflight and simpler library layout retained; all contextual error/native journeys not verified. |
| Local diagnostics | PARTIAL | Bounded allowlist,preview/consent/export model/process tests pass; complete ordinary-desktop export/failure journey pending. |
| Privacy protection | COMPLETE_AND_VERIFIED | Tested bounded redaction/explicit local consent/private-package rejection and local-only policy; no universal forensic/privacy certification claimed. |
| Windows release packaging | COMPLETE_AND_VERIFIED | Current ROM-free400-payload archive,15 binaries and notices verified;5/5 bounded portable checks. Package creation is not release readiness/publication. |
| Clean-install verification | PARTIAL | Fresh isolated extraction/system-only child PATH works; not universal clean-machine or complete native input qualification. |
| Release regression | BLOCKED | Current163/169,6 state-location failures; prohibited170th case unrun. |
| Debug regression | BLOCKED | Actual Debug build succeeds; current163/169 with same6 failures and prohibited case unrun. |

Direct opening was a **subsequent user-requested UI change**, not an assumed
original M29 requirement. Its actual source, tests and documentation are integrated
in this checkpoint. It supersedes library-first primary navigation without making
library indexing mandatory or waiving other M29 requirements.

## Recommendation and fresh-workspace limits

**C — stop and preserve a partial checkpoint for later continuation.** Current
work is valuable and buildable, but the native gates, complete primary journeys,
hardware/accessibility scope and broader migrations remain incomplete. Closing
the milestone or starting repairs now would misstate evidence or override the
owner's checkpoint instruction. The goal remains paused. No automatic continuation.

A Git clone preserves public source/history, not ignored local data or an executable
development environment. Keep the old workspace intact. Follow README,
`docs/EmulatorIntegration.md`, `docs/RegressionTestingWorkflow.md` and
`cmake/Dependencies.cmake` for existing prerequisites. MSVC/Windows SDK,CMake/Ninja,
Python and Vulkan tooling/runtime are external. Hash-pinned FetchContent sources
are acquired separately. Optional native ares v148 (`0aafd85789215e84e1e43415c07d4c88461b7899`),
SameBoy1.0.5 (`ea667ad79aa28409f034b1fd6da7304e1844750d`) and narrow FFmpeg8.0.3
SDKs are not included in source. Their licenses/corresponding-source requirements
still apply. No private BIOS/media/environment or generated SDK/toolchain is published.
N64 and retail/disc PS1 production states remain disabled; PS1 disc restrictions
and the prohibition on M27.5 investigation remain unchanged. Preserve README's
AI-agent-under-human-supervision attribution and free/open-source identity.
