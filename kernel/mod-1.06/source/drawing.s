;; kernel/mod-1.06: GBDK-2020 4.5.0's drawing.s (gbdk-lib/libc/targets/sm83)
;; with one change. The library waits for STAT to leave modes 2 and 3 and
;; then reads or writes VRAM with interrupts on, so an interrupt taken
;; between the wait and the access lets the access land in mode 3, where a
;; write is dropped and a read gives $FF (docs/drawing-timing.md). Here
;; every wait is VRAM_WAIT, which turns interrupts off first, and an EI
;; follows the last access. Linked ahead of the library, so this copy is
;; the one the kernel gets. The EI is unconditional: do not draw with
;; interrupts deliberately off.

;; Optimised Drawing library
;; By Jon Fuge (jonny@q-continuum.demon.co.uk) based on original file
;; Updates
;;   990223 Michael     Removed mod_col, splitting it up into
;;                      fg_colour, bg_colour, and draw_mode
;; Note: some optimisations are available with unneded PUSH DE/POP DE's

        .include        "global.s"

        ;; mod: interrupts off from the STAT sample to the last access
.macro VRAM_WAIT
        DI
        WAIT_STAT
.endm
        ;; mod: the wait before a second access, interrupts already off
.macro VRAM_WAIT_NEXT
        WAIT_STAT
.endm

        .globl  .init_vram
        .globl  .copy_vram

        .globl  .drawing_lcd
        .globl  .bg_colour, .fg_colour, .draw_mode

        .M_SOLID        = 0x00
        .M_OR           = 0x01
        .M_XOR          = 0x02
        .M_AND          = 0x03

        ;;  Format of mod_col
        ;; 7 6 5 4 3 2 1 0
        ;;   mode  fg  bg

        .area   _DRAW_HEADER (ABS)

        .org    0x70
.drawing_bits_tbl::
        .byte   0x80,0x40,0x20,0x10,0x08,0x04,0x02,0x01
        .byte   0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80

        .org    .MODE_TABLE+4*.G_MODE
        JP      .gmode

        .module Drawing1

        .area   _DATA

.tx:
        .ds     1
.ty:
        .ds     1

        .area   _HOME

        ;; Enter graphic mode
.gmode::
        DI                      ; Disable interrupts

        PUSH    DE              ; preserve DE

        ;; Turn the screen off
        LDH     A,(.LCDC)
        AND     #LCDCF_ON
        JR      Z,1$

        ;; Turn the screen off
        CALL    .display_off
1$:
        LD      HL,#0x8000+0x10*0x10
        LD      DE,#0x1800-0x18*0x10
        LD      B,#0x00
        CALL    .init_vram      ; Init the charset at 0x8000

        ;; Install interrupt routines
        LD      DE,#.drawing_lcd
        CALL    .add_LCD

        LD      A,#72           ; Set line at which LCD interrupt occurs
        LDH     (.LYC),A

        LD      A,#STATF_LYC
        LDH     (.STAT),A

        LDH     A,(.IE)
        OR      #.LCD_IFLAG     ; Enable LCD interrupt
        LDH     (.IE),A

        ;; (9*20) = 180 tiles are used in the upper part of the screen
        ;; (9*20) = 180 tiles are used in the lower part of the screen
        ;; => We have 24 tiles free
        ;; We keep 16 at 0x8000->0x80FF, and 8 at 0x9780->97FF

        LD      HL,#0x9800
        LD      A,#0x10         ; Keep 16 tiles free
        LD      BC,#12          ; 12 unused columns
        LD      E,#18           ; 18 lines
2$:
        LD      D,#20           ; 20 used columns
3$:
        LD      (HL+),A
        INC     A
        DEC     D
        JR      NZ,3$
        ADD     HL,BC
        DEC     E
        JR      NZ,2$

        ;; Turn the screen on
        LDH     A,(.LCDC)
        OR      #(LCDCF_ON | LCDCF_BG8000 | LCDCF_BGON)
        AND     #~LCDCF_BG9C00  ; BG Bank       = 0x9800
        LDH     (.LCDC),A

        LD      A,#.G_MODE
        LD      (.mode),A

        ;; Setup the default colours and draw modes
        LD      A,#.M_SOLID
        LD      (.draw_mode),A
        LD      A,#0x03         ; Black
        LD      (.fg_colour),A
        LD      A,#0x00         ; White
        LD      (.bg_colour),A

        POP     DE              ; restore DE

        XOR     A
        LDH     (.IF), A

        EI                      ; Enable interrupts

        RET

        ;; Replace tile data at (B,C) with data at DE and store old value at HL
