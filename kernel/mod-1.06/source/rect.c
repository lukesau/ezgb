/* Rectangles on the graphics canvas (bank 0, since every bank calls box()).

   GBDK's box() and line() waited for the LCD for each byte pair, and
   fill_fast_rect for each pixel of an edge, so a check box took some fifty
   HBlanks. Here a tile's rows go four or eight to an HBlank and whole tiles
   of a row six (vram_rows and vram_span, vram_put.s). */

#include <gb/gb.h>
#include <gb/drawing.h>
#include "rect.h"

#undef box		/* the Chinese build has its own over this one */

void gmode_on(void) __sdcccall(0);
UINT8 draw_colors(void);
void vram_rows(UINT8 *dst, UINT8 n, UINT8 keep, UINT8 b0, UINT8 b1) __sdcccall(0);
void vram_span(UINT8 *dst, UINT8 n, UINT8 b0, UINT8 b1) __sdcccall(0);

/* tables, since a shift by a variable is a loop and *$140 a call */
static const UINT8 from_x[8] = {0xFFU, 0x7FU, 0x3FU, 0x1FU, 0x0FU, 0x07U, 0x03U, 0x01U};
static const UINT8 to_x[8] = {0x80U, 0xC0U, 0xE0U, 0xF0U, 0xF8U, 0xFCU, 0xFEU, 0xFFU};
static UINT8 *const tile_row[18] = {
	(UINT8 *)0x8100U, (UINT8 *)0x8240U, (UINT8 *)0x8380U, (UINT8 *)0x84C0U, (UINT8 *)0x8600U, (UINT8 *)0x8740U,
	(UINT8 *)0x8880U, (UINT8 *)0x89C0U, (UINT8 *)0x8B00U, (UINT8 *)0x8C40U, (UINT8 *)0x8D80U, (UINT8 *)0x8EC0U,
	(UINT8 *)0x9000U, (UINT8 *)0x9140U, (UINT8 *)0x9280U, (UINT8 *)0x93C0U, (UINT8 *)0x9500U, (UINT8 *)0x9640U
};

/* x0 to x1 and y0 to y1, both included, in color index c */
void rect_put(UINT8 x0, UINT8 y0, UINT8 x1, UINT8 y1, UINT8 c)
{
	UINT8 p0 = (c & 1U) ? 0xFFU : 0U;
	UINT8 p1 = (c & 2U) ? 0xFFU : 0U;
	UINT8 ml;		/* the bits of the first tile and of the last */
	UINT8 mr;
	UINT8 n;		/* whole tiles between them */
	UINT8 h;
	UINT8 i;
	UINT8 *row;
	UINT8 *q;

	if((x0 > x1) || (y0 > y1)) return;
	ml = from_x[x0 & 7U];
	mr = to_x[x1 & 7U];
	n = (UINT8)((x1 >> 3) - (x0 >> 3));
	if(n == 0U)
	{
		ml &= mr;
		mr = 0U;
		if(ml == 0xFFU)
		{
			ml = 0U;
			n = 1U;
		}
	}
	else
	{
		n--;
		if(ml == 0xFFU)
		{
			ml = 0U;
			n++;
		}
		if(mr == 0xFFU)
		{
			mr = 0U;
			n++;
		}
	}
	row = tile_row[y0 >> 3] + ((UINT16)(x0 & 0xF8U) << 1) + (UINT8)((y0 & 7U) << 1);
	for(;;)
	{
		h = (UINT8)(8U - (y0 & 7U));
		i = (UINT8)(y1 - y0 + 1U);
		if(h > i) h = i;
		q = row;
		if(ml)
		{
			vram_rows(q, h, (UINT8)~ml, p0 & ml, p1 & ml);
			q += 16U;
		}
		if((h <= 2U) && (n > 2U))
		{
			for(i = 0U; i < h; i++) vram_span(q + (UINT8)(i << 1), n, p0, p1);
			q += (UINT16)n << 4;
		}
		else
		{
			for(i = 0U; i < n; i++)
			{
				vram_rows(q, h, 0U, p0, p1);
				q += 16U;
			}
		}
		if(mr) vram_rows(q, h, (UINT8)~mr, p0 & mr, p1 & mr);
		if(h == (UINT8)(y1 - y0 + 1U)) return;
		row += 0x140U - (UINT8)((y0 & 7U) << 1);
		y0 += h;
	}
}

/* The library's: an outline in the foreground color and, with M_FILL, the
   background color inside it. x1 <= x2 and y1 <= y2 in every call. */
void box(UINT8 x1, UINT8 y1, UINT8 x2, UINT8 y2, UINT8 style) OLDCALL
{
	UINT8 fg;
	UINT8 bg;

	gmode_on();		/* first: it sets the colors */
	bg = draw_colors();
	fg = bg >> 2;
	bg &= 3U;
	if((style == M_FILL) && (fg == bg))
	{
		rect_put(x1, y1, x2, y2, fg);
		return;
	}
	rect_put(x1, y1, x2, y1, fg);
	rect_put(x1, y2, x2, y2, fg);
	rect_put(x1, y1, x1, y2, fg);
	rect_put(x2, y1, x2, y2, fg);
	if(style == M_FILL) rect_put((UINT8)(x1 + 1U), (UINT8)(y1 + 1U), (UINT8)(x2 - 1U), (UINT8)(y2 - 1U), bg);
}

/* The library's, for a line along a row or a column: the kernel has no other */
void line(UINT8 x1, UINT8 y1, UINT8 x2, UINT8 y2) OLDCALL
{
	gmode_on();
	rect_put(x1, y1, x2, y2, (UINT8)(draw_colors() >> 2));
}
