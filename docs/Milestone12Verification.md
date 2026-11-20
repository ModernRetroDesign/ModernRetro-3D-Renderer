# Milestone 12 verification — November 18, 2026

## Verified outcome

Version **0.12.0** implements a working offline reconstruction/asset-authoring environment in the existing repository. F10 consumes owned emulator observations, proposes visual groups/geometry/assets/tiles, preserves evidence and review decisions, generates reviewed tile worlds, bakes authorized directional sprites, and exports/reloads normal visual profiles. Original emulation remains authoritative for gameplay, input, collision and timing. Milestones 1–11 and the existing backend/profile catalog remain available.

The baseline combined Debug/Release matrices each passed 23/23 before implementation. Final combined builds each passed **31/31**, including all prior entries and four new windowed reconstruction workflows. Mock-only app-free passed **4/4**; native app-free passed **13/13**. No new runtime dependency, backend or console was introduced.

## Implementation and file inventory

| Area | Created or changed files |
| --- | --- |
| Public reconstruction API | New include/ModernRetro3dRenderer/Reconstruction.hpp, ProceduralReconstruction.hpp, SpriteBaker.hpp, ReconstructionProject.hpp |
| Core algorithms/storage | New src/reconstruction/Recognition.cpp, AssetMatching.cpp, Procedural.cpp, SpriteBaker.cpp, ReconstructionProject.cpp, ReconstructionJson.hpp |
| Application | New src/application/ReconstructionWorkspace.hpp/.cpp; changed ConsoleSession.hpp/.cpp, Main.cpp and GameAnalysisUi.cpp |
| Existing core integration | Changed GameAnalysis.hpp, Profiles.hpp, ProfilePresentation.hpp, GraphicsExtraction.hpp, NesDemoDecoder.hpp; AnalysisTracking.cpp; ProfileManager.cpp, ProfilePresentation.cpp; GeometryPresentation.cpp; GraphicsExtraction.cpp, NesDemoDecoder.cpp, N64Graphics.cpp |
| Build and fixtures | Changed CMakeLists.txt, cmake/Ares.cmake, homebrew/nes-demo/demo.s; new cmake/VerifyCompositeHomebrew.cmake |
| Tests | New tests/Reconstruction.cpp, ReconstructionNative.cpp; extended tests/N64.cpp; new optional tools/validate_reconstruction_examples.py |
| Schemas | Extended visual-profile.schema.json; new environment-rules, graphics-signatures, asset-library, reconstruction-review, baking-model and reconstruction-project schemas in profiles/schemas |
| Original assets | examples/reconstruction contains the original MIT robot source, generated RGBA/native atlas/metadata/TGA, accepted example pack, library/review/signature/project examples and workflow README |
| Documentation | README.md, DEVELOPMENT_STATUS.md, profiles/README.md; AutomatedReconstruction, VisualObjectRecognition, SpriteGrouping, GeometryClustering, GraphicsSignatures, AssetMatching, AssetRegistry, TileClassification, ProceduralSceneGeneration, EnvironmentRulePacks, SpriteBaking, DirectionalSpriteGeneration, PixelArtProcessing, CameraAwareReconstruction, ReconstructionConfidence, ReconstructionWorkspace, ProfileGeneration, ReconstructionTesting, CompatibilityMatrix, DependencyAudit, Licensing, Building and this report; original gameplay captures under docs/images/milestone12 |

The workspace was already largely untracked before this milestone; no commit/reset or unrelated cleanup was performed.

## Algorithms and authoring behavior

Sprite grouping uses a spatial grid, proximity, relative-motion coherence, palette/priority affinity and separately supplied verified associations. Overlap/short history retain ambiguity. Composite descriptors combine relative layout and image/pattern evidence; primitive-membership lineage exposes split/merge candidates without declaring gameplay identity. F10 supports multi-group compositions, splitting, rejection and persistent correction. VisualTracker adds predicted movement, gating, ambiguity rejection and disappearance/removal to the previous tracker; its verified identity still requires an existing verified association.

