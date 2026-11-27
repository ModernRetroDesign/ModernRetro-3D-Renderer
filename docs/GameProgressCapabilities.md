# Game progress and peripherals — M26 / M26.5 capability matrix

M28 preserves every native restriction below. Its independent display/photo/
recording qualification is in the [renderer matrix](RendererPresentationCapabilities.md);
it does not upgrade native save-state or disc-visual support. M27.5 remains incomplete.

November 24, 2026. These are bounded backend and desktop
qualifications, not a full-game certificate. A
configured device is not automatically a verified saved game. Native machine
states are separate from SRAM, EEPROM, Flash, battery buffers and memory cards.

Latest desktop evidence: `application-progress-02.private.json` passes 12 fresh
application processes (DMG/CGB compatibility and owned PS1 EXE, write/read,
observation on/off), genuine original progress, Vulkan readback and the queued
save command/window. Persistent controller profiles and two independent SDL
virtual pads through native PS1 are verified separately; physical devices and
manual profile-editor operation remain unverified. The ordered-disc path is
`PARTIAL`: content access and group card continuity pass, native presentation
is inconsistent, and retail multi-disc gameplay is unverified. Preflight checks
configuration and reports existing state gates; it certifies no full game.

| System / pinned backend | Progress status and actual evidence | Input/ports | Known limits |
|---|---|---|---|
| Game Boy / SameBoy 1.0.5 | `IMPLEMENTED_AND_VERIFIED` for one original MBC1 + 8-KiB battery cartridge: game writes three changes and loads/displays them in fresh full application processes, capture on/off | Single keypad, durable validated host profiles | Other mapper/RTC configurations remain unverified; normal public native battery semantics are retained |
| Game Boy Color hardware / SameBoy 1.0.5 | `IMPLEMENTED_AND_VERIFIED` for the same DMG cartridge in CGB compatibility mode, separately namespaced, capture on/off | Existing single keypad | This is not CGB-only cartridge, all-mapper or RTC persistence qualification |
| NES/Famicom / ares v148 | `IMPLEMENTED_AND_VERIFIED` for an original NROM battery/8-KiB cartridge: three button-driven saves, fresh-process load and native progress color, capture on/off; ordinary existing bounded battery boards use the same native VFS lifecycle | Durable profiles and explicit two-port routing; second-port game acceptance pending | No all-mapper claim. Mixed/character NES 2.0 nonvolatile layouts are `UNSUPPORTED_INTEGRATION`; their native execution/storage remains volatile and is reported |
| Master System / Mark III / ares v148 | `IMPLEMENTED_AND_VERIFIED` for an original ordinary Sega-board cartridge with pinned MIA default 32-KiB SRAM: three game saves, fresh load, native color, capture on/off | Durable profiles and explicit two-port routing; second-port game acceptance pending | Existing Sega board only; other mappers, peripherals and save variants are not qualified |
| Genesis / Mega Drive / ares v148 | `IMPLEMENTED_AND_VERIFIED` for an original 8-KiB lower-lane SRAM cartridge, three game saves, fresh load/native color, capture on/off. Unchanged pinned MIA storage analysis supplies RAM/EEPROM attributes | Durable profiles, default three-button pads; second-port game acceptance pending | Upper/word lane metadata is tested; native progress on those lanes and MD EEPROM are `IMPLEMENTED_UNVERIFIED`. Special boards/accessories remain restricted. No upstream ROM patch routine is included or called |
| SNES / Super Famicom / ares v148 | `IMPLEMENTED_AND_VERIFIED` for an original ordinary LoROM/8-KiB SRAM cartridge: three native game saves, fresh-game load/native color in four processes, capture on/off, normal local SPC IPL. Existing Super Metroid file import/checkpoint evidence is retained | Durable host profiles; normal two-port routing; second-port game acceptance unverified | Super Metroid meaningful save-point acceptance remains unverified: tested menu shows NO DATA. HiROM gameplay, coprocessors/RTC/accessories and arbitrary board transactions remain unqualified |
| GBA / ares v148 | `IMPLEMENTED_AND_VERIFIED` for original 32-KiB SRAM, 64/128-KiB Flash cartridges: three game saves, fresh load/native color, capture on/off. Pinned MIA metadata supplies normal fixed device/manufacturer/mirror attributes | Built-in keypad and durable host profiles, one native player | Flash tests use the first sector only. Dynamic EEPROM persistence and RTC connection are `UNSUPPORTED_INTEGRATION`; original EEPROM detection remains native. No all-chip, retail or accessory claim |
| N64 / ares v148 | `IMPLEMENTED_AND_VERIFIED` within the bounded existing Ocarina 32-KiB SRAM file-creation scope: fresh original menu accepts File 1 AAA, capture on/off. Existing Mario 512-byte EEPROM import/checkpoints pass; its NEW menu does not qualify star/progress acceptance. Generic 128-KiB Flash host IO remains separate | Four SDL virtual profiles/native ports verified by an original PIF program: independent calibrated analog, shoulders/triggers and release, capture on/off | No full-game claim. Mario meaningful progress, game-generated Flash, controller paks, RTC and disk accessories are unqualified. Production native states remain disabled |
| PS1 / ares v148 | `PARTIAL` overall: native raw-card writes/reloads and fresh full desktop progress are verified in the bounded owned programs, including both native ports and a durable named desktop card, capture on/off. A later direct-bridge cold read accepts progress telemetry but fails its counter-image check; native presentation repeatability remains unconfirmed | Two independent SDL virtual digital pads route to native ports and survive explicit reconnect/profile restart; physical devices remain unverified | Raw 128-KiB cards only. M26.5 verifies Ridge Racer initial-record Save/Load acceptance in fresh processes; earned progress and other retail workflows remain unverified. Ordered discs remain `PARTIAL`: measured data/card/no-reset continuity, independently reproduced native image failures and one historical unclassified native child exit. Production retail/disc states and unqualified peripheral configurations remain disabled |

