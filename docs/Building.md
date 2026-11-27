# Building

The installed application is [local-only](LocalOnly.md). CMake/developer dependency
downloads described here occur during development, not application operation.
Use local pinned archives/source overrides to build without internet access.

## Automatic Debug compilation

The prepared [Windows Debug Actions workflow](GitHubDebugBuilds.md) uses genuine
MSVC Debug/PDB options on a hosted Windows runner. Its public configuration builds
the application/shared code without native SDKs; a separately prepared runner
supports automatic emulator-enabled compilation. It is build-only and does not
replace Release/Debug regression or Vulkan qualification. GitHub execution remains
unverified until the workflow is published and its actual result is observed.

## Reviewed release packages

Build `mrr_release` with `--config Release` to create a fresh local Windows runtime directory and ZIP with full notices, an explicit public-file allowlist and a SHA-256 manifest. Use the printed archive path; the shared developer output directory may retain private authoring data and tests. Existing private files are preserved and never collected by the release target. See [release packaging and verification](ReleasePackaging.md). No emulator/dependency version or existing license changes are involved.

## Milestone 17 workbench verification

Existing native configurations also build `mrr_profile_workbench` and `mrr_profile_exchange`; no new runtime dependency is required. `profile_workbench` tests evidence/readiness, drafts, templates, wizard persistence, packages and revisions. `profile_workbench_schemas` independently validates the new schemas and seven examples with the existing optional Python jsonschema tool. `profile_batch_native` runs isolated original-NES child processes for failure isolation, resume, timeout and cancellation. `profile_m17_smb_scene_reference` validates the separate opt-in commercial metadata profile without requiring a commercial ROM.

```powershell
cmake --build out/build/verified --config Release --parallel 8
ctest --test-dir out/build/verified -C Release --output-on-failure
cmake --build out/build/verified --config Debug --parallel 8
ctest --test-dir out/build/verified -C Debug --output-on-failure
```

Use `-C` with Ninja Multi-Config. The M17 checkpoint registered 48 tests, including 23 GPU-labelled tests; release packaging adds two checks for a current combined total of 50. App-free or unavailable-native configurations register fewer tests. The Debug validation environment uses the installed local validation layer, `VK_LAYER_VALIDATE_SYNC=1`, `VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation` and the established implicit-layer exclusion. Keep actual device/layer availability in the test evidence. Do not replace native tests with mock-only results. See [results](Milestone17ImplementationReport.md) and [authoring commands](ProfileWorkbench.md).

## Milestone 13 compatibility

Native configurations build `mrr_compatibility_runner` and register separate GB, ares 2D, N64 and PS1 scenarios when their SDK/fixture targets exist. The runner needs no SDL or application renderer; the native N64 core still needs its paraLLEl-RDP Vulkan device. Mock-only configurations still build the compatibility core tests. `BUILD_TESTING` adds isolated acceptance support; with the windowed app and `MRR_ENABLE_GPU_TEST`, CTest also runs `--compatibility-acceptance` on real Vulkan. Build native targets serially in the verified Ninja Multi-Config workspace (`--parallel 1`).

`tools/compatibility_ci.ps1 -BuildDirectory out/build/verified -Configuration Release -RequireNative` checks all eight public native scenarios and rejects skipped/blocked coverage. Add `-Gpu` only on a prepared graphical validation runner. The public GitHub workflow always runs the app-free core; its manually dispatched native lane requires repository variables for pinned local SDK/tool/archive paths and the `mrr-native` runner label. Cloud workflow execution itself is unverified until actually dispatched.

See [commands](AutomatedRegressionTesting.md), [manifests](CompatibilityTestManifests.md), [reports](CompatibilityReporting.md) and [verification](Milestone13Verification.md).

## PlayStation and shared MIPS toolchain

