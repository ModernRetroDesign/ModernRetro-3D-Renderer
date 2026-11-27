; SPDX-License-Identifier: MIT
; Original M26 cartridge. MBC1 + 8 KiB battery RAM; RGBDS 1.0.4.
; The emulated CPU validates/loads a counter and saves it on an A-button edge.
; No BIOS services, native save states, host memory writes or borrowed game code.
SECTION "Header", ROM0[$100]
    nop
    jp Boot
    ds $150 - @, 0

SECTION "Telemetry", WRAM0[$C000]
wMagic: ds 4
wVersion: ds 1
wProgress: ds 1
wLoaded: ds 1
wSaves: ds 1
wHeld: ds 1

SECTION "Program", ROM0[$150]
Boot:
    di
    ld sp, $DFFF
.vblank:
    ldh a, [$FF44]
    cp 144
    jr c, .vblank
    xor a
    ldh [$FF40], a
    ldh [$FF42], a
    ldh [$FF43], a
    ld hl, $C000
    ld b, 9
.clear:
    ld [hli], a
    dec b
    jr nz, .clear
    ld a, $0A
    ld [$0000], a
    ld hl, $A000
    ld a, [hli]
    cp $4D
    jr nz, .empty
    ld a, [hli]
    cp $32
    jr nz, .empty
    ld a, [hli]
    cp $36
    jr nz, .empty
    ld a, [hli]
    cp 1
    jr nz, .empty
    ld a, [hli]
    ld b, a
    xor $A5
    cp [hl]
    jr nz, .empty
    ld a, b
    ld [wProgress], a
    ld [wLoaded], a
    jr .loaded
.empty:
    call Store
    xor a
    ld [wSaves], a
.loaded:
    ld hl, $8000
    ld b, 16
    xor a
.tile0:
    ld [hli], a
    dec b
    jr nz, .tile0
    ld b, 16
    ld a, $FF
.tile1:
    ld [hli], a
    dec b
    jr nz, .tile1
    ld hl, $9800
    ld bc, 1024
    xor a
.map:
    ld [hli], a
    dec bc
    ld a, b
    or c
    jr z, .mapDone
    xor a
    jr .map
.mapDone:
    call Draw
    ld a, $E4
    ldh [$FF47], a
    ld a, $91
    ldh [$FF40], a
    ld hl, wMagic
    ld a, $4D
    ld [hli], a
    ld a, $32
    ld [hli], a
    ld a, $36
    ld [hli], a
    ld a, $47
    ld [hli], a
    ld a, 1
    ld [hl], a
Loop:
    ldh a, [$FF44]
    cp 144
    jr c, Loop
    ld a, $10
    ldh [$FF00], a
    ldh a, [$FF00]
    ldh a, [$FF00]
    cpl
    and 1
    ld b, a
    ld a, [wHeld]
    cp b
    jr z, .held
    ld a, b
    ld [wHeld], a
    and a
    jr z, .held
    ld hl, wProgress
    inc [hl]
    call Store
    call Draw
.held:
    ldh a, [$FF44]
    cp 144
    jr nc, .held
    jr Loop
Store:
    ld hl, $A000
    ld a, $4D
    ld [hli], a
    ld a, $32
    ld [hli], a
    ld a, $36
    ld [hli], a
    ld a, 1
    ld [hli], a
    ld a, [wProgress]
    ld [hli], a
    xor $A5
    ld [hl], a
    ld hl, wSaves
    inc [hl]
    ret
Draw:
    ld a, [wProgress]
    ld c, a
    ld hl, $9800
    ld b, 8
.bit:
    rr c
    ld a, 0
    adc 0
    ld [hli], a
    dec b
    jr nz, .bit
    ret
