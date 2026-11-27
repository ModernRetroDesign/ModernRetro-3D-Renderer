; SPDX-License-Identifier: MIT
; Original ordinary LoROM SRAM game; A advances/saves one step.
; Uses the normal locally supplied SPC700 IPL, with no native boot override.
.setcpu "65816"
.a8
.i16
State=$0100
Old=$0108
Key=$0109
.segment "CODE"
Reset:
 sei
 clc
 xce
 rep #$10
 sep #$20
 ldx #$1fff
 txs
 lda #$80
 sta $2100
 ; This game's backdrop display uses ordinary 256-pixel, noninterlaced mode.
 ; SETINI pseudo-hires otherwise retains the native random power-on value.
 stz $2133
 stz $4200
 stz $212c
 stz $212d
 stz $2130
 stz $2131
 stz Old
 stz State+5
 stz State+6
 stz State+7
 lda f:$700000
 cmp #'M'
 bne Ready
 lda f:$700001
 cmp #26
 bne Ready
 lda f:$700002
 cmp #32
 bcs Ready
 sta State+5
 sta State+6
Ready:
 lda #'M'
 sta State
 lda #'2'
 sta State+1
 lda #'6'
 sta State+2
 lda #'P'
 sta State+3
 lda #1
 sta State+4
 lda #$0f
 sta $2100
Loop:
 lda $4212
 bmi Loop
Blank:
 lda $4212
 bpl Blank
 lda #1
 sta $4016
 stz $4016
 ldx #9
Pad:
 lda $4016
 dex
 bne Pad
 and #1
 sta Key
 beq Draw
 lda Old
 bne Draw
 inc State+6
 inc State+7
 lda #'M'
 sta f:$700000
 lda #26
 sta f:$700001
 lda State+6
 sta f:$700002
Draw:
 lda Key
 sta Old
 stz $2121
 lda State+6
 cmp #3
 beq White
 lda #0
 bra Palette
White:
 lda #$ff
Palette:
 sta $2122
 sta $2122
 bra Loop
Interrupt:
 rti
.segment "HEADER"
 .byte "MRR26 SRAM PROGRESS  "
 .byte $20,2,5,3,1,0,0
 .word $ffff,0
.segment "VECTORS"
 .repeat 14
 .word Interrupt
 .endrepeat
 .word Reset,Interrupt
