; SPDX-License-Identifier: AGPL-3.0-only
; Copyright (C) Luke Esau.
;
; Stack test for the EZ Flash Jr (README.md), for issue 22. Some games keep
; their stack and their sprite table in the cart's save RAM, so every call,
; return, push, pop and interrupt is a save RAM access between two fetches
; from ROM. This does the same and checks every value that comes back.
; An MBC1 game with 8 KB of save RAM.

DEF rP1    EQU $FF00
DEF rTIMA  EQU $FF05
DEF rTMA   EQU $FF06
DEF rTAC   EQU $FF07
DEF rIF    EQU $FF0F
DEF rLCDC  EQU $FF40
DEF rLY    EQU $FF44
DEF rDMA   EQU $FF46
DEF rBGP   EQU $FF47
DEF rKEY1  EQU $FF4D
DEF rVBK   EQU $FF4F
DEF rBCPS  EQU $FF68
DEF rBCPD  EQU $FF69
DEF rIE    EQU $FFFF

DEF NREC EQU 8
DEF NKIND EQU 5
DEF NTEST EQU 4
; the kinds of error, the rows of wCnt; the first four are the tests
DEF K_PUSH EQU 0
DEF K_CALL EQU 1
DEF K_INT EQU 2
DEF K_DMA EQU 3
DEF K_CRASH EQU 4

DEF WSTACK EQU $DFF0        ; the stack between tests
DEF STACKTOP EQU $B000      ; the stack in a test: save RAM
DEF sOam EQU $AF00          ; the sprite table, under the stack
DEF sBank EQU $A800
DEF sVar EQU $A801
DEF sTick EQU $A802

SECTION "dma", HRAM[$FF80]
hDMA:      ds 10

SECTION "vars", HRAM
hCgb:      db
hPass:     dw
hCol:      db
hTest:     db
hMap:      db
hKind:     db
hNRec:     db
hRow:      db
hCnt:      dw
hTick:     db
hSeed:     db
hSp:       dw
hAddr:     dw
hExp:      dw
hGot:      dw

SECTION "wram", WRAM0[$C000]
wLine:     ds 20
SECTION "wcnt", WRAM0[$C020]
wCnt:      ds NKIND * 2     ; per kind, per column, up to $FF
SECTION "wrec", WRAM0[$C040]
wRec:      ds NREC * 8      ; kind, column, address, expected, read

; an unused byte of the ROM is $FF: a jump to nowhere lands here
SECTION "rst38", ROM0[$0038]
    jp Crash

SECTION "timer", ROM0[$0050]
    jp TimerInt

SECTION "entry", ROM0[$0100]
    nop
    jp Start
    ds $150 - @, 0

SECTION "main", ROM0[$0150]
Start:
    di
    ld sp, WSTACK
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
    ld hl, DmaCode
    ld de, hDMA
    ld b, DmaCodeEnd - DmaCode
.cp ld a, [hli]
    ld [de], a
    inc e
    dec b
    jr nz, .cp
    ld hl, wCnt
    ld bc, NKIND * 2
    call Clear
    ld hl, wRec
    ld bc, NREC * 8
    call Clear
    ld hl, TxtTitle
    xor a
    call PutText
    ld hl, TxtHead
    ld a, 1
    call PutText
    ld hl, TxtRec
    ld a, 8
    call PutText
    call Draw

Pass:
    xor a
NextCol:
    ldh [hCol], a
    or a
    jr z, .go
    ldh a, [hCgb]       ; double speed needs a Game Boy Color
    or a
    jr z, EndPass
.go
    call SetSpeed
    xor a
NextTest:
    ldh [hTest], a
    ldh [hKind], a
    call Progress
    ld a, $0A
    ld [$0000], a       ; save RAM on
    ld a, 1
    ld [$2100], a
    ldh a, [hTest]
    or a
    jp z, TestPush
    dec a
    jp z, TestCall
    dec a
    jp z, TestInt
    jp TestDma

; Where a test ends, and where Crash comes back to.
AfterTest:
    di
    ld sp, WSTACK
    xor a
    ldh [rTAC], a
    ldh [rIE], a
    ldh [rIF], a
    call Draw
    ldh a, [hTest]
    inc a
    cp NTEST
    jr nz, NextTest
    ldh a, [hCol]
    inc a
    cp 2
    jr nz, NextCol
EndPass:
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

; A jump to nowhere: counted against the test that was running.
Crash:
    di
    ld sp, WSTACK
    xor a
    ldh [hAddr], a
    ldh [hExp], a
    ldh [hExp + 1], a
    ldh [hGot], a
    ldh [hGot + 1], a
    ldh a, [hTest]
    ldh [hAddr + 1], a
    ld a, K_CRASH
    ldh [hKind], a
    call Record
    jp AfterTest

; Single speed for column 0, double for column 1.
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

; ---- the tests. They are jumped to and end at AfterTest: the stack is in
; save RAM while they run.

; An error: hAddr, hExp and hGot are set. Counts it from the work RAM
; stack, comes back to the save RAM one and goes on at \1. Keeps bc, de.
MACRO REC
    di
    ld hl, sp + 0
    ld a, h
    ldh [hSp], a
    ld a, l
    ldh [hSp + 1], a
    ld sp, WSTACK
    call Record
    ldh a, [hSp]
    ld h, a
    ldh a, [hSp + 1]
    ld l, a
    ld sp, hl
    ldh a, [hTest]
    cp K_INT
    jr nz, .x\@
    ei
.x\@
    jp \1
ENDM

; hGot = hl, hExp = \1 \2, hAddr = the stack pointer
MACRO GOTHL
    ld a, h
    ldh [hGot], a
    ld a, l
    ldh [hGot + 1], a
    ld a, \1
    ldh [hExp], a
    ld a, \2
    ldh [hExp + 1], a
    ld hl, sp + 0
    ld a, h
    ldh [hAddr], a
    ld a, l
    ldh [hAddr + 1], a
ENDM

; In the build made to fail: changes l on one turn of the loop.
MACRO FAULTL
IF DEF(FAULT)
    ldh a, [hCnt]
    cp $77
    jr nz, .nf\@
    ldh a, [hCnt + 1]
    cp $20
    jr nz, .nf\@
    inc l
.nf\@
ENDC
ENDM

; Two words pushed and popped, each a new value, $8000 times.
MACRO PUSHLOOP
    xor a
    ldh [hCnt], a
    ld a, $80
    ldh [hCnt + 1], a
    ld bc, $1234
.l  ld a, b
    cpl
    ld d, a
    ld a, c
    cpl
    ld e, a
    push bc
    push de
    pop hl
    FAULTL
    ld a, h
    cp d
    jr nz, .bad1
    ld a, l
    cp e
    jr nz, .bad1
.r1 pop hl
    ld a, h
    cp b
    jr nz, .bad2
    ld a, l
    cp c
    jr nz, .bad2
.r2 ld a, c
    add $3B
    ld c, a
    ld a, b
    adc $C5
    ld b, a
    ld hl, hCnt
    dec [hl]
    jr nz, .l
    inc hl
    dec [hl]
    jr nz, .l
    jr .end
.bad1
    GOTHL d, e
    REC .r1
.bad2
    GOTHL b, c
    REC .r2
.end
ENDM

TestPush:
    ld sp, STACKTOP
    PUSHLOOP
    jp AfterTest

; The same with the timer interrupt every 116 cycles. Its handler counts in
; save RAM and in high RAM; the two counts are compared at the end.
TestInt:
    ld sp, STACKTOP
    xor a
    ld [sTick], a
    ldh [hTick], a
    ldh [rIF], a
    ld a, $E3
    ldh [rTMA], a
    ldh [rTIMA], a
    ld a, $05
    ldh [rTAC], a
    ld a, $04
    ldh [rIE], a
    ei
    PUSHLOOP
    di
    ld a, [sTick]
    ld l, a
    ld h, 0
    ldh a, [hTick]
