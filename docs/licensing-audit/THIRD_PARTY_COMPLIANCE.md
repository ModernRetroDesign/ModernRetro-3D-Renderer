# Third-party compliance inventory

November 20, 2026. This supplements the [emulator audit](EMULATOR_LICENSE_AUDIT.md). Sources are actual pinned licenses under `out/build/verified/_deps`, the existing CMake source/link graph, local archives/tools, and official upstream references. No license, dependency, build or application file was changed. [Prioritized findings](LICENSE_COMPLIANCE_ACTION_PLAN.md).

## Current assessment

**ACTION REQUIRED before treating the build output as a distributable application.** `out/build/verified/Release` contains exactly four top-level license/notice files: `LICENSE.Ares`, `LICENSE.N64`, `LICENSE.SameBoy`, `LICENSE.ymfm`. These cover important emulator obligations, but not all statically included application code/font copyrights. The root repository's `THIRD_PARTY_LICENSES.md` mostly links upstream texts; it is not copied by the app staging target and is not a replacement for reproducing full required notices. No published release was inspected, so an actual recipient-side violation is not asserted.

Evidence: [Dependencies.cmake](../../cmake/Dependencies.cmake) selects static SDL/volk/ImGui and header-only JSON; [CMakeLists.txt](../../CMakeLists.txt) lines around 153–165 copy assets, all profiles/compatibility and shaders, without general license copying; [SameBoy.cmake](../../cmake/SameBoy.cmake) and [Ares.cmake](../../cmake/Ares.cmake) separately copy emulator notices. `llvm-readobj --coff-imports` confirms `libsameboy.dll`, `mrr_ares_native.dll`, Microsoft/platform DLLs and no SDL DLL: static components still need their notices.

## Permission and obligation key

