/* ============================================================================
   list12.c  -  mod: the file list in the 12px font (bank 13)
   ----------------------------------------------------------------------------
   What Show_filename, Refresh_filename and Filename_loop do when the font
   is 12px (ui_font): ten rows of 12 pixels from y 20, under the tab strip,
   each an icon and the name. The selected row is drawn inverted, ink 0 on
   paper 3, which the renderer flushes with plain writes and which reads on
   an original Game Boy. A folder shows by its icon, with no DIR tag, and a
   name is as long as CLEAN NAMES makes it (name_shown, browser.c).
   ========================================================================== */

#include <gb/gb.h>
#include <gb/drawing.h>
#include <string.h>

#include "ezgb_hw.h"
#include "main.h"
#include "ff.h"
#include "font12.h"
#include "ezcfg.h"
#include "list12.h"
#include "rows.h"
#include "plays.h"

extern void fill_fast_rect(UINT8 x0, UINT8 y0, UINT8 x1, UINT8 y1, UINT8 bg) __banked;

#pragma bank 14	/* font12.c and its three glyph sets fill bank 13 */

extern FM_FILE_FS *pFilename_buffer;
extern UINT16 game_folder_total;
extern void _ultoa(unsigned long value, char *string, unsigned char radix) __banked;

#define LIST_Y		20U
#define ROW_PITCH	12U
#define NAME_MAX	(FONT12_MAX - 2U)	/* characters of a name in one string */

static UINT8 up(UINT8 c)
{
	if((c >= 'a') && (c <= 'z')) return (UINT8)(c - 0x20U);
	return c;
}

/* The record of entry n, with its bank of save RAM mapped */
static FM_FILE_FS *entry(UINT16 n)
{
	HW_BANK = Folder_sram_bank + (UINT8)(n / Num_perBank);
	return &pFilename_buffer[n % Num_perBank];
}

/* The icon for a record, and in *shown the length of its name as drawn
   (name_shown, browser.c) */
static UINT8 icon_of(const FM_FILE_FS *e, UINT8 *shown)
{
	const UINT8 *nm = e->filename;
	UINT8 n = (UINT8)strlen((const char *)nm);

	*shown = name_shown(e);
	if(e->fattrib == AM_DIR) return F12_FOLDER;
	if(e->fattrib == FATTR_STARRED) return F12_STAR;	/* a star in place of the cart (plays.c) */
	if((n > 3U) && (nm[n - 3U] == '.') && (up(nm[n - 2U]) == 'G') && (up(nm[n - 1U]) == 'B')) return F12_GB;
	if((n > 4U) && (nm[n - 4U] == '.') && (up(nm[n - 3U]) == 'G') && (up(nm[n - 2U]) == 'B') &&
	   (up(nm[n - 1U]) == 'C')) return F12_GBC;
	/* text the viewer opens (textview.c) gets the page */
	if((n > 3U) && (nm[n - 3U] == '.') && (up(nm[n - 2U]) == 'M') && (up(nm[n - 1U]) == 'D')) return F12_SAV;
	if((n > 4U) && (nm[n - 4U] == '.'))
	{
		UINT8 a = up(nm[n - 3U]);
		UINT8 b = up(nm[n - 2U]);
		UINT8 c = up(nm[n - 1U]);

		if(((a == 'T') && (b == 'X') && (c == 'T')) || ((a == 'I') && (b == 'N') && (c == 'I')) ||
		   ((a == 'C') && (b == 'F') && (c == 'G'))) return F12_SAV;
	}
	return F12_FILE;
}

/* One row: the icon, then the name from character `from`, wrapping round
   with three spaces between the end and the start when the name scrolls */
