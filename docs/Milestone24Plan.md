# Milestone 24 implementation plan and baseline

This is renderer work (scope A). Existing v148 ares, SameBoy, serializers, media,
firmware, private saves and M23.7 evidence remain unchanged. N64/retail PS1 native
states remain unavailable. Rendering tests use uninterrupted source execution.

The source checkpoint is `out/m24-baseline-source.zip`, matching the 975-file
M23.7 manifest. Baseline Release build succeeds; full baseline CTest passes
99/99 in 331.72 seconds. The first restricted run encountered file-access failures
in existing atomic private export/save tests; its logs are preserved separately.
The successful rerun uses normal local file access, without code changes.

Existing systems reused: profile asset registry and background preparation,
immutable GPU resources, PBR normal/ORM/emissive inputs, sRGB/linear uploads,
alpha-weighted mip generation, sprite atlas metadata and oversized logical bounds,
directional baker, environment observation context and region/condition types,
source clocks, final UI/cinematic composition, graphics grading, profile packages
and protected atomic directory publication. No second asset registry is introduced.

Implementation increments:

1. Bounded deterministic texture/palette processing and explicitly labeled material
   candidates, tested independently before renderer integration.
2. Versioned art policy embedded in existing visual profiles; scene and asset
   overrides, contextual transitions and neutral grading regressions.
3. Non-destructive content-addressed batch derivatives and provenance manifests,
   consistency reports and existing profile/package interoperability.
4. Dear ImGui workspace, worker preparation, transactional texture/material preview,
   before/after inspection, editing, Save As, rollback and original fallback.
5. Owned fixture GPU/native acceptance, existing private retail scenarios,
   performance/resource measurements, full regressions and Vulkan validation.

Measured acceptance will be recorded separately from this plan. Unsupported
retail semantic mappings, physically accurate material recovery, model-based
generation, geometry AO and optional LUT/compressed image formats must not be
advertised as implemented without evidence.
