# Local-only terminology and runtime verification

November 26, 2026. The policy/terminology change has scoped verification. Complete Debug
qualification remains incomplete. This does not promote M29 or resume its paused work.

## Changes and compatibility

User-facing scene/capture/photo labels now describe captured presentation, not
internet connectivity. The primary Spanish capture label no longer says
"without connection"; the catalog remains provisional and unreviewed.
Game-progress maintenance uses "unmounted" instead of "offline".

The viewer's window title is Captured Scene Viewer and its editing panel is
Captured Scene Editor. Existing ImGui IDs use stable suffixes where labels
changed. Native state restrictions, CLI options, serialized keys/scopes, schema
versions and historical files remain unchanged. Existing projects are not
rewritten. The README's AI-agent attribution is retained.

The decoder now rejects an incorrectly supplied SDK exposing non-file protocols
before opening media. Its existing file whitelist, pinned dependency, source and
license gates remain unchanged. No networking dependency was added or removed:
no unnecessary application network client was found in the reviewed source.

## Initial verification

- The six new source/catalog/policy checks pass. They review known network API
  entry points and link dependencies, decoder restrictions, translated labels
  and compatibility identifiers; they are not a comprehensive security proof.
- The source scope gate passes for all 87 reviewed integration files, including
  four negative self-checks. Three existing integration files changed only
  displayed text. No upstream emulator file changed.
- An inherited scope-record mismatch in CompatibilityWorkspace.cpp was preserved
  and separately reviewed. Its phase6 checkpoint matches the prior review hash;
  the current difference is frontend guidance, absolute output-path display and
  relocation of unchanged selection/launch controls. The source was not altered
  by this review; its class-B review receipt was updated after inspection.

The original and terminal-message Release/Debug builds succeeded with stable
inputs and unchanged compiler/dependency settings. The final smoke-route/test
corrections rebuild successfully in both Release trees and the genuine ordinary
Debug tree, with stable inputs and unchanged settings.

The first complete Release gate ran all **169** tests: **165 passed, 4 failed,
0 skipped**, with stable inputs (1114.21 seconds in the wrapper). It remains an
unqualified full gate. Its exact result is
`test-results/regression-workflow/20261127T015327Z-Release-89965f70fa56/result.json`.
A targeted pass does not change that result. The corrected full Release and Debug
gates were subsequently executed in the ordinary desktop; actual results and
remaining failures are recorded below.

## Required observations

Verify local application launch, an owned local game, remaster-project load,
captured-scene load/edit without an emulator, Captured Photo Mode, PNG/AVI output
and local diagnostics. Record connection observations with exact process/binary
identity and their limitations. TCP/UDP endpoint sampling does not establish the
absence of short-lived DNS/failed attempts; a genuinely disconnected launch must
be performed in an actually disconnected environment.

Debug compilation must use the user's working ordinary x64 Native Tools prompt;
do not retry the Codex C1902 investigation or change compiler/security settings.
Record actual full Release and Debug outcomes, including inherited failures.
Do not investigate an interrupted PS1 native crash or relax any assertion.

Private checkpoints, original failures and new evidence are retained under
`test-results/local-only-20261126-01/`. Nothing from storage cleanup is executed
as part of this change.

## Complete-gate failure review and corrections

| Failure | Actual evidence | Classification / action |
|---|---|---|
| `renderer_m29_interface` | `Ordinary foreground focus request was not granted; no synthetic focus or background input policy used`; `windowInputFocus=false` | Observed environment/readiness failure. Preserve strict foreground requirement and compare in the ordinary desktop. |
| `renderer_m29_native_input` | `Owned native UI test requires actual foreground focus; no source frames were advanced during readiness` | Observed environment/readiness failure, with initial/final source frame 0 and no input events. No emulator failure established. |
| `game_progress_workflow` | The single failing assertion expected `replaced offline` after the requested UI text changed | Update the expected phrase to `replaced while unmounted`; retain the same assertion and every byte/device/state check. |
| `vulkan_enhanced2d` | `HD HUD did not render outside native world target`, repeated in isolation; the failed path produced a 3840×2093 intermediate | Confirmed host qualification-route defect: `enhanced2dSmoke` was missing from the no-shell/no-user-preferences classification, so the inherited normal-window maximization also affected this bounded fixture. Add it to the existing smoke classification, preserve ordinary UI maximization, and retain every pixel assertion. A new non-maximized-window invariant catches future recurrence. |

