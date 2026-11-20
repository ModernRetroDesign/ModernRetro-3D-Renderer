# F10 reconstruction workspace

Load a cartridge, open F10 and collect observations. Source Graphics shows native video, frame timeline, sprite/map/geometry/camera capability, retained bytes and configurable analysis counts. Analysis uses immutable snapshots with cancellation/progress; emulator and GPU stay on their owner thread.

The selected source frame shows complete, first-tile-only and address-only sprite descriptor counts, plus coverage for each primitive. Complete coverage means the qualified source indices and orientation are represented; it does not verify semantic identity or reconstructed world coordinates. First-tile-only descriptors are partial and address-only descriptors have no source pixels. Detected Objects names the analysis frame and worker duration separately from the selected source-history frame. F10 follows F11's bounded display scaling on larger render surfaces.

Recognition omits a primitive only when its complete source image proves it is fully transparent; the selected-frame counter reports these omissions. Raw hardware capture is retained. A partial empty first tile cannot establish that an unknown full sprite is empty, so it remains qualified rather than being discarded. [Native-video reference measurements](Milestone15SpriteReferenceVerification.md).

Detected Objects exposes groups, ambiguity, tracks and geometry classifications. Multiple checkboxes author a composition; groups can split or be rejected. Replacement Suggestions indexes validated assets, filters alternatives, explains missing capabilities and supports accept/reject/lock/restore. Bind graphics evidence to a decoded object before runtime export. Available clip, timing, direction and fallback controls never invent animations.

Scene Reconstruction edits category, tile IDs/layer, modules, depth, thickness, color, UVs, seed and evidence. Collision verification records an explicit reviewer assertion with a memory/contact reference. Packs save separately. Sprite Baker imports static meshes or declared mesh-pose JSON, previews directional atlases and exports RGBA/JSON/metadata/TGA.

Profile Export validates/stages accepted mappings and optionally activates them. Project import requires exact ROM/backend/revision/configuration before asset reads. History is limited to eight observations and 32 MiB of accounted storage; worker/result copies and bake buffers have separate bounds. GPU publication occurs between renders. Hidden inactive polling does not dirty paused scenes. [Examples](../examples/reconstruction/README.md).
