; SPDX-License-Identifier: AGPL-3.0-only
; Copyright (C) Luke Esau.
;
; MBC1 test for the EZ Flash Jr (README.md), for issue 22. A color patch of
; an old game keeps the MBC1 header, grows to 1 MB, runs at double speed
; with its stack in the cart's save RAM, and reaches its new banks by
; writing the upper bank register at $4000-$5FFF right before a call. This
; does the same in all 62 banks and checks what comes back.
; An MBC1 game of 1 MB with 8 KB of save RAM.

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
DEF NKIND EQU 6
IF DEF(MEAS)
DEF NTEST EQU 3
DEF NPAT EQU 8
DEF PAT2 EQU 54             ; counts kept for a pattern in double speed
DEF PAT1 EQU 22             ; and in single speed
ELIF DEF(CAUSE)
DEF NTEST EQU 6
ELIF DEF(ROMCHECK)
DEF NTEST EQU 2
ELSE
DEF NTEST EQU 5
ENDC
; the kinds of error, the rows of wCnt; all but the last are the tests
DEF K_READ EQU 0
DEF K_BANK EQU 1
DEF K_HI EQU 2
DEF K_INT EQU 3
DEF K_PLAIN EQU 4
IF DEF(CAUSE)
DEF K_CRASH EQU 6            ; no row of its own there: only a line of the list
ELSE
DEF K_CRASH EQU 5
ENDC
; what was wrong, the high byte of ADDR; the low byte is the bank
DEF E_CODE EQU 1            ; the routine that ran was another bank's
DEF E_DATA EQU 2            ; the byte read in the bank was another bank's
DEF E_PUSH EQU 3            ; a push and pop in the bank did not match
DEF E_REGS EQU 4            ; the registers kept on the stack came back wrong
DEF E_COUNT EQU 5           ; the count kept in save RAM is off
DEF E_BACK EQU 6            ; with the upper bank 0 again, the low bank's byte
DEF E_RD1 EQU 7             ; four reads with the upper bank 1: EXPD and READ hold them
DEF E_RD0 EQU 8             ; four reads with the upper bank 0 again
DEF K_ROM EQU 1             ; the ROM check: a byte of a bank is not what was loaded
DEF K_SUM EQU 2             ; the ROM check: bank 0's sum changed
DEF FARSUB EQU $4000           ; the routine, the same place in every bank
DEF FARSUB2 EQU $4060          ; the short routine: no stack, no save RAM
DEF BANKID EQU $4080        ; the bank's number, in every bank

DEF WSTACK EQU $DFF0        ; the stack between tests
DEF STACKTOP EQU $B000      ; the stack in a test: save RAM
DEF WSTACK2 EQU $D800       ; the stack in the WRAM and PLAIN tests
DEF sOam EQU $AF00          ; the sprite table, under the stack
DEF sBank EQU $A800
DEF sVar EQU $A801
DEF sTick EQU $A802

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
hT1:       db
hT2:       db
hT3:       db
hT4:       db
IF DEF(ROMCHECK)
hSum:      dw
hSumOk:    db
hQuiet:    db              ; not 0: Record counts and lists nothing
hVn:       db              ; wrong bytes listed in this bank
hKN:       db              ; entries of wKnown
IF DEF(CAUSE)
hTot:      dw              ; wrong bytes in this check, low byte first
hPrev:     dw              ; and in the check before
hC0:       db              ; the row's count before this check
ENDC
IF DEF(MEAS)
hPat:      db
hSig:      db
hMode:     db
hDst:      dw
hNoFw:     db              ; 1: the firmware does not answer, 2: its check failed
hPage:     db
ENDC
ENDC

SECTION "wram", WRAM0[$C000]
wLine:     ds 20
SECTION "wcnt", WRAM0[$C020]
wCnt:      ds NKIND * 2     ; per kind, per column, up to $FF
IF DEF(CAUSE)
SECTION "wknown", WRAM0[$C100]
wKnown:    ds 255 * 3       ; the wrong bytes already counted: bank, address
ENDC
IF DEF(MEAS)
SECTION "wmeas", WRAM0[$C400]
wM:        ds NPAT * PAT2   ; double speed: per pattern, the counts
wM1:       ds NPAT * PAT1   ; single speed
ENDC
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
IF DEF(ROMCHECK)
    ldh [hSumOk], a
    ldh [hQuiet], a
ENDC
IF DEF(CAUSE)
    ldh [hKN], a
    ldh [hPrev], a
    ldh [hPrev + 1], a
ENDC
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
IF DEF(MEAS)
    call MeasPhase
ENDC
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
    xor a
    ld [$4100], a
IF DEF(REGTEST)
    jp TestReg
ENDC
IF DEF(CAUSE)
    jp TestCause
ENDC
IF DEF(ROMCHECK)
    ldh a, [hTest]
    or a
    jp z, TestRead
    jp TestVerify
ENDC
    ldh a, [hTest]
    or a
    jp z, TestRead
    dec a
    jp z, TestBank
    dec a
    jp z, TestHi
    dec a
    jp z, TestInt
    jp TestPlain

