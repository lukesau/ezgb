; SPDX-License-Identifier: AGPL-3.0-only
; Copyright (C) Luke Esau.
;
; Page switch test for the EZ Flash Jr (README.md). An MBC5 game with
; 32 KB of save RAM whose code, in several ROM banks, reads and writes the
; save RAM right after an instruction fetched from ROM, in single and in
; double speed, and counts what goes wrong.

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

DEF NBANKS EQU 6
DEF ROW_1X EQU 2
DEF ROW_2X EQU 10
DEF ROW_RAM EQU 8
DEF LOGMAX EQU 16
DEF LOGREC EQU 9        ; kind, speed, bank, address, expected, three reads

; columns of a row
DEF C_RD EQU 0          ; read from ROM code, written from RAM code
DEF C_WR EQU 1          ; written from ROM code, read from RAM code
DEF C_FE EQU 2          ; the instruction after a save RAM access came from another bank
DEF C_CO EQU 3          ; a write from ROM code changed the other half of the save RAM

SECTION "vars", HRAM
hCgb:      db
hPass:     dw
hErr:      dw           ; mismatches of the verify that just ran
hSpeed:    db           ; 0 single, 1 double
hIdx:      db           ; index into Banks
hBank:     db
hR:        db           ; the RAM bank under test, 0 or 2
hFail:     db
hKind:     db
hDrawn:    db           ; records of the log that are on the screen
hMap:      db           ; high byte of the tile map PutLine writes
hTmp:      dw

SECTION "wram", WRAM0[$C000]
wLine:     ds 20
wAcc:      ds 2 * NBANKS * 4 * 2
wRam:      ds 2 * 2     ; errors with no ROM code involved, per speed
wLogN:     db
wLogPtr:   dw
wLog:      ds LOGMAX * LOGREC

SECTION "rst38", ROM0[$0038]
    jr @                ; $FF fetched as an instruction: stop here

SECTION "entry", ROM0[$0100]
    nop
    jp Start
    ds $150 - @, 0

SECTION "main", ROM0[$0150]
Banks:
    db 1, 3, 5, 9, 17, 31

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
    ld hl, wAcc
    ld bc, 2 * NBANKS * 4 * 2 + 4 + 1
    call Clear
    ld a, LOW(wLog)
    ld [wLogPtr], a
    ld a, HIGH(wLog)
    ld [wLogPtr + 1], a
    ld a, $0A
    ld [$0000], a       ; save RAM on
    xor a
    ld [$3000], a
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
    ld hl, TxtHead1
    ld a, ROW_1X - 1
    call PutText
    ld hl, TxtHead2
    ld a, ROW_2X - 1
    call PutText
    ldh a, [hCgb]
    or a
    jr nz, Pass
    ld hl, TxtNoGbc
    ld a, ROW_2X
    call PutText

Pass:
    xor a
    ldh [hSpeed], a
.speed
    call SetSpeed
    xor a
    ldh [hIdx], a
.bank
    ldh a, [hIdx]
    ld e, a
    ld d, 0
    ld hl, Banks
    add hl, de
    ld a, [hl]
    ldh [hBank], a
    ld a, '*'
    call PutRow          ; the row being run
    xor a
    ldh [hR], a
    call Combo
    call Poll
    ld a, 2
    ldh [hR], a
    call Combo
    call Poll
    ld a, ' '
    call PutRow
    ldh a, [hIdx]
    inc a
    ldh [hIdx], a
    cp NBANKS
    jr nz, .bank
    ldh a, [hCgb]
    or a
    jr z, .done
    ldh a, [hSpeed]
    inc a
    ldh [hSpeed], a
    cp 2
    jr nz, .speed
.done
    xor a
    ldh [hSpeed], a
    call SetSpeed
    ld hl, hPass
    inc [hl]
    jr nz, .nc
    inc hl
    inc [hl]
.nc call PutFoot
    jp Pass

