/* ============================================================================
   ezcfg.c  -  mod: /EZGB.CFG, the settings file (bank 2)
   ----------------------------------------------------------------------------
   The same file the 0918 mod keeps (docs/ezgb-cfg.md): key=value lines in
   the first sector of /EZGB.CFG, padded with spaces to 512 bytes. This
   kernel knows these keys:

     RTC=2026-11-24 12:35:51   the last good reading of the clock chip
     AUTOSAVE=1                a copy of the SET tab's AUTO SAVE box
     RTCSD=0                   turns the clock backup off
     RTCCAL=10,14              the clock's drift: every 10 days it runs it
                               is given 14 seconds, taken off when negative.
                               Typed in, or written by the question after a
                               TIME SET (rtccal.c)
     RTCREF=2026-12-02 10:15:32 +4 1
                               when the clock was last right, the seconds
                               put in since, and 1 for a TIME SET
     BOOTROM=1                 every launch resets through the boot ROM
     SGB=1                     SGB BOOT: turns the record in save RAM on (0: off)
                               at the next boot. Written only when the file
                               already has the key
     THEME=1                   the colors: 0 light, 1 dark, 2 red, 3 green,
                               4 purple, 5 blue, 6 custom, 7 DV (docs/themes.md)
     TAGS=1                    full names. 0 or no key cuts them at their tags
                               (CLEAN NAMES)
     HIDE=0                    the card as it is: nothing left out of the
                               list. No key hides what browser.c hides
                               (HIDE FILES)
     DAILYBACKUP=1             keep a dated copy of a save on the day's first
                               backup (savemgr.c)
     COLORS=1E2A44,F2D7A0      the custom theme (6): background, text and,
                               as a third, the highlight
     UI=12                     the font: 8 (or no key) the 8px console font, 12
                               the proportional 12px one, EZF EZ Flash's
                               6x12 one in the same layout. SLIM, the 0918
                               mod's third, is 12 here and stays SLIM in
                               the file
     FLAUNCH=/Pokemon/Red.gb   the game to start at power-on, off when the
                               value starts with #

   Both live on the coin cell otherwise, and a dead cell loses them. Lines
   with any other key are kept as they are, so a card can go between this
   kernel and the 0918 mod, which has more keys.

   The file is read into SD_buffer and rewritten from it, so nothing here
   may run while SD_buffer holds something else: boot, the SET tab, and a
   launch before the ROM's header is read.
   ========================================================================== */

#include <gb/gb.h>
#include <gb/drawing.h>
#include <string.h>

#include "ezgb_hw.h"
#include "main.h"
#include "ff.h"
#include "Bank_fun.h"
#include "ezcfg.h"
#include "plays.h"
#include "font12.h"
#include "rtccal.h"

/* bank 2, or bank 8 in the Chinese build, whose bank 2 is full of its own
   text code */
#ifdef LANG_ZH
#pragma bank 8
#else
#pragma bank 2
#endif

extern UINT8 SD_buffer[0x200];
extern FIL gfil;

#define CFG_SIZE	0x200U

/* what the file had, or has been given since */
UINT8 cfg_dry;				/* main() saw BATTERY DRY on this boot */
static UINT8 cfg_have_rtc;
static UINT8 cfg_have_autosave;
UINT8 cfg_rtcsd;				/* 0: the clock backup is off */
static UINT8 cfg_autosave;
static UINT8 cfg_rtc[6];		/* year (two digits), month, day, hour, minute, second */
UINT8 cfg_bootrom;			/* BOOTROM=1 */
UINT8 cfg_theme;				/* THEME=, as the file has it */
UINT8 cfg_ui;				/* UI=: 0 is 8 or no key, 1 is 12, 2 is SLIM, 3 is EZF */
UINT8 tags_hide;			/* CLEAN NAMES: 0 with TAGS= set to anything but 0 */
UINT8 files_hide;			/* HIDE FILES: 0 with HIDE=0 */
UINT8 cfg_daily;			/* DAILYBACKUP=1 (savemgr.c) */
UINT8 sgb_auto;				/* our stage1 handles the SGB: the SET tab has no SGB BOOT row */
UINT8 pick_rom;				/* the list is up for GAME: to take a game from (sdlist.c) */
UINT8 tab_to_sd;				/* START on the SET tab: the SD tab is next, not HELP */
UINT8 cfg_can_jump;			/* this console can start a game without the boot ROM */
UINT8 fw_mod[2];			/* the firmware mod's version, 0, 0 for none given */
UINT8 fw_bad_load;			/* a ROM load's longest run in sectors on a firmware that may lose bytes, else 0 (fw_detect) */
UINT8 custom_ok;			/* COLORS= gave the custom theme its colors */
static UINT8 custom_ramp[8];
static UINT8 live_ramp[8];		/* the colors on screen (theme_apply) */
static UINT8 custom_acc;		/* the custom accent was chosen: a third color in COLORS=, or the picker. DV then has it for its lime */
UINT8 acc_idx;			/* theme_apply sets these three */
UINT8 pop_idx;
UINT8 f12_inverse;
UINT8 custom_ch[9];			/* the custom theme: background, text, highlight, each red, green, blue, 0 to 31 */
static UINT8 cfg_found;			/* /EZGB.CFG opened */
UINT8 ui_font;				/* 1: the mod's 12px font (list12.c), 2: EZ Flash's 6x12 and 3: the slim set, in the same layout */
UINT8 icons_dv;				/* the theme is DV, the only one with the icons of the slim set (font12.c) */
UINT8 ui_font_cfg;			/* what the settings ask for; ui_font is 0 on a screen that is 8px only */
UINT8 list_rows;			/* rows of the file list: 16, or 10 in 12px */
char cfg_flaunch[FLAUNCH_MAX + 1U];	/* FLAUNCH= */
static UINT8 s1_cancel;			/* our stage1 left its "S1" mark: fast launch is not ours to do */

/* SGB BOOT (sgb.s) */
UINT8 sgb_step;
UINT8 sgb_wait;
UINT8 sgb_busy;
UINT8 pad_last;
UINT8 pad_prev;
UINT8 pad_now;				/* sgb.s: the pad, read once a frame */
UINT8 pad_new;
UINT8 pad_on;
void pad_vbl(void);
static UINT8 sgb_on;			/* this boot sends the header packets */
UINT8 cfg_sgb;				/* SGB=: 0 off, 1 on, 2 the file does not say */
void sgb_set1(void) __banked;
void sgb_vbl(void);
void sgb_finish(void) __banked;

extern TCHAR currentpath[];
UINT8 browser_lone_rom(void) __banked;	/* browser.c */
extern TCHAR lfname_temp[];

/* for the launch stub (launch.s) */
UINT8 launch_mode;			/* 0 reset, 1 the DMG family jumps, 2 a CGB game jumps */
UINT8 boot_regs[8];			/* F A C B E D L H, what the game gets on a jump */

static char cfg_path[13];
static UINT8 now[6];			/* the chip's reading, same order */
static UINT8 now_flags;			/* NOW_ bits */

#define NOW_BAD		0x01U		/* not a BCD date and time */
#define NOW_LOWV	0x02U		/* the chip's voltage-low flag */

/* ---- the clock chip ---- */

static UINT8 unbcd(UINT8 v)
{
	return (UINT8)((v & 0x0FU) + ((v >> 4) * 10U));
}

static UINT8 bcd(UINT8 v)
{
	return (UINT8)(((v / 10U) << 4) + (v % 10U));
}

static UINT8 is_bcd(UINT8 v)
{
	return (((v & 0x0FU) < 10U) && (v < 0xA0U)) ? 1U : 0U;
}

static UINT8 now_raw[6];		/* the chip's bytes as read, for the clock prompt */

