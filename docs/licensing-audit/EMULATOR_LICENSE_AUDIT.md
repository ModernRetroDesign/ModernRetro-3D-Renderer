# Emulator license audit

Audit date: November 20, 2026 (America/Phoenix). Scope: the existing source tree, pinned source archives, configured Windows build and local runtime staging. Research and documentation only. No core, application, build, dependency, license or milestone changes are authorized by this audit. [Executive summary](EXECUTIVE_SUMMARY.md) · [findings/actions](LICENSE_COMPLIANCE_ACTION_PLAN.md).

## Assessment method

Facts below come from source/build inspection, archive SHA-256 checks, actual license texts, binary import tables and staged-file inspection. Legal conclusions are identified separately. COMPLIANT means evidence supports the specific obligation assessed, not certification of every possible distribution. ACTION REQUIRED identifies a concrete staging/release obligation. POTENTIAL RISK identifies a plausible unresolved concern. UNVERIFIED identifies missing evidence. NOT APPLICABLE identifies an obligation not triggered by the inspected use.

Existing uncommitted work was preserved. A before/after SHA-256 inventory covers all 626 pre-audit nonignored files; the only new files are the six documents in this directory. No application/core was built or run for this documentation-only audit. No alternative emulator was downloaded. Historical local review copies are distinguished from integrated dependencies.

## Active emulator inventory

| Emulator | Exact version used | License | Modification permitted | Redistribution permitted | Main obligations | Assessed status |
| --- | --- | --- | --- | --- | --- | --- |
| ares, custom native library | v148, `0aafd85789215e84e1e43415c07d4c88461b7899` | ISC for ares, with separately licensed bundled components below | Yes, including observation hooks | Yes, original and modified source/binaries, including commercial use | Preserve applicable copyrights, permissions, disclaimers and component terms; Apache obligations where applicable | **COMPLIANT** for inspected core notices; complete application staging **ACTION REQUIRED** (F01/F02) |
| SameBoy, native library | 1.0.5, `ea667ad79aa28409f034b1fd6da7304e1844750d` | Expat, SPDX `MIT`, for selected Core/BootROMs paths; `CC0-1.0` hardware definitions | Yes | Yes, including modified/commercial distributions | Preserve Expat notice; maintain relevant component provenance | **COMPLIANT** for selected library/boot notice; whole application subject to F01/F02 |

ares supplies NES/Famicom, Master System/Mark III, Genesis/Mega Drive, SNES/Super Famicom, GBA, N64 and PS1. SameBoy supplies GB/GBC. These are two integrated emulator projects, not eight independent third-party licenses. The renderer's original mock/demo backend is project code, not an external emulator. No original ares/SameBoy frontend executable is launched or redistributed by the inspected runtime. [Architecture and source paths](EMULATOR_INTEGRATION_ARCHITECTURE.md).

Local identity checks:

| Artifact | SHA-256 |
| --- | --- |
| `out/archives/Ares.tar.gz` | `6d4370c39a2e43f20a934ea86b99aec3315170634f12240a1255c0ac61447d99` |
| `out/archives/SameBoy.tar.gz` | `fb61a80c829a340069c05435c05fdc861a3ef42f2d51c6f1316af55928189f60` |
| Qualified `out/m16-observation-sdk/mrr_ares_native.dll` | `acea0571e05b6e766a88b4d42f7265b0870c90d953d268896a2b499ea66a4d60` |
| Configured SameBoy DLL (M17 identity) | `1accc1351650ac38772974098b43e38cacd2cca6ffbae9b10bfa1cf5011f807b` |

Archive identities agree with [the observation policy](../../compatibility/emulator-observation-policy.json), [ares preparation](../../tools/build_ares.ps1) and [SameBoy preparation](../../tools/build_sameboy.ps1). Older SDKs in ignored output are historical, not interchangeable releases. Dependency versions were not changed.

## License texts and component boundaries

### ares