IF DEF(FAULT)
    inc a
ENDC
    cp l
    jp z, AfterTest
    ld c, a
    GOTHL 0, c
    REC AfterTest

TimerInt:
    push af
    push hl
    ld hl, sTick
    inc [hl]
    ld hl, hTick
    inc [hl]
    pop hl
    pop af
    reti

; A call into bank 1 the way a game does it: the bank it came from is read
; from save RAM and pushed, the bank register written, and after the call
; popped and written back. The routine called pushes, counts in save RAM,
; calls again and returns.
TestCall:
    ld sp, STACKTOP
    xor a
    ld [sVar], a
    ldh [hCnt], a
    ld a, $40
    ldh [hCnt + 1], a
    ld c, $5A
.l  ld a, c
    cpl
    ld d, a
    ld e, c
    ld a, c
    ld [sBank], a
    ld a, [sBank]
    push af
    ld a, 1
    ld [sBank], a
    ld [$2100], a
    call BankedSub
    pop af
    ld [sBank], a
    ld l, a
    ld h, 0
    ld a, 1
    ld [$2100], a
    FAULTL
    ld a, l
    cp c
    jr nz, .bada
.ra ld a, d
    cpl
    cp e
    jp nz, .badd
    cp c
    jp nz, .badd
.rd ld a, c
    add $1D
    ld c, a
    ld hl, hCnt
    dec [hl]
    jr nz, .l
    inc hl
    dec [hl]
    jr nz, .l
    ld a, [sVar]        ; $4000 counts: 0 again
    or a
    jp z, AfterTest
    ld l, a
    ld h, 1
    GOTHL 1, 0
    REC AfterTest
.bada
    GOTHL 0, c
    REC .ra
.badd
    ld h, d
    ld l, e
    ld a, c
    cpl
    ld b, a
    GOTHL b, c
    REC .rd

Leaf:
    push hl
    pop hl
    ret

; The sprite table copied from save RAM by DMA, the routine in high RAM
; called with the stack in save RAM, and the sprite memory compared, 40
; bytes a VBlank. 16 times, each with new bytes.
MACRO WAITVB
.a\@ ldh a, [rLY]
    cp 143
    jr nz, .a\@
.b\@ ldh a, [rLY]
    cp 144
    jr nz, .b\@
ENDM

TestDma:
    ld sp, STACKTOP
    ld a, 16
    ldh [hCnt], a
    ldh a, [hPass]
    ldh [hSeed], a
.it ld hl, sOam
    ldh a, [hSeed]
.f  ld [hli], a
    add 7
    ld b, a
    ld a, l
    cp $A0
    ld a, b
    jr nz, .f
    ldh a, [hSeed]
    ld c, a
    ld hl, $FE00
    WAITVB
    call hDMA
    jr .q
.vb WAITVB
.q  ld b, 40
.c  ld a, [hl]
IF DEF(FAULT)
    ld d, a
    ld a, l
    cp $33
    ld a, d
    jr nz, .nf
    inc a
.nf
ENDC
    cp c
    jr nz, .bad
.rc ld a, c
    add 7
    ld c, a
    inc l
    dec b
    jr nz, .c
    ld a, l
    cp $A0
    jr nz, .vb
    ldh a, [hSeed]
    add $1D
    ldh [hSeed], a
    ld hl, hCnt
    dec [hl]
    jr nz, .it
IF DEF(FAULT)
    rst $38
ENDC
    jp AfterTest
