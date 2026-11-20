; SPDX-License-Identifier: MIT
; Signal Relay for Sega Master System / Mark III. Z80, Mode 4.
.MEMORYMAP
    SLOTSIZE $8000
    DEFAULTSLOT 0
    SLOT 0 $0000
.ENDME
.ROMBANKMAP
    BANKSTOTAL 1
    BANKSIZE $8000
    BANKS 1
.ENDRO
.EMPTYFILL 0
.COMPUTESMSCHECKSUM
.BANK 0 SLOT 0

.DEFINE State $c100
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
.DEFINE Keys State+36
.DEFINE OldA State+37
.DEFINE Tone State+38
.DEFINE OldY State+39
.EXPORT State, Commit

.ORG $0000
    jp Reset
.ORG $0038
    reti
.ORG $0066
    retn
.ORG $0100
Reset:
    di
    ld sp, $df00
    ld hl, Initial
    ld de, State
    ld bc, 40
    ldir
    ld hl, VdpSetup
    ld b, 11
    ld d, 0
Registers:
    ld a, (hl)
    call SetRegister
    inc hl
    inc d
    djnz Registers

    ld hl, $0000
    call VideoAddress
    ld hl, Patterns
    ld bc, PatternsEnd-Patterns
    call VideoCopy
    ld hl, $3800
    call VideoAddress
    ld hl, Level
    ld bc, LevelEnd-Level
    call VideoCopy
    xor a
    out ($bf), a
    ld a, $c0
    out ($bf), a
    ld hl, Palette
    ld bc, 32
    call VideoCopy
    ld a, $9f
    out ($7f), a
    ld a, $bf
    out ($7f), a
    ld a, $df
    out ($7f), a
    ld a, $ff
    out ($7f), a
    call Draw
    ld d, 1
    ld a, $40
    call SetRegister

Loop:
    in a, ($bf)
    and $80
    jr z, Loop
    ld hl, (Tick)
    inc hl
    ld (Tick), hl
    in a, ($dc)
    cpl
    ld (Keys), a
    call Player
    call Patrol
    call Pickup
    ld a, (PX)
    sub 96
    jr nc, KeepScroll
    xor a
KeepScroll:
    ld (Scroll), a
    call Draw
    ld hl, (Tick)
    ld (Commit), hl
    ld a, (Tone)
    or a
    jr z, Loop
    dec a
    ld (Tone), a
    jr nz, Loop
    ld a, $9f
    out ($7f), a
    jr Loop

Player:
    xor a
    ld (VX), a
    ld a, (Keys)
    and $0c
    cp $08
    jr nz, TryLeft
    ld a, (PX)
    cp 244
    jr nc, Jump
    add a, 2
    ld (PX), a
    ld a, 2
    ld (VX), a
    xor a
    ld (Facing), a
    jr Jump
TryLeft:
    cp $04
    jr nz, Jump
    ld a, (PX)
    cp 14
    jr c, Jump
    sub 2
    ld (PX), a
    ld a, -2
    ld (VX), a
    ld a, 1
    ld (Facing), a
Jump:
    ld a, (OldA)
    ld d, a
    ld a, (Keys)
    and $10
    ld (OldA), a
    jr z, Physics
    ld a, d
    or a
    jr nz, Physics
    ld a, (Grounded)
    or a
    jr z, Physics
    ld a, -10
    ld (VY), a
    ld a, $8e
    call PlayTone
Physics:
    ld a, (PY)
    ld (OldY), a
    ld d, a
    ld a, (VY)
    cp 7
    jr z, AddY
    inc a
AddY:
    ld (VY), a
    ld e, a
    add a, d
    ld (PY), a
    bit 7, e
    jr nz, Rise
    ld a, d
    cp 113
    jr nc, Floor
    ld a, (PX)
    cp 80
    jr c, Floor
    cp 144
    jr nc, Floor
    ld a, (PY)
    cp 112
    jr c, Fall
    ld a, 112
    jr Land
