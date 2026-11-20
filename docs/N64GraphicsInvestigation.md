# Pinned ares N64 graphics investigation

Inspected ares v148 commit `0aafd85789215e84e1e43415c07d4c88461b7899`, archive SHA-256 `6d4370c39a2e43f20a934ea86b99aec3315170634f12240a1255c0ac61447d99`. The source inventory and fail-closed overlay anchors are in [the native CMake target](../cmake/AresNative/CMakeLists.txt).

| Stage | Pinned source | Finding and implemented boundary |
| --- | --- | --- |
| Boot/system | `ares/n64/system/system.cpp`, `pif/pif.cpp`, `cpu/cpu.cpp` | Native CPU reset begins at PIF ROM. The original host-supplied stub boots only the controlled cartridge family. |
| Work memory | `rdram/rdram.cpp`, `memory/lsb/writable.hpp` | Four MiB selected. Host storage is word-swizzled; snapshots expose logical big-endian bytes. |
| CPU graphics | Original `homebrew/n64-demo/demo.c` | CPU transforms, clips and projects the demo's submitted vertices. The supported RSP program dispatches the resulting native RDP span. |
| RSP | `rsp/rsp.cpp`, `rsp/dma.cpp` | Observe the actual completed read-transfer step's RDRAM address, local address, length and IMEM/DMEM destination. Copy a complete 4 KiB task input. The active IMEM image identifies the decoder. |
| Native RDP | `vulkan/vulkan.cpp` | Observe each complete command immediately before `CommandProcessor::enqueue_command`. Partial commands remain under upstream queue semantics. SyncFull's upstream timeline wait and IRQ are untouched. |
| Video | `vi/vi.cpp` | Snapshot at the active refresh boundary. Upstream scanout mapping/readback waits are retained, followed by the existing platform video copy. |
| Input | `controller/gamepad/gamepad.cpp` | Native Joybus read polls buttons and axes. ares applies its original deadzone/response and octagonal gate. |

The pinned software RDP's triangle, rectangle and state drawing functions are empty. Its VI memory scanout is not a usable native 3D fallback. Milestone 9 therefore builds the bundled paraLLEl-RDP renderer. A supported Vulkan driver is required for native N64 graphics even in windowless N64 tests; earlier console headless tests do not load this renderer.

The native target imports the exact `_parallel_rdp_sources` list from the pinned upstream CMake file, plus the N64 unity core and SM5K component. It excludes hiro, ruby, mia, all bundled Nintendo PIF firmware files and external BIOS packages. The original dispatch microcode is not F3D/F3DEX. No retail game or arbitrary custom microcode compatibility was inferred from this demo.

Primary source: [ares v148 N64 tree](https://github.com/ares-emulator/ares/tree/v148/ares/n64), [upstream renderer boundary](https://github.com/ares-emulator/ares/blob/v148/ares/n64/vulkan/vulkan.cpp), [software RDP](https://github.com/ares-emulator/ares/blob/v148/ares/n64/rdp/render.cpp).
