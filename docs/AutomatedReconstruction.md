# Automated reconstruction architecture - Milestone 12

## Baseline audit

The existing v0.11.0 combined Debug and Release builds each passed 23/23 CTest entries before implementation. Logs: `out/m12-baseline-*-{build,tests}.log`. The shared workspace was already untracked; this milestone preserves it and introduces no new project or emulator backend.

`CartridgeSession` and `ConsoleSession` retain emulator ownership. Milestone 11 provides copied observations, bounded tracking and evidence, safe JSON storage, declarative decoder rules and staged profile export. Existing graphics extractors expose screen sprites/tiles and explicitly qualified N64/PS1 geometry; their provenance limitations remain in force. `GeometryPresentation`, `ProfileRuntime` and `ProfilePresentation` already manage GPU caches, assets, tile meshes and replacement rules. Reconstruction extends those boundaries rather than duplicating them inside Vulkan.

The glTF reader accepts a bounded static mesh subset and explicitly rejects skins/animations. Sprite baking must therefore distinguish static meshes and supplied mesh-pose sequences from unsupported skeletal animation. The existing atlas loader supports directional tracks, frame timing and raw RGBA assets, which the baker will target.

## Implementation boundaries

The reconstruction core consumes owned frame-associated observations. Recognition, signatures, matching, classification, procedural generation and baking are independently testable without Vulkan or emulator access. Suggestions retain scores, contradictions, source context and review state. Authored rules decide what can enter presentation. Gameplay and collision remain exclusively emulated.

The application owns worker cancellation, review UI, publication of accepted profiles and GPU resource changes between renders. Versioned local rule packs, signature records and asset metadata use bounded JSON and confined file references. Existing profiles remain valid when reconstruction fields are absent.

## Implemented pipeline

F10 captures owned observations, groups/tracks visual candidates, clusters qualified geometry, maintains signatures/assets and ranks explainable alternatives. Reviewed tile packs generate cached modules; authorized static/mesh-pose sources bake into directional native atlases. A persistent review ledger separates suggestions from accepted mappings. Export uses the existing staged profile/runtime pipeline.

No emulator backend, gameplay writes, required network service or ML runtime was added. Workers are cancelable/bounded, and GPU publication stays between renders. Existing F9 discovery and prior console modes remain available.

[Workspace](ReconstructionWorkspace.md) / [recognition](VisualObjectRecognition.md) / [assets](AssetRegistry.md) / [procedural generation](ProceduralSceneGeneration.md) / [baking](SpriteBaking.md) / [measured verification](Milestone12Verification.md).