.switch_data::
        PUSH    DE              ; Save src
        PUSH    HL              ; Save dst
        LD      L,B
        SLA     L
        SLA     L
        SLA     L
        LD      H,#0x00
        ADD     HL,HL
        LD      D,H
        LD      E,L

        LD      HL,#.y_table
        SLA     C
        SLA     C
        SLA     C
        LD      B,#0x00
        ADD     HL,BC
        ADD     HL,BC
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A
        ADD     HL,DE

        POP     DE
        PUSH    HL
        LD      A,H
        OR      L
        JR      Z,1$
        LD      BC,#0x10
        CALL    .copy_vram
1$:
        POP     DE
        POP     HL
        LD      A,D
        OR      E
        JR      Z,2$
        LD      BC,#0x10
        CALL    .copy_vram
2$:
        RET

        ;; Advance the cursor
.adv_gcurs::
        PUSH    HL
        LD      HL,#.tx ; X coordinate
        LD      A,#.MAXCURSPOSX
        CP      (HL)
        JR      Z,1$
        INC     (HL)
        JR      99$
1$:
        LD      (HL),#0x00
        LD      HL,#.ty ; Y coordinate
        LD      A,#.MAXCURSPOSY
        CP      (HL)
        JR      Z,2$
        INC     (HL)
        JR      99$
2$:
        LD      (HL),#0x00
99$:
        POP     HL
        RET

        ;; mod: .circle and .circplot were here. Nothing in the kernel draws a
        ;; circle, and bank 0 has no room for them.

        ;; mod: box() and line() are rect.c's. The library's .box and .line wrote
        ;; one byte pair a wait.

        ;; Draw a point at (B,C) with mode and color D
.plot::

        LD      HL,#.y_table
        LD      D,#0x00
        LD      E,C
        ADD     HL,DE
        ADD     HL,DE
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A

        LD      A,B
        AND     #0xf8
        LD      E,A
        ADD     HL,DE
        ADD     HL,DE

        LD      A,B

        AND     #7
        ADD     #<.drawing_bits_tbl             ; Table of bits is located at 0x0070
        LD      C,A
        LD      B,#0x00
        LD      A,(BC)
        LD      B,A
        CPL
        LD      C,A

.wrbyte::
        LD      A,(.fg_colour)
        LD      D,A
        LD      A,(.draw_mode)
        CP      #.M_OR
        JR      Z,10$
        CP      #.M_XOR
        JR      Z,20$
        CP      #.M_AND
        JR      Z,30$

        ; Fall through to SOLID by default
1$:
        ;; Solid
        LD      E,B
        BIT     0,D
        JR      NZ,2$
        PUSH    BC
        LD      B,#0x00
2$:
        BIT     1,D
        JR      NZ,3$
        LD      E,#0x00
3$:
        VRAM_WAIT

        LD      A,(HL)
        AND     C
        OR      B
        LD      (HL+),A

        LD      A,(HL)
        AND     C
        OR      E
        LD      (HL),A
        EI
        LD      A,B
        OR      A
        RET     NZ
        POP     BC
        RET

10$:
        ;; Or
        LD      C,B
        BIT     0,D
        JR      NZ,11$
        LD      B,#0x00
11$:
        BIT     1,D
        JR      NZ,12$
        LD      C,#0x00
12$:
        VRAM_WAIT

        LD      A,(HL)
        OR      B
        LD      (HL+),A

        VRAM_WAIT_NEXT

        LD      A,(HL)
        OR      C
        LD      (HL),A
        EI
        RET

20$:
        ;; Xor
        LD      C,B
        BIT     0,D
        JR      NZ,21$
        LD      B,#0x00
21$:
        BIT     1,D
        JR      NZ,22$
        LD      C,#0x00
22$:
        VRAM_WAIT

        LD      A,(HL)
        XOR     B
        LD      (HL+),A

        VRAM_WAIT_NEXT

        LD      A,(HL)
        XOR     C
        LD      (HL),A
        EI
        RET

30$:
        ;; And
        LD      B,C
        BIT     0,D
        JR      Z,31$
        LD      B,#0xFF