Image signatures normalize transparent RGB and retain exact/secondary, perceptual and palette-independent descriptors. Canonical normalized triangle signatures tolerate ordering/scale while retaining dimensions/content. A bounded registry indexes exact matches, preserves collision witnesses, merges duplicates and records sprite/composite/texture/geometry/tile-pattern/baked-atlas evidence. Missing perceptual descriptors cannot match every record. Hardware recognition uses exposed tile-pattern descriptors rather than rerasterizing all multi-tile/affine art; address/palette fallback is weaker evidence.

Geometry clustering welds/connects triangles, separates components within draws, compares temporal transforms and identifies repeated-shape families. Touching cross-draw components combine only with qualified world data, a shared nonzero association and matching rigid transform. Screen primitives remain screen observations. Descriptor reuse compares actual content; GPU caches qualify keys by content so changed meshes/textures sharing names remain distinct while rigid transforms reuse resources.

Asset metadata supports kinds, sizes/scale, clips/directions/material slots, tags/modes, author/license/source/hash and capability. Matching ranks deterministic alternatives with reasons, contradictions and missing requirements. Filters expose kind/tag/license/animation/mode/directions; the API also supports size. Static meshes/builtin primitives, sprites/atlases, textures and simple materials can map into runtime profiles. Animated-mesh and particle metadata are catalogued, with unavailable per-object evaluators reported explicitly.

Tile heuristics propose ground/wall/platform/background from repetition, neighborhoods and layer position; remaining semantic categories are available for authored rules. Collision is separate. Accepted rules generate merged rectangular modules, platform/water thickness, authored depth/Z, UV repeats, edge/corner module choices, deterministic variation and supported verified slopes. Camera/map/scene/rule changes are explicit; scroll-only updates reuse modules. Slopes/collision-required rules need validated evidence and a concrete reference, never visual similarity alone.

The CPU baker handles static meshes and explicitly supplied mesh-pose clips with compatible-topology interpolation, orthographic z-buffer rasterization, diffuse/vertex color, opacity, optional nearest CPU texture and simple lighting. It supports 4/8/16 directions, shared framing/feet pivot, timing, clip selection, quantization/custom palettes, ordered dithering, edge cleanup, alpha threshold and nearest upscale. Output is bounded native RGBA/atlas JSON/metadata plus transparent TGA. Unknown clips, invalid times, excessive work and invisible outputs fail. Skeletal/glTF animation is not fabricated.

Review precedence is verified user > verified game > pack > suggestion > fallback. Locked/rejected decisions survive analysis; explicit reconsideration/undo are available. Available clip aliases, timing, direction and fallback choices are persisted. Graphics candidates require reviewed runtime object binding; unbound accepted candidates remain unresolved. Profile generation deduplicates assets/materials, preserves evidence and uses the existing staged validator/exporter/rollback. Native-feet anchoring follows current source bounds, including rotating PS1 geometry.

F10 provides all six requested panels: Source Graphics, Detected Objects, Replacement Suggestions, Scene Reconstruction, Sprite Baker and Profile Export. Background work uses copied observations/models, cancellation/progress and bounded counts/history. GPU uploads/destruction and profile activation stay between renders on the owner thread. Hidden inactive workspace polling does not force paused scene rebuilds.

## Real-emulator acceptance and accuracy

| Test | Verified result |
| --- | --- |
| A: NES 2D to 3D | Both four-part composites recovered (2/2), zero extra composite candidates; both ground/platform proposals agree with later checks (2/2); two reviewed modules; floor/deck alignment error below 0.001 world units; actual native deck landing and scrolling; 64 cached layer updates; atlas/profile export and reload |
| B: N64 roaming sprites | Ten qualified geometry components and one moving component in the native trace; authorized robot source loaded and baked; native environment contributes visible pixels; X/Z movement and actual jump to Y=5.46484 from Y=1; three direction bins; 626 actor-contributed pixels; zero residual pixels behind controlled opaque foreground; grounding follows native bounds; zero fallback frames in this trace |
| B: PS1 roaming sprites | Ten qualified components and one moving component; same bake/profile workflow with metadata-assisted world; X/Z movement, actual jump and three direction bins; 640 actor-contributed pixels; zero foreground-occlusion residual; native grounding; six unsupported/mismatched capture frames correctly retain original-video fallback |
| C: reusable pack | The same accepted ground/platform pack produces three modules on the second real Master System layout, exposes 1,136 unmatched cells, and exports/reloads the new visual. The separate ground-only CPU pack produces one module and 1,152 unknown cells. |

