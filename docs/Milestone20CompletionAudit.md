# Milestone 20 — 55-criterion evidence audit

November 21, 2026. Tested means the cited configurations and original content; qualified limits are explicit. No whole-game retail UI or native save-state claim follows from original-fixture tests. See the [implementation report](Milestone20ImplementationReport.md) and [guide](Enhanced2DPresentation.md).

Complete Release 63/63 (189.84 s), Debug 63/63 (659.52 s), 30 GPU tests each; app-free Release 18/18 (12.78 s). Final affected Release 7/7 and notice/privacy 2/2 also pass. Debug validation has no VUID/errors. Retail outcomes are eight passes, one retained divergence and three load blocks; historical Ridge failure remains preserved. New retail semantic UI remains unavailable; native fallback is verified.

| # | Criterion | Evidence and limits |
|---:|---|---|
| 1 | 2x textures | Six strict GPU pixel references; original native interface-2x profile with walk/jump. |
| 2 | 3x / 4x textures | GPU 96/128-texture references and native profile switches. |
| 3 | 8x textures within limits | GPU 256-texture reference and native 8x profile; existing upload/profile budgets retained. |
| 4 | Arbitrary dimensions | 137x91 GPU reference and native arbitrary-resolution profile. |
| 5 | Independent logical dimensions | 32x32 pixels remain identical across six texture extents; 16-logical/32-texture profile. |
| 6 | Oversized sprites | 128x192 art, 48x72 visual quad; variable 56x72 walk and 112x80 attack; actual capture pixels. |
| 7 | No source-bound clipping | GPU samples outside original 32x32 box; source OAM bounds are never inherited. |
| 8 | Correct visual culling | Partially visible oversized offscreen anchor retained; fully outside quad rejected; camera CPU tests. |
| 9 | Stable anchors | Normalized/pixel pivots, transparent padding, mirrored pivots and attachment-offset reference tests. |
| 10 | Variable frame sizes | Per-frame size/pivot atlas definitions plus original native animation and CPU references. |
| 11 | Correct camera scrolling | Source packet/OAM validation, ordinary native movement/scroll and profile switches; visual bounds tests. |
| 12 | Original collision unchanged | Native 32x23 hitboxes remain source-owned; full 2048-byte RAM/video/frame frozen checks during rendering. |
| 13 | Composite grouping | Exact original player/boss 16-slot OAM groups; no tile/palette/adjacency inference. |
| 14 | Large replacements | One 192x160-visual boss from 384x320 texture; source identity/pose retained. |
| 15 | Verified source suppression | Original 16+16 members replaced once per verified group; duplicate/overlapping groups retain source and emit no extra actor. |
| 16 | Unrelated graphics retained | Four spark components retained unless independently mapped by the explicit 16-to-32 profile. |
| 17 | Stable object identity | Exact content/contract/source-frame/OAM checks and unique decoded IDs; ambiguous membership is not promoted. |
| 18 | Scalable UI layer | Separate product compositor after world, physical resolution, clean captures and split-view confinement. |
| 19 | Health/resources replaced | Original values health 3/2/1 and ammo 9/8 drive bars/numeric labels; no frontend values. |
| 20 | HUD anchors | Safe-area anchors and explicit source/virtual/physical/normalized coordinates; GPU outside-world HUD pixels. |
| 21 | Authoritative UI values | Exact source packet values/selections/strings; invalid or unavailable values cause original fallback. |
| 22 | Scaling across resolutions | Actual window resize GPU checks; independent UI/text scale and source/physical font-unit tests. |
| 23 | Aspect layouts | 4:3, 16:9, 16:10 and 21:9 GPU resize/production layout preview; native world aspect retained where configured. |
| 24 | Controlled menu replacement | Original Start/up/down/A navigation, three selections, HD panel/highlight and native values. |
| 25 | Controlled dialogue replacement | Three exact native dialogue messages, source progression and portrait/panel replacement. |
| 26 | Text rendering | UTF-8 bitmap glyphs, metrics, authored kerning, wrapping/alignment, line spacing, outline/shadow and batching. |
| 27 | Font fallback | Exact pi glyph from second original font; missing glyph/complex shaping retains native output. |
| 28 | Original UI fallback | Byte-identical whole-native frozen-frame comparison; verified native region retention; UI-only compatibility fallback. |
| 29 | Honest unavailable semantics | Confidence/provenance/frame checks; F12/layout diagnostics; fallback clears discarded replacement evidence. |
| 30 | Profile sprite dimensions | Version 2 atlas/visual sizing with strict limits and Save As round-trip. |
| 31 | Profile oversized bounds | Explicit visual dimensions, pivots, overflow, layers and source-screen clipping. |
| 32 | Composite authoring | Verified group/member selection, existing per-instance replacement/suppression Save As; membership evidence cannot be invented. |
| 33 | HUD authoring | Source element/binding selection, bars/value text, anchors/bounds/assets, scale and source diagnostics. |
| 34 | Text/dialogue configuration | Fonts, panels, portraits, layout/clip/text modes; per-frame sequences/messages remain JSON authoring. |
| 35 | Working previews | Production UI compiler at four aspect choices; artwork/logical/pivot preview; native GPU renders workspace. |
| 36 | Safe invalid profiles | Staged validation/no-overwrite save, invalid sizing/UI rejection and activation rollback; required source keys retained. |
| 37 | Existing profiles compatible | All 74 old profiles remain valid; 84 total with new original examples. No version-1 reinterpretation. |
| 38 | Gameplay-synchronized UI | Native values, source transitions and exact frame identity; no frontend menu/dialogue state machine. |
| 39 | No gameplay effect | 400 full 2048-byte RAM/native RGBA/frame frozen comparisons, source read-only CPU checks and old authority regressions. |
| 40 | Save-state presentation where supported | CONDITIONAL / UNAVAILABLE: no native save-state import/export interface. Timeline reset is not native-state equivalence. |
| 41 | Reset restoration | Normal native reset returns source health/placement; UI/cache/event reset tests remain in force. |
| 42 | Synchronized transitions | Source-owned transition phase/visibility drives UI; stale frames or missing phase fall back. |
| 43 | Safe profile switching | Eight native switches preserve all exposed RAM/frame count; active scene survives invalid changes. |
| 44 | Existing backends functional | Release/Debug 63/63 and app-free 18/18: SameBoy, ares 2D, N64, PS1, extraction/reconstruction/replacement and old demonstrations. |
| 45 | Previous tests pass | Release/Debug 63/63 and app-free 18/18; preserve pre-M20 intermittent PS1 startup-video failure and strict isolated reruns. |
| 46 | New tests pass | Release/Debug 63/63 and app-free 18/18: new pure enhanced2d, native source and two GPU tests; profile/composite/fallback tests extend existing suites. |
| 47 | Available GPU tests pass | Release/Debug 63/63 and app-free 18/18: 30 GPU-labelled tests per complete application configuration. |
| 48 | Vulkan validation run | Tested with zero reported VUID/validation errors on RTX 5080 with available Khronos and synchronization validation; no universal device claim. |
| 49 | Measured performance | Three matched runs at both scales plus three UI stress processes; all pixel digests equal, three retained FIFO variance flags: matched original workload runs, UI layout/compositor/glyph stress, resource bytes/uploads/cache bounds. |
| 50 | Available commercial scenarios | Twelve exact prefixes: eight pass, DKC diverges, three load-blocked; existing SMB/Ridge mapped recipes and 1288-step byte-identical latest native/fallback SMB image case pass; exact local prefixes only. Semantic retail HUD/menu/dialogue reconstruction remains unavailable. |
| 51 | Protected content local | Ignored private evidence/captures/profiles; explicit public allowlist and fresh archive privacy verification; no uploads. |
| 52 | No emulator fixes | 77 protected baseline identities unchanged; unchanged 24 integration/24 overlay/3633 ares/637 SameBoy gate; no new hook/core. |
| 53 | License compliance | Pinned dependencies/notices/existing licenses unchanged; original MIT art/font/program only; independent archive notice/digest checks. |
| 54 | README updated | New demo, guide, scoped test/results and limits; older milestone history retained. |
| 55 | Accurate status | Final measured report and this audit separate actual acceptance, known upstream uncertainty and unavailable semantics/state restore. |

