# Development status

## Milestone 15 renderer goal verified on November 19, 2026

Initial Crash 2 investigation reproduced M14's replay failure and cross-checked official ares compatibility: PS1 is experimental; Crash 2 USA is listed Completable/Unverified on v134, with a closed graphics issue. That is not a guarantee of exact replay behavior in our v148 integration. The checked failing native frame differed in 24 right-edge pixels rather than showing a different attract screen.

Scope recovery is complete: checkpoint `aca2a23` preserves prior work, root `AGENTS.md` permanently excludes emulator hardware repairs, and the reviewed source/overlay inventory guards observation boundaries. The forced PS1 initial-state and CD timing experiments were already withdrawn before checkpoint; unchanged upstream revisions were rebuilt into a separately identified observation-only SDK. Historical binaries/evidence remain local and unqualified for reuse. [Audit, classifications and completion report](docs/Milestone15ScopeAudit.md) / [Initial investigation and upstream sources](docs/Milestone15Investigation.md).

Final combined Debug and Release suites each pass **40/40**, app-free native **22/22**, mock-only **7/7**. SameBoy/all ares 2D families and existing N64/PS1 fixtures have qualified graphics-on/off coverage; randomized unused RAM is preserved and explicitly excluded from full-state equality claims. Debug Vulkan validation, extraction, reconstruction, assets and prior-milestone regressions pass. Schema/scope/reference negative checks pass. [Requirement-by-requirement completion audit](docs/Milestone15CompletionAudit.md).

The preserved complete-sprite descriptor correction measured **7,521 → 0** mismatches on original SMB3 inputs, **8,091 → 0** on held-out inputs and **433 → 0** on the second NES game. Final runs separately account for proven-transparent omissions and retain zero corrected mismatches/unavailable/filter errors, with native-control/capture observations equal over **864 / 894 / 444** frames. These are source-index measurements, not verified semantic identities or commercial replacements. [Measurements, provenance and limits](docs/Milestone15SpriteVerification.md).

F10 now exposes descriptor coverage counts/per-primitive labels and separate result frame/worker timing, with bounded display scaling. Actual NES and original GBA UI checks distinguish complete and partial descriptors. A new opt-in frozen NES benchmark records extraction, descriptor, grouping and initial-tracking median/P95/maximum times without stepping the emulator. Original, held-out and cross-game authority/signature checks remain green. [Analysis measurements and exact limits](docs/Milestone15AnalysisDiagnostics.md).

Shared Game Boy interpretation corrects flips, tall tile pairs and active CGB-mode bank/palette selection using the existing public getter and private snapshot metadata. Forty-eight original pixel-oracle combinations and native on/off checks cover DMG, CGB compatibility mode and actual CGB mode. [Interpretation and state ownership](docs/Milestone15GameBoyInterpretation.md).

Independent native-video references exposed inflated inferred-player boxes caused by complete transparent parts. Recognition-only filtering improves mean best-box IoU **.467→.883** on the initial set and **.411→.823** on held-out inputs, with fixed-threshold coverage **2/6→6/6** on each. Native/capture authority remains equal for both 644-frame sequences. Twelve strict repeated native prefixes execute 12,464 frames; actual held-out Debug Vulkan passes 1,288/1,288. [Reference method, before/after evidence and limits](docs/Milestone15SpriteReferenceVerification.md).

The active renderer-diagnostics/quality objective is verified within that tested scope. General commercial semantic identity, persistent cross-state tracking, reviewed replacements and arbitrary world/camera/animation recovery remain unverified. No commercial mapping was accepted or source fallback promoted to reconstructed-rendering verification. Further PS1 retail work and core repairs remain deferred; `UPSTREAM_EMULATOR_LIMITATION` preserves the suspected Crash 2 limit without asserting a confirmed stock-frontend bug or submitting anything upstream.

## Milestone 14 verified on November 19, 2026

Version **0.14.0** adds bounded read-only discovery, exact cartridge and CUE/track identities, private/sanitized catalogs, isolated local batches, timeout/cancel/resume, F11 library controls, F9/F10 handoff and ranked correction candidates. The user library scan hashed **9,056 files**, with **0 exact duplicates**, including **12 PS1 CUE sets and 40 tracks**. Commercial files and captures remain local.

A real Super Mario Bros. 3 scenario measured **724,836 legacy bank-model color-index mismatches in 962,688 samples versus zero with the corrected metadata**. All **864 input/frame, selected CPU-RAM and native-video observations** matched with capture off/on. Paired controls reduced changed-memory candidates **56 to 2**; these remain inferred, not verified semantic identities. The earlier NES scenario reduced **82 to 33** candidates and preserved 444 observations.

The final 14-game repeated campaign passed 11 declared scenarios, blocked two unsupported NES submapper variants and detected one PS1 framebuffer replay divergence. Across investigations, 35 exact-content selections were attempted and 24 executed native frames; short boot/menu passes do not establish commercial world/camera/semantic/replacement compatibility.

Final combined Debug and Release pass **38/38** each; app-free native passes **20/20**, mock-only **5/5**. Compatibility core passes **29 cases / 542 assertions** and library tests **9 cases / 55 assertions**. Six schemas, 50 public documents and 12 negative mutations pass QA. Real SMB3 Vulkan execution passes 864 frames with Debug validation enabled and no errors in the established GPU-test environment. F11 filter/selection/cancel and F9/F10 handoff, timeout recovery and matched resume were exercised. The source inventory remains unchanged. Large checked Debug catalog parsing/reload latency, unsupported NES submappers, SNES/N64 retail boot and Crash 2 repeatability remain explicit limits. [Full evidence, measurements and Milestone 15 priorities](docs/Milestone14Verification.md).

## Milestone 13 verified on November 19, 2026

Version **0.13.0** adds compatibility models/catalog, manifests, the real-emulator runner, diagnostics, scoped six-stage reports, reproduction/export, F11 workspace and CTest/CI integration. All eight original homebrew families pass native and Vulkan scenarios. Aâ€“D detects five controlled faults across fifteen real subruns and verifies corrections while preserving recorded controller/frame timelines, selected RAM windows, native pixels and decoded gameplay metadata. Sixty commercial targets remain untested.

Final combined Debug and Release each pass **37/37 tests**; app-free mock-only passes **5/5** and native **19/19**. Compatibility core coverage is **26 cases / 522 assertions**. Eight public Debug Vulkan scenarios pass with validation enabled and no errors; Release validation is disabled. Four schemas, 48 public documents and ten negative mutations pass QA. Local CI entry, Release baseline comparison, F11 panels, summary export and cancellation were exercised. Cloud CI was not dispatched.

