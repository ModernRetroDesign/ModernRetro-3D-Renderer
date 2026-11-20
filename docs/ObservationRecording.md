# Observation recording

**Record from cold load** explicitly reloads the cartridge and records consecutive emulator input frames, selected copied RAM, frame/output digests, action/note and graphics references. Ordinary profile preview/export/activation does not reset or reload gameplay.

The mrr-observation version-one document identifies backend, console, exact ROM SHA-256, adapter revision/configuration and initial-state anchor. Recording defaults to 64 MiB and 4,096 frames. Full RDRAM fills that budget quickly; choose a small relevant window. Unreadable startup snapshots are explicitly unavailable.

Exports default to references/digests, without ROM, framebuffer images, texture images, audio or RAM bytes. Including copied RAM requires the explicit checkbox and remains subject to file limits. RAM can contain user/game data; metadata and references also reveal information. Files remain local unless the user shares them.

Separate mrr-discoveries v1 files preserve typed candidates, provenance, review, contradictions and history. Decoder drafts are version-one declarative programs. Serialization is bounded JSON, with no executable objects, scripts, remote import or cloud service. See [replay](ReplayAndDeterminism.md) and [limits](SecurityAndResourceLimits.md).

