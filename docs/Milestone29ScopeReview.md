# Milestone 29 scope review — phases 1 and 2

This is a source/interface review. It is not native behavior-equivalence evidence,
a passing full regression gate, or release qualification.

| Change | Class | Reads | Writes |
|---|---|---|---|
| Interface preferences, catalogs, scale/themes, setup and semantic observations | A | Owned settings, UTF-8 resources, SDL/ImGui public UI state | Private settings/progress, renderer UI styling and bounded item observations |
| Typed diagnostic preview/export and local session journal | A | Explicit build/renderer numeric observations and owned marker files | Bounded local JSON, reviewed no-replace export; no media/memory/card/save/log collection |
| Main and ConsoleSession menu routing | B | SDL events, existing capture flags, existing workspace availability | Frontend input ownership, queued presentation/workspace actions and an explicit menu-only library entry |
| ConsoleControllers `capturing()` | B | Existing application-owned `capture_` optional | Nothing; no device assignment or native controller change |
| Compatibility library tab/default field and project starting-directory fields | B | Existing UI/catalog and explicitly stored private path text | UI selection/text only; no automatic scan, launch, registry migration or project rewrite |
| Authoring scale helpers and project navigation ownership | A/B | Existing UI scale and font state | ImGui layout/font/navigation settings only |
| Existing cinematic/audio/environment/art panels reached from menu | A | Existing presentation editor state | Existing editor actions, through the same owner-thread workflows |
| Release privacy checks | A | Allowlisted staged/runtime content | Rejection of private UI/session/diagnostic formats, including renamed small JSON |

The nine changed existing integration-inventory entries were reviewed before
refreshing their scope hashes. Their previous policy is preserved privately.
The added controller accessor observes UI capture only. Mapping consumes its
events before application navigation; release is required before navigation or
game input resumes. Pinned SDL's 250-ms Guide release boundary remains intact.
Start is never an application-menu shortcut. Guide requires explicit opt-in;
Ctrl+F1 preserves the existing F12 performance shortcut.

Menu-only library entry omits the old implicit demo load until the user selects
media through the existing library/preflight. It does not force core state,
alter initialization after a selected load, execute extra source frames, or
modify timing, memory, devices, serializers or game content. Existing acceptance
entry points leave the new shell disabled. Their actual rebuilt regressions are
still required; source review alone cannot establish preservation.

No upstream instrumentation, SDK overlay, emulator algorithm, dependency pin,
production state gate, PS1 disc restriction or comparison tolerance is changed.
N64 and retail/disc PS1 machine states remain unavailable. M27.5 and the Codex
Debug compiler-environment investigation remain untouched. No class C change is
introduced; unbuilt main-application integration stays unverified pending the
ordinary interactive build and regression gates.

## Phase 2 review

The phase-1 paragraphs above describe that earlier checkpoint. The user has since
built both complete phase-1 configurations in the ordinary developer shell.
Phase-2 native/application changes require a new Debug build; the earlier Debug
success does not verify them.

Exactly five existing inventory entries changed after phase 1: `Main.cpp`,
`ConsoleSession.cpp`, `ConsoleSession.hpp`, `ProjectWorkspace.hpp`, and
`ProjectAcceptance.cpp`. Their complete deltas were reviewed before updating
their inventory hashes. The prior policy and phase-1 sources remain in private
evidence. No adapter, SDK, overlay or emulator-core identity was refreshed.

- **B, owned input observation:** the testing-only NES case selects the exact
  existing Signal Yard ROM hash and normal initialization. It sends SDL keyboard
  events through application routing and scheduled updates, reads the original
  fixture's input byte through public `readMemory`, and observes `frameNumber`.
  It never writes memory or invokes a save-state API. Explicit isolated roots,
  no saves and no connected gamepads are required. This demonstrates that held
  menu input is withheld until release in that tested fixture; it is not replay,
  retail compatibility, physical-controller or gameplay-equivalence evidence.