/* The PCF8563's registers at $A008-$A00E of page 6: seconds, minutes, hours,
   day, weekday, month, year */
static void clock_read(void)
{
	static const UINT8 reg[6] = {0x0EU, 0x0DU, 0x0BU, 0x0AU, 0x09U, 0x08U};
	static const UINT8 mask[6] = {0xFFU, 0x1FU, 0x3FU, 0x3FU, 0x7FU, 0x7FU};
	static const UINT8 top[6] = {99U, 12U, 31U, 23U, 59U, 59U};
	UINT8 i;
	UINT8 v;

	now_flags = 0U;
	hw_set_page(A000Address_RTC);
	if(*((volatile UINT8 *)(Base_RTCbuffer + 8)) & 0x80U) now_flags |= NOW_LOWV;
	for(i = 0U; i < 6U; i++)
	{
		v = *((volatile UINT8 *)(Base_RTCbuffer + reg[i])) & mask[i];
		now_raw[i] = v;
		if(!is_bcd(v)) now_flags |= NOW_BAD;
		v = unbcd(v);
		if(v > top[i]) now_flags |= NOW_BAD;
		now[i] = v;
	}
	if((now[1] == 0U) || (now[2] == 0U)) now_flags |= NOW_BAD;
	hw_set_page(A000Address_TF);
}

/* Weekday as the SET tab writes it: 1 = Sunday */
static UINT8 weekday(UINT8 year2, UINT8 month, UINT8 day)
{
	static const UINT8 t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
	UINT16 y = (UINT16)2000 + year2;
	UINT16 w;

	if(month < 3U) y--;
	w = (UINT16)(y + y / 4U - y / 100U + y / 400U + t[month - 1U] + day);
	return (UINT8)((w % 7U) + 1U);
}

static void clock_write(const UINT8 *t)
{
	hw_set_page(A000Address_RTC);
	*((volatile UINT8 *)(Base_RTCbuffer + 0x8)) = bcd(t[5]);
	*((volatile UINT8 *)(Base_RTCbuffer + 0x9)) = bcd(t[4]);
	*((volatile UINT8 *)(Base_RTCbuffer + 0xA)) = bcd(t[3]);
	*((volatile UINT8 *)(Base_RTCbuffer + 0xB)) = bcd(t[2]);
	*((volatile UINT8 *)(Base_RTCbuffer + 0xC)) = weekday(t[0], t[1], t[2]);
	*((volatile UINT8 *)(Base_RTCbuffer + 0xD)) = bcd(t[1]);
	*((volatile UINT8 *)(Base_RTCbuffer + 0xE)) = bcd(t[0]);
	HW_BEGIN();
	HW_RTC_PAGE = 1;
	HW_END();
	hw_set_page(A000Address_TF);
}

/* 1 when a is later than b */
static UINT8 later(const UINT8 *a, const UINT8 *b)
{
	UINT8 i;

	for(i = 0U; i < 6U; i++)
	{
		if(a[i] != b[i]) return (a[i] > b[i]) ? 1U : 0U;
	}
	return 0U;
}

/* ---- the file ---- */

static UINT8 up(UINT8 c)
{
	if((c >= 'a') && (c <= 'z')) return (UINT8)(c - 0x20U);
	return c;
}

/* 0 when the line at p does not start with key and '=', otherwise the
   length of both. key is upper case. */
static UINT8 key_is(const UINT8 *p, const char *key)
{
	UINT8 n = 0U;

	while(*key)
	{
		if(up(p[n]) != (UINT8)*key) return 0U;
		key++;
		n++;
	}
	if(p[n] != '=') return 0U;
	return (UINT8)(n + 1U);
}

/* 1 when s is t but for case, to the end of both. t is upper case. */
static UINT8 key_tail(const char *s, const char *t)
{
	while(*t)
	{
		if(up((UINT8)*s) != (UINT8)*t) return 0U;
		s++;
		t++;
	}
	return (*s == 0) ? 1U : 0U;
}

/* 0 for a line this kernel does not know, else 1 RTC, 2 AUTOSAVE, 3 RTCSD,
   4 BOOTROM, 5 FLAUNCH, 6 SGB, 7 THEME, 8 UI, 9 TAGS, 10 DAILYBACKUP,
   12 COLORS, 13 HIDE, 14 RTCCAL, 15 RTCREF. LASTROM= of the 0918 mod (it was 11 until 2026-11-25) is a
   line this kernel does not know: it is neither read nor written, and
   stays in the file as it is.
   *skip gets the length of the key and '='. */
static UINT8 line_key(const UINT8 *p, UINT8 *skip)
{
	if((*skip = key_is(p, "RTC")) != 0U) return 1U;
	if((*skip = key_is(p, "AUTOSAVE")) != 0U) return 2U;
	if((*skip = key_is(p, "RTCSD")) != 0U) return 3U;
	if((*skip = key_is(p, "BOOTROM")) != 0U) return 4U;
	if((*skip = key_is(p, "FLAUNCH")) != 0U) return 5U;
	if((*skip = key_is(p, "SGB")) != 0U) return 6U;
	if((*skip = key_is(p, "THEME")) != 0U) return 7U;
	if((*skip = key_is(p, "UI")) != 0U) return 8U;
	if((*skip = key_is(p, "TAGS")) != 0U) return 9U;
	if((*skip = key_is(p, "DAILYBACKUP")) != 0U) return 10U;
	if((*skip = key_is(p, "COLORS")) != 0U) return 12U;
	if((*skip = key_is(p, "HIDE")) != 0U) return 13U;
	if((*skip = key_is(p, "RTCCAL")) != 0U) return CAL_KEY_RATE;
	if((*skip = key_is(p, "RTCREF")) != 0U) return CAL_KEY_REF;
	return 0U;
}

/* Six numbers split on anything that is not a digit, the last two digits of
   each: 2026-11-24 12:35:51 */
static void parse_rtc(const UINT8 *p, const UINT8 *end)
{
	UINT8 t[6];
	UINT8 i = 0U;
	UINT8 v = 0U;
	UINT8 digits = 0U;
	UINT8 c;

	while(i < 6U)
	{
		c = (p < end) ? *p : (UINT8)'\n';
		if((c >= '0') && (c <= '9'))
		{
			v = (UINT8)((v % 10U) * 10U + (c - '0'));
			digits = 1U;
		}
		else
		{
			if(digits) t[i++] = v;
			v = 0U;
			digits = 0U;
			if((c == '\r') || (c == '\n')) break;
		}
		p++;
	}
	if(i != 6U) return;
	if((t[1] < 1U) || (t[1] > 12U) || (t[2] < 1U) || (t[2] > 31U)) return;
	if((t[3] > 23U) || (t[4] > 59U) || (t[5] > 59U)) return;
	memcpy(cfg_rtc, t, 6U);
	cfg_have_rtc = 1U;
}

/* custom_ramp from custom_ch: index 0 the background, 1 the background
   moved 3/16 of the way to the text, 2 the highlight, 3 the text */
static void custom_build(void)
{
	UINT8 c3[3];
	UINT8 i;
	UINT8 j;
	UINT8 a;
	UINT8 b;
	UINT16 w;

	for(i = 0U; i < 4U; i++)
	{
		for(j = 0U; j < 3U; j++)
		{
			a = custom_ch[j];
			b = custom_ch[3U + j];
			if(i == 0U) c3[j] = a;
			else if(i == 1U) c3[j] = (b >= a) ? (UINT8)(a + (((b - a) * 3U) >> 4)) : (UINT8)(a - (((a - b) * 3U) >> 4));
			else if(i == 2U) c3[j] = custom_ch[6U + j];
			else c3[j] = b;
		}
		w = ((UINT16)c3[2] << 10) | ((UINT16)c3[1] << 5) | c3[0];
		custom_ramp[i * 2U] = (UINT8)w;
		custom_ramp[i * 2U + 1U] = (UINT8)(w >> 8);
	}
}