static void row_draw(UINT16 n, UINT8 line, UINT8 selected, UINT8 from)
{
	UINT8 s[FONT12_MAX + 1U];
	FM_FILE_FS *e = entry(n);
	UINT8 shown;
	UINT8 i;
	UINT8 pos;

	s[0] = icon_of(e, &shown);
	pos = from;
	for(i = 0U; i < NAME_MAX; i++)
	{
		if(pos < shown) s[i + 1U] = e->filename[pos];
		else if(!from) break;				/* not scrolling: the name ends here */
		else if(pos < (UINT8)(shown + 3U)) s[i + 1U] = ' ';
		else
		{
			pos = 0U;
			s[i + 1U] = e->filename[0];
		}
		pos++;
	}
	s[i + 1U] = 0U;
	font12_draw(s, 0U, (UINT8)(LIST_Y + line * ROW_PITCH), selected ? F12_INVERSE : F12_NORMAL);
}

/* The character the selected row's name was last scrolled to, $FF when it has
   not moved (list12_loop) */
static UINT8 scrolled = 0xFFU;

/* The row the cursor leaves, entry n: recolored, or drawn when its name is
   not at its start */
static void row_plain(UINT16 n, UINT8 line)
{
	if(scrolled && (scrolled != 0xFFU)) row_draw(n, line, 0U, 0U);
	else row_recolor((UINT8)(LIST_Y + line * ROW_PITCH), ROW_PITCH, 0U);
}

/* The position in the folder, at the right of the tab strip: n/total when
   total/total fits right of HELP, else n alone. Which it is, and where it
   starts, hold for the whole folder, so the number does not move and the
   total does not come and go. */
static UINT8 count_x;			/* where the number starts */
static UINT8 count_both;		/* n/total, not n alone */

static void counter(UINT16 n)
{
	UINT8 s[12];
	UINT8 len;

	_ultoa((unsigned long)n + 1UL, (char *)s, 10u);
	if(count_both)
	{
		len = (UINT8)strlen((char *)s);
		s[len] = '/';
		_ultoa((unsigned long)game_folder_total, (char *)s + len + 1U, 10u);
	}
	font12_draw(s, count_x, 0U, F12_NORMAL);	/* painted to the screen's edge */
}

/* For a page drawn whole: its place found again and what is left of it
   cleared, then the number */
static void counter_new(UINT16 n)
{
	UINT8 s[12];
	UINT8 len;
	UINT8 w;

	_ultoa((unsigned long)game_folder_total, (char *)s, 10u);
	len = (UINT8)strlen((char *)s);
	s[len] = '/';
	memcpy(s + len + 1U, s, len);
	s[len + len + 1U] = 0U;
	w = font12_end(s, 0U);
	count_both = 1U;
	if(w > 44U)
	{
		count_both = 0U;
		s[len] = 0U;			/* the total alone is as wide as any number */
		w = font12_end(s, 0U);
	}
	count_x = (UINT8)(160U - w);
	/* not a literal: font12.c is in another bank and would read its own
	   bytes at this one's address */
	s[0] = 0U;
	font12_draw(s, 116U, 0U, F12_NORMAL);
	counter(n);
}

/* DrawGB for the 12px font. The strip is the 12 pixel rows from y 0 with a
   two pixel rule under it, and the page starts at y 16. page is DrawGB's:
   0 to 2 draw the strip with that tab inverted (0 clears the strip only, 1
   and 2 the page under it), 3 clears the page and leaves the strip, 4
   clears everything and draws the rule alone. */
