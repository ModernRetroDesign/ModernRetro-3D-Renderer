# Compatibility test manifests

Version-1 examples are in compatibility/scenarios. Identity includes exact system/content hash/backend and optional version, commit, DLL hash and profile revisions. Filenames only locate local files. Inputs are bounded segments after neutral warmup, with one-based checkpoints and independent required-stage flags.

Modes are original, extraction, geometry and replacement. Replacement verification requires explicit replacement bindings. Save-state initialization is blocked when the adapter lacks that API; it is never silently replaced by reset.

comparisonStart defaults to 1. A later start requires comparisonReason and narrows repeat equality without removing boot inputs/observations. GB/SNES fixtures compare initialized gameplay. Native 3D records framebuffer digests but compares RAM/graphics rather than claiming cross-configuration GPU pixel equality.

Memory windows and rules reuse M11 regions, encodings and pointer chains. Bindings independently specify source ID/type, kind, asset, actor/rule, offset/scale, suppression and native-feet expectations. Reference objects can specify transforms, bounds, class and animation. Intentional camera eye/projection changes are explicit.

referenceImage supports bounded raw RGBA8 .rgba at the exact manifest viewport, relative to the manifest directory. comparePresentation chooses reconstructed or native pixels. No implicit resizing occurs in accuracy metrics. Unknown fields, invalid hashes/ranges, duplicate checkpoints and excessive budgets are rejected.

## Independent decoder references (Milestone 16)

Optional checkpoint `decodedObjects` uses the existing object-reference fields to compare decoded coordinates, type, bounds, visibility and animation clock directly, even in extraction-only mode. It is separate from `objects`, which checks rendered presentation. Metrics and failures are prefixed `decoder-reference.`. An absent decoder or missing expected object fails the explicit reference instead of yielding an apparent coordinate pass. Directional sprite bins and sampled atlas frames belong to presentation and are rejected here. Old manifests omit this field unchanged; old readers reject the extension rather than silently ignoring it.

These references require independent evidence. IDs can name authored aliases for comparison and do not establish native identity, complete scene coverage, recovered depth/camera or asset ownership. Put commercial annotations and values in local ignored manifests, retain frozen native-video digests and record coordinate conventions and uncertainty. The [M16 campaign](Milestone16Campaign.md) distinguishes calibration from independent validation.

