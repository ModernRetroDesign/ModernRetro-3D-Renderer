# Milestone 20 — Enhanced 2D implementation report

November 21, 2026. Enhanced 2D presentation is implemented in the existing renderer,
with independent texture/logical/visual dimensions, oversized variable frames,
verified composite suppression and source-driven HD HUD/menu/dialogue/text. Native
save-state acceptance remains unavailable; retail semantic UI reconstruction is
not promoted from original-fixture evidence. All previous milestone evidence is
preserved. See [guide](Enhanced2DPresentation.md), [plan](Milestone20Plan.md) and
[55-criterion audit](Milestone20CompletionAudit.md).

## Changes and authority

Classification A covers rendering, reconstruction, fonts, profiles, authoring,
original test content and tests. Classification B covers the new exact-original-
content decoder and read-only observation/presentation integration. No new
upstream instrumentation is needed: existing public RAM, native video and copied
NES graphics observations suffice. No C changes are introduced. Suspected native
or integration replay/load failures remain D uncertainty, documented as
`UPSTREAM_EMULATOR_LIMITATION`; no emulator repair is inferred or performed.

The 698-file prechange source checkpoint is retained locally with SHA-256
`abfeea847c3d55d40fed7e22558c034676ce383450d1dcbaf204ac41151102a2`.
All 77 protected baseline source, integration, old homebrew, dependency, policy
and license files are unchanged. The scope gate verifies 24 integration entries,
24 reviewed overlays, 3,633 unchanged ares files and 637 SameBoy files, rejecting
all four negative cases. Pinned ares v148 commit
`0aafd85789215e84e1e43415c07d4c88461b7899` and SameBoy 1.0.5 commit
`ea667ad79aa28409f034b1fd6da7304e1844750d` remain unchanged. Native DLL hashes
are `acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60`
and `1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b`.

Baseline Release passed 59/59 (166.69 s). Baseline Debug passed 58/59 (704.51 s):
the unchanged PS1 capture-on/off test differed in native video at logged indices
1 and 2, with matching CPU RAM/audio. Three isolated full strict reruns passed.
Those runs used the preserved pre-M20 executable and original content digest
`60f61148ffd9a13fb40611509e50035348af0d4e06a02617a97a03ca7cc459dd`.
Two normally initialized contexts each execute 84 configured steps, comparing
all 2,097,152 exposed CPU RAM bytes and native RGBA/audio hashes. Capture-disabled
comparison is present; a pristine standalone upstream reproduction is unavailable.
Cause is unisolated. Preserve all failing/passing evidence and cold-start
uncertainty; a replay difference establishes neither broken gameplay nor a
confirmed upstream bug.

## Sprite, composite and UI results

Six GPU references use 32, 64, 96, 128, 256 and 137×91 texture pixels with identical
32×32 logical display pixels. Separate GPU pixels prove that a 128×192 texture
with 48×72 visual dimensions extends outside the source 32×32 box. Offscreen
source anchors retain visible artwork; fully outside visual quads are culled.
Explicit clipping, stable layers, nearest/linear sampling and clipping restoration
for unrelated sprites pass. Both legacy and advanced paths test oversized world
sprites, foreground 3D occlusion and explicit world-view scissoring. Variable
idle/walk/attack/death frames, normalized/pixel pivots, mirrored anchors, attachment
and clip offsets and explicit overflow cropping have CPU coverage. Optional
single-image mipmaps have CPU linear-light/alpha/odd-size coverage and actual GPU
minification coverage. Packed atlas mipmaps and stale streaming updates fail safely.

The original UI20 cartridge is 40,976 bytes, SHA-256
`d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b`.
It owns 16-component visible 32×32 player and boss groups, 32×23 native hitboxes,
a four-component unrelated spark, movement, jump, attack, contact damage, health,
ammunition, patrol, camera-relative OAM positions, native menu/dialogue/inventory
and transition fields. The decoder checks the source-owned 64-byte publication
at CPU RAM 1024 against same-frame OAM slots/positions/tiles/palettes. It writes no
observed memory, changes no input and executes no emulator step. The source-index
retention atlas uses explicit authored colors because existing NES extraction
lacks RGB palette publication; this is not native RGB recovery.

