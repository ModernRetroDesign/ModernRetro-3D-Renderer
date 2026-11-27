# Milestone 26 measured verification

November 23, 2026. **Overall PARTIAL.** All mandatory criteria are retained.
Disc visual continuation and repeatable clean regression qualification remain
partial; passing isolated diagnostics do not erase failed strict evidence.

## Final campaigns

| Private artifact | Actual executed result | Duration (suite seconds) |
|---|---|---|
| `final-release-01.xml` | 132/134; failed: progress_performance, snes_progress_process | 684 |
| `final-release-02.xml` | 131/134; failed: remaster_project_performance, ps1_progress_process, disc_native_observation | 877 |
| `final-release-affected-03.xml` | 8/8 | 107 |
| `final-ps1-isolated-02.xml` | 2/2 | 14 |
| `ps1-progress-diagnostic-repeat-01.xml` | 1/1; five consecutive strict repetitions in the retained log | 8 |
| `final-debug-01.xml` | 134/134 | 1532 |
| `final-headless-off-02.xml` | 32/32 | 159 |
| `final-headless-on-01.xml` | 33/33 | 168 |

Release's complete second run executes 50 GPU-labeled tests;
Debug executes 50. Application-free suites have no
skipped cases. The full Debug run has 0 skipped cases.
Available Debug Vulkan validation uses the existing renderer/layer path.
Release runtime smokes have validation disabled; they are not counted as Debug
validation. Results do not establish hidden-state or full-game equivalence.

The first full Release run catches two owned diagnostic defects: an unsupported
benchmark identity and an original SNES program omitting normal display-mode
initialization. Both are corrected in test code, with old source/ROM and strict
failures retained. SNES diagnostics show 256×224 versus 512×224 under native
random pseudo-hires power state; the original program now sets its intended
normal mode. No core seed, hardware implementation or comparison is changed.
Three consecutive strict four-process SNES runs then pass.

The second full Release run records a project-performance timeout while the
Debug build is also running; concurrency is context, not a proven cause. It
also records an off/read direct-bridge PS1 counter-image failure after expected
progress/card telemetry checks, and an unclassified failed capture-on disc read
child. The older temporary harness retains no native image/exit code for those
two failures. No black-screen, corruption, adapter or upstream cause is inferred.
Later isolated 8/8, 2/2 and five unchanged strict card repetitions pass. The
timeout case completes in 81.70 seconds in the isolated Release campaign.
Neither this nor a later passing run makes the earlier failures disappear.
The new harness retains owned media/cards, numeric process outcomes and logs;
native card-image failure diagnostics only read pixels and telemetry.

Actual full desktop campaigns also pass: 12 processes for DMG/CGB/PS1 progress,
four for two PS1 controllers, six launch cases including installed remaster
activation and 122 frozen published-observation checks. Four native N64 ports,
calibrated analog/triggers and neutral release pass with virtual devices.
Fixed NES/SMS/MD/GBA progress passes 24 native processes; SNES uses normal local
SPC IPL. Physical controllers and full manual widget sequences remain unverified.
See the completion report and per-system matrix for the exact device scopes.

## Performance and resources

`final-performance.private.json` uses the existing M19 bounded history and real
host/native APIs. Host measurements have no concurrent build/test. Store writes
are synthetic host data under distinct owned roots; native card initialization
and reload timings include the normal game-load lifecycle, not just file read.
Mapping batches contain 100 evaluations each. UI samples measure cached ImGui
CPU construction, excluding GPU and human interaction latency. Disc timings are
identity validation/native operations on the small owned CUE fixture; its visual
qualification remains PARTIAL. No large retail-disc or physical-controller
latency qualification is implied.

