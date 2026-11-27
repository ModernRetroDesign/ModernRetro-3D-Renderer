# Third-party dependencies and notices

Milestone 22 optionally links **FFmpeg 8.0.3** shared libraries (LGPL-2.1-or-later),
commit `8ae0b34901ba60a802f183ee75a250a9fc3e09a5`. The decoder-only build disables GPL,
nonfree, version-3-only features, network, external codecs and encoders. Enabled
releases include matching unmodified source, full terms, build recipe/configuration
and notices under `third_party/ffmpeg`; replacing those shared libraries is allowed.
See [cinematic presentation](docs/CinematicPresentation.md). Project code remains MIT.
The separate locally installed FFmpeg 8.0 encoder mentioned below is a fixture build
tool and is never linked or packaged. Existing dependency/core pins remain unchanged.

Milestone 21 adds decoder-only dr_wav/dr_flac (dr_libs revision
`e381981afa52800b9a3864df548353ff67252fbc`, MIT-0 option) and stb_vorbis
(stb revision `6b5799bae8a1fe3792691ef4b72ae26434c3e799`, MIT option).
Unmodified vendored files, upstream alternatives and SHA-256 identities are in
`third_party/dr_libs` and `third_party/stb`. Their complete notices are reproduced
in `THIRD_PARTY_NOTICES.txt` by the existing release notice generator. No existing
dependency revision, emulator source or license term changes. Original test
tones use the repository MIT license. FFmpeg 8.0 is used only locally to encode
test fixtures and is not linked or redistributed.

Milestone 10's PS1 runtime uses the same pinned ares v148 and existing notices. PSn00bSDK v0.24 was audited but is not incorporated or distributed; original PS1 homebrew uses the existing Zig/LLVM build-only toolchain. No Sony firmware or SDK is included. [PS1 revision, archive and license audit](docs/DependencyAudit.md)

Milestone 9 retains ares v148 and adds its bundled N64/paraLLEl-RDP path. The native SDK/application now ships `LICENSE.N64` in addition to `LICENSE.Ares` and `LICENSE.ymfm`. It collects exact source notices for paraLLEl-RDP (MIT), Granite Vulkan/util (MIT), its bundled volk (MIT), and pinned Khronos headers (Apache-2.0 with source copyright notices and full terms). xxHash's BSD-2-Clause notice is already reproduced in ares's root license. See [the reproducible collector](tools/package_n64_notices.py) and [the N64 audit](docs/DependencyAudit.md).

Zig 0.14.1's official Windows compiler archive is a pinned build-only dependency (MIT distribution with bundled LLVM/Clang component terms). It compiles only project-authored MIPS source. Existing LLVM 20.1.8 supplies LLD/objcopy/nm. No compiler runtime, Nintendo firmware/SDK, external homebrew library, commercial ROM or extracted commercial asset is linked into or packaged with the original demo. All native N64 renderer code comes from the enclosing verified ares archive.

Milestone 8 adds project-authored MIT rendering, glTF-subset parsing, particles, materials and demonstration content using the existing dependency pins. The material generator derives its glTF fixture from the project's original barricade geometry.

The exact dependencies that CMake fetches, including archive hashes, are listed in [cmake/Dependencies.cmake](cmake/Dependencies.cmake). The upstream notices linked below apply to those dependencies. Keep the full upstream notices with any redistributed source or binary as required by the component's terms.

| Component | Revision | Role | License and notice |
| --- | --- | --- | --- |
| SDL3 | `release-3.4.16` | Statically linked Windows windowing, keyboard and gamepad input, and Vulkan surface support | [Zlib](https://github.com/libsdl-org/SDL/blob/release-3.4.16/LICENSE.txt) |
| SDL bundled stb_image | `2.30` in `release-3.4.16` | PNG decoding through SDL's built-in decoder | [MIT option](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/video/stb_image.h), also offered as a public-domain alternative |
| SDL bundled HIDAPI | Within `release-3.4.16` | Native controller device access and SDL's virtual controller build requirement | [BSD-3-Clause option](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/hidapi/LICENSE-bsd.txt) |
| SDL bundled native code | Same SDL3 archive | Vulkan headers, library fallbacks and image conversion | Khronos `Apache-2.0 OR MIT`, [SunPro notices](https://github.com/libsdl-org/SDL/tree/release-3.4.16/src/libm), [BSD-3-Clause YUV conversion](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/video/yuv2rgb/LICENSE), and [stdlib notices](https://github.com/libsdl-org/SDL/tree/release-3.4.16/src/stdlib), including `Zlib`, `CC0-1.0` and public-domain sources |
| Vulkan-Headers | `vulkan-sdk-1.4.321.0` | Vulkan C API declarations | [Apache-2.0 and MIT per file](https://github.com/KhronosGroup/Vulkan-Headers/blob/vulkan-sdk-1.4.321.0/LICENSE.md) |
| volk | `vulkan-sdk-1.4.321.0` | Statically linked Vulkan function dispatch | [MIT](https://github.com/zeux/volk/blob/vulkan-sdk-1.4.321.0/LICENSE.md) |
| Dear ImGui | `v1.91.9b` | Statically linked overlay and SDL3/Vulkan backends | [MIT](https://github.com/ocornut/imgui/blob/v1.91.9b/LICENSE.txt) |
| Embedded ImGui font and stb code | Within `v1.91.9b` | Default glyph atlas, font packing and editing | [ProggyClean `MIT`](https://github.com/ocornut/imgui/blob/v1.91.9b/docs/FONTS.md), upstream stb [MIT option](https://github.com/ocornut/imgui/blob/v1.91.9b/imstb_truetype.h), also offered for [rectpack](https://github.com/ocornut/imgui/blob/v1.91.9b/imstb_rectpack.h) and [textedit](https://github.com/ocornut/imgui/blob/v1.91.9b/imstb_textedit.h) |
| doctest | `v2.4.12` | Tests | [MIT](https://github.com/doctest/doctest/blob/v2.4.12/LICENSE.txt) |
| nlohmann/json | `v3.12.0` | Header-only parser for sprite atlas metadata. The included build headers carry MIT SPDX notices. | [MIT](https://github.com/nlohmann/json/blob/v3.12.0/LICENSE.MIT) |
| glslang | `15.1.0` | Standalone build-time shader compiler | [BSD-3-Clause, BSD-2-Clause, MIT, Apache-2.0 and generated parser notices](https://github.com/KhronosGroup/glslang/blob/15.1.0/LICENSE.txt), including `GPL-3.0-or-later WITH Bison-exception-2.2` notices in generated grammar sources |
| Vulkan Loader | System installation | Loads the installed Vulkan runtime driver | [Apache-2.0 and component notices](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/LICENSE.txt) |
| Khronos validation layers | Installed optionally, including the 2026-11-17 nightly used in verification | Debug and GPU development testing | [Apache-2.0 and component notices](https://github.com/KhronosGroup/Vulkan-ValidationLayers) |

CMake/CTest (`BSD-3-Clause`), Python (`Python-2.0` family and bundled notices), and optional Ninja (`Apache-2.0`) are build tools. MSVC, the Windows SDK and runtime, and the installed GPU driver are platform prerequisites distributed by their vendors. The application uses the system's installation of those tools and drivers. The pinned build disables glslang's external SPIR-V optimizer and tests, along with SDL's libusb backend and unused render/GPU paths. The overlay uses the default ImGui font.

Milestone 3 enables the pinned SDL3 joystick/gamepad subsystem and uses the operating system's controller APIs. The arena geometry, expanded robot atlas, and soft shadow stamp are original project content under the repository MIT license. Dependency pins are unchanged.

Milestone 4 uses the same nlohmann/json pin for profile, schema and mesh data. The schema evaluator, original barricade mesh and industrial RGBA8 texture are covered by the repository MIT license. Dependency pins are unchanged.

The optional Milestone 5 build links SameBoy **v1.0.5**, commit `ea667ad79aa28409f034b1fd6da7304e1844750d`, as `libsameboy.dll`. Preserve the upstream Expat license (SPDX MIT) shipped as `LICENSE.SameBoy`. The upstream `BootROMs/hardware.inc` uses CC0-1.0. The licensed source paths and supported build options are recorded in the dependency audit. [SameBoy license](https://github.com/LIJI32/SameBoy/blob/v1.0.5/LICENSE) · [Dependency audit](docs/DependencyAudit.md)

Build-only tools used for SameBoy and the demo are LLVM 20.1.8 (Apache-2.0 with LLVM exceptions), RGBDS 1.0.4 (MIT), GNU Make 4.4.1 (GPL-3.0-or-later), Git Bash, and cppp commit `698b848f7ea38551a95d13b415629472a9c17d6b` (GPL-2.0-or-later). Tool binaries stay outside the runtime package. The Sky Dock ROM and the two replacement models are original MIT-licensed project content. [RGBDS license](https://github.com/gbdev/rgbds/blob/v1.0.4/LICENSE) · [LLVM notice](https://github.com/llvm/llvm-project/blob/llvmorg-20.1.8/LICENSE.TXT) · [cppp COPYING](https://github.com/LIJI32/cppp/blob/698b848f7ea38551a95d13b415629472a9c17d6b/COPYING)

The optional ares package includes `mrr_ares_native.dll` built from ares **v148**, commit `0aafd85789215e84e1e43415c07d4c88461b7899`. Keep `LICENSE.Ares` (including ares's ISC and bundled notices) and `LICENSE.ymfm` (BSD-3-Clause). The root notice includes the compiled SLJIT engine (BSD-2-Clause) and QON/QOI2 codec (MIT, Roger Sanders). [Pinned ares license](https://github.com/ares-emulator/ares/blob/v148/LICENSE) · [ymfm license](https://github.com/ares-emulator/ares/blob/v148/thirdparty/ymfm/LICENSE)

WLA-DX v10.7 (GPL-2.0-or-later), cc65 V2.19 (Zlib), LLVM 20.1.8 (Apache-2.0 WITH LLVM-exception) and Python are build tools. The native package excludes the tool executables. Signal Yard, all four Signal Relay cartridges, and the embedded GBA entry and SNES SPC idle stubs are built from project-authored MIT code and art. [WLA-DX license](https://github.com/vhelin/wla-dx/blob/v10.7/LICENSE) · [cc65 license](https://github.com/cc65/cc65/blob/V2.19/LICENSE) · [LLVM notice](https://github.com/llvm/llvm-project/blob/llvmorg-20.1.8/LICENSE.TXT) · [Dependency audit](docs/DependencyAudit.md)

## Milestone 11 external-format audit

No new linked runtime dependency. RAM Discovery Studio is a separate GPLv3 project used for local schema/export inspection and invoking its existing test. Its implementation/sample fixtures are not part of this distributed renderer. The independent reader and original-homebrew examples use this project's MIT license.
