/* SPDX-License-Identifier: AGPL-3.0-only OR Apache-2.0
 * Copyright (C) Luke Esau. Dual licensed: the repository's AGPLv3 or the
 * Apache License 2.0, at your choice (LICENSE, LICENSE-APACHE-2.0, and the
 * License section of the README). */
/* The Game Boy Player debug stage1 (issue 16): main() of a
 * STAGE1_CFLAGS=-DGBP_DEBUG build, in place of main.c. It boots the kernel
 * as stage1 does and writes each step to the screen before taking it, so
 * the last line shown is the step that did not come back. No art, no fast
 * launch, no save backup, no kernel picker, no SGB packets.
 *
 * Nothing is written to the cart before the first line is up: crt0's two
 * bank writes aside, the screen comes on from the font alone. Then, a row
 * each:
 *
 *   GBP DEBUG <n>        the build
 *   AF.. BC.. DE.. HL..  the boot ROM's registers
 *   MODE, KEYS           CGB or DMG mode (VBK), the buttons held
 *   HEADER               the logo's byte sum and the header checksum, read
 *                        back from the cart: OK when both are right
 *   FW REG               the version register: the first use of the unlock
 *                        sequence and of the $A000 window
 *   PSRAM                the kernel's battery mark in save RAM, read only
 *   SD READ              sector 0: the busy polls it took and its last two
 *                        bytes (55AA on a formatted card)
 *   MOUNT, KERNEL, LOAD  the file system, EZGB.DAT, its load command
 *
 * A step that fails is tried again every second, with a count. With all of
 * them done it waits two seconds, for as long as B is held, and enters the
 * kernel. */
#include <string.h>
#include "hw.h"
#include "fpga.h"
#include "fat.h"
#include "video.h"

#ifndef GBP_BUILD
#define GBP_BUILD "1"
#endif
#define HANDOFF ((uint8_t *)0xD000)
#define LOGO_SUM 0x1546                 /* the 48 logo bytes at $0104, added up */

extern const uint8_t handoff_start[], handoff_end[];

static uint32_t load_cmd[128];
static uint8_t text[512];
static char line[21];
static uint8_t at;                      /* the column hex() writes next */

static void hex(uint8_t v)
{
    static const char digits[] = "0123456789ABCDEF";

    line[at++] = digits[v >> 4];
    line[at++] = digits[v & 15];
}

static void word(const char *s)
{
    while (*s)
        line[at++] = *s++;
}

static void show(uint8_t row)
{
    line[at] = 0;
    clear_row(row);
    print_at(row, 0, line);
    at = 0;
}

static void say(uint8_t row, const char *s)
{
    word(s);
    show(row);
}

void sd_wait_notice(uint8_t waiting)
{
    if (waiting)
        print_at(8, 8, " BUSY 2S+");
}

void main(void)
{
    const volatile uint8_t *regs = BOOT_REGS;
    const uint8_t *p;
    uint16_t sum = 0;
    uint8_t chk = 0, err, fw, tries = 0, i;

    rNR52 = 0;
    video_init();
    say(0, "GBP DEBUG " GBP_BUILD);
    /* F A C B E D L H */
    word("AF"); hex(regs[1]); hex(regs[0]); word(" BC"); hex(regs[3]); hex(regs[2]);
    show(2);
    word("DE"); hex(regs[5]); hex(regs[4]); word(" HL"); hex(regs[7]); hex(regs[6]);
    show(3);
    word(video_cgb() ? "MODE CGB" : "MODE DMG"); word(" KEYS "); hex(buttons());
    show(4);

    for (p = (const uint8_t *)0x0104; p != (const uint8_t *)0x0134; p++)
        sum += *p;
    for (; p != (const uint8_t *)0x014D; p++)
        chk -= *p + 1;
    word("HEADER "); hex(sum >> 8); hex((uint8_t)sum); word(" "); hex(chk);
    word(sum == LOGO_SUM && chk == *p ? " OK" : " BAD");
    show(5);

    say(6, "FW REG ..");
    fw = fw_version();
    word("FW REG "); hex(fw);
    show(6);

    say(7, "PSRAM ..");
    psram_map(PSRAM_META);
    i = PSRAM[PSRAM_CANARY];
    psram_unmap();
    word("PSRAM "); hex(i);
    show(7);

    for (;;) {
        for (i = 8; i < 12; i++)
            clear_row(i);
        say(8, "SD READ ..");
        fpga_set(FPGA_SRAM_MAP, 0);
        sd_read(0, text);
        word("SD READ "); hex(sd_polls >> 8); hex((uint8_t)sd_polls);
        word(" "); hex(text[510]); hex(text[511]);
        show(8);

        say(9, "MOUNT ..");
        err = fat_mount();
        word("MOUNT "); hex(err);
        show(9);
        if (!err) {
            say(10, "KERNEL ..");
            if (fat_open("/EZGB.DAT"))
                err = FAT_NOT_FOUND;
            word("KERNEL "); hex(err);
            if (!err) {
                word(" "); hex(file_size >> 16); hex((uint8_t)(file_size >> 8)); word("00");
            }
            show(10);
        }
        if (!err) {
            say(11, "LOAD CMD ..");
            err = fat_load_command(load_cmd);
            word("LOAD CMD "); hex(err);
            show(11);
        }
        if (!err)
            break;
        word("RETRY "); hex(++tries);
        show(13);
        wait_frames(60);
    }

    say(13, "ALL OK");
    say(14, "HOLD B TO STAY HERE");
    wait_frames(120);
    while (buttons() & BTN_B)
        ;
    say(16, "ENTERING KERNEL ..");

    /* as main.c from here: the marks the kernel reads, then the hand-off */
    psram_map(PSRAM_META);
    for (i = 0; i < 8; i++)
        PSRAM[PSRAM_BOOT_REGS + i] = BOOT_REGS[i];
    PSRAM[PSRAM_SGB_SENT] = 'S';
    PSRAM[PSRAM_SGB_SENT + 1] = 'N';
    PSRAM[PSRAM_SKIP_FL] = 0;
    PSRAM[PSRAM_SKIP_FL + 1] = 0;
    psram_unmap();
    if (fw >= 5)
        fpga_set(0x7FD3, BOOT_A);
    fpga_set(FPGA_SRAM_MAP, 2);
    fpga_set(FPGA_LOAD_MAP, 1);
    memcpy((void *)WINDOW, load_cmd, 512);
    memcpy(HANDOFF, handoff_start, handoff_end - handoff_start);
    ((void (*)(void))HANDOFF)();
}