The native CPU recipe is `tests/Enhanced2DNative.cpp`; the Vulkan recipe is
`uiNativeGpuSmoke` in `src/application/ConsoleSession.cpp`. Both start by normal
initialize/load, without save state or forced native state. Scripted right input
covers ticks 0–189, jump at 24 (also 54 in the GPU run), attack at 160, native
menu at 200/232, selection at 204/208/236 and dialogue inputs at 212/216/220/224;
the final menu choice occurs at 240.

The native CPU check executes 400 ordinary inputs and reads exact health, ammo,
three menu selections, three dialogue strings and inventory state, then normal
reset. The Vulkan check executes 400 presentations/396 decoded frames, eight
visual profile switches, ordinary walking/jumping/attack/scrolling/menu/dialogue,
a wide resize, frozen repeated rendering and normal reset. Each presentation
compares all **2,048 CPU RAM bytes**, native RGBA and backend frame count before
and after rendering; it does not claim all-console memory or serialized-state
identity, audio comparison or arbitrary emulator determinism. Profile switches
also compare full exposed RAM/frame count across activation. Native source values
span health 3/2/1 and ammunition 9/8. Verified composite frames replace sixteen
player and sixteen boss pieces once each; four unrelated pieces remain unless
explicitly mapped by the separate 16-to-32 profile.

The large boss has an authored contact pose selected by an exact native damage
counter. Native attack-animation phase is unavailable and is not claimed. Its
patrol, damage and collision remain in the original program. Source collision
boxes do not expand with visual art. Full-native semantic fallback is tested by
disabling copied UI semantics without changing emulator memory and comparing the
Vulkan fallback capture byte for byte against native presentation of that frozen
frame. Unknown glyphs, shaping, missing values, stale frames, ambiguous source
IDs and unseparable regions also retain full native output in pure/GPU tests.

The product compositor is separate from debug overlays, appears in clean captures,
and renders full-resolution panels, images/portraits, nine-slice borders, values,
source selections, source transitions and bitmap glyphs after the world. World
aspect can remain native while HUD anchors use the window safe area. Tests resize
actual windows to 4:3, 16:9, 16:10 and 21:9. Verified native regions may be retained
or covered explicitly; no arbitrary final-frame UI layer extraction is assumed.
The compatibility host additionally exercises 20 real Vulkan fallback frames
with UI but no replacement geometry, and discards replacement scene/object
observations when the actual output is native. Unavailable UI cannot count as
verified reconstruction.

## Profiles, tools, text and synchronization

Nine original version 2 visuals and one exact-content game profile join the
74-profile catalog (84 total). Existing version 1 profiles/atlases retain their
behavior; new sizing/UI/mipmap fields require version 2. Future versions,
malformed dimensions, invalid values, out-of-bounds regions and invalid assets
fail before activation. Sizing/UI Save As round-trip, no-overwrite publication,
required-key preservation and invalid-edit rollback are tested. Optional UI
resources are loaded once per active profile; source/text layouts are bounded.

Enhanced 2D / UI extends the existing inspector with verified group selection,
member/evidence inspection, independent dimensions, pivots/attachment offsets,
clipping/layers, frame artwork previews and logical bounds. HUD/menu/dialogue
bindings expose typed source observations, assets/portraits/fonts, text/value
modes, safe anchors, clipping, nine-slice panels and accessibility controls. The
live layout preview uses the production compiler at four aspect choices. The
actual native GPU run renders the authoring workspace. Per-frame atlas edits,
clip sequences and localized message tables remain JSON authoring; no arbitrary
file-import wizard or automatic semantic text discovery is claimed.