## Critical acceptance A–G

| Case | Actual result and boundary |
|---|---|
| A — 2x character | Original 32x32 player, 64x64 artwork at logical 32x32, ordinary walk/jump and camera scroll; strict geometry pixels and native RAM/video/frame checks. |
| B — Oversized | 48x72 idle from 128x192 art, variable walk/attack, feet pivots and explicit clipping/culling; offscreen edge samples and unchanged native 32x23 collision box. |
| C — Composite boss | Sixteen verified OAM members become one oversized animated boss; unrelated source pieces retained. Contact pose is an authored reaction to the native damage counter; native attack-animation phase is unavailable. AI/collision remain in the original program. |
| D — HD HUD | Native health/ammo values drive bars and text; actual resize/aspect/anchors, source mutation and profile-switch authority checks. |
| E — Menu/dialogue | Native menu inputs and all three dialogue strings; panels/selection/portrait/fonts; copied semantic state disabled to prove strict whole-native GPU fallback. |
| F — Hybrid | Native 2D source with 3D replacement floor and oversized actors; both renderer paths separately prove 3D foreground occlusion, clipping and layering. No reconstructed retail collision/world claim. |
| G — Native state restore | UNAVAILABLE / conditional. Existing backend interface exposes no save/load state API. No fake state, core patch, altered initialization or renderer-only equivalence is substituted. |

Final results are limited to recorded tests, frames, inputs, memory/video/frame scope and normal initialization. Prior evidence is preserved; the framework does not fix emulator hardware behavior. Known retail replay/load failures and missing semantics are not reclassified as verified reconstruction.