; Where a test ends, and where Crash comes back to.
AfterTest:
    di
    ld sp, WSTACK
    xor a
    ld [$4100], a
    ldh [rTAC], a
    ldh [rIE], a
    ldh [rIF], a
    inc a
    ld [$2100], a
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
IF DEF(MEAS)
    jp Viewer
ELSE
    jr Pass
ENDC

; A jump to nowhere: counted against the test that was running.
Crash:
    di
    ld sp, WSTACK
    xor a
    ld [$4100], a
    ldh [hAddr], a
    ldh [hExp], a
    ldh [hExp + 1], a
    ldh [hGot], a
    ldh [hGot + 1], a
    ldh a, [hTest]
    ldh [hAddr + 1], a
IF DEF(ROMCHECK)
    xor a
    ldh [hQuiet], a
ENDC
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
; The upper bank register to 1 and back to 0, with the low bank at 3. The
; MBC5 build (the control) has one bank register, so it writes the whole
; bank number there instead: $23 and 3.
MACRO UPPER1
IF DEF(MBC5)
    ld a, $23
    ld [$2100], a
ELSE
    ld a, 1
    ld [$4100], a
ENDC
ENDM
MACRO UPPER0
IF DEF(MBC5)
    ld a, 3
    ld [$2100], a
ELSE
    ld a, 0
    ld [$4100], a
ENDC
ENDM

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

; Error \1 in bank c: expected \2, read the byte at \3; goes on at \4.
MACRO BAD
    ld a, \1
    ldh [hAddr], a
    ld a, c
    ldh [hAddr + 1], a
    xor a
    ldh [hExp], a
    ldh [hGot], a
    ld a, \2
    ldh [hExp + 1], a
    ldh a, [\3]
    ldh [hGot + 1], a
    REC \4
ENDM

; In the build made to fail: changes hT1 on one turn of the loop.
MACRO FAULTT
IF DEF(FAULT)
    ldh a, [hCnt]
    cp $77
    jr nz, .nf\@
    ldh a, [hCnt + 1]
    cp $03
    jr nz, .nf\@
    ld hl, hT1
    inc [hl]
.nf\@
ENDC
ENDM

; What the routine gave back, kept where the checks can read it.
MACRO KEEP
    ldh [hT1], a
    ld a, l
    ldh [hT2], a
    ld a, h
    ldh [hT3], a
ENDM

; Every bank called in turn, $1000 calls. The low bank register and then
; the upper one are written, the routine at $4000 called, and both put
; back. The routine pushes and pops in the bank, counts in save RAM, calls
; bank 0 and gives back its bank's number twice: from its code and from a
; byte it reads.
TestBank:
    ld sp, STACKTOP
    xor a
    ld [sVar], a
    ldh [hCnt], a
    ld a, $10
    ldh [hCnt + 1], a
    ld c, 1
.l  ld a, c
    cpl
    ld d, a
    ld e, c
    ld a, c
    and $1F
    ld [$2100], a
    ld a, c
    rlca
    rlca
    rlca
    and 1
IF DEF(MBC5)
    ld a, c
    ld [$2100], a
ELSE
    ld [$4100], a
ENDC
    call FARSUB
    KEEP
    xor a
    ld [$4100], a
    inc a
    ld [$2100], a
    FAULTT
    ldh a, [hT1]
    cp c
    jp nz, .bcode
.r1 ldh a, [hT2]
    cp c
    jp nz, .bdata
.r2 ldh a, [hT3]
    or a
    jp nz, .bpush
.r3 ld a, d
    cpl
    cp e
    jp nz, .bregs
    cp c
    jp nz, .bregs
.r4 inc c
    ld a, c
    cp $20              ; MBC1 has no bank $20: it would be $21
    jr nz, .n1
    inc c
.n1 ld a, c
    cp $40
    jr nz, .n2
    ld c, 1
.n2 ld hl, hCnt
    dec [hl]
    jp nz, .l
    inc hl
    dec [hl]
    jp nz, .l
    ld c, 0
    ld a, [sVar]        ; $1000 counts: 0 again
    ldh [hT1], a
    or a
    jp z, AfterTest
    BAD E_COUNT, 0, hT1, AfterTest
.bcode
    BAD E_CODE, c, hT1, .r1
.bdata
    BAD E_DATA, c, hT2, .r2
.bpush
    BAD E_PUSH, 0, hT3, .r3
.bregs
    ld a, e
    ldh [hT3], a
    BAD E_REGS, c, hT3, .r4

; The upper bank register alone, the way the patched game's rst $00 does
; it: the low bank stays 3, the upper one is set for the call and cleared
; after it. \1 times $100 calls. Bank $23 has to answer, and bank 3 has to
; be back afterwards. \2 is the routine called.
MACRO HILOOP
    xor a
    ld [sVar], a
    ldh [hCnt], a
    ld a, \1
    ldh [hCnt + 1], a
    ld a, 3
    ld [$2100], a
    ld c, $23
.l  ld a, c
    cpl
    ld d, a
    ld e, c
    push af
    UPPER1
    call \2
    KEEP
    UPPER0
    pop af
    ld a, [BANKID]      ; bank 3 again
    ldh [hT4], a
    FAULTT
    ldh a, [hT1]
    cp c
    jp nz, .bcode
.r1 ldh a, [hT2]
    cp c
    jp nz, .bdata
