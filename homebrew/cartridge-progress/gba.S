/* SPDX-License-Identifier: MIT */
.syntax unified
.cpu arm7tdmi
.arm
.section .header,"ax"
.global _start
_start:
 b reset
 .space 156
 .ascii "MRRPORT GBA "
 .ascii "MR26"
 .ascii "00"
 .byte 0x96,0,0
 .space 7
 .byte 0,0,0,0
 .org 0xc0
reset:
 ldr sp,=0x03007f00
 b progress_main
 .ltorg