The corrected Release diagnostic selection passes **3/3**: `local_only_policy`,
`game_progress_workflow` and `vulkan_enhanced2d`. The actual controlled output is
1152×720 again. Result:
`test-results/regression-workflow/20261127T021853Z-Release-89677ce2bae5/result.json`.
The original full and isolated failures remain intact. No emulator hardware,
timing, serializer, game bytes or dependency version changed.

Registration review accepted only the new policy test's exact Release/Debug
commands/labels/timeout; all 168 existing test definitions matched their reviewed
baselines. Its quick obligations were added, not substituted for other tests.
An initial policy self-check caught its missing subsystem pattern; that pattern
was corrected. The unchanged self-check plus new fixed-GPU-evidence test pass
**29/29**. The wrapper now archives the selected Enhanced 2D fixture's fixed
images/reports before reruns. A separate snapshot preserves the failed-size
artifact; older files in that directory are not misattributed as fresh failure
output. No assertions/time limits/compatibility gates were relaxed.

## Runtime dependency findings

Direct and delay imports were read from 22 current Release/production binaries
and 11 Debug binaries. The app/viewer, local command tools, media DLLs and native
DLLs were included. Only the pinned ares DLL imports a known networking DLL:
`WS2_32.dll`, ordinals 3 and 22. The local Windows DLL export table resolves these
to `closesocket` and `shutdown`.

The actual SDK source location is recorded in its CMake cache. The upstream GDB
server has a global object; its socket descriptors default to -1 and cleanup
helpers return for negative descriptors. The imported functions are cleanup,
not socket creation/startup/bind/listen/connect. No project adapter exposes a
remote-debug start operation. The source policy rejects adding one. This is a
retained, dormant upstream implementation detail, not a verified active server
or permission to patch the core. DLL imports alone do not prove absence of
dynamic loading or external OS/driver behavior.

The SDK's source/license/capability audit and the real local decoder tests pass.
The protocol whitelist remains `file`; the new first-use SDK protocol check is
exercised with the unchanged pinned FFmpeg build. Source inspection found no
application accounts, updater, telemetry uploader, remote assets client or network
initialization. URLs in notices/schemas are metadata or displayed information;
Vulkan texture uploads and owned console observation metadata are not internet
transmission.

## Observation environment and next supported check

The supported own-descendant process snapshot succeeds here. The first supported
`GetExtendedTcpTable` query returns **5, Access is denied**. It is not treated as
an empty connection table. No permissions, security settings or process
protections were changed, and no privileged trace or alternate bypass was used.
The completed Release gate ran without endpoint sampling after that refusal.

`test-results/local-only-20261126-01/run-desktop-validation.cmd` is prepared for
the ordinary x64 Native Tools prompt. It incrementally builds final Debug source,
asks the user to confirm a genuinely internet-disconnected environment, runs
bounded existing local workflows with read-only IPv4/IPv6 TCP/UDP owner-PID
observations, and then allows reconnection before complete serial Release/Debug
gates. It changes no adapter/firewall/security settings. An unavailable table,
short-lived request between samples, DNS/failed attempt or external OS-service
traffic is not silently promoted to verified absence. Actual disconnected and
ordinary-desktop results are recorded below. The script changed no network or
security settings.

The packaged README/user guides point to the existing packaged LocalDiagnostics
policy section; adding a source-only audit document does not create missing
runtime-package links. Historical reports and serialized identifiers are retained.

## Ordinary desktop results

The final ordinary Debug incremental build succeeds with unchanged settings and
stable frozen source. In a **human-confirmed internet-disconnected environment**,
all **13/13** scoped checks pass with stable inputs (69.04 seconds in the wrapper).
This includes actual local NES launch/native menu input, remaster-project and
capture load, emulator-free captured-scene editing, Captured Photo Mode, real PNG
and AVI output, diagnostics and the source/catalog policy. The two strict focus
fixtures pass without synthetic focus or changed assertions.

The ordinary Windows observer succeeds: **1,269** IPv4/IPv6 TCP/UDP owner-PID
snapshots cover **32** application processes. No application endpoints and no
observation errors are recorded. This verifies the scoped observation, not the
absence of every brief/failed/DNS/OS-service request. The observation report is
`test-results/local-only-20261126-01/observed-release-20261127T022301Z-01f822b5/observation.private.json`;
the 13-case wrapper result is
`test-results/regression-workflow/20261127T022301Z-Release-591807118a32/result.json`.