| Measured host stage | Samples | Mean ms | Maximum ms |
|---|---:|---:|---:|
| `backup-131072` | 1 | 26.5931 | 26.5931 |
| `backup-8192` | 1 | 1.4550 | 1.4550 |
| `cached-save-window-cpu` | 100 | 0.0494 | 2.5027 |
| `durable-write-131072` | 8 | 57.9969 | 67.0472 |
| `durable-write-8192` | 8 | 32.5961 | 94.1519 |
| `launch-preflight-owned-exe` | 8 | 0.9466 | 1.2934 |
| `mapping-100-evaluations` | 100 | 0.0095 | 0.0155 |
| `native-card-backup` | 1 | 25.3376 | 25.3376 |
| `native-existing-two-card-load` | 1 | 56.2666 | 56.2666 |
| `native-two-card-checkpoint` | 12 | 0.5318 | 0.5584 |
| `native-two-card-initialization` | 1 | 122.0040 | 122.0040 |
| `sdl-hotplug-add-and-events` | 4 | 0.0717 | 0.0880 |
| `sdl-hotplug-remove-and-events` | 4 | 0.0154 | 0.0180 |
| `sdl-poll-and-cached-map` | 400 | 0.0035 | 0.0091 |
| `store-init-131072` | 1 | 6.9850 | 6.9850 |
| `store-init-8192` | 1 | 12.0326 | 12.0326 |
| `unchanged-checkpoint-131072` | 32 | 0.1135 | 0.1400 |
| `unchanged-checkpoint-8192` | 32 | 0.1027 | 0.1227 |
| Disc `native-disc-and-card-load` | 4 | 367.0286 | 869.6667 |
| Disc `native-tray-eject` | 4 | 5.0281 | 8.4422 |
| Disc `validated-native-insert` | 4 | 17.5543 | 19.4869 |

The diagnostic process reports working set **67,932,160 bytes**,
private commit **149,090,304 bytes** and peak working set
**148,533,248 bytes**. These are whole-process local measurements,
not GPU residency or native-game memory alone. Unchanged checkpoints preserve
file modification time; only changed native payloads incur durable publication.
Native snapshots/attachment/tray operations remain owner-thread work, with no
background core calls or altered console timing. Real interaction latency and
large-library responsiveness remain unverified.

## Source, privacy and local release

`final-scope-03.private.json` passes all 73 reviewed integration files, unchanged
24 observation overlays, 3,633 ares and 637 SameBoy upstream files, three N64
metadata functions, 21 SNES functions/board database and unchanged MD/GBA storage
metadata. The progress-3 SDK DLL is
`33c8d75cdc3f1e17fab5a639ba411283fbc1ee76191d387fcc3f6a21548ac744`.
This gate is separate from runtime behavior evidence. No core/serializer/GPU/
timing patch, dependency upgrade, new runtime dependency or license change is made.

The final private archive contains **390** public files,
**25,066,338 bytes**, SHA-256 `4d22fd152c6b73f1a6120a040b9c8daade708a7bd487968a4999669074fd461e`. All extracted manifest
hashes/notices match. The extracted actual runtime passes original NES input and
art GPU smokes, and all 390 public inputs still match afterward.
The first extracted input attempt omitted the same background virtual-device
automation setting used by CTest; its failure/log is retained and the explicit
test setting is restored. Production focus suppression is unchanged. The archive
is local/private, not published or certified on a clean machine. Private progress,
controller/card choices, local disc records, commercial media/firmware/captures,
test programs and experimental probe binaries remain excluded.

`final-preservation.private.json` confirms nine protected source/notice files,
24 prior M25 evidence files, three older native SDKs, the baseline archive and
the three existing retail media digests. The three README attribution paragraphs
remain exact. This is not an exhaustive post-hoc hash audit of every private file.
Final source inventory/checkpoint identity is retained privately, with all
created/modified source names listed in `Milestone26Files.md`.

N64 and retail/disc PS1 production states remain disabled. New card/controller
configurations are not silently promoted; the existing exact cardless owned-EXE
exception remains separate. No old state/save/profile is migrated or repaired.

## Earlier checkpoints

