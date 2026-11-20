# Graphics capture protocol

The bridge publishes owned CPU byte snapshots; pointers remain borrowed until the next mutation, following the existing backend contract. The application copies needed data into immutable `Graphics3DFrame` ownership before rendering. No GPU handles, live emulator pointers or callbacks enter a renderer-side mesh.

## Version-one MRR task

The 4096-byte input at physical 0x4000 is copied when a real 4096-byte RSP DMA read targets DMEM address zero. Every scalar is a big-endian 32-bit word except the packed index and texture arrays. The ROM clears reserved words each update.

| Word offset | Layout |
| --- | --- |
| 0–5 | `MRR9`, version 1, game counter, draw count 10, physical RDP start/end |
| 6–7 | Texture format 0 = scoped RGBA16; width/height 8/8 |
| 8–15 | Eye XYZ Q8, yaw, target XYZ Q8, focal length in pixels |
| 16–24 | Right, up, forward basis rows, Q10 |
| 25–30 | Near/far Q8, overflow flag, event, sequence, associated game counter |
| 32 + 64 × draw | ID, type, translation XYZ Q8, scale XYZ Q8, yaw, RGBA8 primitive color, visibility, health |
| draw + 16 … 39 | Eight submitted world-space vertices, XYZ Q8 |
| 800 | 36 byte-sized triangle indices |
| 832 | 64 big-endian RGB5551 texels |
| 900 | Eight model-space XYZ vertices, Q8 |

The original RSP dispatcher reads task words 4/5 and submits the bounded native RDP span. CPU code reads the submitted world positions for projection. The host does not reinterpret semantic telemetry boxes as native geometry.

The RDP observer copies complete commands immediately before upstream enqueue, up to 8192 words. SyncFull preserves a separate completed task, command buffer and its DMA-associated IMEM image; later pending work cannot overwrite those completed bytes. The upstream timeline wait still governs the native IRQ. VI snapshots publish the completed observation alongside physical RAM and pixels. The ROM uses two native color buffers and commits semantic telemetry after the GPU completes. Decoder counter equality prevents mixing a new task with an old game frame.

`n64-capture-state` words are enabled, completed words, completed triangles, dropped records, current VI address, GPU enabled, then reserved. Overflow and unsupported state fail closed. Native triangle commands remain tagged **screen space**; local/world/camera data comes only from the recognized task protocol. Geometry/texture signatures are content-based cache keys, not cryptographic ROM identity; SHA-256 remains the game compatibility gate.

The observer never changes RDRAM, microcode, DPC pointers, scheduling, input, video or native synchronization. Capture disable clears its buffers and skips copies. Reset clears observer state while preserving the selected enable flag. Deterministic tests compare committed telemetry and native pixels with capture enabled/disabled. [Source patch inventory](N64GraphicsInvestigation.md)