void tabs12(UINT8 page) __banked
{
	/* the first label starts at the screen's edge: from x 2 it left two
	   columns of an inverted SD tab unpainted */
	static const UINT8 at[3] = {0U, 30U, 68U};
	UINT8 s[13];
	UINT8 i;

	color(BLACK, WHITE, SOLID);
	if(page == 3U)
	{
		fill_fast_rect(0U, 16U, 159U, 143U, 0U);
		return;
	}
	if(page == 4U) fill_fast_rect(0U, 0U, 159U, 143U, 0U);
	else if(page) fill_fast_rect(0U, 16U, 159U, 143U, 0U);
	fill_fast_rect(0U, 12U, 159U, 13U, acc_idx ? acc_idx : 3U);	/* the rule, in the theme's accent */
	if(page == 4U) return;

	if(pick_rom && (page == 0U))
	{
		/* the list is up to pick the fast launch game: no tabs to go to */
		memcpy(s, " PICK A ROM ", 13U);
		font12_draw(s, 0U, 0U, F12_INVERSE);
		i = font12_end(s, 0U);
		s[0] = ' ';
		s[1] = 0U;
		font12_draw(s, i, 0U, F12_NORMAL);
		return;
	}
	/* each label paints its row to the right edge, so they go left to
	   right, and a blank after the last ends an inverted HELP */
	for(i = 0U; i < 3U; i++)
	{
		if(i == 0U) memcpy(s, " SD ", 5U);
		else if(i == 1U) memcpy(s, " SET ", 6U);
		else memcpy(s, " HELP", 6U);
		font12_draw(s, at[i], 0U, (i == page) ? F12_INVERSE : F12_NORMAL);
	}
	s[0] = ' ';
	s[1] = 0U;
	font12_draw(s, 110U, 0U, F12_NORMAL);
}

void list12_show(UINT16 show_offset, UINT16 file_select) __banked
{
	UINT16 need;
	UINT8 line;

	need = (show_offset >= game_folder_total) ? 0U : (UINT16)(game_folder_total - show_offset);
	if(need > LIST12_ROWS) need = LIST12_ROWS;
	/* the row under the cursor first: it is what is being looked for, and
	   the rest of the page takes a while */
	if((UINT8)file_select < (UINT8)need) row_draw((UINT16)(show_offset + file_select), (UINT8)file_select, 1U, 0U);
	counter_new((UINT16)(show_offset + file_select));
	for(line = 0U; line < (UINT8)need; line++)
		if(line != (UINT8)file_select) row_draw((UINT16)(show_offset + line), line, 0U, 0U);
}

/* The list scrolled from old_offset to show_offset with the cursor on its
   row (the top one going up, the bottom one going down), a full page on
   screen. The rows that stay are moved in VRAM (rows.c), which is a fifth
   of the time drawing them takes. The row the cursor was on is drawn plain
   before the move, so the highlight is never on two rows; then the row
   under the cursor is drawn and the other rows the move uncovered. */
void list12_scroll(UINT16 old_offset, UINT16 show_offset, UINT16 file_select) __banked
{
	UINT8 sel = (UINT8)file_select;
	UINT8 d;
	UINT8 r;

	if(show_offset > old_offset)
	{
		d = (UINT8)(show_offset - old_offset);
		if((d >= LIST12_ROWS) || (sel != LIST12_ROWS - 1U))
		{
			list12_show(show_offset, file_select);
			return;
		}
		row_plain((UINT16)(old_offset + sel), sel);
		rows_move(LIST_Y, (UINT8)(LIST_Y + d * ROW_PITCH), (UINT8)((LIST12_ROWS - d) * ROW_PITCH));
		row_draw((UINT16)(show_offset + sel), sel, 1U, 0U);
		counter((UINT16)(show_offset + sel));
		for(r = (UINT8)(sel - d + 1U); r < sel; r++) row_draw((UINT16)(show_offset + r), r, 0U, 0U);
		return;
	}
	d = (UINT8)(old_offset - show_offset);
	if((d == 0U) || (d >= LIST12_ROWS) || (sel != 0U))
	{
		list12_show(show_offset, file_select);
		return;
	}
	row_plain(old_offset, 0U);
	rows_move((UINT8)(LIST_Y + d * ROW_PITCH), LIST_Y, (UINT8)((LIST12_ROWS - d) * ROW_PITCH));
	row_draw(show_offset, 0U, 1U, 0U);
	counter(show_offset);
	for(r = 1U; r < d; r++) row_draw((UINT16)(show_offset + r), r, 0U, 0U);
}

