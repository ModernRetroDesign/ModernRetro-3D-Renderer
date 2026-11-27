# Milestone 16 selected PS1 model results

November 20, 2026. The exact USA Ridge Racer title flag now has a live, bounded source-model reconstruction and an original material replacement. This is actual retail PS1 geometry, not a homebrew substitute. It does not establish native entity identity, recovered game-world placement, gameplay compatibility, the rest of the title scene or a whole-game remaster.

## Reproduced defect and correction

Before this extension the raw screen primitives could not drive a live 3D scene or replacement. Current-interval GTE matching found zero coherent flag polygons. Prior copied observations exposed only 438–443 of 560 quads under the preserved collector's 512-record limits. The separately reviewed expanded collector exposes all 560, with no dropped observations. See [the integration/source review](Milestone16Ps1SourceReview.md) for source pins, reads, writes, SDK identities, on/off tests and the preserved SDK.

`Ps1ProjectionAssociator` preserves alternative causal ages without inventing source ownership. A revision-scoped `projectionModel` rule selects age 1 and PC `0x800477c0`, requires a complete 29 by 21 native X/Z grid, shared rigid transform, common GPU drawing origin and texture source, then derives a camera relative to the GTE input model frame. All 2,240 submitted quad vertices must project within two pixels of captured GP0 positions relative to that drawing origin. The 609 unique grid nodes, actual wave-depth coordinates, texture-window/CLUT interpretation and per-vertex colors come from copied native observations. Scale 1/32, clipping and group alias 1 are explicitly authored conventions. Normals are inferred; exact PS1 raster arithmetic remains native.

The selected title alternates GPU drawing origins `(0,240)` and `(0,0)` for its VRAM buffers. Model projection removes this common origin to express local viewport coordinates; the mapping to native video is independently checked at the documented frames. This is not general GP1 display-window recovery. A group mixing origins is rejected. Regression tests accept an equivalent uniform back-buffer offset and reject mixed origins even when individually normalized vertices would project correctly.

Complete 256 by 256 texture pages are bounded and decoded once per distinct descriptor per frame, at most sixteen pages. Existing cropped primitive identities remain unchanged. An early implementation used full-page identities for every primitive and failed strict graphics replay at frame 1801 while native video matched. That failed evidence remains local. Page data and primitive-crop identities are now separate; the unchanged strict comparisons pass. No native bytes, RNG, initialization, timing or comparison tolerance were changed. A related diagnostics correction deduplicates fallback notices and preserves higher-severity failures when the report budget is full.

Missing/duplicate cells, contradictory shared vertices or transforms, invalid PC/age, incomplete capture history, unsupported projection, absent texture data or excessive independent projection error retain native fallback. The resulting `Graphics3DFrame` remains **partial**, with an explicit selected-model qualification. Model references remain model space and carry no observed native semantic ID. Only that qualified model may enter geometry presentation through this rule. Existing verified fixture world paths remain unchanged.

## Measured results

| Measurement | Actual result |
| --- | --- |
| Live selected model before / after | 0 qualified draws → 1 draw, 560 quads / 1,120 triangles, 609 unique grid nodes |
| Strict cold-load repeat | 4,328/4,328 executed frames; comparison begins at 1801; native video, raw references, derived model fingerprints and decoded metadata agree |
| Projection at 2160–2164 | Maximum 1.35–1.38 pixels per checkpoint; all selected vertices pass the fixed two-pixel bound |
| Independent later phase at 2400 | 560 quads; maximum GP0 projection error 1.302334 pixels |
| Frozen native-video silhouette | 12 selected edge coordinates at frame 2400; source and material renders both within 2 pixels |
| Native video at held-out checkpoint | Both Vulkan runs' native captures match the earlier frozen native image byte for byte after RGBA decoding |
| Native deformation | All 609 common nodes change native Y from 2160→2163, maximum 15 native units; all 541 observed nodes shared with the older truncated 2400 capture change, maximum 83 units |
| Vulkan source / material scenarios | Each passes 2,400/2,400 actual native steps; checkpoints 2160, 2164, 2400 |
| Material visual change | 55,861 selected-model pixels change at 2400; this is a visual-change count, not an accuracy metric |

The silhouette reference was selected from the previously frozen native framebuffer using grayscale connected-component boundaries at fixed rows, without GTE/GP0 coordinates. Private reference/capture digests, method, measurements and all failed trials remain in ignored local evidence. Interior color/pixel equality is not claimed. Modern texture interpolation, shading and Z buffering can differ from native PS1.

The checker profile replaces the material on the actual deforming mesh. It **keeps source geometry**. It is not commercial mesh replacement, source-geometry suppression or skeletal/clip recovery. The selected source-group label is an authored visual association, not a discovered gameplay actor. Existing original native/Vulkan fixtures separately cover character mesh/sprite replacement, suppression, occlusion, identity and animation.

