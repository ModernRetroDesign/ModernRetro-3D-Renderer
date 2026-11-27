# Milestone 17 implementation and measured acceptance

November 20, 2026. M17 implements an offline profile workbench, evidence-aware readiness, inactive draft generation, reusable templates, guided authoring, private revisions and safe community exchange. The existing emulators retain gameplay authority. The [53-criterion audit](Milestone17CompletionAudit.md) gives the evidence and scope for each requirement; the [workbench guide](ProfileWorkbench.md) gives commands and formats.

The commercial result is deliberately bounded: twelve selected exact revisions were attempted, nine executed their declared 962-frame cold-load sequence and produced inactive drafts, and three were blocked before execution. Drafts do not establish semantic mappings or remaster support. A separate opt-in Super Mario Bros. profile improves an existing incomplete profile with an independently checked scene selector, passing six held-out checkpoints in 644-frame headless and Vulkan scenarios. Controlled original NES/SMS/N64/PS1 fixtures supply the complete authoring, replacement, template and package acceptance workflows.

## Baseline and preserved authority

The audit reused the existing profile manager, declarative decoder, F9/F10/F11 workspaces, memory discovery, tracking/graphics associations, camera/animation analysis, asset library, immutable recordings, native runner and compatibility database. Baseline Release builds and passes **44/44** tests in **112.53 seconds**. The M16 source checkpoint is preserved locally as `out/m17-baseline-source.zip`, SHA-256 `4e6ac83ab323cc48d92725d203ec49f3913c9d44922ed51ff3d997610e8b81ab`; earlier captures, failures, profiles and native SDKs remain intact. [Plan](Milestone17Plan.md).

There are no M17 emulator, adapter, observer-overlay, firmware or game-binary changes. ares v148 remains commit `0aafd85789215e84e1e43415c07d4c88461b7899`; SameBoy remains 1.0.5 commit `ea667ad79aa28409f034b1fd6da7304e1844750d`. The active M16-qualified native DLL remains SHA-256 `acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60`. The older `c09495...` binary and its scenarios remain separate historical configurations. No startup normalization, replay tolerance relaxation, core replacement or upstream repair was introduced. PS1 remains the user-authorized experimental ares backend.

## Working profile infrastructure

| Area | Result and verification boundary |
| --- | --- |
| Inventory/readiness | Catalog identity, backend revision, profile/visual availability, capability states, assets, regression provenance and next actions. Six rendering modes have required/optional checklists. Configured, observed, inferred, reviewed, verified, missing, unsupported and conflict states stay distinct. No single completeness percentage. |
| Scenario evidence | Exact ROM/system/backend/native digest, game/visual revisions and dependency fingerprints are checked before a passing report qualifies its scenario. A passing regression does not certify every semantic mapping. Selected-model cameras cannot establish gameplay/world readiness. |
| Draft bootstrap | Uses a real declared system/backend/memory descriptor and exact ROM identity. Missing objects/cameras remain absent. Copies same-game declarative material only as an incomplete draft. Separate ranked candidates retain evidence, contradictions, review and ambiguity without raw sample history. All six empty target modes export/reload with compatible presentation dimensions. |
| Immutable analysis | Bounded sampled recordings feed existing memory correlations, object tracking, screen/world graphics associations, observed cameras, source animation transitions and optional asset matching. Same-frame duplicate graphics identities remain ambiguous. No automatic semantic binding or unsafe worker-thread emulator calls. |
| Declarative mappings | Adds bounded dynamic object counts, explicit object-type conversion, scene selectors and edge-triggered observed events. Existing scalar/array, pointer, numeric conversion, orientation/velocity/health, camera and animation conditions remain usable without game-specific C++. Independent scenario scene references detect missing/wrong selectors. |
| Templates | Seven address-free versioned examples: console defaults, graphics architecture, camera behavior, object structure, animation, environment and visual style. Explicit selected rules, systems, prerequisites and replacement decisions; no copied game addresses or source identities. |
| Environment reuse | Applies an environment recipe as a referenced rule file, downgrades target-game classification to suggested and requires target review. Overlapping accepted selectors are diagnosed while existing first-accepted rule order and user/game priorities remain deterministic. |
| Guided authoring | F9 identification → gameplay → graphics → visuals → validation → export. Exact-context resumable progress, notes/skips, mappings/assets/offset/scale/rotation, links to existing F9/F10/F11 tools, read-only preview and protected Save As. Display-content scaling fixes readability at 300% DPI. |
| Revisions | Validated immutable snapshots with author, timestamp, parent, JSON-path differences, exact-head compare-and-swap, writer lock, comparison and restore-as-new-revision. Invalid/stale writes preserve the head. Private snapshots/checkout require no redistribution assertion and cannot be imported as community packages. |
| Exchange | Bounded offline data-only packages with explicit profile/per-asset licensing, source, attribution, compatibility and scoped quality claims. Clean quarantined import validates schemas, assets and dependency closure before atomic no-replace publication. No auto-activation, account, upload or arbitrary code. |
| Batch | Existing catalog/isolated native child runner, progress, per-game errors, timeout/cancel, Windows job memory limit and exact successful resume. Drafts include program, candidates, metadata and wizard progress. Analysis failures cannot qualify for resume. |

Replacement suggestions reuse the existing explainable asset matcher and its tags, dimensions, animation/direction and geometry/material information. Acceptance/correction remains explicit. F9/F10 retain alternative assets, transforms, camera/projection controls, original-view comparison, animation conditions/timing, mesh and directional sprite previews. A fixed or model-space camera is labelled by its actual scope; missing world/camera data retains native presentation. These features do not promise arbitrary retail-world recovery, arbitrary skeletal/glTF animation or every source format in portable packages.

## Inventory and real-game campaign

The final configured-library inventory contains **8,323 records in 66 bounded shards**: 8,263 identified records, 26 records with test evidence, 18 records matching inactive drafts and three blocked native records. The 18 draft rows cover **nine unique selected content identities** across historical/current configurations. They are not eighteen additional games. All 8,323 still require authoring for unqualified capabilities; the default-root inventory, without supplied original-fixture execution reports, records zero exact-report-qualified profiles/replacements. Original fixture acceptance is recorded separately below. A separate opt-in SMB-root inspection also remains partially mapped: its passing decoder/scene-selector scenario does not assert the broader reconstructed-scene stage. No coverage percentage or blanket verification is inferred.

Private evidence: `profile-inventory-qualified.private.json` plus its 66 shards, `profile-inventory-smb-scoped.private.json` and the earlier baseline inventories under `test-results/milestone17`. The original 8,314-record inventory predates the nine added native configurations and is retained as historical evidence.

The existing configured catalog was rescanned locally: **9,056 files hashed, zero exact duplicates**. Initial selection stayed at two per primary system rather than treating the suggested fifteen as a requirement to run unsupported content. The final analysis uses 600 warmup frames plus the existing 362-frame bounded input sequence, repeat 1, 32 sampled analysis frames, at most 512 selected captured memory bytes and a 2,048 MiB child-process cap. A generic input sequence may remain in a menu. It does not prove player/enemy access, playability, full completion or repeat determinism.

| System | Exact selected revisions | Final execution / analysis |
| --- | --- | --- |
| GBA | Advance Wars USA Rev1; Castlevania: Aria of Sorrow USA | Each 962/962 frames; inactive draft |
| Genesis | Sonic JE/Korea (En); Sonic 2 World RevB | Each 962/962 frames; inactive draft |
| NES | Super Mario Bros. World; Super Mario Bros. 3 USA Rev1 | Each 962/962 frames; inactive draft |
| N64 | Ocarina of Time USA Rev2; Super Mario 64 USA | Both blocked before execution; no draft |
| PS1 | Final Fantasy VII USA Disc1; Ridge Racer USA | Each 962/962 frames; inactive 3D-target draft |
| SNES | Donkey Kong Country USA Rev2; Super Metroid Japan/USA | DKC 962/962 and draft; Super Metroid blocked before execution |

Hashes/native identities are preserved in local selection/reports and public exact-revision compatibility metadata. The final nine successful runs execute **8,658 frames**, sample **288 frames** and generate no automatically verified mappings. The three blocked cases retain existing integration limitations; M17 does not establish new stock-emulator causality or attempt repairs. The first analysis run, the later two failed PS1 authoring attempts and corrected final run all remain local evidence. Matching resume reuses **all nine successful run IDs/drafts** and retries only the three blocked cases. Batch exit 1 records those blocks rather than hiding them. Final evidence is `test-results/milestone17/campaign-qualified`, its preserved first summary, timing and `profiles/generated/m17-qualified`; none is automatically activated.

The public database grows **80→89 configuration records**, preserving historical records and adding nine actually executed configurations with the current SDK identity. Only the new SMB record adds partial scene/display reconstruction evidence; no commercial replacement or complete-game status is promoted. Inactive alternative roots and repeated native configurations are not additional unique compatible titles.

### Scoped commercial profile improvement

The separate [SMB scene-reference root](../examples/reconstruction/m17-smb-scenes/README.md) reuses the previously qualified selected display coordinates and adds a scene selector from the established active-mode RAM field at `0x770`, using the same explicit one-frame copied-observation age. Six frozen held-out gameplay references independently expect `m17-smb-scene-reference-1`. **644/644 headless frames and 644/644 Vulkan frames pass**, with six `decoded.scene-match` metrics equal to 1.0. A new public metadata-only [scenario](../compatibility/local/scenarios/m17-smb-scene.json) and [local suite](../compatibility/local-m17.json) pin exact game/native/profile identities. Default profiles and older recipes are unchanged.

The target has an authored pixel-plane camera, display coordinates and instance alias 1. Only scene code 1 in those six intervals is qualified. Other scene codes, transitions, native entity ownership, world depth, enemy/animation semantics and retail replacements remain unverified. A scene selector does not turn this partial display profile into a whole-game remaster.

## Critical end-to-end acceptance

| Test | Executed evidence |
| --- | --- |
| A — 2D profile creation | Original NES Signal Yard in real ares: blind typed X/Y search before known-map consultation, held-out hardware alignment, independent OAM enemy association, observed animation, replacement assets, complete JSON export/reload, read-only current preview, live staged activation and subsequent emulator-owned movement. `vulkan_analysis` renders all ten F9 panels. `vulkan_reconstruction_2d` separately verifies original composites, tile classification, environment and replacement export/render. No commercial imagery or invented positions supply this fixture. |
| B — 3D profile creation | Original N64 and PS1 homebrew execute native 3D gameplay. Existing source metadata qualifies objects/camera/geometry; alternate modern meshes and directional sprites, axes/directions, depth occlusion, grounding, per-instance suppression, export/reload and camera alignment all pass. `vulkan_reconstruction_n64`, `vulkan_reconstruction_ps1` and `compatibility_vulkan_acceptance` preserve native input/frame, selected memory and video comparisons. This qualifies controlled original games, not arbitrary retail N64/PS1 semantics. |
| C — template reuse | `vulkan_reconstruction_reuse` transfers an address-free NES environment recipe to an inactive SMS draft, rejects transfer of native bindings/verified classification, performs explicit target-fixture review, retains SMS game-specific bindings, exports/reloads and renders subsequent native gameplay. Core tests exercise all seven recipe kinds, prerequisites, target conflicts and explicit overrides. |
| D — community round trip | Actual original NES and N64 profiles/dependencies export, parse and import into clean roots. Scoped passing quality claims reject changed visual bytes. Imported attribution/claims remain intact with local verification false. Each clean root runs a native/Vulkan replacement scenario; an invalid update is rejected without publication, and the prior import runs again. Immutable saves reject invalid/stale head changes. Independent Python checks validate both actual exported packages. |

Manual native UI acceptance uses the original NES fixture in an isolated copied profile root. Saved actual UI context is resumed with the existing independently verified two-object/camera/animation acceptance program; it is a controlled fixture setup, not new automatic discovery. Save/resume, two-object preview, export/reload/live activation, rejected same-ID changed bytes, unchanged saved SHA-256, successful Save As and a private revision with both distribution checkboxes unchecked all pass. The window was closed normally. `test-results/milestone17/ui-verification.private.json` records artifact hashes and observed actions. No commercial application or account was changed.

## Verification results

| Check | Final result | Local evidence |
| --- | --- | --- |
| Combined Debug build/suite | **48/48**, 313.53 s; 23 GPU-labelled tests | `out/m17-qualified-debug-final-build.log`, `out/m17-qualified-debug-tests.log`, full `out/m17-qualified-debug-lasttest.log` |
| Combined Release build/suite | **48/48**, 136.78 s; 23 GPU-labelled tests | `out/m17-volume-release-build.log`, `out/m17-complete-release-tests.log`, full `out/m17-complete-release-lasttest.log` |
| Independent app-free mock-only Release | **12/12**, 8.72 s | `out/m17-complete-mock-build.log`, `out/m17-complete-mock-tests.log` |
| Workbench core | **10 cases / 269 assertions** pass | Full Debug/Release captured output |
| Existing expanded core tests | Compatibility **34/888**; analysis **30/356**; reconstruction **29/3,005** cases/assertions pass | Full Debug/Release captured output |
| Native batch | Original valid/invalid NES isolation, timeout, cancellation, exact successful resume pass | `profile_batch_native` in both full suites |
| Actual package schema check | Two offline schemas, seven templates, two actual exported packages and negative mutations pass | `out/m17-exported-package-schemas.log` |
| Compatibility schema QA | Six schemas, 70 public documents, 14 negative mutations pass | `out/m17-final-public-schema.log` |
| Emulator scope/source gate | 24 reviewed integrations, 24 overlays, 3,633 ares/637 SameBoy unchanged source files; four rejected negatives | `out/m17-final-emulator-scope.json` |
| Optional companion interchange | Renderer **2/2**, ten assertions; existing companion test **1/1** | `out/m17-interop-renderer.log`, `out/m17-interop-studio.log` |
| CLI guide example | Actual empty original-NES draft with console-default template saves inactive | `out/m17-guide-bootstrap.log` |

Final Debug runs use the local Khronos layer, `VK_LAYER_VALIDATE_SYNC=1`, `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` and the established implicit-layer exclusion. Captured output contains **19 renderer validation-enabled messages** and **zero VUID/validation errors** on the NVIDIA GeForce RTX 5080. The earlier deprecated layer-enable setting was replaced for this final run. The independent N64 native Vulkan context remains separate. These results do not assert that the same validation layer/device is available on every user's machine.

Tests cover all retained families: GB/GBC, NES, SMS, Genesis, SNES, GBA, N64 and PS1. Rendering includes original/native comparison, enhanced 2D, sprite/mesh/hybrid presentation, reconstructed environments, original geometry, modern meshes and roaming directional sprites. Native N64 uses its existing separate Vulkan device. Full hidden-state or portable save-state equality remains unavailable; authority comparisons name their actual input/frame, selected copied RAM and native video scope.

Package/revision tests reject traversal, rooted/reserved/case-alias paths, executables/scripts, duplicate JSON keys/files, resource overflows, incompatible versions, absent rights, missing/malformed assets, unreferenced payload and attempts to overwrite existing roots. Failed activation preserves the working presentation. Private snapshots cannot bypass public redistribution checks. Existing JSON schema validation and independent Python negatives both run. Community quality is an external scoped claim until local execution, even when source metadata says verified.

Failures discovered during M17 are retained rather than hidden: duplicate same-frame graphics IDs caused animation inference failure (now explicit ambiguity/exclusion); new globals initially lacked the custom validator's required-array declaration (fixed and actual SMB replay rerun); deep original-fixture output hit the existing Windows report-export path limit (short isolated output now passes); the old catalog test assumed twelve local entries (now asserts the exact nine M17 additions and only one scoped partial profile); two PS1 3D-target drafts initially declared plane presentation (now all six empty modes round-trip). A mock-only CTest command without Multi-Config `-C` ran no tests; the explicit Release rerun is the counted result. These are tooling/integration corrections, not emulator fixes.

## Measured authoring cost and productivity

Final nine-game immutable analysis, in milliseconds unless stated:

| Measurement | Minimum | Median | Maximum |
| --- | ---: | ---: | ---: |
| Analysis total | 32.133 | 33.167 | 39.977 |
| Memory analysis | 0.000 | 0.0003 | 2.335 |
| Graphics association | 0.0108 | 0.1185 | 0.6927 |
| Draft generation | 20.286 | 21.197 | 25.672 |
| Selected observation payload bytes | 16,384 | 55,936 | 330,368 |
| Suggestions per run | 0 | 3 | 192 |

The final campaign takes **67.079 seconds** for twelve attempts/nine successful drafts (about **8.05 successful drafts/minute**, including blocked attempts and native cold loads). Exact resume takes **9.397 seconds**, reuses all nine successful reports/drafts and retries only the three blocked cases. It does not execute another 8,658 frames. There are **629 suggestions**, zero batch acceptances, zero rejections and zero automatically verified semantic mappings. Timing is observed wall time on this machine, not a portable throughput guarantee. Asset lookup is not measured in this retail analyzer run because no asset library was supplied.

Actual original-fixture Release reconstruction workflows separately measure lookup, validation/save, activation and baking. These single-run CPU wall times are retained from the complete Release GPU check; they are not a before/after benchmark:

| Fixture | Asset lookup ms | Schema validation + save ms | Activation ms | Generation/save/activation ms | Bake ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| NES 2D | 0.0064 | 179.394 | 23.952 | 203.720 | 5.460 |
| SMS reuse | 0.0059 | 173.958 | 24.921 | 199.254 | 4.684 |
| N64 | 0.0058 | 151.855 | 22.863 | 177.046 | 4.690 |
| PS1 | 0.0048 | 160.552 | 22.210 | 183.994 | 4.729 |

Each produced atlas uses **451,584 bytes**. Private source references, metrics and configuration are recorded in `test-results/milestone17/measured-evidence.private.json`; per-fixture `m17-authoring-costs.json` and all original run logs remain local. Later Debug timings are separate observations and do not replace these Release measurements.

The process cap, selected payload byte count and actual atlas bytes are separate memory measurements; they are not a measurement of the entire application's incremental RSS. Analysis reads immutable captured data and does not perform synchronous discovery scans inside normal native execution. Missing copied RAM is reported, rather than read through unsafe emulator APIs. No paired pre/post authoring study was performed, so actions saved or percentage productivity gains remain unmeasured. Batch suggestions accepted/rejected/automatically verified are explicitly zero; controlled manual/UI verification is recorded separately.

## Safety, licensing and interoperability

Packages are an offline uncompressed hex JSON file table: 16 MiB container/decoded total, 4 MiB/file, 128 files and bounded JSON/metadata. Current portable and private revision formats accept validated JSON/RGBA dependency closure; GLTF/bin and other formats fail explicitly even if the ordinary local asset loader supports them. Quarantine/checkout publishes a new isolated root atomically without replacing any existing directory, checks linked/reparse ancestors and requires explicit later activation. F9's existing two-file local export remains exception-safe rather than crash-atomic; it now rejects different bytes under an existing ID. Exact-head immutable history is the safer review boundary for further edits.

Automatic collection never includes ROMs, BIOS, saves, raw RAM, captures or extracted commercial media. Supported dependency paths still need accurate author/right declarations; no copyright classifier is claimed. Private generated/analysis/quarantine/output paths are ignored. Nothing was uploaded, auto-published, merged or committed. Existing MIT project license, free official releases, all runtime pins and required notices remain unchanged; there is no new dependency. The scope audit checks 24 integration entries, 24 overlays, 3,633 pristine ares and 637 pristine SameBoy upstream files, plus four rejected negative mutations. [Dependency audit](DependencyAudit.md) / [Licensing](Licensing.md).

