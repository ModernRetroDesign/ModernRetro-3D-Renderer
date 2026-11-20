# ModernRetro3dRenderer

Milestone 15's renderer diagnostics and scoped quality goal is [verified](docs/Milestone15CompletionAudit.md). Native-video references measure corrected sprite-group bounds on original and held-out inputs; F10 exposes source coverage and uncertainty. The [scope recovery](docs/Milestone15ScopeAudit.md) preserves emulator authority. General commercial semantics/world/camera recovery remain unverified; emulator-core repairs and further PS1 retail expansion remain outside the current scope.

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

Milestone 11 adds an offline analysis workspace to the eight existing console families. Press **F9** after loading a cartridge to scan typed RAM snapshots, run labeled controller trials, rank candidates, inspect object/graphics associations, author camera/animation mappings, record/replay observations and export exact-ROM declarative profiles with replacement assets. Reviewed complete mappings activate live without resetting gameplay or changing emulator RAM.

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

ModernRetro3dRenderer is the foundation for an offline, emulator-driven Vulkan renderer. The emulation backend owns input, timing, gameplay and collisions. A decoder publishes frame-numbered snapshots, which the renderer uses to reconstruct and present a scene. Official releases are intended to remain free. Original project source and procedural demo content are licensed under MIT.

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
| `Esc` | Quit |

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