static UINT8 hexv(UINT8 c)
{
	if((c >= '0') && (c <= '9')) return (UINT8)(c - '0');
	c = up(c);
	if((c >= 'A') && (c <= 'F')) return (UINT8)(c - 'A' + 10U);
	return 0xFFU;
}

/* COLORS=RRGGBB,RRGGBB or with a third: the custom theme's background, its
   text and its highlight (docs/themes.md "Custom colors"). The value is
   read as its first 12 hex digits, or 18, whatever is between them. Each
   channel keeps its top 5 bits. Index 1 is the background moved 3/16 of
   the way to the text; with no third color the highlight is the background's complement. */
static void parse_colors(const UINT8 *p, const UINT8 *end)
{
	UINT8 n = 0U;
	UINT8 hi = 0xFFU;
	UINT8 v;
	UINT8 i;
	UINT8 ch[9];

	while((p < end) && (n < 9U))
	{
		v = hexv(*p++);
		if(v == 0xFFU) continue;
		if(hi == 0xFFU) hi = v;
		else
		{
			ch[n++] = (UINT8)(((hi << 4) | v) >> 3);
			hi = 0xFFU;
		}
	}
	if(n < 6U) return;
	if(n < 9U)
	{
		/* no accent given: the background's complement at full brightness,
		   or the text color when the background is a gray */
		v = 0U;
		for(i = 0U; i < 3U; i++)
		{
			ch[6U + i] = (UINT8)(31U - ch[i]);
			if(ch[6U + i] > v) v = ch[6U + i];
		}
		if((ch[0] == ch[1]) && (ch[1] == ch[2])) memcpy(ch + 6, ch + 3, 3U);
		else for(i = 0U; i < 3U; i++) ch[6U + i] = (UINT8)(((UINT16)ch[6U + i] * 31U) / v);
	}
	else custom_acc = 1U;
	memcpy(custom_ch, ch, 9U);
	custom_build();
	custom_ok = 1U;
}

/* The file's first sector into SD_buffer, spaces after its end. The first
   line with a key wins. With keep 0 the settings are taken from it; with
   keep 1 they are left alone and the lines this kernel manages are cut
   out, ready for the new ones. Returns the length of what is left. */
static UINT16 file_read(UINT8 keep)
{
	UINT16 got = 0U;
	UINT16 rd = 0U;
	UINT16 wr = 0U;
	UINT16 eol;
	UINT16 seen = 0U;
	UINT8 skip;
	UINT8 k;
	UINT8 c;

	memcpy(cfg_path, "/EZGB.CFG", 10U);
	memset(SD_buffer, ' ', CFG_SIZE);
	hw_set_page(A000Address_TF);
	if(f_open_bank(&gfil, cfg_path, FA_READ) == FR_OK)
	{
		cfg_found = 1U;
		if(f_read_bank(&gfil, SD_buffer, CFG_SIZE, &got) != FR_OK) got = 0U;
		f_close_bank(&gfil);
	}
	if(got > CFG_SIZE) got = CFG_SIZE;

	while(rd < got)
	{
		eol = rd;
		while((eol < got) && (SD_buffer[eol] != '\n')) eol++;
		if(eol < got) eol++;			/* the line with its LF */

		k = line_key(SD_buffer + rd, &skip);
		if(k && !keep && !(seen & (UINT16)(1U << k)))
		{
			seen |= (UINT16)(1U << k);
			c = SD_buffer[rd + skip];
			if(k == 1U) parse_rtc(SD_buffer + rd + skip, SD_buffer + eol);
			else if(k == 2U)
			{
				if((c == '0') || (c == '1'))
				{
					cfg_autosave = (UINT8)(c - '0');
					cfg_have_autosave = 1U;
				}
			}
			else if(k == 3U) cfg_rtcsd = (c == '0') ? 0U : 1U;
			else if(k == 4U) cfg_bootrom = (c == '1') ? 1U : 0U;
			else if(k == 6U) cfg_sgb = (c == '1') ? 1U : 0U;
			else if(k == 7U)
			{
				if((c >= '0') && (c <= '9')) cfg_theme = (UINT8)(c - '0');
			}
			else if(k == 8U)
			{
				if(c == '1') cfg_ui = 1U;
				else if((c == 'S') || (c == 's')) cfg_ui = 2U;
				else if((c == 'E') || (c == 'e')) cfg_ui = 3U;
				else cfg_ui = 0U;
			}
			else if(k == 9U) tags_hide = (c == '0') ? 1U : 0U;
			else if(k == 10U) cfg_daily = (c == '1') ? 1U : 0U;
			else if(k == 12U) parse_colors(SD_buffer + rd + skip, SD_buffer + eol);
			else if(k == 13U) files_hide = (c == '0') ? 0U : 1U;
			else if(k >= CAL_KEY_RATE) cal_parse(k, SD_buffer + rd + skip, SD_buffer + eol);
			else
			{
				/* FLAUNCH= */
				char *d = cfg_flaunch;
				UINT8 n = 0U;
				const UINT8 *v = SD_buffer + rd + skip;

				while((v < SD_buffer + eol) && (*v != '\r') && (*v != '\n') && (n < FLAUNCH_MAX))
					d[n++] = (char)*v++;
				while(n && (d[n - 1U] == ' ')) n--;
				d[n] = 0;
			}
		}
		if(k && keep)
		{
			rd = eol;				/* cut */
			continue;
		}
		while(rd < eol) SD_buffer[wr++] = SD_buffer[rd++];
	}
	/* spaces and line ends at the tail go: the padding of the last write */
	while(wr && ((SD_buffer[wr - 1U] == ' ') || (SD_buffer[wr - 1U] == '\r') ||
	             (SD_buffer[wr - 1U] == '\n') || (SD_buffer[wr - 1U] == 0U))) wr--;
	if(wr)
	{
		SD_buffer[wr++] = '\r';
		SD_buffer[wr++] = '\n';
	}
	return wr;
}

static UINT8 *put2(UINT8 *p, UINT8 v, UINT8 sep)
{
	*p++ = (UINT8)('0' + v / 10U);
	*p++ = (UINT8)('0' + v % 10U);
	if(sep) *p++ = sep;
	return p;
}

/* Rewrites the file: what it has of other keys, then this kernel's lines */
static UINT8 cfg_pending;		/* a setting changed on the SET tab and is not in the file yet */

static void file_write(void)
{
	/* Not on the stack. SDCC 4.5 compiles n = p - line, with line a stack
	   array, as sub a, l / ld hl, #2 / add hl, sp / sbc a, h: the add
	   clears the borrow, so n came out 256 too big whenever the line
	   crossed a 256 byte boundary of the stack, and that many bytes of
	   stack went into the file after it. Whether it did depended on how
	   deep the call was: found 2026-11-25 when a change to the SET tab
	   moved the stack, there since the file was first written. */
	static UINT8 line[FLAUNCH_MAX + 12U];
	UINT8 *p;
	UINT16 at;
	UINT16 n;
	UINT8 k;

	cfg_pending = 0U;		/* the file is about to have everything */

	at = file_read(1U);
	for(k = 1U; k <= CAL_KEY_REF; k++)
	{
		p = line;
		if(k == 1U)
		{
			if(!cfg_have_rtc) continue;
			memcpy(p, "RTC=20", 6U);
			p += 6;
			p = put2(p, cfg_rtc[0], '-');
			p = put2(p, cfg_rtc[1], '-');
			p = put2(p, cfg_rtc[2], ' ');
			p = put2(p, cfg_rtc[3], ':');
			p = put2(p, cfg_rtc[4], ':');
			p = put2(p, cfg_rtc[5], 0U);
		}
		else if(k == 2U)
		{
			if(!cfg_have_autosave) continue;
			memcpy(p, "AUTOSAVE=", 9U);
			p += 9;
			*p++ = (UINT8)('0' + cfg_autosave);
		}
		else if(k == 3U)
		{
			if(cfg_rtcsd) continue;
			memcpy(p, "RTCSD=0", 7U);
			p += 7;
		}
		else if(k == 4U)
		{
			if(!cfg_bootrom) continue;
			memcpy(p, "BOOTROM=1", 9U);
			p += 9;
		}
		else if(k == 5U)
		{
			if(!cfg_flaunch[0]) continue;
			memcpy(p, "FLAUNCH=", 8U);
			p += 8;
			n = (UINT16)strlen(cfg_flaunch);
			memcpy(p, cfg_flaunch, n);
			p += n;
		}
		else if(k == 6U)
		{
			if(cfg_sgb > 1U) continue;		/* the file never had the key */
			memcpy(p, "SGB=", 4U);
			p += 4;
			*p++ = (UINT8)('0' + cfg_sgb);
		}
		else if(k == 7U)
		{
			if(!cfg_theme) continue;
			memcpy(p, "THEME=", 6U);
			p += 6;
			*p++ = (UINT8)('0' + cfg_theme);
		}
		else if(k == 8U)
		{
			if(!cfg_ui) continue;
			if(cfg_ui == 1U) memcpy(p, "UI=12", 5U);
			else if(cfg_ui == 2U) memcpy(p, "UI=SLIM", 7U);
			else memcpy(p, "UI=EZF", 6U);
			p += (cfg_ui == 1U) ? 5 : ((cfg_ui == 2U) ? 7 : 6);
		}
		else if(k == 9U)
		{
			if(tags_hide) continue;
			memcpy(p, "TAGS=1", 6U);
			p += 6;
		}
		else if(k == 10U)
		{
			if(!cfg_daily) continue;
			memcpy(p, "DAILYBACKUP=1", 13U);
			p += 13;
		}
		else if(k == 11U) continue;		/* was LASTROM= */
		else if(k == 13U)
		{
			if(files_hide) continue;
			memcpy(p, "HIDE=0", 6U);
			p += 6;
		}
		else if(k >= CAL_KEY_RATE)
		{
			p = cal_line(k, p);
			if(p == line) continue;
		}
		else
		{
			/* each 5-bit channel widened to 8: RRGGBB,RRGGBB,RRGGBB */
			static const char hexd[17] = "0123456789ABCDEF";
			UINT8 i;
			UINT8 v;

			if(!custom_ok) continue;
			memcpy(p, "COLORS=", 7U);
			p += 7;
			/* an accent nobody chose stays out: it is worked out from the
			   other two, and a third color would be DV's highlight */
			for(i = 0U; i < (custom_acc ? 9U : 6U); i++)
			{
				v = (UINT8)((custom_ch[i] << 3) | (custom_ch[i] >> 2));
				*p++ = (UINT8)hexd[v >> 4];
				*p++ = (UINT8)hexd[v & 15U];
				if((i == 2U) || ((i == 5U) && custom_acc)) *p++ = ',';
			}
		}
		*p++ = '\r';
		*p++ = '\n';
		n = (UINT16)(p - line);
		if((UINT16)(at + n) > CFG_SIZE) continue;	/* no room: the line is left out */
		memcpy(SD_buffer + at, line, n);
		at += n;
	}
	memset(SD_buffer + at, ' ', CFG_SIZE - at);

	hw_set_page(A000Address_TF);
	if(f_open_bank(&gfil, cfg_path, FA_WRITE | FA_OPEN_ALWAYS) == FR_OK)
	{
		f_write_bank(&gfil, SD_buffer, CFG_SIZE, &n);
		f_close_bank(&gfil);
	}
	hw_set_page(A000Address_TF);
}

/* With no /EZGB.CFG, the one-line /FLAUNCH.CFG of old versions of the mod
   gives the fast launch game; the next save writes /EZGB.CFG. */
static void flaunch_legacy(void)
{
	UINT16 got = 0U;
	UINT8 n = 0U;

	memcpy(cfg_path, "/FLAUNCH.CFG", 13U);
	hw_set_page(A000Address_TF);
	if(f_open_bank(&gfil, cfg_path, FA_READ) == FR_OK)
	{
		if(f_read_bank(&gfil, SD_buffer, FLAUNCH_MAX, &got) != FR_OK) got = 0U;
		f_close_bank(&gfil);
	}
	while((n < got) && (SD_buffer[n] != '\r') && (SD_buffer[n] != '\n') && SD_buffer[n])
	{
		cfg_flaunch[n] = (char)SD_buffer[n];
		n++;
	}
	while(n && (cfg_flaunch[n - 1U] == ' ')) n--;
	cfg_flaunch[n] = 0;
	if((cfg_flaunch[0] != '/') && (cfg_flaunch[0] != '#')) cfg_flaunch[0] = 0;
	memcpy(cfg_path, "/EZGB.CFG", 10U);
}

/* ---- the save info page ---- */

static UINT8 info_get(UINT16 at)
{
	UINT8 v;

	HW_BANK = SAVE_info_sram_bank;
	hw_set_page(A000Address_SRAM);
	v = *((volatile UINT8 *)(FlashBase_SRAM + at));
	HW_BANK = 0;
	hw_set_page(A000Address_TF);
	return v;
}

static void info_put(UINT16 at, UINT8 v)
{
	HW_BANK = SAVE_info_sram_bank;
	hw_set_page(A000Address_SRAM);
	*((volatile UINT8 *)(FlashBase_SRAM + at)) = v;
	HW_BANK = 0;
	hw_set_page(A000Address_TF);
}

/* ---- the clock prompt ---- */

UINT8 draw_colors(void);	/* vram_put.s */

/* A piece of the prompt: at cell (col, row) in the 8px font, or from pixel
   (x12, y12) in a 12px one, whose rows are taller than a cell */
static void ptext(const UINT8 *t, UINT8 col, UINT8 row, UINT8 x12, UINT8 y12)
{
#ifndef LANG_ZH
	if(ui_font)
	{
		font12_field(t, x12, y12, draw_colors(), 152U);
		return;
	}
#endif
	Draw_Text((UINT8 *)t, (UINT8)strlen((const char *)t), col, row);
}

static UINT8 hex1(UINT8 v)
{
	return (UINT8)((v < 10U) ? ('0' + v) : ('A' - 10U + v));
}

/* A clock on two lines, "YY-MM-DD" and under it "HH:MM:SS". hex: t is the
   chip's bytes, shown as they are, so a bad one can be seen. */
static void draw_clock(const UINT8 *t, UINT8 hex, UINT8 row, UINT8 y12)
{
	UINT8 s[9];
	UINT8 i;
	UINT8 k;
	UINT8 v;

	for(k = 0U; k < 2U; k++)
	{
		for(i = 0U; i < 3U; i++)
		{
			v = t[k * 3U + i];
			if(hex)
			{
				s[i * 3U] = hex1((UINT8)(v >> 4));
				s[i * 3U + 1U] = hex1((UINT8)(v & 0x0FU));
			}
			else
			{
				s[i * 3U] = (UINT8)('0' + v / 10U);
				s[i * 3U + 1U] = (UINT8)('0' + v % 10U);
			}
			s[i * 3U + 2U] = k ? ':' : '-';
		}
		s[8] = 0U;
		ptext(s, 6U, (UINT8)(row + k), 60U, (UINT8)(y12 + k * 12U));
	}
}

/* Shows the chip's time and the stored one (docs/prompts.md "RTC restore"),
   as the 0918 mod does, each on two lines:
       RTC BEHIND?
       CHIP 26-09-30
            20:44:10
       SD   26-09-30
            20:43:55
       [B]keep  [A]use SD
   1 when A was chosen. */
