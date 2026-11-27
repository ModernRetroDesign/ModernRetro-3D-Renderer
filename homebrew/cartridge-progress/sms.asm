; SPDX-License-Identifier: MIT
; Original Sega-board SRAM progress fixture. Button 1 advances/saves a step.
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
.DEFINE Old $c108
.ORG 0
 jp Reset
.ORG $38
 reti
.ORG $66
 retn
.ORG $100
Reset:
 di
 ld sp,$df00
 ld a,$08
 ld ($fffc),a
 xor a
 ld (Old),a
 ld (State+5),a
 ld (State+6),a
 ld (State+7),a
 ld a,($8000)
 cp 'M'
 jr nz,Ready
 ld a,($8001)
 cp 26
 jr nz,Ready
 ld a,($8002)
 cp 32
 jr nc,Ready
 ld (State+5),a
 ld (State+6),a
Ready:
 ld a,$04
 out ($bf),a
 ld a,$80
 out ($bf),a
 xor a
 out ($bf),a
 ld a,$81
 out ($bf),a
 ld hl,Magic
 ld de,State
 ld bc,5
 ldir
Loop:
 in a,($bf)
 and $80
 jr z,Loop
 in a,($dc)
 cpl
 and $10
 ld b,a
 ld a,(Old)
 or a
 jr nz,Draw
 ld a,b
 or a
 jr z,Draw
 ld a,(State+6)
 inc a
 ld (State+6),a
 ld ($8002),a
 ld a,(State+7)
 inc a
 ld (State+7),a
 ld a,'M'
 ld ($8000),a
 ld a,26
 ld ($8001),a
Draw:
 ld a,b
 ld (Old),a
 ld a,16
 out ($bf),a
 ld a,$c0
 out ($bf),a
 ld a,(State+6)
 cp 3
 ld a,0
 jr nz,Palette
 ld a,$3f
Palette:
 out ($be),a
 jp Loop
Magic:
 .DB "M26P",1
.ORG $7ff0
 .DB "TMR SEGA",0,0,0,0,0,0,0,$4c
