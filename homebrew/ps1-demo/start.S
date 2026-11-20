.set noreorder
.set noat
.section .text.start,"ax",@progbits
.globl _start
_start:
    lui $sp, 0x801f
    ori $sp, $sp, 0xfff0
    lui $t0, 0x4000
    mtc0 $t0, $12
    nop
    nop
    lui $t0, %hi(__bss_start)
    addiu $t0, $t0, %lo(__bss_start)
    lui $t1, %hi(__bss_end)
    addiu $t1, $t1, %lo(__bss_end)
1:  beq $t0, $t1, 2f
    nop
    sw $zero, 0($t0)
    b 1b
    addiu $t0, $t0, 4
2:  jal main
    nop
3:  b 3b
    nop
