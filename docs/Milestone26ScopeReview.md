# Milestone 26 integration review

## Increment 1: common private storage and SameBoy battery lifecycle (B)

Pins remain ares v148 `0aafd85789215e84e1e43415c07d4c88461b7899`
and SameBoy 1.0.5 `ea667ad79aa28409f034b1fd6da7304e1844750d`.
There is no upstream source or observation-overlay change in this increment.

`PrivateSaveStore` remains the existing Windows private-file implementation. Its
public declaration moves to `PersistentMedia.hpp`, with the old include retained.
The build links this one store into both existing adapters. Existing SNES/N64
directories, raw filenames, exclusive lease and checkpoint semantics remain.
Backend/system/game/device namespaces and bounded names/sizes are checked before
opening files. Metadata describes current private files; it does not certify
gameplay. Backups are retained, staging is flushed and reread before publication,
and explicit recovery only selects a backup belonging to that device directory.
The raw format itself has no generic game identity or checksum; arbitrary
same-size raw corruption is not claimed to be detected by this storage layer.

The public pinned SameBoy `GB_save_battery_size`,
`GB_save_battery_to_buffer` and `GB_load_battery_from_buffer` interfaces already
cross the existing bridge. No new bridge hook is needed. Battery loading occurs
after the existing load/reset and before the first CPU step. Native battery
exports occur on the owner thread, at existing frame boundaries, every 300 steps,
on pause/reset, before unload/switch, explicitly, and at clean shutdown. A failed
flush prevents an explicit destructive lifecycle transition; close reports the
failure. An unsafe failed native state load blocks progress writes until genuine
native recovery or a normal content reload. This does not enable a state gate.

Read set: ROM identity, public native battery buffers/size, published observations
for tests, private host files and filesystem metadata. Write set: adapter-owned
buffers/diagnostics, ordinary native battery import through its existing public
API before gameplay, and private files. No CPU registers, observed RAM, RNG,
timers, core memory maps, serializer or emulated hardware implementation is
written. Native RTC fields/time behavior, where present in the normal buffer,
are preserved; RTC game acceptance is not established by the MBC1 fixture.

`gb-progress` is a separate original MIT cartridge, not a modification of an old
fixture or commercial title. Its SM83 program owns its MBC1 RAM writes, integrity
record, boot loading and on-screen counter. Host tests supply ordinary A-button
input and read telemetry/video. Distinct writer/reader processes never invoke
native save/load states. This is a bounded backend test; desktop end-to-end
acceptance must still be recorded separately.

Verification to execute: `private_save_storage`, `gameboy_progress_process`,
`sameboy_headless`, `savestate_sameboy`, affected native/extraction/reconstruction
and Vulkan regressions, and the full pinned-source/overlay scope gate. Tests are
not described as passing until execution artifacts exist.

The increment passes focused Release 3/3 and affected Release 30/30, including
six Vulkan checks, 16 state checks and native extraction/reconstruction. The
full gate verifies 41 reviewed integration files, the same 24 overlays, all
3,633 ares and 637 SameBoy source files, unchanged media derivations/board data,
and four rejected scope-negative cases. Private frozen source checkpoint:
`out/m26-progress-increment1-source.zip`, SHA-256
`846394461dd1f695b435acca1363ab5f3240f964b6d80eeee6a102f21163c19e`.

## Increment 2: normal peripheral/tray bridge (B; verification pending)

The generic upstream node interfaces expose allocation, connection, supported
peripherals and hot-swap flags, but do not cross the project's existing private
DLL boundary. The new C interface transports normal session configuration and
per-port input; it does not add upstream hooks. Existing open calls still select
exactly the previous first controller and no PS1 cards. Additional ports are
allocated only when explicitly selected. Input callbacks resolve their existing
node ancestry to a distinct host pad rather than merging all players by button
name. GBA retains its built-in keypad; selected ares ports use their existing
Gamepad, Control Pad or Digital Gamepad peripheral.

