# Milestone 20 — Enhanced 2D and source-authoritative interface plan

November 21, 2026. The 698-file M19 source checkpoint is preserved locally as
`out/m20-baseline-source.zip`, SHA-256
`abfeea847c3d55d40fed7e22558c034676ce383450d1dcbaf204ac41151102a2`.
Both starting builds pass; full baseline Release is 59/59 in 166.69 seconds.
Debug/synchronization validation is 58/59 in 704.51 seconds: the unchanged PS1
capture on/off comparison reports different native video at frames 1 and 2,
with matching RAM/audio. Three isolated strict reruns pass. Preserve the failure
as an uncertain existing native limitation; do not fix the core or relax checks.
Existing M19 results remain intact.

Existing atlas rectangles already permit independent texture resolution, fixed
actor sizes, directional clips and pivots. Extend these with explicit source,
logical and visual dimensions, per-frame geometry, overflow policy and authored
clipping. Preserve defaults. Test actual geometry, not just larger textures.

Add renderer-independent interface observations and profiles. HUD/menu/dialogue
values are read-only source data, with confidence/provenance and exact frame
association. Unknown semantics cannot authorize source erasure. Preserve verified
source regions or fall back to the complete native frame where separation is
unavailable. UI composition occurs at physical presentation resolution, outside
the low-resolution world target and separate from debugging overlays.

Reuse existing atlas loading, resource caches, profile validation/transactions,
Dear ImGui Vulkan batching and authoring workflows. Original bitmap font assets
provide explicit UTF-8 glyph maps, kerning, fallback and cached layout without a
new dependency. Complex shaping/bidirectional text is not inferred from basic
glyph support. Font/license decisions must be recorded, not assumed.

Create a separate original NES test program for controlled composite graphics,
HUD, source-owned menus/dialogue and ordinary input transitions. Existing native
homebrew binaries and upstream cores stay unchanged. Source observations use the
existing public memory/video interface; new integration remains read-only. Current
backend interfaces provide no save-state import/export. Test presentation timeline
invalidation separately and report actual state-restore acceptance unavailable.

Work in verified stages: sprites; composite/source matching; UI/font compositor;
profile validation and authoring; controlled native demonstrations; available
exact local retail regressions; performance and final Release/Debug/headless/
GPU/scope/package checks. All 55 criteria and A–G acceptance cases will identify
actual evidence and limits. No emulator fixes, game patches, core/version changes,
audio/FMV work or commercial-content publication are authorized.
