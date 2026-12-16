;; kernel/mod-1.06: one tile row written to VRAM, both planes.
;;
;;   void vram_put2(UINT8 *dst, UINT16 planes);
;;
;; dst comes in DE and planes in BC (C is plane 0, B is plane 1). Interrupts
;; are off from before the STAT wait to the second write, and the two writes
;; are seven cycles after the STAT sample that passed: a passing sample only
;; guarantees about twenty (docs/drawing-timing.md). In _HOME, so any bank
;; can call it.

        .include        "global.s"

        .area   _HOME

;; void color(UINT8 fg, UINT8 bg, UINT8 mode): the library's, with the theme's
;; accent (ezcfg.c, theme_apply). The kernel draws a highlight as the
;; background color on the ink, color(WHITE, BLACK), and a dialog as the ink
;; on dark gray:
;;   bg 3            becomes acc_idx when that is not 0, and fg with it when
;;                   it is 3 too (a solid fill)
;;   fg 2 and bg 2   a check mark or the frame under the cursor: index 2 is
;;                   a color theme's accent already; DV's is 1
;;   bg 2            becomes pop_idx
;;
;; The library has color() in one module with the three variables and
;; set_1bpp_colors_ex (the same code under another name), so all of that
;; module is here and the linker never takes the library's.
        .globl  _acc_idx, _pop_idx

        .area   _INITIALIZED
__current_1bpp_colors::
.fg_colour::
        .ds     1
.bg_colour::
        .ds     1
.draw_mode::
        .ds     1

        .area   _INITIALIZER
        .db     0x03, 0x00, 0x00

        .area   _HOME

_set_1bpp_colors_ex::
        LDA     HL,2(SP)
        LD      A,(HL+)
        LD      (.fg_colour),A
        LD      A,(HL+)
        LD      (.bg_colour),A
        LD      A,(HL)
        LD      (.draw_mode),A
        RET

_color::
        LDA     HL,2(SP)
        LD      A,(HL+)
        LD      B,A             ; fg
        LD      A,(HL+)
        LD      C,A             ; bg
        LD      A,(HL)
        LD      (.draw_mode),A
        LD      A,C
        CP      #3
        JR      NZ,2$
        LD      A,(_acc_idx)
        OR      A
        JR      Z,9$
        LD      C,A
        LD      A,B
        CP      #3
        JR      NZ,9$
        LD      B,C
        JR      9$
2$:
        CP      #2
        JR      NZ,9$
        LD      A,B
        CP      #2
        JR      NZ,3$
        LD      A,(_acc_idx)
        DEC     A
        JR      NZ,9$
        LD      BC,#0x0101
        JR      9$
3$:
        LD      A,(_pop_idx)
        LD      C,A
9$:
        LD      A,B
        LD      (.fg_colour),A
        LD      A,C
        LD      (.bg_colour),A
        RET

_vram_put2::
        LD      H,D
        LD      L,E
        DI
1$:
        LDH     A,(.STAT)
        AND     #STATF_BUSY
        JR      NZ,1$
        LD      A,C
        LD      (HL+),A
        LD      (HL),B
        EI
        RET

;; void gmode_on(void): the graphics canvas, if it is not on yet
_gmode_on::
        LD      A,(.mode)
        CP      #.G_MODE
        RET     Z
        JP      .gmode

;; The writes of rect.c, in batches from the start of mode 0 with interrupts
;; off. A batch is entered part way down by pushing the address and returning
;; to it, after the wait.
;;
;;   void vram_rows(UINT8 *dst, UINT8 n, UINT8 keep, UINT8 b0, UINT8 b1);
;;
;; n pixel rows (1 to 8, all in one tile) down from dst: the bits of keep
;; stay, b0 and b1 go in the others of plane 0 and plane 1. Four rows a batch,
;; or all of them when nothing is kept and the planes are the same.
_vram_rows::
        LDA     HL,4(SP)
        LD      A,(HL+)
        LD      D,A             ; rows
        LD      A,(HL+)
        LD      C,A             ; keep
        LD      A,(HL+)
        LD      B,A             ; plane 0
        LD      E,(HL)          ; plane 1
        LDA     HL,2(SP)
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A
        LD      A,C
        OR      A
        JR      NZ,1$
        LD      A,B
        CP      E
        JR      NZ,1$
        PUSH    HL
        LD      A,#8
        SUB     D
        ADD     A               ; two bytes of code a row
        ADD     #<10$
        LD      L,A
        LD      A,#>10$
        ADC     #0
        LD      H,A
        PUSH    HL
        LDA     HL,2(SP)
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A
        CALL    .mode0_start
        LD      A,B
        RET
