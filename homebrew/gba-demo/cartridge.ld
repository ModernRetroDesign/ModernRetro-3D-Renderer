/* SPDX-License-Identifier: MIT */
ENTRY(_start)
MEMORY {
    ROM (rx) : ORIGIN = 0x08000000, LENGTH = 32K
    EWRAM (rw) : ORIGIN = 0x02000100, LENGTH = 36
}
SECTIONS {
    .text : { KEEP(*(.header)) *(.text*) *(.rodata*) } > ROM
    .telemetry (NOLOAD) : { KEEP(*(.telemetry)) } > EWRAM
    Commit = ADDR(.telemetry) + 34;
    StateEnd = ADDR(.telemetry) + SIZEOF(.telemetry);
    .padding 0x08007fff : { BYTE(0) } > ROM
    /DISCARD/ : { *(.ARM.exidx*) *(.note*) *(.comment*) }
}
ASSERT(SIZEOF(.telemetry) == 36, "unexpected Signal Relay telemetry size")
