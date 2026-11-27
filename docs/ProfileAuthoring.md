# In-app profile authoring

Milestone 17 adds the resumable F9 wizard, protected Save As, evidence-aware F11 readiness, address-free templates, bounded draft analysis, private revisions and safe local community packages. See the [profile workbench guide](ProfileWorkbench.md) for commands and the [measured acceptance report](Milestone17ImplementationReport.md) for tested scope. The existing memory, camera, animation and replacement tools below remain the authoring foundation.

Load a supported cartridge and press F9. The workspace works without a compiled game decoder, retaining native video.

1. Capture labeled trials; refine/rank and inspect contradictions. Review candidates with concrete notes.
2. Copy a candidate into the mapping editor. Define player/enemy ID/class, x/y/z, count/stride, activity conditions and bounded pointers. Review fields and objects.
3. Author camera/animation mappings and inspect projection/anchor alignment against original graphics.
4. Select packaged robots, primitive mesh or per-instance custom assets. File paths use existing confined atlas JSON plus RGBA, mesh JSON or supported glTF inside the profile root.
5. Set ID/name/completeness and export. A private bounded staging copy passes existing schema and asset validation. Export/reload/activate evaluates current RAM and stages GPU resources before swapping decoder/profile, without stepping/resetting the cartridge.

Checkpoint/undo/redo, save-as ID, validated draft save/load and revert are available. Decoder checkpoints cover rules; visual edits also use the existing inspector/save-copy workflow. Failed export restores files; failed activation keeps the last valid scene. Two-file publication is exception-safe, not crash-atomic.

Authored 2D actors have native framebuffer comparison and a decoded presentation scene. Untouched tile layers of an unfamiliar game are not automatically reconstructed; use Original/Side by side. Existing native profiles retain richer tile/background extraction.

The primary proof is --analysis-smoke: blind NES X/Y, later alignment, enemy+graphics, real animation observations, asset assignment, JSON export/reload, Vulkan replacement and subsequent emulator-controlled movement.

Milestone 16 adds an optional **Prior memory observation (frames)** control to nonconstant mappings in F9. `frameDelay` defaults to 0 and is bounded to 8. This associates presentation with exact prior copied RAM; it never changes emulator timing. Missing history, skipped observations and reset produce waiting/native fallback. Constants cannot declare a nonzero age. Current display frame identity and actual memory-observation ages remain separate. An authored instance alias is reported as inferred, rather than promoted to observed game identity. The [experimental SMB reference](../examples/reconstruction/m16-smb-display/README.md) documents a bounded, independently checked use; its fields do not establish full-game semantics.


M16 also supports an optional strict `projectionModel` rule for a reviewed complete GTE-input grid and its model-frame camera. See the standalone Ridge pack and source-model results for fields, scope and measured references. A complete program may use this observed-graphics contract without a RAM mapping; its decoder region is only a descriptor. Model alias IDs remain inferred. F9 stages copied-history activation while the current profile continues, supports cancellation, and commits only after normal game frames provide history and the contract is rechecked. Failed activation preserves the current profile.

## Enhanced 2D and UI profiles

Milestone 20 adds version 2 visual/atlas sizing, oversized variable frames,
verified composite rules and a source-driven UI block. Version 1 examples above
remain supported. Open **Enhanced 2D / UI** beside the theme selector for source
inspection, sprite dimensions/pivots/clipping, group selection, HUD/text layout
and production-compiler previews. Save As validates the copy before activation.
See [the Enhanced 2D guide](Enhanced2DPresentation.md) for formats, original
demonstrations, explicit native fallback and text/save-state limits.

