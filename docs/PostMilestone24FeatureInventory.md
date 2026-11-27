# Post-Milestone 24 feature inventory

Date: November 22, 2026. This is an audit, not feature implementation.
[Prioritized report](PostMilestone24FeatureAudit.md) /
[milestone acceptance review](PostMilestone24AcceptanceAudit.md) /
[machine-readable data](../compatibility/post-m24-feature-audit.json).

Each entry provides status, existing sources, actual user-facing behavior,
verification, limits, priority and proposed milestone. For missing features,
the listed files are inspected seams, not placeholder implementations.
Evidence marked retained/historical was reviewed, not rerun. Button rendering,
capability flags and configuration fields alone do not verify a complete workflow.

## Evidence register

- **FND — executed_in_audit**: Existing foundation checks rerun during this audit; no new test or feature implementation. [tests/Foundation.cpp](../tests/Foundation.cpp), [test-results/post-m24-audit/focused-checks.xml#foundation](../test-results/post-m24-audit/focused-checks.xml#foundation)
- **WB — executed_in_audit**: Existing profile_workbench checks rerun during this audit; no new test or feature implementation. [tests/ProfileWorkbench.cpp](../tests/ProfileWorkbench.cpp), [test-results/post-m24-audit/focused-checks.xml#profile_workbench](../test-results/post-m24-audit/focused-checks.xml#profile_workbench)
- **REC — executed_in_audit**: Existing reconstruction checks rerun during this audit; no new test or feature implementation. [tests/Reconstruction.cpp](../tests/Reconstruction.cpp), [test-results/post-m24-audit/focused-checks.xml#reconstruction](../test-results/post-m24-audit/focused-checks.xml#reconstruction)
- **ANALYSIS — executed_in_audit**: Existing game_analysis checks rerun during this audit; no new test or feature implementation. [tests/Analysis.cpp](../tests/Analysis.cpp), [test-results/post-m24-audit/focused-checks.xml#game_analysis](../test-results/post-m24-audit/focused-checks.xml#game_analysis)
- **COMP — executed_in_audit**: Existing compatibility checks rerun during this audit; no new test or feature implementation. [tests/Compatibility.cpp](../tests/Compatibility.cpp), [test-results/post-m24-audit/focused-checks.xml#compatibility](../test-results/post-m24-audit/focused-checks.xml#compatibility)
- **LIB — executed_in_audit**: Existing game_library checks rerun during this audit; no new test or feature implementation. [tests/GameLibrary.cpp](../tests/GameLibrary.cpp), [test-results/post-m24-audit/focused-checks.xml#game_library](../test-results/post-m24-audit/focused-checks.xml#game_library)
- **PERF — executed_in_audit**: Existing performance checks rerun during this audit; no new test or feature implementation. [tests/Performance.cpp](../tests/Performance.cpp), [test-results/post-m24-audit/focused-checks.xml#performance](../test-results/post-m24-audit/focused-checks.xml#performance)
- **SAVE — executed_in_audit**: Existing private_save_storage checks rerun during this audit; no new test or feature implementation. [tests/SaveStorage.cpp](../tests/SaveStorage.cpp), [test-results/post-m24-audit/focused-checks.xml#private_save_storage](../test-results/post-m24-audit/focused-checks.xml#private_save_storage)
- **STATE — executed_in_audit**: Existing savestate_storage checks rerun during this audit; no new test or feature implementation. [tests/SaveStateStore.cpp](../tests/SaveStateStore.cpp), [test-results/post-m24-audit/focused-checks.xml#savestate_storage](../test-results/post-m24-audit/focused-checks.xml#savestate_storage)
- **ART — executed_in_audit**: Existing art_direction checks rerun during this audit; no new test or feature implementation. [tests/ArtDirection.cpp](../tests/ArtDirection.cpp), [test-results/post-m24-audit/focused-checks.xml#art_direction](../test-results/post-m24-audit/focused-checks.xml#art_direction)
- **UI — executed_in_audit**: Existing enhanced2d checks rerun during this audit; no new test or feature implementation. [tests/Enhanced2D.cpp](../tests/Enhanced2D.cpp), [test-results/post-m24-audit/focused-checks.xml#enhanced2d](../test-results/post-m24-audit/focused-checks.xml#enhanced2d)
- **CINE — executed_in_audit**: Existing cinematic checks rerun during this audit; no new test or feature implementation. [tests/Cinematic.cpp](../tests/Cinematic.cpp), [test-results/post-m24-audit/focused-checks.xml#cinematic](../test-results/post-m24-audit/focused-checks.xml#cinematic)
- **AUDIO — executed_in_audit**: Existing audio checks rerun during this audit; no new test or feature implementation. [tests/Audio.cpp](../tests/Audio.cpp), [test-results/post-m24-audit/focused-checks.xml#audio](../test-results/post-m24-audit/focused-checks.xml#audio)
- **ENV — executed_in_audit**: Existing environment checks rerun during this audit; no new test or feature implementation. [tests/Environment.cpp](../tests/Environment.cpp), [test-results/post-m24-audit/focused-checks.xml#environment](../test-results/post-m24-audit/focused-checks.xml#environment)
- **CHAR — executed_in_audit**: Existing character checks rerun during this audit; no new test or feature implementation. [tests/Character.cpp](../tests/Character.cpp), [test-results/post-m24-audit/focused-checks.xml#character](../test-results/post-m24-audit/focused-checks.xml#character)
- **PACKAGE — executed_in_audit**: Existing package/privacy/notice tests rerun; they are fixtures, not a new public release. [tools/release_package.py](../tools/release_package.py), [test-results/post-m24-audit/focused-checks.xml#release_packaging](../test-results/post-m24-audit/focused-checks.xml#release_packaging), [test-results/post-m24-audit/focused-checks.xml#release_notices](../test-results/post-m24-audit/focused-checks.xml#release_notices)
- **SCOPE — hash_review_and_executed_gate**: Audit baseline matches all 1,036 completed M24 source hashes before edits; existing reviewed gate rerun; native DLL unchanged. [test-results/post-m24-audit/baseline.private.json](../test-results/post-m24-audit/baseline.private.json), [test-results/post-m24-audit/focused-checks.xml#emulator_scope](../test-results/post-m24-audit/focused-checks.xml#emulator_scope), [compatibility/art-direction-m24.json#/sourceScope](../compatibility/art-direction-m24.json#/sourceScope)
- **GPU — reviewed_retained_execution_evidence**: Retained M24 full Release/Debug 106/106, 46 GPU checks each, plus final affected validation and owned art reports. Not rerun as a full suite in this audit. [compatibility/art-direction-m24.json](../compatibility/art-direction-m24.json), [test-results/milestone24/verified-release-tests.xml](../test-results/milestone24/verified-release-tests.xml), [test-results/milestone24/final-debug-tests.xml](../test-results/milestone24/final-debug-tests.xml), [test-results/milestone24/final-resource-debug-tests.xml](../test-results/milestone24/final-resource-debug-tests.xml)
- **NATIVE — reviewed_retained_execution_evidence**: Retained genuine native backend/extraction/reconstruction tests in the unchanged M24 build; named original fixtures only. [test-results/milestone24/verified-release-tests.xml](../test-results/milestone24/verified-release-tests.xml), [docs/ArtDirectionCapabilities.md](../docs/ArtDirectionCapabilities.md)
- **RETAIL — reviewed_retained_execution_evidence**: Retained eight M24 retail prefixes: 19,298 frames / 440 frozen comparisons; selected Ridge mapping enhanced, seven Original fallbacks. [compatibility/art-direction-m24.json#/retail](../compatibility/art-direction-m24.json#/retail), [compatibility/art-direction-m24.json#/retailDebug](../compatibility/art-direction-m24.json#/retailDebug), [docs/Milestone24ImplementationReport.md](../docs/Milestone24ImplementationReport.md)
- **STATES — reviewed_retained_native_evidence_and_source**: Authoritative M23.6/23.7 classification and current native state gates; owned PS1 timing caveat retained. [docs/SaveStateCapabilityMatrix.md](../docs/SaveStateCapabilityMatrix.md), [docs/Milestone23-7RootCauseAnalysis.md](../docs/Milestone23-7RootCauseAnalysis.md), [compatibility/save-state-root-cause-m237.json](../compatibility/save-state-root-cause-m237.json), [test-results/milestone24/verified-release-tests.xml](../test-results/milestone24/verified-release-tests.xml)
- **SAVE_RETAIL — reviewed_historical_campaign**: Historical private save campaign for the three named retail cartridges at its recorded native binary; not rerun on the current SDK in this audit. [compatibility/integration-limitations/save-files.json](../compatibility/integration-limitations/save-files.json), [docs/SaveFilePersistence.md](../docs/SaveFilePersistence.md)
- **M11 — reviewed_historical_execution_report**: Original blind native NES authoring, recording/replay and bounded analysis evidence; user edits and state scopes remain explicit. [docs/Milestone11Verification.md](../docs/Milestone11Verification.md)
- **M6 — reviewed_retained_native_evidence**: Existing native NES input/mapping/lifecycle source and retained original fixture checks; no physical controller certification. [docs/NESIntegration.md](../docs/NESIntegration.md), [test-results/milestone24/verified-release-tests.xml](../test-results/milestone24/verified-release-tests.xml)
- **M14 — reviewed_historical_execution_report**: Original commercial library, loader/diagnostic campaign and explicit unavailable semantics; not a whole-game compatibility claim. [docs/Milestone14Verification.md](../docs/Milestone14Verification.md)
- **M17 — reviewed_historical_execution_report**: Original wizard/manual authoring, templates, package and revision evidence, including known non-crash-atomic legacy exports. [docs/Milestone17CompletionAudit.md](../docs/Milestone17CompletionAudit.md), [docs/Milestone17ImplementationReport.md](../docs/Milestone17ImplementationReport.md)
- **M19 — reviewed_historical_execution_report**: Recorded controlled performance and short stability evidence; no new long-session/hardware test claimed. [docs/Milestone19CompletionAudit.md](../docs/Milestone19CompletionAudit.md), [docs/Milestone19ImplementationReport.md](../docs/Milestone19ImplementationReport.md)
- **M21 — reviewed_historical_scope_report**: Native selective separation unavailable; injected device-change and controlled mixer-bus tests are not physical/native separation acceptance. [docs/Milestone21CompletionAudit.md](../docs/Milestone21CompletionAudit.md)
- **SOURCE — source_inspection_only**: Read source/API boundaries and targeted absence searches. For absent features, source files are seams inspected, not implementations; no successful feature test is claimed. [test-results/post-m24-audit/source-observations.private.json](../test-results/post-m24-audit/source-observations.private.json)

## Existing rendering and emulator framework


### CORE01 — Snapshot architecture, mock demos and Vulkan foundation

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [include/ModernRetro3dRenderer/Emulator.hpp](../include/ModernRetro3dRenderer/Emulator.hpp), [include/ModernRetro3dRenderer/Scene.hpp](../include/ModernRetro3dRenderer/Scene.hpp), [src/application/Main.cpp](../src/application/Main.cpp), [src/scene/Scene.cpp](../src/scene/Scene.cpp).
- **User-facing functionality:** Launch the original 2D mock, Vulkan scenes and snapshot-driven presentation.
- **Verification:** FND, GPU (see evidence register).
- **Known limits:** Mock gameplay is project-owned demonstration code; it is not reconstruction of commercial gameplay.
- **Priority / proposed milestone:** P2 / 25-29 regression gate.
- **Recommendation:** Retain foundation and authority regressions.

### CORE02 — Roaming 3D mock and sprite/mesh switching

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/scene/ArenaPresentation.cpp](../src/scene/ArenaPresentation.cpp), [src/application/ArenaInput.cpp](../src/application/ArenaInput.cpp), [include/ModernRetro3dRenderer/Camera.hpp](../include/ModernRetro3dRenderer/Camera.hpp).
- **User-facing functionality:** Roaming mock world, directional characters, combat demonstrations and camera/representation changes.
- **Verification:** FND, GPU (see evidence register).
- **Known limits:** Original mock fixture only; this does not establish retail character semantics.
- **Priority / proposed milestone:** P2 / 25-29 regression gate.
- **Recommendation:** Preserve mock isolation from emulator hardware authority.

### CORE03 — Existing SameBoy and ares backend lifecycle

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/emulation/CartridgeSession.cpp](../src/emulation/CartridgeSession.cpp), [adapters/sameboy/SameBoyAdapter.cpp](../adapters/sameboy/SameBoyAdapter.cpp), [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp).
- **User-facing functionality:** Load supported media, normal input, native video/audio, pause/reset and Original fallback across existing families.
- **Verification:** GPU, NATIVE, SCOPE (see evidence register).
- **Known limits:** Bounded boards/formats/regions and named native fixtures; not universal title compatibility.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Keep pins and native configuration identities unchanged.

### CORE04 — Universal 2D graphics extraction and reconstruction

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/emulation/GraphicsExtraction.cpp](../src/emulation/GraphicsExtraction.cpp), [src/emulation/AresGraphics.cpp](../src/emulation/AresGraphics.cpp), [src/emulation/NesGraphics.cpp](../src/emulation/NesGraphics.cpp).
- **User-facing functionality:** Inspect supported patterns, palettes, sprites/maps and render existing owned reconstructions.
- **Verification:** REC, NATIVE (see evidence register).
- **Known limits:** Per-system modes and multi-tile layouts remain partial; end-of-frame observations are not scanline-exact or semantic ground truth.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Expand reviewed coverage on existing cases without hardware-emulation fixes.

### CORE05 — N64 graphics and camera extraction

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/emulation/N64Graphics.cpp](../src/emulation/N64Graphics.cpp), [adapters/ares/NativeN64.cpp](../adapters/ares/NativeN64.cpp), [docs/N64MicrocodeSupport.md](../docs/N64MicrocodeSupport.md).
- **User-facing functionality:** Controlled owned task/texture capture, source meshes and qualified camera/replacements.
- **Verification:** GPU, NATIVE, RETAIL (see evidence register).
- **Known limits:** Controlled original microcode/texture contracts qualify; arbitrary retail F3D/F3DEX/custom microcode and world ownership are not recovered.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Expose exact extraction coverage and retain Original for unknown paths.

### CORE06 — PS1 graphics, GTE and camera extraction

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/emulation/Ps1Graphics.cpp](../src/emulation/Ps1Graphics.cpp), [adapters/ares/NativePs1.cpp](../adapters/ares/NativePs1.cpp), [src/reconstruction/ProjectionModel.cpp](../src/reconstruction/ProjectionModel.cpp).
- **User-facing functionality:** GP0/GTE/VRAM inspection, owned scene presentation and selected Ridge title-model reconstruction.
- **Verification:** GPU, RETAIL (see evidence register).
- **Known limits:** Partial commands, texture feedback/order limitations and unavailable general model/view/world separation; not full retail reconstruction.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Keep source-space/provenance labels and qualify only reviewed model contracts.

### CORE07 — General commercial semantic remastering

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/analysis/DeclarativeDecoder.cpp](../src/analysis/DeclarativeDecoder.cpp), [src/profiles/ProfileWorkbench.cpp](../src/profiles/ProfileWorkbench.cpp), [docs/Milestone16Ps1ModelResults.md](../docs/Milestone16Ps1ModelResults.md).
- **User-facing functionality:** Explicit exact-game profiles support selected display/model observations and honest Original fallback.
- **Verification:** WB, RETAIL (see evidence register).
- **Known limits:** Seven M24 retail prefixes have no enhanced mapping. Title models, graphics slots and inferred aliases do not prove whole-game objects/cameras/animations.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Track reviewed scene/object coverage without inventing whole-game percentages.

### CORE08 — Skeletal animation, attachments, retargeting and sprite baking

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/scene/Character.cpp](../src/scene/Character.cpp), [src/scene/SkeletalGltf.cpp](../src/scene/SkeletalGltf.cpp), [src/reconstruction/SkeletalBaker.cpp](../src/reconstruction/SkeletalBaker.cpp), [src/application/ProfileUi.cpp](../src/application/ProfileUi.cpp).
- **User-facing functionality:** Preview imported bounded rigs, compatible retarget maps, attachments and 4/8/16-direction atlases.
- **Verification:** CHAR, REC, GPU (see evidence register).
- **Known limits:** Compatible declared rigs/TRS clips; no general topology repair, IK, arbitrary animation recovery or retail rig qualification.
- **Priority / proposed milestone:** P2 / 25-29 regression gate.
- **Recommendation:** Retain owned-rig/feet/root authority tests.

### CORE09 — PBR, raster lighting, shadows and post effects

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/rendering/VulkanAdvanced.cpp](../src/rendering/VulkanAdvanced.cpp), [src/scene/Graphics.cpp](../src/scene/Graphics.cpp), [shaders/advanced.glsl](../shaders/advanced.glsl), [shaders/post.frag](../shaders/post.frag).
- **User-facing functionality:** Materials, raster shadows, environment/SSR approximations, particles and parametric grades.
- **Verification:** FND, GPU (see evidence register).
- **Known limits:** Raster techniques and named local GPU; reflection/refraction approximations are not ray tracing or perfect native graphics reproduction.
- **Priority / proposed milestone:** P2 / 25-29 regression gate.
- **Recommendation:** Preserve neutral paths, color semantics and available GPU validation.

### CORE10 — Environment presentation and contextual rules

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/environment/Environment.cpp](../src/environment/Environment.cpp), [src/environment/EnvironmentProfile.cpp](../src/environment/EnvironmentProfile.cpp), [src/application/ConsoleEnvironment.cpp](../src/application/ConsoleEnvironment.cpp).
- **User-facing functionality:** Author water, skies, weather, foliage, decals and source-clock transitions through existing profiles.
- **Verification:** ENV, GPU (see evidence register).
- **Known limits:** Authored regions/owned world; analytic clouds/haze, environment-only mirrors and unverified retail water/climate semantics.
- **Priority / proposed milestone:** P2 / 25-29 regression gate.
- **Recommendation:** Retain unsupported-context fallback; do not equate authored regions with recovered game state.

### CORE11 — Original audio and replacement mixer

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/audio/AudioProfile.cpp](../src/audio/AudioProfile.cpp), [src/application/ConsoleAudio.cpp](../src/application/ConsoleAudio.cpp), [include/ModernRetro3dRenderer/Audio.hpp](../include/ModernRetro3dRenderer/Audio.hpp).
- **User-facing functionality:** Original PCM, supported replacement streams, buses/loops/fades/spatial ambience and source-event sounds.
- **Verification:** AUDIO, GPU (see evidence register).
- **Known limits:** Native cores expose mixed PCM; selective channel suppression is separately unavailable. Retail semantic event mappings and physical device qualification remain bounded.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Preserve original output and honest routing capabilities.

### CORE12 — Cinematic/video, dialogue and source-clock presentation

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/cinematic/Cinematic.cpp](../src/cinematic/Cinematic.cpp), [src/cinematic/CinematicProfile.cpp](../src/cinematic/CinematicProfile.cpp), [src/application/ConsoleCinematic.cpp](../src/application/ConsoleCinematic.cpp).
- **User-facing functionality:** Optional existing FFmpeg movie playback, source-driven start/end/skip, camera tracks, captions and portraits.
- **Verification:** CINE, GPU (see evidence register).
- **Known limits:** Owned source contracts; subset of codecs/formats and SDR decoding. Retail cinematic identity/dialogue is not qualified.
- **Priority / proposed milestone:** P2 / 25-29 regression gate.
- **Recommendation:** Retain native-script authority and Original fallback.

### CORE13 — Texture, palette and reviewed material candidates

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/art/Texture.cpp](../src/art/Texture.cpp), [src/art/MaterialMaps.cpp](../src/art/MaterialMaps.cpp), [src/art/ArtProfile.cpp](../src/art/ArtProfile.cpp), [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp).
- **User-facing functionality:** Five-tab M24 workspace, deterministic enhancement, palettes, material candidates and contextual grading.
- **Verification:** ART, GPU, RETAIL (see evidence register).
- **Known limits:** RGBA8/atlas and explicit semantics/budgets; no authentic missing-detail or physical material recovery, LUTs, compressed source decoding or geometry displacement.
- **Priority / proposed milestone:** P2 / 25-29 regression gate.
- **Recommendation:** Keep non-destructive processing, provenance and review requirements.

### AUDIO02 — Native selective audio suppression

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/application/ConsoleAudio.cpp](../src/application/ConsoleAudio.cpp), [src/audio/AudioRemaster.cpp](../src/audio/AudioRemaster.cpp), [include/ModernRetro3dRenderer/Audio.hpp](../include/ModernRetro3dRenderer/Audio.hpp).
- **User-facing functionality:** Original/full/overlay routing and capability errors exist; controlled separated application buses can be mixed.
- **Verification:** AUDIO, M21 (see evidence register).
- **Known limits:** Current native paths publish mixed PCM. No verified native selective music/SFX separation; application-bus tests do not prove native suppression.
- **Priority / proposed milestone:** P2 / 26 capability audit; otherwise explicitly defer.
- **Recommendation:** Keep native selective suppression unavailable until existing public interfaces supply verified separation; no hardware/audio-timing repair.

## Packages, installation and conflicts


### PACK01 — Portable bounded profile packages

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/profiles/ProfileExchangeMain.cpp](../src/profiles/ProfileExchangeMain.cpp), [include/ModernRetro3dRenderer/ProfileExchange.hpp](../include/ModernRetro3dRenderer/ProfileExchange.hpp).
- **User-facing functionality:** F9 community export/import and CLI produce a validated isolated profile root with rights declarations.
- **Verification:** WB (see evidence register).
- **Known limits:** One game/system/visual, <=128 files, <=4 MiB per file and <=16 MiB container/decoded total. Permitted assets: JSON/RGBA/glTF/GLB/BIN; PNG/audio/movie payloads excluded.
- **Priority / proposed milestone:** P1 / 25.
- **Recommendation:** Retain safe existing interchange while defining a separate complete-project package contract.

### PACK02 — Complete remaster package creation

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/art/ProfileExport.cpp](../src/art/ProfileExport.cpp), [src/cinematic/CinematicProfile.cpp](../src/cinematic/CinematicProfile.cpp), [src/audio/AudioProfile.cpp](../src/audio/AudioProfile.cpp).
- **User-facing functionality:** Visual-profile snapshots and some material derivatives can be packaged.
- **Verification:** WB, ART (see evidence register).
- **Known limits:** No unified closure across audio, cinematic, environment and all visual variants; path categories exclude their profile roots and media formats.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Design one project/package manifest with complete dependency/rights closure, exact content/core identity and explicit optional modules.

### PACK03 — Installed pack lifecycle

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/profiles/ProfileRuntime.cpp](../src/profiles/ProfileRuntime.cpp).
- **User-facing functionality:** Isolated import and explicit root/profile activation exist as separate tools; no installed-pack manager.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No installed-pack catalog, enable/disable, upgrade, uninstall, ownership accounting or transaction rollback. Import rejects an existing destination.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Add reviewable install/upgrade/uninstall transactions without overwriting source assets or private saves.

### PACK04 — Cross-pack conflicts and load order

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/profiles/ProfileRuntime.cpp](../src/profiles/ProfileRuntime.cpp).
- **User-facing functionality:** No user-facing multi-pack conflict resolver was found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Rejecting duplicate paths/existing roots is not conflict inspection, load-order selection or reversible override management.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Report competing assets/rules and explicit precedence before activation; retain reversible prior installations.

### PACK05 — Within-profile rule conflicts and precedence

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfileTemplates.cpp](../src/profiles/ProfileTemplates.cpp), [src/profiles/ProfileWorkbench.cpp](../src/profiles/ProfileWorkbench.cpp), [src/art/ArtDirection.cpp](../src/art/ArtDirection.cpp).
- **User-facing functionality:** Diagnose competing template targets/context rules and apply deterministic reviewed overrides.
- **Verification:** WB, ART (see evidence register).
- **Known limits:** Single profile/context mechanisms; they do not compose independently installed packs.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Use these conflict diagnostics as inputs to the future pack manager.

