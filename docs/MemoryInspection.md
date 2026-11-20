# Game Boy memory inspection

After each SameBoy frame boundary, the adapter copies supported regions into owned, fixed-limit buffers. The reader takes a region ID, offset relative to that region, and destination span. Reads are checked against the copied length without offset addition overflow. The viewer and decoder run on the same owner thread and never hold native pointers.

| Region | CPU window | Snapshot contents |
| --- | --- | --- |
| `wram` | `$C000` and `$D000` | 8 KiB on DMG or 32 KiB on CGB, 4 KiB banks |
| `vram` | `$8000` | 8 KiB on DMG or 16 KiB on CGB, 8 KiB banks |
| `hram` | `$FF80` | 127 bytes |
| `oam` | `$FE00` | 160 bytes, 40 hardware sprite entries |
| `io` / `ie` | `$FF00` / `$FFFF` | Backing I/O bytes and interrupt enable |
| `cart-ram` | `$A000` | Controller-provided physical RAM when present |
| `bg-palette` / `obj-palette` | `$FF69` / `$FF6B` | CGB palette RAM |

Bank metadata reports the active bank. A physical bank's offset is its index times the bank size. The CPU-selected bank does not remap offsets into physical snapshots. I/O snapshots read backing bytes with no bus cycles or register side effects. Live CPU address space, write access, and CPU registers are separate capabilities.

Use **Memory** to inspect the captured frame number, select a region, enter a hexadecimal offset, and watch up to eight locations. Live mode highlights changes relative to the previously shown snapshot. Turn it off and use **Refresh** to capture on demand. Hover a byte for hexadecimal, unsigned decimal, and signed decimal interpretation.

Use **Graphics** for LCD control, scroll and window registers, background and window map IDs, decoded tileset pixel indices, and hardware OAM positions, tile IDs and attributes. CGB palette RAM is displayed when available. Hardware objects can be off-screen, change during a frame, or form parts of a single game object. Collision and gameplay identity come from a separate verified decoder. [Decoder guide](GameStateDecoding.md)