.r2 ldh a, [hT3]
    or a
    jp nz, .bpush
.r3 ld a, d
    cpl
    cp e
    jp nz, .bregs
    cp c
    jp nz, .bregs
.r4 ldh a, [hT4]
    cp 3
    jp nz, .bback
.r5 ld hl, hCnt
    dec [hl]
    jp nz, .l
    inc hl
    dec [hl]
    jp nz, .l
    jp .end
.bcode
    BAD E_CODE, c, hT1, .r1
.bdata
    BAD E_DATA, c, hT2, .r2
.bpush
    BAD E_PUSH, 0, hT3, .r3
.bregs
    ld a, e
    ldh [hT3], a
    BAD E_REGS, c, hT3, .r4
.bback
    BAD E_BACK, 3, hT4, .r5
.end
ENDM

TestHi:
    ld sp, STACKTOP
    HILOOP $20, FARSUB
IF DEF(FAULT)
    rst $38
ENDC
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
    HILOOP $10, FARSUB
    di
    ld c, $23
    ld a, [sTick]
    ldh [hT1], a
    ld b, a
    ldh a, [hTick]
IF DEF(FAULT)
    inc a
ENDC
    cp b
    jp z, AfterTest
    ld b, a
    BAD E_COUNT, b, hT1, AfterTest

; Four reads of the bank's number in a row, from bank 0's code, with nothing
; between them and the upper bank write: first with the upper register 1,
; then with it 0 again. $2000 turns. All four reads of a wrong turn are kept,
; in EXPD and READ, so the list shows whether the first read differs from
; the ones after it.
MACRO RD4
    ld a, [BANKID]
    ldh [hExp], a
    ld a, [BANKID]
    ldh [hExp + 1], a
    ld a, [BANKID]
    ldh [hGot], a
    ld a, [BANKID]
    ldh [hGot + 1], a
ENDM
; z if all four are c
MACRO CMP4
    ldh a, [hExp]
    cp c
    jr nz, .n\@
    ldh a, [hExp + 1]
    cp c
    jr nz, .n\@
    ldh a, [hGot]
    cp c
    jr nz, .n\@
    ldh a, [hGot + 1]
    cp c
.n\@
ENDM
TestRead:
    ld sp, WSTACK2
IF DEF(ROMCHECK)
    ld a, 1                 ; counted, not listed: the list is for the ROM rows
    ldh [hQuiet], a
ENDC
    xor a
    ldh [hCnt], a
    ld a, $20
    ldh [hCnt + 1], a
    ld a, 3
    ld [$2100], a
.l
    UPPER1
    RD4
IF DEF(FAULT)
    ldh a, [hCnt]
    cp $77
    jr nz, .nf
    ldh a, [hCnt + 1]
    cp $03
    jr nz, .nf
    ld a, $21
    ldh [hExp], a
.nf
ENDC
    ld c, $23
    CMP4
    jr z, .r1
    ld a, E_RD1
    ldh [hAddr], a
    ld a, c
    ldh [hAddr + 1], a
    REC .r1
.r1
    UPPER0
    RD4
    ld c, 3
    CMP4
    jr z, .r2
    ld a, E_RD0
    ldh [hAddr], a
    ld a, c
    ldh [hAddr + 1], a
    REC .r2
.r2 ld hl, hCnt
    dec [hl]
    jp nz, .l
    inc hl
    dec [hl]
    jp nz, .l
    jp AfterTest

; The HI test with the stack in work RAM and a short routine, which reads
; its bank's number and comes back: between the upper bank write and the read nothing is written to the
; cart but the return address, and that goes to work RAM.
TestPlain:
    ld sp, WSTACK2
    HILOOP $20, FARSUB2
    jp AfterTest

IF DEF(ROMCHECK)
; The ROM check (romcheck.gb): is the game in the cart's memory still what
; was loaded? After the READ test's upper bank writes, every bank from 1 to
; $3F is selected and compared: FARSUB to BANKID against the template, the
; rest against $FF. A wrong byte is listed with its address, the bank and
; the value expected, and two reads of it. Then bank 0 is summed and the sum
; compared with the first one taken.
VRec:                       ; hl the address, c the bank, b the value expected
IF DEF(CAUSE)
    ; a byte found wrong before is not listed again
    push hl
    ld hl, hTot
    inc [hl]
    jr nz, .t
    inc l
    inc [hl]
.t  pop hl
    push de
    push bc
    ld de, wKnown
    ldh a, [hKN]
    or a
    jr z, .new
    ld b, a
.s  push de
    ld a, [de]
    cp c
    jr nz, .no
    inc de
    ld a, [de]
    cp h
    jr nz, .no
    inc de
    ld a, [de]
    cp l
    jr nz, .no
    pop de
    pop bc
    pop de
    ret
.no pop de
    inc de
    inc de
    inc de
    dec b
    jr nz, .s
.new
    ldh a, [hKN]
    cp 255
    jr z, .full
    inc a
    ldh [hKN], a
    ld a, c
    ld [de], a
    inc de
    ld a, h
    ld [de], a
    inc de
    ld a, l
    ld [de], a
.full
    pop bc
    pop de
