; SPDX-License-Identifier: MIT
; Signal Relay for Genesis / Mega Drive. 68000, Mode 5.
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
.DEFINE Tick State+8
.DEFINE PX State+11
.DEFINE PY State+12
.DEFINE VX State+13
.DEFINE VY State+14
.DEFINE Facing State+15
.DEFINE Action State+16
.DEFINE Grounded State+18
.DEFINE EX State+21
.DEFINE EVX State+23
.DEFINE Scroll State+26
.DEFINE Crystal State+29
.DEFINE Event State+32
.DEFINE Sequence State+33
.DEFINE Commit State+34
.DEFINE OldA State+36
.DEFINE Tone State+37
.DEFINE Data $c00000
.DEFINE Control $c00004
.DEFINE PSG $c00011
.EXPORT State, Commit

.ORG 0
    .DD $ffff00, Reset
    .REPT 62
        .DD Unexpected
    .ENDR
.ORG $100
    .DB "SEGA GENESIS    "
    .DB "(MRR) 2026.NOV  "
.ORG $120
    .DB "SIGNAL RELAY"
.ORG $150
    .DB "SIGNAL RELAY"
.ORG $180
    .DB "GM MRR0001-00"
.ORG $190
    .DB "J"
.ORG $1a0
    .DD $000000,$00ffff,$ff0000,$ffffff
.ORG $1f0
    .DB "JU"
.ORG $200
Reset:
    move.w #$2700,sr
    lea Initial,a0
    lea State,a1
    moveq #37,d0
CopyState:
    move.b (a0)+,(a1)+
    dbra d0,CopyState
    move.b #$40,$a10009
    move.b #$40,$a10003
    lea VdpSetup,a0
    moveq #23,d0
Registers:
    move.w (a0)+,Control
    dbra d0,Registers
    lea Patterns,a0
    move.l #$40000000,Control
    move.w #(PatternsEnd-Patterns)/2-1,d0
    bsr VideoCopy
    lea Level,a0
    move.l #$40000003,Control
    move.w #2047,d0
    bsr VideoCopy
    lea Background,a0
    move.l #$60000003,Control
    move.w #2047,d0
    bsr VideoCopy
    lea Palette,a0
    move.l #$c0000000,Control
    moveq #63,d0
    bsr VideoCopy
    move.l #$40000010,Control
    move.w #0,Data
    move.w #0,Data
    move.b #$9f,PSG
    move.b #$bf,PSG
    move.b #$df,PSG
    move.b #$ff,PSG
    bsr Draw
    move.w #$8144,Control

Loop:
    move.w Control,d0
    btst #3,d0
    bne Loop
Blank:
    move.w Control,d0
    btst #3,d0
    beq Blank
    addq.b #1,Tick
    bne ReadPad
    addq.b #1,Tick+1
ReadPad:
    move.b #$40,$a10003
    nop
    nop
    move.b $a10003,d0
    not.b d0
    andi.b #$0c,d0
    move.b #0,$a10003
    nop
    nop
    move.b $a10003,d1
    not.b d1
    andi.b #$10,d1
    bsr Player
    bsr Patrol
    bsr Pickup
    move.b PX,d0
    subi.b #96,d0
    bcc KeepScroll
    moveq #0,d0
KeepScroll:
    move.b d0,Scroll
    bsr Draw
    move.w Tick,Commit
    tst.b Tone
    beq Loop
    subq.b #1,Tone
    bne Loop
    move.b #$9f,PSG
    bra Loop

Player:
    clr.b VX
    cmpi.b #8,d0
    bne TryLeft
    cmpi.b #244,PX
    bcc Jump
    addq.b #2,PX
    move.b #2,VX
    clr.b Facing
    bra Jump
TryLeft:
    cmpi.b #4,d0
    bne Jump
    cmpi.b #14,PX
    bcs Jump
    subq.b #2,PX
    move.b #-2,VX
    move.b #1,Facing
Jump:
    move.b OldA,d0
    move.b d1,OldA
    beq Physics
    tst.b d0
    bne Physics
    tst.b Grounded
    beq Physics
    move.b #-10,VY
    moveq #$e,d0
    bsr PlayTone
Physics:
    move.b PY,d0
    move.b VY,d1
    cmpi.b #7,d1
    beq AddY
    addq.b #1,d1
