OUTPUT_ARCH(mips)
ENTRY(_start)
SECTIONS {
    . = 0x80010000;
    .text : { KEEP(*(.text.start)) *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    .data : { *(.data .data.*) *(.sdata .sdata.*) }
    . = ALIGN(16);
    __bss_start = .;
    .bss (NOLOAD) : { *(.bss .bss.*) *(.sbss .sbss.*) *(COMMON) . = ALIGN(16); }
    __bss_end = .;
    /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) *(.MIPS.abiflags) *(.reginfo) *(.pdr) }
}