### PACK06 — Asset attribution, rights and private/public boundaries

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/art/Batch.cpp](../src/art/Batch.cpp), [tools/release_package.py](../tools/release_package.py).
- **User-facing functionality:** Record source/author/license/history; reject portable exports without adequate declarations; keep private snapshots separate.
- **Verification:** WB, ART, PACKAGE (see evidence register).
- **Known limits:** Declarations are not automated rights adjudication; content hashes do not prove permission.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Preserve explicit rights gates and no automatic commercial-content publication.

## Project safety and history


### PROJ01 — Manual drafts, wizard progress and reconstruction projects

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/profiles/ProfileWizard.cpp](../src/profiles/ProfileWizard.cpp), [src/reconstruction/ReconstructionProject.cpp](../src/reconstruction/ReconstructionProject.cpp), [src/application/GameAnalysisUi.cpp](../src/application/GameAnalysisUi.cpp).
- **User-facing functionality:** Save/resume a bound wizard, decoder draft, review/rule project or separate style/profile copies.
- **Verification:** WB, REC, ANALYSIS (see evidence register).
- **Known limits:** Separate documents/stores; reconstruction project contains library/signatures/review/rules, not the live graphics history or all audio/movie/environment workspace state.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Define an explicit unified project manifest while preserving these formats.