| Artifact under private `test-results/milestone26` | Actual result | Scope |
|---|---|---|
| `baseline-build-release.log` | Pass | Unedited baseline Release build |
| `baseline-release-02.xml` | 109/110 | Existing binaries; the scope test caught live edits begun during this run. Not claimed as a clean full baseline pass |
| `baseline-scope.private.json` | Pass | Separately extracted untouched checkpoint, 40 integration files, 24 overlays, 3,633 ares + 637 SameBoy files |
| `progress-release-01.xml` | 3/3 | Shared file safety, original SameBoy regressions, game-generated MBC1 progress in fresh processes |
| `progress-affected-release-01.xml` | 30/30 | First-increment native/state/extraction/reconstruction/project/GPU checks |
| `native-defaults-release-01.xml` | 26/26 | Prior default peripheral configurations against additive bridge; five GPU checks |
| `adapter-progress-release-01.xml` | 4/4 | Production backend/session P1 card path, direct native path, Game Boy and storage |
| `cards-recovery-release-01.xml` | 8/8 | Both card ports through both layers, capture on/off, independent other card/pad, Game Boy, recovery, five real process-death boundaries and scope |
| `cards-affected-release-01.xml` | 34/35 | One intermittent original PS1 capture comparison failure; retained below |
| `ps1-regression-retry-01.xml` | 1/1 | Unchanged isolated PS1 rerun |
| `ps1-regression-retry-02.xml` | 8 consecutive passes | Unchanged isolated PS1 comparison, `until-fail:8` |
| `discset-unit-release-01.log` | 3 cases / 44 assertions | Ordered multi-disc metadata, identities, privacy projection and local wrong/missing/changed media checks; no native tray-continuation claim |
| `hot-media-release-01.xml` | 11/11 | Paused card profiles, active-transfer refusal, independent port changes, original native counter pixels, previous progress/recovery regressions |
| `input-profiles-tests-01.xml` | 1/1 | Initial private profile/validation tests |
| `input-router-tests-01.xml` | 1/1 | Initial two-device SDL routing/capture/disconnect |
| `input-native-tests-02.xml` | 2/3 | Test setup called graphics-capture configuration before media load; rejected correctly; corrected harness ordering |
| `input-native-tests-03.xml` | 3/3 | Private profiles, SDL routing, original PS1 progress via two SDL gamepads in four distinct processes, capture on/off |
| `input-ui-gpu-01.xml` | 8/8 | Existing Game Boy, NES, SMS, Genesis, SNES, GBA, N64 and PS1 Vulkan workflows after the controller-screen replacement |
| `input-final-tests-01.xml` | 10/10 | Expanded bounded profile parsing, scope defaults and native progress/input regressions |
| `progress-ui-tests-01.xml` | 2/2 | Explicit file transfers and production manager commands/draws around real PS1 progress; frozen native observations |
| `progress-inventory-tests-01.xml` | 15/15 | Device declaration/discovery/recovery, both card ports/layers, genuine process restarts, controllers, projects and release privacy |
| `progress-management-tests-01.xml` | 17/17 | Adds tested native host reconnect with other player held, modifier-safe transient keys, known checkpoint timestamps, scope and disc metadata |
| `disc-sector-tests-01.log` | Pass | 512 authored Mode-2/Form-1 sectors, EDC, P/Q, boot records and damage rejection |
| `disc-continuation-01` through `04`, `disc-continuation-off-01` | Strict visual failures retained | Ordinary BIOS boot/data checks reach the counter-pixel assertion; failure predates tray changes |
| `disc-standalone-02.private.json` | Same pre-swap pixel symptom | Existing independent pinned frontend, no extraction/state calls; absent cards remain a configuration delta |
| `disc-observation-01.private.json` | Data path verified; overall `PARTIAL` | Four processes, both discs read, prior disc reinserted, progress loaded after restart, unchanged cards; visual failures retained |
| `disc-saved-card-01.private.json` | Data path verified; visual results inconsistent | Six processes, including disc-one continuation using genuine saved cards, capture on/off; no synthesized state |

The native bridge SDK is separately retained in `out/m26-native-sdk`, at the
same ares pin and with unchanged upstream files/observation overlays. Its first
peripheral DLL SHA-256 is
`5ab82d41e25d4f062996701d1ba75d32e621cfcfcee87feecfab2ae886eb2d40`.
The original `out/m236-native-sdk` remains unchanged.

The controller source checkpoint is `out/m26-controllers-source.zip`, 1,101
known source files, SHA-256
`6b23aa521a4a8d14a3d265a97519bdaf9001b56aab6f5ec16db3f1faa0f0301a`.
The managed-peripheral SDK DLL/import library are separately retained in
`out/m26-native-evidence/managed-peripherals`; DLL SHA-256
`ef53666b7d5dc5b7e3608c39e1e2ac7aa774e9fe7c1869107dcba5f7a5351627`.
The next 1,108-file checkpoint is `out/m26-progress-management-source.zip`,
SHA-256 `db65d96d383e7ed8d7648f67c515c275e011eded7a7b5397d6ecff10ea0a34a7`.
`progress-management-scope-01.private.json` passes the 58-file integration
review, unchanged 24 overlays, 3,633 ares / 637 SameBoy files and unchanged
media derivations. Hash agreement remains a scope gate, not gameplay proof.

