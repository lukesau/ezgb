/* rect.c: filled rectangles, batched */
#ifndef RECT_H
#define RECT_H

#include <gb/gb.h>

void gmode_on(void) __sdcccall(0);
void rect_put(UINT8 x0, UINT8 y0, UINT8 x1, UINT8 y1, UINT8 c);

#endif
