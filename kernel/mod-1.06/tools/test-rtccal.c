/* Host test of source/rtccal.c: tools/test-rtccal.sh */
#define CAL_HOST
#include "../source/rtccal.c"
#include <stdio.h>
#include <time.h>

static int fails;
#define CHECK(c) do { if(!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while(0)

static void T(UINT8 *t, int y, int mo, int d, int h, int mi, int s)
{
	t[0] = y; t[1] = mo; t[2] = d; t[3] = h; t[4] = mi; t[5] = s;
}

static void load(const char *rate, const char *ref)
{
	cal_reset();
	if(rate) cal_parse(CAL_KEY_RATE, (const UINT8 *)rate, (const UINT8 *)rate + strlen(rate));
	if(ref) cal_parse(CAL_KEY_REF, (const UINT8 *)ref, (const UINT8 *)ref + strlen(ref));
}

static const char *line(UINT8 key)
{
	static char b[64];
	UINT8 *e = cal_line(key, (UINT8 *)b);
	*e = 0;
	return b;
}

int main(void)
{
	UINT8 a[6], b[6];
	UINT32 s;
	struct tm tm;
	time_t t0, tt;

	/* secs and date against the C library, every 9973 s from 2000 to 2099 */
	memset(&tm, 0, sizeof tm);
	tm.tm_year = 100; tm.tm_mday = 1;
	t0 = timegm(&tm);
	for(s = 0; s < 3155760000UL - 9973UL; s += 9973UL)
	{
		tt = t0 + s;
		gmtime_r(&tt, &tm);
		T(a, tm.tm_year - 100, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
		if(secs(a) != s) { printf("FAIL secs at %u\n", (unsigned)s); fails++; break; }
		date(s, b);
		if(memcmp(a, b, 6)) { printf("FAIL date at %u\n", (unsigned)s); fails++; break; }
	}

	/* the lines */
	load("-43200\r\n", "2026-12-02 10:15:32 -17 1\r\n");
	CHECK(cal_on && cal_rate == -43200 && cal_have_ref && cal_adj == -17 && cal_set);
	CHECK(!strcmp(line(CAL_KEY_RATE), "RTCCAL=-43200"));
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2026-12-02 10:15:32 -17 1"));
	load("0", "2026-12-02 10:15:32 +4 0");
	CHECK(cal_on && cal_rate == 0 && cal_adj == 4 && !cal_set);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2026-12-02 10:15:32 +4 0"));
	load("60", NULL);			/* faster than drift can be: no rate */
	CHECK(cal_on && cal_rate == 0 && !cal_have_ref);
	load("43200", "2026-13-02 10:15:32");	/* not a date */
	CHECK(!cal_have_ref);
	load("43200", "2026-12-02 10:15:32");	/* a bare date */
	CHECK(cal_have_ref && cal_adj == 0 && !cal_set);

	/* boot: off with no RTCCAL= */
	load(NULL, NULL);
	T(a, 26, 12, 2, 10, 0, 0);
	CHECK(cal_boot(a) == 0);

	/* a rate and no anchor: the anchor is now */
	load("43200", NULL);
	CHECK(cal_boot(a) == CAL_FILE);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2026-12-02 10:00:00 +0 0"));

	/* slow by 2 s a day, ten days on: 20 s forward */
	load("43200", "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 12, 10, 0, 0);
	CHECK(cal_boot(a) == (CAL_CLOCK | CAL_FILE));
	T(b, 26, 12, 12, 10, 0, 20);
	CHECK(!memcmp(a, b, 6) && cal_adj == 20);
	CHECK(cal_boot(a) == 0);		/* and nothing more at the next boot */

	/* under five seconds due: left alone */
	load("43200", "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 4, 9, 59, 59);
	CHECK(cal_boot(a) == 0);
	/* 12 due, 8 in already: 4 is left for later */
	load("43200", "2026-12-02 10:00:00 +8 1");
	T(a, 26, 12, 8, 10, 0, 0);
	CHECK(cal_boot(a) == 0);

	/* fast: back over midnight and the year */
	load("-43200", "2026-12-22 00:00:00 +0 1");
	T(a, 27, 1, 1, 0, 0, 5);
	CHECK(cal_boot(a) == (CAL_CLOCK | CAL_FILE));
	T(b, 26, 12, 31, 23, 59, 45);
	CHECK(!memcmp(a, b, 6) && cal_adj == -20);

	/* a clock behind its anchor is left alone */
	load("43200", "2026-12-22 00:00:00 +0 1");
	T(a, 26, 12, 21, 0, 0, 0);
	CHECK(cal_boot(a) == 0);

	/* TIME SET: off with no RTCCAL= */
	load(NULL, NULL);
	T(a, 26, 12, 2, 10, 0, 0);
	cal_timeset(a, 1, a);
	CHECK(!cal_have_ref);

	/* armed: the first set is the anchor */
	load("0", NULL);
	cal_timeset(a, 1, a);
	CHECK(cal_rate == 0 && cal_have_ref && cal_set && cal_adj == 0);

	/* thirty days on the clock is 60 s behind: a second every 43200 */
	T(a, 27, 1, 1, 9, 59, 0);
	T(b, 27, 1, 1, 10, 0, 0);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == 43200);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2027-01-01 10:00:00 +0 1"));

	/* corrected at 43200 (+60 in), and still 30 s behind after 30 days:
	   90 s over 30 days */
	load("43200", "2026-12-02 10:00:00 +60 1");
	T(a, 27, 1, 1, 9, 59, 30);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == 28800);
	/* corrected too far: 60 in, 20 ahead */
	load("43200", "2026-12-02 10:00:00 +60 1");
	T(a, 27, 1, 1, 10, 0, 20);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == 64800);
	/* corrected and right: the rate stays */
	load("43200", "2026-12-02 10:00:00 +60 1");
	cal_timeset(b, 1, b);
	CHECK(cal_rate == 43200);
	/* fast */
	load("0", "2026-12-02 10:00:00 +0 1");
	T(a, 27, 1, 1, 10, 1, 0);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == -43200);
	/* no drift at all */
	load("43200", "2026-12-02 10:00:00 +0 1");
	cal_timeset(b, 1, b);
	CHECK(cal_rate == 0 && cal_on);

	/* under a week: the anchor moves, the rate stays */
	load("43200", "2026-12-28 10:00:00 +0 1");
	T(a, 27, 1, 1, 9, 59, 0);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == 43200 && cal_adj == 0);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2027-01-01 10:00:00 +0 1"));

	/* an hour forward for summer time, with 60 s of drift under it */
	load("0", "2026-12-02 10:00:00 +0 1");
	T(a, 27, 1, 1, 9, 59, 0);
	T(b, 27, 1, 1, 11, 0, 0);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == 43260);		/* the span is an hour longer */
	/* five minutes over a week is not drift */
	load("43200", "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 12, 9, 55, 0);
	T(b, 26, 12, 12, 10, 0, 0);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == 43200 && cal_set);
	/* an anchor that was not a TIME SET, or a clock that could not be read */
	load("43200", "2026-12-02 10:00:00 +0 0");
	T(a, 27, 1, 1, 9, 59, 30);
	T(b, 27, 1, 1, 10, 0, 0);
	cal_timeset(a, 1, b);
	CHECK(cal_rate == 43200 && cal_set);
	load("43200", "2026-12-02 10:00:00 +0 1");
	cal_timeset(a, 0, b);
	CHECK(cal_rate == 43200);

	printf(fails ? "%d failed\n" : "rtccal: all passed\n", fails);
	return fails ? 1 : 0;
}
