# In-app profile authoring

Load a supported cartridge and press F9. The workspace works without a compiled game decoder, retaining native video.

1. Capture labeled trials; refine/rank and inspect contradictions. Review candidates with concrete notes.
2. Copy a candidate into the mapping editor. Define player/enemy ID/class, x/y/z, count/stride, activity conditions and bounded pointers. Review fields and objects.
3. Author camera/animation mappings and inspect projection/anchor alignment against original graphics.
4. Select packaged robots, primitive mesh or per-instance custom assets. File paths use existing confined atlas JSON plus RGBA, mesh JSON or supported glTF inside the profile root.
5. Set ID/name/completeness and export. A private bounded staging copy passes existing schema and asset validation. Export/reload/activate evaluates current RAM and stages GPU resources before swapping decoder/profile, without stepping/resetting the cartridge.

Checkpoint/undo/redo, save-as ID, validated draft save/load and revert are available. Decoder checkpoints cover rules; visual edits also use the existing inspector/save-copy workflow. Failed export restores files; failed activation keeps the last valid scene. Two-file publication is exception-safe, not crash-atomic.

Authored 2D actors have native framebuffer comparison and a decoded presentation scene. Untouched tile layers of an unfamiliar game are not automatically reconstructed; use Original/Side by side. Existing native profiles retain richer tile/background extraction.

The primary proof is --analysis-smoke: blind NES X/Y, later alignment, enemy+graphics, real animation observations, asset assignment, JSON export/reload, Vulkan replacement and subsequent emulator-controlled movement.