Selected fixture source-ID precision/recall is 1.0 and maximum bound-position/camera-position error is 0; these are controlled source-reference checks, not independent retail classification. Portable save states, arbitrary retail reconstruction and long-run/isolated-overhead claims remain unsupported or unverified. No new console or distributed runtime dependency was added. [Full inventory, evidence, measurements and limits](docs/Milestone13Verification.md).

## Milestone 12 verified on November 18, 2026

Version **0.12.0** adds F10 reconstruction and asset authoring: evidence-preserving sprite grouping/tracking, qualified geometry clustering, persistent graphics signatures/assets, explainable matching, reviewed tile classification/procedural packs, authorized static/mesh-pose directional sprite baking and validated profile export/reload. Review/lock/reject/undo and bounded cancelable jobs preserve original emulator gameplay/collision authority. Existing console modes and F9 tools remain available.

Combined Debug and Release each pass **31/31 tests**; mock-only app-free passes **4/4** and native app-free **13/13**. Debug Vulkan validation reports no errors. New reconstruction core coverage is 21 cases / 2,944 assertions; six schemas/examples and twelve negative mutations also pass. All four real Vulkan workflows pass: NES 2D reconstruction, Master System pack reuse, N64 roaming sprites and metadata-assisted PS1 roaming sprites.

Native acceptance recovers 2/2 controlled composites with zero extra composite proposals, checks both tile categories, aligns generated floor/deck within 0.001 world units and preserves actual landing/scrolling. N64/PS1 retain environment pixels, original X/Y/Z motion and camera-driven directions, grounding, depth occlusion and full-main-RAM/frame continuity around export. PS1's six unqualified capture frames correctly preserve native video. These are original-fixture results rather than arbitrary-game compatibility claims.

Measured Release medians on the bounded benchmark: grouping 0.178 ms, clustering 0.069 ms, matching 0.083 ms and cached module update 0.064 ms. Actual 48-pixel three-clip directional bakes take about 4.7â€“4.9 ms. Runtime dependencies/licenses remain unchanged; new code and demonstration assets are MIT. Skeletal/glTF animation, arbitrary retail recovery and per-object particle evaluators remain unsupported.

[Full inventory, algorithms, tests, measurements, accuracy scope, limits and Milestone 13 priorities](docs/Milestone12Verification.md) / [F10 guide](docs/ReconstructionWorkspace.md) / [Original examples](examples/reconstruction/README.md).


## Milestone 11 verified on November 18, 2026

Version **0.11.0** adds the offline F9 game-analysis/profile-authoring workspace: typed incremental memory discovery, labeled controller experiments and evidence scoring, held-out numeric validation, bounded pointers/arrays, lifecycle tracking, graphics associations/composites, animation timelines/rules, recording/replay, local interchange and exact-ROM declarative game decoders. No emulator system or emulator-internal hook was added; all prior functionality remains available.

The primary real NES Vulkan acceptance discovers X/Y before consulting the known map, checks later OAM/scroll alignment, identifies the enemy and its graphics, authors animation/assets, exports/reloads valid JSON and activates replacements. The emulator frame and complete RAM remain unchanged during activation, and subsequent controller input still moves the original emulated player. The reusable post-discovery JSON is in [examples/analysis](examples/analysis/README.md).

Final combined Debug and Release builds each pass **23/23 CTest entries**; the mock-only app-free build passes **3/3**, and the native app-free build **9/9**. Sixteen combined entries are GPU-labeled. Debug Vulkan validation reports no errors; Release application validation is disabled. The core analysis executable passes 22 cases / 238 assertions in the ordinary matrix. The actual RAM Discovery Studio schema/model round-trip test passes **1/1**, using its existing external .NET 10 runtime.

Blind movement experiments retain the independently checked coordinate on all eight current families. Survivors: NES 2, SMS 2, Genesis/SNES/GBA/GB 1 each, PS1 25, N64 3,252. N64's checked X ranks 74th, so the tools retain ambiguity. Camera-only experiments are also ambiguous; reviewed declarative camera error against independent native observations is 0 for N64 and about 0.044 world units for PS1. The latter remains metadata-assisted. Real NES cold-load replay matches all 96 saved memory/video outputs; soft-reset startup video previously diverged and is not promised deterministic.

No new runtime dependency/license pin changed. Studio remains separate GPLv3 code; no implementation/fixture was linked or copied into the distributed MIT renderer. Structured Studio conversion, arbitrary retail-game recovery, portable save-state replay and automatic unfamiliar-game tile reconstruction remain unsupported. The original framebuffer is always available. Resource/path/JSON limits and exception-safe profile rollback are enforced.

[Full implementation/file inventory, algorithms, measurements, tests, limitations and Milestone 12 recommendations](docs/Milestone11Verification.md) / [Authoring guide](docs/ProfileAuthoring.md) / [Architecture](docs/GameAnalysisArchitecture.md).

## Milestone 10 verified on November 18, 2026

Version **0.10.0** executes the original PS1 homebrew in real ares, captures GPU/GTE/VRAM/DMA observations, verifies a metadata-assisted world/camera, and presents the same gameplay through the existing Vulkan geometry, modern-mesh, directional-sprite and hybrid pipeline. The original framebuffer remains available. A separate world submission-order profile disables depth and material reordering; normal world profiles use modern Z. All prior console integrations remain functional.

The ares revision remains **v148 / `0aafd85789215e84e1e43415c07d4c88461b7899`**. PS1 uses the upstream software GPU and a verified original reset-to-PS-X-EXE-loader mechanism. There is no Sony BIOS or proprietary SDK requirement. PSn00bSDK **v0.24 / `06e65bea3a778b2dae5af77a7935ae3868ddd4d3`** was pinned/audited but is not imported. The actual original freestanding game builds with pinned Zig 0.14.1 MIPS-I plus LLVM 20.1.8 LLD/objcopy/nm. Its **14,336-byte** EXE SHA-256 is **`60f61148ffd9a13fb40611509e50035348af0d4e06a02617a97a03ca7cc459dd`**. Ordinary builds verify that digest and entry/BSS layout. Compiler-generated unsupported TEQ division checks were identified and disabled; CTC2 uses explicit standard instruction words. Actual boot and GTE results validate this controlled toolchain.