PS1 cards use separate ordinary VFS paks for each native memory-card port.
Existing raw payloads require the 128-KiB native format, MC signature and header/
directory-frame checksums before allocation. These are structural checks, not
certification of arbitrary saved-game contents. An absent payload is formatted
by the unchanged upstream MemoryCard constructor through its ordinary `loaded`
file attribute. Export invokes the public system save callback and copies VFS
bytes; it refuses a known active card transaction. Existing public peripheral
`active()` queries supply that read-only guard because generic Node::Port does
not expose bus activity. No hardware implementation or serializer is changed.

The PS1 tray callback uses its pinned public hot-swappable Node::Port. Ejection
disconnects the disc; insertion validates/opens the CUE with the existing pinned
VFS CD reader, connects its normal disc pak and checks the native media handle.
It never calls system power/reset/run, writes CPU RAM or clears hardware state.
The frontend must additionally enforce pause, validated disc-set membership and
exact content identity. A normal tray API does not by itself prove any retail
game successfully reaches a disc-changing point.

Read set: existing node ancestry, port flags, native card bus-active indicator,
VFS files and source media. Write set: host configuration/pad buffers, ordinary
upstream input values, normal peripheral connection/VFS media and diagnostics.
All emulated serial/CD protocols and effects of those normal interfaces remain
upstream-owned. The 24 observation overlays and original games are untouched.

Build the bridge into a new disposable SDK root, preserving M23.6's SDK and
payloads. The native state ABI marker stays version 2; the additive progress
interface has its own version-1 marker. Production state restrictions still
require frontend enforcement, including newly configured peripherals/media.
Pending tests: native defaults/on-off regressions, genuine PS1 card fresh-process
progress, independent native ports and real tray media access without reset.

The first native card harness passes `ps1_progress_process` in Release: four
distinct processes (write/read with graphics capture on/off), three actual game
saves per write process, 85 write steps / 13 read steps, two raw cards and two
independent digital ports. Active transfers were observed and export was refused.
The final checkpoint preserves the full published 2-MiB CPU RAM/native RGBA/PCM
observations. The old default native configurations pass 26/26, including the
existing N64/PS1 gates and five GPU checks, against the new bridge DLL SHA-256
`5ab82d41e25d4f062996701d1ba75d32e621cfcfcee87feecfab2ae886eb2d40`.
This does not qualify SDL devices, desktop UI, retail cards or disc continuation.

## Increment 3: backend card persistence and per-port routing (B; pending tests)

`CartridgeSession` passes explicit peripheral requests to the existing backend;
unsupported choices are rejected. The production ares adapter reuses the same
private store for independently named devices, with per-device leases/atomic
publication/backups. PS1 defaults to two private native cards when progress
storage is enabled; cardless/no-save configurations retain the old default.
Normal upstream formatting is committed before the first CPU frame. No separate
file manager or card template is introduced. All imported card bytes enter the
same boot-time VFS path as the native harness. Host publication is atomic per
device, not an all-or-nothing transaction across two independent cards.

Backend input uses distinct per-port InputState values and the normal native
callback routing from increment 2. Reset, native-state recovery, unplug/session
input handling and private checkpoint ownership remain adapter concerns. No new
peripheral implements hardware protocols in the renderer.

The separate original card fixture is accepted only by its explicit owned hash.
It receives no native-state exception. Added card/controller configurations are
unqualified for production states, including the internal recovery path, while
the prior one-controller/cardless exception and N64/retail PS1 gates remain.
The public source identity, legacy header validation and old fixture bytes are
preserved. Pending tests cover this production backend/session path separately
from the direct C bridge test and future desktop UI acceptance.

The production session/backend port-one path passes the four-test Release
increment (`adapter-progress-release-01.xml`), including separate-process card
write/read, native blank-card publication before gameplay and explicit disabled
state capabilities for the new configuration. The second-card variant is a
separate exact owned hash and remains gated for states. Its game-write acceptance
is pending the next run; presence of a formatted second card alone is not used
to claim game-generated writes on that port.