Floor:
    ld a, (PY)
    cp 144
    jr c, Fall
    ld a, 144
Land:
    ld (PY), a
    xor a
    ld (VY), a
    ld a, (Grounded)
    ld d, a
    ld a, 1
    ld (Grounded), a
    ld a, d
    or a
    jr z, Landing
    ld a, (VX)
    or a
    jr z, StoreAction
    ld a, 1
    jr StoreAction
Landing:
    ld a, 4
    jr StoreAction
Rise:
    ld d, 2
    jr Air
Fall:
    ld d, 3
Air:
    xor a
    ld (Grounded), a
    ld a, d
StoreAction:
    ld (Action), a
    ret

Patrol:
    ld hl, EX
    ld a, (EVX)
    add a, (hl)
    ld (hl), a
    cp 216
    jr z, Turn
    cp 152
    ret nz
Turn:
    ld a, (EVX)
    neg
    ld (EVX), a
    ret

Pickup:
    ld a, (Crystal)
    or a
    ret z
    ld a, (PX)
    sub 107
    cp 15
    ret nc
    ld a, (PY)
    sub 100
    cp 14
    ret nc
    xor a
    ld (Crystal), a
    ld a, 1
    ld (Event), a
    ld hl, Sequence
    inc (hl)
    ld a, $84
PlayTone:
    out ($7f), a
    ld a, $16
    out ($7f), a
    ld a, $93
    out ($7f), a
    ld a, 10
    ld (Tone), a
    ret

Draw:
    ld hl, $3f00
    call VideoAddress
    ld a, (PY)
    sub 9
    out ($be), a
    ld a, 144-9
    out ($be), a
    ld a, (Crystal)
    or a
    jr z, Hide
    ld a, (Scroll)
    cp 111
    jr nc, Hide
    ld a, 109-9
    jr CrystalY
Hide:
    ld a, $e0
CrystalY:
    out ($be), a
    ld a, $d0
    out ($be), a
    ld hl, $3f80
    call VideoAddress
    ld a, (Scroll)
    ld e, a
    ld a, (PX)
    sub e
    sub 4
    out ($be), a
    ld a, (Tick)
    and 8
    rrca
    rrca
    rrca
    ld b, a
    add a, 5
    out ($be), a
    ld a, (EX)
    sub e
    sub 4
    out ($be), a
    ld a, b
    add a, 7
    out ($be), a
    ld a, 114-4
    sub e
    out ($be), a
    ld a, 9
    out ($be), a
    ld a, e
    neg
    ld d, 8
    jp SetRegister

VideoAddress:
    ld a, l
    out ($bf), a
    ld a, h
    or $40
    out ($bf), a
    ret
SetRegister:
    out ($bf), a
    ld a, d
    or $80
    out ($bf), a
    ret
VideoCopy:
    ld a, (hl)
    out ($be), a
    inc hl
    dec bc
    ld a, b
    or c
    jr nz, VideoCopy
    ret

Initial:
    .DB "MRR7",1,36,1,1,0,0,1,28,144,0,0,0,0,3,1,1,2,158,144,1,1,1,0,0,3,1,114,109,0,0,0,0,0,0,0,0
VdpSetup:
    .DB $04,$00,$0f,$00,$00,$7e,$00,$00,$00,$00,$ff
Palette:
    .DB $00,$35,$10,$25,$0b,$17,$1f,$3f,$34,$30,0,0,0,0,0,0
    .DB $00,$35,$10,$25,$0b,$17,$1f,$3f,$34,$30,0,0,0,0,0,0
Patterns:
    .INCBIN "patterns.bin"
PatternsEnd:
Level:
    .INCBIN "level.bin"
LevelEnd:
.ORG $7ff0
    .DB "TMR SEGA",0,0,0,0,0,0,0,$4c
