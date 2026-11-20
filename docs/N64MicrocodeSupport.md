# N64 microcode support

| Path | Status | Scope |
| --- | --- | --- |
| Original `MRR-RSP-1` dispatcher | Verified | Exact eight-word program followed by zeroed IMEM; complete DMEM task and supported native RDP state required. |
| RDP triangle stream | Verified raster observations | Screen-space edge reconstruction, depth/texturing/shading flags and command offsets. Does not independently establish model/world transforms or gameplay identity. |
| F3D / F3DEX / F3DEX2 | Unsupported | No opcode tables or segmented-address interpretation implemented. |
| Other/custom microcode | Unsupported | Native execution retained, world reconstruction rejected. |

The uploaded eight words are `8c080010 8c090014 40884000 40894800 0000000d 00000000 00000000 00000000`. They load task RDP addresses, write DPC start/end, then BREAK. CPU code owns the original vertex transformation, six-plane clipping, projection, attribute generation and gameplay. There is no claim that the dispatcher transforms vertices.

The compiler gives the program eight-byte alignment, checked against linker symbols. This matters because native RSP DMA masks low address bits. Matching the full active IMEM rejects modified unused padding as well as changed instructions. The unsupported-image test changes unexecuted uploaded padding, proves identical native pixels, and requires empty world geometry and rejected semantic replacements.

The game profile declares `compatibility.graphicsDecoder` version 1, decoder `mrr-rsp-1`, and full 4096-byte IMEM SHA-256 `5cb67061e8e1021c671f35f0d085aa61911ee14046f57b83e81728db79de9776`. The optional versioned metadata preserves older profiles. The N64 semantic decoder rejects a mismatching declared decoder/image expectation; actual capture still checks the complete associated instruction image.

Each future `IN64MicrocodeDecoder` must recognize its own image/signature, validate pointers and budgets, state its supported command/version variants, preserve coordinate-space provenance, and reject unsupported features. Game-specific telemetry remains optional to graphics extraction. Neither an N64 console ID nor a familiar RSP instruction prefix establishes retail compatibility.