The private store adds an explicit offline recovery open mode. Normal native
loading still rejects an invalid current size. Recovery retains at most 4 MiB
of a damaged current file, preserves it as a verified backup, checks for external
edits and only publishes an explicitly selected correctly sized owned backup.
Hard-linked payloads are now rejected. A per-instance optional host-transaction
observer supplies durable staging/backup/publication boundaries for process-death
tests; it is empty in normal application use and makes no native calls. Injected
host storage-full/publication errors are labeled as fault injection, not a real
full-volume hardware qualification. The observer does not change emulator timing,
serialization, GPU execution or hardware code.

## Increment 4: authored ordered disc-set metadata (B)

`DiscGameSet` is distinct from the existing one-CUE track closure `DiscSet`.
It binds 2..16 explicit ordered content identities, bounded labels/version and
current selection. Private local paths are omitted from the public projection;
the group identity excludes paths/display labels/current index. Parsing checks
its identity, and selection reuses the existing read-only CUE/member hashing
before any native action. It performs no native calls or media writes. It does
not infer publisher membership from filenames or prove a game's disc-changing
semantics. CUE is the only implemented format; M3U import remains optional future
work. Three executed host tests / 44 assertions pass; native insertion/content
continuation and frontend integration remain pending.

## Increment 5: managed card profiles and normal hot peripherals (B; focused tests pass)

The additive progress interface advances to version 2; emulator pin and native
machine-state ABI stay unchanged. The first peripheral DLL/import library and
test executable are preserved privately in
`out/m26-native-evidence/initial-peripherals`, with the source snapshot
`out/m26-cards-recovery-source.zip` (SHA-256
`657234d2b7974b70453d1fc37688a3317a70acfd9e3a26690478aac862cc51b5`).
This is a host bridge interface revision, not an emulator dependency upgrade.

Optional advanced media operations remain on the backend that owns the same
private stores. Both adapters expose explicit backup of a completed native
checkpoint. PS1 additionally supports paused, idle-bus card attachment/detachment
and separately named private per-port profiles. New profiles are formatted by
the existing upstream constructor. Existing profiles are structurally validated
before a normal port operation; unknown or existing data is not replaced by a
create request. Default paths remain unchanged. Other profile IDs are bounded
portable names under the existing private root's `profiles` directory.

Card replacements checkpoint the old device first, then bind the new physical
card to its new store before any publication. A failed new-file commit leaves
that card/profile selected for retry; it never writes the new blank card into
the previous profile. An allocation/connection failure reports the actual empty
port where applicable, preserving old files; no machine-state rollback or hidden
reconnection pretends the physical operation was atomic. Restore/import of raw
cartridge files remains an explicitly offline operation.

Controller presence changes likewise call only the normal public hot-swappable
ports, and read their actual connection state afterward. The built-in GBA keypad
cannot be removed through this operation. Host pad buffers for changed ports
are neutralized; independent ports remain separate. All runtime card/controller
changes conservatively disable production machine states for that session.

`Ps1MemoryCard.hpp` consolidates structural raw-format checks only: exact size,
MC signature and header/directory checksums. It does not create cards, interpret
or repair saved-game blocks, emulate SIO, or change the serializer. Read/write
sets remain the host buffers/files, ordinary native VFS media, normal peripheral
connections and input values described above. New tests must verify safe paused
changes, active-transfer refusal, failed requests, profile isolation, continued
original execution and unchanged existing defaults before claiming acceptance.

`hot-media-release-01.xml` passes 11/11, including those operations and actual
eight-bit native counter pixels after normal progress loading. The progress-2
DLL SHA-256 is `ef53666b7d5dc5b7e3608c39e1e2ac7aa774e9fe7c1869107dcba5f7a5351627`.

## Increment 6: durable SDL input profiles and explicit player routing (B)

