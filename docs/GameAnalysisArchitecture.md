# Game analysis architecture — Milestone 11

## Repository audit before implementation

The existing cartridge session owns SameBoy/ares and invokes them on one thread. `IEmulatorBackend` exposes borrowed, read-only frame snapshots through named `MemoryRegion` descriptors (base, size, bank size/selection, physical/CPU view and address namespace). Native decoders are compiled game-specific classes. N64 and PS1 have owned `Graphics3DFrame` observations with explicit coordinate/provenance/confidence; PS1 screen primitives do not establish world coordinates. Generic 2D extractors already expose pattern banks, layers, palettes and hardware sprites. ImGui already supplies memory watches, graphics inspectors, registry rule diagnostics and transactional visual save-copy editing.

`ProfileManager` validates embedded version-one schemas and confines assets to a profile root; `ProfileRuntime` stages GPU resources before committing activation. These are extension points, not systems to replace. Analysis must consume copied adapter snapshots and must not invoke emulator internals from workers. No emulator source change is needed for the subsystem.

The initial combined Debug and Release builds each passed 19/19 CTest entries. Baseline logs are `out/m11-baseline-*-{build,tests}.log`. All workspace files were already untracked; this work preserves the shared tree and creates no replacement project.

## External tool audit

`E:/Codex/ModernRetro-RAM-Discovery-Studio` exists locally. Its `docs/profile.schema.json`, `docs/profile-schema.md`, `docs/profile-authoring.md` and actual sample exports were inspected. It supports discovery schema 1.0/1.1/1.2, domain-qualified addresses, explicit byte order, typed/fixed-point fields, banks, structured arrays, reviewed evidence and source-session origins. Its existing renderer export targets compiled Signal Yard/Sky Dock bindings. Interchange must preserve those origins and must not silently equate MesenCE domains with renderer regions. An explicit, checked domain mapping is required.

No local ModernRetro-Profile-Studio project was found among `E:/Codex` projects. Its APIs or schemas are not assumed. Local proposed interchange and actual RAM Studio compatibility must be reported separately.

## Implementation boundaries

The reusable analysis layer belongs in the core library, independent of Vulkan. It separates immutable memory snapshots, incremental searches, labeled experiments and ranking, pointer/structure exploration, temporal associations, recording/replay and declarative interpretation. ImGui owns editable drafts and review actions; those decisions never become writes to emulated memory. Native decoders remain available.

Every address includes source identity, region, bank/mapping and offset. Observed, candidate, inferred, user-verified, automatically-validated, rejected and unsupported states are distinct. Scores are explainable heuristics, not calibrated probabilities. Recording and authoring use bounded, versioned local files and explicit export policy; ROMs, textures and audio are not automatically embedded. Final verified scope, tests and measurements will be recorded in `DEVELOPMENT_STATUS.md`.

## Implemented owner boundaries

MemoryDiscovery.cpp owns typed reads and incremental searches; AnalysisTracking.cpp owns experiments, ranking, pointers/structures, tracks, signatures and animation patterns. AnalysisStorage.cpp owns recordings/replay and bounded safe files. StudioInterchange.cpp independently implements the audited exchange format. DeclarativeProgram.cpp parses rules, DeclarativeDecoder.cpp evaluates fresh snapshots, and ProfileAuthoring.cpp stages normal profiles. None links SDL/Vulkan.

GameAnalysisUi owns copied observations and drafts. ConsoleSession supplies owner-thread input, snapshots and existing graphics extraction. Live activation evaluates current RAM, stages ProfileRuntime resources, then swaps decoder/match/state. Search advances, controlled trials and interactive replay are incremental/cancellable. Full-RAM work occurs on request, not every ordinary gameplay frame. Native compiled decoders remain available.

The original NES Vulkan acceptance uses the same search/author/export/activation APIs as the forms. Native tests cover all eight current families and retain explicit camera/world provenance. See the development status for measured results and limitations.
