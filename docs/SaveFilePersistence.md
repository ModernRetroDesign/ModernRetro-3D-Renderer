# Private SNES and N64 save files

SNES SRAM and N64 EEPROM/SRAM/Flash media can now load and persist private files through the existing pinned ares v148 core (`0aafd85789215e84e1e43415c07d4c88461b7899`). There is no emulator-core patch, dependency upgrade, live memory injection, seed change, game patch or save-state substitution.

## Using saves

Normal desktop play uses a per-user folder returned by SDL's preference-directory API, under `ModernRetro3dRenderer/ModernRetro3dRenderer/saves`. The **Save progress now** button and save status appear in the console panel. File management is active only for supported cartridge save devices. The button is disabled for unsupported systems and cartridges without persistent media.

Choose a different private directory or explicitly run without save files:

```
ModernRetro3dRenderer.exe --rom GAME.sfc --firmware-root PRIVATE_FIRMWARE --save-root PRIVATE_SAVES
ModernRetro3dRenderer.exe --rom GAME.z64 --firmware-root PRIVATE_FIRMWARE --no-saves
```

Controlled smoke tests and compatibility tests keep their previous volatile defaults. A one-manifest compatibility run can explicitly enable `--save-root PRIVATE_SAVES`. Its environment records the initial save identity locally. Repeated tests must start from equivalent save content; loading a prior repetition's progress is not a cold-empty replay. Existing comparisons are not relaxed.

Files are separated by system and **exact original ROM SHA-256**, independently of filename:

```
PRIVATE_SAVES/ares/snes/ROM_SHA256/save.ram
PRIVATE_SAVES/ares/n64/ROM_SHA256/save.eeprom
PRIVATE_SAVES/ares/n64/ROM_SHA256/save.ram
PRIVATE_SAVES/ares/n64/ROM_SHA256/save.flash
```

Only the declared device is created. The tested Super Metroid uses 8-KiB `save.ram`, Mario 64 uses 512-byte `save.eeprom`, and Ocarina of Time uses 32-KiB `save.ram`. To import a raw save, close that game, retain the existing file/backups, and place the exact-size **pinned-ares device representation** at the corresponding path before loading. No byte-order conversion, foreign container decoding, checksum repair or game-save editing is performed. A correct length does not prove that a foreign save is compatible. File loading occurs before ordinary cartridge connection/power, never as a live memory write.

Different revisions, regions and raw ROM byte orders have different content hashes and therefore separate save folders. Cross-revision migration is not automatic.

## Normal upstream media interfaces (class B)

`mrrAresDescribeSaves` calls the unchanged pinned media analyzers to describe save names and sizes. `mrrAresOpenPersistent` copies validated initial data into host-owned buffers. `MrrAres::provisionSave` supplies those bytes as ordinary VFS cartridge media before connection. When no file exists, the normal `0xff` empty-device provisioning is retained.

The core owns all SRAM/EEPROM/Flash addressing, protocols, timing and game writes. Export calls the public node-system `save()` callback; unchanged ares then copies persistent chip data into its VFS files. The bridge returns owned/borrowed **VFS data**, not a writable view of hardware memory. The host copies it into private files. The C ABI additions are needed to cross the existing DLL boundary; there is no new emulator source hook. All 24 existing observation overlays remain separately inventoried.

The integration writes host input buffers, VFS media, private files and diagnostics. It does not write CPU registers, WRAM/RDRAM, APURAM, emulator RNG or observed graphics buffers. Direct runtime `importBattery` remains unavailable for ares; save loading uses normal boot-time media instead. Save states remain unavailable.

Rebuild the bridge from the same pinned source for this adapter. The new private C ABI is deliberately required at link/load time, so an older experimental DLL cannot silently masquerade as the new save-file implementation. Preserved older SDKs and historical evidence remain unchanged.

## Persistence and failure handling

The owner thread checkpoints every 300 native steps, on pause, on explicit save, before switching/unloading, and on clean shutdown. These operations do not execute extra emulator frames. Save-IO errors appear in the save status; explicit unload/switch refuses to discard the active cartridge when its save cannot be committed. Clean close reports a failed flush rather than reporting success. Explicit compatibility save checkpoints report IO restrictions under `integration.save-limitation`, retaining the actual executed-frame count.