Original MIT bitmap art provides 81 primary glyph mappings and three symbol-font
mappings. UTF-8 validation, explicit advances/bearings/sizes, authored kerning,
wrapping, alignment, line spacing, outlines, shadows and ordered font fallback
are supported. Complex shaping/bidirectional scripts remain unavailable and
retain native text; missing exact glyphs do not silently become verified text.
UI scale, text scale, high contrast, color-vision-friendly bars and reduced
renderer flashes/bloom are presentation settings. No renderer camera shake is
introduced. Original transitions and character actions are not overridden.

UI/scene/source-clock changes invalidate presentation caches; native reset reloads
source health/placement, and existing animation/event-ledger tests prevent stale
presentation effects and duplicate one-shots. **No current backend interface
provides save-state import/export.** Criterion 40 and acceptance G are conditional
and unavailable. Renderer timeline invalidation is tested separately and is not
native save-state/rewind equivalence.

## Performance, regressions and available retail

### Final builds and tests

| Configuration | Result | Actual time | GPU-labelled tests |
|---|---:|---:|---:|
| Release | 63/63 | 189.84 s | 30 |
| Debug | 63/63 | 659.52 s | 30 |
| headless | 18/18 | 12.78 s | 0 |

Debug uses available Khronos/synchronization validation on RTX 5080; detailed logs
contain **zero VUID/validation errors**. New native/GPU reports confirm validation
enabled. After the final resource-report/schema consistency changes, the affected
Release subset also passes **7/7** (23.12 s), and final graphics-free tests pass
18/18. The packaging allowlist addition passes the two affected notice/privacy
checks. Earlier full-suite logs remain preserved. Two Debug rebuild attempts
encountered generated-object access failures; the bounded-job retry builds and
passes. No core/source workaround or version change was made.

### Normal Release performance

Hardware is the recorded i7-13700KF/RTX 5080, display driver 616.56, Windows
10.0.26200.9711/25H2; Vulkan API/driver raw identities are recorded per run.
Ray tracing is not enabled. Three processes per scale use 96 measured frames plus
eight warmup, 640x400, the same recorded configurations/inputs and no externally
forced validation layer. The preserved pre-M20 executable/source supplies the
baseline; all six comparisons pass metadata matching and **every original pixel
digest remains equal**. CPU/GPU stage-median and application resource checks have
zero regression flags. **Three render-call variance flags remain**: mock 2D at
128 objects/run 3 and 512 objects/runs 2 and 3. They are retained without changing
tolerances or comparisons. FIFO waits/window scheduling, host conditions and
short run variance prevent a broad FPS gain or causal optimization claim.

Selected median-of-three-run medians (milliseconds):

| Workload / scale | Stage | Baseline | M20 |
|---|---|---:|---:|
| 512 sprite updates | update | 0.1760 | 0.1469 |
| 2048 sprite updates | update | 1.2094 | 1.1286 |
| 4096 static instances | record | 0.2722 | 0.2285 |
| 512 skeletal instances | update | 0.6940 | 0.6229 |
| advanced fixture | GPU | 0.0721 | 0.0714 |

Three separate UI fixture processes measure warmed UI preparation medians
0.0146–0.0201 ms, text layout
0.0032–0.0051 ms, and full GPU frame
0.009120–0.009248 ms. The small HUD/text fixture
uses 56 quads in three draws. This GPU number is the complete simple fixture
frame, not an isolated UI pass or a retail throughput promise.

Each process also renders 320 dynamic-text frames over about 2.74 s, up to
**1,027 glyphs / 1,029 quads in two draws**. UI preparation medians are
0.1107–0.1111 ms, p95
0.1323–0.1443 ms. There are zero
texture uploads or texture-byte growth during dynamic text. The cache ends at
63 layouts/64,698 glyphs, within 256-layout/65,536-glyph budgets. The two font
images allocate 1,048,576 Vulkan image bytes. The complete synthetic fixture
owns 2,270,208 texture bytes; its handles return to the starting counts.