### PROJ02 — Unified remaster project document

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [include/ModernRetro3dRenderer/ReconstructionProject.hpp](../include/ModernRetro3dRenderer/ReconstructionProject.hpp), [include/ModernRetro3dRenderer/ProfileExchange.hpp](../include/ModernRetro3dRenderer/ProfileExchange.hpp).
- **User-facing functionality:** No complete project-level save/open contract across workspaces.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No single dirty-state/dependency/selection/version model for all remaster components.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Create a project document and consistent Save/Open/Save As ownership rules.

### PROJ03 — F9 manual-checkpoint undo/redo

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/application/GameAnalysisUi.cpp](../src/application/GameAnalysisUi.cpp), [src/application/GameAnalysisUi.hpp](../src/application/GameAnalysisUi.hpp).
- **User-facing functionality:** Checkpoint draft / Undo / Redo / Revert to saved draft manipulate decoder-program snapshots.
- **Verification:** SOURCE, M17 (see evidence register).
- **Known limits:** Checkpoint history is in memory and capped at 16; assets and other editors are separate. Rendered buttons and broad workflow evidence do not establish exhaustive edit coverage.
- **Priority / proposed milestone:** P1 / 25.
- **Recommendation:** Specify supported commands and verify undo/redo for actual edits, including invalid operations and session changes.

### PROJ04 — Project-wide undo/redo

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/GameAnalysisUi.hpp](../src/application/GameAnalysisUi.hpp), [src/application/ProfileUi.cpp](../src/application/ProfileUi.cpp), [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp).
- **User-facing functionality:** No shared undo/redo spanning profile assets, materials, camera, UI, audio, cinema and environment edits.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** One-step style revert, review-ledger restoration and immutable revisions are different mechanisms.
- **Priority / proposed milestone:** P1 / 25.
- **Recommendation:** Add shared reversible authoring commands with scoped history; do not treat emulator state history as editor undo.

### PROJ05 — Project autosave

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/GameAnalysisUi.cpp](../src/application/GameAnalysisUi.cpp), [src/application/ReconstructionWorkspace.cpp](../src/application/ReconstructionWorkspace.cpp), [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp).
- **User-facing functionality:** Explicit manual saves exist; no periodic/dirty-based project autosave found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Save-RAM checkpoints and emulator-state history do not autosave unsaved authoring changes.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Autosave private project revisions with bounded retention and clear saved/unsaved status.

### PROJ06 — Authoring crash recovery

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/analysis/AnalysisStorage.cpp](../src/analysis/AnalysisStorage.cpp), [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp).
- **User-facing functionality:** Atomic document writes and saved revisions offer manual recovery of previously saved data.
- **Verification:** SOURCE, WB (see evidence register).
- **Known limits:** No recovery journal/startup recovery chooser or verified kill-during-edit recovery for unsaved project changes.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Recover last valid private project/autosave after abrupt termination; preserve damaged and prior evidence.

### PROJ07 — Immutable revisions and stale-editor conflicts

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/application/GameAnalysisUi.cpp](../src/application/GameAnalysisUi.cpp).
- **User-facing functionality:** Save immutable snapshots, compare JSON-path changes, reject stale heads and restore as a new revision/check-out.
- **Verification:** WB (see evidence register).
- **Known limits:** Explicit operations and isolated roots, not live collaborative merge or global automatic undo.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Keep exact-head conflict checks and append-only recovery semantics.