Each namespace has an exclusive Windows file lease. A second writer is rejected. The host rejects wrong sizes, linked directories/files and unexpected external edits. It writes and flushes a uniquely named temporary file, retains a private backup of the previous version, and requests same-directory atomic replacement with write-through. Unchanged bytes do not rewrite the file. Failed staging/replacement leaves the previous file intact; retry is available. Backups use `.save-backup-...` names and are not automatically substituted for the current file.

This is a snapshot of persistent cartridge bytes, not full machine state or a promise to complete an in-progress game write. Normal upstream reset/initialization, chip behavior and game checksums remain authoritative. Abrupt termination can lose changes after the last completed checkpoint. Existing backups are kept private for manual recovery.

Save folders must be writable and available exclusively. Local Windows storage is qualified; other filesystems and reparse-point roots require separate support/qualification. Persistence currently supports one declared save device per cartridge. Multi-device transactions, controller paks, RTC and disk/accessory saves are not integrated. N64 Flash file IO is covered by controlled storage tests; no retail Flash game is qualified by the three-game campaign.

## Privacy and qualification

Saves, backups and staging files are excluded from Git discovery and runtime packaging. Namespace-local ignore rules protect custom folders as well. The release verifier rejects save payload names and private save directories even if somebody adds them to an allowlist. Default storage is per-user; custom folder permissions remain the user's chosen filesystem settings. The application has no automatic save upload/publication.

Real-game tests use normal controller input and game-generated save data. They check exact-size export, successful persistence, same-process close/reopen, independent-process load **before any CPU frame**, and that a flush preserves the tested native RAM, frame, video and audio observations. Test saves, images and save fingerprints stay local. These are bounded save/boot tests, not full-game completion, portable save states or retail reconstruction qualification.

Measured acceptance and limits are in [the save-file evidence](../compatibility/integration-limitations/save-files.json). Remaining limitations for other systems are listed in [the integration audit](EmulatorIntegrationLimitations.md).

| Exact local cartridge | Device | Normal input steps per write run | Save/reload result |
| --- | --- | --- | --- |
| Super Metroid Japan/USA En/Ja, `12b77c4bc9c1…` | 8-KiB SRAM | 3,122 | Game-generated bytes persisted and reloaded exactly |
| Super Mario 64 USA, `17ce077343c6…` | 512-byte EEPROM | 3,482 | Game-generated bytes persisted and reloaded exactly |
| Ocarina of Time USA Rev 2, `49acd3885f13…` | 32-KiB SRAM | 3,094 | Game-generated bytes persisted and reloaded exactly |

Each cartridge was tested with capture enabled and disabled in separate fresh private namespaces. Each write run verified its native device export against the file, same-process reopen, and unchanged available exposed RAM/frame/video/audio around an explicit flush. A separate process then verified exact imported device bytes at zero CPU frames. The two capture-mode runs also produced identical final device-file bytes. The scope is persistent cartridge media and those observations; no full internal-state equality is claimed.

The tested integration DLL SHA-256 is `5cb2f8669a59fdd21c4df27f634cae49a34329a0d5a9128874e132bab86a393f`, using the unchanged pinned core, normal local SPC/PIF firmware and game-generated save content. The tapes use ordinary menu/new-game inputs and reach the opening story scenes. They do not prove later gameplay completion. Initial data is the normal empty device for each write run, followed by the actual private file for each reload; no emulator save state or forced RNG initialization is used.

Final regressions pass **64/64 Release**, **23/23 affected Debug** with Khronos/synchronization validation (no recorded validation errors), and **18/18 headless Debug**. Three storage safety tests pass 35 assertions. A malformed 12-byte Super Metroid save was blocked before execution (0/3,122 steps) and left unchanged. The scope gate confirms 3,633 ares and 637 SameBoy source files unchanged, all 24 existing source overlays unchanged, and all pinned SNES/N64 metadata functions and the SNES board database unchanged. Save-file persistence does not erase prior cold-load/replay failures recorded under other configurations.
