/* mod: list rows recolored and moved on the screen (rows.c) */
#ifndef ROWS_H
#define ROWS_H

/* y, ys, yd and n are pixel rows, all multiples of 4 */
void row_recolor(UINT8 y, UINT8 n, UINT8 on) __banked;
void rows_move(UINT8 yd, UINT8 ys, UINT8 n) __banked;

#endif
