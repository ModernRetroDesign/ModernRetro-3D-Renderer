# Visual object recognition

An owned, frame-associated Observation contains hardware sprites, decoded tilemaps, optional qualified geometry/camera and separately verified objects. Workers process these copies without accessing emulator internals. Slot numbers, graphics addresses and hashes are observations rather than stable gameplay IDs.

Recognition combines spatial neighborhoods, relative movement across bounded history, palette/priority affinity, image descriptors and triangle connectivity. VisualTracker extends the existing tracker with predicted positions, distance gating, ambiguity rejection and grace-period disappearance/removal. Current decoded associations can provide verified identity; a visual continuation remains weaker, especially when repeated enemies cross or slots are recycled.

Evidence retains ROM/backend/revision/configuration, frames, references, method, reasons and contradictions. Scores are relative support, not probabilities. F10 exposes corrections and reviewed binding to decoded objects. There is no arbitrary-game semantic recovery or inferred collision. See [grouping](SpriteGrouping.md), [confidence](ReconstructionConfidence.md) and [verification](Milestone12Verification.md).