M26.5 adds bounded **Ridge Racer USA record-file** qualification: the original
game displays SAVE OK!, and two fresh processes display LOAD OK!, with graphics
observation off/on. Initial lap records were saved; earned race results,
unlocks and broader retail progress remain unverified. This qualifies actual
game Save/Load acceptance separately from file serialization; it does not
upgrade the overall PS1 status or the historical owned-EXE counter failure.
See the [M26.5 investigation](Milestone26-5Investigation.md).

The owned two-disc native presentation symptom is now independently reproduced
without project graphics hooks, using matching BIOS, pads, cards and recorded
run/input/tray boundaries. Within six actual application stages, original
callback conversion equals adapter pixels and **all 691,200 Vulkan viewport
pixels per stage match exactly**, including the bad native counter image.
Native tray, identity, sector access, group-card and no-reset results remain
verified separately. Visual multi-disc gameplay remains `PARTIAL`, retail
multi-disc gameplay remains unverified, and the prior unclassified child exit
is not relabeled fixed. No emulator workaround or comparison relaxation is used.

## Common host storage

The existing private store is shared by both backends. Default SNES/N64 names
remain `ares/snes/<ROM SHA>/save.ram` and `ares/n64/<ROM SHA>/save.*` under the
selected private root. SameBoy uses `sameboy/<hardware model>/<ROM SHA>/battery.sav`;
PS1 uses `ares/ps1/<media SHA>/card-1.mcd` and `card-2.mcd`. The desktop's existing
OS user-data root selection remains the default; tests use isolated owned roots.
No save/card data is added to source fixtures or automatically published.

Normal loading rejects wrong sizes and linked/hard-linked files, leases out
concurrent writers, and refuses unexpected external edits. Commit stages,
flushes and verifies a complete payload, preserves/verifies the previous bytes,
then publishes atomically. Publication is per device; two cards are independent
transactions. Native card export refuses an active SIO transfer. This guard does
not establish that a game's entire higher-level save operation is complete.

Explicit recovery while unmounted can restore an owned valid-size backup while retaining
a damaged current payload (bounded at 4 MiB). Normal loading never silently
substitutes a backup or reformats a corrupt card. Raw arbitrary bytes do not
contain a generic game identity/checksum: namespace isolation, file transaction
integrity, native card format, original game checksums and progress acceptance
are separate checks. No RAM-equality-only restoration claim is made.

## Current executed evidence

- `progress-affected-release-01.xml`: 30/30, including six GPU checks and 16
  state checks for the first SameBoy/common-store increment.
- `native-defaults-release-01.xml`: 26/26 against the additive native bridge,
  including five GPU checks and the existing production state gates.
- `cards-recovery-release-01.xml`: 8/8. The game campaign uses eight Game Boy
  processes and sixteen PS1 processes across bridge/production adapter,
  card-port and capture-mode combinations. Native states are never called.
- `progress_storage_crash`: actual termination at five host publication
  boundaries, followed by a fresh-process read of the previous or complete new
  file. This host fixture is not counted as game-generated progress.
- `private_save_storage`: wrong identities/devices, external edits, malformed
  sizes, concurrent writers, read-only replacement, backup recovery, hard links,
  injected storage-full/publication errors and retry. A physical full-volume or
  failing-disk test is not claimed.
- `native-scope-01.private.json`: 41 reviewed integration files, unchanged 24
  overlays, 3,633 ares / 637 SameBoy source files and unchanged media derivations.

The increment artifacts above remain private and historical. Current desktop,
original-game, retail and regression results are separated in the
[completion report](Milestone26CompletionReport.md),
[retail assessment](Milestone26RetailProgress.md) and
[verification ledger](Milestone26Verification.md). Physical controllers and
complete manual widget sequences remain unverified; disc visual continuation
remains partial. No planned control or passing file digest is promoted to a
whole-game qualification.