`tools/build_ares.ps1` now builds PS1/m68hc05 and checked observer overlays alongside retained cores, using the same three hash-verified source archives. No PS1 BIOS download, PSn00bSDK installation, GCC or disc-image tool is required for the included bare-metal EXE. The legacy `MRR_N64_ZIG` CMake option supplies pinned Zig 0.14.1 for both original 3D homebrews; LLVM 20.1.8 supplies LLD/objcopy/nm. From an x64 Visual Studio Developer PowerShell with Ninja, Python and the existing dependency archives:

```powershell
.\tools\build_ares.ps1 -AresArchive out/archives/Ares.tar.gz -Cc65Archive out/archives/cc65-V2.19.tar.gz -WlaArchive out/archives/WlaDx-v10.7.tar.gz -LlvmBin out/tools/llvm-20.1.8/bin -Destination out/ares-m10-repro
cmake -S . -B out/build/ps1 -G "Ninja Multi-Config" -DMRR_ARCHIVE_DIR="$PWD/out/archives" -DMRR_ARES_SDK="$PWD/out/ares-m10-repro/sdk" -DMRR_ARES_LLVM_DIR="$PWD/out/tools/llvm-20.1.8/bin" -DMRR_N64_ZIG="$PWD/out/tools/zig-0.14.1/zig-x86_64-windows-0.14.1/zig.exe" -DMRR_ENABLE_GPU_TEST=ON
cmake --build out/build/ps1 --config Release --parallel 8
ctest --test-dir out/build/ps1 -C Release --output-on-failure
.\out\build\ps1\Release\ModernRetro3dRenderer.exe --console-demo ps1
```

Choose a new SDK destination when reproducing a build. Add existing SameBoy options to test both adapters. `mrr_ps1_homebrew` builds the EXE, map and symbols under `homebrew/ps1/`; `ps1_native` needs no Vulkan device. The complete combined configuration has 19 CTest entries including `vulkan_ps1`. For a graphics-free configuration run CPU-only tests with `ctest ... -LE gpu`; the optional N64 native test remains separately labeled GPU.

For intentional game edits, build into `out/ps1-homebrew` with `homebrew/build_ps1_demo.py`, then run `python tools/generate_ps1_profiles.py` and review the new exact hash/profiles. Ordinary builds require the committed digest and fail on drift. `tools/benchmark_ps1.py --exe <Release executable>` runs three unpaced smokes with Windows memory sampling. Runtime packaging keeps existing notices/assets/profiles plus the original PS1 EXE under `assets/homebrew`. Shared runtime copies are serialized to avoid concurrent DLL replacement by separate test packaging targets.

## Milestone 9 N64 build and verification

Use an x64 Visual Studio Developer PowerShell and the existing pinned LLVM 20.1.8, CMake/Ninja, Python and source archives. Rebuild the ares SDK after this milestone: the C ABI adds N64 axes/capture control and the SDK now requires `LICENSE.N64`.

```powershell
./tools/build_ares.ps1 -AresArchive out/archives/Ares.tar.gz `
  -Cc65Archive out/archives/cc65-V2.19.tar.gz -WlaArchive out/archives/WlaDx-v10.7.tar.gz `
  -LlvmBin out/tools/llvm-20.1.8/bin -Destination out/ares-v148-n64
./tools/prepare_n64_toolchain.ps1 -ZigArchive out/archives/zig-0.14.1-windows.zip `
  -Destination out/tools/zig-n64
cmake -S . -B out/build/ninja -DMRR_ARES_SDK="$PWD/out/ares-v148-n64/sdk" `
  -DMRR_ARES_LLVM_DIR="$PWD/out/tools/llvm-20.1.8/bin" `
  -DMRR_N64_ZIG="$PWD/out/tools/zig-n64/zig-x86_64-windows-0.14.1/zig.exe" `
  -DMRR_ENABLE_GPU_TEST=ON
cmake --build out/build/ninja --config Debug --parallel 8
ctest --test-dir out/build/ninja -C Debug --output-on-failure
cmake --build out/build/ninja --config Release --parallel 8
ctest --test-dir out/build/ninja -C Release --output-on-failure
./out/build/ninja/Release/ModernRetro3dRenderer.exe --console-demo n64
```

