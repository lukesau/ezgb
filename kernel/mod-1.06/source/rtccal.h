/* mod: the clock's drift correction (rtccal.c) */
#ifndef RTCCAL_H
#define RTCCAL_H

/* Times are six bytes as ezcfg.c keeps them: year (two digits), month,
   day, hour, minute, second. */

extern UINT8 cal_on;		/* the file has RTCCAL= */
extern INT32 cal_rate;		/* RTCCAL=: one second is added every this many, taken off when negative; 0 none */
extern UINT8 cal_have_ref;	/* the file has RTCREF= */

#define CAL_CLOCK	1U		/* cal_boot: now is corrected, write it to the chip */
#define CAL_FILE	2U		/* cal_boot: write the file */

#define CAL_KEY_RATE	13U		/* ezcfg.c's numbers for the two lines */
#define CAL_KEY_REF	14U

void cal_reset(void) BANKED;
void cal_parse(UINT8 key, const UINT8 *p, const UINT8 *end) BANKED;
UINT8 *cal_line(UINT8 key, UINT8 *p) BANKED;
UINT8 cal_boot(UINT8 *now) BANKED;
void cal_timeset(const UINT8 *old, UINT8 old_ok, const UINT8 *set) BANKED;

#endif