The game owns movement, jump/gravity, walls/platform collision, two moving enemy types, combat/health/death, pickup, respawn and camera controls. All fourteen digital buttons were verified through actual serial JOY packets. Ten objects, 80 world RTPS transforms and an additional independent RTPT operation are observed per ordinary game frame. GPU records preserve complete flat/Gouraud triangles, textured triangles/quads, fills, rectangles/sprites, lines, colors/UVs, draw state, source order and actual linked-list DMA tags. Raw coordinates remain screen space. World association uses the exact game contract and checks real GTE input/output; normals are inferred and camera/object provenance is explicitly metadata-assisted. Recovered-camera projection error on checked initial interior vertices is **1.55887 native pixels**, below the 2.2-pixel test bound.

VRAM conversion supports direct RGB555, 4-bit and 8-bit CLUT textures, zero transparency, texture windows and palette changes. Late overlapping texel/CLUT writes, framebuffer feedback, reserved depth and unsupported transfer reconstruction are reported. Modern rendering does not claim exact PS1 edge/mask/blend arithmetic or affine interpolation. The native framebuffer is the reference for those features and for separate screen-only fixtures.

| Final validation | Result |
| --- | --- |
| Complete combined Debug suite against reproduced SDK | **19/19** CTest entries |
| Complete combined Release suite against reproduced SDK | **19/19** |
| Final focused PS1 native/Vulkan after display and inspector guards | **2/2 in both configurations** |
| PS1 native suite | **8 cases, 1,500 assertions**, including all digital buttons, true display-disable transitions, gameplay, camera, textures, malformed capture and unknown-hash fallback |
| Combined graphics-free Release, CPU-only entries | **5/5**, including real PS1; Vulkan-dependent N64 test separately labeled GPU |
| Mock-only graphics-free Release | **2/2** |
| Fresh SDK from three hash-verified archives | All retained cores, PS1/m68hc05, N64/paraLLEl-RDP, assembler/linker tools and notices built |
| Vulkan | Khronos validation and synchronization validation enabled on RTX 5080; **zero validation errors** |

The full suites passed after the fresh SDK and stale-frame/blank-capture safeguard. The final two PS1 lifecycle/input additions and inspector labels were then rebuilt and checked in both configurations with focused tests. Source-frame checks prevent stale replacement scenes, and blank displays invalidate previous graphics observations. The fresh-SDK run also exposed a parallel packaging race between targets copying a changed DLL to the same output directory; those shared copies are now serialized. The library contains **65 version-one profiles** across nine system and eight game profiles.

### Measured performance

Three Release unpaced 80-frame PS1 hybrid smokes at 1152Ãƒâ€”720 on the i7-13700KF / RTX 5080, with UI excluded, produced these medians in milliseconds per frame. Core time excludes separately measured capture/copy callbacks; texture conversion is included in extraction, rather than an additional total.

| Phase | ms/frame |
| --- | ---: |
| PS1 core execution | 4.67398 |
| Owned snapshots | 0.202763 |
| Native RGBA copy | 0.056389 |
| GPU words/primitive/DMA observer | 0.004993 |
| GTE register observer | 0.017788 |
| VRAM/frame seal | 0.074206 |
| Graphics extraction | 0.364878 |
| Texture conversion, within extraction | 0.016886 |
| Semantic decode | 0.011964 |
| Scene preparation | 0.449001 |
| Render CPU wall time, including driver/presentation calls | 2.75054 |
| GPU timestamp interval | 0.080825 |

Median run endpoints were 8.4373Ã¢â‚¬â€œ9.9712 ms CPU frame time. Median peak working set was **331,481,088 bytes (316.125 MiB)** and peak private commit **555,151,360 bytes (529.434 MiB)**. Application render targets reported **19,660,800 bytes (18.75 MiB)**. These are small controlled workloads and process-memory samples, not a total GPU VRAM measurement. PS1 uses software rasterization; no second native Vulkan context is created for it.

Three paired 84-step capture comparisons preserved full RAM, framebuffer, audio and input timelines exactly. Measured overhead ranged **1.09%Ã¢â‚¬â€œ3.14%**, median paired percentage **1.92%** (on/off totals: 428.364/420.287, 428.694/424.090 and 440.334/426.946 ms). This is a local noisy measurement, not a zero-overhead claim. `tools/benchmark_ps1.py` writes per-run logs and a JSON report; `tests/Ps1.cpp` measures the paired steps independently.

### Files and scope

- Native/build: `adapters/ares/NativePs1.cpp`, `MrrPs1Hooks.hpp`, and changes to `AresBridge.{h,cpp}`, `NativeHost.hpp`, `AresAdapter.cpp`, `cmake/AresNative/CMakeLists.txt`, `cmake/Ares.cmake` and root `CMakeLists.txt`.
- Original game/tooling: `homebrew/ps1-demo/{start.S,executable.ld,demo.c,hardware.h,graphics.h}`, `homebrew/build_ps1_demo.py`, `tools/generate_ps1_profiles.py` and `tools/benchmark_ps1.py`.
- Shared/application code: `Ps1Graphics.hpp`, `Ps1Graphics.cpp`, `Ps1DemoDecoder.cpp`; emulator/input/format/cost interfaces; `Graphics3D.hpp`, `Scene.hpp`, `GeometryPresentation.cpp`, `VulkanAdvanced.cpp`, `ConsoleSession.cpp` and `ConsoleDebugUi.cpp`.
- Profiles/tests: PS1 system/game/six visuals, compatibility registry, `tests/Ps1.cpp` and updated `tests/Profiles.cpp`.
- Documentation: README, this status, the PS1 investigation/integration/GPU/GTE/VRAM/primitive/camera/homebrew/replacement/debugging guides, shared 3D architecture, compatibility, build, dependency/license documents and the historical M9 investigation cross-reference.

No remaining blocker exists for the scoped original demo. This is not arbitrary commercial PS1 remastering: retail/CD/BIOS-service boot, DualShock analog mode, memory cards/save states, skeletal reconstruction, generic model/view separation, exact modern PS1 raster/blend fidelity and framebuffer feedback are unavailable or unverified. Source free-camera views can expose missing culled faces. Audio is connected but silent, and ares's PS1 refresh hint is rounded to 60 Hz. Existing license notices remain required; no SDK or proprietary runtime content was added.

Milestone 11 priorities are execution-time texture/version tracking and dirty-region caching, broader original GTE/primitive/clip fixtures, improved source-order/affine/blend fidelity, persistent dynamic mesh buffers, richer original character animation, and performance/compatibility checks on more GPUs. Additional console integrations are not part of this milestone. [Integration](docs/PS1Integration.md) Ã‚Â· [Shared architecture](docs/Shared3DGraphicsArchitecture.md) Ã‚Â· [Controls/fixtures](docs/PS1HomebrewDemo.md) Ã‚Â· [Licenses](docs/DependencyAudit.md)

## Milestone 9 verified on November 18, 2026