The official Zig archive URL is `https://ziglang.org/download/0.14.1/zig-x86_64-windows-0.14.1.zip`; its SHA-256 is pinned in the preparation script. Supply the archive locally; the script verifies it before extraction. Zig 0.14.1 supplies its MIPS backend because the installed LLVM Windows native compiler lacks MIPS targets. The ROM uses a VR4300-compatible MIPS II/o32 subset. CMake builds `mrr_n64_homebrew`, packages the ROM and all three SDK notices, and registers `n64_native` plus `vulkan_n64`. Omit `MRR_N64_ZIG` to retain earlier-console builds without compiling/registering the N64 fixture tests.

Standalone ROM reproduction:

```powershell
python homebrew/build_n64_demo.py --zig out/tools/zig-n64/zig-x86_64-windows-0.14.1/zig.exe `
  --objcopy out/tools/llvm-20.1.8/bin/llvm-objcopy.exe `
  --lld out/tools/llvm-20.1.8/bin/ld.lld.exe --out out/n64-homebrew
python tools/generate_n64_profiles.py
```

The build verifies entry point, IMEM program DMA alignment, BSS bounds and ROM size, and emits linker map/symbol files. Ordinary CMake builds verify the output SHA-256 against the committed game profile before publishing the ROM. Regenerate hash-scoped profiles only after intentional source changes. Native N64 graphics and windowless N64 tests require a paraLLEl-compatible Vulkan driver. N64's pinned software RDP is not a 3D fallback. Earlier combined graphics-free tests remain separate. In restricted desktop sandboxes, compiler cache/temp renames and profile save-copy hard links can require the existing build/test execution permission.

Final verification used a fresh SDK from all three hash-verified archives, Debug 17/17, Release 17/17, combined graphics-free Release 4/4 and mock-only Release 2/2. Keep each executable's profiles, assets, emulator DLLs, shaders and license notices together. [N64 scope](N64Integration.md) Â· [Compiler/license audit](DependencyAudit.md)

## Advanced rendering verification

```powershell
cmake --build out/build/ninja --config Debug --parallel
ctest --test-dir out/build/ninja -C Debug -V -R 'foundation|vulkan_graphics|vulkan_profiles|vulkan_ares'
& ./out/build/ninja/Debug/ModernRetro3dRenderer.exe --graphics-demo
python tools/generate_materials.py
```

Keep the executable's profiles, assets, native emulator DLLs and license notices together. The build also publishes development SPIR-V under `shaders/` for the advanced reload button. Embedded shader fallbacks are available when those files are absent. Shader interface changes require rebuilding matching host structures. [Renderer controls](RendererDebugging.md) Â· [Performance tests](PerformanceProfiling.md)

## Prerequisites

- Windows 10 or 11 x64, Visual Studio 2022 Build Tools with MSVC x64 and a full Windows SDK, and CMake 3.28 or later.
- A display and Vulkan driver for the windowed demo. The app uses core Vulkan 1.0 with `VK_KHR_swapchain` and requires a queue that can both draw and present to the SDL window.
- Optional Ninja for the `ninja` and `ninja-core` presets. Run them from an x64 Developer PowerShell so `cl`, the SDK tools and import libraries are available.
- Python 3 for generating the pinned glslang compiler's header. A local `MRR_GLSLANG` override removes this build requirement.
- Optional Vulkan SDK or separately installed Khronos validation layer for Debug validation. The app discovers the layer at startup. To use a local extraction, point `VK_LAYER_PATH` at the folder containing `VkLayer_khronos_validation.json` and keep its DLL at the path declared in that manifest.

## Compile and test

Milestone 8 adds `--graphics-demo` and the `vulkan_graphics` CTest entry. The advanced path requires sampled depth, two float color attachments and RGBA16F sampling, blending and linear filtering. These capabilities are checked per GPU. The legacy renderer remains available on the established Vulkan baseline. Advanced rendering currently uses single-sample targets. Ray tracing has capability reporting and raster fallback.