Complete exposed main RAM and frame count remain identical around export/activation: NES 2 KiB, N64 4 MiB and PS1 2 MiB. Subsequent controller input continues driving the original program. All six authoring tabs render in the native Vulkan tests. Gameplay captures were visually reviewed.

![NES original and reviewed environment](images/milestone12/2d.png)
![N64 original and baked sprite character](images/milestone12/n64.png)
![PS1 original and baked sprite character](images/milestone12/ps1.png)
![Master System pack reuse](images/milestone12/reuse.png)

The composite fixture is a graphics-only build of original Signal Yard: **40,976 bytes**, SHA-256 **a6f57877fb2686d9086e43baf69249d486037d240e3170320c8d056069d0e71f**. Its exact allowlisted decoder contract preserves the base game/ROM. Candidate generation runs before known membership/tile checks. Synthetic shape/movement cases are engineering/tuning fixtures; the native composite and compatible second-system layout are acceptance fixtures. The ports deliberately share art/logic, so they do not establish transfer to unrelated games.

Observed composite precision/recall are 2/2 on this trace with zero false composite proposals. This tiny denominator is not a general false-positive estimate. Tile agreement is 2/2 on the tested categories; unknowns are not relabeled as successes. N64/PS1 component counts do not constitute blind semantic character discovery: native qualified associations already supply provenance. Additional raw observations run on Game Boy, Genesis, SNES and GBA; no unfamiliar-game semantic accuracy is claimed there. Repeated-instance ambiguity, disappearance/reappearance and incorrect association handling have synthetic regression coverage.

## Automated verification

| Configuration | Result | Log |
| --- | --- | --- |
| Combined Debug | 31/31, 130.19 seconds | out/m12-final-Debug-tests.log |
| Combined Release | 31/31, 59.36 seconds | out/m12-final-Release-tests.log |
| Mock-only app-free Debug | 4/4 | out/m12-ninja-core-tests.log |
| Native app-free Debug | 13/13 | out/m12-m7-headless-tests.log |
| Core reconstruction | 21 cases / 2,944 assertions | out/m12-Debug-detail.log and out/m12-Release-detail.log |
| Native reconstruction | CPU 4 cases / 755 assertions; N64 1 / 102; PS1 1 / 164 | same detailed logs |
| Schema examples | Six schemas/examples and twelve invalid-version/field mutations passed | out/m12-schema-tests.log |

Twenty-two combined entries are GPU-labeled. Debug renderer validation and synchronization validation were enabled; no Vulkan validation errors, VUIDs or synchronization hazards appear in the final log. Release application validation is disabled by its existing build policy. Native ares Vulkan remains a separate instance/device. Final builds report no compiler warnings. A stale first Release dependency/object pass was resolved by rebuilding serially; final builds and matrices succeeded.

A final cleanup removed an unused local from the older smoke test, followed by app rebuilds and **5/5 Debug plus 5/5 Release** analysis/reconstruction Vulkan reruns (out/m12-final-app-*-tests.log). Existing analysis semantics use the original tracking mode by default. Extra regressions cover live-frame GPU-handle lifetime in acceptance, reused resource names/content changes, NES bitplane layout, and valid N64 texture uploads when frustum culling submits no textured triangles. Invalid texture/task captures still fail verification.

## Measured performance and memory

Local Windows/MSVC 14.44 build on i7-13700KF / RTX 5080. The separate Release stage benchmark uses 48 sprites over four frames, 24 geometry draws, 64 assets and 512 cells. Twenty-four samples per routine stage, eight bake samples; cold scene generation has one sample. These are bounded workload observations, not throughput promises for retail games. Measurements are milliseconds.

