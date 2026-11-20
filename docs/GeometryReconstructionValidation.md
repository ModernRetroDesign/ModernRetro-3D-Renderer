# Geometry reconstruction validation

Qualified geometry retains frame, coordinate-space, confidence and provenance. Metrics record source primitives, unsupported/dropped commands, world meshes and original/replacement ownership. References can require primitive counts or minimum retained environment meshes.

Transforms compare against native decoded objects or explicit references. Bounds compare only when an observed bound exists. Sprite bounds use the actual camera-oriented plane; native-feet grounding instead uses original actor lower bounds plus authored offset. Render bounds are not collision simulation.

Known N64 fixture protocols supply qualified world draws. Unknown microcode and ambiguous PS1 GPU/GTE association keep native video. Raw screen primitives do not acquire world coordinates from a title match.

A–D renders native N64 geometry, modern meshes, a controlled incorrect offset and its correction. The sprite test retains environment contributions and verifies foreground depth occlusion while original recordings remain equal.

Live resource probes must run before advancing the host: GPU handles belong to the current geometry/profile cache. Owned readback pixels may be retained; stale GPU handles are not exported as independent assets.

M14 retail PS1 observations retain unsupported/dropped counts and screen-space provenance. Primitive presence alone does not qualify world geometry or a camera. Commercial scene attempts retain native output where semantic/world evidence is absent; no arbitrary retail geometry completeness or modern replacement accuracy is claimed. [Measured scope](Milestone14Verification.md).

