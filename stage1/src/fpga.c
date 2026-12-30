/* SPDX-License-Identifier: AGPL-3.0-only OR Apache-2.0
 * Copyright (C) Luke Esau. Dual licensed: the repository's AGPLv3 or the
 * Apache License 2.0, at your choice (LICENSE, LICENSE-APACHE-2.0, and the
 * License section of the README). */
/* FPGA register writes and SD sector reads, the way stock stage1 and the
 * kernel do them (stage1/docs/design.md). */
#include <string.h>
#include "hw.h"
#include "fpga.h"

#ifdef GBP_DEBUG
uint16_t sd_polls;              /* busy polls of the last sd_read */
#endif

static void unlock(void)
{
    REG(0x7F00) = 0xE1;
    REG(0x7F10) = 0xE2;
    REG(0x7F20) = 0xE3;
}

static void lock(void)
{
    REG(0x7FF0) = 0xE4;
}

void fpga_set(uint16_t reg, uint8_t value)
{
    unlock();
    *(volatile uint8_t *)reg = value;
    lock();
}

/* One 512-byte sector into dst. The PicoBlaze does the SD protocol; we set
 * the sector, wait while the status window reads $E1 (busy), then copy the
 * data window. No timeout, like stock: FW4's PicoBlaze never finishes a read
 * with no card in the slot (FW5's gives up, so the mount fails with a
 * message), and abandoning the read would leave it mid-command. After 64K
 * polls (about 2 s, far past any real read) sd_wait_notice says so on
 * screen, and the read carries on waiting. */
void sd_read(uint32_t lba, uint8_t *dst)
{
    const uint8_t *b = (const uint8_t *)&lba;
    uint16_t n = 0;
    uint8_t shown = 0;

    fpga_set(FPGA_SD_MAP, 1);
    unlock();
    REG(0x7FB0) = b[0];
    REG(0x7FB1) = b[1];
    REG(0x7FB2) = b[2];
    REG(0x7FB3) = b[3];
    REG(0x7FB4) = 1;
    lock();
    fpga_set(FPGA_SD_MAP, 3);
    while (WINDOW[0] == 0xE1)
        if (!++n && !shown) {
            shown = 1;
            sd_wait_notice(1);
        }
    if (shown)
        sd_wait_notice(0);
#ifdef GBP_DEBUG
    sd_polls = n;
#endif
    fpga_set(FPGA_SD_MAP, 1);
    memcpy(dst, (const void *)WINDOW, 512);
    fpga_set(FPGA_SD_MAP, 0);
}

/* One 512-byte sector from src, the kernel's DiskWrite_B2 sequence: SD map
 * 1 then 3, the data into the window, sector and count | $80 (write), wait
 * while busy ($E1), a short settle (the kernel's Delay(10)), unmap. */
void sd_write(uint32_t lba, const uint8_t *src)
{
    const uint8_t *b = (const uint8_t *)&lba;
    volatile uint16_t i;

    fpga_set(FPGA_SD_MAP, 1);
    fpga_set(FPGA_SD_MAP, 3);
    memcpy((void *)WINDOW, src, 512);
    unlock();
    REG(0x7FB0) = b[0];
    REG(0x7FB1) = b[1];
    REG(0x7FB2) = b[2];
    REG(0x7FB3) = b[3];
    REG(0x7FB4) = 0x81;
    lock();
    while (WINDOW[0] == 0xE1)
        ;
    for (i = 0; i < 350; i++)           /* 34 cycles each: ~11 ms */
        ;
    fpga_set(FPGA_SD_MAP, 0);
}

/* The cart's firmware version register: with $7FC0 = 4, $A000 reads 4 on
 * FW4 and 5 on FW5 (stage0/docs/design.md#the-version-byte). The FW4 and FW5
 * updaters carry the same stage1, so everything firmware-specific is decided
 * from this at run time. */
uint8_t fw_version(void)
{
    uint8_t v;

    fpga_set(FPGA_SRAM_MAP, 4);
    v = PSRAM[0];
    fpga_set(FPGA_SRAM_MAP, 0);
    return v;
}

void psram_map(uint8_t page)
{
    REG(0x4000) = page;
    fpga_set(FPGA_SRAM_MAP, 3);
}

void psram_unmap(void)
{
    REG(0x4000) = 0;
    fpga_set(FPGA_SRAM_MAP, 0);
}

/* The buttons in the low nibble, the d-pad in the high one (hw.h BTN_*) */
uint8_t buttons(void)
{
    uint8_t i, keys = 0xFF, pad = 0xFF;

    REG(0xFF00) = 0x10;                 /* select the button row */
    for (i = 0; i < 6; i++)
        keys = REG(0xFF00);
    REG(0xFF00) = 0x20;                 /* the d-pad row */
    for (i = 0; i < 6; i++)
        pad = REG(0xFF00);
    REG(0xFF00) = 0x30;
    return (~keys & 0x0F) | (uint8_t)(~pad << 4);
}

void wait_release(void)
{
    while (buttons())
        ;
}