```powershell
.\tools\dev.ps1 -Ninja
.\tools\dev.ps1 -Ninja -Configuration Release
.\tools\dev.ps1 -Ninja -CoreOnly
.\tools\dev.ps1 -Ninja -GpuTest
```

The Ninja executable is at `out/build/ninja/<configuration>/ModernRetro3dRenderer.exe`. Omit `-Ninja` to use the Visual Studio generator, which writes to `out/build/windows/<configuration>/ModernRetro3dRenderer.exe`. Keep `assets/demo/` and `profiles/` beside the executable when copying it. If the atlas fails to load, the interactive application reports the error and opens the arena with mesh characters.

`MRR_ENABLE_GPU_TEST=ON` registers four foundation GPU tests and adds six emulator GPU tests when both optional adapters are configured. Run them on an interactive desktop with a usable Vulkan surface. CTest disables implicit Vulkan layers to avoid overlay and capture conflicts. Debug still loads Khronos validation when available and fails on reported errors.

| Test | Application option | Coverage |
| --- | --- | --- |
| `foundation` | Headless `mrr_tests` | Mock replays, sprite and camera math, profile validation, precedence and fallbacks, staged reload, and deterministic gameplay across theme changes |
| `profile_cli` | Headless `mrr_profile_check --validate-profile` | System and game references, rules, and local assets in the hybrid theme |
| `vulkan_smoke` | `--smoke` | SDL input, 130 presentations, resizing, the platformer variations, scripted courtyard and simulation controls |
| `vulkan_sprites` | `--sprite-smoke` | PNG validation, texture lifetime, and framebuffer checks for animation, occlusion, blending, filtering, scaling, and arena contact shadows. Requires swapchain transfer-source usage. |
| `vulkan_arena` | `--arena-smoke` | SDL virtual controller axes and action edges, 146 arena presentations, movement, combat input, camera and representation changes, pause, step, reset and resize |
| `vulkan_profiles` | `--profile-smoke` | Three themes, directional sprites, framebuffer differences from replacement meshes and sampled albedo, stable handles on reload, and failed activation rollback |

```powershell
ctest --test-dir out/build/ninja -C Debug -LE gpu --output-on-failure
ctest --test-dir out/build/ninja -C Debug -L gpu --output-on-failure
```

The `windows-core` and `ninja-core` presets build the C++ mock, scene reconstruction, atlas parser and doctest suite without graphics dependencies. The full app embeds its compiled SPIR-V and generates its level geometry at runtime. The original atlas is tracked under `assets/demo/`. Run `python tools/generate_demo_atlas.py` to regenerate it after editing the source.

## Offline dependencies

The first online configure downloads pinned archives listed in [Dependencies.cmake](../cmake/Dependencies.cmake). To start from a fresh build directory with no network access, put those archives in one local folder as `SDL3.tar.gz`, `VulkanHeaders.tar.gz`, `Volk.tar.gz`, `ImGui.tar.gz`, `Doctest.tar.gz`, `Glslang.tar.gz`, and `Json.tar.gz`, then set `-D MRR_ARCHIVE_DIR=<absolute path>` or pass `-ArchiveDirectory` to the development script. CMake checks every archive against its pinned SHA-256 digest. The core-only test build needs `Json.tar.gz` and `Doctest.tar.gz`.

The pinned glslang executable builds automatically. With a locally available SDK compiler, pass `-D MRR_GLSLANG=<absolute path to glslang.exe>` to CMake to skip building glslang from source. This is a build tool override. The app runs offline after compilation.

## Game Boy build

Build the pinned upstream SameBoy DLL, public headers, and open DMG and CGB boot images with [the Windows adapter setup](SameBoyAdapter.md). Supply `-SameBoyRoot`, `-SameBoyLlvmDir` and `-RgbdsDir` to `tools/dev.ps1`. CMake verifies the boot ROMs, assembles the original homebrew, and copies `libsameboy.dll`, `LICENSE.SameBoy` and `assets/homebrew/skydock.gb` beside the executable. Keep them with the existing demo atlas and profile library. The SameBoy build works with `-CoreOnly` for a graphics-free integration suite. The default build with an empty SameBoy root continues to run the mock demos.

