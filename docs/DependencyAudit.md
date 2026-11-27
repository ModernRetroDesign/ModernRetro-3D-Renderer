# Dependency audit

## Milestone 17

Profile workbench, draft analysis, templates, wizard persistence, private revisions and offline packages reuse C++20, nlohmann JSON, doctest, SDL/ImGui, the existing profile/asset/native runner and Python/jsonschema validation. There is no archive, network, executable-plugin, cloud or new rendering library dependency. Packages use a bounded uncompressed JSON file table. Windows atomic no-replace publication and job memory limits use existing operating-system APIs. Runtime/toolchain revisions and required notices are unchanged.

No emulator/adapter/observation-overlay changes were introduced for M17. The scope self-test checks 24 integration files, 24 overlays, 3,633 unchanged upstream ares files, 637 unchanged SameBoy files and four rejected mutations. The M16-qualified ares SDK remains SHA-256 `acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60`; the older `c09495...` SDK identified below is retained historical evidence. Exact source/archive pins remain in the existing policy. Optional independent Studio tests use its already installed runtime without importing its GPL implementation. [M17 report](Milestone17ImplementationReport.md).

## Milestone 16

The bounded per-mapping history and profile/reference extensions use existing copied observations and JSON validation. The standalone experimental coordinate library contains original declarative rules only, without imported implementation or commercial assets.

Reconstruction corrections and diagnostics reuse existing C++20/JSON, standard-library, renderer and emulator interfaces. The continuity checker uses Python's standard library; existing optional jsonschema remains build-time validation only. No dependency was added or upgraded. The scope gate verifies 24 integration files, 24 generated overlays and byte-identical pinned ares (3,633) / SameBoy (637) upstream files. The active ares DLL remains `c09495c5da7dcc9edad31f845c72a9c083c809b3a34ede4d47de50ae26ecb63e`. [Results](Milestone16Campaign.md).

## Milestone 13

