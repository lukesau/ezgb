/* ============================================================================
   browser.c  -  mod: reading a folder for the file list (bank 8)
   ----------------------------------------------------------------------------
   Read_all_DIR was in main.c and stored a folder in the order the card has
   it, folders first. Here it also sorts by name and hides what is not a
   game (docs/browser.md has the 0918 mod's version of both).

   The folder is read once:

     1. every shown entry's record goes to the next free row, in card order,
        and gets a 16-byte key in save RAM bank KEY_BANK: a class byte (0
        folder, 1 starred, 2 file) and 15 upper-cased name characters (14
        with SORT BY PLAYS, after the count)
     2. a table of pointers to the keys, after them in the bank, is heapsorted
     3. each run of equal keys is sorted again by the next 16 characters of
        its names, and so on until the names differ or end (ties_fix)
     4. the records are moved to their rows, each straight to where it goes
        (recs_place)

   After a star or an unstar nothing is read from the card: the keys are
   made again from the records, and 2 to 4 done again (list_resort).

   The list is banks Folder_sram_bank to KEY_BANK - 1 of save RAM, 32 records
   a bank (31 in the Chinese build), so it holds 416 entries (403) where the
   kernel as received held 448.
   A folder with more is cut there and left in card order: a sorted pick of
   whatever came first on the card would look complete when it is not.
   ========================================================================== */

#include <gb/gb.h>
#include <string.h>
#include <gb/drawing.h>

#include "ezgb_hw.h"
#include "main.h"
#include "ff.h"
#include "plays.h"

#pragma bank 8

extern FILINFO fileinfo;
extern DIR dir;
extern TCHAR currentpath[];
extern FM_FILE_FS *pFilename_buffer;
extern UINT16 game_folder_total;
extern UINT8 Read_file_end;
extern UINT8 readdir_fail;
extern UINT8 readdir_stage;

#define KEY_BANK	((UINT8)Work_sram_bank)
#define KEY_LEN		16U
#define LIST_MAX	((UINT16)Num_perBank * (UINT16)(KEY_BANK - Folder_sram_bank))
#define KEYS		((UINT8 *)FlashBase_SRAM)
#define ORDER		((UINT8 **)(FlashBase_SRAM + LIST_MAX * KEY_LEN))	/* the keys in order, by address */

static UINT8 key_a[KEY_LEN];

/* The name the list shows for the entry in fileinfo */
static char *entry_name(void)
{
	return *fileinfo.lfname ? fileinfo.lfname : fileinfo.fname;
}

static UINT8 up(UINT8 c)
{
	if((c >= 'a') && (c <= 'z')) return (UINT8)(c - 0x20U);
	return c;
}

/* 1 when s is the same as t but for case. t is upper case. */
static UINT8 same_name(const char *s, const char *t)
{
	while(*t)
	{
		if(up((UINT8)*s) != (UINT8)*t) return 0U;
		s++;
		t++;
	}
	return (*s == 0) ? 1U : 0U;
}

/* 1 when the name's ending is one of those the list hides */
static UINT8 hidden_ending(const char *fn)
{
	UINT8 n;
	const char *e;

	n = (UINT8)strlen(fn);
	if(n < 4U) return 0U;
	e = fn + n - 4U;
	if(same_name(e, ".GBA")) return 1U;	/* GBA and DS ROMs on a shared card */
	if(same_name(e, ".NDS")) return 1U;
	if(same_name(e, ".SAV")) return 1U;	/* saves: the Jr keeps its own in SAVER */
	if(same_name(e, ".ESV")) return 1U;
	if(same_name(e, ".DAT")) return 1U;	/* kernels */
	return 0U;
}

/* ---- the card's hide list ---- */

extern UINT8 SD_buffer[0x200];
extern FIL gfil;
extern FRESULT f_open_bank(FIL *fp, const TCHAR *path, BYTE mode);
extern FRESULT f_read_bank(FIL *fp, void *buff, UINT btr, UINT *br);
extern FRESULT f_close_bank(FIL *fp);

static UINT8 hide_ok;			/* SD_buffer holds the packed list */
static char hide_path[11];

