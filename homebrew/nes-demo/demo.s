; Signal Yard. Original MIT-licensed 6502 program and tile art.
.setcpu "6502"

.segment "HEADER"
.byte "NES", $1a, 2, 1, 1, 0
.res 8, 0

CTRL = $2000
MASK = $2001
STATUS = $2002
OAMADDR = $2003
SCROLL = $2005
ADDR = $2006
DATA = $2007
PAD = $4016
GROUND = 200
DECK = 168
CRYSTALX = 114
CRYSTALY = 165

.segment "ZEROPAGE"
Buttons: .res 1
PreviousA: .res 1
OldY: .res 1
WasGrounded: .res 1
Invulnerable: .res 1
Tmp: .res 1
BlankEpoch: .res 1

.segment "TELEMETRY"
.export State, Commit, StateEnd
State:
Magic: .res 4
Version: .res 1
Size: .res 1
Frame: .res 2
PilotId: .res 1
PilotX: .res 1
PilotY: .res 1
VX: .res 1
VY: .res 1
Facing: .res 1
Action: .res 1
Health: .res 1
Grounded: .res 1
EnemyCount: .res 1
EnemyId: .res 1
EnemyX: .res 1
EnemyY: .res 1
EnemyVX: .res 1
EnemyAlive: .res 1
EnemyAction: .res 1
ScrollX: .res 1
Crystal: .res 1
Level: .res 1
Event: .res 1
Sequence: .res 2
Commit: .res 2
CrystalId: .res 1
PickupX: .res 1
PickupY: .res 1
ScrollY: .res 1
StateEnd:

.segment "CODE"
Reset:
    sei
    cld
    ldx #$ff
    txs
    inx
    stx CTRL
    stx MASK
    stx $4010
    lda #$40
    sta $4017
    bit STATUS
    jsr WaitBlank
    lda #0
    tax
@clear:
    sta $0000,x
    sta $0300,x
    inx
    bne @clear
    lda #$ff
@hide:
    sta $0200,x
    inx
    bne @hide
    jsr WaitBlank
    lda #'M'
    sta Magic
    lda #'R'
    sta Magic+1
    sta Magic+2
    lda #'6'
    sta Magic+3
    lda #StateEnd-State
    sta Size
    lda #1
    sta Version
    sta PilotId
    sta Grounded
    sta EnemyCount
    sta EnemyAlive
    sta EnemyVX
    sta EnemyAction
    sta Crystal
    sta Level
    lda #2
    sta EnemyId
    lda #3
    sta Health
    sta CrystalId
    lda #28
    sta PilotX
    lda #158
    sta EnemyX
    lda #GROUND
    sta PilotY
    sta EnemyY
    lda #CRYSTALX
    sta PickupX
    lda #CRYSTALY
    sta PickupY

    lda #$3f
    ldx #0
    jsr PpuAddress
@pal:
    lda Palette,x
    sta DATA
    inx
    cpx #32
    bne @pal
    lda #$20
    jsr Background
    lda #$24
    jsr Background
    lda #$22
    ldx #$aa
    jsr PpuAddress
    lda #2
    ldx #8
@deck:
    sta DATA
    dex
    bne @deck
    lda #$23
    ldx #$ea
    jsr PpuAddress
    lda #$55
    ldx #3
@deckAttr:
    sta DATA
    dex
    bne @deckAttr
    lda #$21
    ldx #$27
    jsr PpuAddress
    lda #3
    sta DATA
    lda #4
    sta CTRL           ; Vertical VRAM increments for background structures.
    lda #$21
    ldx #$fa
    jsr PpuAddress
    lda #4
    ldx #10
@nearBeacon:
    sta DATA
    dex
    bne @nearBeacon
    lda #$25
    ldx #$c4
    jsr PpuAddress
    lda #4
    ldx #11
@farBeacon:
    sta DATA
    dex
    bne @farBeacon
    lda #0
    sta CTRL
    lda #1
    sta $4015
    jsr Draw
    lda #$1e
    sta MASK
    bit STATUS
    lda #$80
    sta CTRL

Loop:
    lda BlankEpoch
@wait:
    cmp BlankEpoch
    beq @wait
    inc Frame
    bne :+
    inc Frame+1
:
    jsr ReadPad
    jsr MovePlayer
    jsr Patrol
    jsr Collect
    lda PilotX
    sec
    sbc #120
    bcs :+
    lda #0