ENDC
    ld a, h
    ldh [hAddr], a
    ld a, l
    ldh [hAddr + 1], a
    ld a, c
    ldh [hExp], a
    ld a, b
    ldh [hExp + 1], a
    ld a, [hl]
    ldh [hGot], a
    ld a, [hl]
    ldh [hGot + 1], a
    ldh a, [hVn]            ; two lines a bank, the rest only counted
    cp 2
    ld a, 1
    jr nc, .q
    ldh a, [hVn]
    inc a
    ldh [hVn], a
    xor a
.q  ldh [hQuiet], a
    push hl
    REC .x
.x  pop hl
    ret

TestVerify:
    ld sp, WSTACK2
IF DEF(CAUSE)
    xor a
    ldh [hTot], a
    ldh [hTot + 1], a
    ldh a, [hKind]
    add a
    ld l, a
    ldh a, [hCol]
    add l
    add LOW(wCnt)
    ld l, a
    ld h, HIGH(wCnt)
    ld a, [hl]
    ldh [hC0], a
ENDC
    ld c, 1
.bank
    xor a
    ldh [hVn], a
    ld a, c
    and $1F
    ld [$2100], a
    ld a, c
    rlca
    rlca
    rlca
    and 1
    ld [$4100], a
    ld hl, FARSUB
    ld de, Template
.cmp
    ld a, [de]
    cp [hl]
    jr z, .next
    ld a, l
    cp LOW(Template.n1 - Template) + 1
    jr z, .isn
    cp LOW(Template.n2 - Template) + 1
    jr z, .isn
    cp LOW(BANKID)
    jr nz, .bad
.isn
    ld a, [hl]
    cp c
    jr z, .next
    ld b, c
    jr .rec
.bad
    ld a, [de]
    ld b, a
.rec
    call VRec
.next
    inc de
    inc l
    ld a, l
    cp LOW(BANKID) + 1
    jr nz, .cmp
IF DEF(FAULT)
IF DEF(CAUSE)
    ldh a, [hTest]
    cp 2
    jr nz, .fill
ENDC
    ld a, c
    cp 5
    jr c, .fill
    cp 8
    jr nc, .fill
    ld b, $FF
    ld hl, $5123
    call VRec
    inc hl
    ld b, $FF
    call VRec
    inc hl
    ld b, $FF
    call VRec
    ld hl, BANKID + 1
ENDC
.fill
    ld a, [hl]
    inc a
    jr z, .fn
    ld b, $FF
    call VRec
.fn inc hl
    bit 7, h
    jr z, .fill
    inc c
    ld a, c
    cp $20                  ; MBC1 has no bank $20
    jr nz, .nb
    inc c
.nb ld a, c
    cp $40
    jp nz, .bank
IF DEF(CAUSE)
    ; the row's count: what it was, plus the wrong bytes of this check
    ; over those of the check before
    ldh a, [hPrev]
    ld c, a
    ldh a, [hPrev + 1]
    ld b, a
    ldh a, [hTot]
    ldh [hPrev], a
    sub c
    ld e, a
    ldh a, [hTot + 1]
    ldh [hPrev + 1], a
    sbc b
    jr nc, .pos
    xor a
    ld e, a
.pos
    or a
    jr z, .lo
    ld e, $FF
.lo ldh a, [hC0]
    add e
    jr nc, .ok
    ld a, $FF
.ok ld e, a
    ldh a, [hKind]
    add a
    ld l, a
    ldh a, [hCol]
    add l
    add LOW(wCnt)
    ld l, a
    ld h, HIGH(wCnt)
    ld [hl], e
ENDC
    ; bank 0
    ld hl, 0
    ld de, 0
.sum
    ld a, [hli]
    add e
    ld e, a
    jr nc, .nc
    inc d
.nc bit 6, h
    jr z, .sum
    ldh a, [hSumOk]
    or a
    jr nz, .have
    inc a
    ldh [hSumOk], a
    ld a, d
    ldh [hSum], a
    ld a, e
    ldh [hSum + 1], a
    jp AfterTest
.have
    ldh a, [hSum]
    cp d
    jr nz, .sbad
    ldh a, [hSum + 1]
    cp e
    jp z, AfterTest
.sbad
    xor a
    ldh [hQuiet], a
IF DEF(CAUSE)
    ld a, d                 ; counted once: the new sum is the one to keep
    ldh [hT1], a
    ld a, e
    ldh [hT2], a
ELSE
    ld a, K_SUM
    ldh [hKind], a
ENDC
    xor a
    ldh [hAddr], a
    ldh [hAddr + 1], a
    ldh a, [hSum]
    ldh [hExp], a
    ldh a, [hSum + 1]
    ldh [hExp + 1], a
    ld a, d
    ldh [hGot], a
    ld a, e
    ldh [hGot + 1], a
IF DEF(CAUSE)
    ldh a, [hT1]
    ldh [hSum], a
    ldh a, [hT2]
    ldh [hSum + 1], a
ENDC
    REC AfterTest

IF DEF(CAUSE)
MACRO LOOPEND
IF DEF(MEAS)
    jp LoopDone
ELSE
    jp TestVerify
ENDC
ENDM
; The cause test (causetest.gb): which activity changes the game in the
; cart's memory. One kind of activity, then the ROM check; a row counts the
; bytes found wrong that were right at the check before.
TestCause:
IF DEF(MEAS)
; The measurement (meastest.gb) keeps the loops below where cause test 1.3
; has them, since the code's place is part of what they do on the bus.
    jp MeasTest
    ds $0B4F - @, 0