The Milestone 8 baseline passed 15/15 tests in Debug and Release before changes. Milestone 9 adds real ares N64 execution, an original legal bare-metal 3D game, minimal RSP DMA/RDP enqueue/VI observation hooks, copied frame-associated graphics packets, a pluggable microcode decoder interface, source geometry/texture/camera reconstruction, and shared Vulkan mesh/sprite replacement. CPU projection in the ROM and its original RSP dispatcher are documented explicitly; this is not a F3DEX decoder or commercial-ROM compatibility claim.

The game executes analog movement, jump/landing, level collision, two enemy patrols, damage/melee/death/respawn, pickup and camera changes. Native RDP output has depth testing, RGB5551 color buffers, six-plane clipping and a rotating RGBA16-textured prop. The independent telemetry window and captured graphics must agree before semantic replacements are enabled. Source geometry is rendered before registry mapping; explicit IDs suppress only corresponding player/enemy meshes. Shared source buffers and content-addressed textures are cached. Modern themes reuse Milestone 8 lighting, shadows, HDR and effects.

The Console UI supports original/replacement/comparison, original/profile/free/orbit cameras, source capture diagnostics, wireframe/normals/axes/bounds/frustum, selected triangles, primitive offsets, existing memory watches and shared profile save-copy authoring. A dedicated geometry-normal profile supplements the four primary presentations. Material-only and authored classification overrides save through the existing transactional editor. Versioned game-profile metadata records the expected graphics decoder and IMEM digest. Unsupported microcode, malformed captures, unrecognized required RDP/texture state and buffer overflow reject world reconstruction and retain native output. The source API never exposes cross-renderer Vulkan handles.

| Final build | Result |
| --- | --- |
| Combined SameBoy/ares/N64 Windows x64 Debug | 17/17 CTest entries |
| Combined SameBoy/ares/N64 Windows x64 Release | 17/17 |
| Combined graphics-free Release, existing consoles | 4/4 |
| Mock-only graphics-free Release | 2/2 |
| Fresh ares SDK from hash-verified archives | Built all retained cores, native N64/paraLLEl-RDP, tools and notices |

The N64 tests execute the ROM, verify projection (maximum 1.26 pixels for tested unclipped interior native vertices, limit 2 pixels), reset/pause/step/memory bounds, analog movement/camera/jump, platform landing, pickup and enemy combat. Malformed capture tests reject reconstruction. An altered, unexecuted RSP padding word proves unknown-image fallback with identical native video. Capture enabled/disabled runs preserve telemetry and native pixels. Vulkan tests render the four primary profiles plus the debug view, assert visual switching leaves telemetry unchanged, and run moving scenes with validation enabled. After the final inspector/texture-preview layout changes, the focused N64 Vulkan test passed again in both configurations, including three actual UI frames and a diagnostic readback.

The shipped system infrastructure is level 2 within its explicit direct-boot scope; only the exact original game is level 5. Audio routing exists but this fixture is silent. Cartridge saves/save-state import/export, generic TMEM/CI/IA/I/YUV decoding, skeletal animation, retail boot and F3D/F3DEX/custom microcode decoding are not implemented. At Milestone 9 completion, PS1 had a source investigation only; the implemented M10 scope is recorded above. PS2 and new ray-tracing work remained outside M9. [N64 scope](docs/N64Integration.md) Ã‚Â· [Performance](docs/PerformanceProfiling.md) Ã‚Â· [Licensing](docs/DependencyAudit.md)

## Milestone 8 verified on November 18, 2026

The starting Milestone 7 application passed 14/14 CTest entries in Debug and Release. Virtual-controller tests required SDL background joystick events in this desktop session. The test environment now enables those events explicitly.

Milestone 8 adds an opt-in multipass forward renderer. It shares the existing scene, asset, camera and emulator interfaces. The shader path supports metallic-roughness GGX/Smith/Schlick materials, linear data maps, directional/point/spot lights, directional and spot depth maps, three sprite shadow choices, HDR composition, exposure, filmic and Reinhard tone mapping, bloom, grading, distance fog, environment reflections and initial screen-space reflections. Graphics presets and profile fields control the implementation. Existing themes retain their established presentation. [Rendering architecture](docs/RenderingArchitecture.md) Ã‚Â· [Profile precedence](docs/GraphicsPresets.md)

### Implemented rendering and demonstrations

- Materials include metallic, roughness, AO multiplier, normal scale, emissive color/intensity, opaque/mask/blend alpha, double-sided shading and UV scale/offset. Albedo and emission maps use sRGB. Normal and ORM maps use linear formats. A scoped glTF 2.0 reader imports one static triangle primitive, bounded external buffer views and supported material factors. The original barricade glTF and material maps reproduce byte-for-byte from the generator. [Material scope and provenance](docs/PBRMaterials.md)
- One directional light can use two nested orthographic shadow ranges and one spotlight can use a perspective shadow tile. Resolution, depth bias, normal bias and distance are configurable. Bounds culling applies to the scene and each light. Sprites can use contact, alpha-silhouette billboard or hidden box/crystal proxy shadows. World sprites support unlit, ambient, directional and emissive styles. [Shadow scope](docs/ShadowRendering.md) Ã‚Â· [Sprite styles](docs/SpriteLighting.md)
- Advanced targets use RGBA16F scene color and normal/roughness, sampled depth, a shadow atlas and two half-resolution bloom images. Render-pass dependencies, frame fences and explicit texture barriers govern reuse. Blended meshes and sprites share object-depth sorting. Original video and UI are composited after replacement tone mapping. [HDR and color](docs/HDRAndPostProcessing.md)
- A bounded CPU particle system samples eight effect presets. Decoded event IDs deduplicate one-shot bursts. Pause, reset and replay follow snapshot time. The material showroom uses a separate visual clock. [Particles](docs/ParticleSystem.md)
- Launch the original material showroom with `--graphics-demo`. The playable arena has `arena-modern-hybrid` and `arena-modern-mesh` themes. Live NES Signal Yard has `signal-yard-modern`, including original/replacement comparison. The Graphics panel exposes GPU support, quality, lights, materials, fog, shadows, exposure, grading, reflections, particle budgets and real diagnostic views. Validated user settings save independently of game profiles. Advanced shader reload stages replacements and retains the old pipelines when a malformed shader is rejected. [Controls and shader workflow](docs/RendererDebugging.md)

### Builds and tests actually executed

| Configuration | CTest result |
| --- | --- |
| Combined SameBoy/ares Windows x64 Debug | 15/15 |
| Combined SameBoy/ares Windows x64 Release | 15/15 |
| Combined graphics-free Release | 4/4 |
| Mock-only graphics-free Release | 2/2 |