`ControllerProfiles` reads/writes bounded private preference/profile JSON using
the existing confined atomic authoring IO. It validates console/action scopes,
exact optional game identity, player/device ownership, button/key/axis conflicts,
finite calibration ranges and versions. It preserves a malformed file and
refuses stale writers. Portable explicit profile export omits device identity;
private preferences retain hashed stable device identities. No game memory,
emulator file, native state or hardware protocol is read/written by this module.

`ControllerRouter` reads normal SDL key/gamepad events and current host controls,
opens/closes host device handles, and produces four separate ordinary frontend
input values. SDL instance numbers are used only to resolve live events. Serial
or device-path identities are hashed before persistence. GUID-only devices need
explicit confirmation per arrival; ambiguous identities are disabled and cannot
steal a disconnected player's assignment. Editor/focus capture and reconnect
quarantine controls until neutral. Disconnect clears only the affected player's
edge history. Axis transformation changes user input, not hardware execution.

`ConsoleControllers` replaces the prior session-only one-pad screen. Preference
changes are host IO; requested normal native-port changes are queued for the
paused owner-thread boundary in `ConsoleSession`. The existing backend's public
port/input API is the only native path. Single-player analysis recordings/trials
are explicitly unavailable for other controller masks, retaining existing tapes
instead of presenting a partial multiplayer recording as verified. Existing
default one-port scripts retain their input path. Cores, observation overlays,
hardware implementations, timing, serializer, pins and license texts are unchanged.

Executed evidence: `input-native-tests-03.xml` passes 3/3 (profile validation,
SDL routing, and four distinct PS1 native processes, capture on/off). The owned
game writes three real card saves using a remapped SDL button, then loads and
displays them in a new process with reversed device arrival order. Independent
native button telemetry, capture suppression, disconnect neutrality and stored
calibration are checked. GUID-only virtual devices are explicitly reconfirmed;
this is not an automatic reconnect or physical-hardware claim. The eight
existing console/Vulkan smoke tests pass in `input-ui-gpu-01.xml`. New desktop
profile editor interactions and physical devices still need separate qualification.

## Increment 7: private progress-file management and desktop workflow (B; host privacy A)

`GameProgressFiles` and `GameProgressWorkspace` use the same `PrivateSaveStore`
and optional backend progress interface. Widgets only queue native operations;
execution and file publication occur on the owner thread between renderer calls.
Read/write sets are bounded host JSON/native files, backup/export directories,
cached frontend metadata, and the existing ordinary card attach/detach/save APIs.
No emulator CPU/device memory, serializer, timing or protocol is modified.

The store publishes a small immutable device declaration using staged, flushed,
verified new-file publication. Its identity/size comes from the normal native
device descriptor. It contains no game data, changes no raw-file format and
does not infer the expected size from a corrupt payload. A mismatching existing
declaration is retained and refused. Per-game discovery is bounded to the exact
namespace and named profiles; linked paths are refused. Offline recovery uses
the same lease and retains damaged prior bytes. A cached known checkpoint time
does not promote an unrelated external write to a successful native checkpoint;
external changes are reported and normal publication continues to refuse them.

Explicit export creates one new folder with an unchanged native file plus an
identity/checksum record. Import validates the record or requires explicit
acknowledgment of the identity limit of raw files. Mounted import/restore remains
unavailable. Raw-card structure is checked without converting or repairing data.
Storage probing writes only an exclusive empty temporary host file, reports
read-only payloads separately, and makes no future-IO guarantee.

The A-class package/release changes reject the new known private formats and
paths, including renamed JSON, without changing dependency versions or licenses.
`Save Remaster Project` is relabeled to distinguish it from game progress.
No new runtime dependency, upstream source change or observation hook is added.

`progress-ui-tests-01.xml` passes 2/2 for host transfers and production manager
commands with rendered ImGui controls around genuine PS1 progress. Full published
2-MiB RAM, video, PCM and frame are frozen across those operations. The expanded
`progress-inventory-tests-01.xml` passes 15/15, including genuine fresh-process
Game Boy/PS1 progress, both card ports/layers, controller native routing, shared
recovery/process-death checks, remaster projects and release privacy. Host-only
byte fixtures are not counted as game-generated progress acceptance. Actual
fresh desktop-process and unified-launch campaigns remain separate pending work.

