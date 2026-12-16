/* ============================================================================
   fill_fast.c  -  fast rectangle fill (**English build only**, bank 1)
   ----------------------------------------------------------------------------
   Why en only: the zh build handles fills in ui_zh.c / ui_zh_fast.s, which already
   have byte-level writes plus the whole 12px glyph fast path.

   The library's box(...,M_FILL) draws four border lines plus one .line per row,
   each pixel going through .plot: mode dispatch, y_table lookup, bit lookup and a
   read-modify-write of both planes. A 160x144 clear is 23,000 calls (about 0.7s
   on hardware), the most visible stall in the English build.

   This module clears whole tile rows itself (fill_row); every other shape is
   rect_put's (rect.c).

   bg: 0 = white, 1 = light grey, 2 = dark grey, 3 = black.
   ========================================================================== */

#include <gb/gb.h>
#include <gb/drawing.h>
#include "rect.h"

#pragma bank 1

/* mod: a tile row of the screen (20 tiles, $140 bytes) set to v, the same in
   both planes: 16 batches of 20 writes, each from the start of mode 0 with
   interrupts off. A batch is 40 cycles; mode 0 and the mode 2 after it are
   71. The wait is blit_cols's (font12.c has why a batch from line 143
   on waits with interrupts on). A full clear takes two frames and a bit,
   where a wait for every two bytes took twenty. */
static void fill_row(UINT8 *dst, UINT8 v) __naked __sdcccall(0)
{
	(void)dst; (void)v;
	__asm
	ldhl	sp, #2
	ld	a, (hl+)
	ld	e, a
	ld	a, (hl+)
	ld	d, a
	ld	c, (hl)
	ld	h, d
	ld	l, e
	ld	b, #16
1$:
	di
	ldh	a, (#0xff41)
	and	#3
	cp	#1
	jr	nz, 3$
	ldh	a, (#0xff44)
	cp	#144
	jr	c, 3$
	cp	#152
	jr	c, 7$
3$:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, 5$
	ei
4$:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, 1$
	cp	#145
	jr	c, 4$
	cp	#151
	jr	c, 1$
	jr	4$
5$:
	ldh	a, (#0xff41)
	and	#3
	cp	#3
	jr	nz, 5$
6$:
	ldh	a, (#0xff41)
	and	#3
	jr	nz, 6$
7$:
	ld	a, c
	.rept	20
	ld	(hl+), a
	.endm
	ei
	dec	b
	jr	nz, 1$
	ret
	__endasm;
}

void fill_fast_rect(UINT8 x0, UINT8 y0, UINT8 x1, UINT8 y1, UINT8 bg) __banked
{
	UINT8 v;
	UINT8 e;
	UINT8 *q;

	if(x0 > x1 || y0 > y1) return;
	gmode_on();
	bg &= 0x03U;
	v = bg ? 0xFFU : 0U;
	if((x0 == 0U) && (x1 == 159U) && ((bg == 0U) || (bg == 3U)))
	{
		/* the tile rows it covers whole, and what is over them first */
		if(y0 & 7U)
		{
			e = (UINT8)(y0 | 7U);
			if(e > y1) e = y1;
			rect_put(x0, y0, x1, e, bg);
			y0 = (UINT8)(e + 1U);
		}
		q = (UINT8 *)(0x8100U + (UINT16)(y0 >> 3) * 0x0140U);
		while((UINT8)(y0 + 7U) <= y1)
		{
			fill_row(q, v);
			q += 0x0140U;
			y0 += 8U;
		}
	}
	rect_put(x0, y0, x1, y1, bg);
}