; One ROM bank against one half of the save RAM (hR, and hR ^ 2 the other).
Combo:
    ; read: pattern A written from RAM code, read back from RAM code as a
    ; reference, then from the ROM bank
    ldh a, [hR]
    ld [$4000], a
    call RamFillA
    ld a, 'A'
    call RamCheck
    ld a, 'R'
    ldh [hKind], a
    call ClrErr
    ldh a, [hBank]
    ld [$2000], a
    ld bc, 0
    ld de, 0
    call RomVerifyA
    call AddStale
    ld a, C_RD
    call AddErr
    ; write: pattern A in the other half, then pattern B from the ROM bank
    ldh a, [hR]
    xor 2
    ld [$4000], a
    call RamFillA
    ld a, 'B'
    call RamCheck
    ldh a, [hR]
    ld [$4000], a
    ldh a, [hBank]
    ld [$2000], a
    ld bc, 0
    ld de, 0
    call RomFillB
    call AddStale
    ld a, 'W'
    ldh [hKind], a
    call ClrErr
    call RamVerifyB
    ld a, C_WR
    call AddErr
    ; and the other half must still hold pattern A
    ldh a, [hR]
    xor 2
    ld [$4000], a
    ld a, 'C'
    ldh [hKind], a
    call ClrErr
    call RamVerifyA
    ld a, C_CO
    jp AddErr

; Verify pattern A from RAM code, as kind a, into the RAM only counter.
RamCheck:
    ldh [hKind], a
    call ClrErr
    call RamVerifyA
    ld hl, wRam
    ldh a, [hSpeed]
    add a
    ld e, a
    ld d, 0
    add hl, de
    jr AddErrAt

; The save RAM read from ROM code, for Mismatch.
RomRead:
    ld a, [hl]
    ret

ClrErr:
    xor a
    ldh [hErr], a
    ldh [hErr + 1], a
    ret

; hl = this row's counter for column a
AccPtr:
    add a
    ld e, a
    ldh a, [hSpeed]
    or a
    ld a, 0
    jr z, .s
    ld a, NBANKS
.s  ld d, a
    ldh a, [hIdx]
    add d
    add a
    add a
    add a
    add e
    ld e, a
    ld d, 0
    ld hl, wAcc
    add hl, de
    ret

; Add hErr to column a, up to $FFF.
AddErr:
    call AccPtr
AddErrAt:
    ldh a, [hErr]
    ld e, a
    ldh a, [hErr + 1]
    ld d, a
    or e
    ret z
    ld a, 1
    ldh [hFail], a
AddDE:
    ld a, [hl]
    add e
    ld e, a
    inc hl
    ld a, [hl]
    adc d
    ld d, a
    cp $10
    jr c, .ok
    ld de, $0FFF
.ok ld [hl], d
    dec hl
    ld [hl], e
    ret

; After a ROM routine: de counts the fetches that came from bank 1, bc those
; from bank 3. With the page left at the save RAM's, a fetch reads bank 1 for
; RAM bank 0 and bank 3 for RAM bank 2. A bank that is its own source has no
; page change and is not counted.
AddStale:
    ldh a, [hR]
    or a
    ldh a, [hBank]
    jr z, .r0
    cp 3
    ret z
    ld d, b
    ld e, c
    jr .add
.r0 cp 1
    ret z
.add
    ld a, d
    or e
    ret z
    ld a, 1
    ldh [hFail], a
    push de
    ld a, C_FE
    call AccPtr
    pop de
    jr AddDE

; Single or double speed, as hSpeed says.
SetSpeed:
    ldh a, [hCgb]
    or a
    ret z
    ldh a, [rKEY1]
    rlca
    and 1
    ld b, a
    ldh a, [hSpeed]
    cp b
    ret z
    ld a, $30
    ldh [rP1], a
    ld a, 1
    ldh [rKEY1], a
    stop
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

; This bank's row, with the character a in the last column.
PutRow:
    ld [wLine + 19], a
    xor a
    call AccPtr
    ld de, wLine
    ldh a, [hBank]
    call Hex2
    ld b, 4