## Increment 8: native disc frontend and unified launch inspection (B)

The ordered `GameSet` is separate from a single CUE/track closure. Exact member
and ordered-group hashes bind private paths, native insertion and the card
namespace. `AresAdapter` only invokes existing public tray calls, after paused
owner-thread and card-busy checks. It rehashes media and never runs, resets,
loads a state, synchronizes a GPU or changes CD-ROM/serializer implementation.
The same pinned progress-2 SDK is retained. Native disc reads and card continuity
are measured independently from the inconsistent owned-fixture pixels; see
`Milestone26DiscInvestigation.md`. This is partial qualification, not a repaired
or fully compatible game. Retail multi-disc continuation remains unverified.

`DiscWorkspace` queues tray commands outside renderer callbacks. A source-disc
change suspends old reconstruction/analysis/presentation, retaining authoring
drafts and original output. Game Saves uses the stable group identity. The
existing library authors/reorders explicit sets and saves private path-bearing
configuration; no filename-based association or private export is automatic.

`LaunchPreflight` inspects bounded media, exact identity, pinned backend,
firmware presence/size, controller assignments, private-device structure, disc
closure, and existing M25 remaster validation findings. It does not execute an
emulator, create/repair progress, acquire a progress-store lease, or certify
firmware authenticity or gameplay. Normal loaders still enforce supported
boards, device locking, card attachment and writable checkpoints. The existing
library displays findings before launch; launching rechecks media. Native state
gates are reported separately and remain disabled for N64/retail or disc PS1.

The application acceptance runner only reads existing published main RAM,
RGBA/PCM/frame and sends ordinary input/lifecycle/progress calls. It renders the
real Game Saves window and captures Vulkan output in fresh desktop processes.
There are no new upstream hooks, emulator writes, dependency or license changes.
`application-progress-01.private.json` records 12 successful application processes
(DMG/CGB/owned PS1 EXE, capture on/off, write then fresh read), three original-game
progress changes, and frozen published observations around the queued save.
Automated window rendering does not establish manual widget interaction,
physical gamepad coverage, retail progress, or hidden machine-state equality.

## Increment 9: private card-selection restart (B)

`LaunchSelections` stores only the exact game/group identity and selected card
mask/profile identifiers in private host JSON. Reads are bounded and do not
create directories. Writes use the existing confined atomic JSON publication,
an exclusive host lease and compare-and-swap revision; malformed, wrong-identity
and externally changed preferences remain intact and are refused. There is no
game-save payload, emulated device state, firmware or emulator write in this
record. Native card operations remain the same optional backend interface.

The desktop persists a successful explicit Game Saves card change, and the
normal loader applies that selection before original game execution on restart.
No private preferences are included in project/remaster/release packages.
`card-selection-tests-01.xml` passes 4/4 focused tests. The extended
`application-progress-02.private.json` passes 12 application processes, including
creation of a named PS1 card, three game-generated saves and automatic selection
and original-game load of that named card in the fresh process, capture on/off.
The previous default-card desktop evidence is preserved separately.

## Increment 10: ordinary cartridge progress VFS connections (B)

The separate `out/m26-cartridge-sdk` keeps **ares v148 at the same commit** and
state-interface version 2. Progress-interface marker 3 identifies an additive
integration ABI and newly described cartridge devices; it is not a dependency
upgrade. The previous progress-2 SDK and reviewed source checkpoint remain
intact. No CPU/mapper/VDP/Flash/EEPROM/RTC/timing/serializer implementation or
upstream overlay is edited.

