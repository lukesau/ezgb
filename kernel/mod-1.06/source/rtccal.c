/* ============================================================================
   rtccal.c  -  mod: the clock's drift correction
   ----------------------------------------------------------------------------
   The clock chip has no trim, so a crystal that is off by a second or two a
   day is corrected here, from two lines of /EZGB.CFG (docs/ezgb-cfg.md):

     RTCCAL=43200                      one second is added every 43200 the
                                       clock runs, taken off when negative.
                                       0: nothing yet. No line: all of this
                                       is off
     RTCREF=2026-12-02 10:15:32 +4 1   the anchor: when the clock was last
                                       right, the seconds put in since, and
                                       1 when the anchor is a TIME SET

   At boot the seconds due since the anchor are worked out, and when the
   clock is five or more from that it is stepped (cal_boot). The anchor
   stays where it is and the count goes up, so nothing is lost to rounding.

   The rate is measured, not typed: a TIME SET a week or more after the
   last one knows how far the clock was off and over how long (cal_timeset).
   A rate typed into the file is used as it is until then.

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
#include <string.h>
#include "modbank.h"
#endif

#include "rtccal.h"

#define CAL_STEP	5		/* the clock is stepped when it is this many seconds off */
#define CAL_SPAN	604800UL	/* a rate is measured over a week or more */
#define CAL_FASTEST	3600UL		/* a second in fewer than this is not drift */
#define DAY		86400UL

UINT8 cal_on;
INT32 cal_rate;
UINT8 cal_have_ref;
static UINT8 cal_ref[6];
static INT32 cal_adj;		/* seconds put in since the anchor */
static UINT8 cal_set;		/* the anchor is a TIME SET */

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

void cal_reset(void) BANKED
{
	cal_on = 0U;
	cal_rate = 0;
	cal_have_ref = 0U;
	cal_adj = 0;
	cal_set = 0U;
}

/* ---- the two lines ---- */

/* The value of a line, p to end. RTCCAL: one number, with a sign.
   RTCREF: eight, split on anything that is not a digit, the last two
   digits of each of the first six, and a sign on the seventh. */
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

	if(key == CAL_KEY_RATE) i = 6U;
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
		cal_on = 1U;
		cal_rate = (mag(adj) >= CAL_FASTEST) ? adj : 0;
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

/* A line for the file at p, with no line end. Returns where it stops. */
UINT8 *cal_line(UINT8 key, UINT8 *p) BANKED
{
	if(key == CAL_KEY_RATE)
	{
		memcpy(p, "RTCCAL=", 7U);
		return put_num(p + 7, cal_rate, 0U);
	}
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

/* now is a good reading of the chip. Returns CAL_ bits: with CAL_CLOCK now
   has been moved to where the clock should be. */
UINT8 cal_boot(UINT8 *now) BANKED
{
	UINT32 n;
	UINT32 r;
	INT32 due;
	INT32 step;

	if(!cal_on) return 0U;
	if(!cal_have_ref)
	{
		/* a rate with no anchor, typed into the file or left by a clock
		   that lost its time: it counts from here. Not a TIME SET, so
		   the next one measures nothing. */
		memcpy(cal_ref, now, 6U);
		cal_adj = 0;
		cal_set = 0U;
		cal_have_ref = 1U;
		return CAL_FILE;
	}
	if(!cal_rate) return 0U;
	n = secs(now);
	r = secs(cal_ref);
	if(n <= r) return 0U;
	due = (INT32)((n - r) / mag(cal_rate));
	if(cal_rate < 0) due = -due;
	step = due - cal_adj;
	if(mag(step) < CAL_STEP) return 0U;
	date(n + (UINT32)step, now);
	cal_adj = due;
	return CAL_CLOCK | CAL_FILE;
}

/* ---- TIME SET ---- */

/* The clock read old (when old_ok) and has been set to set, which is the
   new anchor. Over a week or more from an anchor that was a TIME SET, the
   seconds this one moved the clock and the ones put in since the anchor
   are what the clock drifted, and give the rate.

   A set that moves the clock by about a quarter of an hour or a multiple
   is a change of time zone or of summer time: that part is not drift. One
   that leaves more than a second in CAL_FASTEST is no drift either, and
   the rate stays as it was. */
void cal_timeset(const UINT8 *old, UINT8 old_ok, const UINT8 *set) BANKED
{
	UINT32 n;
	UINT32 r;
	INT32 e;
	INT32 q;
	INT32 tot;

	if(!cal_on) return;
	if(cal_have_ref && cal_set && old_ok)
	{
		n = secs(set);
		r = secs(cal_ref);
		if((n > r) && ((n - r) >= CAL_SPAN))
		{
			e = (INT32)(n - secs(old));
			q = (e + ((e < 0) ? -450 : 450)) / 900;
			if(q && (mag(e - q * 900) <= 120UL)) e -= q * 900;
			tot = cal_adj + e;
			if(!tot) cal_rate = 0;
			else if(mag(tot) <= (n - r) / CAL_FASTEST)
			{
				cal_rate = (INT32)((n - r) / mag(tot));
				if(tot < 0) cal_rate = -cal_rate;
			}
		}
	}
	memcpy(cal_ref, set, 6U);
	cal_adj = 0;
	cal_set = 1U;
	cal_have_ref = 1U;
}
