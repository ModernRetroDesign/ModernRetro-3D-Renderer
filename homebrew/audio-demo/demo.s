; SPDX-License-Identifier: MIT
; Signal Audio: original M21 game derived from project-owned UI20 source.
; AU21 music IDs and counters describe this game's own APU driver events.
; The 6502 owns movement, 32x23 hitboxes, damage, attacks, menus and dialogue.
; Renderer observes only the committed AU21 packet at CPU RAM $0400.
.setcpu "6502"
.segment "HEADER"
.byte "NES",$1a,2,1,1,0
.res 8,0
CTRL=$2000
MASK=$2001
STATUS=$2002
OAMADDR=$2003
SCROLL=$2005
ADDR=$2006
DATA=$2007
PAD=$4016
.segment "ZEROPAGE"
Ready:.res 1
Buttons:.res 1
Previous:.res 1
Edges:.res 1
Invulnerable:.res 1
BossInvulnerable:.res 1
Dirty:.res 1
Pointer:.res 2
Tile:.res 1
Row:.res 1
Column:.res 1
ObjectX:.res 1
ObjectY:.res 1
PaletteIndex:.res 1
Width:.res 1
Tmp:.res 1
BlankEpoch:.res 1
.segment "TELEMETRY"
.export State,Commit,StateEnd
State:
Magic:.res 4           ; 0: "UI20"
Version:.res 1         ; 4
Size:.res 1            ; 5
Frame:.res 2           ; 6
PlayerX:.res 1         ; 8: center X, source pixels
PlayerY:.res 1         ; 9: feet Y
VelocityY:.res 1       ; 10: signed source pixels/tick
Grounded:.res 1        ; 11
Health:.res 1          ; 12
MaxHealth:.res 1       ; 13
Ammo:.res 1            ; 14
MenuOpen:.res 1        ; 15
Selection:.res 1       ; 16
Dialogue:.res 1        ; 17: 0 closed, 1..3 exact original text IDs
Inventory:.res 1       ; 18
ScrollX:.res 1         ; 19
Action:.res 1          ; 20: idle, walk, jump, attack, hurt
Attack:.res 1          ; 21: source attack ticks
BossX:.res 1           ; 22
BossHealth:.res 1      ; 23
BossDirection:.res 1   ; 24
Facing:.res 1          ; 25
Transition:.res 1     ; 26: original menu fade progress
Scene:.res 1           ; 27
DamageEvents:.res 1    ; 28
DialogueEvents:.res 1  ; 29
Speaker:.res 1         ; 30: original message speaker ID (1 = signal guide)
MusicID:.res 1         ; 31: 1 title/menu, 2 level, 3 boss, 4 victory
AttackEvents:.res 1    ; 32: increments only when a real attack is accepted
JumpEvents:.res 1      ; 33: increments only when a real jump is accepted
MenuEvents:.res 1      ; 34: increments on actual menu toggle
PickupEvents:.res 1    ; 35: increments on inventory acquisition
AudioPrevious:.res 1  ; 36: source APU driver state
AudioTicks:.res 1     ; 37: source music clock
EffectTicks:.res 1    ; 38: source effect channel clock
Reserved:.res 23       ; 39..61
Commit:.res 2          ; 62: published last
StateEnd:
.assert StateEnd-State=64,error,"AU21 packet size differs"
.res 192
PublishedState:.res 64 ; $0400: source-owned double buffer, copied at native vblank.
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
    stx $4015
    lda #$40
    sta $4017
    jsr Blank
    lda #0
    tax
@clear:
    sta $0000,x
    sta $0300,x
    sta $0400,x
    inx
    bne @clear
    lda #$ff
@hide:
    sta $0200,x
    inx
    bne @hide
    jsr Blank
    lda #'A'
    sta Magic
    lda #'U'
    sta Magic+1
    lda #'2'
    sta Magic+2
    lda #'1'
    sta Magic+3
    lda #1
    sta Version
    sta Grounded
    sta BossDirection
    sta Scene
    sta MenuOpen
    sta Speaker
    lda #64
    sta Size
    lda #32
    sta PlayerX
    lda #160
    sta PlayerY
    lda #3
    sta Health
    sta MaxHealth
    sta BossHealth
    lda #9
    sta Ammo
    lda #192
    sta BossX
    lda #255
    sta Transition
    lda #$3f
    ldx #0
    jsr Address
    ldx #0