| Additional test | Coverage |
| --- | --- |
| `sameboy_headless` | Boot and reset, cartridge errors and exact identity, ROM input and audio, telemetry, banked memory, battery buffers, and deterministic replay |
| `vulkan_sameboy` | Keyboard events, actual emulator pixels, streaming texture, all three Sky Dock profiles, camera and tile alignment, and state continuity |

If the Visual Studio generator reports `LNK1104` for `ucrtd.lib`, verify the SDK's x64 UCRT and UM library folders and the x64 Developer Shell's `LIB`, `INCLUDE`, and `PATH`. The Ninja preset also works with those paths configured explicitly.

## ares cartridge systems

Use an x64 Visual Studio Developer PowerShell with Ninja, the Windows SDK, Python 3, and LLVM 20.1.8 with Clang and LLD. Store the three pinned source archives locally. The build script verifies their SHA-256 digests, extracts into a new destination, and produces the shared native SDK and the five assembler/linker tools. [ares v148 archive](https://codeload.github.com/ares-emulator/ares/tar.gz/refs/tags/v148) Â· [cc65 V2.19 archive](https://codeload.github.com/cc65/cc65/tar.gz/refs/tags/V2.19) Â· [WLA-DX v10.7 archive](https://codeload.github.com/vhelin/wla-dx/tar.gz/refs/tags/v10.7) Â· [LLVM 20.1.8](https://github.com/llvm/llvm-project/releases/tag/llvmorg-20.1.8)

```powershell
.\tools\build_ares.ps1 -AresArchive out/archives/Ares.tar.gz -Cc65Archive out/archives/cc65-V2.19.tar.gz -WlaArchive out/archives/WlaDx-v10.7.tar.gz -LlvmBin out/tools/llvm-20.1.8/bin -Destination out/ares-v148-m7
.\tools\dev.ps1 -Ninja -AresSdk out/ares-v148-m7/sdk -AresLlvmDir out/tools/llvm-20.1.8/bin -GpuTest
.\out\build\ninja\Debug\ModernRetro3dRenderer.exe --console-demo genesis
```

Use absolute `MRR_ARES_SDK` and `MRR_ARES_LLVM_DIR` paths for a direct CMake configure. The script resolves its paths before invoking CMake. Add the SameBoy options to enable both backends. `-CoreOnly` supports either or both adapters. The default mock build uses neither. A separate build path or clearing `MRR_ARES_SDK` and `MRR_SAMEBOY_ROOT` removes the optional backends from an existing cache.

The app build assembles or compiles the original ROMs into the build's `homebrew/` directory with their maps and symbols. It verifies hashes and linker symbols before publishing each ROM. To build just the four Signal Relay ports and the SNES diagnostic, run `cmake --build out/build/ninja --config Debug --target mrr_relay_homebrew`. For a portable build keep `mrr_ares_native.dll`, `LICENSE.Ares`, `LICENSE.ymfm`, the packaged `assets/homebrew/` directory, the demo atlas and the profile library beside the executable.

| Additional test | Coverage |
| --- | --- |
| `ares_headless` | All five core families, model switches, deterministic gameplay, frame/memory alignment, palette and sprite decoding, Genesis planes, SNES Mode 1 and Mode 7, and GBA affine and bitmap diagnostics |
| `vulkan_ares` | Actual ares pixels, original/replacement/split output, three themes, live state continuity, tile alignment, input, framebuffer fallback and switches through all five ares families. With both adapters the session also switches through SameBoy. |
| `vulkan_master_system`, `vulkan_genesis`, `vulkan_snes`, `vulkan_gba` | Original framebuffer readback, enhanced 2D, hybrid 2.5D and full 3D profiles, keyboard and virtual gamepad, tile and camera alignment, unmatched-ROM fallback |

Local MSVC PDB service conflicts can be worked around by configuring `-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded`. This uses embedded object-file debug information. [Homebrew and inspection](HomebrewTesting.md) Â· [Build inputs and notices](DependencyAudit.md)

## Milestone 11 verification

Version 0.11.0 uses the existing toolchain/SDKs. Build Debug and Release, then run ctest --test-dir BUILD -C Debug --output-on-failure (and Release). Core-only builds include game_analysis. Native app builds add analysis_native and GPU-labeled analysis_n64 when their original fixtures are available. GPU builds add vulkan_analysis (--analysis-smoke), which creates a private profile copy and evidence under ignored out/m11-authoring-smoke relative to its working directory.

The current M16 combined tree is `out/build/verified` with the separately qualified `out/m16-observation-sdk`; the earlier SDK and primary binaries/cache remain preserved. See [the M16 source review](Milestone16Ps1SourceReview.md) for exact identity and scope. Older pre-PS1 DLLs have a different instrumentation ABI. Analysis itself does not link SDL/Vulkan; MRR_BUILD_APP=OFF verifies that boundary. GPU tests require an actual presentable device and validation layers. Optional companion exchange testing uses its existing local .NET 10 runtime/binary without downloading/building it. [Interchange verification](ModernRetroToolInteroperability.md).

## Milestone 12 reconstruction

Version 0.12.0 uses the existing SDK/toolchain. Core-only builds compile recognition, signatures, matching, generation, baking and reconstruction tests without SDL/Vulkan or emulator internals. Native tests add reconstruction_native, reconstruction_n64 and reconstruction_ps1; the latter two use existing native GPU facilities. GPU-enabled combined builds add four reconstruction Vulkan workflows.

```powershell
cmake --build out/build/verified --config Debug
ctest --test-dir out/build/verified -C Debug --output-on-failure
cmake --build out/build/verified --config Release
ctest --test-dir out/build/verified -C Release --output-on-failure
out/build/verified/Debug/ModernRetro3dRenderer.exe --reconstruction-smoke 2d
# Also: reuse, n64, ps1
```

Acceptance creates private profiles/assets and captures beneath ignored out/m12-reconstruction-smoke relative to the working directory. The ordinary catalog is preserved. Keep homebrew assets and notices beside the executable. Target mrr_reconstruction_homebrew builds/verifies the separate composite ROM; its source macro leaves the base ROM identical. [Workspace](ReconstructionWorkspace.md) / [verification](Milestone12Verification.md).

## Milestone 14 local campaigns

Native builds also provide library discovery/batching and `game_library` tests. The existing ares bridge now supports bounded NES 2.0/common mapper layouts, explicit locally supplied GBA BIOS and validated NTSC-U PS1 CUE/BIN sets. Rebuild the bridge from the same pinned source before building the updated adapter; older DLLs do not provide the configured-open entry point. No additional downloaded runtime dependency is required. Firmware stays outside the package. See [library setup and commands](CommercialGameLibrary.md) and [verification](Milestone14Verification.md).

Historical local baseline manifests pin the preserved native digest `c09495c5da7dcc9edad31f845c72a9c083c809b3a34ede4d47de50ae26ecb63e`. Reproduce those with `out/m16-preserved-default/Release/mrr_compatibility_runner.exe` (and the manifest’s original explicit profile/content configuration). The current primary SDK has a different required binary digest and correctly rejects those old pinned recipes; their expectations are not silently rewritten. Current selected-model recipes separately pin the expanded SDK plus measured game/visual fingerprints.


## Milestone 23.5 state entry points

The native ares integration must be rebuilt at the existing v148 pin before using
this feature. The old SDK is intentionally rejected if `mrr-state-interface.txt`
is absent; no emulator upgrade is needed. Follow [Save States](SaveStates.md) for
compatibility, private storage and current system restrictions. The old SDK can
be retained alongside the new integration build for earlier evidence.
