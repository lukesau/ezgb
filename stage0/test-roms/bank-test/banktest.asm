; SPDX-License-Identifier: AGPL-3.0-only
; Copyright (C) Luke Esau.
;
; Bank test for the EZ Flash Jr (README.md), for issue 22: does a game's
; ROM stay as it was loaded, and does a bank switch select the bank it
; names, while the game writes to the cart's registers as fast as it can.
; An MBC5 game of 64 banks. Bank n holds, at address a, the byte
; low(a) ^ (high(a) + n).

DEF rP1    EQU $FF00
DEF rLCDC  EQU $FF40
DEF rLY    EQU $FF44
DEF rBGP   EQU $FF47
DEF rKEY1  EQU $FF4D
DEF rVBK   EQU $FF4F
DEF rBCPS  EQU $FF68
DEF rBCPD  EQU $FF69
DEF rIF    EQU $FF0F
DEF rIE    EQU $FFFF

DEF NBANK EQU 64
DEF NREC EQU 8
DEF RECLEN EQU 8
; the kinds of error, the rows of wCnt
DEF K_BANK EQU 0
DEF K_DATA EQU 1
DEF K_ZERO EQU 2

SECTION "vars", HRAM
hCgb:      db
hPass:     dw
hCol:      db
hBank:     db
hMap:      db
hKind:     db
hNRec:     db
hRow:      db

SECTION "wram", WRAM0[$C000]
wLine:     ds 20
wCnt:      ds 3 * 4         ; per kind, per column, up to $FF
wRec:      ds NREC * RECLEN ; kind, column, bank, address, expected, read, read again

SECTION "rst38", ROM0[$0038]
    jr @

SECTION "entry", ROM0[$0100]
    nop
    jp Start
    ds $150 - @, 0

SECTION "main", ROM0[$0150]
Start:
    di
    ld sp, $DFF0
    cp $11
    ld a, 0
    jr nz, .dmg
    inc a
.dmg
    ldh [hCgb], a
    xor a
    ldh [rIE], a
    ldh [rIF], a
    ldh [hPass], a
    ldh [hPass + 1], a
    ldh [hNRec], a
    ld a, $98
    ldh [hMap], a
    ; the screen: off in VBlank, font, map, colors, on
.wv ldh a, [rLY]
    cp 144
    jr nz, .wv
    xor a
    ldh [rLCDC], a
    ld hl, $8000
    ld bc, $1800
    call Clear
    ld hl, Font
    ld de, $8000 + $20 * 16
    ld bc, FontEnd - Font
.font
    ld a, [hli]
    ld [de], a
    inc de
    ld [de], a
    inc de
    dec bc
    ld a, b
    or c
    jr nz, .font
    ldh a, [hCgb]
    or a
    jr z, .map
    ld a, 1
    ldh [rVBK], a
    ld hl, $9800
    ld bc, $0800
    call Clear
    xor a
    ldh [rVBK], a
    ld a, $80
    ldh [rBCPS], a
    ld hl, Colors
    ld b, 8
.col
    ld a, [hli]
    ldh [rBCPD], a
    dec b
    jr nz, .col
.map
    ld hl, $9800
    ld bc, $0800
    ld a, ' '
    call Fill
    ld a, $E4
    ldh [rBGP], a
    ld a, $91
    ldh [rLCDC], a
    ld hl, RamCode
    ld de, RamCodeRun
    ld bc, RamCodeEnd - RamCode
.cp ld a, [hli]
    ld [de], a
    inc de
    dec bc
    ld a, b
    or c
    jr nz, .cp
    ld hl, wCnt
    ld bc, 3 * 4 + NREC * RECLEN
    call Clear
    ld hl, TxtTitle
    xor a
    call PutText
    ld hl, TxtHead
    ld a, 1
    call PutText
    ld hl, TxtRec
    ld a, 6
    call PutText
    call Draw

Pass:
    xor a
.col
    ldh [hCol], a
    rra                 ; odd columns are double speed
    jr nc, .go
    ldh a, [hCgb]
    or a
    jr z, .next
.go
    call SetSpeed
    ld a, 1
.bank
    ldh [hBank], a
    call Progress
    ldh a, [hCol]
    cp 2
    jr nc, .rom
    call RamStress
    jr .chk
.rom
    call RomStress
.chk
    call CheckBank
    ldh a, [hBank]
    inc a
    cp NBANK
    jr nz, .bank
    ; bank 0, where this code is
    call Sum0
    ld a, [SumRef]
    cp e
    jr nz, .zb
    ld a, [SumRef + 1]
    cp d
    jr z, .next
.zb ld a, K_ZERO
    ldh [hKind], a
    xor a
    ldh [hBank], a
    ld hl, SumRef
    ld a, [hli]
    ld c, a             ; expected: the sum's low byte; the two read are the sum found
    ld hl, 0
    call Record
.next
    call Draw
    ldh a, [hCol]
    inc a
    cp 4
    jr nz, .col
    xor a
    ldh [hCol], a
    call SetSpeed       ; back to single speed
    ld hl, hPass
    inc [hl]
    jr nz, .nc
    inc hl
    inc [hl]
.nc call Draw
    jr Pass

; Single speed for even columns, double for odd ones.
SetSpeed:
    ldh a, [hCgb]
    or a
    ret z
    ldh a, [rKEY1]
    rlca
    and 1
    ld b, a
    ldh a, [hCol]
    and 1
    cp b
    ret z
    ld a, $30
    ldh [rP1], a
    ld a, 1
    ldh [rKEY1], a
    stop
    ret

; An error: hKind, the bank in hBank, the address in hl, the byte expected
; c ^ l, the byte read in d and read again in e. Keeps hl and bc.
Record:
    push hl
    push bc
    push de
    ld a, c
    xor l
    ld c, a             ; expected
    push hl
    ldh a, [hKind]
    add a
    add a
    ld b, a
    ldh a, [hCol]
    add b
    ld e, a
    ld d, 0
    ld hl, wCnt
    add hl, de
    ld a, [hl]
    inc a
    jr z, .sat
    ld [hl], a
.sat
    pop de              ; the address
    ldh a, [hNRec]
    cp NREC
    jr nc, .out
    ld l, a
    inc a
    ldh [hNRec], a
    ld h, 0
    add hl, hl
    add hl, hl
    add hl, hl
    ld a, l
    add LOW(wRec)
    ld l, a
    ld a, h
    adc HIGH(wRec)
    ld h, a
    ldh a, [hKind]
    ld [hli], a
    ldh a, [hCol]
    ld [hli], a
    ldh a, [hBank]
    ld [hli], a
    ld a, d
    ld [hli], a
    ld a, e
    ld [hli], a
    ld a, c
    ld [hli], a
    pop de
    ld a, d
    ld [hli], a
    ld [hl], e
    push de
.out
    pop de
    pop bc
    pop hl
    ret

; The last line: the pass, the column and the bank being run.
Progress:
    ld hl, TxtPass
    ld de, wLine
    ld b, 20
.c  ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .c
    ld de, wLine + 5
    ldh a, [hPass + 1]
    call Hex2
    ldh a, [hPass]
    call Hex2
    ld de, wLine + 12
    ldh a, [hCol]
    inc a
    call Hex1
    ld de, wLine + 18
    ldh a, [hBank]
    call Hex2
    ld a, 17
    jp PutLine

; The counts and the errors kept.
Draw:
    xor a
.row
    ldh [hRow], a
    ld c, a
    add a
    add c
    add a               ; 6 characters a label
    ld e, a
    ld d, 0
    ld hl, Labels
    add hl, de
    ld de, wLine
    ld b, 6
.lb ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .lb
    ldh a, [hRow]
    add a
    add a
    ld c, a
    ld b, 0
    ld hl, wCnt
    add hl, bc
    ld b, 4
.cl ld a, ' '
    ld [de], a
    inc de
    ld a, [hli]
    call Hex2
    dec b
    jr nz, .cl
    ld a, ' '
    ld [de], a
    inc de
    ld [de], a
    ldh a, [hRow]
    add 2
    call PutLine
    ldh a, [hRow]
    inc a
    cp 3
    jr nz, .row
    ; the errors
    xor a
.rec
    ldh [hRow], a
    ld b, a
    ldh a, [hNRec]
    cp b
    jr z, .done
    ld l, b
    ld h, 0
    add hl, hl
    add hl, hl
    add hl, hl
    ld de, wRec
    add hl, de
    ld de, wLine
    ld a, [hli]         ; kind
    ld c, a
    ld b, 0
    push hl
    ld hl, Kinds
    add hl, bc
    ld a, [hl]
    pop hl
    ld [de], a
    inc de
    call .sp
    ld a, [hli]         ; column
    inc a
    call Hex1
    call .sp
    ld a, [hli]         ; bank
    call Hex2
    call .sp
    ld a, [hli]
    call Hex2
    ld a, [hli]
    call Hex2
    call .sp
    ld a, [hli]
    call Hex2
    call .sp
    ld a, [hli]
    call Hex2
    call .sp
    ld a, [hl]
    call Hex2
    ldh a, [hRow]
    add 7
    call PutLine
    ldh a, [hRow]
    inc a
    cp NREC
    jr nz, .rec
