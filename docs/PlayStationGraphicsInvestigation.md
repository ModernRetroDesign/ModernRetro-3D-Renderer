# PlayStation graphics investigation

Historical Milestone 9 assessment. Milestone 10 implements the separately documented [PS1 integration](PS1Integration.md); its [pre-implementation investigation](PS1GraphicsInvestigation.md) records the verified boot/toolchain decisions and threading boundaries.

This is a source assessment of the same pinned ares v148 tree. **No PlayStation backend, boot firmware, game, compatibility level or graphics extractor is implemented.** PS2 is outside Milestone 9.

Primary inspected paths are `ares/ps1/gpu/gp0.cpp`, `gpu/io.cpp`, `gpu/gpu.cpp`, `cpu/interpreter-gte.cpp` and the CPU GTE decoder. GP0 writes at 0x1f801810 feed GPU commands and VRAM transfers. The GTE `RTP`, `RTPS` and `RTPT` routines perform matrix multiplication, perspective division and screen/depth FIFO updates. `RTP` exposes rotation, translation, input vectors, projection scale/offset and generated screen values before they are reduced to GPU commands.

GP0 polygon coordinates are screen-space values. GPU packets alone cannot uniquely recover original model/world geometry or a camera. Ordering tables, CPU-generated vertices, reused GTE state, affine texture mapping, semitransparency, CLUT/texture pages, draw-to-display and VRAM copy effects require PS1-specific state tracking. A draw-call or shared texture is not a semantic object ID.

A future implementation should observe complete GP0 packets/VRAM state and separately record GTE operations with register/matrix/FIFO provenance, frame/timeline IDs and bounded buffers. Correlating those streams is an inference problem, including CPU copies and packet reordering; ambiguous associations must remain ambiguous. A controlled original test ROM and independent semantic/camera telemetry should establish a narrow verified path first. Legal boot requirements need their own audit.

The common `Graphics3DFrame`, coordinate spaces, provenance, capability reports, owned meshes/textures, renderer resource ownership and profile replacement machinery can be reused. The N64 dispatcher/DMEM task format, microcode signatures and RDP parser should not be forced onto PS1. Unsupported graphics keep original output, and any future source reconstruction must be compared against native emulation with capture enabled/disabled.

Primary source: [ares v148 PlayStation tree](https://github.com/ares-emulator/ares/tree/v148/ares/ps1), [GTE operations](https://github.com/ares-emulator/ares/blob/v148/ares/ps1/cpu/interpreter-gte.cpp), [GP0 processing](https://github.com/ares-emulator/ares/blob/v148/ares/ps1/gpu/gp0.cpp).
