# Portable environment rule packs

Version 1 mrr-environment-rules stores ID, author/license/source, tilemap capability, seed, camera requirement, alignment tolerance, native fallback and up to 128 rules. Rules include unique ID, category, up to 256 tile IDs, optional layer, module/edge/corner IDs, depth/Z/thickness/rise, material color, UV repeats, merge/collision requirements and evidence.

Bounded parsers reject unknown fields/versions, duplicates, invalid categories and nonfinite/out-of-range geometry. Accepted rules need author/notes. Sloped or collision-required output additionally checks validated/verified status and memory/contact references. Alignment tolerance is stored for review; actual application alignment still needs measurement.

Packs save/load independently of ROM-scoped projects. Import is explicit reuse, not proof that tile numbers mean the same thing in another game. Inspect matches and unknown cells before export. Content-addressed pack filenames preserve an active pack during failed export. Acceptance C reuses a reviewed pack across original NES and Master System layouts and exports the second scene independently. [Examples](../examples/reconstruction/README.md).