The pinned [root license](https://github.com/ares-emulator/ares/blob/0aafd85789215e84e1e43415c07d4c88461b7899/LICENSE), locally `out/ares-m10-repro/ares/LICENSE`, identifies copyright 2004–2025 ares team, Near et al. Its ISC grant covers use, copying, modification and distribution for any purpose with or without a fee, conditioned on notice preservation. It does not require publishing modified source or licensing renderer code under ISC. It contains no express patent license or trademark endorsement permission. Component notices remain operative; the root file is not a single-license assertion about everything in the archive.

| Included component | Version/provenance and documented holder | License / classification | Current evidence and obligations |
| --- | --- | --- | --- |
| ares console/CPU/audio implementations | Enclosing v148 archive; ares team, Near et al | ISC, permissive | Selected in `cmake/AresNative/CMakeLists.txt`; keep root notice. Instrumented overlays make the compiled build modified ares even when pristine extracted sources remain unchanged. |
| nall and libco | Exact files in the same archive; enclosing ares copyright grant | ISC under enclosing distribution | `nall/nall/nall.cpp`, `libco/libco.c` and architecture implementation compiled into DLL. No separate libco license file/header was found in this pin; do not invent a standalone version, public-domain declaration or a license from a different fork. Parent-grant assessment, not a separately reconstructed authorship history. |
| ymfm | Pinned `thirdparty/ymfm`; Aaron Giles, copyright 2021 | `BSD-3-Clause`, permissive | All `src/*.cpp` selected; complete dedicated notice copied as `LICENSE.ymfm`. Preserve binary/source notices and non-endorsement restriction. [Pinned license](https://github.com/ares-emulator/ares/blob/0aafd85789215e84e1e43415c07d4c88461b7899/thirdparty/ymfm/LICENSE). |
| SLJIT | Pinned `thirdparty/sljit`; Zoltan Herczeg | `BSD-2-Clause`, permissive | `sljit_src/sljitLir.c` compiled. Full notice is already in `LICENSE.Ares`; no source-disclosure requirement. |
| QON/QOI2 | Pinned `thirdparty/qon`; Roger Sanders 2025, Dominic Szablewski 2021 | `MIT`, permissive | `qon.cpp` selected. Its notices are included in root license; preserve both applicable origins. |
| paraLLEl-RDP | ares N64 vendored snapshot; upstream reference `1cecd042b2619bc505c12bfdc713808386f2b54d`; Themaister | `MIT`, permissive | Exact bytes controlled by enclosing ares archive, not an independently checked-out latest release. `ares/n64/CMakeLists.txt` source inventory is consumed by native build. [Enclosing pinned source](https://github.com/ares-emulator/ares/tree/0aafd85789215e84e1e43415c07d4c88461b7899/ares/n64/vulkan/parallel-rdp). |
| Granite Vulkan/util and bundled volk | Same vendored snapshot; Hans-Kristian Arntzen/Themaister and Arseny Kapoulkine, per source blocks | `MIT`, permissive | Compiled into native DLL; ten distinct source-notice blocks collected with full terms into `LICENSE.N64`. This volk copy is separate from application volk. |
| Native N64 Vulkan headers | Same snapshot; Khronos Group, including 2015–2024 in `vulkan_core.h` | `Apache-2.0` for observed native core header; inspect per file | Full Apache terms plus source notices in `LICENSE.N64`; preserve notices, any applicable NOTICE, and modified-file notices if those files are changed. Express contributor patent grant/termination applies under Apache §3. |
| xxHash | Same snapshot; Yann Collet, 2012–2021 notice | `BSD-2-Clause` | Header/source usage in native rendering; root ares license reproduces copyright, conditions and disclaimer. |

The actual staged `LICENSE.Ares` and `LICENSE.ymfm` match their local pinned source texts byte-for-byte. Recomputing [the N64 collector](../../tools/package_n64_notices.py) in memory reproduces staged `LICENSE.N64` exactly, including ten distinct source blocks and full Apache terms. This supports the assessed emulator-notice status; it does not cure missing notices elsewhere in the application.

The root ares LICENSE also includes libchdr (`BSD-3-Clause`), LZMA (public-domain statement), zlib (`Zlib`), MoltenVK (`Apache-2.0`), Khronos GL/EGL MIT-style grants, TZXFile (`MIT`) and librashader (`MPL-2.0`). They are not all active DLL dependencies. The inspected custom target excludes mia/hiro/ruby, MoltenVK, librashader, CHD and TZX implementations; CUE handling uses the existing nall path. No `libchdr` link target/source was selected. Mere presence of these license texts does not trigger MPL disclosure for this Windows DLL. Reassess if the build graph changes. Do not use the MPL license of an unused shader library as the license of ares itself.

### SameBoy

The pinned [license](https://github.com/LIJI32/SameBoy/blob/ea667ad79aa28409f034b1fd6da7304e1844750d/LICENSE), also inspected locally, identifies Lior Halphon, 2015–2026. The selected `Core` code and authored DMG/CGB replacement boot images fall within its Expat grant. MIT permits source instrumentation, private/commercial use and modified source/binary distribution with notice preservation. There is no source-publication requirement or express patent grant.

The license explicitly excludes `iOS` and `HexFiend` from the general statement. It adds a marketplace-permission condition for the iOS directory. Neither excluded directory is in this Windows core/boot build. Their terms must not be generalized to the core, nor should an iOS port assume the Windows conclusion applies. HexFiend-specific licensing is **UNVERIFIED / NOT APPLICABLE** here.

`BootROMs/hardware.inc` revision 4.9.1 declares `CC0-1.0`; its authors waive copyright/related rights to the extent possible. CC0 has no patent/trademark grant. The boot programs are SameBoy replacements, not permission to redistribute Nintendo boot dumps. `cmake/SameBoy.cmake` verifies the exact DMG/CGB image hashes and embeds them. Staged `LICENSE.SameBoy` matches the selected upstream root license byte-for-byte. `tools/build_sameboy.ps1` uses upstream `make lib` with debugger, cheat search, cheats and rewind disabled; cppp preprocesses exported headers. No emulator frontend, iOS code or HexFiend code is part of that path.

## Referenced, external and unintegrated emulators

These do not become runtime dependencies merely by appearing in documentation. No candidate was downloaded, built or integrated by this audit. Default-branch licenses below were checked as research on the audit date, not substituted for a selected historical version. Where a GPL text does not establish each file's “only” versus “or later” grant, the exact SPDX version choice remains **UNVERIFIED** until a pin/per-file audit exists.

| Project/reference | Version actually selected here | Primary license evidence | Assessment |
| --- | --- | --- | --- |
| mGBA | None; 0.10.5 discussed in `docs/GBAIntegration.md` | [0.10.5 MPL-2.0](https://github.com/mgba-emu/mgba/blob/0.10.5/LICENSE) | Weak copyleft; modification/distribution possible with covered-file source obligations. **NOT APPLICABLE** currently; transitive build audit not performed. |
| DuckStation | None; former PS1 candidate review | [Current root CC-BY-NC-ND-4.0](https://github.com/stenzek/duckstation/blob/master/LICENSE) | Restricted, not an open-source substitute for a distributable modified core. NC private adaptation and sharing unmodified material differ from sharing adaptations; CC §2(a) does not authorize distributing an instrumented derivative. Historical GPL releases require a separate exact-source audit. **NOT APPLICABLE**, no use. |
| Beetle PSX / Mednafen PSX / libretro port | None | [COPYING, GPL v2 text](https://github.com/libretro/beetle-psx-libretro/blob/master/COPYING) | Strong copyleft; potentially usable with corresponding-source and compatible combined-distribution obligations. Exact per-file/version/transitive grant **UNVERIFIED**; not rejected simply for GPL. |
| SwanStation | None | [GPL v3 text](https://github.com/libretro/swanstation/blob/master/LICENSE) | Same conditional combined-work review. **NOT APPLICABLE** to current distribution; exact future pin unverified. |
| PCSX-Redux | None | [GPL v2 text](https://github.com/pcsx-redux/pcsx-redux/blob/main/LICENSE) | Emulator license differs from separately licensed OpenBIOS/tools. No emulator integration. Future whole-build license/version review required. |
| Avocado | None | [GPL v2 text](https://github.com/JaCzekanski/Avocado/blob/master/LICENSE) | No integration/qualification; root license is not a complete transitive audit. |
| ProjectPSX | None | [MIT; Pedro Cortés, 2019](https://github.com/BluestormDNA/ProjectPSX/blob/master/LICENSE) | Permissive candidate, technically unqualified; managed/native boundary and dependencies would need review. |
| psxe | None integrated; historical review snapshot `8459c63ed78c703f46e3c51daa65a2fdf96d02e6` already local | [MIT; Allkern/Lisandro Alarcón, 2024](https://github.com/allkern/psxe/blob/8459c63ed78c703f46e3c51daa65a2fdf96d02e6/LICENSE) | Local review archive hash recorded in `docs/PS1CoreReview.md`; not in targets. argparse/log.c/tomlc99 and frontend dependencies need their own audit if selected. **NOT APPLICABLE** currently. |
| MesenCE | Renderer selects none; independent Studio docs reference 2.2.1 | [2.2.1 GPL v3 text](https://github.com/nesdev-org/MesenCE/blob/2.2.1/LICENSE) | MesenCE capture/scripts belong to the separate companion, not renderer runtime. Renderer reads data formats and does not launch MesenCE. Exact complete companion/emulator distribution is outside this audit; **UNVERIFIED / NOT APPLICABLE** here. |

Evidence for the candidate distinction: [PS1 review](../PS1CoreReview.md), [GBA integration](../GBAIntegration.md), [tool interoperability](../ModernRetroToolInteroperability.md), current `CMakeLists.txt` and `cmake/*`, and the binary imports. “libretro” is an interface discussed for candidates; no libretro core loader is linked. Local RAM Discovery Studio is GPL-3.0-or-later independent software, inspected/tested previously without copying implementation into this renderer. Its license does not authorize any renderer RAM-writing feature. Profile Studio is unavailable and its license/API is **UNVERIFIED**, not an installed dependency.

## Rights matrix and legal boundaries

For the selected ISC/MIT/BSD code, adding observers, exporting internal graphics/memory data, distributing a modified native library, or communicating through an API/process is permitted by the copyright license subject to the stated terms. These rights do not license ROM/firmware/media, grant platform trademarks, resolve patents not expressly licensed, or override project scope. Technical access is discussed separately in [feasibility](GRAPHICS_INSTRUMENTATION_FEASIBILITY.md).

For any future GPL library/core, assess actual combination, data/control exchange, exact GPL version, source/build-script delivery and installation-information duties where applicable. Dynamic loading, a plugin API or a separate executable does not automatically remove obligations. Whether a particular combined system is a derivative/combined work can require jurisdiction-specific legal review. GPL build tools do not generally license unrelated original output merely because they executed; copied/generated licensed material and runtime libraries require separate analysis. The actual glslang parser exception and compiler components are covered in [third-party compliance](THIRD_PARTY_COMPLIANCE.md).

Official releases can remain free and open source under all currently selected licenses. Future GPL/MPL adoption is possible with the applicable obligations; no project relicensing was performed. An official no-charge policy must not impose an additional ban on recipients' redistribution or commercial freedoms granted by upstream licenses.

## Primary-source verification and limits

Successful online pinned-text cross-checks included ares, SameBoy, SDL, Vulkan-Headers, ImGui, JSON, doctest, RGBDS, cc65, LLVM and mGBA; candidate root texts were checked separately. Browser cache misses prevented some official volk/WLA-DX/PSn00bSDK fetches, so their identified terms use the actual local pinned archive/license texts, not an assumed current license. Some GNU FAQ/license opens timed out; exact local GPL texts and source grants were still inspected. Primary links identify the intended source, not a claim that every URL fetch succeeded.

The actual local distribution history, published release contents, vendor runtime redistribution rights and every third-party contributor's title to copyright/patents are **UNVERIFIED**. No legal violation is inferred solely from a private build folder. The findings concern inspectable release preparation and unresolved future-distribution conditions. [Action plan](LICENSE_COMPLIANCE_ACTION_PLAN.md) names specific corrections without implementing them.
