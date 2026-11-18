; ModernRetro3dRendererGBDemo. Original project code and tile art, MIT.
; RGBDS v1.0.4. All gameplay and OAM updates run on the emulated SM83.

DEF rP1   EQU $FF00
DEF rNR21 EQU $FF16
DEF rNR22 EQU $FF17
DEF rNR23 EQU $FF18
DEF rNR24 EQU $FF19
DEF rNR50 EQU $FF24
DEF rNR51 EQU $FF25
DEF rNR52 EQU $FF26
DEF rLCDC EQU $FF40
DEF rSCY  EQU $FF42
DEF rSCX  EQU $FF43
DEF rLY   EQU $FF44
DEF rBGP  EQU $FF47
DEF rOBP0 EQU $FF48
DEF rOBP1 EQU $FF49
DEF rIE   EQU $FFFF
DEF GROUND_Y EQU 128
DEF DECK  EQU 96
DEF DECK_LEFT EQU 64
DEF DECK_END  EQU 112
DEF CRYSTAL_X EQU 92
DEF CRYSTAL_Y EQU 94

SECTION "Cartridge header", ROM0[$100]
    nop
    jp Start
    ds $150 - @, 0

SECTION "Telemetry v1", WRAM0[$C100]
wTelemetry::
wMagic:        ds 4
wVersion:      ds 1
wSize:         ds 1
wFrame:        ds 2
wPlayerId:     ds 1
wPlayerX:      ds 1
wPlayerY:      ds 1
wVX:           ds 1
wVY:           ds 1
wFacing:       ds 1
wAction:       ds 1
wHealth:       ds 1
wGrounded:     ds 1
wEnemyCount:   ds 1
wEnemyId:      ds 1
wEnemyX:       ds 1
wEnemyY:       ds 1
wEnemyVX:      ds 1
wEnemyAlive:   ds 1
wEnemyAction:  ds 1
wScroll:       ds 1
wCrystal:      ds 1
wLevel:        ds 1
wEvent:        ds 1
wEventSeq:     ds 2
wCommit:       ds 2
wCrystalId:    ds 1
wCrystalX:     ds 1
wCrystalY:     ds 1
wReserved:     ds 1
wTelemetryEnd::
wPreviousA:    ds 1
wButtons:      ds 1
wOldY:         ds 1
wInvulnerable: ds 1
wVariablesEnd:

SECTION "Game", ROM0[$150]
Start:
    di
    ld sp, $DFFF
    xor a
    ld [rIE], a
    ldh a, [rLCDC]
    bit 7, a
    jr z, .lcdOff
    call WaitBlank
.lcdOff:
    xor a
    ldh [rLCDC], a
    ld hl, wTelemetry
    ld b, wVariablesEnd - wTelemetry
.clearState:
    ld [hli], a
    dec b
    jr nz, .clearState
    ld hl, wMagic
    ld a, 'M'
    ld [hli], a
    ld a, 'R'
    ld [hli], a
    ld [hli], a
    ld a, '5'
    ld [hli], a
    ld a, 1
    ld [hli], a
    ld [wPlayerId], a
    ld [wGrounded], a
    ld [wEnemyCount], a
    ld [wEnemyAlive], a
    ld [wEnemyAction], a
    ld [wEnemyVX], a
    ld [wCrystal], a
    ld [wLevel], a
    ld a, wTelemetryEnd - wTelemetry
    ld [hl], a
    ld a, 2
    ld [wEnemyId], a
    ld a, 3
    ld [wCrystalId], a
    ld [wHealth], a
    ld a, 24
    ld [wPlayerX], a
    ld a, 125
    ld [wEnemyX], a
    ld a, GROUND_Y
    ld [wPlayerY], a
    ld [wEnemyY], a
    ld a, CRYSTAL_X
    ld [wCrystalX], a
    ld a, CRYSTAL_Y
    ld [wCrystalY], a

    ld hl, Tiles
    ld de, $8000
    ld b, TilesEnd - Tiles
.tiles:
    ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .tiles
    xor a
    ld hl, $9800
    ld bc, 1024
.clearMap:
    ld [hli], a
    dec bc
    ld a, b
    or c
    jr z, .floor
    xor a
    jr .clearMap
.floor:
    ld hl, $9800 + 32 * (GROUND_Y / 8)
    ld b, 64
    ld a, 1
.floorLoop:
    ld [hli], a
    dec b
    jr nz, .floorLoop
    ld hl, $9800 + 32 * (DECK / 8) + DECK_LEFT / 8
    ld b, (DECK_END - DECK_LEFT) / 8
    ld a, 2
.deckLoop:
    ld [hli], a
    dec b
    jr nz, .deckLoop
    ld hl, $9800 + 32 * 6 + 3
    ld [hl], 3
    ld hl, $9800 + 32 * 5 + 19
    ld [hl], 3
    ld hl, $9800 + 32 * 8 + 27
    ld [hl], 3
    xor a
    ld hl, $FE00
    ld b, 160
.clearOam:
    ld [hli], a
    dec b
    jr nz, .clearOam
    ldh [rSCX], a
    ldh [rSCY], a
    ld a, %11100100
    ldh [rBGP], a
    ldh [rOBP0], a
    ld a, %11011000
    ldh [rOBP1], a
    ld a, $80
    ldh [rNR52], a
    ld a, $55
    ldh [rNR50], a
    ld a, $22
    ldh [rNR51], a
    call DrawObjects
    ld a, %10010011
    ldh [rLCDC], a
.loop:
    call WaitBlank
    ld hl, wFrame
    inc [hl]
    jr nz, .update
    inc hl
    inc [hl]
.update:
    call ReadButtons
    call UpdatePlayer
    call UpdateEnemy
    call TestCollectible
    call MoveCamera
    call DrawObjects
    ld a, [wFrame]
    ld [wCommit], a
    ld a, [wFrame+1]
    ld [wCommit+1], a
    jr .loop

WaitBlank:
.endOfLast:
    ldh a, [rLY]
    cp 144
    jr nc, .endOfLast
.start:
    ldh a, [rLY]
    cp 144
    jr c, .start
    ret

ReadButtons:
    ld a, $20
    ldh [rP1], a
    ldh a, [rP1]
    ldh a, [rP1]
    cpl
    and 3
    ld b, a
    ld a, $10
    ldh [rP1], a
    ldh a, [rP1]
    ldh a, [rP1]
    cpl
    and 1
    add a
    add a
    or b
    ld [wButtons], a
    ld a, $30
    ldh [rP1], a
    ret

UpdatePlayer:
    xor a
    ld [wVX], a
    ld a, [wButtons]
    and 3
    cp 1
    jr nz, .left
    ld a, [wPlayerX]
    cp 244
    jr nc, .jump
    add 2
    ld [wPlayerX], a
    ld a, 2
    ld [wVX], a
    xor a
    ld [wFacing], a
    jr .jump
.left:
    cp 2
    jr nz, .jump
    ld a, [wPlayerX]
    cp 13
    jr c, .jump
    sub 2
    ld [wPlayerX], a
    ld a, -2
    ld [wVX], a
    ld a, 1
    ld [wFacing], a
.jump:
    ld a, [wPreviousA]
    ld b, a
    ld a, [wButtons]
    and 4
    ld [wPreviousA], a
    jr z, .physics
    ld a, b
    and a
    jr nz, .physics
    ld a, [wGrounded]
    and a
    jr z, .physics
    ld a, -10
    ld [wVY], a
    ld a, $70
    call PlayTone
.physics:
    ld a, [wPlayerY]
    ld [wOldY], a
    ld a, [wGrounded]
    ld c, a
    xor a
    ld [wGrounded], a
    ld a, [wVY]
    cp 7
    jr z, .maxFall
    inc a
.maxFall:
    ld [wVY], a
    ld b, a
    ld a, [wPlayerY]
    add b
    ld [wPlayerY], a
    bit 7, b
    jr nz, .up
    ld a, [wOldY]
    cp DECK + 1
    jr nc, .floor
    ld a, [wPlayerX]
    cp DECK_LEFT
    jr c, .floor
    cp DECK_END
    jr nc, .floor
    ld a, [wPlayerY]
    cp DECK
    jr c, .fall
    ld a, DECK
    jr .land
.floor:
    ld a, [wPlayerY]
    cp GROUND_Y
    jr c, .fall
    ld a, GROUND_Y
.land:
    ld [wPlayerY], a
    xor a
    ld [wVY], a
    ld a, 1
    ld [wGrounded], a
    ld a, c
    and a
    jr z, .firstLanding
    ld a, [wVX]
    and a
    jr z, .action
    ld a, 1
    jr .action
.firstLanding:
    ld a, 4
    jr .action
.fall:
    ld a, 3
    jr .action
.up:
    ld a, 2
.action:
    ld [wAction], a
    ld hl, wInvulnerable
    ld a, [hl]
    and a
    ret z
    dec [hl]
    ret