@palette:
    lda Palettes,x
    sta DATA
    inx
    cpx #32
    bne @palette
    lda #$20
    jsr Background
    lda #$24
    jsr Background
    lda #$22
    jsr GroundLine
    lda #$26
    jsr GroundLine
    lda #1
    sta Dirty
    jsr DrawUI
    jsr DrawActors
    lda #1
    sta Ready
    lda #$88           ; NMI and sprite pattern table $1000, 8x8 hardware pieces.
    sta CTRL
    lda #$1e
    sta MASK
Loop:
    lda BlankEpoch
@wait:
    cmp BlankEpoch
    beq @wait
    jsr ReadPad
    inc Frame
    bne :+
    inc Frame+1
:
    jsr Game
    jsr UpdateAudio
    jsr DrawActors
    lda Frame
    sta Commit
    lda Frame+1
    sta Commit+1
    lda #1
    sta Ready
    jmp Loop
Blank:
    bit STATUS
    bpl Blank
    rts
Address:
    bit STATUS
    sta ADDR
    stx ADDR
    rts
Background:
    ldx #0
    jsr Address
    lda #0
    ldy #3
    ldx #0
@page:
    sta DATA
    inx
    bne @page
    dey
    bne @page
    ldx #192
@tail:
    sta DATA
    dex
    bne @tail
    lda #0
    ldx #64
@attributes:
    sta DATA
    dex
    bne @attributes
    rts
GroundLine:
    ldx #$80
    jsr Address
    lda #1
    ldx #32
@tile:
    sta DATA
    dex
    bne @tile
    rts
Nmi:
    pha
    txa
    pha
    tya
    pha
    lda Ready
    beq @done
    lda #0
    sta Ready
    sta OAMADDR
    lda #2
    sta $4014
    lda Dirty
    beq :+
    lda #0
    sta MASK
:
    jsr DrawUI
    lda #$88
    sta CTRL
    ; Only world OAM is scrolled in this original fixture; UI/background stays fixed.
    lda #0
    sta SCROLL
    lda #0
    sta SCROLL
    ldx #0
@publish:
    lda State,x
    sta PublishedState,x
    inx
    cpx #64
    bne @publish
    lda #$1e
    sta MASK
@done:
    inc BlankEpoch
    pla
    tay
    pla
    tax
    pla
    rti
Irq:
    rti
ReadPad:
    lda Buttons
    sta Previous
    lda #1
    sta PAD
    lda #0
    sta PAD
    sta Buttons
    ldx #8
@read:
    lda PAD
    lsr a
    rol Buttons
    dex
    bne @read
    lda Previous
    eor #255
    and Buttons
    sta Edges
    rts
Game:
    lda Edges
    and #$10
    beq @notStart
    lda MenuOpen
    eor #1
    sta MenuOpen
    inc MenuEvents
    lda #0
    sta Transition
    lda #1
    sta Dirty
@notStart:
    lda Transition
    cmp #240
    bcc :+
    lda #255
    sta Transition
    bne @fadeDone
:
    clc
    adc #16
    sta Transition
@fadeDone:
    lda MenuOpen
    beq @dialogue
    lda Edges
    and #$08
    beq @down
    lda Selection
    beq @down
    dec Selection
    inc Dirty
@down:
    lda Edges
    and #$04
    beq @choose
    lda Selection
    cmp #2
    bcs @choose
    inc Selection
    inc Dirty
@choose:
    lda Edges
    and #$80
    beq @return
    lda Selection
    cmp #1
    bne @chooseDialogue
    lda Inventory
    eor #1
    sta Inventory
    beq @chooseDialogue
    inc PickupEvents
@chooseDialogue:
    lda Selection
    cmp #2
    bne @close
    lda #1
    sta Dialogue
    inc DialogueEvents
@close:
    lda #0
    sta MenuOpen
    inc Dirty
@return:
    rts
@dialogue:
    lda Dialogue
    beq @play
    lda Edges
    and #$c0
    beq @return
    inc Dialogue
    inc DialogueEvents
    lda Dialogue
    cmp #4
    bcc :+
    lda #0
    sta Dialogue
:
    inc Dirty
    rts
@play:
    lda #0
    sta Action
    lda Buttons
    and #1
    beq @left
    lda PlayerX
    cmp #240
    bcs @left
    inc PlayerX
    lda #1
    sta Action
    lda #0
    sta Facing
@left:
    lda Buttons
    and #2
    beq @jump
    lda PlayerX
    cmp #17
    bcc @jump
    dec PlayerX
    lda #1
    sta Action
    sta Facing
@jump:
    lda Edges
    and #$80
    beq @vertical
    lda Grounded
    beq @vertical
    inc JumpEvents
    lda #$f8
    sta VelocityY
    lda #0
    sta Grounded
@vertical:
    lda Grounded
    bne @attack
    lda #2
    sta Action
    inc VelocityY
    lda PlayerY
    clc
    adc VelocityY
    sta PlayerY
    cmp #160
    bcc @attack
    lda VelocityY
    bmi @attack
    lda #160
    sta PlayerY
    lda #0
    sta VelocityY
    lda #1
    sta Grounded
@attack:
    lda Edges
    and #$40
    beq @attacking
    lda Ammo
    beq @attacking
    dec Ammo
    inc AttackEvents
    lda #12
    sta Attack
@attacking:
    lda Attack
    beq @boss
    dec Attack
    lda #3
    sta Action
@boss:
    lda BossHealth
    beq @scroll
    lda BossDirection
    beq @bossLeft
    inc BossX
    lda BossX
    cmp #224
    bcc @collision
    lda #0
    sta BossDirection
    beq @collision
@bossLeft:
    dec BossX
    lda BossX
    cmp #144
    bcs @collision
    lda #1
    sta BossDirection
@collision:
    lda Invulnerable
    beq :+
    dec Invulnerable
:
    lda BossInvulnerable
    beq :+
    dec BossInvulnerable
:
    lda PlayerY
    cmp #137
    bcc @scroll
    lda PlayerX
    sec
    sbc BossX
    bcs :+
    eor #255
    clc
    adc #1
:
    cmp #32           ; Authored source hitboxes are always 32 pixels wide.
    bcs @scroll
    lda Attack
    beq @damage
    lda BossInvulnerable
    bne @scroll
    dec BossHealth
    lda #24
    sta BossInvulnerable
    jmp @scroll
@damage:
    lda Invulnerable
    bne @scroll
    dec Health
    inc DamageEvents
    lda #60
    sta Invulnerable
    lda Health
    bne @scroll
    lda #3
    sta Health
    lda #32
    sta PlayerX
@scroll:
    lda PlayerX
    sec
    sbc #128
    bcs :+
    lda #0
:
    sta ScrollX
    rts
UpdateAudio:
    lda #2
    ldx MenuOpen
    beq @notMenu
    lda #1
    bne @track
@notMenu:
    ldx BossHealth
    bne @notVictory
    lda #4
    bne @track
@notVictory:
    ldx PlayerX
    cpx #128
    bcc @track
    lda #3
@track:
    sta MusicID
    cmp AudioPrevious
    beq @same
    sta AudioPrevious
    lda #0
    sta AudioTicks
@same:
    lda #3
    sta $4015
    lda #$bf
    sta $4000
    lda #8
    sta $4001
    lda MusicID
    asl a
    asl a
    asl a
    clc
    adc #80
    sta $4002
    lda #8
    sta $4003
    inc AudioTicks
    lda Edges
    and #$c0
    beq @effect
    lda #8
    sta EffectTicks
@effect:
    lda EffectTicks
    beq @quiet
    dec EffectTicks
    lda #$b8
    sta $4004
    lda #8
    sta $4005
    lda #32
    sta $4006
    lda #8
    sta $4007
    rts
@quiet:
    lda #$b0
    sta $4004
    rts
DrawActors:
    lda #$ff
    ldx #0
@hide:
    sta $0200,x
    inx
    bne @hide
    lda MenuOpen
    beq :+
    rts
:
    lda PlayerX
    sec
    sbc ScrollX
    sec
    sbc #16
    sta ObjectX
    lda PlayerY
    sec
    sbc #32
    sta ObjectY
    lda #0
    sta Tile
    sta PaletteIndex
    lda #4
    sta Width
    ldx #0
    jsr Composite
    lda BossHealth
    beq @star
    lda BossX
    sec
    sbc ScrollX
    sec
    sbc #16
    sta ObjectX
    lda #128
    sta ObjectY
    lda #16
    sta Tile
    lda #1
    sta PaletteIndex
    jsr Composite
@star:
    ; A distinct 16x16 group must survive unrelated composite replacements.
    lda #24
    sta ObjectX
    lda #64
    sta ObjectY
    lda #4
    sta Tile
    lda #2
    sta PaletteIndex
    sta Width
    ldx #$80
    jsr Composite
    rts