.col
    ld a, ' '
    ld [de], a
    inc de
    ld a, [hli]
    ld c, a
    ld a, [hli]
    call Hex1
    ld a, c
    call Hex2
    dec b
    jr nz, .col
    ld a, ' '
    ld [de], a
    ldh a, [hSpeed]
    or a
    ld b, ROW_1X
    jr z, .r
    ld b, ROW_2X
.r  ldh a, [hIdx]
    add b
    jp PutLine

; "PASS 0003  ALL OK" and the first error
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
    ld a, 16
    jp PutLine

; "RAM  1X 000  2X 000": errors of the checks that run no ROM code
PutRam:
    ld hl, TxtRam
    ld de, wLine
    ld b, 20
.c  ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .c
    ld hl, wRam
    ld de, wLine + 8
    call .num
    ld de, wLine + 16
    call .num
    ld a, ROW_RAM
    jp PutLine
.num
    ld a, [hli]
    ld c, a
    ld a, [hli]
    call Hex1
    ld a, c
    jp Hex2

; Between tests: the RAM row, new records of the log, and the log's screen
; while a button is held.
Poll:
    call PutRam
.more
    ldh a, [hDrawn]
    ld b, a
    ld a, [wLogN]
    cp b
    jr z, .keys
    call PutRec
    ldh a, [hDrawn]
    inc a
    ldh [hDrawn], a
    jr .more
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

; Record hDrawn of the log as "C1 11 B048 29 FFFFFF": kind, speed, bank,
; address, expected, then the byte as read in the loop, again from RAM code
; and again from ROM code. To its row of the log's screen, and the first
; one to the bottom of the main screen too.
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
    ld [de], a
    inc de
    ld a, [hli]
    add '1'
    ld [de], a
    inc de
    ld b, 3
    call .sp
    ld a, [hli]
    call Hex2
    ld a, [hli]
    call Hex2
    ld b, 1
    call .sp
    ld a, ' '
    ld [de], a
    inc de
    ld b, 3
.rd ld a, [hli]
    call Hex2
    dec b
    jr nz, .rd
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
    ld a, 17
    jp PutLine
; a space and a byte, b times: bank; then (b = 1) expected
.sp ld a, ' '
    ld [de], a
    inc de
    ld a, [hli]
    call Hex2
    dec b
    ret z
    dec b
    ret z
    ; b was 3: the bank is done, the address follows after a space
    ld a, ' '
    ld [de], a
    inc de
    ret

TxtTitle: db "PAGE SWITCH TEST 1.1"
TxtHead1: db "1X  RD  WR  FE  CO  "
TxtHead2: db "2X  RD  WR  FE  CO  "
TxtRam:   db "RAM  1X 000  2X 000 "
TxtLog:   db "KS BK ADDR EX READS "
TxtNoGbc: db "   NEEDS A GBC      "
TxtOk:    db "PASS 0000  ALL OK   "
TxtFail:  db "PASS 0000  FAILED   "
Colors:   db $FF, $7F, $FF, $7F, $00, $00, $00, $00

Font:
INCLUDE "font.inc"
FontEnd:

; ---- the test loops
;
; The pattern of a byte is (h rotated left) xor l, complemented for B.
; \1 a suffix for the labels
; \2 the instruction after each save RAM access: nop, or the counter of a
;    bank that other banks' fetches can land in (inc de in bank 1, inc bc
;    in bank 3)
; \3 \4 the pattern's last step in the fill and in the verify (nop or cpl)
MACRO FILL
Fill\1:
    ld hl, $A000
.loop
    ld a, h
    rlca
    xor l
    \3
    ld [hl], a
    \2
    inc hl
    ld a, h
    cp $C0
    jr nz, .loop
    ret
ENDM

MACRO VERIFY
Verify\1:
    ld hl, $A000
.loop
    ld a, h
    rlca
    xor l
    \4
    xor [hl]
    \2
    call nz, Mismatch
    inc hl
    ld a, h
    cp $C0
    jr nz, .loop
    ret
ENDM

