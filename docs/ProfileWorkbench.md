# Profile workbench and local exchange

M17 extends the existing profile manager, F9/F10/F11 authoring, immutable recordings and native runner. It does not change emulation. Generated mappings remain reviewable proposals; missing player, enemy, camera, world or animation data stays absent.

## Inventory and readiness

`mrr_profile_workbench --inventory --database compatibility/database.json --profiles profiles --output test-results/milestone17/inventory.json` inventories catalog records and their profile requirements. A native build also accepts `--catalog` with the existing private library catalog. Large catalogs are written in bounded 128-record shards with a small index. Ctrl+C retains partial output and marks the index incomplete. `--draft-root` selects a generated-draft directory; the default is `profiles/generated`. Discovery is bounded and never activates a draft.

F11 → **Profile readiness** includes an optional paged view of loaded executable library identities. Choose a mode to see required/optional capabilities, missing data, evidence state, next authoring steps and scope limits. A selected-model camera does not establish game-world or roaming-character support. A profile file or system capability declaration does not establish tested game support. Exact scenario evidence checks game/native/game-profile/visual/dependency revisions. A passing scene regression does not verify every semantic field or every rendering mode. Counts describe records, including distinct native configurations and historical unidentified planning entries, rather than unique compatible titles; there is no misleading aggregate percentage.

## Inactive drafts and reusable templates

For an original shipped fixture, a reproducible example is:

```powershell
mrr_profile_workbench --bootstrap --profiles profiles --system nes-ntsc --backend ares --hash 9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421 --revision v148 --configuration original-fixture-cold-load --id original-fixture-draft --name "Original fixture draft" --mode enhanced2d --output profiles/generated/original-fixture-draft --template profiles/templates/console-defaults.json --rule reviewed-recipe --replace-target pixels
```

Choose a fresh output directory. Bootstrap uses the declared system/backend and exact game hash. `--candidates` imports typed same-context discoveries with evidence, scores and contradictions. Candidates remain separate from executable object mappings. Empty semantics produce an empty, incomplete decoder, original-source fallback and no placeholder actors or automatic activation. Candidate files retain no raw memory history.

Each standalone draft includes game/system/visual JSON, `draft.json`, `program.json`, `candidates.json` and a resumable `wizard.json`. Load its root explicitly, resume the wizard, and import candidates through F9. An incomplete decoder retains the native framebuffer. Imported review claims still need local checking. A changed verified profile should use a fresh Save-as ID or a revision checkout; F9 rejects replacing different saved profile bytes accidentally.

Seven versioned examples under `profiles/templates` cover console defaults, graphics architecture, camera behavior, object structure, animation, environment and visual style. A template declares systems, required capabilities/observations, selected rules, limitations and verification requirements. Apply only named `--rule` IDs. Capability/observation flags are explicit author assertions, not automatic verification. Missing prerequisites skip a rule; competing existing values produce conflicts until a target is explicitly reconsidered. Object and animation recipes remain unbound proposals. Templates cannot contain memory locations, pointer chains, banks, ROM identities or graphics-object IDs.

Environment recipes become referenced JSON rule files in the new root. Their target-game classification returns to suggested state; source addresses and source-game verification are not transferred. Review valid cells and retain unmatched cells as unknown before activation. Existing first accepted environment-rule order and verified user/game override conventions remain deterministic. Overlapping selectors are diagnosed; cached diagnostics avoid repeating pairwise work each frame.

## Guided authoring and preview

F9 → **Profile wizard** guides identification, gameplay interpretation, graphics interpretation, visual configuration, scenario validation and export. Stages can be skipped with notes. Progress records exact game/backend/revision/configuration, mappings, animation/camera settings, per-instance assets, offsets, scale and rotation. Save/resume does not activate anything. The wizard navigates to existing discovery/structure/graphics/animation tools and F11 validation. F10 continues to provide grouping, geometry, asset matching, environment, material and replacement previews.

Mappings support bounded arrays, non-indexed dynamic `count` up to the authored maximum, direct reviewed type conversion, typed/bit/fixed storage, conditions, orientation, velocity, health and animation fields. `type` must convert explicitly to the renderer object-type enum; unrelated native codes are not guessed. Globals `scene`, `event` and `eventObject` are optional non-indexed reviewed mappings. Numeric scene codes namespace the authored scene ID. Event zero means absent; 1–10 select `GameplayEventType + 1` on value changes, with an optional current mapped object. Repeated same-kind events need a zero/change in the mapped source. These are presentation observations. They do not synthesize game scripts, collisions, AI or progression. Independent manifest `references[].scene` checks scene selectors without deriving the expected value from the mapping under test.

Normal visual switches preserve existing decoded identity/animation clocks. Current-state preview and profile activation use the established owner-thread path, staged resources and rollback. Missing copied history or qualified geometry keeps the last working presentation until a natural game frame supplies valid observations. Cancellation, reset and failed activation do not force extra native execution.

## Bounded batch analysis