The visual-only group emits no actor, health, AI, collision or native animation-clip defaults. Its animation evidence covers causal source-submission association and actual changing native inputs; independently annotated visible-frame phase and retail clip state remain unavailable. Final affected Release tests pass5/5, Debug2/2 and headless/mock2/2 each after that metadata refinement. The same pinned native/profile/input configuration again passes2,400 primary Debug frames with validation, and the updated headless strict repeat again passes4,328 frames.

The published recipes require the selected-model reconstruction and material-rendering checks, while leaving whole-game verified-remaster certification unrequested. Native video/graphics comparisons, profile/native pins, input sequence, checkpoints and tolerances remain intact. Earlier successful local runs with the extra stage requested are retained as scenario evidence; they do not certify the whole game.

## Reusable profile and authoring

The standalone [profile pack](../examples/reconstruction/m16-ridge-model/README.md) contains exact content matching, a strict versioned model rule, source and material visuals, and an original MIT checker image. It contains no commercial geometry or textures. Default verified profiles are preserved. The new rule can be serialized, validated and exported through existing authoring interfaces; its parser rejects unreviewed complete programs and camera overrides.

F9 live activation now stages decoders that need earlier copied RAM observations. The current presentation continues while normal game frames provide history. Activation publishes only after readiness, rechecks that the staged game contract has not changed, and preserves the previous profile on failure. Reset, timeline changes, another successful selection or deactivation cancel staging. No hidden Step/reset or fabricated history is used. The real NES/Vulkan authoring regression checks identical RAM/frame at staging, the retained scene, and publication after exactly one ordinary input frame.

A statically validated model contract also reports waiting while current source evidence is unavailable or contradictory, allowing safe staged activation on a later natural frame. It publishes no partial model. Parser/contract errors still reject construction. Unit tests exercise waiting→ready recovery; final affected native/mock/Debug checks and the pinned retail recipe retain their passing results.

Public local-only recipes are [the source scenario](../compatibility/local/scenarios/m16-ridge-title-model-source.json), [material scenario](../compatibility/local/scenarios/m16-ridge-title-model-material.json) and [suite](../compatibility/local-m16-ridge-model.json). Use the explicit standalone profile root, exact user-supplied CUE and local firmware root. The public recipes pin the measured game/visual fingerprints and native digest. The pinned material recipe also passes2,400/2,400 frames in the primary Debug build with validation enabled. The required native digest is the reviewed expanded SDK `acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60`. These recipes are separate from redistributable homebrew CI and the default compatibility catalog. Image exports require `--captures --confirm-local-data` and remain local.

```powershell
out/build/m16-app/Release/ModernRetro3dRenderer.exe --compatibility-test compatibility/local/scenarios/m16-ridge-title-model-material.json --profiles examples/reconstruction/m16-ridge-model/profiles --rom YOUR_EXACT_CUE --firmware-root YOUR_LOCAL_FIRMWARE --output test-results/milestone16/recheck
```

The final qualification matrix is in [the completion audit](Milestone16CompletionAudit.md). The primary Release build passes44/44; the full isolated Debug run passes43/43 with subsequent final affected primary checks. App-free native24/24 and mock-only9/9 each additionally pass the new standalone profile CTest.

## Performance and limitations

Recorded Release Vulkan source/material runs each have 600 post-warmup timing samples. Source total CPU-wall median/P95 is 10.9112/11.4195 ms; material is 10.9740/11.5315 ms. Extraction medians are 5.5140/5.5451 ms; decoding 0.5948/0.6090 ms; scene staging 0.3772/0.3863 ms. Material mapping median is 0.0041 ms across 327 qualified frames. GPU medians are 0.016736/0.016064 ms; these timestamp samples do not establish whole-frame pacing. Configurations, actual executable/profile/native identities and distributions remain in their reports. Development work overlapped some campaign runs; these are observed costs, not an isolated comparative benchmark or a speedup claim.

The earlier same-title extraction-only path measured 4.0162 ms total median and 0.3683 ms extraction median over 728 samples. Adding page copying, full geometry and camera checks has measurable cost; comparing those different capabilities is not a regression/speedup verdict. The original frozen 2D/persistent benchmarks remain documented in the implementation report. No speculative emulator or renderer timing optimization was introduced.

The title scenario has no selected retail RAM window. Broad cold-load RAM remains unequal in both SDKs, including capture-off/off; native video/publication agrees in the documented trials. Full hidden-state, RAM or save-state equality is unavailable. The separate race scenario diverges at 2704 with capture disabled and remains unqualified. No emulator repairs were attempted. General retail PS1/N64 gameplay semantics, camera/world recovery, animation clips and automatic replacement outside reviewed cases remain future evidence work.