/* The cursor moved one row: updown 2 is down, 3 is up */
void list12_refresh(UINT16 show_offset, UINT16 file_select, UINT8 updown) __banked
{
	UINT8 sel = (UINT8)file_select;
	UINT8 was = (updown == 2U) ? (UINT8)(sel - 1U) : (UINT8)(sel + 1U);

	row_plain((UINT16)(show_offset + was), was);
	row_recolor((UINT8)(LIST_Y + sel * ROW_PITCH), ROW_PITCH, 1U);
	counter((UINT16)(show_offset + sel));
}

/* The selected row's name scrolls when it does not fit: after half a second,
   one character every five frames */
void list12_loop(UINT32 shift, UINT16 show_offset, UINT16 file_select) __banked
{
	UINT8 s[FONT12_MAX + 1U];
	FM_FILE_FS *e;
	UINT8 shown;
	UINT8 from;
	UINT8 i;

	if(shift <= 30UL)
	{
		scrolled = 0xFFU;
		return;
	}
	e = entry((UINT16)(show_offset + file_select));
	s[0] = icon_of(e, &shown);
	for(i = 0U; (i < NAME_MAX) && (i < shown); i++) s[i + 1U] = e->filename[i];
	s[i + 1U] = 0U;
	/* it fits when every character was placed: then it stays as it is */
	if((shown <= NAME_MAX) && (font12_fit(s, 0U) == (UINT8)(shown + 1U))) return;

	from = (UINT8)(((shift - 30UL) / 5UL) % (UINT32)(shown + 3U));
	if(from == scrolled) return;
	scrolled = from;
	/* from 0 is the name from its start, which row_draw takes as "not
	   scrolling": the row then ends with the name, which is what it showed
	   before the scroll began */
	row_draw((UINT16)(show_offset + file_select), (UINT8)file_select, 1U, from);
}

/* GBDK's foreground and background color, as ink * 4 + paper (vram_put.s) */
UINT8 draw_colors(void);

/* How wide s is: the pen's advance can be less than the last glyph needs,
   so it is widened until every glyph is placed */
static UINT8 width12(const UINT8 *s)
{
	UINT8 n = (UINT8)strlen((const char *)s);
	UINT8 w = font12_end(s, 0U);

	if(n > FONT12_MAX) n = FONT12_MAX;
	while((w < 160U) && (font12_fit(s, (UINT8)(160U - w)) < n)) w++;
	return w;
}

/* Draw_Text in the 12px font. The callers lay their text out in 8 pixel
   cells: column x and row y are that cell, and the field is len cells
   wide (17 when len is 0, as Draw_Text pads). The text is 12 pixels tall
   from the top of the row, in the colors color() last set, and what is
   right of the field stays. */
void text12(const UINT8 *s, UINT8 len, UINT8 x, UINT8 y) __banked
{
	UINT8 w = len ? len : 17U;
	UINT8 xe;
	UINT8 py;
	UINT8 i;
	UINT8 j;
	UINT8 left[21];

	if(x >= 20U) return;
	xe = ((UINT8)(x + w) >= 20U) ? 160U : (UINT8)((x + w) << 3);
	py = (UINT8)(y << 3);
	if(py > 132U) py = 132U;		/* the last row would run off the screen */
	/* A row of two buttons, "[B]back      [A]ok": the callers space them
	   apart for 8 pixel cells. Here the first is at the left of the field
	   and the second against its right edge, whatever the font's widths. */
	if(s[0] == '[')
	{
		for(i = 1U; (i < 20U) && s[i] && !((s[i] == ' ') && (s[i + 1U] == ' ')); i++) ;
		if((i < 20U) && s[i])
		{
			for(j = i; s[j] == ' '; j++) ;
			if(s[j] == '[')
			{
				memcpy(left, s, i);
				left[i] = 0U;
				font12_field(left, (UINT8)(x << 3), py, draw_colors(), xe);
				/* the second without the blanks a caller padded it with */
				for(i = 0U; (i < 20U) && s[j + i]; i++) left[i] = s[j + i];
				while(i && (left[i - 1U] == ' ')) i--;
				left[i] = 0U;
				w = width12(left);
				if(w < (UINT8)(xe - (x << 3))) font12_field(left, (UINT8)(xe - w), py, draw_colors(), xe);
				return;
			}
		}
	}
	font12_field(s, (UINT8)(x << 3), py, draw_colors(), xe);
}

