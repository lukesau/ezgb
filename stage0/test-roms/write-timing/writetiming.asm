; SPDX-License-Identifier: AGPL-3.0-only
; Copyright (C) Luke Esau.
;
; Write timing test for the EZ Flash Jr (README.md). Needs the measurement
; firmware (stage0/fw7/wr_meas.v), which times the console's writes to the
; save RAM. This ROM writes the save RAM from work RAM and from ROM, in
; single and double speed, and shows the times the firmware measured.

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

; the firmware's control writes: $5A to these save RAM addresses
DEF MEAS_OFF  EQU $BFA0
DEF MEAS_READ EQU $BFA1
DEF MEAS_ARM  EQU $BFA8     ; plus the time to measure, 0-5
DEF MEAS_KEY  EQU $5A

DEF NROW EQU 13
DEF NMODE EQU 6
DEF NREG EQU 4

SECTION "vars", HRAM
hCgb:      db
hPass:     dw
hCol:      db
hRow:      db
hMode:     db
hNoFw:     db
hMap:      db

SECTION "wram", WRAM0[$C000]
wLine:     ds 20
wReg:      ds NREG
wS:        ds NROW * 4      ; a row's four columns together

SECTION "rst38", ROM0[$0038]
    jr @

SECTION "entry", ROM0[$0100]
    nop
    jp Start
    ds $150 - @, 0

SECTION "main", ROM0[$0150]
; per row: the time measured (the firmware's 0-5), the register read (1
; smallest, 2 largest, 3 how many), and how a new reading joins the old
; (0 smallest, 1 largest)
Rows:
    db 0, 1, 0,  0, 2, 1    ; su
    db 1, 1, 0,  1, 2, 1    ; wl
    db 2, 1, 0,  2, 2, 1    ; ah
    db 3, 1, 0,  3, 2, 1    ; ds
    db 4, 1, 0,  4, 2, 1    ; dh
    db 5, 3, 1,  5, 2, 1    ; aw
    db 1, 3, 0              ; writes seen
Labels:
    db "SU MIN", "SU MAX", "WL MIN", "WL MAX", "AH MIN", "AH MAX"
    db "DS MIN", "DS MAX", "DH MIN", "DH MAX", "AW N  ", "AW MAX"
    db "WR N  "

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
    ; smallest so far $FF, the rest 0
    ld hl, wS
    ld de, Rows + 2
    ld c, NROW
.ini
    ld a, [de]
    inc de
    inc de
    inc de
    or a
    ld a, 0
    jr nz, .iv
    dec a
.iv ld b, 4
.i4 ld [hli], a
    dec b
    jr nz, .i4
    dec c
    jr nz, .ini
    xor a
    ldh [hNoFw], a
    ld a, $0A
    ld [$0000], a       ; save RAM on
    xor a
    ld [$3000], a
    ld [$4000], a
    inc a
    ld [$2000], a
    ld hl, TxtTitle
    xor a
    call PutText
    ld hl, TxtHead
    ld a, 1
    call PutText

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
    xor a
.mode
    ldh [hMode], a
    ld l, a
    ld h, HIGH(MEAS_ARM)
    ld a, l
    add LOW(MEAS_ARM)
    ld l, a
    ld [hl], MEAS_KEY
    ; columns 0 and 1 change every byte (the complement first), 2 and 3
    ; write the pattern over itself
    ldh a, [hCol]
    cp 2
    ld a, $2F           ; cpl
    jr c, .chg
    xor a               ; nop
.chg
    ld [RamRun.cpl], a
    call RamRun
IF DEF(FAKE)
    ld hl, Fake
ELSE
    ld hl, $A000
ENDC
    ld de, wReg
    ld b, NREG
.rd ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .rd
    ld a, MEAS_KEY
    ld [MEAS_OFF], a
    ld a, [wReg]
    cp $A5
    jr z, .fw
    ld a, 1
    ldh [hNoFw], a
    jr .next
.fw call Merge
    ldh a, [hMode]
    inc a
    cp NMODE
    jr nz, .mode
.next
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

; wReg into column hCol of the rows of the time just measured.
Merge:
    ld hl, Rows
    xor a
.row
    ldh [hRow], a
    ld a, [hli]         ; the row's time
    ld b, a
    ldh a, [hMode]
    cp b
    jr z, .mine
    inc hl
    inc hl
    jr .nx
.mine
    ld a, [hli]         ; the register
    ld e, a
    ld d, 0
    push hl
    ld hl, wReg
    add hl, de
    ld b, [hl]          ; the new reading
    ldh a, [hRow]
    add a
    add a
    ld e, a
    ldh a, [hCol]
    add e
    ld e, a
    ld hl, wS
    add hl, de
    ld c, [hl]          ; the old one
    ld d, h
    ld e, l
    pop hl
    ld a, [hli]         ; how they join
    or a
    ld a, b
    jr nz, .max
    cp c
    jr c, .set
    ld a, c
    jr .set
.max
    cp c
    jr nc, .set
    ld a, c
.set
    ld [de], a
.nx ldh a, [hRow]
    inc a
    cp NROW
    jr nz, .row
    ret

; The rows and the last line.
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
    ld hl, wS
    add hl, bc
    ld b, 0             ; the column
.cl ld a, ' '
    ld [de], a
    inc de
    bit 0, b
    jr z, .hx
    ldh a, [hCgb]
    or a
    jr nz, .hx
    ld a, '-'
    ld [de], a
    inc de
    ld [de], a
    inc de
    inc hl
    jr .nx
.hx ld a, [hli]
    call Hex2
.nx inc b
    ld a, b
    cp 4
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
    cp NROW
    jr nz, .row
    ld hl, TxtOk
    ldh a, [hNoFw]
    or a
    jr z, .t
    ld hl, TxtNoFw
.t  ld de, wLine
    ld b, 20
.c  ld a, [hli]
    ld [de], a
    inc de
    dec b
    jr nz, .c
    ldh a, [hNoFw]
    or a
    jr nz, .p
    ld de, wLine + 5
    ldh a, [hPass + 1]
    call Hex2
    ldh a, [hPass]
    call Hex2
.p  ld a, 17
    jp PutLine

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


TxtTitle: db "WRITE TIMING 1.1    "
TxtHead:  db "       C1 C2 S1 S2  "
TxtOk:    db "PASS 0000           "
TxtNoFw:  db "NO TIMING FIRMWARE  "
Colors:   db $FF, $7F, $FF, $7F, $00, $00, $00, $00
IF DEF(FAKE)
Fake:     db $A5, $0A, $14, $FF
ENDC

Font:
INCLUDE "font.inc"
FontEnd:

; ---- the writes, run from work RAM: the whole first half of the save RAM
; twice. At .cpl a cpl makes the first time the complement of the pattern,
; so that every write changes its byte; a nop makes both times the pattern,
; so that none does.

SECTION "ramcode", ROM0
RamCode:
LOAD "ramcode run", WRAM0[$C800]
RamCodeRun:
RamRun:
    ld hl, $A000
.b
    ld a, h
    rlca
    xor l
.cpl
    cpl
    ld [hl], a
    inc hl
    ld a, h
    cp $C0
    jr nz, .b
    ld hl, $A000
.a
    ld a, h
    rlca
    xor l
    ld [hl], a
    inc hl
    ld a, h
    cp $C0
    jr nz, .a
    ld a, MEAS_KEY          ; readout, from the same place as the writes
    ld [MEAS_READ], a
    ret
ENDL
RamCodeEnd:
