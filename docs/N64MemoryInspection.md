# N64 memory inspection

All adapter reads are bounded, read-only, relative to the selected snapshot region and associated with the latest active VI boundary. Published bytes are logical big-endian bytes. `rdram` describes physical memory, including the distinction from dirty CPU cache contents; it is not a CPU virtual-address/cache debugger.

| Region | Base | Bytes | Meaning |
| --- | --- | ---: | --- |
| `rdram` | physical 0 | 4,194,304 | Complete physical RDRAM snapshot, endian corrected. |
| `rsp-imem` | 0x04001000 | 4096 | Active RSP instruction image. |
| `n64-rsp-imem` | region-relative 0 | 4096 | Instruction image associated with the completed task, preserved separately from later live IMEM. |
| `n64-task` | region-relative 0 | 4096 | Task copied at actual RSP DMA and completed by observed SyncFull. |
| `n64-rdp` | region-relative 0 | 32768 | Logical big-endian words copied at upstream native command enqueue. Only the completed word count is meaningful. |
| `n64-capture-state` | region-relative 0 | 32 | Enable flag, completed words/triangles, dropped records, VI address and native GPU availability. |

The original ROM uses uncached KSEG1 addresses for telemetry at 0xa0001000, Joybus DMA at 0xa0003000, task at 0xa0004000 and commands at 0xa0020000. Cached CPU code/data begin at 0x80010000; the stack is cached at 0x803ffff0. The verified linked BSS ends at 0x80018260 in the current fixture. The build checks the entry, DMA alignment and that BSS remains below the command buffer; generated `demo.map` and `demo.sym` are authoritative after changes.

Framebuffers occupy physical 0x100000 and 0x130000; depth uses 0x160000. No host memory write API is exposed. The Memory panel supports hex offsets, changed bytes, signed/unsigned views and watches. Reads before a valid snapshot or beyond a region return typed errors. Graphics capture disable/reset clears observer data while retaining emulation and ordinary physical memory/video observation.

[Telemetry fields](N64HomebrewDemo.md) · [Native boundaries](N64GraphicsInvestigation.md)