ELSE
    ld sp, WSTACK2
    ld a, 3
    ld [$2100], a
    ld bc, $1000
    ldh a, [hTest]
    or a
    jr z, .w6
    dec a
    jr z, .f0
    dec a
    jr z, .e0
    dec a
    jr z, .h1
    dec a
    jr z, .h0
ENDC
.w4 xor a                   ; W4000: the upper bank at $4000
    ld [$4000], a
    ld [$4000], a
    dec bc
    ld a, b
    or c
    jr nz, .w4
    LOOPEND
.w6 xor a                   ; W61 00: the mode, the value it has
    ld [$6100], a
    ld [$6100], a
    dec bc
    ld a, b
    or c
    jr nz, .w6
    LOOPEND
.f0 ld a, $F0               ; W61 F0: the same with the upper four bits set
    ld [$6100], a
    ld [$6100], a
    dec bc
    ld a, b
    or c
    jr nz, .f0
    LOOPEND
.e0 ld a, $0E               ; W61 0E: the same with bits 1 to 3 set
    ld [$6100], a
    ld [$6100], a
    dec bc
    ld a, b
    or c
    jr nz, .e0
    LOOPEND
.h1 ld hl, $6100            ; HL6100: 0 through hl, so the byte on the bus
    jr .hl                  ; before the write is the opcode and not $61
.h0 ld hl, $6000            ; HL6000: the same at $6000
.hl xor a
    ld [hl], a
    ld [hl], a
    dec bc
    ld a, b
    or c
    jr nz, .hl
    LOOPEND
IF DEF(MEAS)
; ---- the measurement (meastest.gb, README.md): needs the firmware with
; stage0/fw7/rom_meas.v, which counts the writes in which a signal it is
; told to watch was seen while /WR was low.

; the two damaging loops of cause test 1.2 that 1.3 does not have
LoopB:
    xor a                   ; W4100
    ld [$4100], a
    ld [$4100], a
    dec bc
    ld a, b
    or c
    jr nz, LoopB
    jp LoopDone
LoopE:
    xor a                   ; W6000
    ld [$6000], a
    ld [$6000], a
    dec bc
    ld a, b
    or c
    jr nz, LoopE
LoopDone:
    ret

; the patterns: the loop, the address written, the byte written. The first
; three changed the game's bytes on the CPU CGB, the other five did not.
Pats:
    dw TestCause.w6, $6100
    db $00                  ; A  W61 00
    dw LoopB, $4100
    db $00                  ; B  W4100
    dw TestCause.h0, $6000
    db $00                  ; C  HL6000
    dw TestCause.h1, $6100
    db $00                  ; D  HL6100
    dw LoopE, $6000
    db $00                  ; E  W6000
    dw TestCause.w4, $4000
    db $00                  ; F  W4000
    dw TestCause.f0, $6100
    db $F0                  ; G  W61 F0
    dw TestCause.e0, $6100
    db $0E                  ; H  W61 0E

; hl: the entry of pattern hPat
PatPtr:
    ldh a, [hPat]
    ld l, a
    add a
    add a
    add l
    ld l, a
    ld h, 0
    ld de, Pats
    add hl, de
    ret

; pattern hPat, bc turns of two writes
RunPat:
    push bc
    call PatPtr
    ld a, [hli]
    ld h, [hl]
    ld l, a
    pop bc
    jp hl

; Signal c in mode b over 64 turns of the pattern. Returns the count in a
; and b, the writes counted in c, the firmware's mark in d.
MeasRun:
IF DEF(MEASFAKE)
    ld a, c                 ; made-up numbers, to check the screen
    ld d, $A6
    ld b, a
    cp 55
    jr nz, .f
    ld b, $80
.f  ld c, $80
    ld a, b
    ret
ELSE
    ld a, c
    or $C0
    ld [$BFA3], a
    ld a, b
    or $A0
    ld [$BFA4], a
    ld a, $5A
    ld [$BFA8], a
    ld bc, $0040
    call RunPat
    ld a, $5A
    ld [$BFA1], a
    ld a, [$A001]
    ld b, a
    ld a, [$A002]
    ld c, a
    ld a, [$A000]
    ld d, a
    ld a, $5A
    ld [$BFA0], a
    ld a, b
    ret
ENDC

; signal c in mode hMode: the count to [hDst]
SerOne:
    ldh a, [hMode]
    ld b, a
    call MeasRun
    ld b, a
    ldh a, [hDst]
    ld l, a
    ldh a, [hDst + 1]
    ld h, a
    ld [hl], b
    inc hl
    ld a, l
    ldh [hDst], a
    ld a, h
    ldh [hDst + 1], a
    ret

; The 16 address lines, A15 first: how often a line was seen at the level
; it does not have in the address written.
SerAddr:
    call PatPtr
    inc hl
    inc hl
    ld a, [hli]
    ld e, a
    ld d, [hl]
    ld a, 15
.l  ldh [hSig], a
    sla e
    rl d                    ; the line's level in the address written
    push de
    jr nc, .hi
    add 16                  ; 1: count it seen low