static UINT8 clock_prompt(UINT8 why)
{
	UINT8 s[20];
	UINT8 keys;
	UINT8 y0 = 27U;
	UINT8 y1 = 99U;
	UINT8 yt = 43U;			/* the rule under the title */
	UINT8 yb = 83U;			/* and the one over the buttons */
	UINT8 xv = 75U;

#ifndef LANG_ZH
	if(ui_font)
	{
		y0 = 20U;
		y1 = 115U;
		yt = 38U;
		yb = 95U;
		xv = 79U;
	}
#endif
	color(BLACK, DKGREY, SOLID);
	box(0, y0, 159, y1, M_FILL);
	if(why == 0U) memcpy(s, "RTC RESET?", 11U);
	else if(why == 1U) memcpy(s, "RTC BAD?", 9U);
	else if(why == 2U) memcpy(s, "RTC LOW V?", 11U);
	else memcpy(s, "RTC BEHIND?", 12U);
	ptext(s, 1U, 4U, 8U, 24U);

	memcpy(s, "CHIP", 5U);
	ptext(s, 1U, 6U, 8U, 44U);
	draw_clock(now_raw, 1U, 6U, 44U);
	memcpy(s, "SD", 3U);
	ptext(s, 1U, 8U, 8U, 68U);
	draw_clock(cfg_rtc, 0U, 8U, 68U);

	memcpy(s, "[B]keep", 8U);
	ptext(s, 1U, 11U, 8U, 100U);
	memcpy(s, "[A]use SD", 10U);
#ifndef LANG_ZH
	if(ui_font) ptext(s, 10U, 11U, (UINT8)(152U - font12_end(s, 0U)), 100U);
	else
#endif
	ptext(s, 10U, 11U, 0U, 0U);
	color(BLACK, WHITE, SOLID);
	line(1, yt, 158, yt);
	line(1, yb, 158, yb);
	line(xv, yb, xv, (UINT8)(y1 - 1U));

	while(joypad() & (J_A | J_B)) wait_vbl_done();
	while(1)
	{
		wait_vbl_done();
		keys = joypad();
		if(keys & (J_A | J_B)) break;
	}
	while(joypad() & (J_A | J_B)) wait_vbl_done();
	/* off again: the save prompt that may follow is a shorter box */
	color(WHITE, WHITE, SOLID);
	box(0, y0, 159, y1, M_FILL);
	color(BLACK, WHITE, SOLID);
	return (keys & J_A) ? 1U : 0U;
}

/* The save prompt's line (Bank_fun.c, Show_SAVE_info): the stored clock is
   written at every launch, so at that prompt it is when the game whose
   save is waiting was started. */
UINT8 cfg_played(UINT8 *dst) __banked
{
	static const char mon[37] = "JanFebMarAprMayJunJulAugSepOctNovDec";
	UINT8 *p = dst;

	if(!cfg_have_rtc || (cfg_rtc[1] < 1U) || (cfg_rtc[1] > 12U)) return 0U;
	memcpy(p, "Played ", 7U);
	p += 7;
	memcpy(p, mon + (cfg_rtc[1] - 1U) * 3U, 3U);
	p += 3;
	*p++ = ' ';
	p = put2(p, cfg_rtc[2], ' ');
	p = put2(p, cfg_rtc[3], ':');
	p = put2(p, cfg_rtc[4], 0U);
	*p = 0U;
	return 1U;
}

/* 1 when the reading was not to be trusted and the prompt came up */
static UINT8 clock_check(void)
{
	UINT8 why;
	UINT8 first[6];
	UINT8 tries;

	clock_read();
	if(now_flags & NOW_BAD) why = 1U;
	else if(now[0] == 0U) why = 0U;
	else if(now_flags & NOW_LOWV) why = 2U;
	else if(later(cfg_rtc, now)) why = 3U;
	else return 0U;

	/* A suspect reading may be the FPGA's copy of the registers not filled
	   yet early in a cold boot: wait, then read until two readings a frame
	   apart agree, and judge that one. */
	delay(1000);
	for(tries = 0U; tries < 60U; tries++)
	{
		clock_read();
		memcpy(first, now, 6U);
		wait_vbl_done();
		clock_read();
		if(!memcmp(first, now, 5U)) break;
	}
	if(now_flags & NOW_BAD) why = 1U;
	else if(now[0] == 0U) why = 0U;
	else if(now_flags & NOW_LOWV) why = 2U;
	else if(later(cfg_rtc, now)) why = 3U;
	else return 0U;

	if(clock_prompt(why)) clock_write(cfg_rtc);
	else if((why == 2U) && !(now_flags & NOW_BAD)) clock_write(now);	/* clears the flag */
	return 1U;
}

/* ---- the console, for the jump past the boot ROM ---- */

/* Fills boot_regs and launch_mode (docs/skip-boot-rom.md). Our stage1
   leaves the boot ROM's registers in save RAM bank 17 at $A428, behind the
   mark "SB" or "SN" at $A412. Stock stage1 leaves nothing, and then the
   mode decides. */
UINT8 cgb_mode;				/* console_init: the kernel runs in CGB mode */

/* ---- the font ---- */

UINT8 theme_now(void) __banked;

static void font_set(void)
{
#ifdef LANG_ZH
	ui_font = 0U;			/* the Chinese build has its own 12px text, ui_zh.c */
#else
	ui_font = (cfg_ui == 3U) ? 2U : ((cfg_ui == 2U) ? 3U : cfg_ui);
	icons_dv = (theme_now() == 7U) ? 1U : 0U;
	if(icons_dv) ui_font = 3U;	/* DV is black, white and the slim font; UI= keeps its value */
#endif
	ui_font_cfg = ui_font;
	list_rows = ui_font ? 10U : 16U;
}

/* ---- themes ---- */


/* The theme in use. Custom (6) without a COLORS= line shows as dark, and
   the file keeps its number until the row is used. */
UINT8 theme_now(void) __banked
{
	if((cfg_theme >= THEMES) || ((cfg_theme == 6U) && !custom_ok)) return 1U;
	/* where only BGP can be set a color theme is dark, and reads DARK */
	if(!cgb_mode && (cfg_theme >= 2U) && (cfg_theme <= 6U)) return 1U;
	return cfg_theme;
}

static const UINT8 ramps[THEMES][8] = {
	{0xFFU, 0x7FU, 0xB5U, 0x56U, 0x4AU, 0x29U, 0x00U, 0x00U},	/* light, stock */
	{0x00U, 0x00U, 0xC6U, 0x18U, 0x31U, 0x46U, 0xFFU, 0x7FU},	/* dark */
	{0x28U, 0x04U, 0xEDU, 0x1CU, 0x88U, 0x7EU, 0xFFU, 0x7FU},	/* red, sky #42A5FF */
	{0x22U, 0x0DU, 0xA8U, 0x25U, 0x5FU, 0x62U, 0xFFU, 0x7FU},	/* green, rose #FF94C5 */
	{0x48U, 0x30U, 0x0DU, 0x41U, 0x5DU, 0x1FU, 0xFFU, 0x7FU},	/* purple, gold #EFD63A */
	{0xA2U, 0x30U, 0x48U, 0x41U, 0x9FU, 0x36U, 0xFFU, 0x7FU},	/* blue, apricot #FFA56B */
	{0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U},	/* custom: custom_ramp */
	{0x00U, 0x00U, 0xEFU, 0x1BU, 0x80U, 0x61U, 0xFFU, 0x7FU},	/* DV: lime #7BFF31, blue #0063C5 */
};

