/* ============================================================================
   font12.c  -  mod: the 12px proportional font (bank 13)
   ----------------------------------------------------------------------------
   The 0918 mod's renderer and layout (kernel/mod/src/draw12.c and
   layout12.c, docs/font12.md), for this kernel: no DV, and
   the ink and paper are arguments, since GBDK's draw state is not readable
   from C. The glyph tables are packed from kernel/mod/font12/font12.txt by
   kernel/tools/font12-pack.py (the makefile does it) and sit in this bank,
   font12_data.s. A second set is EZ Flash's 6x12 font, the one the Chinese
   build draws ASCII in (tools/ezf-pack.py): the SET tab's EZF.

   The screen is GBDK's graphics canvas, a framebuffer: pixel row y of tile
   column t is at $8100 + (y / 8) * $140 + (y % 8) * 2 + t * 16, plane 0
   then plane 1. A row of text is composed in a buffer on the stack, one
   12-byte column per tile, and flushed: ink 3 on paper 0 and the inverse
   with plain writes, four tile rows to an HBlank; any other pair with a
   masked read-modify-write a row. Every VRAM access is made with
   interrupts off from the STAT sample on (docs/drawing-timing.md).

   A string passed in must be readable with bank 8 mapped: WRAM, the stack
   or save RAM, never a literal of another bank.
   ========================================================================== */

#include <gb/gb.h>
#include <string.h>

#include "font12.h"
#include "ezcfg.h"

#pragma bank 13

typedef UINT8 u8;
typedef UINT16 u16;

extern const u8 Font12[];		/* 101 glyphs x 24 bytes */
extern const u8 Font12Metrics[];
extern const u8 Font12Ezf[];		/* EZ Flash's 6x12 font in the same shape (tools/ezf-pack.py) */
extern const u8 Font12EzfMetrics[];
extern const u8 Font12Slim[];		/* the 0918 mod's slim set, 6 px a letter (font12_dv.txt) */
extern const u8 Font12SlimMetrics[];
extern UINT8 ui_font;			/* 2: the EZF set, 3: the slim one */
extern UINT8 icons_dv;			/* the theme is DV (ezcfg.c) */

/* the glyph set in use and its metrics */
#define FONT	((ui_font == 2U) ? Font12Ezf : ((ui_font == 3U) ? Font12Slim : Font12))
#define METRICS	((ui_font == 2U) ? Font12EzfMetrics : ((ui_font == 3U) ? Font12SlimMetrics : Font12Metrics))

#define M_ADV   0			/* u8[101] advance */
#define M_W     101			/* u8[101] ink width */
#define M_LCOL  202			/* u8[101] left kerning class = matrix column */
#define M_RROW  303			/* u16[101] byte offset of the right class row */
#define ICON0   96			/* glyph index of the first icon ($C0) */
#define STAR    95			/* and of the star, the first of the six that are pictures */

#define ROW_W 160
#define ROW_H 12
#define SCREEN_H 144
#define GLYPH 24
#define MAX_TILES 20
#define MAX_GLYPHS FONT12_MAX

