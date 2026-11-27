# Original battery-progress cartridge

This MIT-licensed RGBDS 1.0.4 program declares MBC1, 32 KiB ROM and 8 KiB
battery-backed RAM. It uses ordinary cartridge bus writes from its own emulated
SM83 instructions. A rising A-button edge increments and saves a counter. At
boot it checks its own six-byte record, loads the counter, and draws its eight
bits with original monochrome tiles. An invalid/missing game record starts at
zero through original game logic; no host writes to RAM are used.

Initialized WRAM at C000 contains `M26G`, version 1, current progress, progress
loaded at boot, save count and held-button state. The test reads this telemetry
and native video; it does not mutate it. Existing Sky Dock remains unchanged.
This fixture qualifies one MBC1 battery configuration, not all mappers or RTCs.
