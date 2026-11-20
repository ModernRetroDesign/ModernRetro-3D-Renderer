# SameBoy adapter

The Windows x64 adapter uses SameBoy **v1.0.5** at commit `ea667ad79aa28409f034b1fd6da7304e1844750d`. The tagged source archive has SHA-256 `fb61a80c829a340069c05435c05fdc861a3ef42f2d51c6f1316af55928189f60`. The runtime uses the upstream DLL, its generated public headers, and the open DMG and CGB boot images built from the same tree. [Release](https://github.com/LIJI32/SameBoy/releases/tag/v1.0.5) · [Source archive](https://codeload.github.com/LIJI32/SameBoy/tar.gz/refs/tags/v1.0.5) · [Native API](https://github.com/LIJI32/SameBoy/wiki)

## Build

Use an x64 Visual Studio Developer PowerShell with the Windows SDK, LLVM 20.1.8 including its resource headers, RGBDS 1.0.4, Git Bash, and GNU Make 4.4.1. The verified Windows workflow used the upstream `lib` target with `CONF=release`. The script passes `DISABLE_DEBUGGER=1 DISABLE_CHEATS=1 DISABLE_CHEAT_SEARCH=1 DISABLE_REWIND=1` for the library and builds the two boot images separately. It verifies both input source archives before extracting them.

```powershell
.\tools\build_sameboy.ps1 -Archive out/archives/SameBoy.tar.gz `
  -CpppArchive out/archives/cppp.tar.gz -LlvmBin out/tools/llvm-20.1.8/bin `
  -RgbdsBin out/tools/rgbds-1.0.4 -MakeExe out/tools/make-4.4.1/bin/make.exe
.\tools\dev.ps1 -Ninja -GpuTest -ArchiveDirectory out/archives `
  -SameBoyRoot out/sameboy-v1.0.5 -SameBoyLlvmDir out/tools/llvm-20.1.8/bin `
  -RgbdsDir out/tools/rgbds-1.0.4
```

Use the [cppp source archive](https://codeload.github.com/LIJI32/cppp/tar.gz/698b848f7ea38551a95d13b415629472a9c17d6b) at commit `698b848f7ea38551a95d13b415629472a9c17d6b` with SHA-256 `772027024a09e0cbb831def1c9b3d6835d68f56f5ea465b2817089ef0332fa74`. The script uses the unmodified upstream Makefile and accepts explicit Git Bash paths for other Git installations. CMake uses `MRR_SAMEBOY_ROOT`, `MRR_SAMEBOY_LLVM_DIR` and `MRR_RGBDS_DIR`. An empty SameBoy root builds the original mock application without the native dependency.

| Windows tool archive | SHA-256 of the verified download |
| --- | --- |
| [LLVM 20.1.8 win64](https://github.com/llvm/llvm-project/releases/download/llvmorg-20.1.8/LLVM-20.1.8-win64.exe) | `3197846a2b19063687dd56e93e34cd941e3548d907f23a6131571321bdf9fe7b` |
| [RGBDS 1.0.4 win64](https://github.com/gbdev/rgbds/releases/download/v1.0.4/rgbds-win64.zip) | `bd1d7e386f290afd57f4ea9a7353bfcd4ae10884a94c5c1f2fc42a75db7f97e6` |
| [Make 4.4.1, ezwinports](https://sourceforge.net/projects/ezwinports/files/make-4.4.1-without-guile-w32-bin.zip/download) | `fb66a02b530f7466f6222ce53c0b602c5288e601547a034e4156a512dd895ee7` |

The generated SameBoy headers use Clang extensions. Only the private C bridge includes them. The adapter and application compile with MSVC and exchange plain C types with the bridge. The built application needs `libsameboy.dll` beside it, the standard Windows runtime and CNG, and the existing SDL3/Vulkan stack. RGBDS, LLVM, Make, Bash and cppp are development tools. SameBoy upstream describes macOS, Ubuntu, and Windows builds. The project's native integration was verified on Windows x64. [Windows build guide](https://github.com/LIJI32/SameBoy/blob/v1.0.5/build-faq.md)

## Lifecycle

`SameBoyAdapter` implements `IEmulatorBackend`. It checks file size, header size declaration and checksum, computes SHA-256 on the exact bytes, and loads with `GB_load_rom_from_buffer`. It selects DMG-B or CGB-E using the cartridge color flag. `GB_alloc`, `GB_init`, `GB_reset` and `GB_dealloc` own the native lifecycle. The boot callback loads the verified open firmware through `GB_load_boot_rom_from_buffer`. CMake checks both boot image hashes before embedding them.

One owner thread drives all native calls. `GB_set_key_mask` applies the held controls immediately before `GB_run_frame`. `GB_set_pixels_output`, the RGB callback and the vblank callback report the real 160×144 framebuffer and indicate normal, repeated, or blank output. `GB_get_direct_access` supplies bounded physical regions. `GB_set_sample_rate` and `GB_apu_set_sample_callback` publish 48 kHz stereo samples.

Battery-backed cartridges expose an exact-size data import and export via `GB_save_battery_size`, `GB_save_battery_to_buffer` and `GB_load_battery_from_buffer`. The desktop session does not yet manage save files. Save-state UI, rewind, live CPU register debugging, cartridge peripherals and link emulation are outside this milestone. [Memory inspection](MemoryInspection.md) · [Frame synchronization](FrameSynchronization.md)