The foundation suite passed 41 cases and 42,807 assertions. SameBoy passed six cases and 4,044 assertions. ares passed 12 cases and 5,011 assertions. All 11 Debug GPU tests used Khronos validation with synchronization checking and reported zero errors. The final builds completed without project compiler warnings.

Readback tests compare PBR factors, light combinations, shadow enablement, sprite lighting, billboard/contact/proxy choices, exposure, bloom, grading, fog, normal maps, transparency, reflection paths, legacy fallback, low-resolution targets and all four presets. Resize and successful/failed shader reload are exercised. The advanced arena themes reuse real scene objects. The modern NES theme preserves the frame number and all 36 committed telemetry bytes across rendering and split comparison. Existing mock and six console-family regression paths passed.

### Measured Release performance

Verification used Windows x64, an Intel Core i7-13700KF and NVIDIA GeForce RTX 5080. Benchmarks run at the 1152Ãƒâ€”720 initial window size with 1024-pixel shadow tiles. The following are 16-frame GPU means in milliseconds. Bloom is disabled for the six isolated benchmark variants. The reflection variant enables screen-space reflections. Forward direct lighting is included in geometry intervals.

| Workload | GPU frame | Shadow | Opaque and lighting | Transparent | Post |
| --- | ---: | ---: | ---: | ---: | ---: |
| Basic environment | 0.069 | 0.005 | 0.028 | 0.003 | 0.027 |
| Multiple lights | 0.064 | 0.005 | 0.038 | 0.004 | 0.011 |
| Shadow casters | 0.084 | 0.017 | 0.046 | 0.004 | 0.011 |
| 128 sprite characters | 0.092 | 0.021 | 0.049 | 0.004 | 0.011 |
| Particle effects | 0.088 | 0.018 | 0.045 | 0.006 | 0.011 |
| Reflections | 0.114 | 0.017 | 0.045 | 0.004 | 0.043 |

The bloom-enabled showroom sample measured 0.176 ms total GPU time and 0.014 ms CPU preparation. Its reported target allocation requirements were 33,816,576 bytes. Spawning and sampling the 512-particle benchmark took 0.058 ms CPU time. GPU intervals exclude present waits and emulator CPU work. These are small controlled workloads on this machine. [Timing definitions](docs/PerformanceProfiling.md)

### Files added and modified

Added the graphics, particle and glTF public interfaces and core implementations, `VulkanAdvanced.cpp`, the shared advanced/shadow/post shader family, the material showroom and GPU benchmark, `tests/Graphics.cpp`, the procedural material generator, original normal/ORM/environment maps and glTF fixture, three modern visual profiles and thirteen rendering guides.

Updated the scene, material, sprite and renderer interfaces, Vulkan device/capability setup, image allocation reporting, pipeline cache, shader build/copy rules, profile schema/parser/runtime/presentation, arena and console scene reset, main application entry points, profile/emulator GPU tests, README, building instructions and license/dependency inventories. [Renderer implementation](src/rendering/VulkanAdvanced.cpp) Ã‚Â· [Graphics tests](tests/Graphics.cpp) Ã‚Â· [GPU tests](src/application/GraphicsDemo.cpp) Ã‚Â· [Sample themes](profiles/visuals)

### Scope and remaining work

Hardware acceleration-structure, ray-query, ray-pipeline, buffer-address and deferred-host-operations support was detected on the test GPU. The renderer has raster fallback and exposes `rayTracingEnabled=false`. Acceleration-structure builds and ray-traced shadows/reflections remain unimplemented. Other open work includes point-light cubemap shadows, stabilized frustum-split cascades, prefiltered environment IBL, richer glTF image/scene import, HDR10 output, MSAA, volumetric fog and GPU particle simulation. Screen-space reflections and approximate sprite-plane lighting have the limits documented in their guides.

No runtime dependency was added. The project MIT license and pinned emulator/toolchain dependencies remain in force. New sample art and code are original MIT content. [Dependency audit](docs/DependencyAudit.md) Ã‚Â· [Licensing](docs/Licensing.md)

For Milestone 9, prioritize a controlled Vulkan ray-query shadow implementation with a tested raster fallback, followed by fuller glTF assets and prefiltered environment lighting. Extend performance coverage to larger scenes and additional GPU vendors.

## Milestone 7 verified on November 18, 2026

The combined Milestone 6 baseline passed all ten CTest entries in Debug and Release before changes. Milestone 7 preserves ares v148 and SameBoy v1.0.5. The shared ares platform now boots Master System and Mark III, Genesis and Mega Drive, SNES and Super Famicom, and the scoped Game Boy Advance cartridge format in addition to the existing NES models. [Architecture](docs/MultiSystemArchitecture.md) Ã‚Â· [Compatibility registry](profiles/compatibility.json)

| System | Read-only snapshot regions | Verified display data |
| --- | --- | --- |
| Master System | Work RAM, VRAM, CRAM, sprite table, VDP state | Mode 4 planar tiles, name table, palette, sprite slots, priority, flips and scroll |
| Genesis | Work RAM, VRAM, CRAM, VSRAM, sprite table, VDP state | Mode 5 Plane A/B, Window configuration, distinct plane offsets, packed patterns and linked sprites |
| SNES | WRAM, VRAM, CGRAM, both OAM tables, PPU state | Mode 1 planar backgrounds and objects, plus a controlled Mode 7 matrix, indexed map and native raster |
| GBA | EWRAM, IWRAM, VRAM, palette RAM, OAM, display state | Mode 1 text and affine backgrounds, affine OBJ, and Mode 3 bitmap and native raster |

The original Signal Relay ROM builds boot through each real core. All four decode stable actor IDs, player position and velocity, facing, animation, health, grounded state, enemy motion, level, camera, collectible visibility and a sequenced pickup. The same 64-step replay reached player (154,133), scroll X=58 and one pickup on all four consoles. Master System finished at host/ROM tick 68/65, Genesis at 67/64, SNES at 66/65 and GBA at 66/64. Each repeated cold replay matched its committed byte block. Independent build trees produced identical SHA-256 digests for all four ports, the SNES Mode 7 diagnostic, Signal Yard and Sky Dock. [Homebrew memory maps and replay](docs/HomebrewTesting.md)

Every Signal Relay profile shipped with enhanced 2D, hybrid 2.5D and full 3D themes. The readback tests exercised native/replacement/split video, platform and actor alignment, theme switching across unchanged emulator state, keyboard remapping, virtual gamepad input and original-video fallback. The Vulkan session visited all five ares core families and SameBoy. The fixed-step tests agreed at simulated 5 and 125 render updates per second. Paused stepping, reset, bounds, invalid cartridge rejection and repeated unload/load are covered by the native suites.

