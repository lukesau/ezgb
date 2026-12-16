/* ============================================================================
   rows.c  -  mod: list rows changed where they are on the screen (bank 1)
   ----------------------------------------------------------------------------
   The cursor's move recolors two rows and a scroll copies the rows that
   stay, so neither draws text it does not have to. The list's rows are 20
   tiles wide and start and end on a multiple of 4 pixel rows.

   Every batch starts at the beginning of mode 0 with interrupts off. From
   there to the next mode 3 is 71 cycles, the wait is up to 12 late, and a
   batch is 55 at most. After it the next wait has to start before that
   mode 3 ends, 43 cycles later, or it loses a line.
   ========================================================================== */

#include <gb/gb.h>

#include "rows.h"
#include "ezcfg.h"

#pragma bank 1

static UINT8 *line_at(UINT8 y)
{
	return (UINT8 *)(UINT16)(0x8100U + (UINT16)(y >> 3) * 0x140U + (UINT16)((y & 7U) << 1));
}

/* Copies 4 pixel rows of 20 tiles, a tile's 8 bytes a batch.
   Frame (sdcccall 0): +2 dst  +4 src.

   SYNC, which the functions below use too, is font12.c's wait (blit_cols has
   why a batch from line 143 on waits with interrupts on): it ends in mode 0
   just begun, or in VBlank with a line or more left, interrupts off. */
static void move4(UINT8 *dst, const UINT8 *src) __naked __sdcccall(0)
{
	(void)dst; (void)src;
	__asm
	.macro	SYNC ?again, ?wait, ?vb, ?m3, ?m0, ?go
again:
	di
	ldh	a, (#0xff41)
	and	#3
	cp	#1
	jr	nz, wait
	ldh	a, (#0xff44)
	cp	#144
	jr	c, wait
	cp	#152
	jr	c, go
wait:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, m3
	ei
vb:
	ldh	a, (#0xff44)
	cp	#143
	jr	c, again
	cp	#145
	jr	c, vb
	cp	#151
	jr	c, again
	jr	vb
m3:
	ldh	a, (#0xff41)
	and	#3
	cp	#3
	jr	nz, m3
m0:
	ldh	a, (#0xff41)
	and	#3
	jr	nz, m0
go:
	.endm

	ldhl	sp, #2
	ld	a, (hl+)
	ld	e, a
	ld	a, (hl+)
	ld	d, a
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	ld	b, #20
1$:
	SYNC
	.rept	7
	ld	a, (hl+)
	ld	(de), a
	inc	e
	.endm
	ld	a, (hl+)
	ld	(de), a
	ei
	ld	a, l
	add	#8
	ld	l, a
	jr	nc, 2$
	inc	h
2$:
	ld	a, e
	add	#9
	ld	e, a
	jr	nc, 3$
	inc	d
3$:
	dec	b
	jr	nz, 1$
	ret
	__endasm;
}

/* Copies a tile row, $140 bytes in one piece, 10 a batch.
   Frame (sdcccall 0): +2 dst  +4 src. */
static void move8(UINT8 *dst, const UINT8 *src) __naked __sdcccall(0)
{
	(void)dst; (void)src;
	__asm
	ldhl	sp, #2
	ld	a, (hl+)
	ld	e, a
	ld	a, (hl+)
	ld	d, a
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	ld	b, #32
1$:
	SYNC
	.rept	5
	ld	a, (hl+)
	ld	(de), a
	inc	e
	ld	a, (hl+)
	ld	(de), a
	inc	de
	.endm
	ei
	dec	b
	jr	nz, 1$
	ret
	__endasm;
}

/* The pixel rows from ys, n of them, copied to yd: the order is the one that
   reads a row before it is written over */
void rows_move(UINT8 yd, UINT8 ys, UINT8 n) __banked
{
	UINT8 down = (yd > ys) ? 1U : 0U;
	UINT8 k;

	if(down)
	{
		yd += n;
		ys += n;
	}
	while(n)
	{
		k = (((yd | ys) & 7U) || (n < 8U)) ? 4U : 8U;
		if(down)
		{
			yd -= k;
			ys -= k;
		}
		if(k == 8U) move8(line_at(yd), line_at(ys));
		else move4(line_at(yd), line_at(ys));
		if(!down)
		{
			yd += k;
			ys += k;
		}
		n -= k;
	}
}

/* 4 pixel rows of 20 tiles recolored. With g a row's glyph pixels, a plain
   row is g in both planes and the bar, the background color on index 3, 1 or
   2 (acc_idx), is ~g in the planes of that index and 0 in the other.

   how: 0 ~ both planes: index 3, both ways
        1 bar in index 1         2 plain again
        3 bar in index 2         4 plain again
   Index 1 is DV's, whose plain rows have their icon, the first 12 pixels, in
   index 2. Frame (sdcccall 0): +2 p  +4 how. */
static void color4(UINT8 *p, UINT8 how) __naked __sdcccall(0)
{
	(void)p; (void)how;
	__asm
	.macro	NEXT_TILE loop, ?same
	ei
	ld	a, l
	add	#8
	ld	l, a
	jr	nc, same
	inc	h
same:
	dec	b
	jp	nz, loop
	.endm

	ldhl	sp, #4
	ld	b, (hl)
	ldhl	sp, #2
	ld	a, (hl+)
	ld	h, (hl)
	ld	l, a
	ld	a, b
	ld	b, #20
	or	a
	jp	z, color4_0
	dec	a
	jp	z, color4_1
	dec	a
	jp	z, color4_2
	dec	a
	jp	z, color4_3
	jp	color4_4
color4_0:
	SYNC
	.rept	8
	ld	a, (hl)
	cpl
	ld	(hl+), a
	.endm
	NEXT_TILE color4_0
	ret
color4_1:
	SYNC
	.rept	4
	inc	l
	ld	a, (hl)
	cpl
	ld	(hl), #0
	dec	l
	ld	(hl+), a
	inc	hl
	.endm
	NEXT_TILE color4_1
	ret
color4_2:
	SYNC
	.rept	4
	ld	a, (hl)
	cpl
	ld	(hl), #0
	inc	l
	ld	(hl+), a
	.endm
	ei
	ld	a, l
	add	#8
	ld	l, a
	jr	nc, color4_2b
	inc	h
color4_2b:
	SYNC
	.rept	4
	ld	a, (hl)
	cpl
	ld	c, a
	and	#0x0F
	ld	(hl+), a
	ld	(hl), c
	inc	hl
	.endm
	ei
	ld	a, l
	add	#8
	ld	l, a
	jr	nc, color4_2c
	inc	h
color4_2c:
	ld	b, #18
color4_2d:
	SYNC
	.rept	4
	ld	a, (hl)
	cpl
	ld	(hl+), a
	ld	(hl+), a
	.endm
	NEXT_TILE color4_2d
	ret
color4_3:
	SYNC
	.rept	4
	xor	a
	ld	(hl+), a
	ld	a, (hl)
	cpl
	ld	(hl+), a
	.endm
	NEXT_TILE color4_3
	ret
color4_4:
	SYNC
	.rept	4
	inc	l
	ld	a, (hl)
	cpl
	ld	(hl-), a
	ld	(hl+), a
	inc	hl
	.endm
	NEXT_TILE color4_4
	ret
	__endasm;
}

/* The list row of n pixel rows from y under the cursor (on), or plain again.
   It must show what row_draw or list8_row drew, in the other color. */
void row_recolor(UINT8 y, UINT8 n, UINT8 on) __banked
{
	UINT8 how = acc_idx ? (UINT8)((acc_idx << 1) - (on ? 1U : 0U)) : 0U;

	for(; n; n -= 4U, y += 4U) color4(line_at(y), how);
}
