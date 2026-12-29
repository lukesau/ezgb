/* ============================================================================
   rtccal.c  -  mod: the clock's drift correction
   ----------------------------------------------------------------------------
   The clock chip has no trim, so a crystal that is off by a second or two a
   day is corrected here, from two lines of /EZGB.CFG (docs/ezgb-cfg.md):

     RTCCAL=10,14                      every 10 days the clock runs it is
                                       given 14 seconds, taken off when the
                                       second number is negative. No line:
                                       no correction
     RTCREF=2026-12-02 10:15:32 +4 1   the reference: when the clock was
                                       last right, the seconds put in
                                       since, and 1 when that was a TIME SET

   At boot the seconds due since the reference are worked out, and when the
   clock is five or more from that it is stepped (cal_boot). The reference
   stays where it is and the count goes up, so nothing is lost to rounding.

   RTCCAL= is typed in, or measured: every TIME SET writes the reference,
   and one a week or more after the last knows how far the clock was off
   and over how long (cal_timeset). When that is more than the line already
   accounts for, the SET tab asks whether to calibrate (cal_prompt), and A
   writes the line.

   Nothing here touches the chip or the card: ezcfg.c does both. With
   CAL_HOST defined the file builds on a PC for tools/test-rtccal.sh.
   ========================================================================== */

#ifdef CAL_HOST
#include <stdint.h>
#include <string.h>
typedef uint8_t UINT8;
typedef uint16_t UINT16;
typedef uint32_t UINT32;
typedef int32_t INT32;
#define BANKED
#else
#include <gb/gb.h>
#include <gb/drawing.h>
#include <string.h>
#include "main.h"
#include "font12.h"
#include "list12.h"
#include "modbank3.h"
#endif

#include "rtccal.h"

#define CAL_STEP	5		/* the clock is stepped when it is this many seconds off */
#define CAL_SPAN	604800UL	/* drift is measured over a week or more */
#define CAL_SPAN_MAX	126230400UL	/* and four years or less */
#define CAL_ERR		3UL		/* a clock less than this off was not worth a question */
#define CAL_FASTEST	3600UL		/* a second in fewer than this is not drift */
#define CAL_DAYS_MAX	9999U
#define DAY		86400UL

static UINT16 cal_days;		/* RTCCAL=: every this many days */
static INT32 cal_secs;		/* this many seconds */
static INT32 cal_rate;		/* the same as seconds of running for each one put in, 0: none */
static UINT8 cal_have_ref;	/* there is a reference */
static UINT8 cal_ref[6];
static INT32 cal_adj;		/* seconds put in since the reference */
static UINT8 cal_set;		/* the reference is a TIME SET */
static UINT16 new_days;		/* what the last TIME SET measured */
static INT32 new_secs;

static const UINT16 month_at[12] = {0U, 31U, 59U, 90U, 120U, 151U, 181U, 212U, 243U, 273U, 304U, 334U};

/* Seconds since 2000-01-01. Every fourth year is a leap year from 2000 to
   2099, which is all a two digit year can be. */
static UINT32 secs(const UINT8 *t)
{
	UINT32 d;

	d = (UINT32)t[0] * 365UL + ((UINT16)t[0] + 3U) / 4U + month_at[t[1] - 1U] + t[2] - 1U;
	if((t[1] > 2U) && !(t[0] & 3U)) d++;
	return d * DAY + (UINT32)t[3] * 3600UL + (UINT16)t[4] * 60U + t[5];
}

static void date(UINT32 s, UINT8 *t)
{
	UINT16 d = (UINT16)(s / DAY);
	UINT16 n;
	UINT8 y = 0U;
	UINT8 m = 11U;
	UINT8 leap;

	s %= DAY;
	for(;;)
	{
		n = (y & 3U) ? 365U : 366U;
		if(d < n) break;
		d -= n;
		y++;
	}
	leap = (y & 3U) ? 0U : 1U;
	for(;;)
	{
		n = month_at[m];
		if(leap && (m > 1U)) n++;
		if(d >= n) break;
		m--;
	}
	t[0] = y;
	t[1] = (UINT8)(m + 1U);
	t[2] = (UINT8)(d - n + 1U);
	t[3] = (UINT8)(s / 3600UL);
	n = (UINT16)(s % 3600UL);
	t[4] = (UINT8)(n / 60U);
	t[5] = (UINT8)(n % 60U);
}

static UINT32 mag(INT32 v)
{
	return (v < 0) ? (UINT32)(-v) : (UINT32)v;
}

/* cal_rate from the two numbers. More than a second in CAL_FASTEST, 24 a
   day, is no crystal: the line is then as good as missing. */
static void rate_set(void)
{
	cal_rate = 0;
	if(!cal_days || (cal_days > CAL_DAYS_MAX) || !cal_secs) return;
	if(mag(cal_secs) > (UINT32)cal_days * 24UL) return;
	cal_rate = (INT32)(((UINT32)cal_days * DAY) / mag(cal_secs));
	if(cal_secs < 0) cal_rate = -cal_rate;
}

