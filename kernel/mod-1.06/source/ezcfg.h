/* mod: /EZGB.CFG, the settings file (ezcfg.c) */
#ifndef EZCFG_H
#define EZCFG_H

extern UINT8 tab_to_sd;		/* START left the SET tab: sdlist.c goes to the SD tab */
extern UINT8 cfg_dry;		/* main() sets it when the boot showed BATTERY DRY */

void console_init(void) __banked;		/* first thing in main() */
void cfg_boot(void) __banked;			/* the card is mounted */
UINT8 cfg_fastlaunch(void) __banked;		/* boot: 1 when FLAUNCH= is to be launched */
void cfg_launch(UINT8 count) __banked;			/* a game is about to be loaded */
void cfg_timeset_before(void) __banked;		/* TIME SET confirmed, before the chip is written */
UINT8 cfg_timeset(const UINT8 *t) __banked;	/* TIME SET confirmed; 1: draw the page again */
void cfg_autosave_set(UINT8 v) __banked;	/* the AUTO SAVE box changed */
#define SET_RESUME	2U				/* set_page2's start for the last row of page 1 */
#define SET_PAGE2	3U				/* and for the first rows of pages 2 and 3 */
#define SET_PAGE3	9U
UINT8 set_page2(UINT8 start) __banked;		/* setpage.c: the cursor in the mod's SET rows */
void set_page1_rows(void) __banked;		/* setpage.c: the mod's rows of page 1 */
UINT8 cfg_played(UINT8 *dst) __banked;		/* "Played Oct 23 14:05" into dst (20 bytes); 0 with no stored clock */
void cfg_backup(void) __banked;			/* a save backup was written at boot */

/* the settings, for setpage.c */
#define FLAUNCH_MAX	122U

void set_check_ring(UINT8 y, UINT8 sel) __banked;	/* setpage.c */

/* The pad (sgb.s, modmisc.c). joypad() is what is held; pad_take() is the
   buttons that went down since it was last called, each press once.
   pad_menu() is for a menu's loop: the directions with a repeat (at once,
   after 24 frames, then every 6) and A, B, SELECT and START once a press. */
UINT8 pad_take(void);
UINT8 pad_menu(void) __banked;

/* What a theme does to color() (ezcfg.c, theme_apply) */
extern UINT8 acc_idx;
extern UINT8 pop_idx;

/* The cursor of the SET tab and the active tab of the 8px strip: the
   background color on the ink, which a theme turns into its accent. As
   received they were black on dark gray, which the Chinese build keeps:
   its text is drawn by its own code. */
#ifdef LANG_ZH
#define SEL_INK	BLACK
#define SEL_PAPER	DKGREY
#else
#define SEL_INK	WHITE
#define SEL_PAPER	BLACK
#endif
extern UINT8 cfg_rtcsd, cfg_bootrom, cfg_theme, cfg_ui, cfg_sgb, cgb_mode, tags_hide, files_hide, cfg_daily, sgb_auto, custom_ok, cfg_can_jump;
extern char cfg_flaunch[FLAUNCH_MAX + 1U];
#define THEMES		8U
#define CFG_BOOTROM	0U
#define CFG_THEME	1U
#define CFG_FONT	2U
#define CFG_SGB		3U
#define CFG_OTHER	4U
extern UINT8 fw_mod[2];		/* the firmware mod's version, major and minor; 0, 0 when it gives none */
extern UINT8 fw_bad_load;	/* the longest run of a ROM load in sectors on a firmware that may lose bytes, else 0 (Bank_fun.c) */
void cfg_changed(UINT8 what) __banked;
void cfg_flush(void) __banked;		/* the SET tab's changes to the file */
UINT8 cfg_flaunch_pick(const char *name) __banked;
UINT8 cfg_skip_ok(void) __banked;
extern UINT8 pick_rom;
UINT8 sgb_record(void) __banked;
UINT8 theme_now(void) __banked;
extern UINT8 custom_ch[9];
void cfg_colors_changed(void) __banked;
void cfg_colors_seed(UINT8 *dst) __banked;

/* modmisc.c: a name that scrolls in its field, one at a time */
void mq_start(const UINT8 *s, UINT8 x, UINT8 row, UINT8 cells, UINT8 ink, UINT8 paper) __banked;
void mq_step(void) __banked;		/* once a frame */
void mq_stop(void) __banked;		/* the name is off the screen */

#endif