| Key | Rights and obligations relevant here |
| --- | --- |
| P1 — MIT/Expat | Permissive; use, modify, commercially use and distribute original/modified source/binaries with copyright/permission/disclaimer preserved. No source disclosure or express patent grant. |
| P2 — ISC | Permissive use/modification/distribution for any purpose, with copyright and permission notice. No source disclosure or express patent grant. |
| P3 — BSD-2/3-Clause | Permissive modified/commercial redistribution; retain source notices and reproduce binary notices/disclaimer. Three-clause form also prohibits unauthorized endorsement. No express patent grant. |
| P4 — Zlib | Permissive modified/commercial use/distribution; do not misrepresent origin, mark altered source, retain notice in source distributions. Binary acknowledgment is appreciated, not a universal license requirement. |
| P5 — Apache-2.0 | Permissive modified/commercial distribution; include license, preserve applicable notices/NOTICE and mark modified files. §3 has an express contributor patent license and termination condition; §6 limits trademark rights. No general source disclosure. [Authoritative terms](https://www.apache.org/licenses/LICENSE-2.0). |
| P6 — GPL | Strong copyleft when the relevant covered/combined work is conveyed; retain notices/license, provide complete corresponding source through a compliant mechanism, and meet applicable version-specific conditions. Exact grants/exceptions/combination matter. Private use alone is different from distribution. |
| P7 — MPL-2.0 | File-level copyleft; distributing covered software requires corresponding covered-source availability and license/notices, including modified covered files. A larger work can contain separately licensed files. Patent terms apply. No current runtime MPL code identified. |
| P8 — CC0/public domain | Waiver/fallback terms or explicit dedication; inspect the actual grant and jurisdictional limits. Do not infer patent, trademark or third-party content rights. |

These keys apply to each inventory row; they are not a blanket “all libraries MIT” conclusion. GPL linking/derivative-work and software patents may require qualified legal review for a concrete planned distribution.

## Application/runtime components

| Component/version and copyright evidence | Use / applicable license | Status for inspected distribution boundary |
| --- | --- | --- |
| SDL 3.4.16; Sam Lantinga, 1997–2026 | Static window/input/controller/audio and image operations; [Zlib](https://github.com/libsdl-org/SDL/blob/release-3.4.16/LICENSE.txt), P4 | Source terms verified. Add a complete runtime notice bundle, especially the independently required subcomponent notices below. Merely omitting a Zlib acknowledgment is not itself the MIT/BSD notice defect. |
| SDL stb_image 2.30; Sean Barrett and contributors | `src/video/SDL_stb.c` includes `stb_image.h`; choose its [MIT option](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/video/stb_image.h), P1; alternative dedication also offered | **ACTION REQUIRED**, F01: preserve chosen MIT copyright/terms in binary distribution. Not a newly added standalone decoder dependency. |
| SDL HIDAPI bundled revision; Alan Ott/Signal 11 Software, 2010, and file-level contributors | `SDL_HIDAPI=ON`, libusb backend off; [BSD-3-Clause option](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/hidapi/LICENSE-bsd.txt), P3 | Actual generated graph selects HIDAPI objects. GPLv3/BSD/original alternatives exist; the documented BSD option is available, so GPL is not forced. **ACTION REQUIRED**, F01. |
| SDL yuv2rgb; Adrien Descamps, 2016 | Actual graph includes conversion objects; [BSD-3-Clause](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/video/yuv2rgb/LICENSE), P3 | **ACTION REQUIRED**, F01. Do not infer absence merely because some SDL renderer features are disabled. |
| SDL libm/stdlib fallbacks | Sun Microsystems 1993 notices in `src/libm/s_sin.c`; Gareth McCaughan qsort notice and other per-file Zlib/CC0/public-domain material | Compiled object graph includes libm/qsort. Preserve actual distinct source notices; parent SDL Zlib alone is incomplete. **ACTION REQUIRED** for applicable notice bundle; no copyleft conclusion from these files. |
| Application Vulkan-Headers `vulkan-sdk-1.4.321.0`; Khronos, 2015–2023 root notice | [Per-file Apache-2.0 / MIT choices](https://github.com/KhronosGroup/Vulkan-Headers/blob/vulkan-sdk-1.4.321.0/LICENSE.md), P1/P5 | Compile-time declarations; no Vulkan-Headers DLL. Assess actual substantial included material and preserve notices conservatively. Native N64 header license is separately accounted for, not assumed identical. |
| Application volk `vulkan-sdk-1.4.321.0`; Arseny Kapoulkine, 2018–2025 | `mrr_volk` static dispatch; local `_deps/volk-src/LICENSE.md` MIT, P1; [pinned upstream](https://github.com/zeux/volk/blob/vulkan-sdk-1.4.321.0/LICENSE.md) | Local pinned license verified; remote fetch unavailable in this audit. **ACTION REQUIRED**, F01. Distinct from older ares-vendored volk. |
| Dear ImGui `v1.91.9b`; Omar Cornut, 2014–2025 | Static core + SDL3/Vulkan backends; [MIT](https://github.com/ocornut/imgui/blob/v1.91.9b/LICENSE.txt), P1 | **ACTION REQUIRED**, F01. No alternative commercial license is required by the selected MIT grant. |
| ImGui imstb_truetype/rectpack/textedit; Sean Barrett, 2017 in each embedded MIT notice | Pinned ImGui copies with retained stb authors/notices; MIT option, P1 | Embedded font processing/editing; preserve each distinct applicable notice. Parent ImGui copyright alone does not identify all stb authors. **ACTION REQUIRED**, F01. |
| Embedded ProggyClean font; Tristan Grimmer, 2004/2005 | `imgui_draw.cpp` default glyph data and `docs/FONTS.md`; MIT, P1 | The compressed font is embedded even without a `.ttf` file in runtime staging. **ACTION REQUIRED**, F01. Other fonts merely listed in FONTS.md (e.g. OFL fonts) are not automatically used. |
| nlohmann/json `v3.12.0`; Niels Lohmann, 2013–2025 | Header-only library in app/workbench/runners; [MIT](https://github.com/nlohmann/json/blob/v3.12.0/LICENSE.MIT), P1 | **ACTION REQUIRED**, F01. Source headers carry SPDX; compiled/header-only use does not remove notice duties. |
| JSON's embedded Hedley 15, Grisu2 conversion and UTF-8 decoder contributions | `thirdparty/hedley/hedley.hpp` identifies Evan Nemerson 2016–2021; `detail/conversions/to_chars.hpp` credits Florian Loitsch 2009; `detail/output/serializer.hpp` credits Björn Hoehrmann 2008–2009. All inspected grants are MIT, P1, within the pinned JSON archive | Include their applicable original notices in the full JSON/component bundle. Niels Lohmann's root copyright alone does not enumerate these additional authors. **ACTION REQUIRED**, F01. |
| ares/SameBoy and native N64 components | Dynamic emulator libraries with bundled static subcomponents | **COMPLIANT for inspected emulator notice copies**, subject to the complete application and content findings; details in emulator audit. |
| Vulkan Loader, installed GPU driver, Windows libraries and VC runtime | System-provided dynamically loaded/imported prerequisites; observed imports include MSVCP140/VCRUNTIME/UCRT, OS graphics/audio APIs | **NOT APPLICABLE** to redistribution of copies not bundled here. Exact vendor redistribution terms **UNVERIFIED** for a future installer. Do not copy driver/SDK/runtime binaries solely because the project is open source. |
| Khronos validation layer, API 1.4.368, implementation 1 | Optional local debug tool, existing nightly distribution; Apache-2.0/component terms | Not copied into runtime staging. Exact source-to-nightly binary provenance **UNVERIFIED**, F05. Existing binary SHA-256 `4d0703ede6e12aadf26483c69f7110ff699725ac94c4e491cd5ec727ae6eb51f`; audit does not upgrade/repackage it. |

The Ninja graph confirms HIDAPI, `SDL_stb.c`, yuv2rgb, SDL libm/qsort and audio object selection. Static archive inclusion does not prove every object survives linker elimination, but preserving all selected-library notices is the practical conservative distribution action. No new proprietary graphics/audio/debugging dependency was found. GLM, VMA, bgfx, libdragon and other candidates in old design prose are not selected targets; no license obligation is inferred from discussion alone.

## Build, test and independent tooling

| Component / exact inspected identity | License and evidence | Current role / assessment |
| --- | --- | --- |
| doctest 2.4.12; Viktor Kirilov, 2016–2023 | [MIT](https://github.com/doctest/doctest/blob/v2.4.12/LICENSE.txt), P1 | Test executables only. Include notice if distributing tests; **NOT APPLICABLE** to app-only binary, **ACTION REQUIRED** if shipping the whole test-filled build directory (F01). |
| glslang 15.1.0 | [Actual aggregate license](https://github.com/KhronosGroup/glslang/blob/15.1.0/LICENSE.txt): BSD-3, BSD-2, MIT, Apache-2 and NVIDIA preprocessor permission/no-patent terms; generated parser `GPL-3.0-or-later WITH Bison-exception-2.2` | Standalone build-time compiler, not linked into renderer. `ENABLE_OPT/HLSL/SPVREMAPPER`, external builds and tests disabled. `glslang_tab.cpp` contains an actual Bison 3.8.2 skeleton exception; old prose inside aggregate LICENSE says Bison removed, so actual file evidence takes precedence. The exception permits larger non-parser-generator works; do not label the whole renderer GPL from this file. Preserve compiler/component notices if distributing compiler/source. |
| LLVM/Clang/LLD/objcopy/nm 20.1.8 | [Apache-2.0 WITH LLVM-exception](https://github.com/llvm/llvm-project/blob/llvmorg-20.1.8/LICENSE.TXT), legacy/component terms as shipped | Build tools, not runtime package. Exception and actual linked compiler runtime matter if future code generation introduces runtime libraries. Original freestanding homebrew does not automatically inherit tool license. |
| Zig 0.14.1, including bundled Clang 19.1.7 | [Zig MIT](https://github.com/ziglang/zig/blob/0.14.1/LICENSE) plus LLVM/Clang and bundled-library terms | Original MIPS homebrew compiler; archive hash enforced in `tools/prepare_n64_toolchain.ps1`. Bundled libc/libc++ sources are not all linked by use of the compiler. Tool-bundle redistribution would need component review. |
| cc65 V2.19 | [Zlib](https://github.com/cc65/cc65/blob/V2.19/LICENSE), P4; per-file authors (Ullrich von Bassewitz and contributors) | ca65/ld65 assemble original NES/SNES code; no cc65 runtime library linked by those assembly-only fixtures. SDK redistribution assessment F03. |
| WLA-DX 10.7; Ville Helin/contributors, 1998–2022 | Local `out/tools/wla-dx-src/LICENSE` explicitly `GPL-2.0-or-later`, P6 | Assemblers/linker in SDK, not application runtime. No app copyleft solely from building original assembly. SDK recipients would need license and corresponding-source arrangements; F03. Remote pinned license fetch unavailable, local grant verified. |
| RGBDS 1.0.4; Carsten Sørensen/contributors, 1996–2025 | [MIT](https://github.com/gbdev/rgbds/blob/v1.0.4/LICENSE), P1 | Existing installed assembler tools, version checked; tool ZIP has executable payloads. Preserve license if distributing tool bundle. |
| cppp `698b848f7ea38551a95d13b415629472a9c17d6b`; Brian Raiter, 2011–2022 | `cppp.c` explicitly GPLv2+, [COPYING](https://github.com/LIJI32/cppp/blob/698b848f7ea38551a95d13b415629472a9c17d6b/COPYING), P6 | Build-only header preprocessor. Preprocessed SameBoy headers retain their own underlying license. Not copied to runtime. Tool/source distribution requires GPL compliance. |
| GNU Make 4.4.1 / Git for Windows 2.55.0 and Bash | GPL build tools plus their bundled terms | Supplied development environment, not runtime. Full vendor tool bundles were not audited for redistribution: **UNVERIFIED / NOT APPLICABLE** to current app. |
| CMake/CTest 4.4.4; Ninja 1.12.1 | CMake BSD-3-Clause family notices; Ninja Apache-2.0 | Build-only tools; installed versions observed read-only. Not fetched as app libraries. No tool installer redistributed. |
| Python 3.11.6 | Python-2.0 family and bundled component licenses | Generation/QA, not embedded runtime. Review installer terms if later bundled. |
| jsonschema 4.26.0; attrs 26.1.0; referencing 0.37.0; jsonschema-specifications 2025.9.1; rpds-py 2026.6.3 | Installed distribution metadata declares MIT for each; Rust/native and other transitives not exhaustively audited | Optional Python schema QA. Not runtime/package-manager dependencies of C++; complete redistribution audit **UNVERIFIED / NOT APPLICABLE** here. No install/update performed. |
| actions/checkout v4.2.2, `11bd71901bbe5b1630ceea73d27597364c9af683` | MIT-declared official action; full action-runtime inventory not locally reconstructed | CI workflow tool only, not application distribution. Exact commit is pinned; its transitive bundle is **UNVERIFIED** in this audit. |
| PSn00bSDK 0.24, `06e65bea3a778b2dae5af77a7935ae3868ddd4d3` | Existing archive `LICENSE.md`: MPL-2.0 core, example/template permissions, GPLv2+ disc tools, GPLv3 GCC, tinyxml2/miniaudio/FLAC component grants | Historical license review only. No library/tool/source incorporated into selected build; **NOT APPLICABLE**. Do not use its overview to waive actual MPL/GPL redistribution conditions. |
| RAM Discovery Studio; independent local checkout, no verified HEAD | Local LICENSE/README declare GPL-3.0-or-later; existing .NET 10 tool/test environment | Optional data interchange inspection/test, no linked/copied implementation. Its own NuGet/MesenCE distribution is a separate audit. No GPL avoidance claim based solely on process separation. |

No `.gitmodules` file or mode-160000 Git index entries were found. `git submodule status` failed due a local MSYS permission issue; the independent file/index checks establish the inspected absence. No C++ package-manager lock/dependency manifest is selected beyond FetchContent archives and supplied SDK paths. Existing Python QA installs and companion NuGet dependencies are not silently treated as renderer-linked packages.

## Reproducible archive identity

All listed local archives matched the CMake/script pins. Main non-emulator SHA-256 values:

| Archive | SHA-256 |
| --- | --- |
| Json | `4b92eb0c06d10683f7447ce9406cb97cd4b453be18d7279320f7b2f025c10187` |
| Doctest | `73381c7aa4dee704bd935609668cf41880ea7f19fa0504a200e13b74999c2d70` |
| SDL3 | `7322236cd12090c3eb40b9728be4d49c76f66ad17d04369584d4ecad5cf77c68` |
| VulkanHeaders | `17f8ff30fd79fb7531efcb7c78c02c17a595208d482a150f06836b0ca97ef8f2` |
| Volk | `021ed905eea6f3e2cc8a60a21459ee7b43f98f32052ca30f27a3be390b7a4862` |
| ImGui | `8e1bbc76c71d74fef2fb85db7e7ca8eba13d6a86623c54992b60162db554ffdb` |
| Glslang | `4bdcd8cdb330313f0d4deed7be527b0ac1c115ff272e492853a6e98add61b4bc` |
| cc65 V2.19 | `157b8051aed7f534e5093471e734e7a95e509c577324099c3c81324ed9d0de77` |
| WlaDx 10.7 | `38296a96bc20be873d17e0e88be0c5b20a15ef2ec4da5279600e56af30ad925a` |
| cppp | `772027024a09e0cbb831def1c9b3d6835d68f56f5ea465b2817089ef0332fa74` |

Source/license retrieval is performed by CMake FetchContent or supplied archives; scripts check hashes and compile local trees. No dependency download/build was executed for this audit. Hash integrity establishes identity, not permission or correctness by itself.

## Firmware, content and redistribution boundary

SameBoy's open boot replacements and project-authored GB/NES/SMS/Genesis/SNES/GBA/N64/PS1 fixtures are separate from commercial firmware/games. Existing source contains original GBA ARM, SNES SPC, N64 direct-boot PIF and PS1 reset/EXE stubs. See `adapters/ares/Native{Gba,Snes,N64,Ps1}.cpp`, [homebrew build sources](../../homebrew), [SameBoy verification](../../cmake/VerifyHomebrew.cmake) and [asset provenance](../../tools/generate_demo_atlas.py). Open-source emulator licensing does not grant rights to Sony/Nintendo BIOS, commercial ROM/disc files or extracted textures/models/audio. No such payload is identified in the 626-file nonignored source snapshot; private library/firmware ownership and redistribution rights remain **UNVERIFIED**.

The broad staging copy includes **16 private inactive draft roots** under `Release/profiles/generated` at audit time, compared with 25 under source `profiles/generated`. No commercial ROM/BIOS inclusion is established by that count; drafts themselves contain private game-specific analysis/identity data. `profiles/analysis` and community-quarantine directories were absent in this staging snapshot, but the copy rule would include them if present. Git ignore is not a packaging filter. **POTENTIAL RISK / ACTION REQUIRED for a public release allowlist**, F02. Do not distribute the entire developer build tree, SDK/cache or captured observations automatically.
