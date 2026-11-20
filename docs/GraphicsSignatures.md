# Graphics signatures

Version 1 records retain kind, descriptor, asset association, occurrences, collision marker and evidence. Descriptors contain two content hashes, perceptual value, palette-independent silhouette/layout, normalized geometry topology, dimensions, byte count and bounded witness. Transparent RGB is normalized. Hash equality never establishes object identity.

The registry indexes exact hashes, merges descriptor duplicates, preserves collision witnesses and supports approximate lookup. Absent perceptual descriptors cannot match every record. Workspace publication records sprites/composites, geometry, textures, ordered tile patterns and baked animation atlases. Clip metadata is referenced separately from atlas pixels.

Persistence uses bounded mrr-graphics-signatures JSON without ROM or full hardware-image payload. Default capacity is 8,192 records; excess work reports an error. Repeated art and descriptor collisions remain ambiguous. Save the ROM-scoped project to retain registry/review data. Runtime parsers enforce additional semantic/resource limits beyond JSON schemas. [Registry](AssetRegistry.md) / [matching](AssetMatching.md).

Hardware adapters expose tile-pattern descriptors. Multi-tile/affine sprites are not rerasterized as complete hardware images by recognition; their bounds/layout remain separate evidence. Missing patterns use address/palette hints. Exact descriptor equality therefore does not guarantee identical full on-screen art.