/* The seconds the rate gives over span seconds of running */
static INT32 due_in(UINT32 span)
{
	INT32 due;

	if(!cal_rate) return 0;
	due = (INT32)(span / mag(cal_rate));
	return (cal_rate < 0) ? -due : due;
}

void cal_reset(void) BANKED
{
	cal_days = 0U;
	cal_secs = 0;
	cal_rate = 0;
	cal_have_ref = 0U;
	cal_adj = 0;
	cal_set = 0U;
}

/* ---- the two lines ---- */

/* The value of a line, p to end, as numbers split on anything that is not
   a digit. RTCREF: eight, the last two digits of each of the first six,
   and a sign on the seventh. RTCCAL: two, with a sign on the second. */
void cal_parse(UINT8 key, const UINT8 *p, const UINT8 *end) BANKED
{
	UINT8 t[6];
	INT32 v = 0;
	INT32 adj = 0;
	UINT8 i = 0U;
	UINT8 digits = 0U;
	UINT8 neg = 0U;
	UINT8 flag = 0U;
	UINT8 c;

	if(key == CAL_KEY_RATE) i = 8U;
	for(;;)
	{
		c = (p < end) ? *p : (UINT8)'\n';
		if((c >= '0') && (c <= '9'))
		{
			if(i < 6U) v = (v % 10) * 10 + (c - '0');
			else if(v < 100000000L) v = v * 10 + (c - '0');
			digits = 1U;
		}
		else
		{
			if(digits)
			{
				if(i < 6U) t[i] = (UINT8)v;
				else if(i == 6U) adj = neg ? -v : v;
				else if(i == 7U) flag = v ? 1U : 0U;
				else if(i == 8U) cal_days = (v > (INT32)CAL_DAYS_MAX) ? 0U : (UINT16)v;
				else if(i == 9U) cal_secs = neg ? -v : v;
				i++;
			}
			v = 0;
			digits = 0U;
			neg = (c == '-') ? 1U : 0U;
			if((c == '\r') || (c == '\n')) break;
		}
		p++;
	}
	if(key == CAL_KEY_RATE)
	{
		rate_set();
		return;
	}
	if(i < 6U) return;
	if((t[1] < 1U) || (t[1] > 12U) || (t[2] < 1U) || (t[2] > 31U)) return;
	if((t[3] > 23U) || (t[4] > 59U) || (t[5] > 59U)) return;
	memcpy(cal_ref, t, 6U);
	cal_adj = adj;
	cal_set = flag;
	cal_have_ref = 1U;
}

static UINT8 *put_num(UINT8 *p, INT32 v, UINT8 plus)
{
	UINT8 d[10];
	UINT8 n = 0U;
	UINT32 u = mag(v);

	if(v < 0) *p++ = '-';
	else if(plus) *p++ = '+';
	do
	{
		d[n++] = (UINT8)('0' + (UINT8)(u % 10UL));
		u /= 10UL;
	} while(u);
	while(n) *p++ = d[--n];
	return p;
}

static UINT8 *put2(UINT8 *p, UINT8 v, UINT8 sep)
{
	*p++ = (UINT8)('0' + v / 10U);
	*p++ = (UINT8)('0' + v % 10U);
	*p++ = sep;
	return p;
}

/* A line for the file at p, with no line end. Returns where it stops,
   which is p when the file is not to have the line. */
UINT8 *cal_line(UINT8 key, UINT8 *p) BANKED
{
	if(key == CAL_KEY_RATE)
	{
		if(!cal_rate) return p;
		memcpy(p, "RTCCAL=", 7U);
		p = put_num(p + 7, (INT32)cal_days, 0U);
		*p++ = ',';
		return put_num(p, cal_secs, 0U);
	}
	if(!cal_have_ref) return p;
	memcpy(p, "RTCREF=20", 9U);
	p += 9;
	p = put2(p, cal_ref[0], '-');
	p = put2(p, cal_ref[1], '-');
	p = put2(p, cal_ref[2], ' ');
	p = put2(p, cal_ref[3], ':');
	p = put2(p, cal_ref[4], ':');
	p = put2(p, cal_ref[5], ' ');
	p = put_num(p, cal_adj, 1U);
	*p++ = ' ';
	*p++ = cal_set ? '1' : '0';
	return p;
}

/* ---- boot ---- */

/* now is a good reading of the chip, or lost is set: the clock prompt came
   up, so the clock lost its time and nothing is known of its drift since
   the reference. Returns CAL_ bits: with CAL_CLOCK now has been moved to
   where the clock should be. */