static void blit_cols(u8 *src, u16 addr, u8 n, u8 xm, u8 cnt) __naked __sdcccall(0);
static void blit_colA(const u8 *src, u16 addr, u8 n, u8 xm) __naked __sdcccall(0);
static void blit_colB(const u8 *src, u16 addr, u8 n, u8 xm) __naked __sdcccall(0);
static void fill0(u8 *p, u8 n4) __naked __sdcccall(0);
static void vram_rmw2(u16 addr, u8 keep, u8 v0, u8 v1) __naked __sdcccall(0);
static void cell_or0(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void cell_or1(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void cell_or2(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void cell_or3(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void cell_or4(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void cell_or5(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void cell_or6(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void cell_or7(const u8 *g, u8 *buf) __naked __sdcccall(0);
static void flush_rmw(const u8 *buf, u16 addr, u8 n, u8 nt, u8 kf, u8 kl, u8 ink, u8 paper, const u8 *m);

static u8 put_run(const u8 *xs, const u8 *gs, u8 cnt, const u8 *font, u8 *buf, u8 t0) __naked __sdcccall(0);

static u8 glyph_index(u8 c)
{
	if (c >= 0x20 && c < 0x80) return (u8)(c - 0x20);
	if (c >= 0xC0 && c <= 0xC4) return (u8)(ICON0 + (c - 0xC0));
	return (u8)('?' - 0x20);
}

/* Runs the pen over s from pixel x to the right edge lim: each glyph goes to
   gs[] and its x to xs[], and the count of them that fit comes back.

   A glyph moves left after some others: the 2-bit entry at (the one before's
   right class row, its left class column) of the metrics' matrix. Class 0
   never kerns. */
static u8 layout(const u8 *s, u8 x, u8 *xs, u8 *gs, u8 lim)
{
	const u8 *M = METRICS;
	const u8 *r;
	const u8 *m;
	u8 i, c, l;

	r = 0;
	for (i = 0; i < MAX_GLYPHS; i++) {
		c = *s++;
		if (c == 0) break;
		c = glyph_index(c);
		m = M + c;
		l = m[M_LCOL];
		if (l && r) {
			l = (u8)(r[l >> 2] >> ((l & 3) << 1));
			x -= (u8)(l & 3);
		}
		if (x >= lim || (u8)(x + m[M_W]) > lim) break;
		*xs++ = x;
		*gs++ = c;
		x += *m;			/* M_ADV */
		r = M + *(const u16 *)(M + M_RROW + (u8)(c << 1));
	}
	return i;
}

/* How many characters of s fit on a row that starts at pixel x */
UINT8 font12_fit(const UINT8 *s, UINT8 x) __banked
{
	u8 xs[MAX_GLYPHS];
	u8 gs[MAX_GLYPHS];

	return layout(s, x, xs, gs, ROW_W);
}

/* Draws s at pixel (x, y) and paints the row from x to the right edge, so a
   shorter string leaves nothing of a longer one. y is rounded down to a
   multiple of 4. colors is ink * 4 + paper. */
void font12_draw(const UINT8 *s, UINT8 x0, UINT8 y, UINT8 colors) __banked
{
	font12_field(s, x0, y, colors, ROW_W);
}

/* Where the pen is after s drawn from pixel x: the x for what follows it.
   The last glyph comes from gs[]: SDCC 4.5 read the wrong character for
   glyph_index(s[n - 1]) here, so widths were off by a few pixels. */
UINT8 font12_end(const UINT8 *s, UINT8 x) __banked
{
	u8 xs[MAX_GLYPHS];
	u8 gs[MAX_GLYPHS];
	u8 n = layout(s, x, xs, gs, ROW_W);

	if (n == 0) return x;
	return (u8)(xs[n - 1] + METRICS[M_ADV + gs[n - 1]]);
}

/* The same for a field that ends at pixel xe: nothing is drawn or painted
   from xe on, so what is to the right of the field stays. */
static void render(const u8 *xs, const u8 *gs, u8 cnt, u8 x0, u8 y, u8 colors, u8 xe);

void font12_field(const UINT8 *s, UINT8 x0, UINT8 y, UINT8 colors, UINT8 xe) __banked
{
	u8 xs[MAX_GLYPHS];
	u8 gs[MAX_GLYPHS];

	if (xe > ROW_W) xe = ROW_W;
	if (x0 >= xe) return;
	render(xs, gs, layout(s, x0, xs, gs, xe), x0, y, colors, xe);
}

/* A whole row of the screen with each character of s at the x the caller
   gives it: several fields for the price of one (the SET tab's clock) */
void font12_at(const UINT8 *s, const UINT8 *xs, UINT8 y, UINT8 colors) __banked
{
	u8 gs[MAX_GLYPHS];
	u8 i;

	for (i = 0; i < MAX_GLYPHS && s[i]; i++) gs[i] = glyph_index(s[i]);
	render(xs, gs, i, 0, y, colors, ROW_W);
}

/* Draws the cnt glyphs gs at the pixels xs and paints the rest of the field */
static void render(const u8 *xs, const u8 *gs, u8 cnt, u8 x0, u8 y, u8 colors, u8 xe)
{
	u8 i, x, n, ink, paper, xm, t0, nt, kf, kl, c, blue;
	/* one spare column: a glyph ending in tile 19 still ORs its (zero) low
	   byte into "tile 20" */
	u8 buf[(MAX_TILES + 1) * ROW_H];
	/* DV's blue icons: the leading icon's pixels, its two tile columns */
	u8 ib[2 * ROW_H];
	u16 addr;
	const u8 *F = FONT;
	const u8 *g;
	u8 *p;

	y &= 0xFC;
	if (y >= SCREEN_H) return;
	n = ROW_H;
	if ((u8)(SCREEN_H - y) < ROW_H) n = (u8)((SCREEN_H - y) & 0xFC);
	if (n == 0) return;
	ink = (u8)(colors >> 2);
	paper = (u8)(colors & 3);
	t0 = (u8)(x0 >> 3);
	nt = (u8)((u8)((u8)(xe + 7) >> 3) - t0);
	/* the last tile keeps the pixels from xe on */
	kl = (xe & 7) ? (u8)(0xFF >> (xe & 7)) : 0;
	/* the first tile keeps the pixels left of x0 */
	kf = (x0 & 7) ? (u8)(0xFF << (8 - (x0 & 7))) : 0;
	addr = (u16)(0x8100U + (u16)(y >> 3) * 0x140U + (u16)((y & 7) << 1) + ((u16)t0 << 4));
	xm = paper ? 0xFF : 0;
	fill0(buf, (u8)((nt + 1) * 3));
	/* DV (its accent is index 1) draws a row's leading icon in index 2, its
	   blue, on a normal row: the icon's pixels also go into ib, and the
	   flush clears plane 0 under them. A selected row keeps its icon in the
	   background color, as its name is. */
	blue = (u8)(acc_idx == 1 && colors == 0x0C && x0 == 0 && nt >= 2 && cnt && gs[0] >= STAR);
	for (i = 0; i < cnt; i++) {
		x = *xs;
		c = *gs;
		if (c < STAR) {
			/* letters, up to the next picture */
			c = put_run(xs, gs, (u8)(cnt - i), F, buf, t0);
			xs += c;
			gs += c;
			i += (u8)(c - 1);
			continue;
		}
		xs++;
		gs++;
		/* the slim set's icons are DV's: with any other theme it has the mod font's */
		g = ((c >= STAR && !icons_dv) ? Font12 : F) + (u16)c * GLYPH;
		p = buf + (u8)((u8)((x >> 3) - t0) * ROW_H);
		switch (x & 7) {
		case 0:  cell_or0(g, p); break;
		case 1:  cell_or1(g, p); break;
		case 2:  cell_or2(g, p); break;
		case 3:  cell_or3(g, p); break;
		case 4:  cell_or4(g, p); break;
		case 5:  cell_or5(g, p); break;
		case 6:  cell_or6(g, p); break;
		default: cell_or7(g, p); break;
		}
		if (blue && i == 0) {
			fill0(ib, 6);
			cell_or0(g, ib);	/* the icon is at x 0 */
		}
	}
	/* the fast copies: ink 3 on paper 0, and ink 0 on any other paper */
	if (colors != 0x0C && (colors == 0 || colors > 0x03)) {
		flush_rmw(buf, addr, n, nt, kf, kl, ink, paper, 0);
		return;
	}
	/* a tile the field only partly covers goes through the masked write,
	   the whole ones after it in one go */
	p = buf;
	for (i = 0; i < nt; i += c, p += (u8)(c * ROW_H), addr += (u16)c << 4) {
		c = 1;
		x = (u8)((i ? 0 : kf) | (i == (u8)(nt - 1) ? kl : 0));
		if (x || (blue && i < 2)) flush_rmw(p, addr, n, 1, x, 0, ink, paper, (blue && i < 2) ? ib + (u8)(i * ROW_H) : 0);
		else if (colors == 0x02) blit_colA(p, addr, n, xm);
		else if (colors == 0x01) blit_colB(p, addr, n, xm);
		else {
			c = (u8)(nt - i);
			if (kl) c--;
			blit_cols(p, addr, n, xm, c);
		}
	}
}

/* Generic flush: any ink/paper pair. Each plane byte is (bits & a) ^ x,
   where a selects the plane bits that differ between ink and paper and x
   is paper's bit; the first tile column keeps its pixels outside the field
   (kf). m, when given, masks plane 0 of the first two tile columns: ink 3
   there becomes index 2 (DV's blue icons). Row addresses step by 2 within a tile and by $130 + 2 across a
   tile boundary, where the low nibble wraps to 0. */
static void flush_rmw(const u8 *buf, u16 addr, u8 n, u8 nt, u8 kf, u8 kl, u8 ink, u8 paper, const u8 *m)
{
	u8 a0, x0, a1, x1, i, r, keep, v;
	u16 a;
	const u8 *mt;

	a0 = ((ink ^ paper) & 1) ? 0xFF : 0;
	x0 = (paper & 1) ? 0xFF : 0;
	a1 = ((ink ^ paper) & 2) ? 0xFF : 0;
	x1 = (paper & 2) ? 0xFF : 0;
	for (i = 0; i < nt; i++, buf += ROW_H, addr += 16) {
		keep = i ? 0 : kf;
		if (i == (u8)(nt - 1)) keep |= kl;
		a = addr;
		mt = (m && i < 2) ? m + (u8)(i * ROW_H) : 0;
		for (r = 0; r < n; r++) {
			v = buf[r];
			vram_rmw2(a, keep, (u8)((((mt ? v & ~mt[r] : v) & a0) ^ x0) & ~keep), (u8)(((v & a1) ^ x1) & ~keep));
			a += 2;
			if ((a & 0x0F) == 0) a += 0x130;
		}
	}
}

/* Zero 4*n4 bytes at p.  Frame (sdcccall 0): +2 p  +4 n4.
 *
 * Also defines CELL_OR, the body shared by cell_or0..7 below: OR one glyph
 * into the row buffer, shifted right by n. g points at 12 big-endian
 * 16-bit rows (bit 15 = leftmost pixel), buf at the 12-byte column of the
 * tile the glyph starts in; the column of the next tile follows at
 * buf + 12. Each row's high byte is OR'd into this tile's row and its low
 * byte into the next tile's. Registers: de glyph, hl buffer (kept on the
 * next tile's row between rows), c high byte, a low byte, b rows left.
 * Frame (sdcccall 0): +2 g  +4 buf. The assembler expands the macro once
 * per routine, each with its own local label. */
static void fill0(u8 *p, u8 n4) __naked __sdcccall(0) {
    (void)p; (void)n4;
    __asm
	.macro	CELL_OR n
	ldhl	sp, #2
	ld	a, (hl+)
	ld	e, a
	ld	d, (hl)
	inc	hl
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	ld	a, l
	add	#12
	ld	l, a
	adc	h
	sub	l
	ld	h, a
	ld	b, #12
1$:
	ld	a, (de)
	inc	de
	ld	c, a
	ld	a, (de)
	inc	de
	.rept	n
	srl	c
	rr	a
	.endm
	or	(hl)
	ld	(hl), a
	ld	a, l
	sub	#12
	ld	l, a
	ld	a, h
	sbc	#0
	ld	h, a
	ld	a, (hl)
	or	c
	ld	(hl), a
	ld	a, l
	add	#13
	ld	l, a
	adc	h
	sub	l
	ld	h, a
	dec	b
	jr	nz, 1$
	ret
	.endm

	ldhl	sp, #4
	ld	b, (hl)
	ldhl	sp, #2
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	xor	a
fill0_loop:
	ld	(hl+), a
	ld	(hl+), a
	ld	(hl+), a
	ld	(hl+), a
	dec	b
	jr	nz, fill0_loop
	ret
    __endasm;
}

static void cell_or0(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	0
    __endasm;
}

static void cell_or1(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	1
    __endasm;
}

static void cell_or2(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	2
    __endasm;
}

static void cell_or3(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	3
    __endasm;
}

static void cell_or4(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	4
    __endasm;
}

static void cell_or5(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	5
    __endasm;
}

static void cell_or6(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	6
    __endasm;
}

static void cell_or7(const u8 *g, u8 *buf) __naked __sdcccall(0) {
    (void)g; (void)buf;
    __asm
	CELL_OR	7
    __endasm;
}

/* The letters xs[], gs[] into the row buffer, from the first up to cnt of
   them or to one that is a picture (95 on, which can come from another
   set): returns how many. render's loop without the compiler's multiplies
   and its switch, which were as long as the drawing.
   Frame (sdcccall 0): +2 xs  +4 gs  +6 cnt  +7 font  +9 buf  +11 t0; +2,
   +4 and +6 are counted there. The count comes back in E, sdcccall 0's
   register for it. */
static u8 put_run(const u8 *xs, const u8 *gs, u8 cnt, const u8 *font, u8 *buf, u8 t0) __naked __sdcccall(0) {
    (void)xs; (void)gs; (void)cnt; (void)font; (void)buf; (void)t0;
    __asm
	ldhl	sp, #6
	ld	b, (hl)			; b: what the count was
	push	bc
put_next:
	ldhl	sp, #6			; the glyph
	ld	a, (hl+)
	ld	d, (hl)
	ld	e, a
	ld	a, (de)
	cp	#95
	jr	nc, put_done
	inc	de
	ld	(hl), d
	dec	hl
	ld	(hl), e
	ld	l, a			; its 24 bytes
	ld	h, #0
	add	hl, hl
	add	hl, hl
	add	hl, hl
	ld	e, l
	ld	d, h
	add	hl, hl
	add	hl, de
	ld	e, l
	ld	d, h
	ldhl	sp, #9
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	add	hl, de
	ld	c, l
	ld	b, h			; bc: the glyph
	ldhl	sp, #4			; its x
	ld	a, (hl+)
	ld	d, (hl)
	ld	e, a
	ld	a, (de)
	inc	de
	ld	(hl), d
	dec	hl
	ld	(hl), e
	ld	e, a
	and	#7
	add	a
	ld	d, a			; the shift, as a table offset
	ld	a, e
	rrca
	rrca
	rrca
	and	#31
	ldhl	sp, #13
	sub	(hl)
	ld	e, a			; tile columns from the buffer, 12 bytes each
	add	a
	add	e
	add	a
	add	a
	ldhl	sp, #11
	add	(hl)
	ld	e, a
	inc	hl
	ld	a, (hl)
	adc	#0
	ld	l, e
	ld	h, a
	push	hl			; cell_or*(glyph, buffer)
	push	bc
	ld	hl, #put_back
	push	hl
	ld	a, d
	add	#<put_tbl
	ld	l, a
	ld	a, #>put_tbl
	adc	#0
	ld	h, a
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	jp	(hl)
put_back:
	add	sp, #4
	ldhl	sp, #8
	dec	(hl)
	jr	nz, put_next
put_done:
	pop	bc
	ldhl	sp, #6
	ld	a, b
	sub	(hl)
	ld	e, a
	ret
put_tbl:
	.dw	_cell_or0, _cell_or1, _cell_or2, _cell_or3
	.dw	_cell_or4, _cell_or5, _cell_or6, _cell_or7
    __endasm;
}

/* One row of the generic flush: both plane bytes at addr become
 * (old & keep) | v, with interrupts off around the STAT wait
 * and the four accesses (13 M-cycles after the check passes, under the
 * ~20 that are then guaranteed, docs/drawing-timing.md). v0 and v1 must
 * already be masked with ~keep.
 * Frame (sdcccall 0): +2 addr  +4 keep  +5 v0  +6 v1. */
static void vram_rmw2(u16 addr, u8 keep, u8 v0, u8 v1) __naked __sdcccall(0) {
    (void)addr; (void)keep; (void)v0; (void)v1;
    __asm
	ldhl	sp, #2
	ld	a, (hl+)
	ld	e, a
	ld	a, (hl+)
	ld	d, a
	ld	c, (hl)
	inc	hl
	ld	b, (hl)
	inc	hl
	ld	l, (hl)
	di
vram_rmw2_wait:
	ldh	a, (#0xff41)
	bit	1, a
	jr	nz, vram_rmw2_wait
	ld	a, (de)
	and	c
	or	b
	ld	(de), a
	inc	e
	ld	a, (de)
	and	c
	or	l
	ld	(de), a
	ei
	ret
    __endasm;
}

/* Flush cnt tile columns from the row buffer: n tile rows, both planes
 * from the same byte, xor'd with xm ($FF for a highlighted row).
 *
 * Writes go out in batches of four tile rows. A STAT spin before every
 * write caps the rate at one or two writes per scanline (the rest of the
 * line is mode 2/3). A batch instead syncs to a fresh HBlank (wait for
 * mode 3, then for mode 0) and writes four rows inside the 51 + 20 cycles
 * that are then guaranteed, or, in VBlank, writes straight away when LY
 * reads 144..151, so at least one full line of mode 1 remains. LY is not
 * trusted on its own: during the last VBlank line the register already
 * reads 0 (the line-153 alias), and a batch started there ran into line
 * 0's mode 3 and dropped its writes, one plane of one tile row at a time;
 * that was the streak seen on a real CGB in the last cell of rows that
 * had been highlighted, and it was caught in SameBoy with
 * `watch $8000 to $9800 if ([$ff41] & 3) == 3`, every hit at LY 0.
 * Interrupts are off from the sync to the last write so no handler can eat
 * the window; the latency added is under two scanlines. One exception: a
 * batch that syncs at the end of the frame would wait for the next mode 3 on
 * the far side of VBlank with interrupts off, delaying the VBlank callback
 * that points the BG tile data back at $8000 (the canvas switches to $8800 at
 * LYC 72), so the top lines of the next frame drew from the wrong tiles: the
 * tab strip flickered while the 12px list redrew. LY can already read 144
 * while STAT still says mode 0, so testing for line 143 alone was not enough
 * (SameBoy: the callback's LCDC write landed at LY 3 right after a batch's
 * ei). Any sync from LY >= 143 therefore enables interrupts and waits for LY
 * 145..150 (callback done, VBlank window left) or the next frame, then
 * starts over; only syncs below line 143 wait for mode 3 with interrupts off,
 * and there the next mode 3 is at most about a line away. Rows within a batch
 * never cross a tile (a row starts on tile row 0 or 4 and n is 12 or 8), so
 * the tile-boundary step is taken between batches only.
 *
 * That is the way for a row cut at the foot of the screen (n 8). A whole row
 * takes two batches of six a column, not three of four: the highlight is
 * inverted in the buffer first, and the step to the next tile is an add
 * between two rows of a batch (vram_put.s has the wait).
 * Frame (sdcccall 0): +2 src  +4 addr  +6 n  +7 xm  +8 cnt, which is
 * counted down there. */
static void blit_cols(u8 *src, u16 addr, u8 n, u8 xm, u8 cnt) __naked __sdcccall(0) {
    (void)src; (void)addr; (void)n; (void)xm; (void)cnt;
    __asm
	.globl	.mode0_start
	ldhl	sp, #6
	ld	a, (hl)
	cp	#12
	jp	nz, blit_cols_cut
	inc	hl
	ld	a, (hl+)
	or	a
	jr	z, blit_full
	ld	b, (hl)			; a highlighted row: its bits the other way
	ldhl	sp, #2
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
blit_inv:
	.rept	12
	ld	a, (hl)
	cpl
	ld	(hl+), a
	.endm
	dec	b
	jr	nz, blit_inv
blit_full:
	ldhl	sp, #2
	ld	a, (hl+)
	ld	e, a
	ld	a, (hl+)
	ld	d, a
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	ld	bc, #0x0130		; from a tile's end to the one under it
	and	#8
	jr	nz, blit_low
blit_high:				; tile rows 0 to 7, then 0 to 3
	call	.mode0_start
	.rept	6
	ld	a, (de)
	inc	de
	ld	(hl+), a
	ld	(hl+), a
	.endm
	ei
	call	.mode0_start
	.rept	2
	ld	a, (de)
	inc	de
	ld	(hl+), a
	ld	(hl+), a
	.endm
	add	hl, bc
	.rept	4
	ld	a, (de)
	inc	de
	ld	(hl+), a
	ld	(hl+), a
	.endm
	ei
	ld	a, l			; the next column: $138 back
	add	#0xC8
	ld	l, a
	ld	a, h
	adc	#0xFE
	ld	h, a
	push	hl
	ldhl	sp, #10
	dec	(hl)
	pop	hl
	jr	nz, blit_high
	ret
blit_low:				; tile rows 4 to 7, then 0 to 7
	call	.mode0_start
	.rept	4
	ld	a, (de)
	inc	de
	ld	(hl+), a
	ld	(hl+), a
	.endm
	add	hl, bc
	.rept	2
	ld	a, (de)
	inc	de
	ld	(hl+), a
	ld	(hl+), a
	.endm
	ei
	call	.mode0_start
	.rept	6
	ld	a, (de)
	inc	de
	ld	(hl+), a
	ld	(hl+), a
	.endm
	ei
	ld	a, l
	add	#0xC8
	ld	l, a
	ld	a, h
	adc	#0xFE
	ld	h, a
	push	hl
	ldhl	sp, #10
	dec	(hl)
	pop	hl
	jr	nz, blit_low
	ret
blit_cols_cut:
	ldhl	sp, #7
	ld	c, (hl)
	ldhl	sp, #4
	ld	a, (hl+)
	ld	e, a
	ld	d, (hl)
	ldhl	sp, #2
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
blit_cols_column:
	push	de
	push	hl
	ldhl	sp, #10
	ld	a, (hl)
	pop	hl
	srl	a
	srl	a
	ld	b, a
blit_cols_batch:
	di
	ldh	a, (#0xff41)
	and	#3
	cp	#1
	jr	nz, blit_cols_sync
	ldh	a, (#0xff44)
	cp	#144
	jr	c, blit_cols_sync
	cp	#152
	jr	nc, blit_cols_sync
	jr	blit_cols_go
blit_cols_sync:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, blit_cols_m3
	ei
blit_cols_vb:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, blit_cols_batch
	cp	#145
	jr	c, blit_cols_vb
	cp	#151
	jr	c, blit_cols_batch
	jr	blit_cols_vb
blit_cols_m3:
	ldh	a, (#0xff41)
	and	#3
	cp	#3
	jr	nz, blit_cols_m3
blit_cols_w0:
	ldh	a, (#0xff41)
	and	#3
	jr	nz, blit_cols_w0
blit_cols_go:
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	ld	(de), a
	inc	de
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	ld	(de), a
	inc	de
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	ld	(de), a
	inc	de
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	ld	(de), a
	inc	de
	ei
	ld	a, e
	and	#0x0F
	jr	nz, blit_cols_next
	ld	a, e
	add	#0x30
	ld	e, a
	ld	a, d
	adc	#1
	ld	d, a
blit_cols_next:
	dec	b
	jr	nz, blit_cols_batch
	pop	de
	ld	a, e
	add	#16
	ld	e, a
	jr	nc, blit_cols_same
	inc	d
blit_cols_same:
	push	hl
	ldhl	sp, #8			; n, then cnt: LDHL changes the flags
	ld	a, (hl+)
	inc	hl
	dec	(hl)
	pop	hl
	ret	z
	cp	#12
	jp	z, blit_cols_column
	ld	a, l			; a row cut to 8 at the foot of the screen
	add	#4
	ld	l, a
	jp	nc, blit_cols_column
	inc	h
	jp	blit_cols_column
    __endasm;
}

/* blit_cols, one column, for a highlight in a theme's accent, ink 0 on paper 2 (A) or
   on paper 1 (B): the same sync and batches, but one plane is written 0
   and the other the row's bits through xm. A batch is four rows of 11
   cycles where blit_col1's are 10, well inside the window. Until
   2026-11-25 a selected row in a color theme or DV went through the
   read-modify-write flush, a byte at a time. */
static void blit_colA(const u8 *src, u16 addr, u8 n, u8 xm) __naked __sdcccall(0) {
    (void)src; (void)addr; (void)n; (void)xm;
    __asm
	ldhl	sp, #7
	ld	c, (hl)
	ldhl	sp, #6
	ld	a, (hl)
	srl	a
	srl	a
	ld	b, a
	ldhl	sp, #4
	ld	a, (hl+)
	ld	e, a
	ld	d, (hl)
	ldhl	sp, #2
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
blit_colA_batch:
	di
	ldh	a, (#0xff41)
	and	#3
	cp	#1
	jr	nz, blit_colA_sync
	ldh	a, (#0xff44)
	cp	#144
	jr	c, blit_colA_sync
	cp	#152
	jr	nc, blit_colA_sync
	jr	blit_colA_go
blit_colA_sync:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, blit_colA_m3
	ei
blit_colA_vb:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, blit_colA_batch
	cp	#145
	jr	c, blit_colA_vb
	cp	#151
	jr	c, blit_colA_batch
	jr	blit_colA_vb
blit_colA_m3:
	ldh	a, (#0xff41)
	and	#3
	cp	#3
	jr	nz, blit_colA_m3
blit_colA_w0:
	ldh	a, (#0xff41)
	and	#3
	jr	nz, blit_colA_w0
blit_colA_go:
	xor	a
	ld	(de), a
	inc	e
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	de
	xor	a
	ld	(de), a
	inc	e
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	de
	xor	a
	ld	(de), a
	inc	e
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	de
	xor	a
	ld	(de), a
	inc	e
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	de
	ei
	ld	a, e
	and	#0x0F
	jr	nz, blit_colA_next
	ld	a, e
	add	#0x30
	ld	e, a
	ld	a, d
	adc	#1
	ld	d, a
blit_colA_next:
	dec	b
	jr	nz, blit_colA_batch
	ret
    __endasm;
}

static void blit_colB(const u8 *src, u16 addr, u8 n, u8 xm) __naked __sdcccall(0) {
    (void)src; (void)addr; (void)n; (void)xm;
    __asm
	ldhl	sp, #7
	ld	c, (hl)
	ldhl	sp, #6
	ld	a, (hl)
	srl	a
	srl	a
	ld	b, a
	ldhl	sp, #4
	ld	a, (hl+)
	ld	e, a
	ld	d, (hl)
	ldhl	sp, #2
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
blit_colB_batch:
	di
	ldh	a, (#0xff41)
	and	#3
	cp	#1
	jr	nz, blit_colB_sync
	ldh	a, (#0xff44)
	cp	#144
	jr	c, blit_colB_sync
	cp	#152
	jr	nc, blit_colB_sync
	jr	blit_colB_go
blit_colB_sync:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, blit_colB_m3
	ei
blit_colB_vb:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, blit_colB_batch
	cp	#145
	jr	c, blit_colB_vb
	cp	#151
	jr	c, blit_colB_batch
	jr	blit_colB_vb
blit_colB_m3:
	ldh	a, (#0xff41)
	and	#3
	cp	#3
	jr	nz, blit_colB_m3
blit_colB_w0:
	ldh	a, (#0xff41)
	and	#3
	jr	nz, blit_colB_w0
blit_colB_go:
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	xor	a
	ld	(de), a
	inc	de
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	xor	a
	ld	(de), a
	inc	de
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	xor	a
	ld	(de), a
	inc	de
	ld	a, (hl+)
	xor	c
	ld	(de), a
	inc	e
	xor	a
	ld	(de), a
	inc	de
	ei
	ld	a, e
	and	#0x0F
	jr	nz, blit_colB_next
	ld	a, e
	add	#0x30
	ld	e, a
	ld	a, d
	adc	#1
	ld	d, a
blit_colB_next:
	dec	b
	jr	nz, blit_colB_batch
	ret
    __endasm;
}