.hi ld c, a
    call SerOne
    pop de
    ldh a, [hSig]
    dec a
    cp $FF
    jr nz, .l
    ret

; The 8 data lines, D7 first, against the byte written.
SerData:
    call PatPtr
    ld de, 4
    add hl, de
    ld e, [hl]
    ld a, 7
.l  ldh [hSig], a
    sla e
    push de
    jr nc, .hi
    add 8
.hi add 32
    ld c, a
    call SerOne
    pop de
    ldh a, [hSig]
    dec a
    cp $FF
    jr nz, .l
    ret

; The selects: signal and mode.
SelList:
    db 48, 0                ; U4  U4 selected
    db 48, 3                ; UL  ... for 12 to 24 ns or longer
    db 49, 0                ; WE  the write enable low
    db 50, 0                ; W9  the write enable low with U9 selected
    db 51, 0                ; X9  U9 not selected
    db 51, 3                ; XL  ... for 12 to 24 ns or longer
SerSel:
    ld hl, SelList
    ld a, 6
.l  ldh [hSig], a
    ld a, [hli]
    ld c, a
    ld a, [hli]
    ldh [hMode], a
    push hl
    call SerOne
    pop hl
    ldh a, [hSig]
    dec a
    jr nz, .l
    ret

; Every pattern, in double speed and then in single speed.
MeasPhase:
    ld hl, wM
    ld bc, NPAT * (PAT2 + PAT1)
    call Clear
    xor a
    ldh [hNoFw], a
    ld a, $0A
    ld [$0000], a
    ld a, 3
    ld [$2100], a
    xor a
    ld [$4100], a
    ld a, 1
    ldh [hCol], a
    call SetSpeed
    ; the check: signal 55 is always true, so every write counts
    xor a
    ldh [hPat], a
    ld bc, 55
    call MeasRun
    ld a, d
    cp $A6
    ld a, 1
    jr nz, .no
    ld a, b
    cp $80
    jr nz, .bad
    ld a, c
    cp $80
    jr z, .ok
.bad
    ld a, 2
.no ldh [hNoFw], a
    jr .end
.ok ld a, LOW(wM)
    ldh [hDst], a
    ld a, HIGH(wM)
    ldh [hDst + 1], a
    xor a
.p2 ldh [hPat], a
    xor a
    ldh [hMode], a
    call SerAddr            ; the address, at any time
    ld a, 2
    ldh [hMode], a
    call SerAddr            ; after the first two to three cycles
    xor a
    ldh [hMode], a
    call SerData
    ld a, 2
    ldh [hMode], a
    call SerData
    call SerSel
    ldh a, [hPat]
    inc a
    cp NPAT
    jr nz, .p2
    xor a
    ldh [hCol], a
    call SetSpeed
    xor a
.p1 ldh [hPat], a
    xor a
    ldh [hMode], a
    call SerAddr
    call SerSel
    ldh a, [hPat]
    inc a
    cp NPAT
    jr nz, .p1
.end
    xor a
    ldh [hCol], a
    call SetSpeed
    ld a, 1
    ld [$2100], a
    ret

; A row of the first screen: the three damaging patterns with the
; firmware's two changes to the selects on (FIX 2: both, FIX 1: the first,
; FIX 0: neither), then the ROM check.
MeasTest:
    ld sp, WSTACK2
    ld a, 3
    ld [$2100], a
    ldh a, [hTest]
    ld b, a
    ld a, 2
    sub b
    or $A0
    ld [$BFA2], a
    xor a
    call .run
    ld a, 1
    call .run
    ld a, 2
    call .run
    ld a, $A0
    ld [$BFA2], a
    jp TestVerify
.run
    ldh [hPat], a
    ld bc, $1000
    jp RunPat

; ---- after the pass: the four screens, a button for the next
Viewer:
    di
    ld sp, WSTACK
    xor a
    ldh [hPage], a
.show
    call ShowPage
.rel
    call Keys
    or a
    jr nz, .rel
.prs
    call Keys
    or a
    jr z, .prs
    ldh a, [hPage]
    inc a
    and 3
    ldh [hPage], a
    jr .show

; a: the buttons and the pad, 0 for none; once a frame
Keys:
.w1 ldh a, [rLY]
    cp 145
    jr nz, .w1
.w2 ldh a, [rLY]
    cp 145
    jr z, .w2
    ld a, $10
    ldh [rP1], a
    ldh a, [rP1]
    ldh a, [rP1]
    cpl
    and $0F
    ld b, a
    ld a, $20
    ldh [rP1], a
    ldh a, [rP1]
    ldh a, [rP1]
    cpl
    and $0F
    or b
    ld b, a
    ld a, $30
    ldh [rP1], a
    ld a, b
    ret

ShowPage:
    ldh a, [hPage]
    or a
    jr nz, .meas
    ld hl, TxtDone
    ldh a, [hNoFw]
    or a
    jr z, .t
    ld hl, TxtNoFw
    dec a
    jr z, .t
    ld hl, TxtBad
.t  ld a, 17
    call PutText
    ld a, $91
    ldh [rLCDC], a
    ret