10$:
        .rept   16
        LD      (HL+),A
        .endm
        EI
        POP     HL
        RET
1$:
        LD      A,D
        SUB     #4
        JR      C,2$
        LD      D,A             ; what is left after this batch
        PUSH    HL
        CALL    .mode0_start
        JR      20$
2$:
        LD      A,#4
        SUB     D
        ADD     A
        ADD     A
        ADD     A               ; eight bytes of code a row
        LD      D,#0
        PUSH    HL
        ADD     #<20$
        LD      L,A
        LD      A,#>20$
        ADC     #0
        LD      H,A
        PUSH    HL
        LDA     HL,2(SP)
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A
        CALL    .mode0_start
        RET
20$:
        .rept   4
        LD      A,(HL)
        AND     C
        OR      B
        LD      (HL+),A
        LD      A,(HL)
        AND     C
        OR      E
        LD      (HL+),A
        .endm
        EI
        POP     AF              ; dst
        LD      A,D
        OR      A
        JR      NZ,1$
        RET

;;   void vram_span(UINT8 *dst, UINT8 n, UINT8 b0, UINT8 b1);
;;
;; One pixel row of n whole tiles, six a batch
_vram_span::
        LDA     HL,4(SP)
        LD      A,(HL+)
        LD      E,A
        LD      A,(HL+)
        LD      B,A
        LD      C,(HL)
        LDA     HL,2(SP)
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A
        LD      A,E
        LD      DE,#15
1$:
        SUB     #6
        JR      C,2$
        PUSH    AF              ; what is left after this batch
        PUSH    HL
        CALL    .mode0_start
        JR      10$
2$:
        CPL
        INC     A
        ADD     A
        ADD     A               ; four bytes of code a tile
        LD      E,A
        XOR     A
        PUSH    AF
        PUSH    HL
        LD      A,E
        LD      E,#15
        ADD     #<10$
        LD      L,A
        LD      A,#>10$
        ADC     #0
        LD      H,A
        PUSH    HL
        LDA     HL,2(SP)
        LD      A,(HL+)
        LD      H,(HL)
        LD      L,A
        CALL    .mode0_start
        RET
10$:
        .rept   6
        LD      A,B
        LD      (HL+),A
        LD      (HL),C
        ADD     HL,DE
        .endm
        EI
        POP     AF              ; dst
        POP     AF
        OR      A
        JR      NZ,1$
        RET

;; UINT8 draw_colors(void): the library's foreground and background color,
;; foreground * 4 + background. They are the library's variables and have
;; no C name.
_draw_colors::
        LD      A,(.fg_colour)
        AND     #0x03
        ADD     A
        ADD     A
        LD      B,A
        LD      A,(.bg_colour)
        AND     #0x03
        OR      B
        RET

;; The wait of font12.c's blit_cols, for a batch of writes at the start of
;; mode 0 (or in VBlank), returning with interrupts off and at least 50
;; cycles left. With the LCD off it returns at once. Takes A alone.
.mode0_start::
        DI
        LDH     A,(.LCDC)
        RLA
        RET     NC
        LDH     A,(.STAT)
        AND     #3
        CP      #1
        JR      NZ,3$
        LDH     A,(.LY)
        CP      #144
        JR      C,3$
        CP      #152
        RET     C
3$:
        LDH     A,(.LY)
        CP      #143
        JR      C,5$
        EI
4$:
        LDH     A,(.LY)
        CP      #143
        JR      C,.mode0_start
        CP      #145
        JR      C,4$
        CP      #151
        JR      C,.mode0_start
        JR      4$
5$:
        LDH     A,(.STAT)
        AND     #3
        CP      #3
        JR      NZ,5$
6$:
        LDH     A,(.STAT)
        AND     #3
        JR      NZ,6$
        RET