.bad
    ldh [hGot + 1], a
    xor a
    ldh [hGot], a
    ldh [hExp], a
    ld a, c
    ldh [hExp + 1], a
    ld a, h
    ldh [hAddr], a
    ld a, l
    ldh [hAddr + 1], a
    ld d, h
    ld e, l
    di
    ld hl, sp + 0
    ld a, h
    ldh [hSp], a
    ld a, l
    ldh [hSp + 1], a
    ld sp, WSTACK
    call Record
    ldh a, [hSp]
    ld h, a
    ldh a, [hSp + 1]
    ld l, a
    ld sp, hl
    ld h, d
    ld l, e
    jr .rc

DmaCode:
    ld a, HIGH(sOam)
    ldh [rDMA], a
    ld a, $28
.w  dec a
    jr nz, .w
    ret
DmaCodeEnd:

; ---- counting and the screen, from the work RAM stack

; An error of hKind: hAddr, hExp, hGot. Keeps bc and de.
Record:
    ldh a, [hKind]
    add a
    ld l, a
    ldh a, [hCol]
    add l
    add LOW(wCnt)
    ld l, a
    ld h, HIGH(wCnt)
    inc [hl]
    jr nz, .c
    dec [hl]
.c  ldh a, [hNRec]
    cp NREC
    ret nc
    ld l, a
    inc a
    ldh [hNRec], a
    ld a, l
    add a
    add a
    add a
    add LOW(wRec)
    ld l, a
    ld h, HIGH(wRec)
    ldh a, [hKind]
    ld [hli], a
    ldh a, [hCol]
    ld [hli], a
    ldh a, [hAddr]
    ld [hli], a
    ldh a, [hAddr + 1]
    ld [hli], a
    ldh a, [hExp]
    ld [hli], a
    ldh a, [hExp + 1]
    ld [hli], a
    ldh a, [hGot]
    ld [hli], a
    ldh a, [hGot + 1]
    ld [hl], a
    ret

; The last line: the pass, the column and the test being run.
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
    ld de, wLine + 16
    ldh a, [hTest]
    inc a
    call Hex1
    ld a, 17
    jp PutLine

Blank:
    ld hl, wLine
    ld b, 20
    ld a, ' '
.b  ld [hli], a
    dec b
    jr nz, .b
    ret

; The counts and the errors kept.
Draw:
    xor a
.row
    ldh [hRow], a
    call Blank
    ldh a, [hRow]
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
    add LOW(wCnt)
    ld l, a
    ld h, HIGH(wCnt)
    ld b, 2
.cl inc de
    ld a, [hli]
    call Hex2
    dec b
    jr nz, .cl
    ldh a, [hRow]
    add 2
    call PutLine
    ldh a, [hRow]
    inc a
    cp NKIND
    jr nz, .row
    ; the errors
    xor a
.rec
    ldh [hRow], a
    ld b, a
    ldh a, [hNRec]
    cp b
    ret z
    call Blank
    ldh a, [hRow]
    add a
    add a
    add a
    add LOW(wRec)
    ld l, a
    ld h, HIGH(wRec)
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
    inc de
    ld a, [hli]         ; column
    inc a
    call Hex1
    ld b, 3
.w  inc de
    ld a, [hli]
    call Hex2
    ld a, [hli]
    call Hex2
    dec b
    jr nz, .w
    ldh a, [hRow]
    add 9
    call PutLine
    ldh a, [hRow]
    inc a
    cp NREC
    jr nz, .rec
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

TxtTitle: db "STACK TEST 1.0      "
TxtHead:  db "       1X 2X        "
TxtRec:   db "K C ADDR EXPD READ  "
TxtPass:  db "PASS 0000  C0  T0   "
Labels:   db "PUSH  ", "CALL  ", "INT   ", "DMA   ", "CRASH "
Kinds:    db "PCIDX"
Colors:   db $FF, $7F, $FF, $7F, $00, $00, $00, $00

Font:
INCLUDE "font.inc"
FontEnd:

SECTION "bank1", ROMX[$4000], BANK[1]
BankedSub:
    push bc
    push de
    ld hl, sVar
    inc [hl]
    call Leaf
    pop de
    pop bc
    ret