### PROJ08 — Confined atomic single-document publication

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/analysis/AnalysisStorage.cpp](../src/analysis/AnalysisStorage.cpp), [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/emulation/StateFiles.cpp](../src/emulation/StateFiles.cpp).
- **User-facing functionality:** Protected atomic JSON/data publication and no-replace staged roots retain prior valid artifacts on handled failures.
- **Verification:** WB, ANALYSIS, STATE, PACKAGE (see evidence register).
- **Known limits:** Qualifies named operations; does not make arbitrary multi-file workspace edits crash-atomic.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Reuse tested primitives for project autosave/pack transactions.

### PROJ09 — Crash-atomic multi-file authoring publication

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/analysis/ProfileAuthoring.cpp](../src/analysis/ProfileAuthoring.cpp), [src/analysis/AnalysisStorage.cpp](../src/analysis/AnalysisStorage.cpp), [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp).
- **User-facing functionality:** Some staged roots/revisions publish atomically; legacy two-file game/visual exports roll back handled exceptions.
- **Verification:** ANALYSIS, WB, M11 (see evidence register).
- **Known limits:** Exception rollback is not crash-atomic multi-file publication, and neither is a complete project recovery journal.
- **Priority / proposed milestone:** P0 / 25.
- **Recommendation:** Use versioned project/root transactions and test termination during publication without deleting previous work.

## Offline capture and inspection


### CAP01 — Live immutable graphics history and inspectors

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/application/ReconstructionWorkspace.cpp](../src/application/ReconstructionWorkspace.cpp), [include/ModernRetro3dRenderer/Graphics3D.hpp](../include/ModernRetro3dRenderer/Graphics3D.hpp).
- **User-facing functionality:** F10 source/geometry/texture/camera inspection over copied bounded observations.
- **Verification:** REC, GPU (see evidence register).
- **Known limits:** Volatile history defaults to eight observations / 32 MiB accounted payload; not a durable standalone scene archive.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Retain immutable capture semantics when adding durable offline artifacts.

### CAP02 — Observation recording import/export

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/analysis/AnalysisStorage.cpp](../src/analysis/AnalysisStorage.cpp), [include/ModernRetro3dRenderer/AnalysisStorage.hpp](../include/ModernRetro3dRenderer/AnalysisStorage.hpp), [src/application/GameAnalysisUi.cpp](../src/application/GameAnalysisUi.cpp).
- **User-facing functionality:** Save/load inputs, context, digests, selected observations and explicitly opted-in RAM bytes.
- **Verification:** ANALYSIS (see evidence register).
- **Known limits:** Metadata/digests default; no complete mesh/texture/material/native audio frame closure. Replay needs a matching native session.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Document recording versus scene capture clearly; keep raw RAM opt-in and private.

### CAP03 — Self-contained offline scene capture

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [include/ModernRetro3dRenderer/ReconstructionProject.hpp](../include/ModernRetro3dRenderer/ReconstructionProject.hpp), [include/ModernRetro3dRenderer/AnalysisStorage.hpp](../include/ModernRetro3dRenderer/AnalysisStorage.hpp), [src/application/ReconstructionWorkspace.cpp](../src/application/ReconstructionWorkspace.cpp).
- **User-facing functionality:** No durable complete scene packet that can restore presentation independently of a running game.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Project/observation files omit necessary live scene geometry/textures/clocks/context; screenshots are insufficient.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Capture immutable presentation inputs/resources with explicit privacy/content rules; never serialize or fabricate emulator hardware state.

### CAP04 — Standalone offline scene inspector

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/Main.cpp](../src/application/Main.cpp), [src/application/ReconstructionWorkspace.cpp](../src/application/ReconstructionWorkspace.cpp).
- **User-facing functionality:** Existing inspectors consume bound live/captured-session data; no standalone full-scene open workflow.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Loading project metadata or parsing a recording is not offline camera/material inspection of a complete captured scene.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Open captured presentation without ROM/BIOS/native execution; verify owned fixtures round trip.

### CAP05 — Qualified cold-load observation replay

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/analysis/AnalysisStorage.cpp](../src/analysis/AnalysisStorage.cpp), [src/compatibility/Runner.cpp](../src/compatibility/Runner.cpp).
- **User-facing functionality:** Replay supported exact-identity, cold-load-anchored scenarios and report earliest comparable divergence.
- **Verification:** ANALYSIS, COMP, M11 (see evidence register).
- **Known limits:** Qualified original NES/other named scenarios only; same buttons or RAM equality alone does not prove determinism.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Retain strict content/backend/anchor checks and unavailable comparison reporting.

### CAP06 — Arbitrary running-session replay

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/analysis/AnalysisStorage.cpp](../src/analysis/AnalysisStorage.cpp), [docs/ReplayAndDeterminism.md](../docs/ReplayAndDeterminism.md).
- **User-facing functionality:** Archival observations and scoped replay are available.
- **Verification:** ANALYSIS, STATES (see evidence register).
- **Known limits:** Arbitrary unanchored sessions, hidden state equivalence and N64/retail PS1 restored continuation are unqualified.
- **Priority / proposed milestone:** P2 / 27.
- **Recommendation:** Use presentation captures for visual comparisons; do not bypass production native-state gates.

## Asset inventory and coverage


### INV01 — Replacement asset registry and searchable metadata

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/reconstruction/AssetMatching.cpp](../src/reconstruction/AssetMatching.cpp), [src/profiles/ProfileManager.cpp](../src/profiles/ProfileManager.cpp), [include/ModernRetro3dRenderer/Profiles.hpp](../include/ModernRetro3dRenderer/Profiles.hpp).
- **User-facing functionality:** Browse registered assets/metadata, inspect classifications and choose ranked alternatives.
- **Verification:** REC, WB (see evidence register).
- **Known limits:** Registered replacement assets only; not a complete inventory of every asset a game may ever use.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Retain one registry and preserve provenance/unknown categories.

### INV02 — Profile inventory and evidence-aware mode readiness

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfileWorkbench.cpp](../src/profiles/ProfileWorkbench.cpp), [src/application/CompatibilityWorkspace.cpp](../src/application/CompatibilityWorkspace.cpp).
- **User-facing functionality:** F11 readiness and CLI inventory identify required/missing mappings and configured versus verified support.
- **Verification:** WB, M17 (see evidence register).
- **Known limits:** Catalog records/configurations are not unique playable titles or whole-game coverage; imported quality claims remain external.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Extend without converting file existence or successful boot into remaster readiness.

### INV03 — Whole-project remaster coverage tracking

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [include/ModernRetro3dRenderer/ProfileExchange.hpp](../include/ModernRetro3dRenderer/ProfileExchange.hpp), [src/profiles/ProfileWorkbench.cpp](../src/profiles/ProfileWorkbench.cpp), [src/application/CompatibilityWorkspace.cpp](../src/application/CompatibilityWorkspace.cpp).
- **User-facing functionality:** Some mode, scene/scenario, missing-asset and mapped-source metadata is recorded.
- **Verification:** WB, RETAIL (see evidence register).
- **Known limits:** No unified per-scene/object/texture/audio/movie coverage ledger with explicit denominator and review history.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Track observed, authored, replaced, missing and verified coverage with an explicit reviewed denominator.

### INV04 — Per-source replacement decisions and unknown safety

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfilePresentation.cpp](../src/profiles/ProfilePresentation.cpp), [src/application/ReconstructionWorkspace.cpp](../src/application/ReconstructionWorkspace.cpp).
- **User-facing functionality:** Inspect selecting rule, asset and retain/replace/hide/fallback reason for source objects.
- **Verification:** REC, GPU (see evidence register).
- **Known limits:** Decision inspection is not independent native identity verification; ambiguous/zero IDs retain source.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Preserve non-destructive suppression rules and exact source identity scope.

## Original and remastered comparisons


### CMP01 — Original, replacement and split display

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp).
- **User-facing functionality:** Switch native/replacement views and show the established split mode at the current observation.
- **Verification:** GPU, RETAIL (see evidence register).
- **Known limits:** Live comparison depends on available mapped presentation; missing mappings show Original, not a successful remaster.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Keep same-source-frame/camera qualifications visible.

### CMP02 — Texture before/after/split/difference inspection

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp), [src/art/Texture.cpp](../src/art/Texture.cpp).
- **User-facing functionality:** Actual uploaded original/enhanced/map/difference previews with zoom and reversible processing.
- **Verification:** ART, GPU (see evidence register).
- **Known limits:** Texture comparison is not whole-scene artistic quality or gameplay correctness.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Retain exact dimensions, alpha and source immutability.

### CMP03 — Controlled rendered regression comparisons

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/compatibility/Metrics.cpp](../src/compatibility/Metrics.cpp), [src/application/CompatibilityWorkspace.cpp](../src/application/CompatibilityWorkspace.cpp), [src/application/ArtGpuAcceptance.cpp](../src/application/ArtGpuAcceptance.cpp).
- **User-facing functionality:** Record/check controlled image/object/camera metrics, frozen GPU differences and baseline/candidate reports.
- **Verification:** COMP, GPU, RETAIL (see evidence register).
- **Known limits:** Requires independent references/qualified observations; unsupported deterministic intervals stay unavailable.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Reuse these metrics for a reproducible offline comparison workspace.

### CMP04 — Unified whole-scene comparison workflow

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/application/CompatibilityWorkspace.cpp](../src/application/CompatibilityWorkspace.cpp), [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp).
- **User-facing functionality:** Several separate views/diagnostics compare specific outputs.
- **Verification:** SOURCE, GPU (see evidence register).
- **Known limits:** No single captured-scene A/B/split/difference/history tool covering all materials/UI/audio/movie/environment contexts.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Unify comparisons on immutable presentation captures without native state loading.

## Controllers and input


