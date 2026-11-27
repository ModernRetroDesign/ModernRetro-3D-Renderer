# Milestone 23 implementation and qualification plan

The 901-file M22 checkpoint matches before M23 changes. Its archive and SHA-256
inventory are copied to ignored `test-results/milestone23/baseline-source.private.json`.
The full configured Release baseline passes 74/74 (255.25 s; 34 GPU tests).
Preserve all previous source, local data, failed evidence and
conditional M22 acceptance. A plan is not measured completion.

## Scope

Only A (presentation) and existing B (read-only interfaces) are authorized. No
core/adapter/overlay, original fixture, dependency revision, original script,
collision/swimming/AI/timing or commercial binary changes. New owned presentation
content is allowed. Current native save/load-state/rewind APIs remain unavailable;
pure generation/frame-back recovery does not constitute native acceptance D.
Retail water/weather/environment semantics must be verified per game or explicitly
authored. Blue pixels, camera motion and animation ending do not verify them.

## Reuse and architecture

Reuse `RenderScene`, existing PBR/environment reflections/SSR, shadow and HDR/post
passes, mesh/sprite instancing, particle representation, M20 UI ordering, M21
mixer/ambience/filtering, M22 cinematic state, M19 resource/timing counters and
private profile Save As/validation patterns. No new runtime dependency is planned.

Add a renderer-independent context/rule/transition controller and strict common
environment profiles. Source fields retain separate confidence/provenance. Rule
tiers follow verified game rules, explicit user override, compatible authored
packs, reviewed inference and safe default; ties/conflicts are rejected/reported.
Unknown or changed scene context returns a declared safe state rather than stale
weather. Authored regions may use verified positions without claiming original
water or weather gameplay semantics.

Use native rational frame time for deterministic wind/precipitation and continuous
interpolation. One-shots have epochs and bounded deduplication; discontinuities
re-evaluate context and reset transients, never emulator state. Explicit previews
are presentation-only. Assets and prepared GPU handles remain bounded/cached.

## Vertical slices

1. Verify M22 baseline; audit pinned cores/licenses/saves; implement/test context,
   provenance, precedence, safe fallback, confirmation, transitions and epochs.
2. Add water/glass/material animation through existing draw/material data, sky and
   underwater through existing HDR/post infrastructure. Environment-map/Fresnel
   reflection is a supported fallback; refraction is a documented screen-space
   approximation, not full ray tracing. Use valid surface/background depth where
   available, with hardware/quality fallbacks and original paths unchanged.
3. Share deterministic wind with bounded rain/snow/bubbles and wind-reactive
   vegetation using existing particles/instancing. Add bounded source/author-event
   decals, tagged wetness, shelters and reduced-flash lightning.
4. Connect existing audio ambience/filter/event policy, ImGui environment authoring,
   strict schema/resource validation, protected private Save As/revert and preview.
5. Qualify owned water/weather/foliage/context and hybrid/native demonstrations.
   Prefer existing exact-hash owned native contracts. Explicit authored water zones
   over verified positions do not become verified original swimming semantics.
6. Attempt configured local retail scenarios without guessed geometry/context or
   commercial media export. Report unsupported semantics/initialization honestly.
7. Run all affected/full tests, available Vulkan validation, isolated performance
   toggles/scalability/resource cycles, package/license/privacy checks and immutable
   source/save checks. Document all 63 criteria, critical A–F scope and M24 priorities.

Advanced volumetrics, planar/ray-traced reflections and universal retail environment
classification are optional/unavailable until implemented and measured. Distance
fog is not volumetric fog. A cubemap converted to the existing panorama sampler is
an environment reflection, not an actual scene mirror. Existing M22 output and UI
must retain priority during cinematic replacement.

## Implementation checkpoints

The context/profile/controller, Vulkan water/sky/underwater slice, deterministic
wind/weather, instanced foliage, bounded source-event ground decals, selected
material treatment/scrolling, existing-mixer ambience/filtering and console draft
tools are implemented. The owned renderer showroom and unchanged owned N64 game
exercise these through the existing renderer and public read-only interfaces.
Runtime/schema validation, protected private copies, template packs and original
MIT storm/sky-orientation assets are included.

The first affected Release suites pass, including 480 qualified native N64 frames
after 18 ordinary neutral boot frames, full exposed 4 MiB RDRAM/native RGBA/PCM/
source-frame comparisons, and bounded resource reload/unload checks. All pool and
climate semantics in that game remain explicitly authored. The first retail pilot
passes 1,800 native frames and 15 same-frame Original/world-fallback/authored-screen/
restore comparisons. It does not qualify retail world geometry or environment IDs.

The inherited Debug build exposed stale objects from before the material layout
change, with missing dependency records. Failed logs are retained. A new isolated
`out/build/m23-verified` configuration uses the same pinned archives/SDKs. Its first
affected Debug suite passes 9/9 (120.47 s) with Khronos/synchronization validation,
including the existing graphics, audio, cinematic-N64 and PS1 paths. Later source
changes still require final Release/Debug qualification; this checkpoint is not
an unqualified milestone completion claim.

The source-boundary audit retains 39 reviewed integration files, 24 overlays,
3,633 ares and 637 SameBoy upstream files, three N64 media functions, 21 SNES media
functions and the SNES board database unchanged. Six prior private saves retain
their hashes. Existing license/notice files and original homebrew/fixtures remain
unchanged. Final Release passes 78/78 (262.96 s) and full Debug 78/78 (954.39 s),
each with 36 GPU-labelled tests. Debug Khronos/synchronization validation reports
no VUID/validation errors. All seven
configured retail cases pass their scoped fallback/authored-screen controls across
16,898 native frames; reliable retail world/environment semantics remain unknown.
The local allowlisted runtime archive passes digest, native identity, notice,
matching-decoder-source and privacy inspection. Final configuration/package-smoke
results are maintained in the [implementation report](Milestone23ImplementationReport.md).
App-free Release passes 26/26 without decoding and 27/27 with it, after the narrow
single-configuration decoder runtime-staging correction. All seven extracted
runtime checks and the final seven-case private retail repeat pass.
The [63-criterion and critical A–F audit](Milestone23CompletionAudit.md) explicitly
retains unavailable native restore/rewind and authored/retail semantic boundaries.
