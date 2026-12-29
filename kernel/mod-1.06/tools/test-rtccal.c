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
	load("1,-2\r\n", "2026-12-02 10:15:32 -17 1\r\n");
	CHECK(cal_rate == -43200 && cal_have_ref && cal_adj == -17 && cal_set);
	CHECK(!strcmp(line(CAL_KEY_RATE), "RTCCAL=1,-2"));
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2026-12-02 10:15:32 -17 1"));
	load("10, 14", "2026-12-02 10:15:32 +4 0");
	CHECK(cal_rate == 61714 && cal_adj == 4 && !cal_set);
	CHECK(!strcmp(line(CAL_KEY_RATE), "RTCCAL=10,14"));
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2026-12-02 10:15:32 +4 0"));
	load("1,25", NULL);			/* faster than drift can be: no line */
	CHECK(cal_rate == 0 && !cal_have_ref && !line(CAL_KEY_RATE)[0] && !line(CAL_KEY_REF)[0]);
	load("1,24", NULL);
	CHECK(cal_rate == 3600);
	load("7", NULL);			/* one number, zero days, zero seconds */
	CHECK(cal_rate == 0);
	load("0,5", NULL);
	CHECK(cal_rate == 0);
	load("7,0", NULL);
	CHECK(cal_rate == 0);
	load("1,2", "2026-13-02 10:15:32");	/* not a date */
	CHECK(!cal_have_ref);
	load("1,2", "2026-12-02 10:15:32");	/* a bare date */
	CHECK(cal_have_ref && cal_adj == 0 && !cal_set);

	/* boot: nothing with no lines */
	load(NULL, NULL);
	T(a, 26, 12, 2, 10, 0, 0);
	CHECK(cal_boot(a, 0) == 0 && !cal_have_ref);
	/* nor with only a reference */
	load(NULL, "2026-11-02 10:00:00 +0 1");
	CHECK(cal_boot(a, 0) == 0);

	/* a rate and no reference: the reference is now */
	load("1,2", NULL);
	CHECK(cal_boot(a, 0) == CAL_FILE);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2026-12-02 10:00:00 +0 0"));

	/* slow by 2 s a day, ten days on: 20 s forward */
	load("1,2", "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 12, 10, 0, 0);
	CHECK(cal_boot(a, 0) == (CAL_CLOCK | CAL_FILE));
	T(b, 26, 12, 12, 10, 0, 20);
	CHECK(!memcmp(a, b, 6) && cal_adj == 20);
	CHECK(cal_boot(a, 0) == 0);		/* and nothing more at the next boot */
	/* the same typed as 10 days and 20 seconds */
	load("10,20", "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 12, 10, 0, 0);
	CHECK(cal_boot(a, 0) == (CAL_CLOCK | CAL_FILE) && !memcmp(a, b, 6));

	/* under five seconds due: left alone */
	load("1,2", "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 4, 9, 59, 59);
	CHECK(cal_boot(a, 0) == 0);
	/* 12 due, 8 in already: 4 is left for later */
	load("1,2", "2026-12-02 10:00:00 +8 1");
	T(a, 26, 12, 8, 10, 0, 0);
	CHECK(cal_boot(a, 0) == 0);

	/* fast: back over midnight and the year */
	load("1,-2", "2026-12-22 00:00:00 +0 1");
	T(a, 27, 1, 1, 0, 0, 5);
	CHECK(cal_boot(a, 0) == (CAL_CLOCK | CAL_FILE));
	T(b, 26, 12, 31, 23, 59, 45);
	CHECK(!memcmp(a, b, 6) && cal_adj == -20);

	/* a clock behind its reference is left alone */
	load("1,2", "2026-12-22 00:00:00 +0 1");
	T(a, 26, 12, 21, 0, 0, 0);
	CHECK(cal_boot(a, 0) == 0);

	/* the clock lost its time: the reference goes, the rate stays */
	load("1,2", "2026-12-02 10:00:00 +0 1");
	CHECK(cal_boot(a, 1) == CAL_FILE && !cal_have_ref && cal_rate == 43200);
	CHECK(cal_boot(a, 1) == 0);

	/* TIME SET: the first one is only the reference */
	load(NULL, NULL);
	T(a, 26, 12, 2, 10, 0, 0);
	CHECK(cal_timeset(a, 1, a) == 0);
	CHECK(cal_have_ref && cal_set && cal_adj == 0 && cal_rate == 0);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2026-12-02 10:00:00 +0 1"));

	/* thirty days on the clock is 60 s behind: asked, and B leaves no line */
	T(a, 27, 1, 1, 9, 59, 0);
	T(b, 27, 1, 1, 10, 0, 0);
	CHECK(cal_timeset(a, 1, b) == 1 && new_days == 30 && new_secs == 60);
	CHECK(cal_rate == 0 && !line(CAL_KEY_RATE)[0]);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2027-01-01 10:00:00 +0 1"));
	/* A writes it */
	cal_accept();
	CHECK(!strcmp(line(CAL_KEY_RATE), "RTCCAL=30,60") && cal_rate == 43200);

	/* not a whole number of days: 9.6 days and 13 s is 10 days and 14 s */
	load(NULL, "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 12, 0, 23, 47);
	T(b, 26, 12, 12, 0, 24, 0);
	CHECK(cal_timeset(a, 1, b) == 1 && new_days == 10 && new_secs == 14);

	/* corrected at 2 s a day (+60 in), and still 30 s behind after 30
	   days: 90 s over 30 days */
	load("1,2", "2026-12-02 10:00:00 +60 1");
	T(a, 27, 1, 1, 9, 59, 30);
	T(b, 27, 1, 1, 10, 0, 0);
	CHECK(cal_timeset(a, 1, b) == 1 && new_days == 30 && new_secs == 90);
	/* corrected too far: 60 in, 20 ahead */
	load("1,2", "2026-12-02 10:00:00 +60 1");
	T(a, 27, 1, 1, 10, 0, 20);
	CHECK(cal_timeset(a, 1, b) == 1 && new_secs == 40);
	/* corrected and right, or within two seconds: nothing to ask */
	load("1,2", "2026-12-02 10:00:00 +60 1");
	CHECK(cal_timeset(b, 1, b) == 0 && cal_rate == 43200);
	load("1,2", "2026-12-02 10:00:00 +60 1");
	T(a, 27, 1, 1, 9, 59, 58);
	CHECK(cal_timeset(a, 1, b) == 0);
	/* the seconds due that no boot had put in yet are not an error */
	load("1,2", "2026-12-02 10:00:00 +56 1");
	T(a, 27, 1, 1, 9, 59, 56);
	CHECK(cal_timeset(a, 1, b) == 0);
	/* fast */
	load(NULL, "2026-12-02 10:00:00 +0 1");
	T(a, 27, 1, 1, 10, 1, 0);
	CHECK(cal_timeset(a, 1, b) == 1 && new_secs == -60);
	cal_accept();
	CHECK(!strcmp(line(CAL_KEY_RATE), "RTCCAL=30,-60"));
	/* a line for a clock with no drift at all: asked, and A drops it */
	load("1,2", "2026-12-02 10:00:00 +0 1");
	CHECK(cal_timeset(b, 1, b) == 1 && new_secs == 0);
	cal_accept();
	CHECK(cal_rate == 0 && !line(CAL_KEY_RATE)[0]);
	/* a clock two seconds off with no line */
	load(NULL, "2026-12-02 10:00:00 +0 1");
	T(a, 27, 1, 1, 9, 59, 58);
	CHECK(cal_timeset(a, 1, b) == 0);

	/* under a week: the reference moves, nothing is asked */
	load("1,2", "2026-12-28 10:00:00 +0 1");
	T(a, 27, 1, 1, 9, 59, 0);
	CHECK(cal_timeset(a, 1, b) == 0 && cal_rate == 43200 && cal_adj == 0);
	CHECK(!strcmp(line(CAL_KEY_REF), "RTCREF=2027-01-01 10:00:00 +0 1"));
	/* a week to the second */
	load(NULL, "2026-12-25 10:00:00 +0 1");
	CHECK(cal_timeset(a, 1, b) == 1 && new_days == 7 && new_secs == 60);

	/* an hour forward for summer time, with 60 s of drift under it */
	load(NULL, "2026-12-02 10:00:00 +0 1");
	T(a, 27, 1, 1, 9, 59, 0);
	T(b, 27, 1, 1, 11, 0, 0);
	CHECK(cal_timeset(a, 1, b) == 1 && new_days == 30 && new_secs == 60);
	/* an hour back and nothing else */
	load(NULL, "2026-12-02 10:00:00 +0 1");
	T(a, 27, 1, 1, 11, 0, 0);
	T(b, 27, 1, 1, 10, 0, 0);
	CHECK(cal_timeset(a, 1, b) == 0);
	/* five minutes over ten days is not drift */
	load("1,2", "2026-12-02 10:00:00 +0 1");
	T(a, 26, 12, 12, 9, 55, 0);
	T(b, 26, 12, 12, 10, 0, 0);
	CHECK(cal_timeset(a, 1, b) == 0 && cal_rate == 43200 && cal_set);
	/* a reference that was not a TIME SET, or a clock that could not be read */
	load("1,2", "2026-12-02 10:00:00 +0 0");
	T(a, 27, 1, 1, 9, 59, 30);
	T(b, 27, 1, 1, 10, 0, 0);
	CHECK(cal_timeset(a, 1, b) == 0 && cal_set);
	load("1,2", "2026-12-02 10:00:00 +0 1");
	CHECK(cal_timeset(a, 0, b) == 0);
	/* the clock set to before its reference */
	load(NULL, "2027-02-02 10:00:00 +0 1");
	CHECK(cal_timeset(a, 1, b) == 0 && cal_set);
	/* four years, and more */
	load(NULL, "2023-01-02 10:00:00 +0 1");
	T(a, 27, 1, 1, 10, 0, 0);
	T(b, 27, 1, 1, 10, 7, 0);
	CHECK(cal_timeset(a, 1, b) == 1 && new_days == 1460 && new_secs == 420);
	load(NULL, "2022-12-02 10:00:00 +0 1");
	CHECK(cal_timeset(a, 1, b) == 0);

	printf(fails ? "%d failed\n" : "rtccal: all passed\n", fails);
	return fails ? 1 : 0;
}