### INPUT01 — Runtime keyboard/button remapping

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [src/application/ArenaInput.cpp](../src/application/ArenaInput.cpp).
- **User-facing functionality:** Console binding panel edits digital keys/gamepad buttons, restores defaults and suppresses gameplay during capture.
- **Verification:** GPU, M6 (see evidence register).
- **Known limits:** Console mappings are session-local; arena controls and analog triggers/axes use separate fixed paths.
- **Priority / proposed milestone:** P1 / 26.
- **Recommendation:** Retain verified virtual-pad/input handling while unifying configuration.

### INPUT02 — Persistent per-device/controller bindings

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [src/application/ArenaInput.hpp](../src/application/ArenaInput.hpp).
- **User-facing functionality:** No durable bindings file or per-device profile save/load workflow found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Graphics/profile saves do not serialize ConsolePad binding arrays.
- **Priority / proposed milestone:** P1 / 26.
- **Recommendation:** Persist validated per-device/per-system mappings with defaults and recovery.

### INPUT03 — Analog/dead-zone/trigger customization

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [include/ModernRetro3dRenderer/Emulator.hpp](../include/ModernRetro3dRenderer/Emulator.hpp).
- **User-facing functionality:** N64 analog and configured digital buttons work; PS1 left stick resolves to digital D-pad.
- **Verification:** GPU, NATIVE (see evidence register).
- **Known limits:** Fixed axis/trigger thresholds and paths; no comprehensive user axis inversion/dead-zone calibration or DualShock analog integration.
- **Priority / proposed milestone:** P1 / 26.
- **Recommendation:** Expose tested input settings using normal upstream peripheral interfaces only.

### INPUT04 — Multiple host controllers and native ports

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [include/ModernRetro3dRenderer/Emulator.hpp](../include/ModernRetro3dRenderer/Emulator.hpp), [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [adapters/ares/NativeN64.cpp](../adapters/ares/NativeN64.cpp), [adapters/ares/NativePs1.cpp](../adapters/ares/NativePs1.cpp).
- **User-facing functionality:** One InputState and one ConsolePad feed the selected first native controller.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No per-player input collection/port routing UI; upstream port capability is not integrated support.
- **Priority / proposed milestone:** P1 / 26.
- **Recommendation:** Add explicit per-port routing and owned multiplayer fixtures without hardware-emulation changes.

### INPUT05 — Physical controller/hot-plug qualification

- **Status:** `IMPLEMENTED_UNVERIFIED`.
- **Existing files (implementation):** [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [src/application/ArenaInput.cpp](../src/application/ArenaInput.cpp), [src/application/ArenaInputTest.cpp](../src/application/ArenaInputTest.cpp).
- **User-facing functionality:** Device add/remove and SDL mappings exist; virtual-controller tests exercise movement/actions.
- **Verification:** GPU, SOURCE (see evidence register).
- **Known limits:** No retained manual physical-device matrix proving hot-plug, reconnect and varied devices in this audit.
- **Priority / proposed milestone:** P2 / 26.
- **Recommendation:** Qualify actual available devices and distinguish physical from virtual testing.

### INPUT06 — Full authoring UI gamepad navigation

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp), [src/application/Main.cpp](../src/application/Main.cpp), [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp).
- **User-facing functionality:** Gameplay pads work; mouse/keyboard operate authoring controls.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No configured ImGui gamepad navigation or end-to-end focus/navigation workflow found.
- **Priority / proposed milestone:** P2 / 29.
- **Recommendation:** Provide accessible UI focus/navigation separately from native gameplay input.

## Persistent progress and native states


### SAVE01 — SNES/N64 cartridge save-file loading and persistence

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp), [adapters/ares/N64Media.cpp](../adapters/ares/N64Media.cpp), [adapters/ares/SnesMedia.cpp](../adapters/ares/SnesMedia.cpp), [adapters/ares/PrivateSaveStore.cpp](../adapters/ares/PrivateSaveStore.cpp).
- **User-facing functionality:** Per-ROM private EEPROM/SRAM/Flash files, pre-power loading, Save progress now and bounded checkpoints.
- **Verification:** SAVE, SAVE_RETAIL (see evidence register).
- **Known limits:** Retail evidence is Super Metroid SRAM, Mario EEPROM and Ocarina SRAM at the recorded SDK; retail Flash/RTC/accessories not qualified. The historical campaign is not rerun here.
- **Priority / proposed milestone:** P0 / 26.
- **Recommendation:** Retain private saves and requalify selected progress flows on the exact shipping SDK.

### SAVE02 — Desktop battery files for the other cartridge backends

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [adapters/sameboy/SameBoyAdapter.cpp](../adapters/sameboy/SameBoyAdapter.cpp), [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp), [docs/EmulatorIntegrationLimitations.md](../docs/EmulatorIntegrationLimitations.md).
- **User-facing functionality:** SameBoy battery-buffer APIs exist; some ares devices are provisioned as volatile storage.
- **Verification:** SOURCE, SAVE (see evidence register).
- **Known limits:** Desktop file management is not wired for SameBoy, NES, SMS, Genesis or GBA; Genesis SRAM retail is explicitly rejected. Native save states are not a substitute.
- **Priority / proposed milestone:** P0 / 26.
- **Recommendation:** Integrate existing normal persistent-media APIs per system with private storage tests; no emulation fixes.

### SAVE03 — PlayStation memory cards

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [adapters/ares/NativePs1.cpp](../adapters/ares/NativePs1.cpp), [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp), [include/ModernRetro3dRenderer/Emulator.hpp](../include/ModernRetro3dRenderer/Emulator.hpp).
- **User-facing functionality:** No connected/managed memory-card file workflow in the project adapter.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Digital controller/disc connection does not connect a card; this is an integration gap, not evidence upstream lacks cards.
- **Priority / proposed milestone:** P0 / 26.
- **Recommendation:** Use pinned upstream card/peripheral interfaces and private card-file management; preserve native state gates.

### SAVE04 — Disc changing and multi-disc execution

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [adapters/ares/NativePs1.cpp](../adapters/ares/NativePs1.cpp), [include/ModernRetro3dRenderer/Emulator.hpp](../include/ModernRetro3dRenderer/Emulator.hpp), [src/compatibility/Library.cpp](../src/compatibility/Library.cpp).
- **User-facing functionality:** A supported single CUE can load; library code can inspect descriptors and members.
- **Verification:** LIB, SOURCE (see evidence register).
- **Known limits:** DiscSet denotes CUE tracks/members. No live eject/insert/swap API, ordered multi-disc execution or M3U playback; full reload resets the game.
- **Priority / proposed milestone:** P1 / 26.
- **Recommendation:** Add normal disc-tray integration and identity checks without CD-ROM emulation changes.

### SAVE05 — RTC, controller pak and accessory save coverage

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [docs/EmulatorIntegrationLimitations.md](../docs/EmulatorIntegrationLimitations.md), [adapters/ares/NativeN64.cpp](../adapters/ares/NativeN64.cpp), [include/ModernRetro3dRenderer/Emulator.hpp](../include/ModernRetro3dRenderer/Emulator.hpp).
- **User-facing functionality:** No integrated general accessory-save workflow.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** SNES/N64 cartridge files do not provide RTC, N64 pak/64DD or arbitrary peripheral persistence.
- **Priority / proposed milestone:** P2 / 26.
- **Recommendation:** Inventory existing upstream interfaces first and explicitly report unavailable integrations.

### SAVE06 — Qualified native state slots and recovery

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/application/ConsoleStates.cpp](../src/application/ConsoleStates.cpp), [src/emulation/SaveStates.cpp](../src/emulation/SaveStates.cpp), [src/emulation/StateFiles.cpp](../src/emulation/StateFiles.cpp).
- **User-facing functionality:** Quick/numbered slots, compatibility checks, private backups/quarantine and timeline invalidation on supported native configurations.
- **Verification:** STATE, STATES, GPU (see evidence register).
- **Known limits:** Specific qualified systems/configurations only; existing limited owned PS1 executables differ from retail discs. Not editor undo or cartridge files.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Keep strict identities, rejection and failed-load recovery behavior.

### SAVE07 — N64 and retail PS1 production save/load

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp), [docs/Milestone23-7RootCauseAnalysis.md](../docs/Milestone23-7RootCauseAnalysis.md), [docs/SaveStateCapabilityMatrix.md](../docs/SaveStateCapabilityMatrix.md).
- **User-facing functionality:** Requests return explicit unavailable capability errors; Original emulation remains available.
- **Verification:** STATES, SCOPE (see evidence register).
- **Known limits:** Pinned continuation/presentation qualification fails. M23.7 distinguishes confirmed timing/graphics limits and unconfirmed causes; this status does not declare every difference a gameplay defect.
- **Priority / proposed milestone:** P0 / External dependency/qualification track; preserve through 25-29.
- **Recommendation:** Do not enable, bypass, patch serialization or promise an emulator repair.

### SAVE08 — N64/retail PS1 state capability gate enforcement

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp), [src/application/ConsoleStates.cpp](../src/application/ConsoleStates.cpp).
- **User-facing functionality:** UI and native boundary preserve disabled production operations.
- **Verification:** STATES, SCOPE, RETAIL (see evidence register).
- **Known limits:** Limited owned PS1 executable support is preserved and must not be relabeled retail support.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Retain the M23.7 restrictions in every planned milestone.

### SAVE09 — Continuous rewind

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/application/ConsoleStates.cpp](../src/application/ConsoleStates.cpp), [src/emulation/SaveStates.cpp](../src/emulation/SaveStates.cpp), [docs/SaveStates.md](../docs/SaveStates.md).
- **User-facing functionality:** Bounded checkpoint history can perform genuine backward loads on qualified systems.
- **Verification:** STATE, STATES (see evidence register).
- **Known limits:** Experimental history is not smooth continuous rewind; unavailable native states remain unavailable.
- **Priority / proposed milestone:** P2 / 26.
- **Recommendation:** Clarify capability/UI and retain bounded supported history; no new serializer or N64/retail PS1 bypass.

