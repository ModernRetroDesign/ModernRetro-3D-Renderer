# Direct game opening — implemented, qualification incomplete

The primary workflow is **Open Game** → choose one local file → existing
identity/backend/firmware/remaster preflight → normal loading. A configured game
library, folder scan and first-run setup are unnecessary. This remains a
**NOT_RELEASE_READY** development snapshot; the acceptance limits below matter.

File → Open Game, Ctrl+O and the prominent Home button request the same native
SDL file dialog. Windows uses the pinned SDL native implementation. Its callback
copies bounded UTF-8 path text into an owned shared inbox; only the application
owner thread inspects or loads media. Cancellation changes no game/project.
Drops enter the same owner queue. A CUE with dropped track files selects the CUE;
the existing descriptor/member/hash/sector/path rules validate the related files.
Nothing reconstructs missing tracks or searches other directories.

Home offers Open Game, Open Remaster Project and Scene Editor, followed by
available recent references. Play and Remaster expose existing presentation,
project, controller and authoring actions. Tools retains optional library indexing,
setup, diagnostics, recording and development workspaces. Normal startup loads no
implicit game/demo. The former renderer demonstration remains available through
`--renderer-demo`; dedicated native demo/smoke commands retain their existing paths.
Builds without a supported native backend cannot open games.

Successful direct opening defaults to original presentation. Existing exact-target
installed-package activation and compatible profile selection remain available;
there is no new package loader or compatibility bypass. The existing loader checks
controllers, private progress preferences and remaster conflicts. A different
media/system/backend/version/commit target must pass inspection before the existing
project close/save/discard/cancel flow is requested. Cancel retains dirty edits and
cancels navigation. Opening another project while one is open still requires its
existing explicit close workflow.

Failures show blocking findings first. Missing firmware identifies the required
local BIOS filename and offers a native selector. The selected BIOS's containing
directory goes through the existing loader's filename/size/identity restrictions;
no BIOS is downloaded, copied, renamed or patched. Another local game/CUE can be
chosen when related media is incomplete. Technical findings remain expandable.
Direct CUE opening represents one disc; ordered multi-disc associations and group
cards still use the existing explicit game-set workflow. No association is inferred
from filenames, and PS1 disc gameplay/presentation restrictions remain in force.

Recent references use a separate private `mrr-recent-files` version 1 document,
limited to 12 entries and 65536 bytes. `RecentStore::load()` never probes referenced
media or scans folders; `remember()` merges under the existing exclusive lease and
atomic JSON utility. Entries contain local paths and exact game/backend metadata,
never ROM, BIOS, save, card or capture bytes. Opening revalidates identity. Missing,
moved or changed files produce a correction workflow without unrelated searches.
Corrupt history is retained. Existing project/preferences formats are unchanged.
Both packaging implementations reject the new private format even when renamed,
and reject its known file/lock names. Runtime networking is not introduced.

The Captured Scene Editor opens without a game or emulator execution. Its normal
window starts maximized, with an inspector bounded to the effective UI scale and
work area. Fixed qualification surfaces retain their original dimensions. Closing
its separate process leaves the parent's Home usable. In-process viewer focus
transfer still uses the existing workspace API. All workflows remain local.

## Requested acceptance evidence

Statuses below identify tested scope, not all-game certification. Private originals,
logs, source/binary identities and screenshots remain under
`test-results/direct-opening/20261224-01/` and the referenced wrapper results.