The native SDL campaign now explicitly reconnects player two to its saved
assignment while player one remains held. Both native controller reports remain
independent, and the native counter still displays three saved changes after a
fresh process. GUID-only virtual devices require explicit session confirmation;
physical-device qualification is not claimed. The immutable private report is
`test-results/milestone26/controllers-reconnect.private.json`. Short shortcut
chords completed between frames retain their original modifier context and
cannot become unmodified gameplay presses.

The save-manager campaign invokes production queued commands and renders its
real ImGui controls, freezing full published 2-MiB RAM, native video, PCM and
frame across save/backup/export/failed mounted import/detach/offline import/
reattach/new-profile/failed-profile requests. It does not count standalone host
byte fixtures as game progress, or render-only checks as a fresh desktop-process
acceptance. Those desktop and unified-launch campaigns remain pending.

## Unconfirmed intermittent PS1 presentation mismatch

The affected Release run fails only `ps1_native`, in the existing owned original
game's capture-on/off comparison. The first failed comparison is test index 1
(the second requested native frame step). Its recorded video digest differs;
the reported published RAM/audio digests match. Capture-on continues to produce
a fixed video digest in the failed run. Pixels, dimensions and boundary metadata
were not retained by this version of the test, so the exact visual appearance
and publication cause are unconfirmed. A black-screen characterization is not
established by this evidence.

Nine subsequent isolated runs pass without source or binary changes. The test
executable at this checkpoint has SHA-256
`c94bc670ff5c60e96665d0c38135d6a1e81823a07da9594a52b6edc04f7bff7a`;
both the imported SDK and deployed test DLL have the peripheral DLL hash above.
The test still compares the same three digests; no comparison was relaxed.
This evidence does not establish a gameplay failure, harmlessness, an upstream
defect or a confirmed adapter cause. It is retained as **D / unconfirmed
presentation mismatch**, not labeled `UPSTREAM_EMULATOR_LIMITATION`.

This is a cold-run observation comparison, not a successful machine-state
restoration test. All N64/retail PS1 production state restrictions remain.
No emulator fix, GPU synchronization change, forced initialization, seed,
serializer change or speculative workaround has been made in response.

## Later increment checkpoints

`application-controllers-02.private.json` passes all four full application
processes with real PS1 port routing and durable SDL profiles/reconnect/capture.
`n64-controller-tests-02.xml` passes its four-device native analog/trigger case
with capture on/off and disabled production states. The strict preserved/current
integration comparison passes 14/14 configurations across 28 cold processes,
80 identical-input calls each, within the explicitly published observation scope.
See the increment 11 scope/read-write account.

The fixed-cartridge checkpoint passes `cartridge-progress-04.private.json`:
24 processes, six original fixed-device fixtures, input-generated saves and
fresh native reload with visible progress, observation on/off. The focused
`cartridge-metadata-tests-01.xml` passes 8/8, including normal ares headless,
metadata boundaries, genuine cartridge progress, native hot cards, Game Boy,
progress workspace, store and launch checks. `cartridge-scope-01.private.json`
passes 69 integration files, unchanged overlays/upstream and verbatim MD/GBA
metadata. Progress-3 SDK binary at this checkpoint is
`33c8d75cdc3f1e17fab5a639ba411283fbc1ee76191d387fcc3f6a21548ac744`.
No runtime emulator dependency version is changed. Original program sources,
failed early fixture diagnostics and previous SDK/source checkpoints remain.
Dynamic-size EEPROM/RTC and unqualified protocols retain explicit limits.

The later `application-progress-01.private.json` closes the owned-fixture fresh
desktop-process gap: 12/12 application processes, DMG/CGB/PS1 EXE, observation
on/off, original-game write/read, real Vulkan readback, Game Saves window and
production queued save command. `launch-tests-02.xml` passes 7/7 launch checks,
disc metadata, progress-file tools, profiles/SDL, projects and release privacy.
The new library review/set controls and installed-registry launch composition
are implemented; subsequent full desktop evidence is recorded in the completion report. Disc data and
presentation are split in `Milestone26DiscInvestigation.md`; failed pixel checks
remain preserved. No complete disc-continuation qualification is claimed.

These historical increments are superseded by the final campaign summary.
Disc visual continuation, unqualified device variants, physical controllers
and complete manual widget sequences retain their explicit limits. A passing
diagnostic run never replaces failed strict qualification evidence.