Compatibility reuses the existing standard library, nlohmann JSON, doctest, SameBoy/ares, SDL/ImGui and Vulkan dependencies. Windows process-memory sampling links the operating system PSAPI library; it is not a redistributed third-party runtime. No new runtime package, cloud service, ROM/firmware or commercial asset is added. The optional GitHub workflow pins checkout v4.2.2 to its [verified source commit](https://github.com/actions/checkout/commit/11bd71901bbe5b1630ceea73d27597364c9af683). Build-only schema checks use existing local Python tooling where installed. SDK pins and bundled notices remain unchanged.

CPU metadata uses the compiler's documented [CPUID intrinsic](https://learn.microsoft.com/en-us/cpp/intrinsics/cpuid-cpuidex); Windows version metadata is queried from the existing system runtime. Missing metadata remains unavailable. No operating-system feature or privacy setting is changed to collect these local report fields.

## Milestone 10 PS1 audit

The ares v148 pin below is unchanged. PS1 adds its pinned unity target and m68hc05 processor; no new runtime library or graphics dependency is imported. Existing ares ISC/bundled notices cover those sources. The original reset stub, homebrew, observers and conversion code are repository MIT source.

PSn00bSDK **v0.24**, commit `06e65bea3a778b2dae5af77a7935ae3868ddd4d3`, was downloaded from the official tag and audited. Archive SHA-256: `8a778ccac94e997973196d0a6f4632cfb659e28cd1a77cb066b597457943ca5a`. Its [pinned license](https://github.com/Lameguy64/PSn00bSDK/blob/06e65bea3a778b2dae5af77a7935ae3868ddd4d3/LICENSE.md) identifies MPL-2.0 core libraries/tools, example/template additional permissions, separately GPL-2.0-or-later disc tools, GPL-3.0 bundled GCC and ancillary licenses. None of that source or its binaries is linked or redistributed here. The selected freestanding build reuses pinned Zig 0.14.1 and LLVM 20.1.8, with original hardware/GTE routines and no BIOS calls or disc authoring requirement.

The original reset code invokes the verified upstream PS-X EXE loader. No Sony BIOS, SDK, game asset or retail disc data is required or packaged. [Investigation](PS1GraphicsInvestigation.md) Â· [Build commands](Building.md)

## Milestone 9 N64 audit

The ares pin remains v148 commit `0aafd85789215e84e1e43415c07d4c88461b7899`, archive SHA-256 `6d4370c39a2e43f20a934ea86b99aec3315170634f12240a1255c0ac61447d99`. The native SDK adds its N64 unity core and SM5K component, plus the bundled paraLLEl-RDP inventory from upstream CMake. paraLLEl's recorded upstream commit is `1cecd042b2619bc505c12bfdc713808386f2b54d`; its enclosing ares archive pin determines the exact vendored sources.

paraLLEl-RDP and Granite Vulkan/util code carry MIT notices; bundled volk carries Arseny Kapoulkine's MIT notice. These vendored Vulkan headers use Apache-2.0, including copyright notices in their source headers. xxHash uses BSD-2-Clause, reproduced by the existing ares root license. The SDK packages `LICENSE.Ares`, `LICENSE.ymfm` and generated `LICENSE.N64`; the latter retains distinct pinned source notices and full Apache-2.0 terms. `tools/package_n64_notices.py` is reproducible. Native and application Vulkan loaders/devices remain independent.

The additional **build-only** compiler is official `zig-x86_64-windows-0.14.1.zip`, SHA-256 `554f5378228923ffd558eac35e21af020c73789d87afeabf4bfd16f2e6feed2c`. Zig's MIT distribution includes its bundled Clang/LLVM toolchain under their component terms (LLVM/Clang Apache-2.0 with LLVM exceptions). The MIPS backend reports Clang 19.1.7. Existing LLVM 20.1.8 supplies native compilation, LLD, objcopy and nm. No Zig/LLVM runtime or console SDK is linked into the ROM; its C, assembly, memory-copy routine, microcode and content are project-authored MIT. The official download archive is hash checked by `tools/prepare_n64_toolchain.ps1`.

The target excludes mia/hiro/ruby and all bundled Nintendo PIF firmware images. The only loaded PIF reset code is the project's original stub. No libdragon, Nintendo SDK, game ROM, external BIOS or extracted commercial asset was added. libdragon was considered during investigation but is not a dependency. [Native build inventory](../cmake/AresNative/CMakeLists.txt) Â· [Notices](../THIRD_PARTY_LICENSES.md) Â· [Official compiler manifest](https://ziglang.org/download/index.json)

## Milestone 8 rendering additions

The renderer reuses the pinned Vulkan headers, volk, SDL3, Dear ImGui, glslang and nlohmann/json. The BRDF shaders, multipass implementation, scoped glTF reader, settings parser, particles and procedural sample maps are project-authored MIT code and content. No rendering middleware, image decoder or ray-tracing SDK was added. GLSL still builds with the pinned open glslang compiler and development shader copies use the same compiled output. Hardware feature queries use standard Vulkan structures. [Material provenance generator](../tools/generate_materials.py) Â· [License inventory](../THIRD_PARTY_LICENSES.md)

The first build uses SDL3 for windowing, Vulkan-Headers for API types, volk for function dispatch, Dear ImGui for diagnostics, doctest for headless tests, and glslang to compile original GLSL. Pins and hashes are in CMake. The graphics executable links SDL3, volk and Dear ImGui. The shader compiler and test framework sit in separate targets. The operating system supplies the installed Vulkan loader and graphics driver. [Pin list](../cmake/Dependencies.cmake) Â· [Notices](../THIRD_PARTY_LICENSES.md)

| Candidate | Decision |
| --- | --- |
| Vulkan SDK and Vulkan-Headers | Use standalone headers, the installed loader, and pinned glslang. The SDK can supply the optional debug validation layer and shader compiler override. [Khronos headers](https://github.com/KhronosGroup/Vulkan-Headers) |
| volk | Use its generated Vulkan dispatch without an SDK import library. SDL supplies the loader entry point. [volk](https://github.com/zeux/volk) |
| Vulkan Memory Allocator | Defer until texture and asset allocation needs justify suballocation and budget tracking. The current depth image and small geometry buffer use dedicated allocations. [VMA](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) |
| GLM | Revisit when camera and transforms grow beyond the demo's compact projection and yaw math. [GLM](https://github.com/g-truc/glm) |
| bgfx | Useful for cross-API rendering. The prototype takes direct control of Vulkan instance, device selection, synchronization and presentation to support emulator-specific extraction experiments and future extensions. [bgfx](https://github.com/bkaradzic/bgfx) |
| Google Filament | Its material and PBR stack would establish a second renderer alongside direct Vulkan. The prototype has one rendering backend. [Filament](https://github.com/google/filament) |
| glTF loaders | Evaluate cgltf and tinygltf against original sample assets when asset import begins. Review parsers, image decoding and optional compression separately. [cgltf](https://github.com/jkuhlmann/cgltf) Â· [tinygltf](https://github.com/syoyo/tinygltf) |

Emulator audits cover the exact selected core, flags, media and transitive files. [Emulator integration](EmulatorIntegration.md)

## Milestone 2 additions

Sprite metadata uses `nlohmann/json` `v3.12.0`, pinned by SHA-256. The upstream MIT notice and source headers were reviewed. SDL3's existing PNG API uses bundled `stb_image` `2.30`; the MIT option in the exact SDL pin covers the decoder. The app checks format, size and dimensions before invoking SDL on the shipped sprite asset. The original robot atlas is generated from project-authored geometry and palettes using the Python standard library. [Dependency pins](../cmake/Dependencies.cmake) Â· [License inventory](../THIRD_PARTY_LICENSES.md)

## Milestone 3 additions

The pinned SDL3 build enables gamepads and its bundled HIDAPI under the BSD-3-Clause option. The pinned SDL build also requires HIDAPI to enable its virtual gamepad driver, which the integration test uses. The libusb path stays disabled. The 3D simulation, atlas poses, arena geometry, and contact decal add no package dependencies. [HIDAPI notice](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/hidapi/LICENSE-bsd.txt) Â· [License inventory](../THIRD_PARTY_LICENSES.md)

## Milestone 4 additions

Profile and mesh parsing reuse the pinned MIT-licensed `nlohmann/json` package. The schema vocabulary evaluator, bounded mesh reader, and RGBA8 loader are project code. The industrial sample mesh and texture are original MIT-licensed assets. This milestone adds no third-party package or remote asset. [License inventory](../THIRD_PARTY_LICENSES.md)

## Milestone 5 additions

SameBoy v1.0.5 commit `ea667ad79aa28409f034b1fd6da7304e1844750d` adds an optional native runtime DLL and two open boot ROMs. The build uses upstream `Core` and `Windows` sources and assembles `BootROMs`. The root Expat terms cover this source, and the boot hardware constants carry CC0-1.0. The build excludes the SDL2 and iOS frontends, HexFiend, debugger, cheat handling and rewind. The app uses its existing SDL3 for audio and Win32 CNG for SHA-256. [Upstream license](https://github.com/LIJI32/SameBoy/blob/v1.0.5/LICENSE) Â· [Exact Windows build](SameBoyAdapter.md)

RGBDS 1.0.4, LLVM 20.1.8, GNU Make 4.4.1 and cppp commit `698b848f7ea38551a95d13b415629472a9c17d6b` run only during preparation or assembly. cppp's GPL-2.0-or-later terms apply to the build tool. Its output is an edited copy of the permissively licensed SameBoy headers. The homebrew uses original code, tiles and Game Boy synthesized sound effects. [License inventory](../THIRD_PARTY_LICENSES.md)

## Milestone 6 additions

| Component | Pin and use | Terms |
| --- | --- | --- |
| ares | v148, commit `0aafd85789215e84e1e43415c07d4c88461b7899`. Archive SHA-256 `6d4370c39a2e43f20a934ea86b99aec3315170634f12240a1255c0ac61447d99`. | ISC for the core, nall and bundled libco lineage. Preserve upstream copyright, permission and disclaimer. |
| ymfm | `thirdparty/ymfm` in the same archive. The compiled Famicom board registry references expansion audio components. | BSD-3-Clause. Preserve the notice, conditions and disclaimer. |
| SLJIT | Pinned `thirdparty/sljit` declarations included by the upstream core headers. The Famicom DLL build does not compile the SLJIT engine. | BSD-2-Clause. The root ares license reproduces its terms. |
| cc65 | V2.19 source archive, SHA-256 `157b8051aed7f534e5093471e734e7a95e509c577324099c3c81324ed9d0de77`. Only `ca65`, `ld65` and their shared code build. | Zlib, build only. Preserve its notice with redistributed source. |

The ares DLL builds the Famicom unity core, ares scheduler and node infrastructure, fixed allocator, MOS6502, YM2149, YM2413, M24C and SST39SF0x0 components, nall's utility translation unit and libco's x64 coroutine implementation. It also includes ymfm and the upstream crosshair resource referenced by the compiled Famicom peripheral code. The host connects a standard gamepad. The DLL excludes other console cores, hiro, ruby, mia, libchdr, desktop UI and any separately downloaded BIOS. Include paths, source lists and the two generated overlays are reproducible in CMake. SDL audio and Windows CNG use existing project and system dependencies. [Native target](../cmake/AresNative/CMakeLists.txt) Â· [Pinned ares license](https://github.com/ares-emulator/ares/blob/v148/LICENSE) Â· [ymfm notice](https://github.com/ares-emulator/ares/blob/v148/thirdparty/ymfm/LICENSE) Â· [cc65 notice](https://github.com/cc65/cc65/blob/V2.19/LICENSE)

## Milestone 7 additions

| Component | Scope and license |
| --- | --- |
| ares v148 | Same commit and archive as Milestone 6. The shared ISC build adds the Master System, Mega Drive, Super Famicom and GBA unity cores and their CPU/audio/peripheral dependencies. The exact translation-unit list is in CMake. |
| SLJIT and QON/QOI2 | The native SDK now compiles the SLJIT engine under BSD-2-Clause and QON/QOI2 under MIT. The pinned root LICENSE reproduces both notices. |
| ymfm and ares resources | The SDK keeps the BSD-3-Clause ymfm notice and the pinned upstream resource notices. Cartridge-only integration includes internal Genesis expansion and SNES enhancement-chip dependencies needed to link the unity modules. The cartridge host exposes the scoped systems and media in the compatibility matrix. |
| WLA-DX v10.7 | `wla-z80`, `wla-68000` and `wlalink` build from source. GPL-2.0-or-later applies to the tools. Codeload archive SHA-256 `38296a96bc20be873d17e0e88be0c5b20a15ef2ec4da5279600e56af30ad925a`. |
| cc65 V2.19 and LLVM 20.1.8 | cc65 assembles SNES as well as NES. Clang, LLD and LLVM binary utilities build the freestanding GBA ROM. Licenses are Zlib and Apache-2.0 WITH LLVM-exception respectively. |
| Original code and content | Python's standard library generates tiles. The ROMs use no third-party game library. Project-authored GBA entry and SNES SPC idle code use MIT. No new image library or graphics runtime is linked. |

WLA-DX supplies the two Sega assemblers and linker from one documented pin. The Genesis cartridge includes only original assembly and data. The SDK packages the existing upstream ares and ymfm notices. [Native target](../cmake/AresNative/CMakeLists.txt) Â· [WLA-DX license](https://github.com/vhelin/wla-dx/blob/v10.7/LICENSE) Â· [Exact pins](../tools/build_ares.ps1) Â· [License inventory](../THIRD_PARTY_LICENSES.md)

## Milestone 11 analysis workspace

No new runtime dependency or emulator source change. Original MIT C++20 analysis/VM/UI uses existing nlohmann JSON and ImGui. ares/SameBoy and GPU pins are unchanged.

The separately located RAM Discovery Studio declares GPLv3. Its schema/docs/exports were inspected and its existing .NET 10 test invoked externally. No GPL implementation or fixture was copied into the distributed renderer or linked. Ignored out/m11-interop files are local QA artifacts. No absent Profile Studio dependency/API is assumed. [Actual audit](ModernRetroToolInteroperability.md).

## Milestone 12 reconstruction audit

No runtime dependency, emulator pin or dependency license changes. Recognition, matching, generation and CPU rasterization are project MIT C++20. JSON/UI reuse existing nlohmann/ImGui; native RGBA/TGA export adds no image library. No skeleton/ML/cloud SDK was imported.

The original robot/mesh-pose clips and NES composite variant are project MIT content. The base NES ROM hash is preserved; the variant has independent size/hash checks. Local LLVM formatting and optional already-available Python jsonschema QA are developer tools, not distributed runtime additions. Existing SameBoy/ares/N64 notices still apply. [Licensing](Licensing.md).

## Milestone 14 delta

No emulator source pin or new distributed runtime library was introduced. PS1 CUE/sector handling reuses nall already present in the pinned ares source; streaming SHA-256 and child-process isolation use Windows system APIs. The bridge entry-point/observer changes produce a different local DLL identity, recorded in reports. Commercial GBA/PS1 firmware is explicitly user supplied, hashed for configuration identity and never packaged. Optional Python/jsonschema remains developer-only QA.

The M16 selected-model continuation preserves all upstream revisions and source/overlay hashes. Host-owned PS1 observation capacity is separately reviewed in `Milestone16Ps1SourceReview.md`; expanded SDK SHA-256 is `acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60`. The preserved SDK is retained. Full Debug/Release native/Vulkan and actual retail material validation use the separately identified build. No emulator hardware algorithm or dependency license changed.