UINT8 cal_boot(UINT8 *now, UINT8 lost) BANKED
{
	UINT32 n;
	UINT32 r;
	INT32 due;
	INT32 step;

	if(lost)
	{
		if(!cal_have_ref) return 0U;
		cal_have_ref = 0U;
		return CAL_FILE;
	}
	if(!cal_rate) return 0U;
	if(!cal_have_ref)
	{
		/* a line with no reference, typed into a file that never had a
		   TIME SET or left by a clock that lost its time: it counts from
		   here. Not a TIME SET, so the next one measures nothing. */
		memcpy(cal_ref, now, 6U);
		cal_adj = 0;
		cal_set = 0U;
		cal_have_ref = 1U;
		return CAL_FILE;
	}
	n = secs(now);
	r = secs(cal_ref);
	if(n <= r) return 0U;
	due = due_in(n - r);
	step = due - cal_adj;
	if(mag(step) < CAL_STEP) return 0U;
	date(n + (UINT32)step, now);
	cal_adj = due;
	return CAL_CLOCK | CAL_FILE;
}

/* ---- TIME SET ---- */

/* The clock read old (when old_ok) and has been set to set, which is the
   new reference. 1 when there is something to ask: new_days and new_secs
   are then what RTCCAL= should be, and cal_accept takes them.

   That needs a reference that was a TIME SET a week or more before. The
   seconds this set moved the clock and the ones put in since the reference
   are what the clock drifted over that time. A set that moves the clock by
   about a quarter of an hour or a multiple is a change of time zone or of
   summer time: that part is not drift. More than a second in CAL_FASTEST
   is no drift either. And when the line as it is already accounts for the
   drift to within CAL_ERR seconds, there is nothing to ask. */
UINT8 cal_timeset(const UINT8 *old, UINT8 old_ok, const UINT8 *set) BANKED
{
	UINT32 n = secs(set);
	UINT32 span;
	UINT32 hours;
	INT32 e;
	INT32 q;
	INT32 tot;
	UINT8 ask = 0U;

	if(cal_have_ref && cal_set && old_ok && (n > secs(cal_ref)))
	{
		span = n - secs(cal_ref);
		if((span >= CAL_SPAN) && (span <= CAL_SPAN_MAX))
		{
			e = (INT32)(n - secs(old));
			q = (e + ((e < 0) ? -450 : 450)) / 900;
			if(q && (mag(e - q * 900) <= 120UL)) e -= q * 900;
			tot = cal_adj + e;
			if((mag(tot - due_in(span)) >= CAL_ERR) && (mag(tot) <= span / CAL_FASTEST))
			{
				/* as whole days, and the seconds that go with them */
				hours = span / 3600UL;
				new_days = (UINT16)((span + DAY / 2UL) / DAY);
				new_secs = (INT32)((mag(tot) * new_days * 24UL + hours / 2UL) / hours);
				if(tot < 0) new_secs = -new_secs;
				ask = 1U;
			}
		}
	}
	memcpy(cal_ref, set, 6U);
	cal_adj = 0;
	cal_set = 1U;
	cal_have_ref = 1U;
	return ask;
}

/* A on the question: what cal_timeset measured is the line */
void cal_accept(void) BANKED
{
	cal_days = new_days;
	cal_secs = new_secs;
	rate_set();
}

#ifndef CAL_HOST

/* ---- the question ---- */

UINT8 draw_colors(void);	/* vram_put.s */
UINT8 pad_take(void);		/* sgb.s */

/* A piece of it: at cell (col, row) in the 8px font, or from pixel
   (x12, y12) in a 12px one */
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

/* After a TIME SET that cal_timeset measured (docs/prompts.md "Clock
   calibration"), in the frame of the clock prompt:
       CALIBRATE CLOCK?
       LOST 14 SEC
       IN 10 DAYS
       [B]no    [A]yes
   A takes the two numbers for RTCCAL=. The caller writes the file and
   draws its page again. */
void cal_prompt(void) BANKED
{
	UINT8 s[20];
	UINT8 *p;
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
	memcpy(s, "CALIBRATE CLOCK?", 17U);
	ptext(s, 1U, 4U, 8U, 24U);

	if(new_secs < 0)
	{
		memcpy(s, "GAINED ", 7U);
		p = s + 7;
	}
	else
	{
		memcpy(s, "LOST ", 5U);
		p = s + 5;
	}
	p = put_num(p, (INT32)mag(new_secs), 0U);
	memcpy(p, " SEC", 5U);
	ptext(s, 1U, 6U, 8U, 48U);
	memcpy(s, "IN ", 3U);
	p = put_num(s + 3, (INT32)new_days, 0U);
	memcpy(p, " DAYS", 6U);
	ptext(s, 1U, 8U, 8U, 64U);

	memcpy(s, "[B]no", 6U);
	ptext(s, 1U, 11U, 8U, 100U);
	memcpy(s, "[A]yes", 7U);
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
	pad_take();		/* the answer is not a press for the page under it */
	if(keys & J_A) cal_accept();
}

#endif