- **B, workspace lifetime:** actual Home-to-library keyboard navigation exposed
  two frontend workspaces attempting to own the same installed-package registry.
  The old demo scope now ends before creating the library workspace. The existing
  project exit workflow mediates dirty projects, including cancellation. Narrow
  read-only accessors expose existing frontend storage/exit status. No native
  game is loaded by the library-entry test. Renderer texture cleanup belongs to
  that ended presentation scope.
- **B, existing authoring acceptance:** an additional dirty-project request/cancel
  check requires the exact accepted editor data to remain intact, with existing
  native read-only `Frozen` checks. Existing comparisons are unchanged.
- **A, UI/presentation:** actual Vulkan palette measurements prompted two disabled
  text-color corrections; thresholds remain 4.5 for text and 3.0 for focus. A
  hidden authoring handoff now reopens Home with one menu shortcut while retaining
  input ownership. The new GPU tests use actual ImGui controls, canonical SDR
  readback and owned SDL events. They do not invent native frames or screen-reader
  semantics.
- **A, diagnostics:** first-run journal absence is explicitly `noPrevious`,
  settings/export/journal failures are typed and path-free, and Windows export
  rejects remote/device paths. Existing OS security, file publication integrity,
  privacy boundaries and size limits remain intact.

The three new GPU registrations are explicitly exclusive, with fixed bounded
timeouts and unique private result roots. Only those three new Release test
definitions were added to the reviewed catalog; all previous 157 Release
definitions remain identical. Current Debug definitions/build and complete gates
remain outstanding. No class C change is introduced. High-DPI scale saturation,
human Spanish review, native accessibility and broader launch/release qualification
remain explicitly incomplete.

## Phase 3 review

UI scaling/layout/font-atlas corrections and explicit public documentation
allowlisting are **A** changes. The effective scale remains bounded at 12, the
atlas is created once, and all original confirmation-visibility and contrast
assertions remain. No game image, source camera, native frame or original PCM is
changed to accommodate the interface.

The sole changed existing integration-inventory entry is `ConsoleSession.cpp`:
its **B** testing-only branch observes existing frontend focus/ImGui flags,
routes the same events and uses the ordinary SDL window-focus request before
the unchanged NES source-frame campaign. Readiness performs presentation calls
without `session.update`, core stepping or serialization. Refused/lost actual
focus fails; no synthetic focus or background-input/security policy is used.
The exact delta was reviewed before refreshing only that entry's hash.

The historical upgrade driver is **A**, accepts an explicit bounded private
inventory of owned fixtures, rejects changed identities/aliases, independently
copies selected old projects and never opens originals in the viewer. Actual
rendered output is compared to source-bound historical PNG pixels, including
edited/photo states for which the viewer has no embedded base-pixel oracle.
This separate historical image oracle does not relax an existing comparison or
grant unavailable native reconstruction/gameplay status. Original source and
immutable history checks are mandatory. Release and Debug validation states are
reported independently. The new tests remain exclusive; no CPU parallel-source
hash was refreshed. No emulator source, overlay, dependency, state gate or PS1
disc restriction changed.

### Phase-3 recording and private-root follow-up

The recording timestamp correction is **A**: integer arithmetic maps an existing
host monotonic duration to the recorder's30/60-FPS output index. It reads no core
memory and changes no source device/emulator clock, native PCM or execution.
The focused4.1-second test failed before correction; strict frame/PCM/A/V and
size comparisons remain intact. Queue pressure, write/flush simulation and abrupt
exit belong only to owned recorder test processes. The fault executable locally
substitutes its own compilation-unit API calls; it installs no OS hook, changes
no disk/security policy and is excluded from production packages.

Recording menu dispatch, viewport-bounded panel sizing and typed path-free runtime
diagnostics are **A** presentation/interface changes. Explicit private-root parsing
and forwarding to a later library handoff are **B** frontend storage integration.
Only the reviewed `Main.cpp` and `ConsoleSession.cpp` integration identities were
updated; no adapter, SDK, overlay or upstream inventory hash was refreshed.
Both argument orders and duplicate/conflicting-root rejection retain their checks.
Default storage selection and console initialization semantics are unchanged.