AddY:
    move.b d1,VY
    add.b d1,PY
    tst.b d1
    bmi Rise
    cmpi.b #113,d0
    bcc Floor
    cmpi.b #80,PX
    bcs Floor
    cmpi.b #144,PX
    bcc Floor
    cmpi.b #112,PY
    bcs Fall
    move.b #112,PY
    bra Land
Floor:
    cmpi.b #144,PY
    bcs Fall
    move.b #144,PY
Land:
    clr.b VY
    move.b Grounded,d0
    move.b #1,Grounded
    tst.b d0
    beq Landing
    clr.b Action
    tst.b VX
    beq Return
    move.b #1,Action
    rts
Landing:
    move.b #4,Action
    rts
Rise:
    clr.b Grounded
    move.b #2,Action
    rts
Fall:
    clr.b Grounded
    move.b #3,Action
Return:
    rts

Patrol:
    move.b EVX,d0
    add.b d0,EX
    cmpi.b #216,EX
    beq Turn
    cmpi.b #152,EX
    bne Return
Turn:
    neg.b EVX
    rts
Pickup:
    tst.b Crystal
    beq Return
    move.b PX,d0
    subi.b #107,d0
    cmpi.b #15,d0
    bcc Return
    move.b PY,d0
    subi.b #100,d0
    cmpi.b #14,d0
    bcc Return
    clr.b Crystal
    move.b #1,Event
    addq.b #1,Sequence
    moveq #4,d0
PlayTone:
    ori.b #$80,d0
    move.b d0,PSG
    move.b #$16,PSG
    move.b #$92,PSG
    move.b #12,Tone
    rts

Draw:
    move.l #$60000002,Control    ; $a000, sprite table.
    moveq #0,d4
    move.b Scroll,d4
    moveq #0,d5
    move.b Tick,d5
    andi.w #8,d5
    lsr.w #3,d5
    moveq #0,d0
    move.b PY,d0
    addi.w #120,d0
    move.w d0,Data
    move.w #1,Data
    move.w d5,d0
    addi.w #$a005,d0
    tst.b Facing
    beq PilotPattern
    ori.w #$0800,d0
PilotPattern:
    move.w d0,Data
    moveq #0,d0
    move.b PX,d0
    addi.w #124,d0
    sub.w d4,d0
    move.w d0,Data
    move.w #264,Data
    move.w #2,Data
    move.w d5,d0
    addi.w #$2007,d0
    tst.b EVX
    bpl DronePattern
    ori.w #$0800,d0
DronePattern:
    move.w d0,Data
    moveq #0,d0
    move.b EX,d0
    addi.w #124,d0
    sub.w d4,d0
    move.w d0,Data
    moveq #0,d0
    tst.b Crystal
    beq CrystalY
    move.w #229,d0
CrystalY:
    move.w d0,Data
    move.w #0,Data
    move.w #$2009,Data
    move.w #238,d0
    sub.w d4,d0
    move.w d0,Data
    move.l #$64000002,Control    ; $a400, full-plane H scrolls.
    neg.w d4
    move.w d4,Data
    asr.w #1,d4
    move.w d4,Data
    rts
VideoCopy:
    move.w (a0)+,Data
    dbra d0,VideoCopy
    rts
Unexpected:
    bra Unexpected

Initial:
    .DB "MRR7",1,36,2,1,0,0,1,28,144,0,0,0,0,3,1,1,2,158,144,1,1,1,0,0,3,1,114,109,0,0,0,0,0,0
.ALIGN 2
VdpSetup:
    .DW $8004,$8104,$8230,$832c,$8407,$8550,$8600,$8700
    .DW $8800,$8900,$8aff,$8b00,$8c81,$8d29,$8e00,$8f02
    .DW $9001,$9100,$9200,$9300,$9400,$9500,$9600,$9700
Palette:
    .REPT 4
        .DW $0000,$0c02,$0600,$0a04,$02ae,$066e,$0a8e,$0eee,$08a0,$080e
        .DW 0,0,0,0,0,0
    .ENDR
Patterns:
    .INCBIN "patterns.bin"
PatternsEnd:
Level:
    .INCBIN "level.bin"
Background:
    .INCBIN "background.bin"