The native UI run reports mean scene preparation 0.0437 ms
and UI preparation 0.0373 ms in this normal Release run.
Application texture allocations settle at **10 handles / 9,035,264 bytes** after
initial source-atlas publication and remain there through all recorded profile
switches. This excludes complete driver/core allocations; legacy target-byte
reporting of zero is not a claim of zero render-target VRAM. Reports distinguish
image/mesh counters, available target bytes, uploads and source work. Short UI
runs establish bounded tested resources, not multi-hour or process-wide leak freedom.

### Commercial scenarios actually tested

Twelve exact local revisions retain their original input recipes, initialization,
comparison flags, references and thresholds. Only the new qualification ID and
same pinned backend identity are attached. The comparison baseline is preserved
M19 final evidence, explicitly not a fabricated M20 baseline execution.

| Title / exact revision | Current outcome | Total executed steps |
|---|---|---:|
| Super Mario Bros. (World) / `0b3d9e1f01ed` | passed | 4324 |
| Super Mario Bros. 3 (USA) (Rev 1) / `1ddc4b429490` | passed | 4324 |
| Advance Wars (USA) (Rev 1) / `4dd4bd22441f` | passed | 4324 |
| Castlevania - Aria of Sorrow (USA) / `910f88d3701e` | passed | 4324 |
| Final Fantasy VII (USA) (Disc 1) / `7708ae170f1c` | passed | 4324 |
| Ridge Racer (USA) / `5329eafe1d94` | passed | 4324 |
| Super Mario 64 (USA) / `17ce077343c6` | load blocked | 0 |
| Super Metroid (Japan, USA) (En,Ja) / `12b77c4bc9c1` | load blocked | 0 |
| Sonic The Hedgehog (Japan, Europe, Korea) (En) / `1b7f6635bd71` | passed | 4324 |
| Sonic The Hedgehog 2 (World) (Rev B) / `568e5e9557c4` | passed | 4324 |
| Legend of Zelda, The - Ocarina of Time (USA) (Rev 2) / `49acd3885f13` | load blocked | 0 |
| Donkey Kong Country (USA) (Rev 2) / `628147468c35` | replay diverged | 3963 |

Eight pass, Donkey Kong Country retains first divergence 1801, and the same two
N64 titles plus Super Metroid remain load-blocked. Ridge Racer's earlier first
divergence 2073 did **not** reproduce in this prefix. That later pass does not
fix or erase the earlier uncertain native/integration failure. No core changes,
forced initialization, state substitution or comparison relaxation occurred.
Five prior/current uncertain records remain local, in addition to the pre-M20
PS1 startup record and preserved Crash 2 history. No new standalone upstream or
instrumentation-off retail reproduction establishes a confirmed upstream defect.

The existing SMB source/scene recipe passes **1,288** windowed steps; its mode is
extraction and has no GPU timing samples, so it is not mislabeled GPU replacement.
The existing Ridge Racer title-model/material recipe passes **4,800** steps with
1,200 GPU timing samples. These retain only their prior selected scene/display
and title-model scope, not full-game entity/animation reconstruction.

A separate exact SMB unavailable-health/UI scenario retains the source input,
RAM/native-video/graphics comparisons and source references, executes **1,288**
steps with 928 GPU timing samples, and passes native fallback. Checkpoints record
`ui.original-fallback`; discarded replacement scene/object evidence is cleared.
The latest checkpoint's exported native and fallback viewport BMP files are
**byte-identical**. This verifies original preservation when semantic UI is
unavailable; it does not verify a reconstructed retail health bar/menu/dialogue.
No commercial artwork, memory capture, ROM, firmware or generated profile is
published. Retail process logs contain no reported Vulkan validation errors;
normal Release retail runs themselves do not enable validation.


## Packaging, licensing and reproduction

No emulator core, dependency revision, existing license or notice is changed.
All new sprite/font/panel/portrait art and original UI20 source are project-authored
MIT content, with an explicit asset license. No external fonts or proprietary
shaping library are introduced. Fourteen generated art/font files, ten profiles
and NES CHR regenerate byte for byte. Source and release inventories are compared
against the prechange checkpoint; older files and private evidence are retained.

A fresh local **279-entry** archive passes independent manifest,
notice, native-DLL, original-UI asset/ROM digest and privacy checks. It contains no
private generated/analysis/quarantine profiles, captures or user-specific paths.
Existing explicitly public address-free scenario metadata remains allowlisted;
a folder named `local` is not treated as permission to collect arbitrary data.
The new original `interface.nes` is added by exact approved filename, without
weakening rejection of unknown payloads. All nine new visual profiles validate
from the extracted archive. Extracted UI, profile, N64 and PS1 smokes pass. The
archive SHA-256 is `4ececa344947def5ad06088c79ca68e10a03b9626f99ec57517742b8fa73c933`; nothing is uploaded or published.


Reproduce with the existing MSVC/pinned SDK build instructions, then:

```powershell
cmake --build out/build/verified --config Release
ctest --test-dir out/build/verified -C Release --output-on-failure
cmake --build out/build/verified --config Debug
ctest --test-dir out/build/verified -C Debug --output-on-failure
cmake --build out/build/headless --config Release
ctest --test-dir out/build/headless -C Release --output-on-failure
out/build/verified/Release/ModernRetro3dRenderer.exe --ui-demo
out/build/verified/Release/ModernRetro3dRenderer.exe --ui-smoke
out/build/verified/Release/ModernRetro3dRenderer.exe --enhanced2d-smoke
```

Debug runs use the available Khronos layer and synchronization validation. Normal
Release performance clears externally forced validation layers. Actual private
reports remain in `test-results/milestone20`; no ROM, firmware, capture, local
path, generated retail profile or binary is copied into public source fixtures.
The local release archive is verified independently and is never uploaded.

## Limits and Milestone 21

This is a bounded presentation foundation, not verified retail UI reconstruction
or universal composite ownership. Retail text/health/menu semantics, clean layer
separation and native attack/animation phase require title-specific evidence.
Source-index styling is authored when native RGB is unavailable. Complex shaping,
font rasterization/SDF text, automatic image import and broad localization remain
future work. Packed multi-frame mipmaps are intentionally unavailable until a
safe padding/per-level atlas design is qualified. No process-wide leak freedom,
physical input-to-photon latency or multi-hour session is established by these
short measured UI stress/native runs. Existing M19 long-session evidence is
preserved independently. PS1 stays experimental with recorded replay/load limits.

Milestone 21 should improve authoring ergonomics and evidence-backed per-title
UI mappings, source-region qualification, broader text/font support with license
review, safe packed-atlas minification and longer UI/profile lifecycle tests.
Native save-state integration needs an independently scoped public upstream API;
no emulator repair, new core or upgrade is authorized by this recommendation.

## Files created or modified

37 baseline files modified; 53 new project files. Existing user work is retained.

Modified:

- `AGENTS.md`
- `CMakeLists.txt`
- `DEVELOPMENT_STATUS.md`
- `README.md`
- `cmake/Release.cmake`
- `cmake/ReleaseFiles.txt`
- `docs/ProfileAuthoring.md`
- `include/ModernRetro3dRenderer/FrameState.hpp`
- `include/ModernRetro3dRenderer/Graphics.hpp`
- `include/ModernRetro3dRenderer/ProfilePresentation.hpp`
- `include/ModernRetro3dRenderer/ProfileRuntime.hpp`
- `include/ModernRetro3dRenderer/Profiles.hpp`
- `include/ModernRetro3dRenderer/Renderer.hpp`
- `include/ModernRetro3dRenderer/Scene.hpp`
- `include/ModernRetro3dRenderer/Sprite.hpp`
- `profiles/schemas/visual-profile.schema.json`
- `src/application/ConsoleSession.cpp`
- `src/application/ConsoleSession.hpp`
- `src/application/Main.cpp`
- `src/application/PerformanceWorkspace.cpp`
- `src/application/ProfileUi.cpp`
- `src/application/ProfileUi.hpp`
- `src/application/SpriteAssets.cpp`
- `src/compatibility/NativeHost.cpp`
- `src/profiles/ProfileManager.cpp`
- `src/profiles/ProfilePresentation.cpp`
- `src/rendering/VulkanAdvanced.cpp`
- `src/rendering/VulkanRenderer.cpp`
- `src/rendering/VulkanRenderer.hpp`
- `src/rendering/VulkanSprites.cpp`
- `src/rendering/VulkanSwapchain.cpp`
- `src/scene/SpriteAtlas.cpp`
- `src/scene/SpritePresentation.cpp`
- `tests/CompatibilityAcceptance.cpp`
- `tests/Profiles.cpp`
- `tests/Sprites.cpp`
- `tools/release_package.py`

Created:

- `cmake/Enhanced2DHomebrew.cmake`
- `cmake/VerifyUIHomebrew.cmake`
- `docs/Enhanced2DPresentation.md`
- `docs/Milestone20CompletionAudit.md`
- `docs/Milestone20ImplementationReport.md`
- `docs/Milestone20Plan.md`
- `homebrew/ui-demo/demo.s`
- `homebrew/ui-demo/glyphs.chr`
- `homebrew/ui-demo/nrom.cfg`
- `include/ModernRetro3dRenderer/EnhancedSprite.hpp`
- `include/ModernRetro3dRenderer/ObservedSprites.hpp`
- `include/ModernRetro3dRenderer/Text.hpp`
- `include/ModernRetro3dRenderer/UI.hpp`
- `include/ModernRetro3dRenderer/UIDemoDecoder.hpp`
- `profiles/assets/enhanced2d/LICENSE.txt`
- `profiles/assets/enhanced2d/font-hd.json`
- `profiles/assets/enhanced2d/font-hd.png`
- `profiles/assets/enhanced2d/font-hd.rgba`
- `profiles/assets/enhanced2d/font-symbols.json`
- `profiles/assets/enhanced2d/font-symbols.png`
- `profiles/assets/enhanced2d/font-symbols.rgba`
- `profiles/assets/enhanced2d/oversized.json`
- `profiles/assets/enhanced2d/oversized.png`
- `profiles/assets/enhanced2d/oversized.rgba`
- `profiles/assets/enhanced2d/panels.json`
- `profiles/assets/enhanced2d/panels.png`
- `profiles/assets/enhanced2d/panels.rgba`
- `profiles/assets/enhanced2d/portrait.png`
- `profiles/assets/enhanced2d/portrait.rgba`
- `profiles/games/signal-interface.json`
- `profiles/visuals/interface-16to32.json`
- `profiles/visuals/interface-2x.json`
- `profiles/visuals/interface-3x.json`
- `profiles/visuals/interface-4x.json`
- `profiles/visuals/interface-8x.json`
- `profiles/visuals/interface-arbitrary.json`
- `profiles/visuals/interface-enhanced.json`
- `profiles/visuals/interface-hybrid.json`
- `profiles/visuals/interface-native-size.json`
- `src/application/Enhanced2DGpuTest.cpp`
- `src/application/Enhanced2DGpuTest.hpp`
- `src/presentation/UIDemoDecoder.cpp`
- `src/rendering/UICompositor.cpp`
- `src/rendering/UICompositor.hpp`
- `src/scene/EnhancedSprite.cpp`
- `src/scene/ObservedSprites.cpp`
- `src/scene/Text.cpp`
- `src/scene/TextureMips.cpp`
- `src/scene/UI.cpp`
- `tests/Enhanced2D.cpp`
- `tests/Enhanced2DNative.cpp`
- `tools/generate_enhanced2d_fixture.py`
- `tools/generate_ui_profiles.py`

