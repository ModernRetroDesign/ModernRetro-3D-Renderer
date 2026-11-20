# NES memory map

Each region is a bounded, read-only physical view. Pass offsets relative to the named region to `readMemory`. CPU and PPU bus addresses carry different meanings. Reported bank sizes describe the underlying storage. CIRAM exposes both physical pages with no software bank selection.

| Region | Address or storage | Bytes | Notes |
| --- | --- | ---: | --- |
| `cpu-ram` | CPU `$0000–$07FF` | 2048 | CPU work RAM. CPU `$0800–$1FFF` mirrors these bytes. |
| `ciram` | PPU nametable storage | 2048 | Two physical 1 KiB pages. The cartridge wires the four logical tables to these pages. |
| `chr-rom` | PPU `$0000–$1FFF` | 8192 | Immutable cartridge graphics. Two 4 KiB pattern tables in one fixed NROM bank. |
| `palette` | PPU `$3F00–$3F1F` | 32 | Raw CGRAM. The graphics helper interprets six-bit indices and sprite palette aliases. |
| `oam` | PPU sprite storage | 256 | 64 records of raw Y, tile, attributes and X. |
| `ppu-state` | PPU internal latches | 8 | See the byte list below. |
| `cartridge-wiring` | Cartridge metadata | 1 | Vertical mirroring is 1, horizontal is 0. |

The eight `ppu-state` bytes contain the little-endian temporary scroll address, fine X, background pattern table select, sprite pattern table select, sprite height in pixels, render enable mask and emphasis. In the enable mask bit 0 means background, and bit 1 means sprites. The 15-bit scroll latch stores coarse X in bits 0–4, coarse Y in bits 5–9, nametable in bits 10–11, and fine Y in bits 12–14.

The bridge reads the ares debugger nodes for CPU RAM, CIRAM, CGRAM and OAM at the visible-frame boundary. Those reads do not touch PPU register side effects or move the CPU or PPU bus. Mapper RAM, bank-controlled CHR, CPU bus inspection and PPU I/O reads are outside the host interface. A request outside a region fails before copying. Copies are valid for the published host frame. The immutable CHR image remains owned by the loaded cartridge.

Signal Yard reserves `$0200–$02FF` for the OAM DMA source and `$0300–$0323` for committed telemetry. The NES stack remains on `$0100–$01FF`, and scratch and program input are in zero page. The assembler/linker check validates the telemetry layout on every ROM build. [Signal Yard telemetry contract](NESHomebrewDemo.md)
