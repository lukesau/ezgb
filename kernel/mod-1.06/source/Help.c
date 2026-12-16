
#include <gb/gb.h>
#include "ezgb_hw.h"
#include <gb/drawing.h>
#include <string.h>
#include "main.h"


#define HELP_BANK
#include "banks.h"

#include "Help.h"
#include "ezcfg.h"
UINT8 pad_take(void);	/* mod: sgb.s */


extern void _ultoa(unsigned long value, char *string, unsigned char radix) __banked;
extern UINT8 SD_buffer[0x200];

// --------------------------------------------------------------------
UINT8 ramfun_Get_FPGA_ver(void)
{	
	UINT8 Read_SPI;
	/*	
	HW_BEGIN();
	HW_SPI_WRITE_EN = 0x01;
	HW_END(); */
	
	Read_SPI =  HW_WINDOW_REG;
	/*
	HW_BEGIN();
	HW_SPI_WRITE_EN = 0x00;
	HW_END();*/
	
	return Read_SPI;	
}
// --------------------------------------------------------------------
	




// --------------------------------------------------------------------
/* mod: the tab says what runs on the cart, a line each: the firmware with its
   mod's version, when it gives one (ezcfg.c fw_detect), the kernel with
   its mod's, the site, where the mod is from, and the SD speed.
   The 8px font: rows 3, 5, 7, 9 and 10, 12. The 12px fonts: from x 4 at
   pixel rows 24, 44, 64, 84 and 96, 116. The Chinese build, whose rows are
   12 pixels: rows 3, 4, 5, 6 and 7, 8. */
#ifdef LANG_ZH
#define HELP_FW		3
#define HELP_KERNEL	4
#define HELP_SITE	5
#define HELP_GIT	6
#define HELP_SD		8
#else
#include "list12.h"
#include "font12.h"
#define HELP_FW		3
#define HELP_KERNEL	5
#define HELP_SITE	7
#define HELP_GIT	9
#define HELP_SD		12

/* a line of the 12px tab; the text may be a literal of this bank, so it
   goes over on the stack */
static void help12(const char *t, UINT8 y)
{
	UINT8 b[21];
	UINT8 i;

	for(i = 0U; (i < 20U) && t[i]; i++) b[i] = (UINT8)t[i];
	b[i] = 0U;
	font12_draw(b, 4U, y, F12_NORMAL);
}
#endif

/* "FW6 MOD 1.2", or "FW6" when the firmware gives no version, into b (20
   bytes: at most "FW255 MOD 255.255"). Returns the length. */
static UINT8 fw_line(char *b, UINT8 fw)
{
	UINT8 n;

	b[0] = 'F';
	b[1] = 'W';
	_ultoa(fw, b + 2, 10u);
	if(fw_mod[0])
	{
		n = (UINT8)strlen(b);
		b[n] = ' '; b[n + 1U] = 'M'; b[n + 2U] = 'O'; b[n + 3U] = 'D'; b[n + 4U] = ' ';
		_ultoa(fw_mod[0], b + n + 5U, 10u);
		n = (UINT8)strlen(b);
		b[n] = '.';
		_ultoa(fw_mod[1], b + n + 1U, 10u);
	}
	return (UINT8)strlen(b);
}

void Help_window(void)__banked
{
	UINT8 i;
	UINT8 n;
	BYTE keysrepeat;
	char msg[20];

	hw_set_page(A000Address_read_FPGA_ver);
	i = ramfun_Get_FPGA_ver();
	hw_set_page(A000Address_TF);
	n = fw_line(msg, i);

	/* Clear strip at the top right (safe in zh too: Draw_Text uses the 12px APA
	   APA entry point and box no longer disturbs the console font) */
	color(WHITE,WHITE,SOLID);
	box(15*8,0,159,7,M_FILL);
	color(BLACK,WHITE,SOLID);

	/* mod: once the firmware mod's SD recovery has dropped the card clock
	   to half speed it reports weekday 7 in the RTC window, a value the
	   clock chip never holds (stage0/docs/sd-recovery.md). On stock
	   firmware, and at full speed, nothing is shown. */
	hw_set_page(A000Address_RTC);
	i = *((volatile UINT8 *)(Base_RTCbuffer + 0xC)) & 0x07U;
	hw_set_page(A000Address_TF);

#ifndef LANG_ZH
	if(ui_font)
	{
		help12(msg, 24U);
		help12(UI_HELP_KERNEL, 44U);
		help12(UI_HELP_SITE, 64U);
		help12("github.com/lukesau/", 84U);
		help12("ezgb", 96U);		/* nothing under the first row's g */
		if(i == 7U) help12("SD SPEED: HALF", 116U);
	}
	else
#endif
	{
	Draw_Text(msg, n, 0, HELP_FW);
	Draw_Text(UI_HELP_KERNEL, UI_LEN(UI_HELP_KERNEL), 0, HELP_KERNEL);
	Draw_Text(UI_HELP_SITE, UI_LEN(UI_HELP_SITE), 0, HELP_SITE);
	/* mod: where the mod is from, as the 0918 mod's HELP tab has it */
	Draw_Text("github.com/lukesau/", 19, 0, HELP_GIT);
	Draw_Text("ezgb", 4, 0, HELP_GIT + 1);
	if(i == 7U) Draw_Text("SD SPEED: HALF", 14, 0, HELP_SD);
	}

	while(1)
	{
		wait_vbl_done();
		keysrepeat = pad_take();	/* mod: once a press, so a held SELECT does not go on round the tabs */
		/* Firmware update used to hook in here on A; that path (and
		   Check_FW_update) was never finished, so only SELECT leaves this page. */
		if(keysrepeat &  J_SELECT){
			return;
		}
		/* mod: START leaves too, as on the SET tab. Both go to the SD tab
		   from here; START is let go first, since there it is the recent
		   list. */
		if(keysrepeat & J_START){
			while(joypad() & J_START) wait_vbl_done();
			return;
		}
	}
}