# Nintendo 64 integration

Milestone 9 runs the original `ModernRetro3dRendererN64Demo.z64` through the pinned ares v148 VR4300, RSP, RDP, VI, SI and controller implementations. The ROM owns movement, gravity, solid collision, jumping, enemy patrols, damage, melee, pickup, death and respawn. The application supplies input and presents copied observations.

The supported boot scope is the project's 128 KiB, big-endian `.z64` direct-boot family with the `MRRN64` marker. This adapter supplies an original 0x7c0-byte PIF reset program. It copies cartridge payload into physical RDRAM at 0x10000 and enters KSEG0 at 0x80010000. It is not Nintendo's IPL/PIF firmware, does not emulate stock IPL3 authentication, and does not establish commercial-ROM or physical-console boot compatibility. Unknown families and byte-swapped formats are rejected before unloading the active cartridge.

## Ownership and synchronization

The existing ares bridge retains one native platform and owner thread. The N64 core owns its own paraLLEl-RDP Vulkan instance, device, queues, synchronization and scanout thread. The application Vulkan renderer owns its own resources. No Vulkan handle crosses the C ABI. Native VI readback becomes a copied RGBA8 frame; RSP/RDP observers publish bounded byte snapshots. SyncFull completes native work before the ROM changes its VI address and telemetry commit. Snapshot capture occurs at the active VI boundary before the next game update. Startup without a configured VI is reported as unavailable video.

The ROM's mode produces 263 lines of 3094 quarter-clocks with one shorter leap line, at ares's 48,681,818 Hz NTSC video clock. The adapter uses 48,681,818 / 813,721 Hz rather than the upstream rounded 60 Hz hint. Frame association uses the adapter video sequence and an independent committed ROM counter. A ROM game update may span more than one video interval.

## Controls and presentation

Launch `ModernRetro3dRenderer.exe --console-demo n64`. Left stick or arrows move in X/Z; A (Space/Z) jumps; B (X) or Z (Shift/left trigger) attacks; Start respawns. C-left/right (J/L or right stick) orbit the original camera. C-up/down (I/K or right stick) change distance. Q/E map L/R. The existing pause, reset, single-step and focus cancellation behavior applies.

Use the View selector or F7 for native video, replacement and comparison. Visual profiles select original geometry, meshes, sprites or hybrid. Free/orbit presentation cameras and profile camera settings change only presentation. F8 opens N64 capture diagnostics. Existing memory inspection and profile save-copy authoring remain shared.

The included game does not program AI sound output. The native audio path is connected and bounded, but an audible N64 demo is not claimed. Cartridge saves and save-state import/export remain unavailable. [Build](Building.md) · [Source investigation](N64GraphicsInvestigation.md) · [Verified scope](CompatibilityMatrix.md)