/* s centered on the screen at pixel row y, the whole row painted */
void text12_center(const UINT8 *s, UINT8 y) __banked
{
	UINT8 e[1];
	UINT8 w = width12(s);

	e[0] = 0U;
	font12_draw(e, 0U, y, draw_colors());
	font12_draw(s, (UINT8)(80U - (w >> 1)), y, draw_colors());
}

/* The SET tab's date and time, at row 5: 2026/11/24 16:04:59. t is indexed
   as RTC.h's _SEC to _YEAR, BCD when bcd is set. hot is the field being
   set (0 the year to 5 the seconds), drawn inverted, or $FF.

   Each field has its place and only a field whose number or highlight
   changed is drawn, so the line does not blink as the seconds go by:
   clock12_reset draws the separators and marks every field to be drawn.

   The places are set by hand for the proportional font, whose digits are a
   fixed 7 pixels in 9 and whose slash leans across 6: the slashes and
   colons sit a pixel from the digits each side. The 6 pixel fonts are a
   grid. */
static const UINT8 clk_x12[6] = {0U, 42U, 66U, 90U, 111U, 132U};
static const UINT8 clk_sep12[4] = {35U, 59U, 107U, 128U};
static const UINT8 clk_x6[6] = {0U, 30U, 48U, 66U, 84U, 102U};
static const UINT8 clk_sep6[4] = {24U, 42U, 78U, 96U};
static UINT8 clk_old[6];
static UINT8 clk_hot;

static UINT8 clk_new;

void clock12_reset(void) __banked
{
	clk_new = 1U;
}

/* v as two digits at s, the first at pixel x */
static void clock_digits(UINT8 *s, UINT8 *xs, UINT8 v, UINT8 x, UINT8 dw)
{
	UINT8 d;

	for(d = '0'; v >= 10U; v -= 10U) d++;
	s[0] = d;
	s[1] = (UINT8)('0' + v);
	xs[0] = x;
	xs[1] = (UINT8)(x + dw);
}

void clock12(const UINT8 *t, UINT8 bcd, UINT8 hot) __banked
{
	static const UINT8 idx[6] = {6U, 5U, 3U, 2U, 1U, 0U};
	static const UINT8 mask[6] = {0xFFU, 0x1FU, 0x3FU, 0x3FU, 0x7FU, 0x7FU};
	const UINT8 *fx = (ui_font == 1U) ? clk_x12 : clk_x6;
	const UINT8 *sx = (ui_font == 1U) ? clk_sep12 : clk_sep6;
	UINT8 dw = (ui_font == 1U) ? 9U : 6U;		/* a digit's advance */
	UINT8 s[19];
	UINT8 xs[18];
	UINT8 v[6];
	UINT8 i;
	UINT8 x;
	UINT8 n;

	for(i = 0U; i < 6U; i++)
	{
		x = t[idx[i]];
		if(bcd)
		{
			x &= mask[i];
			n = x >> 4;
			x = (UINT8)((x & 0x0FU) + (n << 3) + (n << 1));
		}
		v[i] = x;
	}
	if(clk_new)
	{
		/* the page was drawn: the line in one go, where eleven fields one
		   by one took a quarter of a second */
		clk_new = 0U;
		clk_hot = 0xFFU;
		clock_digits(s, xs, 20U, fx[0], dw);
		clock_digits(s + 2U, xs + 2U, v[0], (UINT8)(fx[0] + dw + dw), dw);
		for(i = 1U; i < 6U; i++) clock_digits(s + 2U + i + i, xs + 2U + i + i, v[i], fx[i], dw);
		for(i = 0U; i < 4U; i++)
		{
			s[14U + i] = (i < 2U) ? '/' : ':';
			xs[14U + i] = sx[i];
		}
		s[18] = 0U;
		font12_at(s, xs, 40U, F12_NORMAL);
		for(i = 0U; i < 6U; i++) clk_old[i] = v[i];
	}
	for(i = 0U; i < 6U; i++)
	{
		if((v[i] == clk_old[i]) && ((i == hot) == (i == clk_hot))) continue;
		clk_old[i] = v[i];
		x = fx[i];
		n = 0U;
		if(i == 0U)
		{
			clock_digits(s, xs, 20U, x, dw);
			n = 2U;
		}
		clock_digits(s + n, xs, v[i], x, dw);
		n += 2U;
		s[n] = 0U;
		/* the field ends where its last digit's ink does */
		font12_field(s, x, 40U, (i == hot) ? F12_INVERSE : F12_NORMAL,
		             (UINT8)(x + n * dw - ((ui_font == 1U) ? 2U : 0U)));
	}
	clk_hot = hot;
}