/* What color index 0 to 3 draws as (docs/themes.md), BGR555 low byte
   first: the background, a shade of it, the accent, the ink. DV has its
   lime accent at index 1 and the blue of its icons at index 2.

   The kernel draws a highlight as color(WHITE, BLACK): the background
   color on the ink. color() (vram_put.s) is where a theme changes that:
     acc_idx   what a paper of 3 becomes, and the ink of a solid fill of 3:
               2 in a color theme, 1 in DV, 0 for no change (light, dark)
     pop_idx   what a paper of 2, the dialogs' gray, becomes: the
               background in light and in DV, where a dialog is its outline
               (the kernel as received has them dark gray), and index 1,
               the background's shade, in the other themes
   f12_inverse is F12_INVERSE, the 12px font's selected row.

   In CGB mode the colors go to every BG and OBJ palette. A DMG, and a
   color console in DMG compatibility mode, have only BGP: light is the
   stock $E4 and every other theme is the inverted $1B. */
static void theme_apply(void)
{
	const UINT8 *r = live_ramp;
	UINT8 pal;
	UINT8 i;

	i = theme_now();
	memcpy(live_ramp, (i == 6U) ? custom_ramp : ramps[i], 8U);
	if((i == 7U) && custom_acc)
	{
		/* DV's highlight is the custom theme's accent once one was chosen */
		live_ramp[2] = custom_ramp[4];
		live_ramp[3] = custom_ramp[5];
	}
	pop_idx = (i && (i != 7U)) ? 1U : 0U;
	acc_idx = 0U;
	/* without CGB mode theme_now gives 2 to 6 as dark, so this is DV:
	   its indices are the same in every mode */
	if(i >= 2U) acc_idx = (i == 7U) ? 1U : 2U;
	f12_inverse = acc_idx ? acc_idx : 3U;

	/* The mark the next boot, and our stage1's boot screen, take the theme
	   from before the card is read: save RAM bank 17 at $A414, 'T', 'H',
	   the theme, its complement, then the four colors. */
	info_put(0x414U, 'T');
	info_put(0x415U, 'H');
	info_put(0x416U, theme_now());
	info_put(0x417U, (UINT8)~theme_now());
	for(i = 0U; i < 8U; i++) info_put((UINT16)(0x418U + i), r[i]);

	if(!cgb_mode)
	{
		/* DV's $27 is black, light gray for index 1, dark gray for index 2
		   and white for the ink: a color console's boot ROM colors the
		   grays lime and blue, as DV has them in CGB mode */
		BGP_REG = theme_now() ? ((theme_now() == 7U) ? 0x27U : 0x1BU) : 0xE4U;
		return;
	}
	/* palette RAM does not take a write in mode 3: one palette of each
	   kind a frame, at the start of VBlank */
	for(pal = 0U; pal < 8U; pal++)
	{
		wait_vbl_done();
		BCPS_REG = (UINT8)(0x80U | (pal << 3));
		OCPS_REG = (UINT8)(0x80U | (pal << 3));
		for(i = 0U; i < 8U; i++)
		{
			BCPD_REG = r[i];
			OCPD_REG = r[i];
		}
	}
}

/* ---- SGB BOOT ---- */

/* The setting is a record in save RAM, bank 17 at $A400: 'S' 'G' $01 $FE.
   It cannot be in the file, since the packets go out before the card is
   up. Our stage1 sends them itself and says so with "SB" or "SN" at $A412. */
UINT8 sgb_record(void) __banked
{
	return ((info_get(0x400U) == 'S') && (info_get(0x401U) == 'G') &&
	        (info_get(0x402U) == 0x01U) && (info_get(0x403U) == 0xFEU)) ? 1U : 0U;
}

static void sgb_start(void)
{
	UINT8 m;

	sgb_on = 0U;
	sgb_auto = 0U;
	m = info_get(0x413U);
	if((info_get(0x412U) == 'S') && ((m == 'B') || (m == 'N')))
	{
		sgb_auto = 1U;
		return;
	}
	if(!sgb_record()) return;
	sgb_on = 1U;
	sgb_set1();			/* the first set, 0.4 s */
	sgb_wait = 192U;		/* the rest from VBlank */
	sgb_step = 1U;
	add_VBL(sgb_vbl);
}

/* SGB= in the file sets the record for the next boot */
static void sgb_apply(void)
{
	if(cfg_sgb == 1U)
	{
		if(sgb_record()) return;
		info_put(0x400U, 'S');
		info_put(0x401U, 'G');
		info_put(0x402U, 0x01U);
		info_put(0x403U, 0xFEU);
	}
	else if(cfg_sgb == 0U)
	{
		if(sgb_record()) info_put(0x400U, 0U);
	}
}

static UINT8 con_dmg;			/* the DMG family */
static UINT8 con_nodmg;			/* an SGB under our stage1 */

static void launch_mode_set(void)
{
	if(cfg_bootrom) launch_mode = 0U;
	else if(con_dmg) launch_mode = (con_nodmg || sgb_on) ? 0U : 1U;	/* SGB BOOT on: it may be an SGB, which needs the reset */
	else launch_mode = cgb_mode ? 2U : 0U;
}

/* The firmware mod's version, which our stage1 leaves at $A408: major,
   minor and ~(major + minor). It counts only with this boot's "SB" or "SN"
   from the same stage1, so one left behind by another firmware does not. FW6 mod 1.0 and 1.1 leave none.
   FW6 as EZ Flash released it, and FW6 mod 1.0, lose bytes of a ROM that is
   loaded in runs of 32 KB (stage0/docs/fw6.md "The ROM load"). FW6 mod 1.1
   does not, but looks the same from here, so every FW6 with no version gets
   the short runs. */
static void fw_detect(UINT8 ours)
{
	UINT8 v;

	fw_mod[0] = info_get(0x408U);
	fw_mod[1] = info_get(0x409U);
	v = (UINT8)~(fw_mod[0] + fw_mod[1]);
	if(!ours || !fw_mod[0] || (info_get(0x40AU) != v))
	{
		fw_mod[0] = 0U;
		fw_mod[1] = 0U;
		info_put(0x408U, 0U);
	}
	else info_put(0x40AU, (UINT8)~v);	/* read: good for the updater to show, but not for another boot */

	hw_set_page(A000Address_read_FPGA_ver);
	v = HW_WINDOW_REG;
	hw_set_page(A000Address_TF);
	/* the longest run of a ROM load, in sectors (0: any). FW6 may lose bytes
	   at the end of a run of more than 32 sectors; the FW7 release of
	   2026-12-25 loses a word when a run crosses a 32 KB page, which one of
	   64 sectors or fewer never does. A firmware mod has neither fault. */
	fw_bad_load = 0U;
	if(!fw_mod[0])
	{
		if(v == 6U) fw_bad_load = 32U;
		else if(v == 7U) fw_bad_load = 64U;
	}
}

