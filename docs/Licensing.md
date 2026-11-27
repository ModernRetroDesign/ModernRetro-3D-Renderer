# Licensing

Milestone 22 optionally links the independent FFmpeg 8.0.3 shared-LGPL decoder
subset, pinned in `third_party/ffmpeg/identity.json`. GPL, nonfree, version-3-only,
network, external codec, encoder and program components are disabled and actual
runtime exports audited. Matching unmodified source/build materials and full
LGPL-2.1-or-later terms accompany decoder-enabled releases; shared-library
replacement/debugging is allowed. The project's MIT license and all previous
dependency/core versions and upstream terms remain unchanged. Separate local
FFmpeg 8.0 fixture-encoding tools are not linked or shipped. The software-license
audit does not claim jurisdiction-specific patent clearance. See
[presentation and distribution details](CinematicPresentation.md) and
[FFmpeg legal guidance](https://ffmpeg.org/legal.html).

## Milestone 17

New workbench/analysis/template/wizard/exchange code, schemas, tests, seven address-free templates and scoped SMB scene-reference rules are original project MIT material. Existing MIT license, SPDX headers, third-party notices and the free-forever commitment for official releases remain unchanged. No new dependency or restriction on permitted third-party commercial redistribution is introduced.

Community exports require explicit profile and per-asset author, license/conditions, source, attribution, redistribution and original-replacement declarations. Imports preserve these claims without treating them as local verification or an automated rights determination. Private revision snapshots use a separate non-community envelope and require no redistribution declaration. Packages automatically collect only validated profile dependencies in supported formats, never ROMs, firmware, saves or captures. Commercial observations, local drafts and evidence stay ignored and local. No content was uploaded or published. [Exchange guide](ProfileWorkbench.md) / [scope and audit](Milestone17CompletionAudit.md).

## Milestone 16

The optional copied-observation mapping extension, independent decoder-reference checks and experimental exact-ROM SMB coordinate rules are also original MIT project material. The coordinate pack includes no commercial pixels, textures, sprite assets, ROM or firmware bytes. It introduces no emulator or other runtime dependency.

The shared association/grouping/suppression corrections, F10 diagnostics, original regression fixtures and continuity metric tool are project MIT code. The metric's pre-M16 reference policy is this project's earlier MIT analysis code, not imported emulator code. Fourteen local test manifests and twelve exact-revision compatibility records contain metadata and controller scenarios only. Commercial images, game/firmware bytes, copied textures, memory/geometry captures and local source paths remain excluded. Runtime/toolchain pins and required notices are unchanged; no new runtime dependency or license change was introduced. [Campaign and evidence](Milestone16Campaign.md).

## November 20, 2026 PS1 replacement review

The [candidate review](PS1CoreReview.md) retains pinned ares and the current MIT/permissive runtime distribution. MIT candidates exist, but none was qualified as a replacement. GPL alternatives require a deliberate combined-distribution and full dependency review; MIT and GPL are not categorically incompatible. No project relicensing, new runtime dependency or additional third-party source redistribution occurred.

## Milestone 13 compatibility content

New compatibility source, manifests, original-fixture test harness and documentation are project MIT material. The commercial catalog contains title/platform planning metadata and proposed test rationales, with publisher references; no commercial content is included and no title is claimed tested. Default report exports omit captured game-derived observations. Unknown private content requires explicit confirmation before local capture export. The exact original-fixture allowlist cannot be bypassed by a caller's public flag. Existing emulator, renderer and toolchain notices remain required and unchanged.

## PS1 source, tools and content

Milestone 10 reuses ares v148 and its existing ISC/bundled notices. Keep `LICENSE.Ares` with the native DLL and all earlier notices for a combined package. Original PS1 reset code, homebrew, robot/checker textures, observers and reconstruction are repository MIT source. No Sony firmware, proprietary SDK, game or disc content is included.

PSn00bSDK v0.24 was audited but no SDK code or binary is imported. Its MPL core, example permissions, GPL disc/GCC tools and ancillary licenses are distinguished in [the audit](DependencyAudit.md). The actual build-only tools are the already audited Zig 0.14.1 / LLVM 20.1.8 combination; neither compiler is bundled in the application. The original fixture boot provides no general BIOS services. [Scope](PS1Integration.md)

## N64 source, tools and content

The N64 demo, original direct-boot PIF stub, RSP dispatcher, checker texture, level and gameplay are covered by the repository MIT license. The ROM contains no Nintendo boot/IPL3/SDK code or commercial game content. Its scoped bootstrap is an emulator fixture, not evidence of authentic retail or physical-console boot.

The expanded ares DLL remains under the pinned ares and component terms. Ship `LICENSE.N64` together with existing `LICENSE.Ares` and `LICENSE.ymfm`. It contains MIT notices for paraLLEl/Granite/volk and Apache-2.0 header terms/notices; ares's root notice also covers xxHash BSD-2-Clause. The notice collector reads the exact pinned tree. Keep source notices when redistributing modified emulator sources and retain the existing project dependency notices.

Zig 0.14.1 and LLVM are preparation/build tools, with their own MIT and LLVM/Clang component terms. They are not runtime application or ROM dependencies. No third-party homebrew binary or extracted game texture is redistributed. User-supplied content needs its own rights and compatibility assessment. [Dependency audit](DependencyAudit.md) Â· [Notice inventory](../THIRD_PARTY_LICENSES.md)

Milestone 8's renderer, glTF subset reader, particle code, material maps, environment sample and demonstrations use the project MIT license. The existing procedural barricade supplies the original glTF geometry. Runtime and build dependency pins are unchanged. Vulkan capability detection introduces no proprietary SDK dependency. [Rendering dependency audit](DependencyAudit.md)

Original prototype source, shaders, documentation and procedural content use SPDX `MIT`. Official releases are to be free and usable offline. The license permits redistribution and commercial use. Third-party terms remain in force for each component. [Project license](../LICENSE) Â· [Third-party inventory](../THIRD_PARTY_LICENSES.md)

`GPL-3.0-or-later` remains a candidate for a future combined application. The initial runtime library inventory is permissive and the Vulkan headers provide a per-file notice. A future decision needs a compatibility review of the exact emulator components, statically linked dependencies, transitive code, platform runtime terms, test ROMs, and packaging boundary. The separate glslang compiler runs at build time and the app embeds SPIR-V generated from the project's shaders. That build relationship is distinct from shipping the compiler or linking an upstream compiler library into the application. [GNU license compatibility list](https://www.gnu.org/licenses/license-list.html) Â· [Dependency audit](DependencyAudit.md)

The optional SameBoy build ships the native v1.0.5 library and its open DMG/CGB boot firmware under the upstream Expat terms. Retain `LICENSE.SameBoy` with the runtime package. Sky Dock's source, tile graphics and synthesized effects are original project content under MIT. Its reproducible ROM leaves the cartridge logo bytes blank. The build package includes the generated original ROM and the two verified open boot images embedded in the adapter. [Homebrew provenance](HomebrewTestROM.md) Â· [Runtime license inventory](../THIRD_PARTY_LICENSES.md)

The optional ares build ships the shared cartridge DLL with the pinned source distribution's ISC and bundled notices. Keep `LICENSE.Ares` and `LICENSE.ymfm` with redistributed binaries. The root ares notice covers the compiled SLJIT engine under BSD-2-Clause and QON/QOI2 under MIT. Signal Yard and all four Signal Relay programs and their original art, effects and bootstrap code use the project MIT license. WLA-DX, cc65, Python and LLVM run at build time. Tool executables are outside the runtime package and retain their own redistribution terms. The runtime contains no proprietary firmware or commercial ROMs. [Exact source inventory](DependencyAudit.md) Â· [Homebrew provenance](HomebrewTesting.md)

## Milestone 11

Original analysis, tracking, recording, bounded decoder, authoring forms, schemas, tests and original-homebrew examples use the project MIT license. Runtime pins/licenses remain unchanged. No proprietary firmware, commercial ROM or extracted commercial images/audio are bundled.

RAM Discovery Studio remains a separate GPLv3 project. An independent format reader and external test invocation do not relicense it; its implementation/fixtures are not redistributed as MIT renderer files. Default observations contain references/digests rather than raw payloads. Explicit RAM exports can contain user/game data; file compatibility grants no content rights.

## Milestone 12 generated content

New reconstruction source, schemas, original robot/mesh-pose source, generated demonstration sprites and NES composite graphics are MIT under the repository license. Metadata preserves source author/license/provenance. Baking imported content does not grant redistribution rights, and a supplied license string is not automatically certified.

No commercial assets, BIOS, proprietary SDK, mandatory ML model or cloud service is introduced. Existing emulator notices must accompany distributions. External assets retain their own licenses. No GPL companion-tool source was copied into this MIT pipeline. [Audit](DependencyAudit.md).

## Milestone 14 local content

New library, batch and diagnostic code is MIT. CUE handling reuses the existing pinned ares/nall license obligations. No commercial ROM, disc, firmware, texture, model or audio was added to public fixtures or packaging. `test-results/` and `out/` remain ignored local artifact trees; a sanitized metadata projection is separate from captured observations. No network/cloud service is required.

The standalone M16 Ridge selected-model profile bundles only project-authored rules and an original 16x16 orange/cyan checker RGBA image under the project MIT license. Commercial textures, models, captures, copied native observations and firmware remain private. Complete native texture pages exist only in local runtime observations and are not redistributed.