:
    sta ScrollX
    jsr Draw
    lda Frame
    sta Commit
    lda Frame+1
    sta Commit+1
    jmp Loop

WaitBlank:
    bit STATUS
    bpl WaitBlank
    rts
Irq:
    rti
Nmi:
    inc BlankEpoch
    rti

; WaitBlank is called during startup and the main loop, independent of NMI.
PpuAddress:
    bit STATUS
    sta ADDR
    stx ADDR
    rts

Background:
    ldx #0
    jsr PpuAddress
    lda #0
    ldy #25
@row:
    ldx #32
@cell:
    sta DATA
    dex
    bne @cell
    dey
    bne @row
    lda #1
    ldx #160
@floor:
    sta DATA
    dex
    bne @floor
    lda #0
    ldx #64
@attr:
    sta DATA
    dex
    bne @attr
    rts

ReadPad:
    lda #1
    sta PAD
    lsr a
    sta PAD
    sta Buttons
    ldx #8
@buttons:
    lda PAD
    lsr a
    rol Buttons
    dex
    bne @buttons
    rts

MovePlayer:
    lda #0
    sta VX
    lda Buttons
    and #3
    cmp #1
    bne @left
    lda PilotX
    cmp #244
    bcs @jump
    clc
    adc #2
    sta PilotX
    lda #2
    sta VX
    lda #0
    sta Facing
    jmp @jump
@left:
    cmp #2
    bne @jump
    lda PilotX
    cmp #13
    bcc @jump
    sec
    sbc #2
    sta PilotX
    lda #$fe
    sta VX
    lda #1
    sta Facing
@jump:
    lda PreviousA
    sta Tmp
    lda Buttons
    and #$80
    sta PreviousA
    beq @physics
    lda Tmp
    bne @physics
    lda Grounded
    beq @physics
    lda #$f6
    sta VY
    lda #$a0
    jsr Tone
@physics:
    lda Invulnerable
    beq :+
    dec Invulnerable
:
    lda PilotY
    sta OldY
    lda Grounded
    sta WasGrounded
    lda #0
    sta Grounded
    lda VY
    cmp #7
    beq :+
    inc VY
:
    lda PilotY
    clc
    adc VY
    sta PilotY
    bit VY
    bmi @rising
    lda OldY
    cmp #DECK+1
    bcs @floorCheck
    lda PilotX
    cmp #80
    bcc @floorCheck
    cmp #144
    bcs @floorCheck
    lda PilotY
    cmp #DECK
    bcc @fall
    lda #DECK
    bne @land
@floorCheck:
    lda PilotY
    cmp #GROUND
    bcc @fall
    lda #GROUND
@land:
    sta PilotY
    lda #0
    sta VY
    lda #1
    sta Grounded
    lda WasGrounded
    beq @landing
    lda VX
    beq @state
    lda #1
    bne @state
@landing:
    lda #4
    bne @state
@fall:
    lda #3
    bne @state
@rising:
    lda #2
@state:
    sta Action
    rts

Patrol:
    lda EnemyAlive
    beq @end
    lda EnemyX
    clc
    adc EnemyVX
    sta EnemyX
    cmp #151
    beq @reverse
    cmp #215
    bne @hitCheck
@reverse:
    lda EnemyVX
    eor #$ff
    clc
    adc #1
    sta EnemyVX
@hitCheck:
    lda PilotX
    sec
    sbc EnemyX
    clc
    adc #6
    cmp #13
    bcs @end
    lda PilotY
    cmp #192
    bcc @end
    lda OldY
    cmp #193
    bcs @damage
    lda #0
    sta EnemyAlive
    sta EnemyVX
    sta Grounded
    lda #6
    sta EnemyAction
    lda #192
    sta PilotY
    lda #$f8
    sta VY
    lda #2
    sta Action
    bne Publish
@damage:
    lda Invulnerable
    bne @end
    lda #45
    sta Invulnerable
    dec Health
    bne :+
    lda #3
    sta Health
    lda #28
    sta PilotX
:
    lda #5
    sta Action
    lda #3
    bne Publish
@end:
    rts

Collect:
    lda Crystal
    beq @end
    lda PilotX
    sec
    sbc #CRYSTALX-7
    cmp #15
    bcs @end
    lda PilotY
    sec
    sbc #CRYSTALY-9
    cmp #14
    bcs @end
    lda #0
    sta Crystal
    lda #$40
    jsr Tone
    lda #1
    jmp Publish
@end:
    rts

Publish:
    sta Event
    inc Sequence
    bne :+
    inc Sequence+1
:
    rts

Tone:
    sta $4002
    lda #$87
    sta $4000
    lda #$02
    sta $4003
    rts

Draw:
    lda PilotY
    sec
    sbc #9
    sta $0200
    lda Frame
    and #8
    beq :+
    lda #1
:
    clc
    adc #5
    sta $0201
    lda Facing
    beq :+
    lda #$40
:
    sta $0202
    lda PilotX
    jsr ScreenX
    sta $0203
    lda EnemyAlive
    beq @hideEnemy
    lda EnemyX
    jsr ScreenX
    sta $0207
    lda #GROUND-9
    sta $0204
    lda Frame
    and #8
    beq :+
    lda #1
:
    clc
    adc #7
    sta $0205
    lda EnemyVX
    bmi :+
    lda #1
    bne @enemyAttr
:
    lda #$41
@enemyAttr:
    sta $0206
    bne @pickup
@hideEnemy:
    lda #$ff
    sta $0204
@pickup:
    lda Crystal
    beq @hidePickup
    lda #CRYSTALX-4
    cmp ScrollX
    bcc @hidePickup
    lda #CRYSTALX
    jsr ScreenX
    sta $020b
    lda #CRYSTALY-9
    sta $0208
    lda #9
    sta $0209
    lda #2
    sta $020a
    bne @dma
@hidePickup:
    lda #$ff
    sta $0208
@dma:
.ifdef MRR_RECONSTRUCTION
    ; Original M12 graphics-only fixture. Gameplay/telemetry are unchanged.
    ; Each actor is a 2x2 hardware-sprite composition, with slot reuse each frame.
    ldx #0
@copyComposite:
    lda $0200,x
    sta $020c,x
    sta $0210,x
    sta $0214,x
    lda $0204,x
    sta $0218,x
    sta $021c,x
    sta $0220,x
    inx
    cpx #4
    bne @copyComposite
    lda $0200
    sec
    sbc #8
    sta $0210
    sta $0214
    lda $0203
    clc
    adc #8
    sta $020f
    sta $0217
    lda $0204
    sec
    sbc #8
    sta $021c
    sta $0220
    lda $0207
    clc
    adc #8
    sta $021b
    sta $0223
.endif
    lda #0
    sta OAMADDR
    lda #2
    sta $4014
    bit STATUS
    lda ScrollX
    sta SCROLL
    lda #0
    sta SCROLL
    rts

ScreenX:
    sec
    sbc ScrollX
    sec
    sbc #4
    rts

.segment "RODATA"
Palette:
.byte $0f,$11,$21,$30, $0f,$17,$27,$37, $0f,$03,$23,$33, $0f,$01,$21,$31
.byte $0f,$16,$27,$30, $0f,$02,$22,$32, $0f,$17,$28,$38, $0f,$00,$10,$20

.segment "VECTORS"
.addr Nmi, Reset, Irq

.segment "CHR"
.res 16,0
.byte $ff,$81,$aa,$81,$aa,$81,$aa,$ff, $00,$ff,$ff,$ff,$ff,$ff,$ff,$00
.byte $ff,$81,$bd,$a5,$a5,$bd,$81,$ff, $00,$7e,$42,$5a,$5a,$42,$7e,$00
.byte $00,$10,$10,$7c,$38,$10,$00,$00, $00,$00,$10,$38,$10,$00,$00,$00
.byte $18,$18,$24,$24,$42,$42,$81,$ff, $00,$18,$18,$18,$3c,$3c,$7e,$00
.byte $18,$3c,$7e,$42,$7e,$3c,$24,$66, $00,$18,$24,$3c,$42,$18,$24,$00
.byte $18,$3c,$7e,$42,$7e,$3c,$48,$6c, $00,$18,$24,$3c,$42,$18,$48,$00
.byte $42,$24,$7e,$db,$ff,$7e,$24,$42, $00,$00,$3c,$24,$7e,$3c,$00,$00
.byte $24,$24,$7e,$db,$ff,$7e,$42,$24, $00,$00,$3c,$24,$7e,$3c,$00,$00
.byte $18,$3c,$7e,$ff,$ff,$7e,$3c,$18, $00,$18,$24,$5a,$5a,$24,$18,$00
