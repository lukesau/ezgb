/* SPDX-License-Identifier: AGPL-3.0-only OR Apache-2.0
 * Copyright (C) Luke Esau. Dual licensed: the repository's AGPLv3 or the
 * Apache License 2.0, at your choice (LICENSE, LICENSE-APACHE-2.0, and the
 * License section of the README). */
/* Game Boy and EZ Flash Jr hardware registers. */
#ifndef HW_H
#define HW_H

#include <stdint.h>

#define REG(a) (*(volatile uint8_t *)(a))

#define rLCDC REG(0xFF40)
#define rSTAT REG(0xFF41)
#define rSCY  REG(0xFF42)
#define rSCX  REG(0xFF43)
#define rLY   REG(0xFF44)
#define rBGP  REG(0xFF47)
#define rWY   REG(0xFF4A)
#define rWX   REG(0xFF4B)
#define rVBK  REG(0xFF4F)
#define rBCPS REG(0xFF68)
#define rBCPD REG(0xFF69)
#define rNR52 REG(0xFF26)
#define rIF   REG(0xFF0F)
#define rIE   REG(0xFFFF)
#define rP1   REG(0xFF00)

/* crt0 saves the boot ROM's A and C here ($11 in A on a color console,
 * $14 in C on a Super Game Boy) */
/* the boot ROM's registers as crt0.s pushed them: F A C B E D L H */
#define BOOT_REGS ((volatile uint8_t *)0xFF80)
#define SKIP_BOOT (*(volatile uint8_t *)0xFF88) /* game_handoff.s: 1 = jump to the game */
#define BOOT_A REG(0xFF81)
#define BOOT_C REG(0xFF82)

/* FPGA registers ($7Fxx, write-only, each write inside unlock/lock) */
#define FPGA_SD_MAP    0x7F30  /* $7F30: 0 off, 1 sector data at $A000, 3 read status */
#define FPGA_LOAD_MAP  0x7F36  /* $7F36: 0 off, 1 load command window, 3 load + status */
#define FPGA_SD_LBA    0x7FB0  /* $7FB0-$7FB3 sector, $7FB4 count (bit 7 = write) */
#define FPGA_SRAM_MAP  0x7FC0  /* $7FC0: what $A000 shows; stage1 uses 0 and 2 */

#define WINDOW ((volatile uint8_t *)0xA000)

/* battery-backed pSRAM: page latch at $4000 while $7FC0 = 3 */
#define PSRAM ((volatile uint8_t *)0xA000)
#define PSRAM_META 0x11                 /* the kernel's save stamp, LASTROM */
/* Page $11 $A201: the kernel's battery canary, $88 while pSRAM has kept
 * power. Anything else is the kernel's BATTERY DRY: the save in pSRAM faded
 * with it, and the kernel drops its stamp at that boot (ezcfg.c
 * autosave_boot). Stage1 leaves the canary for the kernel to rewrite. */
#define PSRAM_CANARY 0x201
/* Page $11 $A205: stock K1.07e sets it to $5A when it launches a game that
 * has no save file, clears it only when it backs a save up itself, and
 * while it is $5A takes the next game's save file as missing. stage1 clears
 * it wherever it clears the stamp, since the kernel's backup then never runs. */
#define PSRAM_K107_NEW 0x205
#define PSRAM_CANARY_OK 0x88
/* Page $11 $A410-$A411 = "S1": stage1 tells the kernel the user canceled
 * fast launch (START held), so the kernel doesn't fast launch either. The
 * kernel clears it (kernel/mod/src/ezcfg.c cfg_load). Free space per
 * docs/psram-map.md: the kernel uses $A000-$A316 of page $11. */
#define PSRAM_SKIP_FL 0x410
/* Page $11 $A412-$A413, written every boot: "SB" when stage1 found a Super
 * Game Boy and sent the header packets (sgb.c), "SN" when it found none. Either
 * way it tells the kernel this stage1 handles the SGB, so the kernel never
 * sends them itself and its SGB BOOT setting is shown as AUTO. The kernel
 * clears it (kernel/mod/src/ezcfg.c stage1_skip_mark). */
#define PSRAM_SGB_SENT 0x412
/* Page $11 $A408-$A40A: this firmware mod's version, major, minor (stage1/VERSION)
 * and ~(major + minor), so the kernel can go by it. Major 0 is none: the
 * check byte is for a record that faded or was never written. Cleared at
 * every boot and written when the kernel is about to start, after "SB" or
 * "SN", without which the kernel does not believe it. The kernel then turns
 * the check byte into major + minor, which no boot takes for a new record but
 * the updater does, to show what is installed (stage0/updater). FW6 mod 1.0 and 1.1
 * do not write it. The 1.06 kernel takes FW6 without it for one that loses
 * bytes of a ROM (stage0/docs/fw6.md), so a build of FW6's logic as
 * received must not write it: STAGE1_CFLAGS=-DNO_FW_MARK. */
#define PSRAM_FW_MOD 0x408
/* Page $11 $A428-$A42F, written every boot: BOOT_REGS, so the kernel's jump to
 * a game (kernel/mod/asm/skip_boot.asm) can hand over this console's boot
 * registers. The kernel clears A (kernel/mod/src/ezcfg.c stage1_skip_mark). */
#define PSRAM_BOOT_REGS 0x428
/* Page $11 $A414-$A41F: the kernel's UI theme, 'T', 'H', theme, ~theme,
 * then the theme's four BGR555 colors (kernel/mod/src/theme.c,
 * docs/themes.md), so the boot screen comes up in it before the SD card
 * is read. Missing or faded: theme 0, light. */
#define PSRAM_THEME 0x414

/* buttons() bits, active high */
#define BTN_A      0x01
#define BTN_B      0x02
#define BTN_SELECT 0x04
#define BTN_START  0x08
#define BTN_RIGHT  0x10
#define BTN_LEFT   0x20
#define BTN_UP     0x40
#define BTN_DOWN   0x80

#endif