| # | Requirement | Status | Actual evidence / remaining limit |
|---|---|---|---|
| 1 | ROM from an arbitrary local directory | IMPLEMENTED_AND_VERIFIED | Exact owned Signal Yard NES copied independently outside the repository/library, normal preflight/load,100 ordinary source ticks and Vulkan output; normal desktop recent activation also loads it. No additional commercial coverage. |
| 2 | No configured library | IMPLEMENTED_AND_VERIFIED | Empty default library preference in owned native and fresh normal desktop runs. No seeded UI preferences. |
| 3 | No folder scan | IMPLEMENTED_AND_VERIFIED | Read-only frontend scan-request counter remains0 across Home, loading and rejected media in the native case. This is not a claim of zero filesystem IO. |
| 4 | Ctrl+O / native selection | PARTIAL | Actual Ctrl+O displays the Windows picker; cancellation works. Successful filename selection remains unverified because supported automated text entry inserted nothing, including one bounded focus retry. No permission error or confirmed application input defect was established. |
| 5 | Drag-and-drop | PARTIAL | Owned SDL drop → shared UI queue → real preflight/backend/renderer passes; CUE grouping and bounds have model coverage. Physical desktop dragging remains unverified. |
| 6 | Original without a remaster project | IMPLEMENTED_AND_VERIFIED | Original Vulkan readback in the native case; actual normal desktop original presentation, no project opened. |
| 7 | Compatible remaster selection | IMPLEMENTED_AND_VERIFIED | Exact owned profile selection produces distinct real Vulkan output; incompatible selection is rejected. F7 shows the compatible remaster in normal desktop gameplay. Other projects retain their existing qualification scope. |
| 8 | Missing firmware recovery | PARTIAL | Owned structural CUE is rejected before PS1 loading, with required BIOS finding and rendered correction UI; NES remains intact. Selecting real firmware through the OS picker is not qualified. No PS1 execution occurs in this negative case. |
| 9 | Unsupported files | IMPLEMENTED_AND_VERIFIED | Missing/unsupported paths reject without replacing the owned game; observed2048-byte RAM, native RGBA and source frame remain frozen. |
| 10 | Recents after restart | IMPLEMENTED_AND_VERIFIED | Genuine prior-process history copied independently, then two normal process launches with the same isolated private root. Actual recent clicks load the game; normal exits0 and original history/media remain unchanged. |
| 11 | Scene Editor without emulator | IMPLEMENTED_AND_VERIFIED | Actual empty editor launched before any game; fresh owned-capture tests open/render captured data in the separate viewer. High-DPI and parent-return fixes checked on the desktop. |
| 12 | Authoring tools remain accessible | PARTIAL | Play/Remaster/Tools retain entry points; existing graphics/audio/cinematic/project/reconstruction native tests pass. Every human authoring journey is not qualified. |
| 13 | Keyboard/controller navigation | PARTIAL | Keyboard/owned virtual-controller UI models and current native input isolation pass; desktop Ctrl+F1, F7 and repeated Escape work. Physical controllers and native-picker gamepad interaction remain unqualified. |
| 14 | Existing data intact | IMPLEMENTED_AND_VERIFIED | Owned ROM/history hashes unchanged, independent fixtures, strict project Cancel/Save regression and existing persistence tests. No cleanup or data migration performed; broad user-store restoration is not inferred. |

## Actual regression results and limits

Complete default Release builds07 and08 succeeded with source inputs frozen.
Build08's broad run selected169/170 configured tests: **166 passed, 3 failed, 0
skipped**,1104.44 CTest seconds. `disc_native_observation` was deliberately not
run because the user prohibits the interrupted M27.5 investigation. This is not
a full170-test gate. Original result:
`test-results/regression-workflow/20261225T162429Z-Release-ec950c1b900a/result.json`.

The three failures are intentional alias-rejection setup, not evidence of partial
production publication. No assertions or security settings were changed:

| Test | Exact observed failure | Classification / next step |
|---|---|---|
| file_publication | `tests/FilePublication.cpp:195`: `create_hard_link: Access is denied.` | Environment denies alias creation; preserve alias-rejection test and qualify in a supported ordinary environment. |
| remaster_project | `tests/RemasterProject.cpp:395`: `create_hard_link: Access is denied.` | Same explicit setup denial; production project/native package workflow passes. |
| private_save_storage | `tests/SaveStorage.cpp:116`: `REQUIRE(CreateHardLinkW(...))` returned0 | Alias setup failed, but no Windows error code was logged. The exact cause remains unconfirmed; do not infer Access Denied or a storage regression from that return alone. |

