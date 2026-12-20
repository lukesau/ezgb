; SPDX-License-Identifier: AGPL-3.0-only
; Copyright (C) Luke Esau.
;
; Save RAM write test for the EZ Flash Jr (README.md). An MBC5 game with
; 32 KB of save RAM. Code in work RAM writes the save RAM in nine ways that
; differ in the value replaced, the value written, the order and which
; addresses are written, and counts the wrong bytes at even and at odd
; addresses.

DEF rP1    EQU $FF00
DEF rLCDC  EQU $FF40
DEF rLY    EQU $FF44
DEF rBGP   EQU $FF47
DEF rVBK   EQU $FF4F
DEF rBCPS  EQU $FF68
DEF rBCPD  EQU $FF69
DEF rIF    EQU $FF0F
DEF rIE    EQU $FFFF

DEF NTEST  EQU 9
DEF ROW0   EQU 3
DEF LOGMAX EQU 16
DEF LOGREC EQU 7        ; test, address, old, expected, read, neighbor

; the value a byte had before the write, for the list
DEF OLD_A  EQU 0
DEF OLD_B  EQU 1
DEF OLD_0  EQU 2
DEF OLD_F  EQU 3

SECTION "vars", HRAM
hCgb:      db
hPass:     dw
hTest:     db
hOld:      db
hR:        db           ; the RAM bank under test, 0 or 2
hFail:     db
hDrawn:    db           ; records of the list that are on the screen
hMap:      db           ; high byte of the tile map PutLine writes

SECTION "wram", WRAM0[$C000]
wLine:     ds 20
wCnt:      ds NTEST * 4 ; per test: errors at even addresses, at odd ones
wLogN:     db
wLogPtr:   dw
wLog:      ds LOGMAX * LOGREC

SECTION "rst38", ROM0[$0038]
    jr @

SECTION "entry", ROM0[$0100]
    nop
    jp Start
    ds $150 - @, 0

SECTION "main", ROM0[$0150]
; per test: the old value's kind, then the routines that put the old value
; in, write, and check
Tests:
    db OLD_B
    dw FillB, FillA, VerA
    db OLD_B
    dw FillB, DownA, VerA
    db OLD_B
    dw FillB, EvenA, VerEven
    db OLD_B
    dw FillB, OddA, VerOdd
    db OLD_0
    dw Fill0, FillA, VerA
    db OLD_F
    dw FillF, FillA, VerA
    db OLD_F
    dw FillF, Fill0, Ver0
    db OLD_0
    dw Fill0, FillF, VerF
    db OLD_A
    dw FillA, FillA, VerA

Labels:
    db "B>A UP   "
    db "B>A DOWN "
    db "B>A EVEN "
    db "B>A ODD  "
    db "00>A UP  "
    db "FF>A UP  "
    db "FF>00 UP "
    db "00>FF UP "
    db "A>A UP   "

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
    ldh [hFail], a
    ldh [hDrawn], a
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
    ; the RAM code, and the counters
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
    ld bc, NTEST * 4 + 1
    call Clear
    ld a, LOW(wLog)
    ld [wLogPtr], a
    ld a, HIGH(wLog)
    ld [wLogPtr + 1], a
    ld a, $0A
    ld [$0000], a       ; save RAM on
    xor a
    ld [$3000], a
    inc a
    ld [$2000], a
    ; the fixed text
    ld a, $9C
    ldh [hMap], a
    ld hl, TxtLog
    xor a
    call PutText
    ld a, $98
    ldh [hMap], a
    ld hl, TxtTitle
    xor a
    call PutText
    ld hl, TxtHead
    ld a, ROW0 - 1
    call PutText
    ld hl, TxtLog
    ld a, 15
    call PutText
    xor a
.rows
    ldh [hTest], a
    ld a, ' '
    call PutRow
    ldh a, [hTest]
    inc a
    cp NTEST
    jr nz, .rows
    call PutFoot

Pass:
    xor a
.half
    ldh [hR], a
    ld [$4000], a
    xor a
.test
    ldh [hTest], a
    ld a, '*'
    call PutRow          ; the row being run
    ldh a, [hTest]
    ld c, a
    add a
    add a
    add a
    sub c                ; 7 bytes a test
    ld e, a
    ld d, 0
    ld hl, Tests
    add hl, de
    ld a, [hli]
    ldh [hOld], a
    call Step            ; the old value
    call Step            ; the write
