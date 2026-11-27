; SPDX-License-Identifier: MIT
; CM22: independent original pre-rendered tile-movie and source-owned skip script.
; No prior game or emulator source is modified. Packet at CPU RAM $0400.
.setcpu "6502"
.segment "HEADER"
.byte "NES",$1a,2,1,1,0
.res 8,0
.segment "ZEROPAGE"
Buttons:.res 1
Previous:.res 1
Edges:.res 1
MovieId:.res 1
Tick:.res 1
Skipped:.res 1
Progress:.res 1
FrameLo:.res 1
FrameHi:.res 1
LastMovie:.res 1
Pointer:.res 2
Row:.res 1
AddressLo:.res 1
Dirty:.res 1
Reason:.res 1
PlayerX:.res 1
LastDialogue:.res 1
.segment "TELEMETRY"
State:.res 64
.segment "CODE"
Reset:
    sei
    cld
    ldx #$ff
    txs
    inx
    stx $2000
    stx $2001
    stx $4010
    lda #$40
    sta $4017
@clear:
    lda #0
    sta $0000,x
    sta $0100,x
    sta $0200,x
    sta $0300,x
    sta $0400,x
    sta $0500,x
    sta $0600,x
    sta $0700,x
    inx
    bne @clear
@v1: bit $2002
    bpl @v1
@v2: bit $2002
    bpl @v2
    lda #$3f
    sta $2006
    lda #0
    sta $2006
    ldx #0
@palette:
    lda Palette,x
    sta $2007
    inx
    cpx #32
    bne @palette
    lda #$20
    sta $2006
    lda #0
    sta $2006
    ldx #4
    ldy #0
    lda #$20
@fill:
    sta $2007
    iny
    bne @fill
    dex
    bne @fill
    lda #$20
    sta $2006
    lda #$c7
    sta $2006
    ldx #0
@title:
    lda Title,x
    beq @titleDone
    sta $2007
    inx
    bne @title
@titleDone:
    lda #$43
    sta State
    lda #$4d
    sta State+1
    lda #$32
    sta State+2
    sta State+3
    lda #1
    sta State+4
    lda #$ff
    sta LastMovie
    sta LastDialogue
    lda #120
    sta PlayerX
    lda #0
    sta $2003
    ldx #0
    lda #$ff
@hideSprites:
    sta $2004
    inx
    bne @hideSprites
    lda #0
    sta $2005
    sta $2005
    lda #$80
    sta $2000
    lda #$1e
    sta $2001
@forever:
    jmp @forever
Nmi:
    pha
    txa
    pha
    tya
    pha
    inc FrameLo
    bne @frame
    inc FrameHi
@frame:
    lda #0
    sta State+5
    jsr ReadPad
    lda MovieId
    bne @movie
    jsr MovePlayer
    lda Edges
    and #$10
    beq @publish
    lda #1
    sta MovieId
    lda #0
    sta Tick
    sta Reason
    lda #$ff
    sta LastMovie
    lda #$3a
    sta $4000
    lda #$fd
    sta $4002
    lda #$01
    sta $4015
    sta $4003
    jmp @publish
@movie:
    lda Edges
    and #$40
    beq @clock
    inc Skipped
    lda #1
    sta Reason
    jmp @end
@clock:
    inc Tick
    lda Tick
    cmp #120
    bcc @publish
    lda #0
    sta Reason
@end:
    lda #0
    sta MovieId
    sta $4015
    inc Progress
    lda #$ff
    sta LastMovie
@publish:
    lda MovieId
    sta State+6
    sta State+7
    lda Tick
    sta State+8
    lda #0
    sta State+9
    lda Skipped
    sta State+10
    lda #1
    sta State+11
    lda MovieId
    beq @noDialogue
    lda Tick
    cmp #60
    lda #1
    bcc @dialogue
    lda #2
    bne @dialogue
@noDialogue:
    lda #0