/* /.ezgbhide in the card's root names files and folders the list leaves
   out, on top of the ones built in (docs/browser.md). One name a line, any
   case:

     RTS            a file or folder with exactly this name, in any folder
     *.bak          any name with this ending
     # a comment    (blank lines are skipped too)

   Its first 510 bytes are read into SD_buffer and packed there in place,
   which nothing else uses while a folder is read: for each name a length
   byte (bit 7: the whole name must match) and the name in lower case, and
   a zero length at the end. A packed line is never longer than the line.
   It is read again for every listing. */
static void hide_load(void)
{
	UINT16 br = 0U;
	UINT16 i = 1U;
	UINT16 o = 0U;
	UINT16 at;
	UINT8 c;
	UINT8 n;
	UINT8 f;

	hide_ok = 0U;
	memcpy(hide_path, "/.ezgbhide", 11U);
	hw_set_page(A000Address_TF);
	if(f_open_bank(&gfil, hide_path, FA_READ) != FR_OK) return;
	/* read one byte in: a packed name has its length in front, so the
	   packing would otherwise write a byte it has not read yet */
	if(f_read_bank(&gfil, SD_buffer + 1, 0x1FEU, &br) != FR_OK) br = 0U;
	f_close_bank(&gfil);
	if(br > 0x1FEU) br = 0x1FEU;
	br++;				/* the end of what was read, as an index */

	while(i < br)
	{
		while((i < br) && ((SD_buffer[i] == ' ') || (SD_buffer[i] == '\t'))) i++;
		f = 0x80U;
		if((i < br) && (SD_buffer[i] == '*'))
		{
			f = 0U;
			i++;
		}
		if((i < br) && (SD_buffer[i] == '#')) f = 0xFFU;	/* a comment: nothing of it is kept */
		at = o++;			/* the length byte; the line had at least this one byte, or ends the file */
		n = 0U;
		for(; i < br; i++)
		{
			c = SD_buffer[i];
			if(c == '\n')
			{
				i++;
				break;
			}
			if((c == '\r') || (f == 0xFFU) || (n == 127U)) continue;
			if((c >= 'A') && (c <= 'Z')) c += 32U;
			SD_buffer[o++] = c;
			n++;
		}
		while(n && ((SD_buffer[o - 1U] == ' ') || (SD_buffer[o - 1U] == '\t')))
		{
			o--;
			n--;
		}
		if((n == 0U) || (f == 0xFFU)) o = at;	/* nothing on the line */
		else SD_buffer[at] = (UINT8)(f | n);
	}
	SD_buffer[o] = 0U;
	hide_ok = 1U;
}

static UINT8 low(UINT8 c)
{
	if((c >= 'A') && (c <= 'Z')) return (UINT8)(c + 32U);
	return c;
}

/* 1 when the card's list has this name */
static UINT8 hide_listed(const char *fn)
{
	const UINT8 *t;
	const UINT8 *p;
	UINT8 len;
	UINT8 n;
	UINT8 i;

	if(!hide_ok) return 0U;
	len = (UINT8)strlen(fn);
	t = SD_buffer;
	while(*t)
	{
		n = (UINT8)(*t & 0x7FU);
		if((n <= len) && (!(*t & 0x80U) || (n == len)))
		{
			p = (const UINT8 *)fn + (len - n);	/* the ending, or the whole name */
			for(i = 0U; i < n; i++) if(low(p[i]) != t[1U + i]) break;
			if(i == n) return 1U;
		}
		t += 1U + n;
	}
	return 0U;
}

/* 0 when the entry in fileinfo is not listed, 1 for a file, 2 for a folder */
static UINT8 lone_scan;		/* entry_class is asked for browser_lone_rom */

static UINT8 entry_class(void)
{
	char *fn;
	UINT8 is_dir;
	UINT8 n;

	if(!files_hide && !lone_scan)
	{
		/* HIDE FILES off: the card as it is. Nothing is left out but the
		   volume label and the folder's . and .. entries, which are not
		   files. */
		if(fileinfo.fattrib & AM_VOL) return 0U;
		if((fileinfo.fname[0] == '.') && ((fileinfo.fname[1] == 0) ||
		   ((fileinfo.fname[1] == '.') && (fileinfo.fname[2] == 0)))) return 0U;
		return (fileinfo.fattrib & AM_DIR) ? 2U : 1U;
	}
	if(fileinfo.fname[0] == '.') return 0U;		/* . and .., and dot files with no long name */
	fn = entry_name();
	if((fn[0] == '.') || (fn[0] == '_')) return 0U;	/* macOS sidecars and the like */
	if(fileinfo.fattrib & (AM_VOL | AM_HID | AM_SYS)) return 0U;

	is_dir = (fileinfo.fattrib & AM_DIR) ? 1U : 0U;
	if(lone_scan)
	{
		/* a card with one game (browser_lone_rom): every file counts but
		   the kernels and the settings, shown in the list or not */
		if(is_dir) return 2U;
		n = (UINT8)strlen(fn);
		if((n >= 4U) && same_name(fn + n - 4U, ".DAT")) return 0U;
		if(same_name(fn, "EZGB.CFG") || same_name(fn, "FLAUNCH.CFG")) return 0U;
		return 1U;
	}
	if(hidden_ending(fn)) return 0U;
	if(same_name(fn, "EZGB.CFG")) return 0U;
	if(same_name(fn, "FLAUNCH.CFG")) return 0U;
	if(same_name(fn, "SAVER")) return 0U;		/* the kernel's save folder, or a file in its way */
	if(hide_listed(fn)) return 0U;			/* the card's own list */
	return is_dir ? 2U : 1U;
}

/* ---- the keys ---- */

static void keys_page(void)
{
	hw_set_page(A000Address_SRAM);
	HW_BANK = KEY_BANK;
}

static UINT8 plays_mode;		/* plays_active() for this listing */

/* The class byte is 0 for a folder, 1 for a starred file and 2 for any
   other file, so stars come right after the folders. With SORT BY PLAYS
   the next byte is 255 less the launches, most played first, and the name
   starts a byte later (docs/stars.md). Returns the fattrib of the record. */
static UINT8 key_store(UINT16 n, UINT8 cls, const char *fn)
{
	UINT8 i = 1U;
	UINT8 c;
	UINT8 launches;
	UINT8 attr = (cls == 2U) ? AM_DIR : 0x20U;

	key_a[0] = (cls == 2U) ? 0U : 2U;
	if((cls != 2U) && plays_mode)
	{
		if(plays_lookup((const UINT8 *)fn, &launches) & 1U)
		{
			key_a[0] = 1U;
			attr = FATTR_STARRED;
		}
		if(plays_mode & 2U)
		{
			key_a[1] = (UINT8)(255U - launches);
			i = 2U;
		}
	}
	for(; i < KEY_LEN; i++)
	{
		c = (UINT8)*fn;
		if(c) fn++;
		key_a[i] = up(c);
	}

	keys_page();
	memcpy(KEYS + n * KEY_LEN, key_a, KEY_LEN);
	return attr;
}

/* 1 when key a comes before key b. Entry n's key is the nth, so keys that are
   the same go by their addresses, which is card order. */
static UINT8 key_less(const UINT8 *a, const UINT8 *b) __naked
{
	(void)a; (void)b;
	__asm
	ld	h, b
	ld	l, c
	ld	b, #16
1$:
	ld	a, (de)
	cp	a, (hl)
	jr	nz, 2$
	inc	de
	inc	hl
	dec	b
	jr	nz, 1$
	ld	a, e
	sub	a, l
	ld	a, d
	sbc	a, h
2$:
	ld	a, #0
	rla
	ret
	__endasm;
}

/* Heapsort of the n pointers from order */
static UINT8 **order;

static void sift(UINT16 root, UINT16 n)
{
	UINT8 **pr = order + root;
	UINT8 **pc;
	UINT8 *v = *pr;
	UINT16 child;

	while(1)
	{
		child = (UINT16)(root * 2U + 1U);
		if(child >= n) break;
		pc = order + child;
		if(((UINT16)(child + 1U) < n) && key_less(pc[0], pc[1]))
		{
			child++;
			pc++;
		}
		if(!key_less(v, *pc)) break;
		*pr = *pc;
		pr = pc;
		root = child;
	}
	*pr = v;
}

static void keys_sort(UINT16 first, UINT16 n)
{
	UINT16 i;
	UINT8 *t;

	if(n < 2U) return;
	keys_page();
	order = ORDER + first;
	i = n >> 1;
	while(i)
	{
		i--;
		sift(i, n);
	}
	i = n;
	while(--i)
	{
		t = order[i];
		order[i] = order[0];
		order[0] = t;
		sift(0U, i);
	}
}

/* ---- records ---- */

static UINT8 list_cut;			/* the folder had more than the list holds: card order */

static UINT8 *rec_at(UINT16 row)
{
	hw_set_page(A000Address_SRAM);
	HW_BANK = Folder_sram_bank + (UINT8)(row / Num_perBank);
	return (UINT8 *)&pFilename_buffer[row % Num_perBank];
}

/* Two records kept aside in work RAM. The names go in SD_buffer and what
   follows them here: with the size the Chinese build keeps, a record is
   longer than half of SD_buffer. */
static struct {
	UINT8 fattrib;
#ifdef LANG_ZH
	UINT32 fsize;
#endif
} aside[2];

#define BUF_NAME(w)	((char *)SD_buffer + ((w) ? 0x100U : 0U))

/* The record of a row to place w aside, and back. Only as much as the name
   is long is copied, not the 254 bytes it has room for. */
static void rec_out(UINT8 w, UINT16 row)
{
	const FM_FILE_FS *e = (const FM_FILE_FS *)rec_at(row);

	strcpy(BUF_NAME(w), (const char *)e->filename);
	aside[w].fattrib = e->fattrib;
#ifdef LANG_ZH
	aside[w].fsize = e->fsize;
#endif
}

static void rec_in(UINT16 row, UINT8 w)
{
	FM_FILE_FS *e = (FM_FILE_FS *)rec_at(row);

	strcpy((char *)e->filename, BUF_NAME(w));
	e->fattrib = aside[w].fattrib;
#ifdef LANG_ZH
	e->fsize = aside[w].fsize;
#endif
}

/* The number of the entry at place i of the order */
static UINT16 key_entry(UINT16 i)
{
	keys_page();
	return (UINT16)(ORDER[i] - KEYS) / KEY_LEN;
}

/* The keys only hold the start of a name. Of the n from place first of the
   order, those that are the same are next to each other: each such run gets
   keys from the characters at `at` in its names, is sorted by them, and is
   then looked at the same way. A run whose names have all ended has the same
   names throughout and stays in card order. */
static void ties_fix(UINT16 first, UINT16 n, UINT8 at)
{
	UINT16 end = first + n;
	UINT16 i;
	UINT16 j;
	UINT8 c;
	UINT8 m;
	UINT8 more;
	const UINT8 *p;

	while(first < end)
	{
		keys_page();
		for(j = first + 1U; j < end; j++)
			if(memcmp(ORDER[j - 1U], ORDER[j], KEY_LEN)) break;
		if(j - first > 1U)
		{
			more = 0U;
			for(i = first; i < j; i++)
			{
				p = rec_at(key_entry(i));
				for(m = at; m && *p; m--) p++;	/* a name that ends before `at` has an empty rest */
				for(m = 0U; m < KEY_LEN; m++)
				{
					c = *p;
					if(c)
					{
						p++;
						more = 1U;
					}
					key_a[m] = up(c);
				}
				keys_page();
				memcpy(ORDER[i], key_a, KEY_LEN);
			}
			if(more)
			{
				keys_sort(first, j - first);
				if(at < (UINT8)(MAX_filename_len - KEY_LEN)) ties_fix(first, j - first, (UINT8)(at + KEY_LEN));
			}
		}
		first = j;
	}
}

/* Each record from the row it was read to, which is its number, to its
   place in the order. A round of rows that take each other's places is gone
   through once, with its first record kept aside; a place that has been
   dealt with gets the pointer of the row it is. */
static void recs_place(UINT16 n)
{
	UINT16 i;
	UINT16 to;
	UINT16 from;

	for(i = 0U; i < n; i++)
	{
		from = key_entry(i);
		if(from == i) continue;
		rec_out(0U, i);
		to = i;
		while(1)
		{
			keys_page();
			ORDER[to] = KEYS + to * KEY_LEN;
			if(from == i) break;
			rec_out(1U, from);
			rec_in(to, 1U);
			to = from;
			from = key_entry(to);
		}
		rec_in(to, 0U);
	}
}

/* The n keys sorted and the records put in their order */
static void list_order(UINT16 n)
{
	UINT16 i;

	keys_page();
	for(i = 0U; i < n; i++) ORDER[i] = KEYS + i * KEY_LEN;
	keys_sort(0U, n);
	ties_fix(0U, n, (plays_mode & 2U) ? KEY_LEN - 2U : KEY_LEN - 1U);
	recs_place(n);
}

/* Opens the folder. 0 when it could not be opened. */
static UINT8 open_dir(void)
{
	UINT8 res;

	hw_set_page(A000Address_TF);
	res = f_opendir(&dir, currentpath);
	if(res != FR_OK)
	{
		readdir_fail = res;
		readdir_stage = 9U;		/* f_opendir inside the scan */
		return 0U;
	}
	return 1U;
}

/* The next listed entry into fileinfo. 0 at the end of the folder or on an
   error, otherwise its class. */
static UINT8 next_entry(UINT8 stage)
{
	UINT8 res;
	UINT8 cls;

	while(1)
	{
		hw_set_page(A000Address_TF);
		res = f_readdir(&dir, &fileinfo);
		if(res != FR_OK)
		{
			/* Not "end of directory": the card stopped answering. */
			readdir_fail = res;
			readdir_stage = stage;
			return 0U;
		}
		if(fileinfo.fname[0] == 0) return 0U;
		cls = entry_class();
		if(cls) return cls;
	}
}

void Read_all_DIR(void) __banked
{
	UINT8 cls;
	UINT8 cut = 0U;
	UINT8 attr;
	FM_FILE_FS *e;
	UINT16 n = 0U;

	game_folder_total = 0;
	Read_file_end = 1;			/* everything is read here: scrolling never touches the card */
	readdir_fail = 0;

	hide_load();
	plays_mode = plays_active();

	if(!open_dir()) return;
	while((cls = next_entry(3U)) != 0U)
	{
		if(n >= LIST_MAX)
		{
			cut = 1U;
			break;
		}
		attr = key_store(n, cls, entry_name());
		e = (FM_FILE_FS *)rec_at(n);
		strcpy((char *)e->filename, entry_name());	/* at most lfsize: it fits */
		e->fattrib = attr;
#ifdef LANG_ZH
		e->fsize = fileinfo.fsize;	/* size column shown by the zh list */
#endif
		n++;
	}
	/* the card stopped answering: the caller reports it and shows no list */
	if(readdir_fail) return;

	game_folder_total = n;
	list_cut = cut;
	if(!cut) list_order(n);

	hw_set_page(A000Address_TF);
	if(cut) cut_box();		/* msgbox.c */
}

/* ---- a card with one game ---- */

/* 1 when the card's root has exactly one file, a .gb or .gbc, whatever
   folders it has: its name is then in lfname_temp (docs/fast-launch.md,
   "A lone ROM"). Kernels (*.dat), the settings file and dot files are not
   counted; a save, a text file or a hidden name beside the game is, as in
   the 0918 mod, so such a card opens the list. */
UINT8 browser_lone_rom(void) __banked
{
	extern TCHAR lfname_temp[];
	extern TCHAR currentpath_temp[];
	UINT8 cls;
	UINT8 files = 0U;
	UINT8 n;
	const char *fn;

	memset(&fileinfo, 0, sizeof(fileinfo));
	fileinfo.lfname = lfname_temp;
	fileinfo.lfsize = MAX_filename_len;
	readdir_fail = 0;
	if(!open_dir()) return 0U;
	lone_scan = 1U;
	while((cls = next_entry(3U)) != 0U)
	{
		if(cls == 2U) continue;
		if(++files > 1U) break;
		fn = entry_name();
		n = (UINT8)strlen(fn);
		if(!(((n > 3U) && same_name(fn + n - 3U, ".GB")) ||
		     ((n > 4U) && same_name(fn + n - 4U, ".GBC"))))
		{
			files = 2U;
			break;
		}
		/* kept aside: the entries read after it go through lfname_temp */
		strcpy(currentpath_temp, fn);
	}
	lone_scan = 0U;
	if(files != 1U) return 0U;
	strcpy(lfname_temp, currentpath_temp);
	return 1U;
}