static void console_detect(void)
{
	static const UINT8 dmg_regs[8] = {0xB0U, 0x01U, 0x13U, 0x00U, 0xD8U, 0x00U, 0x4DU, 0x01U};
	static const UINT8 cgb_regs[8] = {0x80U, 0x11U, 0x00U, 0x00U, 0x56U, 0xFFU, 0x0DU, 0x00U};
	UINT8 rec[8];
	UINT8 dmg_fam;
	UINT8 no_dmg = 0U;
	UINT8 i;
	UINT8 m;

	/* VBK reads $FF on the DMG family and the written bit on a color console */
	VBK_REG = 0U;
	dmg_fam = VBK_REG & 1U;
	memcpy(boot_regs, cgb_mode ? cgb_regs : dmg_regs, 8U);

	m = info_get(0x413U);
	i = ((info_get(0x412U) == 'S') && ((m == 'B') || (m == 'N'))) ? 1U : 0U;
	fw_detect(i);
	if(i)
	{
		no_dmg = 1U;			/* a stage1 from before the registers could be on an SGB */
		for(i = 0U; i < 8U; i++) rec[i] = info_get((UINT16)(0x428U + i));
		if((rec[1] == 0x01U) || (rec[1] == 0x11U) || (rec[1] == 0xFFU))
		{
			memcpy(boot_regs, rec, 8U);
			no_dmg = (rec[2] == 0x14U) ? 1U : 0U;	/* C = $14 is an SGB */
			dmg_fam = (rec[1] != 0x11U) ? 1U : 0U;
		}
	}
	/* "S1" at $A410: our stage1 saw the fast launch canceled (START held)
	   or could not do it, and the kernel must not launch the game itself */
	s1_cancel = 0U;
	if((info_get(0x410U) == 'S') && (info_get(0x411U) == '1'))
	{
		s1_cancel = 1U;
		info_put(0x410U, 0U);
		info_put(0x411U, 0U);
	}
	/* the record is for this boot only: it must not outlive a change of stage1 */
	info_put(0x412U, 0U);
	info_put(0x413U, 0U);
	info_put(0x429U, 0U);

	con_dmg = dmg_fam;
	con_nodmg = no_dmg;
	cfg_can_jump = dmg_fam ? (no_dmg ? 0U : 1U) : cgb_mode;
	launch_mode_set();
}

/* ---- what the kernel calls ---- */

/* First thing in main(). In CGB mode BGP and OBP are ignored and color
   comes from palette RAM, which nothing in the kernel as received sets: the
   kernel runs in CGB mode when the header the boot ROM saw has the CGB
   flag, which is our stage1's, and then the screen is whatever stage1 left.
   Here every BG and OBJ palette gets the four grays BGP = $E4 gives, and
   VRAM bank 1 (the tile attributes) is cleared. On a DMG, and on a color
   console in DMG compatibility mode, nothing is done. */
void console_init(void) __banked
{
	static const UINT8 grays[8] = {0xFFU, 0x7FU, 0xB5U, 0x56U, 0x4AU, 0x29U, 0x00U, 0x00U};
	UINT8 *v;
	UINT8 i;

	/* nothing here counts on WRAM being cleared at startup */
	cfg_dry = 0U;
	pick_rom = 0U;
	acc_idx = 0U;
	pop_idx = 0U;
	f12_inverse = 3U;
	tab_to_sd = 0U;
	ui_font = 0U;
	ui_font_cfg = 0U;
	icons_dv = 0U;
	tags_hide = 1U;
	files_hide = 1U;
	cfg_daily = 0U;
	list_rows = 16U;
	sgb_step = 0U;
	sgb_wait = 0U;
	sgb_busy = 0U;
	pad_last = 0U;
	pad_prev = 0U;
	pad_now = 0U;
	pad_new = 0U;
	pad_on = 0U;
	sgb_start();
	add_VBL(pad_vbl);		/* the pad is read in VBlank from here on (sgb.s) */
	pad_on = 1U;
	cgb_mode = 0U;
	cfg_theme = 0U;
	custom_ok = 0U;
	custom_acc = 0U;
	/* the theme of the last boot, from its mark, until the card says */
	i = info_get(0x416U);
	if((info_get(0x414U) == 'T') && (info_get(0x415U) == 'H') && (i < THEMES) && (info_get(0x417U) == (UINT8)~i))
	{
		cfg_theme = i;
		if(i == 6U)
		{
			for(i = 0U; i < 8U; i++) custom_ramp[i] = info_get((UINT16)(0x418U + i));
			custom_ok = 1U;
		}
		else if(i == 7U)
		{
			/* DV's highlight, when it is not its lime */
			custom_ramp[4] = info_get(0x41AU);
			custom_ramp[5] = info_get(0x41BU);
			if((custom_ramp[4] != ramps[7][2]) || (custom_ramp[5] != ramps[7][3])) custom_acc = 1U;
		}
	}
	VBK_REG = 0U;
	if(VBK_REG & 1U)			/* the DMG family: BGP is all there is */
	{
		theme_apply();
		return;
	}

	display_off();				/* palette RAM and VRAM take writes at any time */
	BCPS_REG = 0U;
	BCPD_REG = 0x5AU;
	if(BCPD_REG == 0x5AU)
	{
		BCPD_REG = 0xA5U;
		if(BCPD_REG == 0xA5U) cgb_mode = 1U;
	}
	if(cgb_mode)
	{
		VBK_REG = 1U;
		for(v = (UINT8 *)0x8000U; v != (UINT8 *)0xA000U; v++) *v = 0U;
		VBK_REG = 0U;
		BCPS_REG = 0x80U;
		OCPS_REG = 0x80U;
		for(i = 0U; i < 64U; i++)
		{
			BCPD_REG = grays[i & 7U];
			OCPD_REG = grays[i & 7U];
		}
	}
	LCDC_REG |= 0x80U;
	theme_apply();				/* the marked theme, in either mode */
}

/* Boot, once the card is mounted and before the pending save is backed up */
void cfg_boot(void) __banked
{
	cfg_have_rtc = 0U;
	cfg_have_autosave = 0U;
	cfg_rtcsd = 1U;
	cfg_bootrom = 0U;
	cfg_flaunch[0] = 0;
	cfg_sgb = 2U;
	cfg_theme = 0U;
	cfg_ui = 0U;
	tags_hide = 1U;
	files_hide = 1U;
	cfg_daily = 0U;
	custom_ok = 0U;
	custom_acc = 0U;
	cfg_found = 0U;
	cal_reset();
	file_read(0U);
	if(!cfg_found) flaunch_legacy();
	theme_apply();
	font_set();
	plays_load();		/* stars and play counts, from /.ezgbplays (plays.c) */
	sgb_apply();
	console_detect();

	if(cfg_dry)
	{
		/* The save waiting in save RAM faded with everything else: it must
		   not reach the card. Then AUTO SAVE comes back from the file. */
		info_put(0x000U, 0U);
		if(cfg_have_autosave) info_put(0x200U, cfg_autosave);
	}
	if(cfg_rtcsd)
	{
		/* the clock's drift (rtccal.c), unless the reading is no good */
		UINT8 r = cfg_have_rtc ? clock_check() : 0U;

		clock_read();
		if(r || (!now_flags && now[0]))
		{
			r = cal_boot(now, r);
			if(r & CAL_CLOCK)
			{
				/* stepped back, the clock can be behind RTC= */
				clock_write(now);
				memcpy(cfg_rtc, now, 6U);
				cfg_have_rtc = 1U;
			}
			if(r) file_write();
		}
	}
	hw_set_page(A000Address_TF);
}

/* Fast launch (docs/fast-launch.md): at boot, before the first listing.
   1 when FLAUNCH= names a .gb or .gbc that opens and START is not held:
   currentpath is then its folder and lfname_temp its name, as the recent
   list leaves them for a launch. */