.meas
    ld a, $9C
    ldh [hMap], a
    ldh a, [hPage]
    dec a
    ld l, a
    add a
    add l
    add a
    add a                   ; 12 bytes a screen
    ld l, a
    ld h, 0
    ld de, Pages
    add hl, de
    xor a
    ldh [hRow], a
    call DrawBlock
    call DrawBlock
    ld a, $98
    ldh [hMap], a
    ld a, $99
    ldh [rLCDC], a
    ret

; A heading and the eight patterns' rows, from the entry at hl: the text,
; the kind of row, where the first pattern's counts are, and how far apart
; the patterns' are.
DrawBlock:
    ld a, [hli]
    ld e, a
    ld a, [hli]
    ld d, a
    push hl
    ld h, d
    ld l, e
    ldh a, [hRow]
    call PutText
    pop hl
    ld a, [hli]
    ldh [hT1], a
    ld a, [hli]
    ldh [hAddr], a
    ld a, [hli]
    ldh [hAddr + 1], a
    ld a, [hli]
    ldh [hT2], a
    push hl
    xor a
.pat
    ldh [hPat], a
    ld de, wLine
    add 'A'
    ld [de], a
    inc de
    ldh a, [hPat]
    cp 3
    ld a, '*'
    jr c, .m
    ld a, ' '
.m  ld [de], a
    inc de
    ldh a, [hAddr]
    ld l, a
    ldh a, [hAddr + 1]
    ld h, a
    ldh a, [hT1]
    or a
    jr z, .k0
    dec a
    jr z, .k1
    ld b, 6                 ; the selects: six counts in full
.hx ld a, ' '
    ld [de], a
    inc de
    ld a, [hli]
    call Hex2
    dec b
    jr nz, .hx
    jr .put
.k1 ld b, 8                 ; the data: at any time, and late
    call Digs
    ld a, ' '
    ld [de], a
    inc de
    ld b, 8
    call Digs
    ld a, ' '
    ld [de], a
    jr .put
.k0 ld b, 16                ; the address
    call Digs
    ld a, ' '
    ld [de], a
    inc de
    ld [de], a
.put
    ldh a, [hRow]
    inc a
    ldh [hRow], a
    call PutLine
    ldh a, [hT2]
    ld e, a
    ldh a, [hAddr]
    add e
    ldh [hAddr], a
    jr nc, .nc
    ldh a, [hAddr + 1]
    inc a
    ldh [hAddr + 1], a
.nc ldh a, [hPat]
    inc a
    cp NPAT
    jr nz, .pat
    ldh a, [hRow]
    inc a
    ldh [hRow], a
    pop hl
    ret

; b counts at hl as one digit each: 0 none, 1 for 1 to 8 of the 128
; writes, up to F for 113 or more
Digs:
    ld a, [hli]
    or a
    jr z, .z
    add 7
    srl a
    srl a
    srl a
    cp 16
    jr c, .z
    ld a, 15
.z  call Hex1
    dec b
    jr nz, Digs
    ret

Pages:
    dw TxtAddr2
    db 0
    dw wM
    db PAT2
    dw TxtLate2
    db 0
    dw wM + 16
    db PAT2
    dw TxtData2
    db 1
    dw wM + 32
    db PAT2
    dw TxtSel2
    db 2
    dw wM + 48
    db PAT2
    dw TxtAddr1
    db 0
    dw wM1
    db PAT1
    dw TxtSel1
    db 2
    dw wM1 + 16
    db PAT1

TxtDone:  db "DONE  A: NEXT    1/4"
TxtNoFw:  db "NO MEAS FIRMWARE 1/4"
TxtBad:   db "MEAS CHECK FAILED1/4"
TxtAddr2: db "2X A15..A0 ANY   2/4"
TxtLate2: db "2X A15..A0 LATE     "
TxtData2: db "2X DATA ANY LATE 3/4"
TxtSel2:  db "2X U4 UL WE W9 X9 XL"
TxtAddr1: db "1X A15..A0 ANY   4/4"
TxtSel1:  db "1X U4 UL WE W9 X9 XL"
ENDC
ENDC
ENDC

IF DEF(REGTEST)
; The register test (regtest.gb): which write disturbs which register. The
; four registers are set to known values, one kind of write is made 16
; times, and then the others are looked at: is the save RAM still on, is
; the low bank still 3, does the upper register still bring bank $23. 256
; turns a row. The stack is in work RAM. After an error the registers are
; set again, so one error is counted once.
RegSetup:
    ld a, $0A
    ld [$0000], a
    ld a, 3
    ld [$2100], a
    xor a
    ld [$4100], a
    ld [$6100], a
    ld a, $5A
    ld [sVar], a
    ret

TestReg:
    ld sp, WSTACK2
    call RegSetup
    xor a
    ldh [hCnt], a
.l  ldh a, [hTest]
    or a
    jr z, .b0
    dec a
    jr z, .b2
    dec a
    jr z, .b4
    dec a
    jr z, .bt
    ld b, 16                ; row A: save RAM writes that change the byte
    ld hl, $A900
.wa ld a, [hl]
    cpl
    ld [hli], a
    dec b
    jr nz, .wa
    jr .probe
.b0 ld b, 16                ; row 0: the RAM enable, the value it has
    ld a, $0A
.w0 ld [$0000], a
    dec b
    jr nz, .w0
    jr .probe