IF DEF(FAULT)
    ldh a, [hTest]
    cp 3
    jr nz, .nf
    ld a, $FF
    ld [$A010], a
    xor a
    ld [$A021], a
.nf
ENDC
    call Step            ; the check
    ld a, ' '
    call PutRow
    call Poll
    ldh a, [hTest]
    inc a
    cp NTEST
    jr nz, .test
    ldh a, [hR]
    xor 2
    jr nz, .half
    ld hl, hPass
    inc [hl]
    jr nz, .nc
    inc hl
    inc [hl]
.nc call PutFoot
    jr Pass

; Call the routine whose address is at hl.
Step:
    ld a, [hli]
    ld e, a
    ld a, [hli]
    ld d, a
    push hl
    call .de
    pop hl
    ret
.de push de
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

; This test's row, "B>A ODD  * 0000 0000", with the character a after the
; name.
PutRow:
    ld [wLine + 9], a
    ldh a, [hTest]
    ld c, a
    add a
    add a
    add a
    add c
    ld e, a
    ld d, 0
    ld hl, Labels
    add hl, de
    ld de, wLine
    ld b, 9
.c  ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .c
    ldh a, [hTest]
    add a
    add a
    ld e, a
    ld d, 0
    ld hl, wCnt
    add hl, de
    ld de, wLine + 10
    call .num
    call .num
    ldh a, [hTest]
    add ROW0
    jp PutLine
.num
    ld a, ' '
    ld [de], a
    inc de
    ld a, [hli]
    ld c, a
    ld a, [hli]
    call Hex2
    ld a, c
    jp Hex2

; "PASS 0003  ALL OK"
PutFoot:
    ld hl, TxtOk
    ldh a, [hFail]
    or a
    jr z, .t
    ld hl, TxtFail
.t  ld de, wLine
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
    ld a, 13
    jp PutLine

; Between tests: new records of the list, and the list's screen while a
; button is held.
Poll:
    ldh a, [hDrawn]
    ld b, a
    ld a, [wLogN]
    cp b
    jr z, .keys
    call PutRec
    ldh a, [hDrawn]
    inc a
    ldh [hDrawn], a
    jr Poll
.keys
    xor a
    ldh [rP1], a
    ldh a, [rP1]
    ldh a, [rP1]
    ldh a, [rP1]
    ldh a, [rP1]
    cpl
    and $0F
    ld a, $91
    jr z, .set
    ld a, $99
.set
    ldh [rLCDC], a
    ld a, $30
    ldh [rP1], a
    ret

; Record hDrawn of the list as "4 B048 D6 D6 FF 29": test, address, the
; value before the write, the value expected, the value read, and the byte
; at the address with the lowest bit flipped. To its row of the list's
; screen, and the first one to the bottom of the main screen too.
PutRec:
    ld hl, wLog
    ldh a, [hDrawn]
    or a
    jr z, .at
    ld b, a
    ld de, LOGREC
.mul
    add hl, de
    dec b
    jr nz, .mul
.at ld de, wLine
    ld a, [hli]
    add '0'
    ld [de], a
    inc de
    ld a, ' '
    ld [de], a
    inc de
    ld a, [hli]
    call Hex2
    ld a, [hli]
    call Hex2
    ld b, 4
.f  ld a, ' '
    ld [de], a
    inc de
    ld a, [hli]
    call Hex2
    dec b
    jr nz, .f
    ld a, ' '
    ld [de], a
    inc de
    ld [de], a
    ld a, $9C
    ldh [hMap], a
    ldh a, [hDrawn]
    inc a
    call PutLine
    ld a, $98
    ldh [hMap], a
    ldh a, [hDrawn]
    or a
    ret nz
    ld a, 16
    jp PutLine

TxtTitle: db "SAVE WRITE TEST 1.0 "
TxtHead:  db "WRITE      EVEN  ODD"
TxtLog:   db "T ADDR OL EX RD NB  "
TxtOk:    db "PASS 0000  ALL OK   "
TxtFail:  db "PASS 0000  FAILED   "
Colors:   db $FF, $7F, $FF, $7F, $00, $00, $00, $00

Font:
INCLUDE "font.inc"
FontEnd:

; ---- the test loops, run from work RAM so that no instruction fetch
; touches the cart between two save RAM accesses.
;
; Value A of a byte is (h rotated left) xor l, B its complement.
MACRO VAL
IF STRCMP("\1", "A") == 0
    ld a, h
    rlca
    xor l
ELIF STRCMP("\1", "B") == 0
    ld a, h
    rlca
    xor l
    cpl
ELIF STRCMP("\1", "0") == 0
    xor a
ELSE
    ld a, $FF
ENDC
ENDM

; \1 the label, \2 the value, \3 the first address, \4 the step back to
; the next address (inc hl or dec hl), \5 a second step or nop, \6 the high
; byte that ends the loop
MACRO WRITE
\1:
    call Settle
    ld hl, \3
.loop
    VAL \2
    ld [hl], a
    \4
    \5
    ld a, h
    cp \6
    jr nz, .loop
    ret
ENDM

; \1 the label, \2 the value, \3 a jump condition that skips the cpl: none
; for one value everywhere, z for B at odd addresses, nz for B at even ones
MACRO CHECK
\1:
    call Settle
    ld hl, $A000
.loop
    VAL \2
IF _NARG == 3
    bit 0, l
    jr \3, .keep
    cpl
.keep
ENDC
    ld b, a
    ld a, [hl]
    cp b
    call nz, Mismatch
    inc hl
    ld a, h
    cp $C0
    jr nz, .loop
    ret
ENDM

SECTION "ramcode", ROM0
RamCode:
LOAD "ramcode run", WRAM0[$C800]
RamCodeRun:
; The first save RAM access after ROM code changes the memory page: do it
; here and wait.
Settle:
    ld a, [$A000]
    ld b, 16
.l  dec b
    jr nz, .l
    ret
    WRITE FillA, A, $A000, inc hl, nop, $C0
    WRITE FillB, B, $A000, inc hl, nop, $C0
    WRITE Fill0, 0, $A000, inc hl, nop, $C0
    WRITE FillF, F, $A000, inc hl, nop, $C0
    WRITE DownA, A, $BFFF, dec hl, nop, $9F
    WRITE EvenA, A, $A000, inc hl, inc hl, $C0
    WRITE OddA, A, $A001, inc hl, inc hl, $C0
    CHECK VerA, A
    CHECK Ver0, 0
    CHECK VerF, F
    CHECK VerEven, A, z     ; A at even addresses, B still at odd ones
    CHECK VerOdd, A, nz     ; A at odd addresses, B still at even ones
; b = expected, a = read, hl = the address. Counted by the address's lowest
; bit, and up to LOGMAX are kept.
Mismatch:
    push hl
    push bc
    push de
    ld c, a
    ld a, 1
    ldh [hFail], a
    push hl
    ldh a, [hTest]
    add a
    add a
    ld e, a
    ld a, l
    and 1
    add a
    add e
    ld e, a
    ld d, 0
    ld hl, wCnt
    add hl, de
    inc [hl]
    jr nz, .cnt
    inc hl
    inc [hl]
    jr nz, .cnt
    ld a, $FF
    ld [hld], a
    ld [hl], a
.cnt
    pop hl
    ld a, [wLogN]
    cp LOGMAX
    jr nc, .x
    inc a
    ld [wLogN], a
    ld a, [wLogPtr]
    ld e, a
    ld a, [wLogPtr + 1]
    ld d, a
    ldh a, [hTest]
    inc a
    ld [de], a
    inc de
    ld a, h
    ld [de], a
    inc de
    ld a, l
    ld [de], a
    inc de
    ldh a, [hOld]
    cp OLD_0
    jr c, .pat
    ld a, 0
    jr z, .old
    ld a, $FF
    jr .old
.pat
    push bc
    ld b, a
    ld a, h
    rlca
    xor l
    dec b
    jr nz, .a
    cpl
.a  pop bc
.old
    ld [de], a
    inc de
    ld a, b
    ld [de], a
    inc de
    ld a, c
    ld [de], a
    inc de
    ld a, l
    xor 1
    ld l, a
    ld a, [hl]
    ld [de], a
    inc de
    ld a, e
    ld [wLogPtr], a
    ld a, d
    ld [wLogPtr + 1], a
.x  pop de
    pop bc
    pop hl
    ret
ENDL
RamCodeEnd:
