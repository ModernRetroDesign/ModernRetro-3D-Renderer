# Tile classification and collision

Candidates use occurrence count, horizontal/vertical neighbors, layer and map position. Weak heuristics suggest ground, wall, platform or background; other cells stay unknown. The vocabulary also exposes ceiling, foreground, water, door, ladder, hazard, decoration and slope for reviewed rules.

Every candidate records layer/tile, reasons, score and the contradiction that appearance does not prove collision. F10 creates editable rules with tile IDs/layer, category, module, depth, thickness, material, UVs and evidence. Unknown/unaccepted cells are omitted and counted. Duplicate rule creation is prevented.

Slopes and collision-required rules require validated/verified status plus concrete memory/contact evidence and an authored rise. UI verification is an explicit reviewer assertion, not independent proof. Generated meshes never feed physics back to the emulator. The NES acceptance proposes ground/platform tiles before oracle checks, then verifies generated planes against native landing and scrolling. IDs remain fixture-specific. [Procedural generation](ProceduralSceneGeneration.md).
