# Milestone 23 criterion and critical-test audit

Implemented and measured scopes follow the [implementation report](Milestone23ImplementationReport.md).
“Scoped” means the listed fixture/technique is verified, not universal commercial
support. Unavailable native interfaces and unverified semantics remain unavailable.

| # | Requirement | Result and evidence scope |
|---:|---|---|
| 1 | Context profiles | Implemented; exact binding, fields, regions and rules |
| 2 | Confidence | Unknown/inferred/authored/derived/verified retained per source |
| 3 | Precedence | Tested tiers, stable same-state ties, conflicting states fail safe |
| 4 | Transitions | Immediate/linear/smooth; interrupted source-time transitions tested |
| 5 | Unknown safety | Safe state and Original fallback; seven retail cases |
| 6 | Native unchanged | 480 owned frames + 12 reloads and 16,898 retail frozen comparisons |
| 7 | Water | Scoped authored planes and waves; native water semantics unverified |
| 8 | Reflection | Environment-map/Fresnel; no live scene reflection claim |
| 9 | Refraction | Scoped screen-color/depth approximation and low-quality fallback |
| 10 | Underwater | Camera/explicit authored state, fog/grade/bubbles/audio; no native swimming claim |
| 11 | Water locations | Authored regions over verified positions; arbitrary native mappings unavailable |
| 12 | Collision | Existing native execution and data unchanged; presentation never owns collision |
| 13 | Skyboxes | Panorama and ordered six-face conversion tested |
| 14 | Sky configuration | Gradient/sun/moon/stars/configuration through profile |
| 15 | Clouds | Analytic wind-advected layer; not volumetric |
| 16 | Day/night | Authored source-time parameters; no inferred retail clock |
| 17 | Haze | Distance/height approximation; not volumetric fog |
| 18 | Sky transitions | Controller/owned profile transitions |
| 19 | Rain | Screen/world fields; low-alpha visibility control and retail screen checks |
| 20 | Snow | Owned showroom/native authored climate |
| 21 | Wind | Shared deterministic CPU/GPU field and visible/shadow foliage deformation |
| 22 | Storms | Authored storm state, bounded rain and materials |
| 23 | Lightning | Source-clock crossing, reduced flash, thunder, dedup/recovery tests |
| 24 | Weather transitions | Clear/rain/snow profiles; source-frame/pause/reset policies |
| 25 | Budgets | Parser/media caps, quality counts and bounded effects |
| 26 | Foliage instancing | Existing mesh/sprite instancing; measured presets |
| 27 | Foliage wind | Root-preserving deformation; existing shadow path |
| 28 | Placement | Authored approved bounds/distance/player exclusion; no recovered retail terrain |
| 29 | Decals | Verified source-event ground marks on horizontal observed surfaces |
| 30 | Decal lifetimes | Bounded count/fade/lifetime/bias tests |
| 31 | Deduplication | Initialization primes history; generation/backward/repeated-frame tests |
| 32 | Wet materials | Selected material roughness/darkening |
| 33 | Glass | Sorted transparency/environment reflection/screen distortion; layered limits |
| 34 | Mirrors/reflection | Environment-only technique; no live scene/planar/ray-traced mirror |
| 35 | Animation | Source-time UV scrolling, waves and wind |
| 36 | PBR | Existing advanced renderer regression suite |
| 37 | Enhanced 2D | Explicit authored screen effects; neutral underlay/Original equality controls |
| 38 | Hybrid 2.5D | Existing mixed scene paths with authored environment augmentation |
| 39 | Reconstructed 3D | Existing exact-bound owned N64 world/camera; 480 frames |
| 40 | Sprite light/occlusion | Native directional-sprite motion plus existing light/depth/shadow regressions |
| 41 | Physics authority | No core/game writes/changes; frozen native comparisons |
| 42 | Mixer | Existing engine, isolated environment ambience group |
| 43 | Contextual audio | Filter restoration, underwater/ambience and source-clock thunder |
| 44 | Reset | Epoch/scene/generation reset clears stale transient presentation |
| 45 | Native save-state restore | **Unavailable**; no native API acceptance claimed |
| 46 | Rewind | Presentation policy tested with backward frames; **native rewind unavailable** |
| 47 | Cinematics | Existing priority retained; prior cinematic regressions pass |
| 48 | Authoring | Structured controls, JSON, presets, private Save As/revert |
| 49 | Validation | Runtime and schema tests; safe paths/bounds/references/bindings |
| 50 | Preview | Owned standalone/native and console preview; rendered authoring panel |
| 51 | Invalid safety | Staged preparation and transactional activation; invalid cases tested |
| 52 | Existing systems | Full native suites and seven local retail qualifications |
| 53 | Prior tests | Final full Release/Debug results in implementation report |
| 54 | New tests | Controller, schema, environment GPU/native smokes |
| 55 | GPU | 36 GPU-labelled tests in final full suite |
| 56 | Vulkan validation | Final Debug Khronos/synchronization run; actual log result in report |
| 57 | Performance | 16 cases, 32 samples + 4 warmup; RTX 5080 only |
| 58 | Resources | Caps, 12 counted-resource reload cycles/unload; no multi-hour claim |
| 59 | No core changes | Pinned source/overlay scope gate and baseline boundary inventory |
| 60 | Licenses | No new runtime dependency; notices/source/license package checks |
| 61 | Privacy | Private recipes/scalars only; explicit release allowlist; no commercial captures exported |
| 62 | README | Updated M23 entry linking measured scope |
| 63 | Status | Updated measured delivery and outstanding unavailable acceptance |

## Critical end-to-end tests

| Test | Actual result | Remaining acceptance boundary |
|---|---|---|
| A: water/underwater | Scoped: unchanged owned N64 world/positions, authored pool, surface optics, explicit underwater presentation and audio, exit/reset policies | Native verified water/swimming region is unavailable; explicit underwater preview does not satisfy that step |
| B: weather | Scoped: owned clear/rain/storm/snow/forest transitions, source-clock wind/lightning/thunder, material treatment and bounded cleanup | No automatic retail climate/indoor semantics or physical storm simulation |
| C: 3D + sprites | Scoped: 480 native world/directional-sprite frames with ordinary movement/jump/camera input, weather, existing light/depth/shadow tests and exact frozen native checks | Owned contract only; not retail character/world/camera recovery |
| D: save/rewind | **Unavailable native acceptance** | Current native APIs cannot save/load/rewind. Pure generation/frame-back recovery is presentation testing only |
| E: performance | Scoped: isolated 16-case Release measurements, four quality levels, resource bytes and 12 reload/unload cycles | RTX 5080 and short sessions only; physical low-end and multi-hour/process-wide behavior unverified |
| F: retail remaster | Partial: seven actual retail recipes, Original/fallback/authored rain/restoration images, exact native observations, private regression reports | Reliable retail world/water/weather/camera mapping, geometry alignment, native save/rewind and complete world remaster unavailable |

The framework is delivered within the authorized presentation/integration scope.
The native and retail boundaries above prevent an unqualified claim that every
critical test or all 63 original requirements passed fully. They do not authorize
emulator repairs, guessed semantics, forced initialization or relaxed comparisons.