UpdateEnemy:
    ld a, [wEnemyAlive]
    and a
    ret z
    ld a, [wEnemyVX]
    ld b, a
    ld a, [wEnemyX]
    add b
    ld [wEnemyX], a
    cp 112
    jr z, .reverse
    cp 158
    jr nz, .near
.reverse:
    ld a, b
    cpl
    inc a
    ld [wEnemyVX], a
.near:
    ld a, [wEnemyX]
    ld b, a
    ld a, [wPlayerX]
    sub b
    add 6
    cp 13
    ret nc
    ld a, [wPlayerY]
    cp 120
    ret c
    ld a, [wOldY]
    cp 121
    jr nc, .damage
    xor a
    ld [wEnemyAlive], a
    ld [wEnemyVX], a
    ld [wGrounded], a
    ld a, 6
    ld [wEnemyAction], a
    ld a, 120
    ld [wPlayerY], a
    ld a, -8
    ld [wVY], a
    ld a, 2
    ld [wAction], a
    jp PublishEvent
.damage:
    ld a, [wInvulnerable]
    and a
    ret nz
    ld a, 45
    ld [wInvulnerable], a
    ld hl, wHealth
    dec [hl]
    jr nz, .notify
    ld [hl], 3
    ld a, 24
    ld [wPlayerX], a
.notify:
    ld a, 5
    ld [wAction], a
    ld a, 3
    jp PublishEvent

TestCollectible:
    ld a, [wCrystal]
    and a
    ret z
    ld a, [wPlayerX]
    sub CRYSTAL_X - 7
    cp 15
    ret nc
    ld a, [wPlayerY]
    sub CRYSTAL_Y - 8
    cp 11
    ret nc
    xor a
    ld [wCrystal], a
    ld a, $e0
    call PlayTone
    xor a
    inc a
PublishEvent:
    ld [wEvent], a
    ld hl, wEventSeq
    inc [hl]
    ret nz
    inc hl
    inc [hl]
    ret

PlayTone:
    ldh [rNR23], a
    ld a, $98
    ldh [rNR21], a
    ld a, $a2
    ldh [rNR22], a
    ld a, $c6
    ldh [rNR24], a
    ret

MoveCamera:
    ld a, [wPlayerX]
    sub 80
    jr nc, .cap
    xor a
.cap:
    cp 97
    jr c, .write
    ld a, 96
.write:
    ld [wScroll], a
    ldh [rSCX], a
    ret

DrawObjects:
    ld hl, $FE00
    ld a, [wPlayerY]
    add 8
    ld [hli], a
    ld a, [wPlayerX]
    call ToScreen
    ld [hli], a
    ld a, 4
    ld [hli], a
    ld a, [wFacing]
    swap a
    add a
    ld [hli], a
    ld a, [wEnemyAlive]
    and a
    jr z, .enemyY
    ld a, GROUND_Y + 8
.enemyY:
    ld [hli], a
    ld a, [wEnemyX]
    call ToScreen
    ld [hli], a
    ld a, 5
    ld [hli], a
    ld a, [wEnemyVX]
    bit 7, a
    ld a, $10
    jr z, .enemyAttr
    set 5, a
.enemyAttr:
    ld [hli], a
    ld a, [wCrystal]
    and a
    jr z, .crystalY
    ld a, CRYSTAL_Y + 8
.crystalY:
    ld [hli], a
    ld a, CRYSTAL_X
    call ToScreen
    ld [hli], a
    ld a, 6
    ld [hli], a
    xor a
    ld [hl], a
    ret

; Convert a world center X to an OAM position, or hide when outside the view.
ToScreen:
    ld b, a
    ld a, [wScroll]
    ld c, a
    ld a, b
    sub c
    jr nc, .visible
    cp 252
    jr c, .offscreen
.visible:
    add 4
    cp 168
    ret c
.offscreen:
    xor a
    ret

Tiles:
    dw `00000000,`00000000,`00000000,`00000000,`00000000,`00000000,`00000000,`00000000
    dw `33333333,`22222222,`21112111,`11121112,`11121112,`21112111,`22222222,`33333333
    dw `33333333,`21111112,`21211212,`21111112,`32222223,`03222230,`00322300,`00033000
    dw `00000000,`00011000,`00111100,`01111110,`00000000,`00000000,`00000000,`00000000
    dw `00330000,`03333300,`03110330,`03222130,`03333330,`00222000,`03323300,`03000300
    dw `00000000,`00300300,`03333330,`03133130,`03222230,`03333330,`30333303,`33000033
    dw `00033000,`00311300,`03211230,`32111123,`03211230,`00311300,`00033000,`00000000
TilesEnd:
