# Milestone 26 completion and qualification report

November 23, 2026. **Overall acceptance: PARTIAL.** The game-progress, input,
media-management and launch foundation is integrated. Critical desktop workflows
A (Game Boy), B (PS1 cards), C (multiple controllers) and E (launch/package
preflight) pass their bounded original-game tests. Workflow D has verified disc
data/card/no-reset continuity but inconsistent native presentation. Mandatory
criterion 23, clean regression qualification and strict new disc visual acceptance remain partial; they have not
been removed from the milestone. See the [66-row evidence ledger](../compatibility/game-progress-m26-acceptance.json).

## Architecture and actual user workflows

`PersistentMedia.hpp` is the common capability/device contract. The existing
`PrivateSaveStore.cpp` transaction engine now serves ares cartridge files, PS1
cards and SameBoy battery files. Saves use exact backend/system/content/device
identities under private user data. Existing SNES/N64 paths remain valid.
Named cards and explicit ordered game sets have separate private namespaces.
Project autosaves and package storage remain separate. No native machine state
is substituted for a game save.

The **Game Saves** window inspects the real backend's devices and queues owner
thread operations: checkpoint, verified backup, named card create/attach/detach,
private export/import, explicit raw import and offline recovery. The project
button is separately named **Save Remaster Project**. Offline discovery uses
immutable device declarations, not guessed raw-file sizes. Damaged files are
preserved; a backup is never silently substituted. Raw imports need explicit
identity acknowledgement because arbitrary native bytes do not authenticate
their originating game. See [Game Saves](GameSaves.md).

SameBoy uses the pinned public battery API before original game execution and
at normal checkpoints/shutdown. Ares uses normal cartridge/peripheral VFS resources
before power and the existing public node save boundary. Card files use the
native formatter and exact raw 128-KiB structure. An active native SIO transfer
refuses export/attachment changes; an idle transfer does not establish that an
entire higher-level game save has finished. Publication is atomic per device,
not across both cards. See [per-system qualifications](GameProgressCapabilities.md).

Private controller profiles persist validated keyboard/button/axis mappings,
calibration, sensitivity, inversion, triggers and per-game/player/device scopes.
SDL live instance IDs are not persisted. Serial/path identities are hashed;
GUID-only arrival needs explicit confirmation, and ambiguity disables routing.
Disconnect clears the affected player while preserving others; reconnect and
capture/focus suppression follow the same production router. Native interfaces
support the existing two-port consoles, four N64 ports and one GBA/SameBoy player.
PS1 remains digital; no DualShock, multitap, rumble or new accessory is added.
Physical controllers and the complete manual editor sequence remain unverified.
See [controller profiles](ControllerProfiles.md).

Ordered two-to-sixteen-disc game sets are separate from the tracks of one CUE.
They bind exact media identities and order, with explicit user association and
private local records. Normal public tray disconnect/allocate/connect operations
perform changes at a paused original-game change point. No reset/state load is
used. Wrong, changed, missing or cancelled choices preserve the actual tray
state and existing data. Source-disc-bound presentation/analysis is suspended
after insertion, retaining authored drafts and original output. Data continuity
is not complete visual qualification. See [disc controls](DiscMedia.md) and the
[preserved presentation investigation](Milestone26DiscInvestigation.md).

The existing library and `ConsoleSession::load` share one read-only preflight
and normal loader. It checks media/core identity, firmware, private progress,
cards, ordered members, native/host controller assignments, installed M25 package
targets/conflicts and asset integrity. Family-specific save qualifications and
variant gaps are shown before execution; the ordinary loader validates the exact
native device and writable transaction. Regional aliases use the existing
canonical private namespace. Configuration success never earns full gameplay
certification. Installed remasters still use the M25 registry/activation path.
An identified frontend bug confused analysis revision `v148` with a backend
commit; target construction/activation now check the actual version/commit.
Existing project files remain intact for explicit retargeting, not automatic
migration. See [launch checks](LaunchPreflight.md).

## Executed original-game acceptance

| Evidence in private `test-results/milestone26` | Actual bounded outcome |
|---|---|
| `application-progress-02.private.json` | 12 full desktop processes: DMG, CGB compatibility and owned PS1 EXE, write/read with observation on/off; three original saves, native progress acceptance, real Vulkan readback and queued Save Game Progress Now. PS1 creates a named card and restores its explicit selection after restart |
| `application-controllers-02.private.json` | Four desktop processes; two SDL virtual pads, distinct remapping/native PS1 ports, reversed arrival after restart, targeted disconnect/reconnect, other player's held input retained, capture suppression, calibration and genuine card progress |
| `n64-controller-tests-02.xml` | Four SDL virtual devices/native N64 channels; original PIF program reads independent calibrated analog/shoulder/trigger inputs and release, capture on/off; production states stay disabled |
| `cartridge-progress-04.private.json` | 24 native processes: original NROM battery, ordinary SMS SRAM, MD lower-lane SRAM, GBA SRAM and fixed 64/128-KiB Flash; three game saves, fresh load and native progress color, capture on/off. Flash exercises the first sector only |
| `snes-display-tests-02.xml` and its retained process logs | Three consecutive strict four-process original LoROM/8-KiB SRAM runs after the owned display setup correction; normal private SPC IPL, genuine progress and whole-image comparison. Initial failed fixture/image evidence remains |
| `disc-saved-card-01.private.json` | Six BIOS-booted owned-disc processes: both disc contents read, previous disc reinserted, progress reload, unchanged group cards, no reset. Pixel failures occur before any swap and remain `PARTIAL`; standalone pre-swap reproduction has a card-configuration delta |
| `application-launch-02.private.json` | Six desktop cases: missing media, missing firmware, N64 state gate, damaged installed asset, exact-target package review and native execution with installed remaster. Positive case checks 122 frozen published observations and visibly different original/remastered output |
| `cards-recovery-release-01.xml`, `progress-management-tests-01.xml` | Real five-boundary writer termination plus explicit damaged-file recovery; leases, stale edits, wrong identity/size, traversal/link protection, import/export, normal card attachments and project/package separation |

Frozen checks compare the published full main RAM region, native RGBA, published
PCM and source-frame value around host actions in that process. They do not
assert complete hidden device state, universal deterministic cold boot or
successful unsupported machine-state restoration.

The three existing commercial cases alone were retested: Super Metroid,
Super Mario 64 and Ocarina of Time. Exact media/firmware/input recipes remain
private. All twelve process file-path tests pass. Only Ocarina's bounded named
file AAA is visibly accepted after restart; Mario shows NEW and Super Metroid
shows NO DATA because their tested sequences never reach a real progress save
point. This is not a demonstrated emulator or loader failure. See the
[retail assessment](Milestone26RetailProgress.md).

## Regression, preservation and measurement

The [verification ledger](Milestone26Verification.md) records actual Release,
Debug, application-free, native/extraction/reconstruction/replacement, project,
failure-injection and available Vulkan results, including failed early attempts.
The complete full-suite count is 134 in each desktop configuration; the exact
executed outcome is recorded there. The optional-decoder application-free
suites contain 32/33 tests. Debug uses available validation and retains all
messages; no strict emulation comparison is relaxed.

The complete Release attempts record 132/134 and 131/134. The first identifies
two corrected test/owned-fixture setup defects. The second records the timed
project benchmark and two further unconfirmed PS1 outcomes: a direct-bridge
capture-off read passes expected card/progress telemetry before its counter-image
assertion fails, and a BIOS-booted disc read child exits without a classified
diagnostic. The older temporary harness retains neither actual pixels nor a
numeric exit code for those attempts, so no appearance, corruption or upstream
cause is invented. Current isolated desktop/launch/project tests pass 8/8,
the two PS1 cases pass 2/2, and five unchanged strict card repetitions pass.
Regression repeatability remains partial. Later successful runs do not erase
failed evidence or qualify every PS1 startup/peripheral configuration.

The independent integration comparison matches 14 owned configurations in 28
cold processes (seven consoles, observation on/off, default one-controller,
cardless/no persistent import), 80 identical input calls each. Exact scope is
whole published main RAM, native RGBA dimensions/bytes, PCM counts/bytes and
publication boundaries. Hidden/peripheral state, other initialization, retail
and complete gameplay remain outside that claim.
Inputs are right on calls 1–16, primary on 21–32, left on 43–56 and neutral
otherwise; no machine state/import is used to align those cold processes.

The scope audit checks 73 listed integration files, unchanged 24 ares observation
overlays, 3,633 ares and 637 SameBoy upstream files, three N64 metadata functions,
21 SNES metadata functions/board database, and verbatim MD/GBA storage metadata.
General MD loading/ROM patch routines are excluded. No new upstream hook or
hardware/serializer/timing change is introduced. This is a scope gate, not
behavior proof. Pins remain ares v148 and SameBoy 1.0.5.

The baseline 1,067-file source archive and prior native SDKs, failed strict
evidence, old states/profiles/saves and M25 workflows are retained. The original
baseline Release run was 109/110 because the scope test observed live edits;
its untouched checkpoint independently passes. The final source inventory is
listed in [changed files](Milestone26Files.md). Nine protected source/notice
files, all 24 recorded M25 regression artifacts, three older SDK binaries and
the exact three retail media digests are independently rechecked. This is not
an exhaustive post-hoc hash audit of every private file on the machine.

M19 bounded performance history measures real private initialization, changed
and unchanged writes, backups, normal two-card load/checkpoint, SDL polling and
mapping, virtual hot-plug, cached UI CPU construction and launch preflight.
Disc reports separately time validated tray operations. Actual measurements and
resource limits are in the verification ledger. Cached UI CPU construction is
not human interaction latency or GPU presentation latency.

No new runtime dependency or existing license change was made. The optional
FFmpeg shared LGPL 8.0.3 path and corresponding-source/notices gate are unchanged.
The local allowlisted release is validated privately, not published or claimed
as clean-machine certification. Recognized private documents remain excluded
even when renamed. No commercial media, firmware, captures, cards, saves,
device identities or experimental native binaries are automatically uploaded.
The three required README AI-attribution paragraphs remain exact.

## Remaining limits and Milestone 27 priorities

1. Retain N64/retail PS1 production state restrictions. Resolve disc visual
   qualification only through controlled observation/upstream assessment;
   do not implement emulator repairs or speculative hardware workarounds.
2. Qualify a normal actual save point in the existing Mario and Super Metroid
   cases before expanding retail coverage. Keep file integrity and gameplay
   acceptance separate; do not fabricate progress.
3. Integrate/qualify dynamic GBA EEPROM and RTC through normal resources if
   feasible, and assess NES mixed nonvolatile layouts. These are named adapter
   gaps, not established upstream inability. MD upper/word SRAM and EEPROM,
   N64 game-generated Flash and other mapper/chip/accessory variants need their
   own original-game protocols and restart evidence.
4. Test physical controller identities/calibration/hot-plug and complete manual
   editor/card/disc widget sequences. Preserve explicit confirmation for devices
   without durable unique identity. Multiplayer tapes need a separately designed
   format; current single-player recordings must not silently omit players.
5. Measure real interaction latency and profile durable publication stalls
   before choosing any asynchronous host-IO work. Native snapshots remain on
   the emulator owner thread. Offline scene capture and console expansion were
   not started by this milestone.