### SAVE10 — Confirmed pinned PS1 CPU resume-phase limitation

- **Status:** `UNSUPPORTED_UPSTREAM`.
- **Existing files (implementation):** [docs/Milestone23-7RootCauseAnalysis.md](../docs/Milestone23-7RootCauseAnalysis.md), [docs/Milestone23-7DiagnosticAudit.md](../docs/Milestone23-7DiagnosticAudit.md), [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp).
- **User-facing functionality:** No production workaround is offered; recorded pinned/native diagnostics explain the measured continuation restriction.
- **Verification:** STATES (see evidence register).
- **Known limits:** M23.7 confirms the traced PS1 CPU pending-cycle resume mismatch for named cases. Ridge trace interference and other causes remain qualified/unconfirmed; this is not a universal broken-game claim.
- **Priority / proposed milestone:** P0 / External upstream/qualification track; hold through 25-29.
- **Recommendation:** Document rather than repair the emulator. Preserve failed evidence and restrictions; no dependency upgrade is proposed by this audit.

### SAVE11 — Breadth of owned PS1 executable continuation qualification

- **Status:** `IMPLEMENTED_UNVERIFIED`.
- **Existing files (implementation):** [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp), [docs/Milestone23-7RootCauseAnalysis.md](../docs/Milestone23-7RootCauseAnalysis.md), [docs/SaveStateCapabilityMatrix.md](../docs/SaveStateCapabilityMatrix.md).
- **User-facing functionality:** An existing limited owned-executable state gate remains enabled; retail/disc PS1 remains disabled.
- **Verification:** STATES (see evidence register).
- **Known limits:** Owned telemetry/RAM/video matches do not resolve the M23.7 CPU resume-phase caveat or prove full hidden hardware continuation. Do not generalize this exception to production retail support.
- **Priority / proposed milestone:** P0 / 26 qualification review / external upstream track.
- **Recommendation:** Preserve current behavior during this audit; explicitly review the narrow exception and its evidence before any future gate change.

## Caching and performance


### CACHE01 — In-process Vulkan pipeline cache

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp), [src/rendering/VulkanPipeline.cpp](../src/rendering/VulkanPipeline.cpp).
- **User-facing functionality:** Create/share a VkPipelineCache during the renderer lifetime.
- **Verification:** GPU, SOURCE (see evidence register).
- **Known limits:** Created empty and destroyed on shutdown; no disk blob read/write or proven cold-start benefit.
- **Priority / proposed milestone:** P2 / 28.
- **Recommendation:** Retain existing reuse and distinguish it from persistence.

### CACHE02 — Persistent driver/device-keyed shader/pipeline cache

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp), [src/rendering/VulkanPipeline.cpp](../src/rendering/VulkanPipeline.cpp).
- **User-facing functionality:** No persistent cache file is read or written.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No vkGetPipelineCacheData path, startup seed, cache identity/invalidation or corrupt-cache recovery. SPIR-V build outputs are different.
- **Priority / proposed milestone:** P1 / 28.
- **Recommendation:** Add bounded optional project-renderer cache persistence and cold/warm measurements; do not modify native GPU execution.

### CACHE03 — Asset, geometry, glyph and derivative reuse

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/scene/GeometryPresentation.cpp](../src/scene/GeometryPresentation.cpp), [src/scene/Text.cpp](../src/scene/Text.cpp), [src/profiles/ProfileManager.cpp](../src/profiles/ProfileManager.cpp), [src/art/Batch.cpp](../src/art/Batch.cpp).
- **User-facing functionality:** Reuse immutable resources and verified derivative outputs; configuration/content changes invalidate caches.
- **Verification:** PERF, ART, REC (see evidence register).
- **Known limits:** Some caches are in-process; offline derivatives persist separately. Bounded payload statistics are not whole-driver leak proof.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Keep content-qualified reuse and safe eviction.

### CACHE04 — Startup latency and large-catalog responsiveness

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp), [src/application/CompatibilityWorkspace.cpp](../src/application/CompatibilityWorkspace.cpp), [src/profiles/ProfileManager.cpp](../src/profiles/ProfileManager.cpp), [src/application/PerformanceWorkspace.cpp](../src/application/PerformanceWorkspace.cpp).
- **User-facing functionality:** Runtime F12 stage metrics and asynchronous profile preparation exist.
- **Verification:** PERF, M19, M14 (see evidence register).
- **Known limits:** No dedicated cold/warm launch benchmark or complete startup pipeline budget; large checked catalogs have recorded parsing/reload latency. Native paraLLEl compile stalls are separate from the project renderer cache.
- **Priority / proposed milestone:** P1 / 28.
- **Recommendation:** Measure startup stages and UI responsiveness before optimization, separating upstream and renderer costs.

### CACHE05 — Long-duration, low-end and multi-hardware qualification

- **Status:** `IMPLEMENTED_UNVERIFIED`.
- **Existing files (implementation):** [docs/Milestone19ImplementationReport.md](../docs/Milestone19ImplementationReport.md), [docs/Milestone24ImplementationReport.md](../docs/Milestone24ImplementationReport.md).
- **User-facing functionality:** Bounded owned benchmarks, short native stability runs and resource counters exist.
- **Verification:** M19, GPU (see evidence register).
- **Known limits:** Predominantly one RTX 5080/Windows configuration and short sessions; no universal multi-hour leak/low-end/physical latency claim.
- **Priority / proposed milestone:** P2 / 29.
- **Recommendation:** Add an explicit hardware/session matrix and retain measured-versus-estimated distinctions.

## Compatibility preflight


### COMP01 — Library content and descriptor inspection

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/compatibility/Library.cpp](../src/compatibility/Library.cpp), [include/ModernRetro3dRenderer/GameLibrary.hpp](../include/ModernRetro3dRenderer/GameLibrary.hpp).
- **User-facing functionality:** F11 library scan identifies hashes, duplicates, formats, descriptors and discovery restrictions.
- **Verification:** LIB, M14 (see evidence register).
- **Known limits:** Discovery/descriptor membership is not boot, gameplay, multi-disc or remaster qualification.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Retain exact identities and clear non-executable formats.

### COMP02 — Unified play/remaster preflight

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/profiles/ProfileWorkbench.cpp](../src/profiles/ProfileWorkbench.cpp), [src/application/CompatibilityWorkspace.cpp](../src/application/CompatibilityWorkspace.cpp), [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp).
- **User-facing functionality:** Separate readiness, profile validation and loader checks expose some missing media/capabilities.
- **Verification:** WB, LIB, COMP (see evidence register).
- **Known limits:** No single pre-play/pre-install checklist combines firmware/core identity, board/media restrictions, persistent progress, ports, states and all remaster modules. Some failures surface only at load.
- **Priority / proposed milestone:** P0 / 25-26.
- **Recommendation:** Add one evidence-aware preflight; missing integration must not be labeled an upstream broken game.

### COMP03 — Exact-revision compatibility DB and regression runner

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/compatibility/Models.cpp](../src/compatibility/Models.cpp), [src/compatibility/Runner.cpp](../src/compatibility/Runner.cpp), [src/compatibility/Reports.cpp](../src/compatibility/Reports.cpp).
- **User-facing functionality:** Inspect independent stages and execute bounded manifests, comparisons, cancellation and private reports.
- **Verification:** COMP, LIB, RETAIL (see evidence register).
- **Known limits:** Named scenarios, not whole-game coverage. Missing observations and external quality remain unverified.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Preserve strict comparisons and distinguish boot/extraction/replacement/remaster stages.

### COMP04 — Retail loader, board and regional coverage

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [adapters/ares/N64Media.cpp](../adapters/ares/N64Media.cpp), [adapters/ares/SnesMedia.cpp](../adapters/ares/SnesMedia.cpp), [adapters/ares/AresAdapter.cpp](../adapters/ares/AresAdapter.cpp), [docs/EmulatorIntegrationLimitations.md](../docs/EmulatorIntegrationLimitations.md).
- **User-facing functionality:** Normal retail loading for bounded supported cartridges and PS1 CUE/BIOS.
- **Verification:** LIB, RETAIL, SAVE_RETAIL (see evidence register).
- **Known limits:** Unsupported boards/submappers/coprocessors/regions/CHD/accessories are integration restrictions or unqualified configurations; not hardware fixes.
- **Priority / proposed milestone:** P1 / 26.
- **Recommendation:** Publish current restrictions in preflight and qualify only existing permitted APIs/media.

## Assets and integrity


### INTEGRITY01 — Missing-asset/schema/reference validation

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfileManager.cpp](../src/profiles/ProfileManager.cpp), [src/profiles/ProfileRuntime.cpp](../src/profiles/ProfileRuntime.cpp), [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp).
- **User-facing functionality:** Validate profile references, dimensions/types/bounds, missing assets, staged imports and safe runtime fallback.
- **Verification:** FND, WB, ART (see evidence register).
- **Known limits:** Strict package validation and allowed runtime fallback differ. Detection does not search/download or repair absent assets.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Surface these diagnostics in complete-project preflight.

### INTEGRITY02 — End-to-end package/content integrity

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [src/art/Batch.cpp](../src/art/Batch.cpp), [tools/release_package.py](../tools/release_package.py).
- **User-facing functionality:** Release SHA-256 manifests, bounded parse/length checks, dependency identities and derivative output verification exist.
- **Verification:** PACKAGE, WB, ART (see evidence register).
- **Known limits:** No universal remaster-pack content manifest/signing/trust workflow; some caches use explicit noncryptographic FNV hashes. Integrity does not prove authenticity or rights.
- **Priority / proposed milestone:** P1 / 25.
- **Recommendation:** Use content digests and complete dependency manifests; keep optional authenticity separate.

