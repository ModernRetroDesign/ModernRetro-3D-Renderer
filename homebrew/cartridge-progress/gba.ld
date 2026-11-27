/* SPDX-License-Identifier: MIT */
ENTRY(_start)
MEMORY {
 ROM (rx) : ORIGIN = 0x08000000, LENGTH = 32K
 EWRAM (rw) : ORIGIN = 0x02000100, LENGTH = 8
}
SECTIONS {
 .text : { KEEP(*(.header)) *(.text*) *(.rodata*) } > ROM
 .telemetry (NOLOAD) : { KEEP(*(.telemetry)) } > EWRAM
 .padding 0x08007fff : { BYTE(0) } > ROM
 /DISCARD/ : { *(.ARM.exidx*) *(.note*) *(.comment*) }
}