The combined Windows x64 build passed 14/14 CTest entries in each of Debug and Release. The ares-only Release build passed 12/12. The four graphics-free combined tests and both mock-only tests passed. All ten Debug GPU tests ran with Khronos validation on the NVIDIA GeForce RTX 5080 and reported zero validation errors. Release doctest counts were 33 foundation cases with 42,720 assertions, six SameBoy cases with 4,044 assertions and 12 ares cases with 5,011 assertions.

### Release performance

Mean milliseconds per rendered frame over each 64-frame Vulkan smoke replay. Render wall time includes presentation waits. Audio measures the native capture callback. Desktop playback is disabled in smoke runs.

| System | Native core | Snapshot | RGBA | Audio | Graphics extraction | Semantic decode | World | Asset mapping | Vulkan wall |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Master System | 1.611 | 0.025 | 0.033 | 0.013 | 0.016 | 0.010 | 0.055 | 0.021 | 6.937 |
| Genesis | 4.089 | 0.155 | 0.057 | 0.027 | 0.068 | 0.017 | 0.075 | 0.021 | 4.392 |
| SNES | 4.549 | 0.228 | 0.043 | 0.010 | 0.127 | 0.018 | 0.081 | 0.023 | 3.859 |
| GBA | 4.696 | 0.431 | 0.025 | 0.013 | 0.042 | 0.010 | 0.077 | 0.020 | 3.640 |

### Implementation files

- [Shared ares bridge and native console modules](adapters/ares), [native target](cmake/AresNative/CMakeLists.txt), [application build integration](cmake/Ares.cmake), and [Windows SDK builder](tools/build_ares.ps1).
- [Graphics observations and capability types](include/ModernRetro3dRenderer/GraphicsExtraction.hpp), [ares extractors](src/emulation/AresGraphics.cpp), [Signal Relay decoder](src/emulation/RelayDecoder.cpp), [layer-aware scene updates](src/profiles/ProfilePresentation.cpp), [console controls and capture](src/application/ConsoleSession.cpp), and [memory, graphics and alignment panels](src/application/ConsoleDebugUi.cpp).
- [Original ROM sources and tile generator](homebrew), [system profiles](profiles/systems), [game profiles](profiles/games), [visual themes](profiles/visuals), [native integration tests](tests/Relay.cpp), and [profile validation tests](tests/Profiles.cpp).

The native package preserves the pinned ISC, BSD and MIT notices. Sega ROMs use WLA-DX v10.7 as a build tool. SNES uses cc65 and GBA uses LLVM. The original GBA bootstrap covers bare-metal programs in the tested family. The original SNES SPC idle program yields a silent demo. Audio capture was checked in software for the other ports. Physical controllers and speaker playback were outside this verification. [Toolchain and firmware audit](docs/DependencyAudit.md) Ã‚Â· [Redistribution](docs/Licensing.md)

Remaining scope includes raster event capture, Mode 7 and GBA affine or bitmap replacement composition, verified GBA Modes 4/5, and ares save persistence. Controller changes are session-local. For Milestone 8, prioritize reproducible input replay files and versioned storage, followed by controlled raster-effect fixtures and more efficient read-only snapshot capture.

## Milestone 6 verified on November 18, 2026

- The SameBoy-enabled Milestone 5 baseline passed all eight CTest entries before changes. The combined Windows x64 Debug and Release builds each passed all ten entries, including six Vulkan tests. The graphics-free combined build passed all four entries, the ares-only Release build passed all eight, and the graphics-free mock build passed both entries. The foundation suite passed 32 cases and 42,608 assertions. SameBoy passed six cases and 4,044 assertions. The ares suite passed five cases and 1,259 assertions.
- Integrated ares v148 at `0aafd85789215e84e1e43415c07d4c88461b7899` as a private in-process C ABI DLL. It initializes NTSC-U, NTSC-J and PAL, executes mapper 0 cartridges, polls a port-one gamepad, captures 256Ãƒâ€”240 RGBA8 and 48 kHz APU output, and pairs each image with a read-only snapshot of CPU RAM, CIRAM, CHR ROM, CGRAM, OAM, PPU latches and cartridge wiring. Tests verified pause, single-step, reset, unload, frame consistency and the reported rates of 60.0985 Hz for both NTSC variants and 50.0070 Hz for PAL. [Native host and build scope](docs/AresAdapter.md) Ã‚Â· [Licenses and components](docs/DependencyAudit.md)
- The original 40,976-byte Signal Yard ROM matched byte-for-byte across independent build trees. Its SHA-256 is `9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421`. Builds verified the telemetry start, commit and end symbols. Two cold native replays matched at host frame 68 and ROM tick 65 with player (154,189), enemy X=207, scroll X=34 and one crystal pickup. The replay exercised locomotion, jump, gravity, deck collision and event decoding. [Exact telemetry and inputs](docs/NESHomebrewDemo.md)
- Vulkan readback on an NVIDIA GeForce RTX 5080 verified native pixels, original/replacement/split views, all three Signal Yard themes and ground/deck alignment. Live theme changes preserved the core frame counter and the entire committed telemetry block. SDL keyboard and virtual gamepad tests moved the original game. An unknown but supported NROM image used framebuffer-only mode. The combined build switched ares Ã¢â€ â€™ SameBoy Ã¢â€ â€™ ares without restarting the app and rendered both native resolutions. Debug used Khronos synchronization validation and reported zero validation errors. A live desktop check exercised pause, original/split switching, and opening the PPU inspector and pattern table.
- Across 64 Release smoke frames, mean wall time per frame was 2.93 ms for native emulation, 0.005 ms for memory capture and handoff, 0.028 ms for RGBA conversion, 0.013 ms for core audio delivery, 0.011 ms for decoding, 0.029 ms for world reconstruction, 0.019 ms for asset mapping and animation selection, and 5.69 ms for rendering including present waits. Measurements are from the verification machine. The smoke uses core audio capture with desktop playback disabled.

### Implementation files

- [ares adapter and C ABI](adapters/ares), [native target](cmake/AresNative/CMakeLists.txt), [app build integration](cmake/Ares.cmake), [pinned bootstrap](tools/build_ares.ps1), [ROM assembly and linker configuration](homebrew/nes-demo), and [ROM verification](cmake/VerifyNesHomebrew.cmake).
- [Cartridge session, common hashing, and NES graphics and game decoding](src/emulation), their [public interfaces](include/ModernRetro3dRenderer), [shared console loop](src/application/ConsoleSession.cpp) and [debug UI](src/application/ConsoleDebugUi.cpp). The adapters reuse the Vulkan mesh, sprite and framebuffer passes.
- [Three system profiles](profiles/systems), [exact Signal Yard game profile](profiles/games/signal-yard.json), [three replacement themes](profiles/visuals), [headless ares tests](tests/Ares.cpp), shared profile catalog tests, build guides, architecture and license notices.