.b2 ld b, 16                ; row 2: the low bank, the value it has
    ld a, 3
.w2 ld [$2100], a
    dec b
    jr nz, .w2
    jr .probe
.b4 ld b, 16                ; row 4: the upper bank, the value it has
    xor a
.w4 ld [$4100], a
    dec b
    jr nz, .w4
    jr .probe
.bt ld b, 8                 ; row T: the upper bank to 1 and back
.wt ld a, 1
    ld [$4100], a
    xor a
    ld [$4100], a
    dec b
    jr nz, .wt
.probe
IF DEF(FAULT)
    ldh a, [hCnt]
    cp $77
    jr nz, .nf
    xor a
    ld [$0000], a
.nf
ENDC
    ldh a, [hCnt]
    ld c, a
    ld a, [sVar]            ; 01: the save RAM is on
    ldh [hT1], a
    cp $5A
    jr z, .p2
    BAD 1, $5A, hT1, .p2r
.p2r
    call RegSetup
.p2 ld a, [BANKID]          ; 02: the low bank is 3
    ldh [hT1], a
    cp 3
    jr z, .p3
    BAD 2, 3, hT1, .p3r
.p3r
    call RegSetup
.p3 ld a, 1                 ; 03: the upper register brings bank $23
    ld [$4100], a
    ld a, [BANKID]
    ldh [hT1], a
    xor a
    ld [$4100], a
    ldh a, [hT1]
    cp $23
    jr z, .p4
    BAD 3, $23, hT1, .p4r
.p4r
    call RegSetup
.p4 ld hl, hCnt
    dec [hl]
    jp nz, .l
    jp AfterTest
ENDC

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

Leaf:
    push hl
    pop hl
    ret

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
.c
IF DEF(ROMCHECK)
    ldh a, [hQuiet]
    or a
    ret nz
ENDC
    ldh a, [hNRec]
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

IF DEF(MEAS)
TxtTitle: db "MEAS TEST 1.0       "
ELIF DEF(CAUSE)
TxtTitle: db "CAUSE TEST 1.3      "
ELIF DEF(ROMCHECK)
TxtTitle: db "ROM CHECK 1.1       "
ELIF DEF(REGTEST)
TxtTitle: db "REGISTER TEST 1.0   "
ELIF DEF(MBC5)
TxtTitle: db "MBC5 CONTROL 1.2    "
ELSE
TxtTitle: db "MBC1 TEST 1.2       "
ENDC
TxtHead:  db "       1X 2X        "
TxtRec:   db "K C ADDR EXPD READ  "
TxtPass:  db "PASS 0000  C0  T0   "
IF DEF(MEAS)
Labels:   db "FIX 2 ", "FIX 1 ", "FIX 0 ", "      ", "      ", "      "
Kinds:    db "210   X"
ELIF DEF(CAUSE)
Labels:   db "W61 00", "W61 F0", "W61 0E", "HL6100", "HL6000", "W4000 "
Kinds:    db "0FEHL4X"
ELIF DEF(ROMCHECK)
Labels:   db "READ  ", "ROM   ", "BANK 0", "      ", "      ", "CRASH "
Kinds:    db "RVZ  X"
ELIF DEF(REGTEST)
Labels:   db "W0000 ", "W2100 ", "W4100 ", "W41 T ", "WA900 ", "CRASH "
Kinds:    db "024TAX"
ELSE
Labels:   db "READ  ", "BANK  ", "HI    ", "INT   ", "PLAIN ", "CRASH "
Kinds:    db "RBHIPX"
ENDC
Colors:   db $FF, $7F, $FF, $7F, $00, $00, $00, $00

Font:
INCLUDE "font.inc"
FontEnd:

; The routine, in every bank. Gives back a = the bank from its code, l =
; the bank from the byte at BANKID, h = 0 or 1 when a push and pop in the
; bank did not match. Keeps bc and de, on the stack.
; \1 the bank's number, \2 the label the body starts at
MACRO BODY
    push bc
    push de
    ld hl, sVar
    inc [hl]
    ld b, 8
.l  push bc
    push de
    pop hl
    ld a, h
    cp d
    jr nz, .bad1
    ld a, l
    cp e
    jr nz, .bad1
    pop hl
    ld a, h
    cp b
    jr nz, .bad2
    ld a, l
    cp c
    jr nz, .bad2
    inc e
    dec d
    dec b
    jr nz, .l
    call Leaf
    ld h, 0
.out
    pop de
    pop bc
    ld a, [BANKID]
    ld l, a
.n1 ld a, \1
    ret
.bad1
    pop hl
.bad2
    ld h, 1
    jr .out
    ds FARSUB2 - FARSUB - (@ - \2), $FF
    ld a, [BANKID]
    ld l, a
    ld h, 0
.n2 ld a, \1
    ret
    ds BANKID - FARSUB - (@ - \2), $FF
    db \1
ENDM

FOR N, 1, 64
SECTION "bank{d:N}", ROMX[FARSUB], BANK[N]
Sub{d:N}:
    BODY N, Sub{d:N}
ENDR

IF DEF(ROMCHECK)
; What every bank holds from FARSUB to BANKID, with 0 where its number is.
SECTION "template", ROM0
Template:
    BODY 0, Template
ENDC