### INTEGRITY03 — Non-destructive fallback and stale-resource protection

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfileRuntime.cpp](../src/profiles/ProfileRuntime.cpp), [src/profiles/ProfilePresentation.cpp](../src/profiles/ProfilePresentation.cpp), [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp).
- **User-facing functionality:** Invalid activation retains prior presentation; missing/ambiguous source mappings preserve Original.
- **Verification:** REC, FND, GPU (see evidence register).
- **Known limits:** Cannot establish correctness of a missing semantic mapping; safe fallback is not completed enhancement.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Retain transaction and original-output regressions.

### INTEGRITY04 — Orphaned/unreferenced asset lifecycle and safe cleanup

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/reconstruction/AssetMatching.cpp](../src/reconstruction/AssetMatching.cpp), [src/profiles/ProfileManager.cpp](../src/profiles/ProfileManager.cpp).
- **User-facing functionality:** Some package surplus payloads are rejected; there is no project-wide orphan manager.
- **Verification:** WB, SOURCE (see evidence register).
- **Known limits:** No usage graph, reviewed cleanup/quarantine or reference-counted cross-pack uninstall.
- **Priority / proposed milestone:** P2 / 27.
- **Recommendation:** Build usage inventory first; never delete original/private assets automatically.

## Screenshots, video and photo mode


### OUTPUT01 — GPU readback and diagnostic image exports

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/rendering/VulkanSprites.cpp](../src/rendering/VulkanSprites.cpp), [src/compatibility/Reports.cpp](../src/compatibility/Reports.cpp), [src/application/ArtGpuAcceptance.cpp](../src/application/ArtGpuAcceptance.cpp).
- **User-facing functionality:** Scenario/test tools save or compare rendered/native images; baker exports authorized sprites.
- **Verification:** GPU, COMP (see evidence register).
- **Known limits:** Renderer readback and diagnostic-only image writers do not provide a general screenshot command. Private commercial export remains policy-controlled.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Reuse validated readback for an explicit user capture workflow.

### OUTPUT02 — User screenshot workflow

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/Main.cpp](../src/application/Main.cpp), [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp).
- **User-facing functionality:** No ordinary screenshot hotkey/button with output location and UI inclusion controls found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Test flags/capture pointers are not a normal player/creator screenshot feature.
- **Priority / proposed milestone:** P1 / 27.
- **Recommendation:** Add explicit private capture, preview/location and metadata choices without advancing native execution.

### OUTPUT03 — Runtime video recording/encoding

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/Main.cpp](../src/application/Main.cpp), [include/ModernRetro3dRenderer/Media.hpp](../include/ModernRetro3dRenderer/Media.hpp), [CMakeLists.txt](../CMakeLists.txt).
- **User-facing functionality:** Existing optional media layer decodes playback; no runtime movie recorder.
- **Verification:** SOURCE, CINE (see evidence register).
- **Known limits:** No encoder/muxer session, audio capture clock, pause/stop/file-finalization flow. Offline fixture-generation tools are not runtime capture.
- **Priority / proposed milestone:** P2 / 28.
- **Recommendation:** Plan bounded local recording separately; audit any optional encoding dependency/configuration before adding it.

### OUTPUT04 — Dedicated photo mode

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [src/scene/Camera.cpp](../src/scene/Camera.cpp).
- **User-facing functionality:** Pause, camera overrides/orbit and debug views supply some ingredients.
- **Verification:** GPU, SOURCE (see evidence register).
- **Known limits:** No dedicated private photo session/bookmarks/capture UI; alternative cameras require qualified geometry, not unseen retail worlds.
- **Priority / proposed milestone:** P2 / 28.
- **Recommendation:** Add presentation-only controls over captured/qualified scenes; never move the native player or fake hidden geometry.

## Display presentation


### DISPLAY01 — Display scaling, aspect and logical pixels

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/rendering/VulkanSwapchain.cpp](../src/rendering/VulkanSwapchain.cpp), [src/scene/SpritePresentation.cpp](../src/scene/SpritePresentation.cpp), [src/scene/UI.cpp](../src/scene/UI.cpp).
- **User-facing functionality:** Integer/low-resolution scaling, nearest/linear sampling, aspect/safe margins and separate HD UI composition.
- **Verification:** FND, UI, GPU (see evidence register).
- **Known limits:** Tested sizes/configurations; perspective texel density is not globally pixel-perfect at every distance.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Retain window/viewport and text readability regressions.

### DISPLAY02 — CRT shaders and display presets

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [shaders/post.frag](../shaders/post.frag), [include/ModernRetro3dRenderer/Graphics.hpp](../include/ModernRetro3dRenderer/Graphics.hpp).
- **User-facing functionality:** Retro palettes/pixel grids exist; no CRT signal/display simulation pipeline found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No scanline/phosphor-mask/curvature/CRT preset controls. Pixelation and tone mapping are not CRT shaders.
- **Priority / proposed milestone:** P2 / 28.
- **Recommendation:** Implement optional presentation-only CRT treatment with neutral bypass and UI policy, if authorized.

### DISPLAY03 — HDR intermediate and SDR tone mapping

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/rendering/VulkanAdvanced.cpp](../src/rendering/VulkanAdvanced.cpp), [shaders/post.frag](../shaders/post.frag), [docs/HDRAndPostProcessing.md](../docs/HDRAndPostProcessing.md).
- **User-facing functionality:** Linear RGBA16F scene targets, exposure, bloom and tone-mapped sRGB/UNORM display output.
- **Verification:** FND, GPU (see evidence register).
- **Known limits:** GraphicsCapabilities.hdr reports intermediate-target support, not a working HDR monitor path.
- **Priority / proposed milestone:** P1 / 25-29 regression gate.
- **Recommendation:** Keep HDR-intermediate terminology precise.

### DISPLAY04 — HDR10/scRGB monitor output

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp), [src/rendering/VulkanSwapchain.cpp](../src/rendering/VulkanSwapchain.cpp), [docs/HDRAndPostProcessing.md](../docs/HDRAndPostProcessing.md).
- **User-facing functionality:** Current swapchain selects SDR nonlinear color spaces.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No HDR output color-space selection, HDR metadata/display calibration or physical HDR acceptance.
- **Priority / proposed milestone:** P2 / 28.
- **Recommendation:** Require actual display capability and color/luminance validation; unavailable hardware stays unverified.

### DISPLAY05 — Ray-traced shadows/reflections and volumetric effects

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp), [include/ModernRetro3dRenderer/Graphics.hpp](../include/ModernRetro3dRenderer/Graphics.hpp), [docs/VulkanRayTracing.md](../docs/VulkanRayTracing.md).
- **User-facing functionality:** Hardware feature discovery and raster fallback exist.
- **Verification:** FND, GPU, SOURCE (see evidence register).
- **Known limits:** No BLAS/TLAS/ray visibility path; requestRayTracing is not a completed RT feature. Clouds/haze are analytic, not volumetric; GPU particles are not implemented.
- **Priority / proposed milestone:** P3 / 28 optional, otherwise defer beyond 29.
- **Recommendation:** Do not let optional effects displace project safety/playability; retain truthful capability reporting.

## Accessibility and localization


### ACCESS01 — Readable UI scale, contrast, bars and fonts

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/scene/UI.cpp](../src/scene/UI.cpp), [src/scene/Text.cpp](../src/scene/Text.cpp), [src/application/ProfileUi.cpp](../src/application/ProfileUi.cpp), [src/application/AuthoringUiScale.hpp](../src/application/AuthoringUiScale.hpp).
- **User-facing functionality:** Text/UI/display scaling, authored high contrast, color-vision-friendly bars, wrapping and fallback bitmap fonts.
- **Verification:** UI, FND, GPU (see evidence register).
- **Known limits:** Not a comprehensive accessibility certification; original-game pixels and inaccessible native menus may remain.
- **Priority / proposed milestone:** P1 / 29.
- **Recommendation:** Keep working controls and validate them with real accessibility workflows.

### ACCESS02 — Reduced renderer-owned flashing/bloom

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/profiles/ProfilePresentation.cpp](../src/profiles/ProfilePresentation.cpp), [src/application/ConsoleSession.cpp](../src/application/ConsoleSession.cpp), [src/environment/Environment.cpp](../src/environment/Environment.cpp), [src/application/ConsoleEnvironment.cpp](../src/application/ConsoleEnvironment.cpp).
- **User-facing functionality:** Suppress some renderer-owned particle/effect flashes, reduce bloom and reduce authored lightning intensity.
- **Verification:** UI, ENV, GPU (see evidence register).
- **Known limits:** Does not remove native console/video flashes or guarantee photosensitivity safety.
- **Priority / proposed milestone:** P1 / 29.
- **Recommendation:** Document control scope and test persistent global preferences without altering native gameplay.

### ACCESS03 — reducedShake as an active source-motion filter

- **Status:** `NOT_APPLICABLE`.
- **Existing files (inspected integration seams; no complete implementation):** [include/ModernRetro3dRenderer/UI.hpp](../include/ModernRetro3dRenderer/UI.hpp), [src/scene/UI.cpp](../src/scene/UI.cpp).
- **User-facing functionality:** Policy field records that the renderer does not add shake.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** No renderer shake producer/removal implementation; it does not suppress native camera motion. This field must not be advertised as a completed motion-reduction tool.
- **Priority / proposed milestone:** P2 / 29 requirements review.
- **Recommendation:** Keep it labeled as policy; add a real scoped control only if a presentation behavior needs it.

### ACCESS04 — Screen-reader/semantic focus accessibility

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/Main.cpp](../src/application/Main.cpp), [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp), [src/application/ProfileUi.cpp](../src/application/ProfileUi.cpp).
- **User-facing functionality:** No screen-reader/semantic accessibility bridge or comprehensive focus workflow found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Dear ImGui controls and keyboard gameplay do not establish screen-reader or accessible authoring support.
- **Priority / proposed milestone:** P1 / 29.
- **Recommendation:** Define navigation/focus/labels and validate with available assistive workflows.

### ACCESS05 — Localized product interface

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/Main.cpp](../src/application/Main.cpp), [src/application/ConsoleArt.cpp](../src/application/ConsoleArt.cpp), [src/application/CompatibilityWorkspace.cpp](../src/application/CompatibilityWorkspace.cpp).
- **User-facing functionality:** Application/editor strings are coded in English; no application language catalog/selector found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Per-cue cinematic locale metadata is not localization of the product UI or error messages.
- **Priority / proposed milestone:** P2 / 29.
- **Recommendation:** Introduce resource-backed UI strings and reviewed translations without touching game files.

### ACCESS06 — Subtitle language tags and localized authored content

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [include/ModernRetro3dRenderer/Cinematic.hpp](../include/ModernRetro3dRenderer/Cinematic.hpp), [src/cinematic/Cinematic.cpp](../src/cinematic/Cinematic.cpp), [src/cinematic/CinematicProfile.cpp](../src/cinematic/CinematicProfile.cpp).
- **User-facing functionality:** Authored UTF-8 cues and profile locale filtering; captions/portraits follow known source state.
- **Verification:** CINE, GPU (see evidence register).
- **Known limits:** No complete multilingual language-selection/fallback/product translation workflow or broad locale qualification.
- **Priority / proposed milestone:** P1 / 29.
- **Recommendation:** Add explicit user language/fallback selection and test multiple real supported fonts/locales.

### ACCESS07 — Complex-script and bidirectional text shaping

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/scene/Text.cpp](../src/scene/Text.cpp), [include/ModernRetro3dRenderer/Text.hpp](../include/ModernRetro3dRenderer/Text.hpp), [docs/Enhanced2DPresentation.md](../docs/Enhanced2DPresentation.md).
- **User-facing functionality:** UTF-8 validation and bounded bitmap glyph rendering exist.
- **Verification:** UI, SOURCE (see evidence register).
- **Known limits:** Complex shaping/bidi remain unsupported and fall back to native presentation; Latin/symbol fixtures do not prove global text support.
- **Priority / proposed milestone:** P2 / 29.
- **Recommendation:** Qualify declared scripts/font coverage; any new shaping dependency requires its own license review.

### ACCESS08 — Physical accessibility and localization acceptance

- **Status:** `IMPLEMENTED_UNVERIFIED`.
- **Existing files (implementation):** [docs/Enhanced2DPresentation.md](../docs/Enhanced2DPresentation.md), [docs/Milestone20ImplementationReport.md](../docs/Milestone20ImplementationReport.md), [tests/Enhanced2D.cpp](../tests/Enhanced2D.cpp).
- **User-facing functionality:** Several visual controls and synthetic/owned text tests exist.
- **Verification:** UI, GPU (see evidence register).
- **Known limits:** No retained broad assistive-user, multilingual, physical-display or controller-only accessibility qualification.
- **Priority / proposed milestone:** P1 / 29.
- **Recommendation:** Record actual manual acceptance and leave unavailable hardware/user cases unverified.

## Crash diagnostics and privacy


### DIAG01 — Local errors, validation and performance diagnostics

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [src/application/Main.cpp](../src/application/Main.cpp), [src/application/PerformanceWorkspace.cpp](../src/application/PerformanceWorkspace.cpp), [src/rendering/VulkanRenderer.cpp](../src/rendering/VulkanRenderer.cpp).
- **User-facing functionality:** Exceptions reach stderr, Vulkan diagnostics and F12 timings/counters/local performance exports.
- **Verification:** PERF, GPU (see evidence register).
- **Known limits:** No unified structured session log/recovery handoff. Raw local messages may contain paths or media details; they are not privacy-reviewed share bundles.
- **Priority / proposed milestone:** P1 / 25 foundation; 29 complete.
- **Recommendation:** Add structured local diagnostics and clear private/raw versus sanitized export boundaries.

### DIAG02 — Privacy-controlled compatibility reporting

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [src/compatibility/Reports.cpp](../src/compatibility/Reports.cpp), [include/ModernRetro3dRenderer/Compatibility.hpp](../include/ModernRetro3dRenderer/Compatibility.hpp).
- **User-facing functionality:** Explicit JSON/Markdown reports redact default commercial RAM/pixels/paths and preserve scoped identity/results.
- **Verification:** COMP, PACKAGE (see evidence register).
- **Known limits:** Limited to the compatibility/report export policy; metadata still reveals information, and arbitrary raw logs/dumps are not covered.
- **Priority / proposed milestone:** P0 / 25-29 regression gate.
- **Recommendation:** Retain opt-in data boundaries and preview redacted payloads before sharing.

### DIAG03 — Crash capture and shareable diagnostic bundles

- **Status:** `MISSING`.
- **Existing files (inspected integration seams; no complete implementation):** [src/application/Main.cpp](../src/application/Main.cpp), [src/compatibility/Reports.cpp](../src/compatibility/Reports.cpp), [src/application/PerformanceWorkspace.cpp](../src/application/PerformanceWorkspace.cpp).
- **User-facing functionality:** No integrated crash handler, minidump/symbolication bundle or privacy-safe crash-report wizard found.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Exception text is not a crash report. A future dump may include copyrighted/private process memory and must not be uploaded automatically.
- **Priority / proposed milestone:** P1 / 29.
- **Recommendation:** Build bounded opt-in local bundles, consent/preview/redaction and failure-injection tests; default exclude dumps/media/RAM/saves/paths.

## Release and qualification


### DIST01 — Clean application release archive and notices

- **Status:** `IMPLEMENTED_AND_VERIFIED`.
- **Existing files (implementation):** [tools/release_package.py](../tools/release_package.py), [cmake/ReleaseFiles.txt](../cmake/ReleaseFiles.txt), [docs/ReleasePackaging.md](../docs/ReleasePackaging.md).
- **User-facing functionality:** Explicit allowlist, notices/source gates, fresh staging and SHA-256 verified application ZIPs.
- **Verification:** PACKAGE, M17 (see evidence register).
- **Known limits:** Application distribution is distinct from per-game remaster packages; latest actual extracted-runtime evidence predates M24.
- **Priority / proposed milestone:** P1 / 25.
- **Recommendation:** Retain private-data exclusions; do not package or publish during this audit.

### DIST02 — M24 art CLI inclusion and current package qualification

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [tools/release_package.py](../tools/release_package.py), [CMakeLists.txt](../CMakeLists.txt), [cmake/ReleaseFiles.txt](../cmake/ReleaseFiles.txt).
- **User-facing functionality:** mrr_art_batch is built and tested locally; M24 owned data is in the runtime allowlist.
- **Verification:** ART, PACKAGE, SOURCE (see evidence register).
- **Known limits:** The TOOLS executable allowlist omits mrr_art_batch.exe. No fresh M24 extracted-package end-to-end qualification is recorded; M24 deliberately did not start beta packaging.
- **Priority / proposed milestone:** P1 / 25.
- **Recommendation:** Review the executable allowlist and later qualify a fresh private package with the actual art CLI; make no packaging edit now.

### DIST03 — Other operating systems and shipping hardware

- **Status:** `IMPLEMENTED_UNVERIFIED`.
- **Existing files (implementation):** [CMakeLists.txt](../CMakeLists.txt), [src/profiles/ProfileExchange.cpp](../src/profiles/ProfileExchange.cpp), [docs/Building.md](../docs/Building.md), [docs/ReleasePackaging.md](../docs/ReleasePackaging.md).
- **User-facing functionality:** Some portable code/platform branches exist.
- **Verification:** SOURCE, GPU (see evidence register).
- **Known limits:** Retained full-build/package/GPU evidence is Windows-specific; other platforms and physical hardware combinations are not certified.
- **Priority / proposed milestone:** P2 / 29.
- **Recommendation:** Define supported targets and run actual build/runtime/packaging checks before advertising them.

### DIST04 — Remote CI execution and platform acceptance

- **Status:** `IMPLEMENTED_UNVERIFIED`.
- **Existing files (implementation):** [.github/workflows/compatibility.yml](../.github/workflows/compatibility.yml), [docs/CIIntegration.md](../docs/CIIntegration.md).
- **User-facing functionality:** A public-fixture workflow and local CI commands are defined.
- **Verification:** SOURCE, M14 (see evidence register).
- **Known limits:** Local schema/tests and workflow existence do not prove that a remote job ran successfully. No cloud dispatch or new remote result is claimed in this audit.
- **Priority / proposed milestone:** P2 / 29.
- **Recommendation:** Qualify declared remote/platform jobs only when actually executed and authorized; retain redistributable fixtures.

### DOC01 — Current documentation consistency

- **Status:** `PARTIAL`.
- **Existing files (implementation):** [docs/DevelopmentRoadmap.md](../docs/DevelopmentRoadmap.md), [docs/EmulatorIntegrationLimitations.md](../docs/EmulatorIntegrationLimitations.md), [docs/ProfileWorkbench.md](../docs/ProfileWorkbench.md), [DEVELOPMENT_STATUS.md](../DEVELOPMENT_STATUS.md).
- **User-facing functionality:** Current status/report files expose many limits, but some older general guides lag newer work.
- **Verification:** SOURCE (see evidence register).
- **Known limits:** Roadmap still proposes initial ares evaluation; integration limits still say SameBoy state UI is not wired; package guide omits later GLB support. Historical audits must remain historical, while current entry points need clear precedence.
- **Priority / proposed milestone:** P1 / 25.
- **Recommendation:** Reconcile current guides against verified code/evidence in a documentation task; this audit changes only verified status findings and adds audit reports.