The latest native UI failure is an observed foreground-focus refusal **before**
source execution, not an upstream defect. The accidentally overlapping build/test
run is retained as unqualified. Sequential rebuild/tests, actual manual recording,
closed failed partials and independent strict decoding are documented in the
verification report. This scope review does not turn targeted success into a
complete Release/Debug gate or screen-reader/retail/hardware qualification.

## Phase4: portable qualification and host CLI isolation

The production archive has no ROM entries and contains only the exact reviewed
public/runtime/decoder-source set. Verification checks all399 inputs and new
independent extraction hashes, the15 production executable/DLL identities,
README attribution and the explicit NOT_RELEASE_READY matrix. Static PE imports
show no Debug CRT requirement. Runtime testing narrows only the child process's
PATH to the ordinary Windows system folders; it does not change OS security,
permissions, compiler flags or system configuration. This tests absence of
developer-path dependencies, not universal Windows compatibility.

The first four-case portable harness retains two failures. The legacy standalone
Mock smoke command rejected combined private-root flags; the normal missing-media
command intentionally retained its interactive error UI rather than exiting.
These were unsupported harness assumptions, not native-emulator findings.
The latter case now uses the existing bounded console-smoke command and requires
its exact MISSING_REQUIRED_MEDIA load failure. The former motivates a narrow
**B** host-parser enhancement: accept existing `--smoke` together with explicit
private roots, reject duplicates and mixing with a native-console selection before
startup. The original130-tick smoke behavior and every original assertion remain.
No native initialization, stepping, video, memory, save/state or timing changes.

Only Main's source hash changes in the integration inventory. Inspection also
found character arrays accidentally stored as validation obligations in nine
existing entries. Removing those individual characters preserves every meaningful
named test/limitation and all other source hashes. The original metadata and exact
repair are retained privately. This metadata repair does not establish that any
listed test ran or grant scope/parallelism exceptions.

Phase3's genuine Debug24/24 remains historical qualification for its exact source.
Phase4 Release compilation and3/3 affected checks pass. The user's ordinary
Debug Main build also succeeds; independent verification finds565 unchanged
compilation inputs,88 matching binary receipts and only the expected Main binary
changed from phase3. Affected Debug checks pass3/3. Complete final gates remain
separately required. No original source/project/save/card or historical artifact
is replaced.

Historical progress qualification reads exact independent copies using existing
production launch/save interfaces (B); it changes no cartridge/card algorithms or
emulator state. The old default-card fixture's missing named-selection prerequisite
is retained as a failed case. A distinct historical fixture already satisfying
that prerequisite passes unchanged assertions. No native crash investigation,
retail compatibility promotion or PS1/N64 save-state enablement is involved.

Actual human settings/paste observations and existing F12 timing exports are
read-only qualification. No clipboard/backend workaround, privacy-setting change,
cache clearing, security change or inferred physical-HDR support is introduced.

## Phase5: confirmed keyboard and scan-output corrections

The shared-shell Escape correction is **A**. It routes an existing application
navigation key while preserving mapping priority and ImGui field/popup handling.
It reads/writes frontend visibility, focus and held-input ownership only, invokes
no core operation and never changes console timing or memory. Legacy diagnostic
commands with the application UI disabled retain their existing cancellation
behavior; normal interactive sessions no longer fall through to their host exit
shortcut. Explicit window-close owner/dirty-work handling is unchanged.

Absolute-base normalization of library output is **B**, frontend filesystem
integration. It adds no emulator call, source-media write, copy fallback, policy
change or cross-volume allowance. Empty paths are rejected, and the existing
source-exclusion guard is retained after canonicalization. Regression negatives
cover equal/nested source paths, traversal and Windows case aliases. The test
process restores its own working directory after its owned fixture; it does not
change the application/system working directory or permissions.

Both defects fail before correction and pass afterward;11 related Release tests
and actual repeated-Escape desktop observations are retained. These do not replace
the still-required genuine current Debug build, full current gates or complete
human primary workflow. No inventory hash was broadly refreshed, dependency or
core patch changed, or M27.5 investigation resumed.

