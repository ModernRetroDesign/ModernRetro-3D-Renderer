# Object tracking

The tracker consumes owned observations in an explicit coordinate space, with optional reviewed ID, source, appearance/classification, position and activity. Unique verified IDs take priority. Otherwise matching uses proximity, appearance and a weak source-address preference. A sprite slot is not promoted to persistent identity.

Tracks preserve first/last frame, missed observations, removal, ambiguity and alternatives. Grace handles brief absence; reappearance after removal starts a new lifetime. Duplicate IDs and equidistant matches remain ambiguous. Tests cover slot changes, large motion under verified identity, disappearance/reappearance, ties and frame-order rejection. Bounds are 256 observations and 1,024 retained tracks.

Live preview evaluates reviewed mappings, updates tracking on later previews, and reports association error/ambiguity. Repeated preview of the same frame restarts that preview rather than counting duplicate evidence. Context/new-cartridge changes clear tracking.

NES acceptance tracks the enemy across 36 later frames and requires an unambiguous match with its OAM graphics. Its verified identity is supplied by a post-discovery original-homebrew oracle. Unfamiliar games need equivalent evidence; overlapping identical objects, pool reuse and off-screen objects remain difficult.