UINT8 cfg_fastlaunch(void) __banked
{
	UINT8 n;
	UINT8 slash;
	UINT8 i;
	const char *e;

	if(s1_cancel) return 0U;
	if(cfg_flaunch[0] == '#') return 0U;		/* off */
	if(cfg_flaunch[0] != '/')
	{
		/* no game set: a card whose root has one game and no other file
		   starts it (browser.c). currentpath is the root already. */
		if(joypad() & J_START) return 0U;
		return browser_lone_rom();
	}
	if(joypad() & J_START)
	{
		/* START is also the browser's key for the recent list: say what
		   happened and wait for it to be let go */
		UINT8 msg[21];

		memcpy(msg, "FAST LAUNCH CANCELED", 21U);
		Draw_Text(msg, 20U, 0U, 2U);
		while(joypad() & J_START) wait_vbl_done();
		return 0U;
	}

	n = (UINT8)strlen(cfg_flaunch);
	if(n < 5U) return 0U;
	e = cfg_flaunch + n - 3U;
	if(!key_tail(e, ".GB") && !key_tail(e - 1, ".GBC")) return 0U;

	/* a path that does not open boots to the browser */
	hw_set_page(A000Address_TF);
	if(f_open_bank(&gfil, cfg_flaunch, FA_READ) != FR_OK) return 0U;
	f_close_bank(&gfil);

	slash = 0U;
	for(i = 0U; i < n; i++) if(cfg_flaunch[i] == '/') slash = i;
	memset(currentpath, 0, MAX_path_len);
	if(slash) memcpy(currentpath, cfg_flaunch, slash);
	else currentpath[0] = '/';
	strcpy(lfname_temp, cfg_flaunch + slash + 1U);
	hw_set_page(A000Address_TF);
	f_chdir(currentpath);
	return 1U;
}

/* A launch, before the ROM is read: the clock and AUTO SAVE go to the file */
void cfg_launch(UINT8 count) __banked
{
	UINT8 v;
	UINT8 dirty = 0U;

	sgb_finish();			/* what is left of the SGB packets goes before the game */
	/* one more launch of this game (plays.c), when it was picked in the
	   list: fast launch and the recent list start what was already counted */
	if(count) plays_bump((const UINT8 *)lfname_temp);
	v = info_get(0x200U);
	if((v <= 1U) && (!cfg_have_autosave || (v != cfg_autosave)))
	{
		cfg_autosave = v;
		cfg_have_autosave = 1U;
		dirty = 1U;
	}
	if(cfg_rtcsd)
	{
		clock_read();
		if(!now_flags && now[0] && (!cfg_have_rtc || later(now, cfg_rtc)))
		{
			memcpy(cfg_rtc, now, 6U);
			cfg_have_rtc = 1U;
			dirty = 1U;
		}
	}
	if(dirty) file_write();
	hw_set_page(A000Address_TF);
}

/* TIME SET is about to write the chip: what it reads now, for the drift
   (rtccal.c) */
static UINT8 set_old[6];
static UINT8 set_old_ok;

void cfg_timeset_before(void) __banked
{
	clock_read();
	set_old_ok = (!now_flags && now[0]) ? 1U : 0U;
	memcpy(set_old, now, 6U);
}

/* TIME SET confirmed. t is the SET tab's edited time, indexed by RTC.h's
   _SEC to _YEAR. 1 when the question about the drift was up, and the page
   is to be drawn again. */
UINT8 cfg_timeset(const UINT8 *t) __banked
{
	UINT8 asked;

	if(!cfg_rtcsd) return 0U;
	cfg_rtc[0] = t[6];
	cfg_rtc[1] = t[5];
	cfg_rtc[2] = t[3];
	cfg_rtc[3] = t[2];
	cfg_rtc[4] = t[1];
	cfg_rtc[5] = t[0];
	cfg_have_rtc = 1U;
	asked = cal_timeset(set_old, set_old_ok, cfg_rtc);
	if(asked) cal_prompt();
	file_write();
	return asked;
}

/* The AUTO SAVE box changed */
void cfg_autosave_set(UINT8 v) __banked
{
	cfg_autosave = v ? 1U : 0U;
	cfg_have_autosave = 1U;
	cfg_pending = 1U;		/* to the file when the tab is left (cfg_flush) */
}

/* ---- for the SET tab's pages (setpage.c) ---- */

/* A setting changed: put it to work and write the file. what is CFG_*. */
void cfg_changed(UINT8 what) __banked
{
	if(what == CFG_BOOTROM) launch_mode_set();
	else if(what == CFG_THEME)
	{
		theme_apply();
		font_set();		/* DV has its font, and leaving DV gives the chosen one back */
	}
	else if(what == CFG_FONT) font_set();
	else if(what == CFG_SGB)
	{
		/* the record in save RAM, for the boots after this one */
		if(sgb_record()) info_put(0x400U, 0U);
		else
		{
			info_put(0x400U, 'S');
			info_put(0x401U, 'G');
			info_put(0x402U, 0x01U);
			info_put(0x403U, 0xFEU);
		}
		if(cfg_sgb > 1U) return;		/* nothing of it in the file */
		cfg_sgb = sgb_record();
	}
	cfg_pending = 1U;
}

/* The SET tab's changes to /EZGB.CFG, when there are any: on a change of
   page and on leaving the tab, as the 0918 mod writes them, where each
   press of A used to write the file. The settings themselves, and the
   records in save RAM, change at once. */
void cfg_flush(void) __banked
{
	if(cfg_pending) file_write();
}

/* GAME: on the SET tab sent the list up to pick a game (pick_rom), and A
   was pressed on name, a .gb or .gbc in the list's folder: it is the fast
   launch game. Fast launch stays on or off as it was: the path keeps its #
   when it has one. 0 when the path is too long to keep. */
UINT8 cfg_flaunch_pick(const char *name) __banked
{
	UINT8 lead = (cfg_flaunch[0] == '#') ? 1U : 0U;

	if((UINT16)strlen(currentpath) + (UINT16)strlen(name) + 1U + lead > FLAUNCH_MAX) return 0U;
	cfg_flaunch[0] = '#';
	strcpy(cfg_flaunch + lead, currentpath);
	if(currentpath[1]) strcat(cfg_flaunch, "/");
	strcat(cfg_flaunch, name);
	/* the list has one of its banks of save RAM selected, and the card is
	   read wrong through that: the file came back as garbage and was
	   written so */
	HW_BANK = 0;
	file_write();
	hw_set_page(A000Address_TF);
	return 1U;
}

/* 1 when SKIP BOOT ROM is this console's to choose. It is not on one that
   cannot start a game without its boot ROM, nor on the DMG family with SGB
   BOOT on, when the console may be a Super Game Boy, which needs the reset. */
UINT8 cfg_skip_ok(void) __banked
{
	if(!cfg_can_jump) return 0U;
	if(con_dmg && sgb_record()) return 0U;
	return 1U;
}

/* After a save backup at boot: the clock goes to the file, as at a launch */
void cfg_backup(void) __banked
{
	if(!cfg_rtcsd) return;
	clock_read();
	if(now_flags || !now[0]) return;
	if(cfg_have_rtc && !later(now, cfg_rtc)) return;
	memcpy(cfg_rtc, now, 6U);
	cfg_have_rtc = 1U;
	file_write();
}

/* The color picker (setpage.c) changed custom_ch, at once and for the
   screen only: cfg_changed writes the file when the picker ends. In DV
   only the accent can be set, and DV stays on with it as its highlight.
   Anywhere else the custom theme is now on, with the colors the picker
   started from. */
void cfg_colors_changed(void) __banked
{
	custom_build();
	custom_ok = 1U;
	custom_acc = 1U;
	if(theme_now() != 7U) cfg_theme = 6U;
	theme_apply();
}

/* The theme in use, as the picker shows and starts from it: its
   background, text and highlight into dst, nine channels */
void cfg_colors_seed(UINT8 *dst) __banked
{
	const UINT8 *rp = live_ramp;
	UINT8 from[3];
	UINT16 w;
	UINT8 i;

	from[0] = 0U;
	from[1] = 3U;
	from[2] = (theme_now() == 7U) ? 1U : 2U;	/* DV's accent is its index 1 */
	for(i = 0U; i < 3U; i++)
	{
		w = ((UINT16)rp[from[i] * 2U + 1U] << 8) | rp[from[i] * 2U];
		dst[i * 3U] = (UINT8)(w & 31U);
		dst[i * 3U + 1U] = (UINT8)((w >> 5) & 31U);
		dst[i * 3U + 2U] = (UINT8)((w >> 10) & 31U);
	}
}