The existing public VFS interface accepts native save files but does not expose
the MIA application media descriptions through the compiled core interface.
`CartridgeProgress` therefore wraps **verbatim pinned metadata functions**:
Mega Drive `analyzeStorage` plus its unchanged RAM/EEPROM declarations, and GBA
`analyze`. The MD copy-protection routine is excluded and never called. Wrapper
copies of input media are checked for byte changes; file content is never
patched. The scope verifier compares the generated functions/declarations with
the pinned source. Board-specific/accessory support is not manufactured.

NES battery RAM uses the existing bounded board layout; nonbattery RAM remains
volatile. Mixed/character NES 2.0 nonvolatile layouts are explicitly restricted.
The current ordinary Sega SMS board receives the same 32-KiB SRAM resource as
the pinned MIA default, without adding a mapper. MD RAM lane/address/enable or
EEPROM protocol attributes, and GBA fixed RAM/Flash size/manufacturer/mirroring,
come from the upstream metadata. Ordinary public VFS resources are attached
before native execution, imported/exported and committed through the existing
private store. Blank resource fill follows pinned `Pak::load` semantics. This
changes missing frontend provisioning, not hardware emulation. GBA dynamic-size
EEPROM remains native size detection with no guessed persistent size. GBA RTC,
unsupported boards/accessories and unqualified protocols remain explicit limits.

Read sets: original ROM metadata, pinned frontend declarations and ordinary
native VFS save exports. Write sets: frontend-owned VFS resources and private
host files. There are no debugger writes or altered game/controller operations.
Existing state files remain private and untouched; their core-binary identity
prevents silently loading a previous integration binary's state. N64/retail and
disc PS1 production state restrictions remain unchanged.

`cartridge-progress-04.private.json` passes **24 distinct processes** for original
NROM battery, Sega SMS SRAM, MD lower-lane SRAM, GBA SRAM and 64/128-KiB Flash
fixtures, capture on/off. Three ordinary A/button-1 operations save progress;
fresh original execution loads three and displays white. Main published RAM,
native RGBA/PCM/frame remain frozen around checkpoints. The Flash fixtures use
the first sector only; no all-protocol/RTC/retail qualification is inferred.
Earlier failed fixture diagnostics remain preserved. The MD program initially
waited for a VBlank flag to clear while its own display was disabled; its normal
display/palette initialization was corrected. Initial unpublished RAM is now
reported as bounded normal boot warmup. Neither issue prompted emulator edits
or relaxed progress/visual comparisons.

## Increment 11: full desktop controllers and original N64 port qualification (B/A)

The desktop controller acceptance path uses the actual `ConsoleSession`,
`ConsoleControllers` and production native input routing. Its virtual devices
are explicit test selections, with the same durable profile validation and
GUID-only confirmation as normal host assignments. Four application processes
pass `application-controllers-02.private.json` (write/read, capture on/off),
including remapped independent PS1 inputs, private progress restart, reversed
arrival, affected-player disconnect/reconnect, preservation of the other
player's held input, capture suppression, frozen main RAM/RGBA/PCM/frame around
the queued save and Vulkan readback. Physical devices/manual editor sequences
remain unverified. The earlier failed run lacked the existing background-input
automation setting; this is explicitly set in the test harness and does not
change production focus/input suppression or emulator behavior.

The separate original N64 controller fixture compiles additional game-owned PIF
requests and telemetry behind `MRR_MULTI_CONTROLLER_FIXTURE`. Its CPU uses normal
SI DMA/controller commands; neither host nor debugger writes game RAM. Ordinary
fixture builds exclude those additions and keep their previous expected ROM
digest. Native controllers and all hardware/timing remain the existing pinned
implementation. `n64-controller-tests-02.xml` passes 1/1: four distinct SDL
virtual pads/profiles, four native ports, inversion/deadzone, analog movement,
shoulder/trigger inputs and release, capture on/off. The test observes later
published source frames through existing read-only interfaces instead of reading
unpublished RAM. N64 state capabilities remain disabled in both configurations.