A subsequent two-file UI correction keeps Home behind the separate editor. Its
new regression fails before the fix, then build09 and **8/8** focused checks pass
(47.698 CTest seconds), including native input, actual16-case Vulkan UI/persistence,
scene capture and direct opening. Result:
`test-results/regression-workflow/20261225T164557Z-Release-93d4fd75af97/result.json`.
Actual desktop child closure also retains Home. The broad build08 result must not
be presented as a final-source full gate for this small follow-up.

The owned native direct case also observes unchanged RAM/native video/source frame
across rendering and rejected media. It exercises no state APIs. RAM equality alone
is not a restoration or gameplay-correctness claim. Earlier input-readiness, layout,
catalog-count, disabled-dialog and handoff failures are retained. A later native
input pass does not establish the cause of its earlier foreground-focus failure.

The dialog failure was a confirmed project configuration defect: SDL's DIALOG
subsystem was explicitly disabled, producing **SDL not built with dialog support**.
Enabling the existing module fixes API availability and displays a real native
picker. Pinned dependency versions, emulator sources/overlays and compiler/security
flags are unchanged. Native-selection text delivery remains separately unconfirmed.

Current Debug compilation/execution is **unverified**. Uploaded baseline 82a4d0c
passed genuine hosted Debug compilation and 38/38 public-core tests in Release and
Debug, with native jobs skipped; it does not qualify these newer changes. No Codex
C1902 investigation, manual Debug request, emulator repair or M27.5 investigation
was resumed. N64 and retail/disc PS1 production save states remain disabled.

The primary catalogs now contain 131 entries each. Spanish SHA256
`b835278fc6b4aaab989d87efa8682ead60a3eaa200f12e25ed003d1e86c9850e`
is still provisional and has no human approval. Physical input, complete native
picker/firmware workflows, full current Release/Debug gates and remaining M29
acceptance remain outstanding. README AI-agent attribution is preserved.


## Production-package follow-up and Spanish encoding correction

The current ROM-free production build (BUILD_TESTING=OFF) succeeds using the
existing documented configuration and unchanged compiler/security/dependency
settings. The initial new snapshot contains400 payloads plus its manifest;
independent hash/notice/privacy checks and five private portable checks pass.
An independently copied historical M26 installed registry/package/authoring
fixture also activates through the existing production launch-acceptance path,
advances the original owned NES fixture, distinguishes original/remastered Vulkan
output and rejects a wrong target. Original inventories and copied immutable
assets remain unchanged; no state API is exercised. These are scoped package and
migration checks, not a whole-project or all-system qualification.

Actual packaged desktop inspection then exposed47 Spanish values containing
Latin-1 interpretations of UTF-8 bytes. Matching keys/placeholders and available
font glyphs had not detected this source-data corruption.43 values restore the
exact pre-direct-opening text; four newer labels restore their intended accents.
No translation wording,131-key scope, locale identifiers or provisional status
changes. ASCII JSON Unicode escapes protect the resource against editor/terminal
codepage conversion. Two corrupted owned UTF-8 test literals are restored too.
Five new exact bundled-string assertions fail before the catalog correction;
after rebuilding, catalog/navigation/actual Vulkan interface/direct-opening
checks pass4/4 with stable inputs:
`test-results/regression-workflow/20261225T212205Z-Release-48dab2a51ac0/result.json`.
The negative result and every earlier archive remain preserved. The desktop
encoding-discovery run reached its bounded deadline without applying settings;
it is not evidence of successful Apply, persistence or normal exit.

A refreshed human-review table is
`test-results/milestone29/20261225-portable-followup-01/spanish-review-131-encoding-fixed.html`.
Human linguistic approval remains outstanding. Current Debug compilation, native
picker selection, physical input and the final milestone gates remain unverified.
No emulator code, dependency version, production-state gate or disc restriction
changed. See [Milestone29 verification](Milestone29Verification.md) for exact
production-package/migration evidence and limits.