31$:
        BIT     1,D
        JR      Z,32$
        LD      C,#0xFF
32$:
        VRAM_WAIT

        LD      A,(HL)
        AND     B
        LD      (HL+),A

        VRAM_WAIT_NEXT

        LD      A,(HL)
        AND     C
        LD      (HL),A
        EI
        RET

        ;; Get color of pixel at point (B,C) returns in A
.getpix::
        LD      HL,#.y_table
        LD      D,#0x00
        LD      E,C
        ADD     HL,DE
        ADD     HL,DE
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A

        LD      A,B
        AND     #0xf8
        LD      E,A
        ADD     HL,DE
        ADD     HL,DE

        LD      A,B

        AND     #7
        ADD     #<.drawing_bits_tbl             ; Table of bits is located at 0x0070
        LD      C,A
        LD      B,#0x00
        LD      A,(BC)
        LD      C,A

        VRAM_WAIT

        LD      A,(HL+)
        LD      D,A
        LD      A,(HL+)
        EI
        LD      E,A
        LD      B,#0
        LD      A,D
        AND     C
        JR      Z,1$
        SET     0,B
1$:     LD      A,E
        AND     C
        JR      Z,2$
        SET     1,B
2$:     LD      E,B
        RET

        ;; Write character C
.wrtchr::
        LD      HL,#.y_table
        LD      D,#0x00
        LD      A,(.ty)
        RLCA
        RLCA
        RLCA
        LD      E,A
        ADD     HL,DE
        ADD     HL,DE
        LD      A,(HL+)
        LD      B, A
        LD      H,(HL)
        LD      L,B

        LD      A,(.tx)
        RLCA
        RLCA
        RLCA
        LD      E,A
        ADD     HL,DE
        ADD     HL,DE

        LD      A,C
        LD      B,H
        LD      C,L

        LD      H,D
        LD      L,A
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL

        .globl  _font_ibm_fixed_tiles

        LD      DE,#_font_ibm_fixed_tiles

        ADD     HL,DE

        LD      D,H
        LD      E,L
        LD      H,B
        LD      L,C

        ;; mod: the glyph's 16 bytes are made on the stack, last row
        ;; first, and written four rows at the start of a mode 0. It was a
        ;; row a wait, eight lines of the screen a character. Each byte is
        ;; (glyph & (fg ^ bg)) ^ bg, with the colors' bit of its plane as
        ;; a whole byte: B and C are the two for plane 0, H and L for 1.
        PUSH    HL
        LD      HL,#7
        ADD     HL,DE
        LD      D,H
        LD      E,L
        LD      A,(.bg_colour)
        LD      C,A
        LD      A,(.fg_colour)
        XOR     C
        LD      B,A             ; fg ^ bg
        LD      A,C
        RRCA
        RRCA
        SBC     A
        LD      L,A             ; bit 1 of bg
        LD      A,B
        RRCA
        RRCA
        SBC     A
        LD      H,A
        LD      A,C
        RRCA
        SBC     A
        LD      C,A             ; bit 0 of bg
        LD      A,B
        RRCA
        SBC     A
        LD      B,A
        .rept   8
        LD      A,(DE)
        AND     H
        XOR     L
        PUSH    AF
        INC     SP
        LD      A,(DE)
        AND     B
        XOR     C
        PUSH    AF
        INC     SP
        DEC     DE
        .endm
        LDA     HL,16(SP)
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A
        LD      E,#2
1$:
        CALL    .mode0_start
        .rept   4
        POP     BC
        LD      A,C
        LD      (HL+),A
        LD      A,B
        LD      (HL+),A
        .endm
        EI
        DEC     E
        JR      NZ,1$
        POP     HL
        RET

_gotogxy::
        LDA     HL,2(SP)        ; Skip return address
        LD      A,(HL+)         ; A = x
        LD      (.tx),A
        LD      A,(HL+)         ; A = y
        LD      (.ty),A

        RET

_wrtchr::
        PUSH    BC

        LD      A,(.mode)
        CP      #.G_MODE
        CALL    NZ,.gmode

        LDA     HL,4(SP)        ; Skip return address and registers
        LD      A,(HL)
        LD      C,A     ; C = Char to print

        CALL    .wrtchr
        CALL    .adv_gcurs

        POP     BC
        RET