/* ---- clean names ---- */

/* A name's length as the list draws it (docs/browser.md "Clean names").
   With CLEAN NAMES on a file's name is cut at the first " (" or " [", else
   at its last '.', with blanks before the cut dropped: "Tetris (World)
   (Rev 1).gb" and "Tetris.gb" both show as "Tetris". A name that starts
   with a tag or a dot is left alone, and a folder is never cut. The record
   keeps the whole name: only the drawing is shorter. */
UINT8 name_shown(const FM_FILE_FS *e) __banked
{
	const UINT8 *s = e->filename;
	UINT8 i;
	UINT8 cut = 0xFFU;

	if(tags_hide && (e->fattrib != AM_DIR))
	{
		for(i = 0U; (i < 0xFEU) && s[i]; i++)
		{
			if((i >= 2U) && (s[i - 1U] == ' ') && ((s[i] == '(') || (s[i] == '[')))
			{
				cut = (UINT8)(i - 1U);
				break;
			}
			if((i >= 1U) && (s[i] == '.')) cut = i;
		}
		while((cut != 0xFFU) && (cut > 1U) && (s[cut - 1U] == ' ')) cut--;
		if(cut != 0xFFU) return cut;
	}
	for(i = 0U; (i < 0xFEU) && s[i]; i++) {}
	return i;
}

/* ---- after a star ---- */

/* The cursor goes with the game that was starred (plays.c keeps which): on
   the screen row it was on when the list reaches that far, else as near. */
static void follow(UINT16 *show_offset, UINT8 *file_select)
{
	UINT16 i;
	UINT16 off;
	UINT16 max;
	UINT8 m;

	for(i = 0U; i < game_folder_total; i++)
	{
		m = follow_match(((FM_FILE_FS *)rec_at(i))->filename);
		if(m == 0U) return;
		if(m == 2U)
		{
			max = (game_folder_total > LIST_ROWS) ? (UINT16)(game_folder_total - LIST_ROWS) : 0U;
			off = (i >= *file_select) ? (UINT16)(i - *file_select) : 0U;
			if(off > max) off = max;
			*show_offset = off;
			*file_select = (UINT8)(i - off);
			break;
		}
	}
	follow_clear();
}

/* A game was starred or unstarred, so it has a new place in the list. The
   records are all in save RAM: the keys are made again from them and
   sorted, and the records are moved to their rows, each straight to where
   it goes. Nothing is read from the card. A folder that was cut is in
   card order, and there only the marks change. */
void list_resort(UINT16 *show_offset, UINT8 *file_select) __banked
{
	extern TCHAR lfname_temp[];
	FM_FILE_FS *e;
	UINT16 n = game_folder_total;
	UINT16 i;
	UINT8 r;
	UINT8 launches;
	UINT8 dir_e;

	plays_mode = plays_active();
	if(list_cut)
	{
		for(i = 0U; i < n; i++)
		{
			e = (FM_FILE_FS *)rec_at(i);
			if(e->fattrib == AM_DIR) continue;
			strcpy(lfname_temp, (const char *)e->filename);
			r = plays_lookup((const UINT8 *)lfname_temp, &launches);
			((FM_FILE_FS *)rec_at(i))->fattrib = (r & 1U) ? FATTR_STARRED : 0x20;
		}
	}
	else
	{
		for(i = 0U; i < n; i++)
		{
			e = (FM_FILE_FS *)rec_at(i);
			dir_e = (e->fattrib == AM_DIR) ? 2U : 1U;
			/* a copy: looking the name up maps the table over the record */
			strcpy(lfname_temp, (const char *)e->filename);
			dir_e = key_store(i, dir_e, lfname_temp);
			((FM_FILE_FS *)rec_at(i))->fattrib = dir_e;
		}
		list_order(n);
	}
	follow(show_offset, file_select);
	hw_set_page(A000Address_TF);
}
