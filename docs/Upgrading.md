# Upgrade and data-preservation guide

Milestone 29 is under qualification and is **NOT_RELEASE_READY**. Installing a
new executable is not evidence that all older data or hardware configurations
have been qualified. See [current verification](Milestone29Verification.md) and
the [acceptance matrix](../compatibility/experience-m29-acceptance.json).

## Before trying a newer build

1. Finish game saving and stop the application, Captured Scene Viewer, authoring
   operations and tests that write the selected data. Keep the old application
   and its dependency/runtime identities available.
2. Make independent copies of your private data into a new private backup
   directory. Preserve the whole project vault and associated dependencies,
   rather than only its head document. Keep card profiles, controller settings,
   normal save files and their metadata together. A copy made while a writer is
   active may be inconsistent; checksums do not make it an application checkpoint.
3. Verify copied file counts and hashes. Store backups separately from the new
   installation, source tree, public packages and test scratch folders.
4. Try the new build with copies first. Review compatibility/preflight findings.
   If a version or required dependency is unsupported, retain the original and
   the diagnostic; do not change version fields or remove integrity checks.

No automatic cleanup, cloud upload, format guessing or native machine-state
conversion is part of this workflow. Do not run two application versions against
the same writable project, package registry, card or save device.

## Data families

| Data | What to preserve and verify |
|---|---|
| Remaster projects | Entire vault: saved head, immutable revisions/blobs, manual history, autosaves and recovery evidence. Open a copy and inspect assets, drafts, undo/history and recovery candidates. |
| Profiles | Original JSON and referenced resources, rights and exact game/backend target. Use normal profile validation; a filename alone is not compatibility evidence. |
| Installed remaster packages | Private registry, ordered installed packages, original package directories and activation/conflict evidence. Do not reconstruct registry ownership from a profile catalog alone. |
| Controller profiles | Private profiles, per-game/system/device scope and assignments. Confirm physical devices separately from virtual-fixture tests. Start and menu mappings must remain distinct. |
| Scene captures | Original immutable `.mrrscene` files and the project vaults that reference them. Reopen copies without game/BIOS/native libraries and verify dependency closure and actual rendered output. |
| Coverage/review ledgers | Capture and resource identities, inventories, per-instance reviews, comparisons and history inside the project. A review remains historical if its draft/resources change. |
| Screenshots and metadata | Actual PNGs and private project metadata, including capture/draft association and dimensions. A metadata entry does not establish that its file is present or intact. |
| Photo bookmarks | Private bookmark exports and project revisions containing named viewpoints. Restore a copied historical viewpoint and inspect its camera; do not edit the original capture. |
| Recording presets | Presentation/project settings and referenced local clips. Clips are not embedded or automatically revalidated merely because a preset opens. Keep incomplete clips and failure evidence. |
| Display preferences | Private SDR/scRGB preferences and UI settings. Unsupported output retains the documented fallback; a settings reload is not physical HDR calibration. |
| Normal cartridge saves | Exact game/backend/device files, declarations, backups and progress exports. Test an actual game-generated save followed by a fresh normal launch where qualified. Do not substitute emulator states. |
| PlayStation memory cards | Exact raw-card files, port/profile selections, game/group identity and backups. Respect the existing attach/detach and completed-game-save requirements. A serialized card file alone does not prove restored retail progress. |

These are preservation requirements, not a claim that every family has passed
Milestone 29 upgrade testing. Older-project reopening, installed-package
compatibility, normal progress restoration and hardware checks must each have
their own recorded evidence.

## Recovery and incompatible data

The existing project recovery interface lists retained authoring checkpoints.
Review a checkpoint in a disposable copy first; restoration changes authoring,
not gameplay. Retain previous valid revisions and the source of any imported
asset. Do not delete a missing-asset reference merely to make validation pass.

For normal progress, use the existing backup/import for unmounted files workflow after
unloading the cartridge or safely detaching the card. A corrupt or externally
changed primary is not silently replaced by a backup or a newly formatted card.
Raw saves/cards usually do not contain sufficient game identity; matching byte
counts alone cannot establish compatibility. See [Game Saves](GameSaves.md).

If a format needs a future migration, its implementation must validate the old
version and complete dependency closure, preserve an independent original,
write to new staged output, validate the result and retain prior valid history.
No general format migration is introduced by this guide. Current supported
version-1 data should be read through the normal validated interfaces.

N64 and retail/disc PlayStation production save states remain disabled.
Do not migrate or relabel native state payloads to bypass that restriction.
Existing PlayStation disc compatibility restrictions also remain in effect.

## Local historical-fixture qualification

The development upgrade driver uses an explicit bounded inventory of selected
older **owned** captured-scene projects, including source filesystem identities and
SHA-256 values. It rejects changed inputs, linked aliases and existing output
destinations, makes independent copies, opens only the copies and rechecks the
historical sources afterward. New screenshots/revisions in the copy must
preserve old authoring metadata and immutable dependencies. This is captured-scene
renderer/project evidence, not retail gameplay or native save-state equivalence.
The default command is plan-only. Actual GPU runs require the exclusive
regression workflow and matching current build identities.