Composite:
    lda #0
    sta Row
@row:
    lda #0
    sta Column
@column:
    lda Row
    asl a
    asl a
    asl a
    clc
    adc ObjectY
    sec
    sbc #1
    sta $0200,x
    lda Tile
    sta $0201,x
    inc Tile
    lda PaletteIndex
    sta $0202,x
    lda Column
    asl a
    asl a
    asl a
    clc
    adc ObjectX
    sta $0203,x
    inx
    inx
    inx
    inx
    inc Column
    lda Column
    cmp Width
    bne @column
    inc Row
    lda Row
    cmp Width
    bne @row
    rts
DrawUI:
    ; Native numbers update each tick. Text panels update only on a source event.
    lda #$20
    ldx #$42
    jsr Address
    lda #'H'
    sta DATA
    lda #'P'
    sta DATA
    lda #':'
    sta DATA
    lda Health
    clc
    adc #'0'
    sta DATA
    lda #$20
    ldx #$50
    jsr Address
    lda #'A'
    sta DATA
    lda #'M'
    sta DATA
    sta DATA
    lda #'O'
    sta DATA
    lda #':'
    sta DATA
    lda Ammo
    clc
    adc #'0'
    sta DATA
    lda Dirty
    bne :+
    rts
:
    lda #0
    sta Dirty
    lda #$22
    ldx #$e2
    jsr Address
    lda #0
    sta DATA
    lda #$21
    ldx #$00
    jsr Address
    lda #0
    ldx #0
@clearMenu:
    sta DATA
    inx
    bne @clearMenu
    lda #$23
    ldx #$02
    jsr Address
    lda #0
    ldx #96
@clearDialogue:
    sta DATA
    dex
    bne @clearDialogue
    lda MenuOpen
    beq @dialogue
    lda #$21
    ldx #$08
    jsr Address
    lda #<MenuTitle
    ldy #>MenuTitle
    jsr Text
    lda #$21
    ldx #$48
    jsr Address
    lda #<MenuResume
    ldy #>MenuResume
    jsr Text
    lda #$21
    ldx #$88
    jsr Address
    lda #<MenuInventory
    ldy #>MenuInventory
    jsr Text
    lda #$21
    ldx #$c8
    jsr Address
    lda #<MenuDialogue
    ldy #>MenuDialogue
    jsr Text
    lda Selection
    asl a
    asl a
    asl a
    asl a
    asl a
    asl a
    clc
    adc #$46
    tax
    lda #$21
    jsr Address
    lda #'>'
    sta DATA
@dialogue:
    lda Dialogue
    beq @inventory
    lda #$22
    ldx #$e2
    jsr Address
    lda #3            ; Original guide portrait tile, authored with the font CHR.
    sta DATA
    lda #$23
    ldx #$02
    jsr Address
    lda Dialogue
    sec
    sbc #1
    tax
    lda DialogueLo,x
    ldy DialogueHi,x
    jsr Text
@inventory:
    lda Inventory
    beq @done
    lda #$23
    ldx #$42
    jsr Address
    lda #<InventoryText
    ldy #>InventoryText
    jsr Text
@done:
    rts
Text:
    sta Pointer
    sty Pointer+1
    ldy #0
@letter:
    lda (Pointer),y
    beq @done
    sta DATA
    iny
    bne @letter
@done:
    rts
.segment "RODATA"
MenuTitle:.byte "SIGNAL CONTROL",0
MenuResume:.byte "RESUME",0
MenuInventory:.byte "INVENTORY",0
MenuDialogue:.byte "DIALOGUE",0
Message1:.byte "THE GATE IS OPEN.",0
Message2:.byte "KEEP YOUR FEET HERE.",0
Message3:.byte "END OF MESSAGE.",0
InventoryText:.byte "ITEMS: SIGNAL KEY",0
DialogueLo:.byte <Message1,<Message2,<Message3
DialogueHi:.byte >Message1,>Message2,>Message3
Palettes:
.byte $0f,$20,$21,$30,$0f,$15,$25,$30,$0f,$12,$22,$30,$0f,$18,$28,$30
.byte $0f,$16,$27,$30,$0f,$12,$24,$30,$0f,$18,$28,$30,$0f,$11,$21,$30
.segment "VECTORS"
.word Nmi,Reset,Irq
.segment "CHR"
.incbin "glyphs.chr"
