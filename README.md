# ModernRetro3dRenderer

### Development Attribution

ModernRetro3dRenderer was developed and coded by an AI agent under human supervision and direction.

Human oversight guided the project's design, architecture, requirements, testing priorities, and development decisions.

AI-assisted development is openly acknowledged as part of our commitment to transparency and responsible open-source software development.

ModernRetro3dRenderer is **local-only by design**. It has no accounts, application
networking, cloud services, telemetry uploads, update checks or remote downloads.
Games, remaster projects, captures and presentation assets come from local files;
screenshots, recordings and explicitly exported diagnostics stay on your device.

- **Game Mode** runs the original game through its supported emulator backend
  while ModernRetro3dRenderer handles presentation.
- **Captured Scene Editor**, opened in the Captured Scene Viewer, inspects and
  edits captured presentation data without running the original game.

Both workflows are entirely local. There is no separate connectivity mode.
Development-time dependency downloads are separate from application operation.
See [the local-only policy and verification limits](docs/LocalDiagnostics.md#local-only-application-policy).

Milestone 29 is **in progress, NOT_RELEASE_READY**. The new primary interface adds
readability settings, keyboard/gamepad navigation, setup and private local
diagnostics. Independent Release checks pass; the full native/Debug and portable
release gates remain pending. Spanish is provisional and native screen-reader
support is unverified. See [the user guide](docs/UserGuide.md),
[the interface guide](docs/ApplicationExperience.md),
[accessibility limits](docs/Accessibility.md), [privacy guide](docs/LocalDiagnostics.md)
and [current evidence](docs/Milestone29Verification.md). Historical milestone
qualifications below do not replace the latest incomplete/failed full gates.

Developer tests now have [quick, subsystem, failed-only, full and extended workflows](docs/RegressionTestingWorkflow.md), with conservative change selection and coordinated evidence preservation. Latest complete workflow verification has failures in unchanged tests; see the [current test report](docs/RegressionWorkflowReport.md). Targeted success is not complete project qualification.

Milestone 28 adds [persistent Vulkan caching, startup reports, CRT controls,
Captured Photo Mode, bounded local RGB/PCM AVI recording and opt-in scRGB output](docs/RendererPresentation.md).
Owned fixtures verify actual cache restarts, exact neutral CRT output, fresh-process
viewpoints, 1600 × 1200 photos, independently decoded recordings and numerical HDR
surface conversion. Balanced pairs verify a local pipeline-creation improvement;
a general startup speedup and physical HDR calibration remain unverified.

M28 qualification checkpoint: complete Release and freshly user-built Debug suites each pass **154/154**,
zero skips (753.56 / 1508.18 seconds), including all eleven M28 tests and available
GPU validation. The recording-start correction omits unobserved leading time from
both tracks and records their common source offset. Mandatory renderer scope and
Windows Debug qualification are verified; optional physical HDR/fallback coverage
remains **PARTIAL**. The earlier project-performance timeout is preserved with its
cause unconfirmed; current success does not prove universal stability. See the
[measured report](docs/Milestone28ImplementationReport.md). M27.5 remains
interrupted/incomplete; its native PS1 crash investigation is not resumed.

Milestone 27 adds [private scene captures and screenshots](docs/SceneCaptures.md):
immutable renderer-resource closure, a separate emulator-free inspector, project
history/recovery, compatible replacement editing, aligned comparisons and scoped
coverage. Captures cannot resume gameplay. Owned 2D/2.5D/3D and fresh-process
workflows are qualified; the tested retail prefixes retain native-surface-only
capture limits. Overall M27 qualification remains **PARTIAL** because an
intermittent native disc/card read-child crash has no confirmed cause or fix;
the [verification ledger](docs/Milestone27Verification.md) preserves the complete
runs and failures.
N64 and retail/disc PS1 production save states remain disabled, and PS1 disc
visual continuation remains partial.

Milestone 26 integrates private game saves, PS1 memory cards, persistent controller
profiles and native ports, ordered disc controls, and unified launch checks.
Overall qualification remains **PARTIAL** because PS1 disc visual continuation
is inconsistent. N64 and retail PS1 production states remain disabled. See the
[completion report and limits](docs/Milestone26CompletionReport.md) and
[per-system progress matrix](docs/GameProgressCapabilities.md).

Milestone 25 adds [unified remaster projects and complete packages](docs/RemasterProjects.md):
shared authoring history, private autosave/recovery, validated asset closure,
rights/notices, and transactional installed-package controls. Measured acceptance
is recorded in the [implementation report](docs/Milestone25ImplementationReport.md)
and [capability matrix](docs/RemasterProjectCapabilities.md). N64 and retail PS1
production save-state restrictions remain unchanged. Release and Debug pass
**110/110 each**; application-free builds pass **31/31** without the optional
movie decoder and **32/32** with it. The final owned workflow includes 42 frozen
native comparisons and actual automatic editor recovery.

Milestone 24 adds the [Art Direction workspace](docs/ArtDirection.md): deterministic
texture/palette enhancement, reviewed material-map candidates, reusable styles,
contextual scene/movie grading, consistency analysis and private batch/profile
authoring. Run `ModernRetro3dRenderer --art-demo`, `--art-n64-demo` or
`--art-ps1-demo` with the original owned games. Source art and emulator execution
remain unchanged. [Measured report](docs/Milestone24ImplementationReport.md) /
[acceptance audit](docs/Milestone24CompletionAudit.md) /
[per-system qualification](docs/ArtDirectionCapabilities.md).

M24 checkpoint: full Release and Debug passed **106/106 each**, including 46 GPU checks per suite;
application-free builds pass **28/28** without the optional movie decoder and
**29/29** with it. Final affected Debug GPU acceptance also passes. Eight retail
runs cover 19,298 native frames: the existing Ridge title-model mapping qualifies
an enhanced texture, while seven prefixes retain verified Original fallback.
N64 and retail PS1 save/load remain disabled under the unchanged
[M23.7 restrictions](docs/Milestone23-7RootCauseAnalysis.md). Material estimates
are not physical recovery; general retail reconstruction remains unverified.
Earlier milestone entries below are preserved historical checkpoints.

Milestone 23.6 separates native state API, memory-continuation and presentation
failures and fixes independent snapshot/video publication in the adapter.
N64 and PS1 disc production states remain gated; local failure causes are
unconfirmed without an independent standalone state result. Software N64 RDP
drawing is unimplemented at the pin and is not a playable fallback.
See the [investigation](docs/Milestone23-6Investigation.md) and
[current capability matrix](docs/SaveStateCapabilityMatrix.md). Emulator sources,
pins, games and existing licenses are unchanged. The M23.5 counts below are the
preserved historical checkpoint.

Final M23.6 Release passes **99/99**; affected Debug passes **72/72**, followed by
final Debug state/scope **22/22** after preserving and testing native backup
recovery. [Development status](DEVELOPMENT_STATUS.md) records exact limits.

Milestone 23.5 adds [native save/load states](docs/SaveStates.md), Quick Save/Load,
private numbered slots, strict compatibility checks and presentation restoration.
F2 saves, F3 loads and F4 opens the Save States panel. Full Release passes 97/97;
full Debug records one intermittent arena smoke failure (96/97), followed by
three unchanged arena passes and final affected checks at 9/9 in each build.
[Measured report](docs/Milestone23-5ImplementationReport.md) /
[28-criterion audit](docs/Milestone23-5CompletionAudit.md). SameBoy DMG/CGB and pinned
ares NES/Famicom, SMS/Mark III, Genesis/Mega Drive, SNES/Super Famicom, GBA and owned
PS1 executables have genuine native round-trip tests. N64 and PS1 disc states are
**disabled after failed continuation qualification**; original emulation remains
available. See the [per-system audit](docs/SaveStateCapabilityAudit.md).

Saved states stay private outside the source tree and separate from battery saves.
Loading invalidates tracking, camera, HUD, animation, audio, cinematics and transient
environment effects before rebuilding from actual observations. Native PCM/video
continuation limits are measured separately; full hidden-state or raw audio
identity is not promised. Bounded checkpoint history is experimental, not smooth
continuous rewind. Emulator revisions, hardware implementations, serializer
algorithms and existing licenses are unchanged. Earlier milestone statements and
counts below are preserved historical checkpoints superseded by this feature.

Milestone 23 adds [contextual environment presentation](docs/EnvironmentProfiles.md): authored water/underwater optics, sky/clouds, weather/wind, foliage, source-event ground decals, material treatment and contextual lighting/audio through the existing renderer and mixer. Run `ModernRetro3dRenderer --environment-demo` for the owned showroom or `--environment-n64-demo` for the unchanged owned native game. Final Release and full Debug pass **78/78 each**, with 36 GPU tests and no reported Debug Vulkan validation errors. [Measured report](docs/Milestone23ImplementationReport.md) / [63-criterion and critical-test audit](docs/Milestone23CompletionAudit.md) / [techniques and limits](docs/EnvironmentRendering.md).

Original remains the default. Environment profiles preserve emulator authority and distinguish verified observations from authored regions. Native save-state/rewind remains unavailable; the owned pool/climate and underwater preview are authored. Seven local retail cases qualify Original/fallback and explicit screen rain across 16,898 native frames, not reconstructed retail water/world/weather semantics. Reflection is environment-only, refraction is a screen-space approximation, and haze is not volumetric. No core, dependency pin or existing license changes are included. Final configurations and conditional acceptance are recorded in the report; older milestone totals below remain historical.

Milestone 22 adds [cinematic presentation](docs/CinematicPresentation.md): bounded HD video through Vulkan, source-controlled start/end/skip timing, the existing audio mixer and dialogue UI, authored camera tracks, private profiles and safe Original fallback. Run `ModernRetro3dRenderer --cinematic-demo` for the separate owned NES movie or `--cinematic-n64-demo` for the owned scripted 3D scene. Video decoding optionally uses the audited shared **FFmpeg 8.0.3** LGPL subset; decoder-enabled local packages include matching source and notices. [Measured report](docs/Milestone22ImplementationReport.md) / [55-criterion audit](docs/Milestone22CompletionAudit.md) / [owned source contracts](docs/CinematicHomebrew.md).

Original remains the default. Native scripts, controls, gameplay, timing and original PCM stay emulator-owned. Native save-state/rewind restoration and selective music suppression remain unavailable; retail cinematic identity, boundaries and dialogue are unverified. Seven local retail cases qualify original output and honest fallback, not retail FMV replacement. Existing cores, dependency pins, old fixtures and private saves are preserved. Previous milestone totals below remain historical checkpoints; final M22 configurations and limits are recorded in its report.

Final frozen-source Release passes **74/74 (273.33 s; 34 GPU tests)**. Final affected Debug passes **8/8 (223.41 s)** with Khronos/synchronization validation; a prior affected Debug run passes 17/17. The broader Debug checkpoint passes 73/74 with its single software-readiness test subsequently corrected and verified. Final app-free suites pass 20/20 without decoding and 25/25 with it. No observed Vulkan validation errors; native restoration and retail cinematic semantics remain unavailable.

Milestone 21 adds [audio remastering](docs/AudioRemastering.md): original-preserving buses, WAV/FLAC/Vorbis streaming, verified music/SFX events, loops and crossfades, optional spatial/environment presentation and private profile authoring. Run `ModernRetro3dRenderer --audio-demo` for the original NES audio demonstration, or `--console-demo n64` for the existing explorable spatial scene. [Measured report](docs/Milestone21ImplementationReport.md) / [57-criterion audit](docs/Milestone21CompletionAudit.md).

Final Release passes **69/69** (32 GPU tests), final headless Debug **19/19**, and final affected Debug audio checks **5/5**; an earlier M21 full Debug checkpoint passed **69/69**. Vulkan/synchronization logs report no validation errors. Original remains the default. Every current native core supplies mixed PCM, so **native selective suppression and save-state/rewind restoration are unavailable**. Retail semantic music/SFX IDs remain unverified; local qualification covers original PCM and explicit authored previews. Emulator cores, existing dependencies/licenses and private saves remain unchanged; only pinned permissive audio decoders and owned content are added. Older milestone totals and load/replay restrictions below are historical checkpoints.

Milestone 20 adds [Enhanced 2D sprites and HD interfaces](docs/Enhanced2DPresentation.md): independent texture/logical/visual dimensions, oversized variable frames, verified composite replacement and source-driven HUDs, menus, dialogue and bitmap text. Run `ModernRetro3dRenderer --ui-demo` for the original NES demonstration; **Enhanced 2D / UI** opens its authoring controls. [Measured report](docs/Milestone20ImplementationReport.md) / [55-criterion audit](docs/Milestone20CompletionAudit.md).

Full Release and Debug pass **63/63 each** (30 GPU tests); app-free Release passes **18/18**, with zero reported Debug Vulkan validation errors. Retail regressions and byte-identical native fallback for unavailable SMB UI are scoped in the report. Native save-state restoration and retail semantic UI reconstruction remain unavailable. Emulator cores, dependency revisions, existing licenses and notices are unchanged. Older milestone totals below remain historical.

Milestone 19 adds [performance and scheduling diagnostics](docs/PerformanceArchitecture.md), bounded catch-up, immutable geometry reuse, consecutive mesh instancing, shared skeletal calculations, faster sprite lookup and asynchronous CPU profile preparation. **F12** shows timing, backlog, publication age and resource use, with local report inspection/export. In matched original-fixture Release runs, 4,096-instance command recording falls 1.1973→.2198 ms and 2,048-sprite update 6.0071→1.0083 ms. GPU results are mixed; FIFO pacing and two retained comparison flags are documented. [Measured report and limits](docs/Milestone19ImplementationReport.md) / [61-criterion evidence audit](docs/Milestone19CompletionAudit.md).

Actual replacement stability runs cover 180.91 s of controlled N64 and 60.57 s of controlled PS1, with bounded application resources and frozen full-exposed-RAM/native-video/frame checks. Final Release/Debug pass **59/59 each** (28 GPU tests), and app-free Release **17/17**; Debug validation reports no errors. Twelve retail prefixes retain the same seven passes, two replay divergences and three load blocks on baseline/final. No emulator fixes, dependency upgrades or license changes are introduced. Physical display latency, process-wide leak freedom, multi-hour stability and unavailable retail character/world semantics remain unverified. [Development status](DEVELOPMENT_STATUS.md) records the scoped results; earlier totals below are historical.

Milestone 18 adds [skeletal character presentation](docs/CharacterPresentation.md): bounded glTF/GLB rigs, CPU/Vulkan skinning, playback and blending, compatible-rig retargeting, protected roots, joint attachments and reproducible 4/8/16-direction sprite baking with PNG export. F10 extends the existing Character and Sprite Baker tools; nine original profiles demonstrate mesh, sprite and retarget presentation in the mock, native N64 and native PS1 scenes. [Measured acceptance and limits](docs/Milestone18ImplementationReport.md) / [all 65 criteria](docs/Milestone18CompletionAudit.md).

Original N64/PS1 tests preserve full exposed RAM, native pixels and frame counts during presentation switches. Actual SMB display/scene and Ridge Racer title-model regressions pass within their existing scope. Verified retail character/animation mappings remain unavailable; original demonstrations do not establish commercial skeletal support. Emulator cores, dependency revisions and existing licenses remain unchanged. Earlier milestone totals below are historical checkpoints.

Final M18 checks: **Release 54/54**, **Debug 54/54**, including 25 GPU tests each, and **app-free 15/15**. Debug Vulkan/synchronization validation reports no errors. Original character atlas regeneration is byte-identical; the fresh extracted release passes all three profile/N64/PS1 smoke checks.

Milestone 17 adds a working [profile workbench](docs/ProfileWorkbench.md): evidence-aware readiness, bounded inactive drafts, seven reusable templates, a resumable F9 wizard, protected Save As, private revision history and safe local community packages. Final Debug and Release each pass **48/48**, including 23 GPU tests; the app-free build passes 12/12. The actual library campaign produces nine inactive drafts from twelve selected revisions, and a separate SMB profile adds six-checkpoint scene-selector evidence. [Measured results and limits](docs/Milestone17ImplementationReport.md) / [all 53 criteria](docs/Milestone17CompletionAudit.md). No emulator-core fixes, dependency upgrades or commercial-content publishing were introduced.

Milestone 16 now includes a [qualified retail PS1 title model and material replacement](docs/Milestone16Ps1ModelResults.md): all 560 quads, a captured model-frame camera, live native deformation and 12 held-out silhouette edges within two pixels. Primary Release passes 44/44; full Debug passes 43/43 with subsequent final affected checks. [Requirement audit and limits](docs/Milestone16CompletionAudit.md). The default verified profile library and original SDK are preserved; the standalone model pack names its separately qualified observation SDK.

Milestone 16's [implementation and measured acceptance](docs/Milestone16ImplementationReport.md) preserve explicit limits on native entity/world recovery and whole-game reconstruction. Shared association/grouping and replacement safeguards remove order-dependent continuity differences in six real games plus two additional input sequences. An explicit experimental SMB profile improves selected display-coordinate maximum error from 3.61 to 1 pixel, with 1.42 pixels on independent inputs. The earlier checkpoint passed Debug/Release 42/42, app-free native 24/24 and mock-only 9/9; current continuation qualification is linked above. The [campaign](docs/Milestone16Campaign.md) separates source candidates, native authority and partial coordinates from unverified commercial world/camera/animation recovery. F9 authors copied-observation ages; F10 explains replacement decisions. Emulator cores and game files remain unchanged.

Milestone 15's renderer diagnostics and scoped quality goal is [verified](docs/Milestone15CompletionAudit.md). Native-video references measure corrected sprite-group bounds on original and held-out inputs; F10 exposes source coverage and uncertainty. The [scope recovery](docs/Milestone15ScopeAudit.md) preserves emulator authority. General commercial semantics/world/camera recovery remain unverified. The November 20 [replacement-core review](docs/PS1CoreReview.md) restores ares PS1 as the active experimental backend and lifts the wait for another emulator; hardware-emulation repairs remain outside scope.

## Local commercial library and diagnostics

Version **0.14.0** adds local library discovery, exact cartridge/disc-set identities, isolated bounded batches, F11 library controls, F9/F10 authoring handoff and evidence-based correction candidates. Local GBA BIOS and NTSC-U PS1 CUE/BIN paths extend the existing backends. Commercial scenarios now exercise real user-supplied content; unsupported systems, uncertain semantic mappings and divergent replays remain explicit.

The measured NES sprite-bank correction removes source-pattern mismatches on an actual commercial scenario while preserving recorded inputs, selected RAM and native pixels. Paired neutral controls reduce incidental memory candidates without declaring them verified objects. No commercial content, firmware or extracted assets are included in public fixtures.

[Library and commands](docs/CommercialGameLibrary.md) / [Verified results and limits](docs/Milestone14Verification.md) / [Local data policy](docs/CommercialGameTesting.md).

## Compatibility and regression testing

Milestone 13 adds **F11**: an evidence-based game matrix, real-emulator scenario runner, rendering/object/memory diagnostics, failure recipes, privacy-aware report exports and regression history. The headless `mrr_compatibility_runner` and windowed `--compatibility-test` / `--compatibility-suite` use the existing recording/replay and profile runtime. Eight original homebrew families provide public scenarios. The public catalog retains 60 historical unpinned commercial planning records; actual local commercial revisions and results belong to the separate local catalog.

[Architecture](docs/CompatibilityArchitecture.md) / [Manifests and commands](docs/AutomatedRegressionTesting.md) / [Public fixtures](docs/PublicTestFixtures.md) / [Private testing](docs/CommercialGameTesting.md) / [Verification and limits](docs/Milestone13Verification.md).

## Reconstruction and asset authoring

Milestone 12 adds **F10**: evidence-preserving sprite grouping/tracking, qualified geometry clustering, asset/signature libraries, explainable suggestions, reviewed tile-to-3D packs, and authorized static/mesh-pose baking into 4/8/16-direction sprites. Review, correct, export and reload visual profiles while original emulation owns gameplay/collision.

Run `ModernRetro3dRenderer.exe --nes-demo` and open F10, or `--reconstruction-smoke 2d` (`reuse`, `n64`, `ps1`) for private end-to-end fixtures. F9 discovery and prior console modes remain available.

[Workspace](docs/ReconstructionWorkspace.md) / [Examples](examples/reconstruction/README.md) / [Baking and limits](docs/SpriteBaking.md) / [Measured verification](docs/Milestone12Verification.md).

## Game analysis and profile authoring

Milestone 11 adds a local analysis workspace to the eight existing console families. Press **F9** after loading a cartridge to scan typed RAM snapshots, run labeled controller trials, rank candidates, inspect object/graphics associations, author camera/animation mappings, record/replay observations and export exact-ROM declarative profiles with replacement assets. Reviewed complete mappings activate live without resetting gameplay or changing emulator RAM.

```powershell
ModernRetro3dRenderer.exe --nes-demo
ModernRetro3dRenderer.exe --analysis-smoke
```

The Vulkan acceptance discovers original-homebrew coordinates before consulting their known map, checks later hardware observations, associates an enemy, assigns animation/assets and reloads JSON. Heuristics preserve ambiguity; arbitrary-game reverse engineering is not guaranteed. [Authoring](docs/ProfileAuthoring.md) / [Discovery](docs/MemoryDiscovery.md) / [Architecture](docs/GameAnalysisArchitecture.md) / [Replay](docs/ReplayAndDeterminism.md) / [Interchange](docs/ModernRetroToolInteroperability.md) / [Verified status](DEVELOPMENT_STATUS.md)

## PlayStation 3D demonstration

Milestone 10 runs an original PS1 homebrew game in pinned ares v148, captures real GPU/GTE/VRAM/DMA observations, and verifies a metadata-assisted world and camera through the shared N64/PS1 scene pipeline. Switch live between native pixels, recovered geometry, modern meshes, animated directional sprites and hybrid characters. Separate source-order and modern-depth profiles expose the PS1 ordering distinction; gameplay stays in the emulated program.

```powershell
ModernRetro3dRenderer.exe --console-demo ps1
ModernRetro3dRenderer.exe --console-smoke ps1
```

The included original reset stub needs no Sony BIOS or proprietary SDK. Scope is the original bare-metal EXE family; this is not retail-disc or arbitrary PS1 world recovery. [Integration and limits](docs/PS1Integration.md) Ã‚Â· [Controls and fixtures](docs/PS1HomebrewDemo.md) Ã‚Â· [Shared architecture](docs/Shared3DGraphicsArchitecture.md) Ã‚Â· [Verified results](DEVELOPMENT_STATUS.md)

## Nintendo 64 3D demonstration

Milestone 9 runs an original N64 game in pinned ares v148 and reconstructs its submitted 3D geometry through the existing Vulkan renderer. The ROM owns analog X/Z movement, jumping, collision, two enemies, combat, health, pickup and camera controls. Switch the same running game between native framebuffer, **Original Geometry / Modern Renderer**, modern meshes, directional sprites and hybrid profiles.

```powershell
ModernRetro3dRenderer.exe --console-demo n64
ModernRetro3dRenderer.exe --console-smoke n64
```

Left stick/arrows move; Space/Z jumps; X or Shift attacks; J/L orbit the original camera and I/K change distance. F7 changes comparison view, F8 opens capture diagnostics, P pauses and `.` steps. Free/orbit inspection cameras, wireframe/normals/axes/bounds and existing profile save-copy authoring are available.

The verified scope is the original `MRRN64` direct-boot cartridge and `MRR-RSP-1` graphics path. This does not establish retail N64, F3DEX or arbitrary microcode support. Native N64 video uses a separate paraLLEl-RDP Vulkan context; a compatible Vulkan driver is required. Existing 2D consoles remain supported. [Build/run](docs/Building.md) Ã‚Â· [N64 integration](docs/N64Integration.md) Ã‚Â· [Verified results](DEVELOPMENT_STATUS.md) Ã‚Â· [Compatibility](docs/CompatibilityMatrix.md)

ModernRetro3dRenderer is the foundation for a local, emulator-driven Vulkan renderer. The emulation backend owns input, timing, gameplay and collisions. A decoder publishes frame-numbered snapshots, which the renderer uses to reconstruct and present a scene. Official releases are intended to remain free. Original project source and procedural demo content are licensed under MIT.

## Demos

The **3D arena** opens by default. Explore an open courtyard, stepped platforms, and an enclosed corridor. Fight patrol, ranged, and flying robots, collect crystals, and activate the checkpoint and gate. The same 60 Hz gameplay runs with sprite, mesh, or mixed characters. [Arena guide](docs/Arena.md)

The earlier **hybrid platformer**, **mesh platformer**, **screen-space platformer**, and **scripted courtyard** remain available. The presentation panel exposes camera settings, sprite frames, atlas inspection, depth controls, and filtering. [Sprite rendering](docs/SpriteIn3D.md) Ã‚Â· [Atlas format](docs/SpriteAtlasFormat.md)

Use **Theme** in the arena to switch between original meshes, retro directional sprites, and the industrial hybrid with replacement geometry and textures. **Inspect profiles** shows which rule selected each replacement and can save a new theme copy. [Profile authoring](docs/ProfileFormat.md)

## Modern rendering

Launch `ModernRetro3dRenderer.exe --graphics-demo` for the material and lighting showroom. It demonstrates metallic-roughness PBR, directional/point/spot lights, directional and spot shadow maps, HDR, bloom, fog, environment reflections and particles. Orbit the camera and edit the settings in **Graphics**.

The arena's **Lit Sprite World** and **PBR Mesh World** themes apply the same pipeline to the playable mock game. The NES **Modern Lighting** theme applies it to live Signal Yard gameplay with original/replacement comparison. Four quality presets, diagnostic views, sprite shadows and saved user settings are available. Retro themes retain their existing presentation.

Hardware ray-tracing features are detected. The implemented shadow renderer uses raster maps. [Rendering architecture](docs/RenderingArchitecture.md) Ã‚Â· [Materials](docs/PBRMaterials.md) Ã‚Â· [Graphics presets](docs/GraphicsPresets.md) Ã‚Â· [Verified status](DEVELOPMENT_STATUS.md)

## Game Boy emulation

Build with the optional SameBoy v1.0.5 adapter, then launch `ModernRetro3dRenderer.exe --gb-demo`. **Sky Dock** is an original Game Boy platformer that runs inside SameBoy. The default comparison places the original LCD image beside enhanced 2D. Select **Sky Dock Ã‚Â· Sprites in 3D** or **Sky Dock Ã‚Â· Full 3D** from **Theme** while the ROM runs.

Use the arrow keys or A/D to move, Z/Space for Game Boy A, X for B, Return for Start, and Backspace for Select. The gamepad uses D-pad or the left stick for movement and the south/east buttons for A/B. **F7** cycles the source, replacement, and side-by-side views. **Memory**, **Graphics**, and **Alignment** inspect the same completed frame. **F6** reloads the active theme.

Use `--rom PATH` or the **Load ROM** panel for another local cartridge image. A ROM without a verified decoder runs with native video, controls and audio when an output device is available. The profile engine recognizes Sky Dock by exact SHA-256. [SameBoy setup](docs/SameBoyAdapter.md) Ã‚Â· [Original ROM](docs/HomebrewTestROM.md) Ã‚Â· [Frame synchronization](docs/FrameSynchronization.md)

## NES and Famicom emulation

Build with the optional ares v148 adapter and launch `ModernRetro3dRenderer.exe --nes-demo`. **Signal Yard** is an original NES platformer. Its ROM controls movement, deck collision, the patrol, pickup and camera. The console panel compares the actual 256Ãƒâ€”240 NES image with enhanced 2D, sprites in 3D or full 3D. Use the same move and jump controls as Sky Dock, **Theme** to switch presentation, and **F7** to cycle the view. [NES controls and inspection](docs/NESIntegration.md) Ã‚Â· [Original ROM and layout](docs/NESHomebrewDemo.md)

Build with both SDKs to switch between NES and Game Boy cartridges from the same panel. The loader recognizes supported cartridge headers or accepts `--backend` and `--system` overrides after `--rom PATH` or a demo option. The NES adapter supports legacy iNES NROM with CHR ROM. NTSC-U has the three Signal Yard themes, and `famicom` and `nes-pal` provide original video with regional timing. [Build setup](docs/Building.md) Ã‚Â· [Cartridge and region limits](docs/AresAdapter.md)

## Master System, Genesis, SNES and Game Boy Advance

The optional ares build also runs **Signal Relay**, an original platformer built for four consoles. Each port drives enhanced 2D, sprite characters in 3D, and full 3D presentation from the running cartridge. The default split view pairs native video with the selected theme. Unmatched ROMs within the adapter's media scope use original output.

```powershell
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe --console-demo master-system
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe --console-demo genesis
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe --console-demo snes
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe --console-demo gba
```

Use arrows or A/D to move and Z or Space to jump. Open **Controller bindings** to change keyboard or gamepad buttons for this session. **F7** changes the comparison view, **F8** opens the graphics inspector, and **Alignment** overlays object anchors. On GBA, hold Select (Backspace by default) to see the Mode 3 diagnostic. Regional aliases and media limits are listed in the compatibility matrix. [Build setup](docs/Building.md) Ã‚Â· [Compatibility matrix](docs/CompatibilityMatrix.md) Ã‚Â· [Original ROMs](docs/HomebrewTesting.md)

| Control | Action |
| --- | --- |
| `W` / `A` / `S` / `D`, `Shift`, `Space` | Move in the arena, run, and jump |
| `F` / `X` / `E` | Melee, shoot, and interact in the arena |
| `U` / `N`, `I` / `K` | Rotate and pitch the arena follow camera |
| `A` / `D` or arrow keys, `Space` | Move and jump in the platformer |
| `F2` / `F3` / `F4` / `F5` | Hybrid platformer / screen-space platformer / scripted courtyard / playable arena |
| `F6` | Refresh the catalog and reload the active theme |
| `M` | Cycle sprite, mesh, and mixed characters in the arena. Toggle sprites and meshes in the platformer. |
| `C` | Cycle follow, fixed side, fixed 3D and free camera |
| `O` | Switch perspective and orthographic projection |
| `Home` / `End`, `J` / `L`, `PgUp` / `PgDn` | Arena free camera dolly, strafe, and height |
| `V` / `T` / `G` | Toggle logical resolution, texture filter, or debug guides |
| `P` | Pause or resume |
| `.` | Advance one frame while paused |
| `R` | Reset |
| `F1` | Toggle the overlay |
| `F12` | Toggle performance recording, timing/resource diagnostics and local reports |
| `Esc` | Quit |

## Game saves, controllers and launch checks

The console includes private native game-save and PS1 memory-card management,
durable controller profiles, independent supported native ports and launch
checks in the existing game library. Game saves, remaster projects and machine
states are separate. See [Game Saves](docs/GameSaves.md),
[Controller Profiles](docs/ControllerProfiles.md) and [Launch Preflight](docs/LaunchPreflight.md).

Ordered disc metadata and normal native tray operations are available through
the existing library and console. Disc content/card continuity is measured,
but complete PS1 visual continuation remains partially qualified. N64 and
retail/disc PS1 production save states remain disabled. The
[capability matrix](docs/GameProgressCapabilities.md) lists the tested bounds
and remaining integration limits; configuration success is no full-game certificate.

## Build and run

Use Windows x64, Visual Studio 2022 Build Tools with the C++ workload and a Windows SDK, CMake 3.28+, Python 3, Ninja, and a Vulkan-capable driver. The Vulkan SDK is optional. From an x64 Developer PowerShell at the repository root, run the development script or use the equivalent CMake commands below. [Full build instructions](docs/Building.md)

```powershell
cmake --preset ninja
cmake --build out/build/ninja --config Debug --parallel
ctest --test-dir out/build/ninja -C Debug --output-on-failure
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe
```

Use `.\tools\dev.ps1 -Ninja` to configure, compile and test together. Add `-CoreOnly` for tests without graphics or `-GpuTest` for the windowed replay and framebuffer tests. Keep the built `assets/demo/` and `profiles/` directories beside the executable. See [Development status](DEVELOPMENT_STATUS.md) for verified configurations.

```powershell
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe --validate-profile profiles/visuals/arena-hybrid.json
```

Use `--profiles ROOT` to load a different local profile library. The core-only build provides `mrr_profile_check.exe` for validation without the graphics stack.

## Rendering modes

| Mode | Presentation | Status |
| --- | --- | --- |
| A | 2D games with enhanced 2D visuals | Sky Dock, Signal Yard and Signal Relay with replacement sprites and aligned 2D tiles |
| B | 2D gameplay with sprites in 3D environments | All six console demo profiles have animated sprites and reconstructed ground and decks |
| C | 2D gameplay with 3D characters and environments | All six console demo profiles have original replacement models and lit scenery |
| D | 3D gameplay with directional sprites in explorable 3D environments | Playable mock 3D arena with combat and live representation switching |
| E | 3D gameplay with retro 2D-style visuals | Retro arena theme with directional sprites and a virtual canvas |
| F | 3D gameplay with enhanced 3D visuals | Arena themes with static replacement meshes and sampled materials |

See [Rendering modes](docs/RenderingModes.md) for scope and [the roadmap](docs/DevelopmentRoadmap.md) for the next implementation task. Follow [CONTRIBUTING.md](CONTRIBUTING.md) for development and asset guidelines.