The available independent RAM Discovery Studio documentation/schema/model were rechecked read-only. Its actual Synthetic Trace merged export passes the renderer's two selected interoperability tests (ten assertions) and its own existing filtered .NET test (1/1, no rebuild/restore or external edits). This verifies interchange preservation, not commercial discovery or new M17 field export through fixture-specific bindings. Profile Studio is unavailable; no schema/API was invented. No GPL implementation was copied or linked. [Interoperability](ModernRetroToolInteroperability.md).

## Files and remaining work

Relative to the preserved 589-file M16 checkpoint, M17 creates **37 files**, modifies **40 existing files**, and removes none. Preexisting M15/M16 work in the working tree is preserved; it is not attributed to M17. The complete path/hash delta and final source inventory are recorded privately under `test-results/milestone17`.

| File group | Created or changed |
| --- | --- |
| New public APIs/implementation | `ProfileWorkbench`, `ProfileBootstrap`, `ProfileAnalysis`, `ProfileTemplates`, `ProfileWizard`, `ProfileExchange` headers under `include/ModernRetro3dRenderer` and implementations under `src/profiles`; `ProfileWorkbenchMain.cpp`, `ProfileExchangeMain.cpp`; `src/application/AuthoringUiScale.hpp`. |
| Decoder/profile/runtime integration | `DeclarativeDecoder.hpp`, `NativeCompatibility.hpp`, `Compatibility.hpp`, `ProceduralReconstruction.hpp`; `src/analysis/{AnalysisStorage,DeclarativeDecoder,DeclarativeProgram,ProfileAuthoring}.cpp`; `src/reconstruction/Procedural.cpp`; `src/compatibility/{Command,LibraryCommand,Metrics,Models}.cpp`. |
| Authoring application | `GameAnalysisUi.hpp/.cpp`, `CompatibilityWorkspace.hpp/.cpp`, `ReconstructionWorkspace.cpp`, `ConsoleSession.cpp`. |
| Schemas/templates | New `profile-package.schema.json`, `profile-template.schema.json` and seven `profiles/templates/*.json`; changes to existing declarative/game profile and compatibility manifest/report/suite schemas. |
| Tests/validation | New `tests/ProfileWorkbench.cpp`, `tests/ProfileBatch.cpp`, `tools/validate_profile_workbench.py`; extended `tests/{Analysis,Compatibility,CompatibilityAcceptance,Reconstruction}.cpp`. |
| Actual compatibility/profile metadata | `compatibility/database.json`, new `compatibility/local-m17.json`, new scoped SMB scene scenario, four files under `examples/reconstruction/m17-smb-scenes`. No commercial executable/media payload. |
| Build/project/documentation | `CMakeLists.txt`, `.gitignore`, `AGENTS.md`, README/status; new plan/workbench/report/audit; updates to Building, CommercialGameLibrary, DependencyAudit, Licensing, ProfileAuthoring and ModernRetroToolInteroperability. |

The qualified source archive is local and excludes private/generated evidence, commercial files and native binaries. Its SHA-256 and independently checked per-entry hashes are in the final private inventory; the baseline archive/hash remains unchanged. There is no release publish, version tag or remote push implied by this checkpoint.

Remaining authoring bottlenecks are semantic review and independent gameplay references, retail world/camera/animation recovery, supported executable boot paths, licensed replacement content, large-profile asset formats, long Windows output paths and lack of a measured before/after human productivity baseline. M18 priorities should be selected-game authoring with independently annotated scenarios; broadened safe asset packaging only after format/security qualification; UI-driven private checkout/merge review; bounded catalog/readiness performance; and additional verified companion interchange when an actual export becomes available. Emulator repairs and adding/upgrading cores remain outside this renderer milestone.