_getpix::
        PUSH    BC

        LDA     HL,4(SP)        ; Skip return address and registers
        LD      A,(HL+) ; B = x
        LD      B,A
        LD      A,(HL+) ; C = y
        LD      C,A

        CALL    .getpix

        POP     BC
        RET

_plot_point::
        PUSH    BC

        LD      A,(.mode)
        CP      #.G_MODE
        CALL    NZ,.gmode

        LDA     HL,4(SP)        ; Skip return address and registers
        LD      A,(HL+) ; B = x
        LD      B,A
        LD      A,(HL+) ; C = y
        LD      C,A

        CALL    .plot

        POP     BC
        RET

        ;; Old, compatible version of plot()
_plot::
        PUSH    BC

        LD      A,(.mode)
        CP      #.G_MODE
        CALL    NZ,.gmode

        LDA     HL,4(SP)        ; Skip return address and registers
        LD      A,(HL+)         ; B = x
        LD      B,A
        LD      A,(HL+)         ; C = y
        LD      C,A
        LD      A,(HL+)         ; colour
        LD      (.fg_colour),A
        LD      A,(HL+)         ; mode
        LD      (.draw_mode),A

        CALL    .plot

        POP     BC
        RET

_switch_data::                  ; Non Banked as pointer
        PUSH    BC

        LD      A,(.mode)
        CP      #.G_MODE
        CALL    NZ,.gmode

        LDA     HL,4(SP)        ; Skip return address and registers
        LD      A,(HL+) ; B = x
        LD      B,A
        LD      A,(HL+) ; C = y
        LD      C,A
        LD      A,(HL+) ; DE = src
        LD      E,A
        LD      A,(HL+)
        LD      D,A
        LD      A,(HL+) ; HL = dst
        LD      H,(HL)
        LD      L,A

        CALL    .switch_data

        POP     BC
        RET


_draw_image::                   ; Non banked as pointer
        LD      A,(.mode)
        CP      #.G_MODE
        CALL    NZ,.gmode

        LD      H, D
        LD      L, E

.draw_image::
        LD      DE,#0x8000+0x10*0x10
        LD      BC,#0x1680
        JP      .copy_vram      ; Move the charset


.y_table::
        .word   0x8100,0x8102,0x8104,0x8106,0x8108,0x810A,0x810C,0x810E
        .word   0x8240,0x8242,0x8244,0x8246,0x8248,0x824A,0x824C,0x824E
        .word   0x8380,0x8382,0x8384,0x8386,0x8388,0x838A,0x838C,0x838E
        .word   0x84C0,0x84C2,0x84C4,0x84C6,0x84C8,0x84CA,0x84CC,0x84CE
        .word   0x8600,0x8602,0x8604,0x8606,0x8608,0x860A,0x860C,0x860E
        .word   0x8740,0x8742,0x8744,0x8746,0x8748,0x874A,0x874C,0x874E
        .word   0x8880,0x8882,0x8884,0x8886,0x8888,0x888A,0x888C,0x888E
        .word   0x89C0,0x89C2,0x89C4,0x89C6,0x89C8,0x89CA,0x89CC,0x89CE
        .word   0x8B00,0x8B02,0x8B04,0x8B06,0x8B08,0x8B0A,0x8B0C,0x8B0E
        .word   0x8C40,0x8C42,0x8C44,0x8C46,0x8C48,0x8C4A,0x8C4C,0x8C4E
        .word   0x8D80,0x8D82,0x8D84,0x8D86,0x8D88,0x8D8A,0x8D8C,0x8D8E
        .word   0x8EC0,0x8EC2,0x8EC4,0x8EC6,0x8EC8,0x8ECA,0x8ECC,0x8ECE
        .word   0x9000,0x9002,0x9004,0x9006,0x9008,0x900A,0x900C,0x900E
        .word   0x9140,0x9142,0x9144,0x9146,0x9148,0x914A,0x914C,0x914E
        .word   0x9280,0x9282,0x9284,0x9286,0x9288,0x928A,0x928C,0x928E
        .word   0x93C0,0x93C2,0x93C4,0x93C6,0x93C8,0x93CA,0x93CC,0x93CE
        .word   0x9500,0x9502,0x9504,0x9506,0x9508,0x950A,0x950C,0x950E
        .word   0x9640,0x9642,0x9644,0x9646,0x9648,0x964A,0x964C,0x964E