@dialogue:
    sta State+12
    lda Tick
    lsr
    lsr
    sta State+13
    lda Progress
    sta State+15
    lda FrameLo
    sta State+16
    lda FrameHi
    sta State+17
    lda Buttons
    sta State+18
    lda Reason
    sta State+19
    lda PlayerX
    sta State+20
    lda FrameLo
    sta State+63
    lda #64
    sta State+5
    jsr DrawMovie
    lda Dirty
    bne @noCaption
    jsr DrawCaption
@noCaption:
    lda #0
    sta $2003
    lda #200
    ldx MovieId
    beq @showPlayer
    lda #$ff
@showPlayer:
    sta $2004
    lda #3
    sta $2004
    lda #0
    sta $2004
    lda PlayerX
    sta $2004
    lda #0
    sta $2005
    sta $2005
    pla
    tay
    pla
    tax
    pla
    rti
ReadPad:
    lda Buttons
    sta Previous
    lda #1
    sta $4016
    lda #0
    sta $4016
    sta Buttons
    ldx #8
@loop:
    lda $4016
    lsr
    rol Buttons
    dex
    bne @loop
    lda Previous
    eor #$ff
    and Buttons
    sta Edges
    rts
DrawMovie:
    lda #0
    sta Dirty
    lda MovieId
    bne @active
    lda #29
    bne @selected
@active:
    lda Tick
    lsr
    lsr
@selected:
    cmp LastMovie
    beq @done
    sta LastMovie
    tax
    lda #1
    sta Dirty
    lda MovieLo,x
    sta Pointer
    lda MovieHi,x
    sta Pointer+1
    lda #0
    sta Row
    tay
    lda #$48
    sta AddressLo
    bit $2002
@row:
    lda #$21
    sta $2006
    lda AddressLo
    sta $2006
    ldx #16
@pixels:
    lda (Pointer),y
    sta $2007
    iny
    dex
    bne @pixels
    lda AddressLo
    clc
    adc #32
    sta AddressLo
    inc Row
    lda Row
    cmp #6
    bne @row
@done:
    rts
MovePlayer:
    lda Buttons
    and #2
    beq @right
    lda PlayerX
    cmp #16
    bcc @right
    dec PlayerX
@right:
    lda Buttons
    and #1
    beq @done
    lda PlayerX
    cmp #232
    bcs @done
    inc PlayerX
@done:
    rts
DrawCaption:
    lda State+12
    cmp LastDialogue
    beq @done
    sta LastDialogue
    tax
    lda CaptionLo,x
    sta Pointer
    lda CaptionHi,x
    sta Pointer+1
    bit $2002
    lda #$22
    sta $2006
    lda #$41
    sta $2006
    ldy #0
@text:
    lda (Pointer),y
    beq @blank
    sta $2007
    iny
    cpy #30
    bne @text
    rts
@blank:
    lda #$20
@spaces:
    sta $2007
    iny
    cpy #30
    bne @spaces
@done:
    rts
Irq:
    rti
.segment "RODATA"
Title:.byte "CINEMATIC SIGNAL",0
; The source script owns these exact original subtitle strings and their IDs.
Gameplay:.byte "PLAY LEFT RIGHT. START MOVIE.",0
CaptionLo:.byte <Gameplay,<Dialogue1,<Dialogue2
CaptionHi:.byte >Gameplay,>Dialogue1,>Dialogue2
Dialogue1:.byte "PILOT: THE SIGNAL IS CLEAR.",0
Dialogue2:.byte "GUIDE: RETURN TO THE DECK.",0
MovieLo:
.repeat 30,I
.byte <(Movie+I*96)
.endrep
MovieHi:
.repeat 30,I
.byte >(Movie+I*96)
.endrep
Palette:
.byte $0f,$21,$28,$30,$0f,$21,$28,$30,$0f,$21,$28,$30,$0f,$21,$28,$30
.byte $0f,$21,$28,$30,$0f,$21,$28,$30,$0f,$21,$28,$30,$0f,$21,$28,$30
Movie:.incbin "movie.bin"
.segment "VECTORS"
.word Nmi,Reset,Irq
.segment "CHR"
.incbin "glyphs.chr"