The Windows x64 host exposes legacy iNES NROM with CHR ROM and one standard gamepad. Semantic replacement is verified for the packaged Signal Yard hash on NTSC-U. PAL, Famicom and unknown supported images use original video and inspection. Save states, additional mapper and cartridge RAM support, physical controllers and speaker output remain open or unverified. Priorities for Milestone 7 are reproducible replay files, versioned save-state support, and CHR-RAM and mapper coverage with independently verified open homebrew. [NES support details](docs/NESIntegration.md)

## Milestone 5 verified on November 17, 2026

- The Milestone 4 baseline passed all six CTest entries before changes. The final Windows x64 Debug and Release builds each passed all eight entries, including five Vulkan tests. A separate graphics-free build with SameBoy passed all three entries. The graphics-free mock-only build passed both entries.
- The foundational suite passed 32 cases and 42,587 assertions. The SameBoy suite passed six cases and 4,044 assertions covering native boot, ROM validation, pause, single-step, reset, repeated load, exact hash matching, malformed telemetry, DMG and CGB banked snapshots, battery-buffer round trip, ROM gameplay, and synchronized replay.
- The upstream SameBoy v1.0.5 native DLL and both open boot ROMs built twice from the pinned source. Two independent application build trees produced the same original 32 KiB Sky Dock ROM and verified the telemetry addresses in the linker symbols. [Build details](docs/SameBoyAdapter.md) Ã‚Â· [ROM provenance and layout](docs/HomebrewTestROM.md)
- The running app showed the original image beside enhanced 2D and then switched to the full 3D theme. The memory inspector displayed a frame-associated snapshot. Vulkan readback confirmed source pixel orientation and values, all three rendered themes, aligned ground and deck heights, keyboard and virtual SDL gamepad input, and original-video fallback for an unknown ROM. The replay compared two independent SameBoy instances with identical controls across theme changes. Source pixels, actor motion, visibility, collection and events matched, including the stomp.
- The GeForce RTX 5080 passed Debug GPU tests with Khronos synchronization validation and no errors. Tests disabled implicit overlays. Across 54 Release smoke frames, mean times were 0.57 ms for emulation and capture, 0.009 ms for decode, 0.014 ms for scene composition, and 8.41 ms for render wall time including presentation waits.

### Implementation files

- Added the [SameBoy adapter and native C bridge](adapters/sameboy), [common decoder interface](include/ModernRetro3dRenderer/GameStateDecoder.hpp), [Sky Dock decoder](src/emulation/HomebrewDecoder.cpp), [RGBDS source](homebrew/gb-demo), [native build tooling](tools/build_sameboy.ps1), and [headless SameBoy tests](tests/SameBoy.cpp).
- Added the Game Boy session and Vulkan smoke test, now in the [shared console session](src/application/ConsoleSession.cpp), the [memory, graphics and alignment panel](src/application/ConsoleDebugUi.cpp), Game Boy system and game definitions, three Sky Dock themes, and two original replacement models under [profiles](profiles). Extended the emulator interface, profile compatibility, scene tile caching, and Vulkan source texture updates.
- Updated build commands, rendering modes, adapter and snapshot documentation, and the [dependency audit](docs/DependencyAudit.md). The package preserves the SameBoy Expat notice and uses build-only Clang, RGBDS, GNU Make, Git Bash and cppp.

For Game Boy, the semantic decoder matches the exact Sky Dock ROM revision. Compatible unmatched games use the native framebuffer. Cartridge battery data supports byte-buffer import and export. Automatic save files, save states, physical controller and device playback verification, other host platforms, and stock physical Game Boy boot remain open. [Roadmap](docs/DevelopmentRoadmap.md)

## Milestone 4 verified on November 17, 2026

- Windows x64 Debug and Release each passed **all six CTest entries**, including four windowed Vulkan tests. The separate graphics-free build passed both CTest entries. The headless suite passed **32 cases and 42,569 assertions**.
- The profile validator accepted the two system profiles, two game profiles and seven visual profiles. Tests exercised malformed JSON, unknown fields, versions, incompatible references, duplicate mappings, precedence, unsupported source keys, local asset bounds, all five fallbacks, and saved overrides.
- A 210-frame arena replay switched among all three themes, reloaded one, and rejected an activation while comparing snapshots to an independent run. Object poses, velocities, health, AI, attacks, projectiles, events, collection, gates, terrain and checkpoints matched.
- Vulkan framebuffer comparisons on the RTX 5080 verified directional sprite replacement, changed pixels from the external barricade geometry and sampled wall materials, and a background layer. The Vulkan profile test also confirmed GPU handle reuse on reload and preservation after a failed activation. A simulated partial GPU allocation failure exercised cleanup and rollback. Debug used Khronos validation with synchronization validation enabled and reported zero errors in the test suite. Tests disabled implicit layers on this host because the installed ReShade layer failed to initialize.
- The running arena's theme selector, inspector, reload and save-copy controls were exercised on the desktop. The headless validator accepted the UI-saved file. Automated tests also verified copy saves with background and instance edits.

### Implementation files

- [Profile schemas and sample library](profiles), [profile, presentation and runtime interfaces](include/ModernRetro3dRenderer), [validation, replacement resolution and staging](src/profiles), [theme UI](src/application/ProfileUi.cpp), [headless profile tests](tests/Profiles.cpp), and [Vulkan profile test](src/application/ProfileGpuTest.cpp).
- Updated [application integration](src/application/Main.cpp), [arena and platformer presentation](src/scene), [Vulkan mesh and texture paths](src/rendering), [scene shaders](shaders), CMake, and the [profile authoring guide](docs/ProfileFormat.md). The new mesh and texture are original MIT-licensed project assets. Profile parsing reuses the existing MIT-licensed JSON dependency. [Dependency audit](docs/DependencyAudit.md)

Reload is manual with change detection. The asset formats cover uncompressed RGBA8, atlas JSON and static indexed mesh JSON. Skeletal animation, model importers, automatic reload, palette remapping, and real decoder extraction remain outside this milestone. The next milestone is SameBoy lifecycle, input, and framebuffer validation using original or license-compatible homebrew, followed by verified game-specific decoder keys. [Roadmap](docs/DevelopmentRoadmap.md)