`cartridge-baseline-comparison-01.private.json` additionally compares preserved
progress-2 and current progress-3 integrations in 28 cold processes. All 14
configurations (seven existing owned consoles, capture on/off, default one
controller/cardless/no persistent import) match for 80 step calls with identical
specified button masks: complete published main RAM, native RGBA dimensions and
bytes, PCM count/bytes and publication boundary. This is no assertion about
hidden/peripheral state, other configurations, retail games or full gameplay.

## Increment 12: installed launch identity and final diagnostics (B/A)

The production presentation target now uses the actual pinned backend commit,
instead of confusing an analysis revision label (`v148`) with a commit. Package
activation also checks backend version and commit. Existing project documents
are preserved; incompatible old target metadata needs explicit review/retargeting.
The existing M25 registry supplies enabled exact-target package validation,
integrity and conflict findings to the same launch report. No second installer,
package loader or emulator entry point is introduced. An explicit private project
root isolates full desktop acceptance from ordinary user projects.

`application-launch-02.private.json` passes six desktop cases, including missing
media/firmware, state restrictions, damaged installed assets, exact-target
composition and actual installed remaster activation. The positive case performs
122 frozen published RAM/video/PCM/frame checks and verifies visibly different
original/remastered output. Named card selections persist only after successful
native attachment; `application-progress-02.private.json` passes 12 processes,
including fresh desktop loading of the explicitly created named card.

The new original SNES program uses ordinary cartridge SRAM and the existing
normal private SPC IPL resource, not a synthesized boot. It passes four fresh
native write/read processes with observation enabled/disabled. The later private
retail campaign retains the three existing titles: Ocarina's named file is
visible after restart; Mario's menu still shows NEW and Super Metroid's menu
shows NO DATA because the tested sequences never reach a real game save point.
These latter results qualify file IO, not meaningful saved-game acceptance or
a failure of the core.

The performance diagnostic uses the existing M19 bounded history and public
host/native APIs. It measures real private transactions, ordinary card load/save,
SDL virtual-device input, cached UI construction and read-only launch inspection.
Disc timing measures only the ordinary native tray calls and identity checks.
No emulation speed, synchronization, serializer or hardware state is changed.
All core pins, 24 existing observation overlays, licenses, old SDKs, evidence
and production state restrictions are preserved. Dynamic GBA EEPROM/RTC remain
explicit adapter gaps: native size detection exists, but the fixed-size private
device lifecycle has not been integrated/qualified for it. This is not claimed
as an upstream inability to save.

Final diagnostic follow-up: the initial original SNES program omitted SETINI
initialization. A retained strict failure records a 256×224 all-white writer
and a 512×224 reader (including 224 black pixels), with progress three accepted
in both. Pinned PPU power code explicitly randomizes pseudo-hires. The owned
program now writes its intended ordinary 256-pixel display mode through normal
CPU instructions; neither the core RNG nor hardware initialization is changed.
The original source/ROM and failed reports are retained privately. The same
whole-image assertion then passes three consecutive four-process runs. This
is a confirmed owned-fixture setup defect, not an emulator repair or relaxed
comparison. Read-only child reports now include actual dimensions/color counts.

The initial performance diagnostic supplied an unsupported artificial backend
identity; it now exercises the same synthetic data under a supported, isolated
host namespace. Production validation is unchanged. Final preflight also maps
regional console names to the existing canonical private save namespace, as
the save manager already did. A regression damages an owned NES payload and
requires all three regional launch selections to reject it without replacing
the damaged bytes. No persistent path migration or new hardware API is added.

Final PS1 diagnostic-only changes retain all strict assertions. The direct bridge
child reads published RGBA dimensions, eight counter pixel samples and the
existing owned telemetry only when its image assertion fails. The Python hosts
retain private owned media/cards, stdout/stderr and numeric child outcomes before
failing, and choose a new aggregate report name rather than overwriting one.
They write host diagnostic files, not emulator memory or hardware state. The
native DLL/pin/overlays are unchanged. Isolated two-case and five strict card
repetitions pass, but the preceding broad-run image/native-child failures remain
unconfirmed and retained; no emulator change or comparison relaxation follows.
