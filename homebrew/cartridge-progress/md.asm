; SPDX-License-Identifier: MIT
; Original lower-lane SRAM cartridge. Button A advances/saves a step.
.MEMORYMAP
 SLOTSIZE $10000
 DEFAULTSLOT 0
 SLOT 0 0
.ENDME
.ROMBANKMAP
 BANKSTOTAL 1
 BANKSIZE $10000
 BANKS 1
.ENDRO
.EMPTYFILL 0
.BANK 0 SLOT 0
.DEFINE State $ff0100
.DEFINE Old $ff0108
.ORG 0
 .DD $ffff00,Reset
 .REPT 62
 .DD Stop
 .ENDR
.ORG $100
 .DB "SEGA GENESIS    "
.ORG $120
 .DB "ORIGINAL SRAM PROGRESS"
.ORG $150
 .DB "ORIGINAL SRAM PROGRESS"
.ORG $180
 .DB "GM MRR0026-00"
.ORG $190
 .DB "J"
.ORG $1a0
 .DD $000000,$00ffff,$ff0000,$ffffff
.ORG $1b0
 .DB "RA",$f8,$20
 .DD $200001,$203fff
.ORG $1f0
 .DB "JU"
.ORG $200
Reset:
 move.w #$2700,sr
 move.l #$4d323650,State
 move.b #1,State+4
 clr.b State+5
 clr.b State+6
 clr.b State+7
 clr.b Old
 move.l #$53454741,$a14000
 move.b #1,$a130f1
 cmpi.b #'M',$200001
 bne Ready
 cmpi.b #26,$200003
 bne Ready
 move.b $200005,d0
 cmpi.b #32,d0
 bcc Ready
 move.b d0,State+5
 move.b d0,State+6
Ready:
 move.b #$40,$a10009
 lea VdpSetup,a0
 moveq #23,d0
Registers:
 move.w (a0)+,$c00004
 dbra d0,Registers
 move.w #$8144,$c00004
Loop:
 move.w $c00004,d0
 btst #3,d0
 bne Loop
Blank:
 move.w $c00004,d0
 btst #3,d0
 beq Blank
 move.b #0,$a10003
 nop
 nop
 move.b $a10003,d0
 not.b d0
 andi.b #$10,d0
 tst.b Old
 bne Draw
 tst.b d0
 beq Draw
 addq.b #1,State+6
 addq.b #1,State+7
 move.b #'M',$200001
 move.b #26,$200003
 move.b State+6,$200005
Draw:
 move.b d0,Old
 move.l #$c0000000,$c00004
 moveq #0,d1
 cmpi.b #3,State+6
 bne Palette
 move.w #$0eee,d1
Palette:
 moveq #63,d2
Colors:
 move.w d1,$c00000
 dbra d2,Colors
 bra Loop
Stop:
 bra Stop
VdpSetup:
 .DW $8004,$8104,$8230,$832c,$8407,$8550,$8600,$8700
 .DW $8800,$8900,$8aff,$8b00,$8c81,$8d29,$8e00,$8f02
 .DW $9001,$9100,$9200,$9300,$9400,$9500,$9600,$9700