.done
    ret
.sp ld a, ' '
    ld [de], a
    inc de
    ret

Clear:
    xor a
Fill:
    ld d, a
.l  ld a, d
    ld [hli], a
    dec bc
    ld a, b
    or c
    jr nz, .l
    ret

; ---- the screen
; wLine to row a, in VBlank
PutLine:
    ld l, a
    ld h, 0
    add hl, hl
    add hl, hl
    add hl, hl
    add hl, hl
    add hl, hl
    ldh a, [hMap]
    ld d, a
    ld e, 0
    add hl, de
    ld de, wLine
.w  ldh a, [rLY]
    cp 144
    jr nz, .w
    ld b, 20
.c  ld a, [de]
    ld [hli], a
    inc de
    dec b
    jr nz, .c
    ret

; the 20 characters at hl to row a
PutText:
    push af
    ld de, wLine
    ld b, 20
.c  ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .c
    pop af
    jr PutLine

Hex2:
    push af
    swap a
    call Hex1
    pop af
Hex1:
    and $0F
    add '0'
    cp '9' + 1
    jr c, .d
    add 'A' - '9' - 1
.d  ld [de], a
    inc de
    ret


TxtTitle: db "BANK TEST 1.0       "
TxtHead:  db "       R1 R2 C1 C2  "
TxtRec:   db "K C BK ADDR EX RD RD"
TxtPass:  db "PASS 0000  C0  BK 00"
Labels:   db "BANK  ", "DATA  ", "BANK 0"
Kinds:    db "BDZ"
Colors:   db $FF, $7F, $FF, $7F, $00, $00, $00, $00

Font:
INCLUDE "font.inc"
FontEnd:

; ---- the register writes, as fast as they go. Before /WR falls the cart
; drives the ROM byte at the address written, so a write of $FF over a $00
; and of $00 over a $FF changes all eight data lines, one way and the
; other. Then a RAM bank and the ROM bank's bit 8, as a game writes them.
MACRO STRESS
    ld a, $0A
    ld [$0000], a
    ld b, 16
.o  ld hl, Zeros
    ld de, Ones
.i  ld [hl], $FF
    xor a
    ld [de], a
    inc e
    inc l
    jr nz, .i
    ld a, b
    and 3
    ld [$4000], a
    xor a
    ld [$3000], a
    dec b
    jr nz, .o
    ret
ENDM

RomStress:
    STRESS

SECTION "zeros", ROM0[$2000]
Zeros:
    ds $800, $00
Ones:
    ds $800, $FF

; the sum of bank 0's bytes but these two, put here by mkrom.py
SECTION "sumref", ROM0[$3FFE]
SumRef:
    dw 0

; ---- run from work RAM, so that the checks do not depend on the ROM they
; check

SECTION "ramcode", ROM0
RamCode:
LOAD "ramcode run", WRAM0[$C800]
RamCodeRun:
RamStress:
    STRESS

; Selects hBank and compares the whole bank.
CheckBank:
    ldh a, [hBank]
    ld [$2000], a
    ld b, a
    ld hl, $4000
    ld a, h
    add b
    ld c, a
    ld a, [hl]
    cp c
    jr z, .row
    ; another bank: select it again and look again
    ld d, a
    ld a, b
    ld [$2000], a
    ld e, [hl]
    ld a, K_BANK
    ldh [hKind], a
    call Record
    ld a, e
    cp c
    ret nz
.row
    ld a, h
    add b
    ld c, a
.v  ld a, [hl]
    xor l
    cp c
    jr nz, .bad
.nx inc l
    jr nz, .v
    inc h
    bit 7, h
    jr z, .row
    ret
.bad
    xor l
    ld d, a
    ld e, [hl]
    ld a, K_DATA
    ldh [hKind], a
    call Record
    jr .nx

; de: the sum of bank 0's bytes but the last two.
Sum0:
    ld hl, 0
    ld d, h
    ld e, l
.l  ld a, [hli]
    add e
    ld e, a
    jr nc, .n
    inc d
.n  bit 6, h
    jr z, .l
    ld hl, SumRef
    ld a, e
    sub [hl]
    ld e, a
    jr nc, .a
    dec d
.a  inc hl
    ld a, e
    sub [hl]
    ld e, a
    ret nc
    dec d
    ret
ENDL
RamCodeEnd:
