; SPDX-License-Identifier: MIT
; A flat color and known affine registers exercise the Mode 7 hardware snapshot.
.setcpu "65816"
.export Reset

.segment "CODE"
Reset:
    sei
    clc
    xce
    rep #$10
    sep #$20
    .a8
    .i16
    ldx #$1fff
    txs
    phk
    plb
    lda #$80
    sta $2100
    stz $4200
    stz $420c
    stz $2106
    stz $211a
    stz $2123
    stz $2124
    stz $2125
    stz $212d
    stz $212e
    stz $212f
    stz $2130
    stz $2131
    stz $2133
    lda #7
    sta $2105
    lda #1
    sta $212c
    lda #2
    sta $2121
    lda #$e0
    sta $2122
    lda #3
    sta $2122
    lda #$80
    sta $2115
    stz $2116
    stz $2117
    ldx #$4000
Fill:
    lda #1
    sta $2118       ; Lower VRAM byte holds the tile number.
    lda #2
    sta $2119       ; Upper byte holds its indexed pixel.
    dex
    bne Fill

    .macro Mode7 reg, value
        lda #<value
        sta reg
        lda #>value
        sta reg
    .endmacro
    Mode7 $211b, $0100
    Mode7 $211c, $ffe0
    Mode7 $211d, $0010
    Mode7 $211e, $0100
    Mode7 $211f, $0040
    Mode7 $2120, $0020
    Mode7 $210d, $0008
    Mode7 $210e, $1ff8
    lda #$0f
    sta $2100
Idle:
    bra Idle

.segment "HEADER"
    .byte "MODE 7 OBSERVATION   "
    .byte $20,$00,$05,$00,$01,$00,$00
    .word $ffff,$0000
.segment "VECTORS"
    .repeat 14
        .word Idle
    .endrepeat
    .word Reset, Idle
