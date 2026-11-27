# Existing emulator integration architecture

November 20, 2026. Read-only inspection of the selected source/build and Windows PE imports. This diagram describes the implemented architecture; proposed improvements are listed separately and were not implemented. [License audit](EMULATOR_LICENSE_AUDIT.md) · [action plan](LICENSE_COMPLIANCE_ACTION_PLAN.md).

```mermaid
flowchart TD
    APP[Renderer application / native compatibility runner]
    IFACE[Project CartridgeBackend interface]
    SB[Project SameBoy adapter and C bridge]
    AR[Project ares adapter and native C ABI]
    SBDLL[libsameboy.dll: pinned upstream Core]
    ARDLL[mrr_ares_native.dll: selected ares cores + generated observation overlays]
    N64[Vendored paraLLEl-RDP / Granite / volk]
    OBS[Copied immutable RAM / graphics / frame / audio observations]
    PROFILE[Project declarative profiles / decoders / reconstruction]
    VK[Project Vulkan presentation + static SDL / ImGui / volk / JSON]
    DRIVER[Installed Vulkan loader and driver]
    CHILD[Isolated mrr_compatibility_runner child process]
    APP --> IFACE
    IFACE --> SB --> SBDLL
    IFACE --> AR --> ARDLL
    ARDLL --> N64 --> DRIVER
    SBDLL --> OBS
    ARDLL --> OBS
    OBS --> PROFILE --> VK --> DRIVER
    APP -->|Windows job / command line / local JSON reports| CHILD
    CHILD --> IFACE
```

## Integration inventory

| Aspect | SameBoy | ares |
| --- | --- | --- |
| Main project sources | `adapters/sameboy/SameBoyAdapter.cpp`, `SameBoyBridge.c/.h`, `src/emulation/HomebrewDecoder.cpp` | `adapters/ares/AresAdapter.cpp`, `AresBridge.cpp/.h`, `NativeHost.hpp`, `NativeNes/MasterSystem/Genesis/Snes/Gba/N64/Ps1.cpp`; shared `src/emulation/*Graphics.cpp` and decoders |
| Build definition | `cmake/SameBoy.cmake`, `tools/build_sameboy.ps1` | `cmake/Ares.cmake`, `cmake/AresNative/CMakeLists.txt`, `tools/build_ares.ps1` |
| Actual linking | Project adapter/bridge static objects; upstream `libsameboy.dll` dynamically imported with import library | Project adapter static; custom `mrr_ares_native.dll` dynamically imported; selected upstream implementations and subcomponents compiled into DLL |
| Upstream modification | Selected source tree used for upstream library build; build-time feature flags and header preprocessing; project bridge uses existing public C APIs. No observation patch to SameBoy Core required by current integration | Generated include overlays insert capture/frame hooks and adjust the selected video Threaded configuration; copied source fragments/resources compiled with original pinned tree. It is a modified native build even though extracted upstream files stay pristine |
| Communication | In-process C calls, callbacks and copied buffers | In-process project C ABI, `ares::Platform` input/video/audio/events, debugger-memory nodes and narrow private accessors/hooks |
| Video/audio | Emulator framebuffer and sample callbacks; app supplies host buffer/audio sink | Emulator platform framebuffer/sample delivery; N64 also owns a separate native Vulkan rendering context |
| Memory | `GB_get_direct_access` for explicit domains; adapter copies selected observations | `ares::Node::Debugger::Memory` and bounded core-specific observation adapters, including VRAM/OAM/register/command data |
| External emulator executable | None | None |
| Libretro/plugin loader/shared-memory protocol | None selected | None selected |
| Redistributed native code | DLL plus embedded selected open replacement boot images in project adapter | DLL plus original fixture boot/reset programs; no original ares GUI executable |
| License duties | MIT/Expat notice, selected boot-source/component provenance | ISC/BSD/MIT/Apache component notice bundle; no blanket source-publication duty from these grants |

PE import inspection of `out/build/verified/Release/ModernRetro3dRenderer.exe` confirms both emulator DLL imports and MSVC/UCRT/Windows libraries. The ares DLL imports Windows networking/OS/VC runtime libraries; it does not start an ares GUI. SDL/ImGui/volk are static application code. Runtime Vulkan loading is distinct from static dispatch implementation and declaration headers. Dynamic linking does not remove notice duties and is not a general copyleft exemption.

## Boundaries and existing instrumentation

`include/ModernRetro3dRenderer/CartridgeBackend.hpp` and `CartridgeSession` separate execution/input/lifecycle from interpretation and presentation. `src/compatibility/NativeHost.cpp` invokes the same selected native adapters for actual-game scenarios. The emulator remains responsible for hardware execution, native output and game behavior; profiles and workers interpret copied observations.

SameBoy bridge sets boot-load, RGB encode and vblank callbacks, obtains direct-access domains and produces copied graphics metadata. Feature flags disable debugger/cheats/rewind in the selected library build; this is a technical capability limit, not a license prohibition. Its API can permit more access than this renderer authorizes. No general RAM mutation or companion injection capability is adopted.

ares native build selects the seven existing console families and supporting CPU/audio components, ymfm, QON, SLJIT, nall and libco. N64 uses the enclosing upstream `_parallel_rdp_sources` inventory. PS1 uses the pinned software GPU/GTE path. Generated overlays in the ignored SDK contain source-derived code; their original licenses are not replaced by project MIT merely because CMake generated them. [Current overlay/source scope policy](../../compatibility/emulator-observation-policy.json), [build implementation](../../cmake/AresNative/CMakeLists.txt) and [prior scope review](../Milestone16Ps1SourceReview.md) identify the existing changes. This audit does not independently recertify their timing/accuracy semantics or authorize more changes.

Inputs, native audio/video and observed memory are ordinary API data, but game-derived payloads may carry third-party rights. A legal right to instrument emulator code is not a right to redistribute the content it exposes. Selecting source data must retain the game's unavailable/uncertain reconstruction boundaries.

## External processes and download/build paths

The one implemented isolated emulator-host process is **the project's own** `mrr_compatibility_runner.exe`. `src/compatibility/LibraryCommand.cpp` uses `CreateProcessW`, local arguments/reports, Windows job ownership, cancellation/timeouts and resource bounds. The child links/loads the same cores. It is not an independent stock-emulator IPC strategy and does not make any combined-license question disappear.

Build processes launch CMake/Ninja, Clang/LLD/LLVM utilities, GNU Make/Bash/cppp, RGBDS, cc65 and WLA-DX. These are tool executions, not gameplay emulators. FetchContent in `cmake/Dependencies.cmake` retrieves fixed URLs/hashes unless existing local archives are supplied. `build_ares.ps1` and `build_sameboy.ps1` consume supplied hash-pinned source archives and create isolated build trees; they do not select alternate cores. `prepare_n64_toolchain.ps1` verifies/extracts a supplied Zig archive. No active Git submodule or libretro/package-manager integration was identified.

The independent RAM Discovery Studio can launch MesenCE according to its own documentation. Renderer interoperability reads/round-trips bounded interchange data and previously invoked an existing external test binary. It does not link Studio, launch MesenCE or use Studio's RAM writer/freeze features. Its external licensing remains separate and must be assessed if that distribution/integration changes.

## Packaging and distribution concerns

The native notice copy functions work for the inspected emulator notices. The application asset target copies whole `profiles` and `compatibility` directories, shaders and demo art but does not assemble a complete general notice bundle or a release allowlist. Actual staging contains private generated profiles and many test executables. These facts motivate F01–F03; they are not a claim that the folder was released.

Recommended architecture is to retain the existing pinned adapter/interface separation and prefer public observation APIs. A reviewed release manifest should bind executable/DLL identity, exact component notices and an explicit public asset/profile allowlist. A future separately authorized GPL integration should be designed around the desired functionality and its actual distribution obligations, not a presumed DLL/process loophole. No architecture change was implemented by this audit.
