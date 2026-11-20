# Original reconstruction examples

All content here is original project MIT material. The robot source and generated atlas retain author/license/source metadata; imported third-party assets would retain their own rights.

Open F10 in a running game. In Sprite Baker, load the absolute path to original-robot.model.json, select its declared idle/walk/attack mesh-pose clips and bake 4/8/16 directions. Inspect framing/pivot/palette, export into the active profile root and review a mapping to an existing decoded object. Save/export validates the actual runtime assets.

The checked generated-robot files demonstrate the native 48-pixel, 8-direction, 2-sample-per-clip output: atlas JSON, raw RGBA, transparent TGA and provenance metadata. They are usable assets, not a skeletal animation implementation. asset-library.json references this directory as its root. Advanced shader effects are outside the CPU source format.

original-stone.rules.json comes from the real NES acceptance: accepted ground tile 1 and platform tile 2, depth 2.5 and deck thickness 0.25. Import it separately for reuse, inspect target tile meanings and unknown cells, then explicitly review changes. These tile IDs are not portable semantic IDs.

sample.project.json demonstrates the exact composite-ROM context and includes the local library, empty review/signature stores and pack. It intentionally fails import for a different ROM/backend/revision/configuration. Pack/model import is independent of that project restriction. In normal use, capture evidence and save a project from your own session.

For complete reproducible workflows run the built application with --reconstruction-smoke 2d, reuse, n64 or ps1. The private validated profiles, assets, captures and result paths are printed beneath ignored out/m12-reconstruction-smoke. The ordinary catalog is preserved. See ../../docs/Milestone12Verification.md for measurements and limitations.