/* The recent list in the 12px fonts: Show_recent_list's rows, nine of 12
   pixels from y 20, the selected one inverted. The list holds up to 14, so
   the nine are a window that follows the cursor. The records are full
   paths in save RAM bank Work_sram_bank; the name alone is shown. */
#define RECENT12_ROWS	9U

static UINT8 recent_top;

/* Entry i's row. clear: the row is blank already, so only the tiles the name
   is on are drawn */
static void recent12_row(UINT8 i, UINT8 colors, UINT8 clear)
{
	UINT8 s[FONT12_MAX + 1U];
	const UINT8 *p;
	const UINT8 *nm;
	UINT8 n;

	HW_BANK = Work_sram_bank;
	hw_set_page(A000Address_SRAM);
	p = pFilename_buffer[i].filename;
	nm = p;
	while(*p) if(*p++ == '/') nm = p;
	for(n = 0U; (n < (FONT12_MAX - 1U)) && nm[n]; n++) s[n] = nm[n];
	s[n] = 0U;
	n = 160U;
	if(clear)
	{
		n = (UINT8)((font12_end(s, 0U) + 7U) & 0xF8U);
		if(n > 160U) n = 160U;
	}
	font12_field(s, 0U, (UINT8)(LIST_Y + (UINT8)(i - recent_top) * ROW_PITCH), colors, n);
}

/* The whole list, on a screen DrawGB(4) has cleared */
void recent12_show(UINT8 count, UINT8 sel) __banked
{
	UINT8 i;

	if(sel < recent_top) recent_top = sel;
	if(sel >= (UINT8)(recent_top + RECENT12_ROWS)) recent_top = (UINT8)(sel - (RECENT12_ROWS - 1U));
	recent12_row(sel, F12_INVERSE, 0U);
	for(i = recent_top; (i < count) && (i < (UINT8)(recent_top + RECENT12_ROWS)); i++)
		if(i != sel) recent12_row(i, F12_NORMAL, 1U);
}

/* The cursor went from entry old to the one next to it. When that is
   outside the window, the rows that stay are moved in VRAM, as list12_scroll
   does. */
void recent12_move(UINT8 count, UINT8 old, UINT8 sel) __banked
{
	(void)count;
	recent12_row(old, F12_NORMAL, 0U);
	if(sel < recent_top)
	{
		recent_top = sel;
		rows_move(LIST_Y + ROW_PITCH, LIST_Y, (RECENT12_ROWS - 1U) * ROW_PITCH);
	}
	else if(sel >= (UINT8)(recent_top + RECENT12_ROWS))
	{
		recent_top++;
		rows_move(LIST_Y, LIST_Y + ROW_PITCH, (RECENT12_ROWS - 1U) * ROW_PITCH);
	}
	recent12_row(sel, F12_INVERSE, 0U);
}
