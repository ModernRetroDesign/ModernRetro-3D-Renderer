; SPDX-License-Identifier: MIT
; Original battery-backed NROM progress fixture. A advances/saves one step.
.setcpu "6502"
.segment "HEADER"
.byte "NES",$1a,2,1,2,0
.res 8,0
.segment "ZEROPAGE"
Old: .res 1
Key: .res 1
.segment "TELEMETRY"
State: .res 8
.segment "CODE"
Reset:
 sei
 cld
 ldx #$ff
 txs
 lda #0
 sta $2000
 sta $2001
 sta $4010
 sta Old
 sta State+5
 sta State+6
 sta State+7
 lda $6000
 cmp #'M'
 bne Ready
 lda $6001
 cmp #26
 bne Ready
 lda $6002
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
Loop:
 bit $2002
 bpl Loop
 lda #1
 sta $4016
 lda #0
 sta $4016
 lda $4016
 and #1
 sta Key
 beq Released
 lda Old
 bne Draw
 inc State+6
 inc State+7
 lda #'M'
 sta $6000
 lda #26
 sta $6001
 lda State+6
 sta $6002
 jmp Draw
Released:
 lda #0
Draw:
 lda Key
 sta Old
 lda #$3f
 sta $2006
 lda #0
 sta $2006
 lda State+6
 cmp #3
 beq White
 lda #$0f
 bne Palette
White:
 lda #$30
Palette:
 sta $2007
 lda #0
 sta $2006
 sta $2006
 jmp Loop
Interrupt:
 rti
.segment "VECTORS"
.word Interrupt,Reset,Interrupt
.segment "CHR"
.res 8192,0