## Milestone 3 verified on November 17, 2026

- Built Windows x64 Debug and Release with MSVC 19.44, CMake 4.4.4 and Ninja Multi-Config. Both configurations passed all four CTest entries. The graphics-free Ninja developer workflow passed independently.
- The headless suite passed **24 cases and 21,832 assertions**. It tests normalized diagonal movement, running, jumping, gravity, wall and platform collision, all three enemy archetypes, melee and projectile hits, obstruction, damage, health pickup, checkpoint respawn, gate collision, reset, immutable snapshots, event uniqueness, and deterministic replay. A second replay changes cameras and character representations, compares gameplay against a separate backend, and checks events from a skipped draw.
- The windowed arena test presented **146 frames** on an RTX 5080 with driver 616.56. It verified keyboard movement, jump, projectile and melee input, collection, all camera modes, sprite direction changes, sprite/mesh/mixed modes, airborne shadow placement, pause/step/reset, and resize. The SDL virtual controller test passed movement, camera axis, action edges, and UI capture. The earlier 130-frame windowed test still passed.
- Vulkan framebuffer readback verified sprite depth, alpha and filtering, and sampled darkened floor and elevated platform pixels below an airborne actor. Debug ran with Khronos validation enabled and reported zero errors. The live arena, mesh switch, side camera and prior hybrid platformer were also inspected in the running app.

### Implementation files

- **Created** the [3D backend and its arena collision, layout, and combat modules](adapters/mock), [shared spatial operations](include/ModernRetro3dRenderer/Spatial.hpp), [arena camera and presentation](src/scene/ArenaPresentation.cpp), [SDL arena input](src/application/ArenaInput.cpp), [virtual controller test](src/application/ArenaInputTest.cpp), [headless arena tests](tests/Arena.cpp), and the [arena guide](docs/Arena.md).
- **Updated** the [backend input and snapshot interfaces](include/ModernRetro3dRenderer), [fixed-step application](src/application/Main.cpp), [diagnostic UI](src/application/PresentationUi.cpp), [sprite animator](src/scene/SpritePresentation.cpp), [GPU readback](src/application/SpriteGpuTest.cpp), [atlas generator and assets](tools/generate_demo_atlas.py), CMake, and the build, architecture, rendering, license, and roadmap documentation. The arena reuses the existing Vulkan mesh and sprite pipelines.

Verification covers one Windows 11 GPU and SDL's virtual gamepad. Physical controller models remain unverified. The arena uses axis-aligned collision and simple steering, and actors can overlap. Contact shadows use a single horizontal surface and intersecting transparent quads retain the earlier sorting limitation. Keyboard rebindings apply to the current app session.

## Milestone 2 verified on November 17, 2026

- Windows x64 Debug and Release built with MSVC 19.44, CMake 4.4.4 and Ninja Multi-Config. Both configurations passed all three CTest entries. The graphics-free Ninja workflow also passed.
- The headless suite passed **13 cases and 3,508 assertions**. It covers atlas validation, UVs and flips, variable-duration and one-shot playback, 4/8/16-view selection with hysteresis, camera projection and pole behavior, billboard anchors, object mappings, and a 105-frame replay that switches presentations while matching a separate reference simulation.
- The windowed test presented **130 frames** in each configuration on a GeForce RTX 5080 with driver 616.56. It exercised the original input and pause controls, jump and collection, hybrid and mesh switching, a snapped 2D view, courtyard movement on X/Z, both projections, free-camera motion, resize and the overlay.
- Vulkan readback tests passed for loaded PNG animation frames, atlas release, mesh occlusion from two camera angles, alpha holes and threshold, sorted blending, depth policies, nearest/linear filtering and virtual-target resize. Debug ran with Khronos validation enabled and reported zero validation errors. The hybrid, mesh, screen-space and courtyard views were inspected in the running app, including partial courtyard wall occlusion.

### Implementation files

- **Created** the [camera and sprite interfaces](include/ModernRetro3dRenderer), [atlas parser](src/scene/SpriteAtlas.cpp), [billboard and animation code](src/scene/SpritePresentation.cpp), [demo scene presentation](src/scene/DemoPresentation.cpp), [sampled Vulkan sprite pass](src/rendering/VulkanSprites.cpp), [sprite shaders](shaders), [original atlas assets](assets/demo), and [asset generator](tools/generate_demo_atlas.py). Added the [PNG loader](src/application/SpriteAssets.cpp), [diagnostics UI](src/application/PresentationUi.cpp), [headless sprite tests](tests/Sprites.cpp), [GPU readback tests](src/application/SpriteGpuTest.cpp) and [atlas format documentation](docs/SpriteAtlasFormat.md).
- **Updated** the [mock decoder](adapters/mock/MockEmulator.cpp), [fixed-step application](src/application/Main.cpp), [scene reconstruction](src/scene/Scene.cpp), and the existing [renderer, pipeline and swapchain](src/rendering). Updated CMake, shader embedding, the README, and the build, rendering, architecture, roadmap and license documentation.

The Milestone 2 courtyard used scripted actor transforms. Blended sprites sort by quad-center depth and intersecting transparent geometry can still sort imperfectly. PNG loading targets trusted local assets. The editor and hot reload remain future work.

## Milestone 1 verified on November 17, 2026

- Built the Windows x64 Debug and Release application with MSVC 19.44, the 10.0.19041.0 Windows SDK, CMake 4.4.4 and Ninja 1.12.1. A separate headless build compiled with graphics dependencies disabled. Dependency archives were read from a local cache with hash verification.
- Both application configurations passed CTest's headless foundation suite and the windowed Vulkan smoke test. The headless suite passed 5 cases and 1,115 assertions spanning fixed-step timing, lifecycle, deterministic replay, movement, jumping, platform landing, enemy movement, collection, camera follow, coordinate mapping, snapshot isolation, and missing or ambiguous object identity.
- Both Vulkan smoke runs presented 130 frames on the NVIDIA GeForce RTX 5080 with driver 616.56 and passed SDL input, movement, jump, patrol, collection, camera tracking, both projection modes, resize, overlay, pause, step, reset and resume assertions. Debug ran with Khronos validation enabled and reported zero validation errors. The live Debug window visibly rendered the scene and overlay.
- The stock Visual Studio project generator on this host could not resolve the SDK's UCRT libraries and headers. The verified builds used Ninja Multi-Config with the installed SDK's include and library paths configured. The headless PowerShell workflow and direct Release launch also passed. See [Building](docs/Building.md).

Milestone 1 established indexed procedural geometry, UV-patterned materials, basic directional lighting, depth testing, and two camera projections.