The ordinary desktop **complete Release gate passes169/169**, zero CTest skips,
with stable inputs (1005.62 seconds). All four cases from the initial failed gate
pass in this full run. Result:
`test-results/regression-workflow/20261127T022502Z-Release-45ccd3ada1e4/result.json`.
The complete ordinary Debug result follows. It is not a full pass. Original
failures and every earlier checkpoint remain intact.

## Final complete Debug result and remaining limits

The complete ordinary **Debug gate is166/169**, zero CTest skips, with stable
inputs (2292.02 seconds). All UI wording, corrected save-workflow and Enhanced 2D
cases pass. The three failures are:

| Test | Exact observed failure | Classification / safest action |
|---|---|---|
| `recording_m29_maxsize` | `Owned producer worker-drain bound exceeded`; the child fails after151.07s (CTest151.15s) | Unconfirmed host-side timing/throughput failure. Native execution/state calls are0. Clip and metadata remain private; metadata existence alone does not establish successful maximum-bound recording or integrity. Keep original workload and drain bound. |
| `remaster_project_performance` | CTest timeout at180.02s | Unconfirmed host/project performance failure. Retain the180-second limit and original workload; investigate separately before Debug qualification. |
| `disc_native_observation` | `on/read: exit=3221225477` | Unconfirmed native read-child failure in an existing regression. Preserved only; no native crash investigation, targeted reproduction, hardware change or upstream-bug claim. |

Full result:
`test-results/regression-workflow/20261127T024149Z-Debug-112a2268e386/result.json`.
The desktop driver records all stages and stable frozen source in
`test-results/local-only-20261126-01/desktop-20261127T022144Z-c1b6e3fd/result.private.json`.

A **single** isolated comparison selects only the two host timing failures from
that immutable full result. An explicitly labeled derivative selector records the
original result hash and excludes the native-disc case under the user's PS1
restriction; it is not an executed test report or a rewritten original result.
The comparison uses the same already-built Debug executables and recorded test
environment in the Codex execution context, with unchanged workloads and limits.
Both failures reproduce: maximum-size worker-drain failure75.94s and project
performance timeout180.02s (**0/2**, stable inputs). No further repetition or
speculative correction is performed. Result:
`test-results/regression-workflow/20261127T032135Z-Debug-564151a2a643/result.json`.
These observations do not establish a precise timing cause or an emulator defect.

Final binary-import audits cover22 Release/production and11 Debug binaries.
All21 runtime-DLL entries across the three trees match the initial audited bytes;
dependency pins are unchanged. All567 frozen compilation/test inputs still match.
No emulator, dependency, compiler/security setting, user save/project format or
production-state restriction changed. The original166/169 Debug result and the
initial165/169 Release result are never promoted by targeted results.

## Requested checks

| Requested check | Actual evidence / result |
|---|---|
| Launch without internet | PASS in the human-confirmed disconnected13-case ordinary-desktop run. |
| Launch a game from local files | PASS for the existing owned NES fixture, normal backend initialization, actual input/source-frame observations and fresh-process capture. No broader title claim. |
| Load remaster projects locally | PASS for local project tests and capture-project reopening; complete Release/Debug project functional cases pass. The separate Debug performance gate fails. |
| Open captures locally | PASS for immutable closure/identity checks and fresh processes. |
| Edit captured data without running the game | PASS for the separate captured-scene executable; it does not link/init the native backends. Legacy interfaces/formats are preserved. |
| Captured Photo Mode | PASS for actual camera/bookmark/photo workflows in both configured gates and the disconnected subset. |
| Local screenshots and recordings | PASS for scoped real PNG/AVI workflows and all Release recording cases. Debug maximum-size stress remains unqualified as stated above. |
| No automatic diagnostic uploads | Source/API/import review plus actual local diagnostic export/session tests pass; no uploader/service is present. |
| No runtime connections in tested workflows | No application TCP/UDP endpoints observed across1,269 samples/32 processes, with no observation errors. Complete packet/DNS/failed-attempt and external OS/driver absence is not established. |
| No misleading connectivity-mode labels | Source/catalog checks, embedded translation checks and actual ordinary UI cases pass. Stable internal IDs/serialized values/old reports may retain historical terminology. |

The local-only policy and terminology are implemented, with scoped functional
verification and a complete passing Release gate. **Complete Debug qualification
remains PARTIAL**. Further work should investigate host timing independently
without weakening limits; the native-disc failure remains under the existing
restriction against resuming the interrupted PS1 investigation. M29 remains
**NOT_RELEASE_READY**, Spanish remains provisional, and N64/retail-disc PS1
production save states and PS1 disc restrictions remain unchanged.
