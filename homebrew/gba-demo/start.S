/* SPDX-License-Identifier: MIT */
.syntax unified
.cpu arm7tdmi
.arm
.section .header,"ax"
.global _start
_start:
    b reset
    .space 156             /* Cartridge identification logo area left empty. */
    .ascii "MRRPORT GBA "
    .ascii "MRR7"
    .ascii "00"
    .byte 0x96, 0, 0
    .space 7
    .byte 0, 0, 0, 0       /* Software version, checksum, reserved. */
    .org 0xc0
reset:
    ldr sp, =0x03007f00
    b relay_main
    .ltorg

.section .rodata.assets,"a"
.balign 2
.global bg_tiles, level_map, affine_tiles, affine_map
bg_tiles: .incbin "patterns.bin"
level_map: .incbin "level.bin"
affine_tiles: .incbin "affine.bin"
affine_map: .incbin "affine_map.bin"