Use the existing runner with `--catalog FILE --run --profile-analysis --profile-output profiles/generated --output test-results/milestone17`. Existing selectors, firmware configuration, timeouts and resume remain available. Additional controls include `--max-games` (up to 90), `--analysis-frames` (2–128), `--analysis-memory-bytes` (0–4096) and `--process-memory-mib` (256–8192). The default analysis uses 32 sampled frames and at most 512 captured bytes. Native child processes have job-lifetime and memory bounds, timeout and cancellation. F11 exposes these controls. A generic input script may stay in menus; it cannot establish player/enemy access.

The analyzer reads already captured immutable observations. It ranks memory correlations, object/graphics associations, observed cameras, source animation changes and optional asset matches. Same-frame duplicate graphics identities are ambiguous and are excluded from animation inference. No emulator APIs run on analysis workers. Ranked graphics slots, texture hashes, draw order, motion and decoded aliases do not automatically become persistent native identities. Exported analysis records exact native report references, costs, missing data and zero automatic semantic verifications. Metadata-only recordings have no raw memory to scan.

Use short local output paths on Windows. The existing compatibility report exporter can reject deeply nested staging paths at the legacy path limit; such failures are isolated and preserved rather than treated as passes. Batch resume verifies input/content/native/runner/profile conditions and existing report/draft artifacts. A failed or cancelled analysis is not a reusable completed draft.

## Private revisions

F9 → **Community and revisions** saves schema-validated immutable snapshots, records author/time/parent, shows JSON-path differences, compares revisions and restores an earlier snapshot as a new revision. Saving checks the exact previously read head and takes a store lock. Conflicting or invalid edits preserve the head and previous snapshots. Read the head before editing an existing store. Save As uses a new identity/store.

Private revision capture does not require a redistribution declaration. It uses a distinct `mrr-private-profile-snapshot` envelope, with unreviewed private provenance. Community import rejects that envelope. Checkout creates a new isolated root for explicit activation; it cannot overwrite an existing root. The exchange CLI accepts one local request JSON:

```json
{"action":"snapshot","profiles":"profiles","visual":"signal-yard-hybrid","store":"out/my-profile-history","author":"Local author","expectedHead":""}
```

Create the store directory first. `head` reads its exact head bytes. `compare` uses `revision` and `otherRevision`. `restore` takes `revision`, `author` and `expectedHead`; it appends history. `checkout` takes `revision` and a new `destination`. `export-revision` creates a community package only when the snapshot has adequate redistribution/original-asset declarations. Private checkout remains available without publishing or licensing assumptions.

## Community packages

`mrr_profile_exchange REQUEST.json` exports and imports local packages, without accounts, network or automatic publishing. For the original built-in-asset fixture:

```json
{"action":"export","profiles":"profiles","visual":"signal-yard-hybrid","provenance":{"author":"ModernRetro3dRenderer contributors","license":"MIT","source":"Original shipped fixture","attribution":"ModernRetro3dRenderer LICENSE","redistributionAllowed":true,"originalReplacement":true},"assetRights":{},"output":"out/original-profile-package.json"}
```

Externally bundled assets require separate `assetRights` entries keyed by their relative paths, each declaring author, license/conditions, source, attribution, redistribution permission and original replacement origin. The UI form applies its stated provenance to every included asset; the CLI supports different licenses per asset. These declarations are explicit claims, not an automated copyright detector. An optional exact passing `report` adds scoped quality evidence: native/profile revisions, verification date, modes, declared tested scenes, observed object/clip IDs and scenario references. Changed profile/dependency bytes reject the claim. Observed IDs/clips are not a universal semantic certificate.

```json
{"action":"import","package":"out/original-profile-package.json","destination":"out/isolated-import"}
```

The legacy package is an uncompressed JSON file table with hex-encoded payloads.
Limits: 16 MiB container/decoded total, 4 MiB per file, 128 files, bounded JSON
depth/nodes and metadata lists. One system, game and visual root is validated
with exact hashes and dependency closure. JSON, referenced RGBA, glTF/GLB and
validated BIN buffers are supported. PNG, audio and movies require the separate
Milestone 25 complete directory-package format. Legacy limits remain unchanged.
Paths reject traversal, rooted/drive/UNC paths, backslashes, reserved names,
duplicate/case-alias paths and linked/reparse ancestors. Whole-root schemas,
assets and required modules are loaded before atomic no-replace publication.
Unreferenced payloads, executables, scripts, incompatible versions and
malformed/missing assets are rejected. Unknown versions are not silently migrated.

ROMs, firmware, save states, captures, raw RAM and extracted commercial textures/models/audio are not automatically included. Collection follows validated profile dependencies and requires explicit asset declarations for community export. Imported per-asset attribution, licensing, quality evidence and test references are preserved in `community-import.json`. Imported quality is always an external claim with `localVerification=false`, and activation is explicit. Keep private projects, drafts, revisions and test evidence outside public source publication. The standard generated/analysis/quarantine paths are ignored.

Project MIT licensing and dependency notices remain unchanged. Official releases remain free; this does not add a restriction on otherwise permitted third-party redistribution. See [M17 measured results](Milestone17ImplementationReport.md), [licensing](Licensing.md) and [optional tool interchange](ModernRetroToolInteroperability.md).
