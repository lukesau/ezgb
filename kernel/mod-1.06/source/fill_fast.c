/* ============================================================================
   fill_fast.c  -  fast rectangle fill (**English build only**, bank 1)
   ----------------------------------------------------------------------------
   Why en only: the zh build handles fills in ui_zh.c / ui_zh_fast.s, which already
   have byte-level writes plus the whole 12px glyph fast path.

   The library's box(...,M_FILL) draws four border lines plus one .line per row,
   each pixel going through .plot: mode dispatch, y_table lookup, bit lookup and a
   read-modify-write of both planes. A 160x144 clear is 23,000 calls (about 0.7s
   on hardware), the most visible stall in the English build.

   This module writes both plane bytes per tile directly:
            byte address = 0x8100 + (y/8)*0x140 + (y%8)*2 + tile*16
            plane0 at that byte, plane1 at +1, tiles 16 bytes apart
   (identical to GBDK's drawing.s y_table / .plot, checked against the shipped ROM)

   The 8-pixel-aligned middle is written a byte at a time; edges shorter than 8
   pixels use plot_point so the colour index is exact (**no VRAM read-modify-write**
   - the zh build tried masked RMW and got stripes on hardware).

   Each write waits for STAT to leave mode 2/3 with interrupts off (vram_put2).

   bg: 0 = white, 1 = light grey, 2 = dark grey, 3 = black.
   ========================================================================== */

#include <gb/gb.h>
#include <gb/drawing.h>

#pragma bank 1

/* mod: vram_put.s. Waits for STAT to leave modes 2 and 3 with interrupts off
   and writes plane 0 (low byte) to dst and plane 1 (high byte) to dst + 1.
   The source as received did the wait and the two writes in C with
   interrupts on, and an interrupt between them let the writes land in mode 3. */
void vram_put2(UINT8 *dst, UINT16 planes);

/* mod: a tile row of the screen (20 tiles, $140 bytes) set to v, the same in
   both planes: 16 batches of 20 writes, each from the start of mode 0 with
   interrupts off. A batch is 40 cycles; mode 0 and the mode 2 after it are
   71. The wait is vram_copy_line's (vram_put.s has why a batch from line 143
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
	UINT8  p0, p1;
	UINT8  a, b, y, t, x, n;
	UINT8 *q;
	UINT16 base;
	UINT16 planes;

	if (x0 > x1 || y0 > y1) return;

	bg &= 0x03U;
	switch (bg)
	{
		case 0U:  p0 = 0x00U; p1 = 0x00U; break;	/* white */
		case 1U:  p0 = 0xFFU; p1 = 0x00U; break;	/* light grey */
		case 2U:  p0 = 0x00U; p1 = 0xFFU; break;	/* dark grey */
		default:  p0 = 0xFFU; p1 = 0xFFU; break;	/* black */
	}

	planes = ((UINT16)p1 << 8) | p0;

	plot_point(x0, y0);		/* fallback .gmode trigger; the fill covers this pixel */

	a = (UINT8)((x0 + 7U) & 0xF8U);		/* left edge of the first whole tile */
	b = (UINT8)((x1 + 1U) & 0xF8U);		/* right edge of the whole-tile area (exclusive) */

	if ((a < b) && (a <= x1))
	{
		n = (UINT8)((b - a) >> 3);		/* number of whole tiles */
		for (y = y0; y <= y1; y++)
		{
			base = (UINT16)(0x8100U
					+ ((UINT16)(y >> 3) * 0x0140U)
					+ ((UINT16)(y & 0x07U) << 1));
			q = (UINT8 *)(UINT16)(base + ((UINT16)a << 1));
			if((n == 20U) && (p0 == p1) && !(y & 7U) && ((UINT8)(y1 - y) >= 7U))
			{
				fill_row(q, p0);		/* mod: a whole tile row at once */
				y += 7U;
				continue;
			}
			for (t = 0U; t < n; t++)
			{
				vram_put2(q, planes);	/* mod: waits for STAT with interrupts off */
				q += 16;
			}
		}
	}

	/* edges: plot_point writes the foreground index, so set fg to the target colour */
	if ((x0 < a) || (b <= x1))
	{
		color(bg, WHITE, SOLID);
		for (y = y0; y <= y1; y++)
		{
			for (x = x0; x < a && x <= x1; x++)
				plot_point(x, y);
			for (x = (b > x0) ? b : x0; x <= x1; x++)
				plot_point(x, y);
		}
		color(BLACK, WHITE, SOLID);
	}
}
