; SPDX-License-Identifier: MIT
; Signal Relay for SNES / Super Famicom. 65816, LoROM, Mode 1.
.setcpu "65816"

.segment "TELEMETRY"
.export State, Commit, StateEnd
State: .res 34
Commit: .res 2
StateEnd:
Tick = State+8
PX = State+11
PY = State+12
VX = State+13
VY = State+14
Facing = State+15
Action = State+16
Grounded = State+18
EX = State+21
EVX = State+23
Scroll = State+26
Crystal = State+29
Event = State+32
Sequence = State+33
Keys: .res 1
JumpKey: .res 1
OldA: .res 1
OldY: .res 1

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
    ldx #0
@ram:
    lda Initial,x
    sta State,x
    inx
    cpx #40
    bne @ram
    stz $2101
    lda #1
    sta $2105
    stz $2106
    lda #$10
    sta $2107
    lda #$18
    sta $2108
    stz $210b
    stz $2133
    stz $2123
    stz $2124
    stz $2125
    lda #$13
    sta $212c
    stz $212d
    stz $212e
    stz $212f
    stz $2130
    stz $2131
    lda #$80
    sta $2115
    ldx #$0000
    stx $2116
    ldx #Patterns
    ldy #PatternsEnd-Patterns
    jsr CopyVram
    ldx #$1000
    stx $2116
    ldx #Level
    ldy #2048
    jsr CopyVram
    ldx #$1800
    stx $2116
    ldx #Background
    ldy #2048
    jsr CopyVram
    stz $2121
    jsr CopyPalette
    lda #$80
    sta $2121
    jsr CopyPalette
    stz $2102
    stz $2103
    ldx #128
@hide:
    stz $2104
    lda #$f0
    sta $2104
    stz $2104
    stz $2104
    dex
    bne @hide
    ldx #32
@highOam:
    stz $2104
    dex
    bne @highOam
    jsr Draw
    lda #15
    sta $2100

Loop:
    bit $4212
    bmi Loop
@blank:
    bit $4212
    bpl @blank
    inc Tick
    bne :+
    inc Tick+1
:
    jsr ReadPad
    jsr Player
    jsr Patrol
    jsr Pickup
    lda PX
    sec
    sbc #96
    bcs :+
    lda #0
:
    sta Scroll
    jsr Draw
    ldx Tick
    stx Commit
    jmp Loop

ReadPad:
    lda #1
    sta $4016
    stz $4016
    ldx #8
@buttons:
    lda $4016
    lsr
    rol Keys
    dex
    bne @buttons
    lda $4016
    and #1
    sta JumpKey
    rts

Player:
    stz VX
    lda Keys
    and #3
    cmp #1
    bne @left
    lda PX
    cmp #244
    bcs @jump
    clc
    adc #2
    sta PX
    lda #2
    sta VX
    stz Facing
    bra @jump
@left:
    cmp #2
    bne @jump
    lda PX
    cmp #14
    bcc @jump
    sec
    sbc #2
    sta PX
    lda #$fe
    sta VX
    lda #1
    sta Facing
@jump:
    lda JumpKey
    beq @aReleased
    lda OldA
    bne @physics
    inc OldA
    lda Grounded
    beq @physics
    lda #$f6
    sta VY
    bra @physics
@aReleased:
    stz OldA
@physics:
    lda PY
    sta OldY
    lda VY
    cmp #7
    beq :+
    inc VY
:
    lda PY
    clc
    adc VY
    sta PY
    bit VY
    bmi @rise
    lda OldY
    cmp #113
    bcs @floor
    lda PX
    cmp #80
    bcc @floor
    cmp #144
    bcs @floor
    lda PY
    cmp #112
    bcc @fall
    lda #112
    bra @land
@floor:
    lda PY
    cmp #144
    bcc @fall
    lda #144
@land:
    sta PY
    stz VY
    lda Grounded
    beq @landing
    lda VX
    beq @action
    lda #1
    bra @action
@landing:
    lda #1
    sta Grounded
    lda #4
    bra @action
@rise:
    stz Grounded
    lda #2
    bra @action
@fall:
    stz Grounded
    lda #3
@action:
    sta Action
    rts

Patrol:
    lda EX
    clc
    adc EVX
    sta EX
    cmp #216
    beq @turn
    cmp #152
    bne @return
@turn:
    lda EVX
    eor #$ff
    inc
    sta EVX
@return:
    rts
Pickup:
    lda Crystal
    beq @return
    lda PX
    sec
    sbc #107
    cmp #15
    bcs @return
    lda PY
    sec
    sbc #100
    cmp #14
    bcs @return
    stz Crystal
    lda #1
    sta Event
    inc Sequence
@return:
    rts

Draw:
    stz $2102
    stz $2103
    lda PX
    jsr ScreenX
    sta $2104
    lda PY
    sec
    sbc #8
    sta $2104
    lda #5
    jsr Animated
    sta $2104
    lda Facing
    beq :+
    lda #$40
:
    ora #$30
    sta $2104
    lda EX
    jsr ScreenX
    sta $2104
    lda #136
    sta $2104
    lda #7
    jsr Animated
    sta $2104
    lda #$20
    bit EVX
    bpl :+
    ora #$40
:
    sta $2104
    lda #114
    jsr ScreenX
    sta $2104
    lda Crystal
    beq @hide
    lda Scroll
    cmp #111
    bcs @hide
    lda #101
    bra :+
@hide:
    lda #$f0
:
    sta $2104
    lda #9
    sta $2104
    lda #$30
    sta $2104
    lda Scroll
    sta $210d
    stz $210d
    lda #$ff
    sta $210e
    lda #3
    sta $210e
    lda Scroll
    lsr
    sta $210f
    stz $210f
    lda #$ff
    sta $2110
    lda #3
    sta $2110
    rts
ScreenX:
    sec
    sbc Scroll
    sec
    sbc #4
    rts
Animated:
    pha
    lda Tick
    and #8
    beq :+
    pla
    inc
    rts
:
    pla
    rts
CopyVram:
    lda #1
    sta $4300
    lda #$18
    sta $4301
    stx $4302
    stz $4304
    sty $4305
    lda #1
    sta $420b
    rts
CopyPalette:
    ldx #0
@entry:
    lda Palette,x
    sta $2122
    inx
    cpx #32
    bne @entry
    rts
Interrupt:
    rti

.segment "RODATA"
Initial:
    .byte "MRR7",1,36,3,1,0,0,1,28,144,0,0,0,0,3,1,1,2,158,144,1,1,1,0,0,3,1,114,109,0,0,0,0,0,0,0,0
Palette:
    .word $0000,$68a6,$1400,$54c4,$16bd,$3a9f,$51df,$7fff,$5ec8,$43e2,0,0,0,0,0,0
Patterns:
    .incbin "patterns.bin"
PatternsEnd:
Level:
    .incbin "level.bin"
Background:
    .incbin "background.bin"

.segment "HEADER"
    .byte "SIGNAL RELAY         "
    .byte $20,$00,$05,$00,$01,$00,$00
    .word $ffff,$0000
.segment "VECTORS"
    .repeat 14
        .word Interrupt
    .endrepeat
    .word Reset, Interrupt