## December 24 resumption: primary library presentation

The `CompatibilityWorkspace::library()` delta is **A**, presentation within an
existing **B** integration file. It relabels the results field, moves the filter
and existing launch-review control ahead of diagnostic options, and groups the
existing bounded batch/scenario controls under a collapsed Advanced header.
It reads existing catalog/UI state and writes existing UI selection/request
fields through the same handlers plus ImGui header state. No public schema,
storage field, media validation, preflight, core call or dependency changes.

The complete delta and normalized unchanged handler bodies were reviewed before
updating only this source entry's LF hash in the observation inventory. Its B
classification, public-interface obligations and named validation list remain.
The private before-source, before-policy and review receipts are retained under
`test-results/milestone29/20261224-primary-flow-01/`.

The Release application and library/preflight targets build with unchanged
settings. Seven targeted library/preflight/navigation/input/handoff/local-policy/
scope checks pass with stable inputs, including existing Vulkan validation.
Desktop keyboard navigation opens and closes Advanced and reaches the library;
it does not complete the setup-to-game journey. The conservative impact plan
still selects full coverage and was not executed: it includes the prohibited
native-disc investigation. No regression selection policy, assertion or deadline
was weakened. New-source Debug, complete final gates, physical gamepad and human
translation review remain unqualified. No emulator/SDK/serializer/timing, save-
state gate, PS1 disc restriction or M27.5 investigation changed.

## Direct-opening addendum — December 25

Open Game/Ctrl+O/drop routing, optional-library Home, private bounded recent
references and scaled captured-editor startup are A presentation/interface work.
The native dialog callback copies bounded local path text into a shared owned
inbox; it never accesses ImGui, a renderer or an emulator. The owner thread alone
reuses normal preflight/loading, exact backend/media identity, controller/card
preferences and installed-remaster validation. This is B frontend integration,
with no new upstream hook. Different full media/system/backend/version/commit
project targets retain the existing dirty-close/save/discard/cancel protection.

The scan-request counter reads/writes frontend request bookkeeping only. Owned
qualification uses ordinary existing NES load/ticks and read-only exposed RAM,
native video/frame and Vulkan readbacks. Its structural CUE missing-BIOS case
stops at preflight, while NES stays loaded; it never starts PS1 execution.
No state API is exercised by that direct-opening case. The separate existing
regressions retain their previous controlled-fixture scope.

The project explicitly disabled SDL DIALOG and linked its unavailable stub.
Enabling the existing pinned native module corrects configuration without any
upstream source/revision, compiler-flag or security change. Alias-setup denials
are not bypassed. The parent capture handoff retains Home until an in-process
owner explicitly transfers focus; the before-fix regression and after-fix desktop
and targeted evidence are recorded in [the direct-opening report](DirectGameOpening.md).

RecentStore lives in the existing experience layer, already dependent on projects;
no reverse dependency is added to core. It stores references/metadata only and
uses the existing exclusive lease and atomic JSON utility. Existing project and
preference formats remain unchanged. Packaging rejects the new private format,
including renamed suffixes. No runtime network package, telemetry, download,
account or upload is introduced. Emulator pins/overlays/hardware, production N64
and retail/disc PS1 state gates, PS1 disc restrictions and README attribution remain
unchanged. The M27.5 native crash investigation is not resumed. Native OS selection
and final current Release/Debug qualification remain incomplete.


## December25 production follow-up and encoding correction

Class A only:47 provisional Spanish values regain intended Unicode;43 exactly
match the prior catalog and four newer labels retain their wording. JSON Unicode
escapes change storage spelling, not catalog schema or meaning. Two corrupted
owned test literals are restored and five exact bundled-string checks are added.
No runtime parser, routing, lifecycle, input, validation, persistence, compiler or
dependency code changes. Read-only package verification and independent-copy
historical installed-data qualification use existing production interfaces and
strict comparisons. Original inventories, old archives and failed evidence remain
preserved. No emulator source, instrumentation overlay, state gate or disc policy
is modified. Native picker/hardware/human-language/full-gate limits remain explicit.