| CPU stage | Median | P95 | P99 |
| --- | ---: | ---: | ---: |
| Sprite grouping | 0.1778 | 0.2562 | 0.2778 |
| Object tracking | 0.0194 | 0.0256 | 0.0347 |
| Geometry clustering | 0.0685 | 0.0734 | 0.0802 |
| Asset matching | 0.0827 | 0.0988 | 0.1099 |
| Tile classification | 0.0026 | 0.0039 | 0.0086 |
| Cold scene generation (one sample) | 0.1084 | 0.1084 | 0.1084 |
| Cached runtime module update | 0.0640 | 0.0851 | 0.0915 |
| Profile JSON generation | 0.1095 | 0.1251 | 0.1272 |
| 24-pixel directional walk bake | 1.1748 | 1.2709 | 1.2709 |

Raw data: out/m12-benchmark-Release.log. Cached module update excludes native emulation, GPU rendering and full app composition. Existing native regression scene costs on the same final Release build are approximately 0.047 ms/frame N64 and 0.439 ms/frame PS1; their measured GPU frames are approximately 0.105 and 0.081 ms, respectively, for those original-profile fixtures.

Real 48-pixel, eight-direction, two-sample, three-clip bakes take **4.72–4.94 ms Release** (about 48–50 ms Debug) and produce **451,584 RGBA bytes**. Full generation/staging/export/reload takes **165–204 ms Release**, separately from small JSON-only timing. Native grouping takes 0.0626 ms Release on two composites; native N64/PS1 clustering takes 0.1532/0.1911 ms in the recorded traces.

The stage workload accounts for **95,800 observation bytes Release** (104,088 Debug with its different container layout). Additional raw console observations account for approximately 9.6–18.9 KiB/frame in the recorded ports. The baked RGBA CPU buffer and preview texture add 451,584 payload bytes each before allocator/driver overhead; result/copy buffers have separate bounds. History defaults to at most eight observations and **32 MiB of accounted storage**. Candidate, map, mesh/texture cache, signature/asset, atlas/source and estimated raster-work limits apply independently. These are payload/accounting measurements, not process RSS or GPU-driver allocation measurements. Live UI reports retained history bytes and progress.

## Licensing, limits and blockers

All new code, schemas, procedural robot/mesh-pose clips, generated demonstration sprites and composite graphics are original project MIT work. Runtime dependency versions/licenses and emulator backends are unchanged. Existing SameBoy/ares/N64 bundled notices remain required. Optional schema QA uses the already available Python jsonschema environment and is not a renderer dependency. No commercial content, BIOS, proprietary SDK, ML model or cloud service was added. Imported assets retain their own rights; baking does not grant redistribution permission.

There are **no outstanding blockers for the verified milestone scope**. Limitations are explicit: heuristic visual identity/classification, tiny original-fixture accuracy samples, pattern-level descriptors for some hardware primitives, no arbitrary retail/PS2 world recovery, metadata-assisted PS1 geometry with native-video fallback on six tested capture frames, no skeletal/glTF animation evaluator, basic diffuse CPU baking rather than PBR, and catalog-only unsupported animated-mesh/per-object particle evaluators. Collision, depth and tile semantics require independently supplied/reviewed evidence; an editable verification assertion is not automatic proof. Large-world budgets reject excessive work instead of claiming unbounded scale.

## Recommended Milestone 13 priorities

1. Add a broader independently held-out corpus with repeated/crossing instances, effects, occlusion, camera transitions and unrelated tile meanings; report confidence calibration and false-positive denominators.
2. Improve source capability/temporal diagnostics and reduce PS1 fallback only where additional verified evidence permits; preserve original video throughout.
3. Add an explicitly licensed bounded skin/animation evaluator if required, with clip/root-motion/material tests before claiming animated glTF support.
4. Improve scene selection/animation-preview and target-pack diff review; profile process RSS/GPU allocations and descriptor/cache behavior on larger datasets before increasing budgets.