; The same code in each test bank, behind a table so the entries are at one
; address in all of them.
MACRO TESTBANK
SECTION "test\1", ROMX[$4000], BANK[\1]
    jp FillA\1
    jp FillB\1
    jp VerifyA\1
    jp VerifyB\1
    FILL A\1, \2, nop, nop
    FILL B\1, \2, \3, cpl
    VERIFY A\1, \2, nop, \4
    VERIFY B\1, \2, cpl, cpl
ENDM

DEF RomFillA   EQU $4000
DEF RomFillB   EQU $4003
DEF RomVerifyA EQU $4006
DEF RomVerifyB EQU $4009

    TESTBANK 1, inc de, cpl, nop
    TESTBANK 3, inc bc, cpl, nop
IF DEF(FAULT)
    TESTBANK 5, nop, nop, nop       ; writes pattern A for B: WR
    TESTBANK 9, nop, cpl, cpl       ; expects the wrong pattern: RD
    TESTBANK 17, inc de, cpl, nop   ; counts every fetch: FE
SECTION "test31", ROMX[$4000], BANK[31]
    jp FillA31
    jp BadFill                      ; writes the other half too: CO
    jp VerifyA31
    jp VerifyB31
    FILL A31, nop, nop, nop
    FILL B31, nop, cpl, cpl
    VERIFY A31, nop, nop, nop
    VERIFY B31, nop, cpl, cpl
BadFill:
    call FillB31
    ldh a, [hR]
    xor 2
    ld [$4000], a
    call FillB31
    ldh a, [hR]
    ld [$4000], a
    ret
ELSE
    TESTBANK 5, nop, cpl, nop
    TESTBANK 9, nop, cpl, nop
    TESTBANK 17, nop, cpl, nop
    TESTBANK 31, nop, cpl, nop
ENDC

; ---- the RAM code: the same loops run from work RAM, where no fetch
; touches the cart, so the page stays at the save RAM's. Each entry reads
; the save RAM once first and waits, since that read is what changes the
; page.
SECTION "ramcode", ROM0
RamCode:
LOAD "ramcode run", WRAM0[$C800]
RamCodeRun:
RamFillA:
    call Settle
    jp FillAw
RamVerifyA:
    call Settle
    jp VerifyAw
RamVerifyB:
    call Settle
    jp VerifyBw
Settle:
    ld a, [$A000]
    ld b, 16
.l  dec b
    jr nz, .l
    ret
    FILL Aw, nop, nop, nop
    VERIFY Aw, nop, nop, nop
    VERIFY Bw, nop, cpl, cpl
; a = expected xor read, hl = the address. Up to LOGMAX mismatches are
; kept, each with the byte read twice more: here, and from ROM code.
Mismatch:
    push hl
    push bc
    push de
    ld d, a
    ld a, [wLogN]
    cp LOGMAX
    jr nc, .cnt
    inc a
    ld [wLogN], a
    ld a, h
    rlca
    xor l
    ld e, a
    ldh a, [hKind]
    cp 'W'
    jr nz, .pa
    ld a, e
    cpl
    ld e, a
.pa ld a, [wLogPtr]
    ld c, a
    ld a, [wLogPtr + 1]
    ld b, a
    ldh a, [hKind]
    ld [bc], a
    inc bc
    ldh a, [hSpeed]
    ld [bc], a
    inc bc
    ldh a, [hBank]
    ld [bc], a
    inc bc
    ld a, h
    ld [bc], a
    inc bc
    ld a, l
    ld [bc], a
    inc bc
    ld a, e
    ld [bc], a
    inc bc
    xor d
    ld [bc], a
    inc bc
    ld a, [hl]
    ld [bc], a
    inc bc
    call RomRead
    ld [bc], a
    inc bc
    ld a, c
    ld [wLogPtr], a
    ld a, b
    ld [wLogPtr + 1], a
.cnt
    ld hl, hErr
    inc [hl]
    jr nz, .x
    inc hl
    inc [hl]
.x  pop de
    pop bc
    pop hl
    ret
ENDL
RamCodeEnd:
