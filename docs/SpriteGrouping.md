# Sprite grouping

A spatial grid bounds proximity searches. Adjacent primitives join using palette/priority affinity and coherent relative displacement. Settings control gap, motion tolerance, coherent frames and palette affinity. Short history remains ambiguous; overlapping unrelated primitives are separated and flagged. Existing verified shared-object associations provide stronger evidence.

Composite signatures combine relative layout with constituent descriptors. Membership lineage records current primitives and predecessor split/merge candidates without asserting stable identity. F10 supports multi-group composition, primitive splitting, rejection and persistent authored correction. The tracker separately handles disappearance/reappearance and predicted motion.

The original graphics-only Signal Yard variant supplies two four-part OAM composites. Candidate generation precedes known-membership checks; both are recovered without extra composites in that trace. This is two objects in a controlled ROM, not a population accuracy estimate. The base ROM remains byte-identical; the variant has an independent checked hash. Synthetic tests include overlap, insufficient history, movement disagreement and lifecycle cases. [Testing](ReconstructionTesting.md).
