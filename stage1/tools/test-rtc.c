/* Host test of rtc_advance: cc -I stage1/src -o /tmp/t stage1/tools/test-rtc.c && /tmp/t */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define RTC_HOST_TEST
#include "rtc.c"
static int fails;
static void t(const char *n, uint8_t s, uint8_t m, uint8_t h, uint8_t dl, uint8_t dh, int32_t stamp, int32_t now, uint8_t es, uint8_t em, uint8_t eh, uint8_t edl, uint8_t edh)
{
    uint8_t f[5] = {s, m, h, dl, dh};
    rtc_advance(f, stamp, now);
    int ok = f[0] == es && f[1] == em && f[2] == eh && f[3] == edl && f[4] == edh;
    printf("%s %s: %u:%u:%u day %u dh %02x\n", ok ? "ok  " : "FAIL", n, f[2], f[1], f[0], f[3], f[4]);
    fails += !ok;
}
int main(void)
{
    t("plain", 10, 20, 5, 3, 0, 1000, 1000 + 86400 + 3600, 10, 20, 6, 4, 0);
    t("saved carry dropped", 0, 0, 0, 5, 0x80, 1000, 1060, 0, 1, 0, 5, 0);
    t("saved halt: no time, flag dropped", 1, 2, 3, 4, 0x40, 1000, 99999, 1, 2, 3, 4, 0);
    t("junk dh bits dropped", 0, 0, 0, 1, 0x3E, 1000, 1000, 0, 0, 0, 1, 0);
    t("day bit 8 kept", 0, 0, 0, 10, 0x01, 1000, 1000 + 86400, 0, 0, 0, 11, 0x01);
    t("into bit 8", 0, 0, 0, 255, 0, 1000, 1000 + 86400, 0, 0, 0, 0, 0x01);
    t("overflow sets carry once", 0, 0, 0, 255, 0x01, 1000, 1000 + 86400, 0, 0, 0, 0, 0x80);
    t("26 year jump", 0, 0, 0, 0, 0, 946684800, 1796000000, 20, 53, 0, (uint8_t)(((1796000000u-946684800u)/86400)%512), 0x80 | ((((1796000000u-946684800u)/86400)%512) > 255));
    t("clock moved back", 5, 5, 5, 5, 0, 5000, 1000, 5, 5, 5, 5, 0);
    t("no stamp", 9, 9, 9, 9, 0x81, 0, 1000, 0, 0, 0, 0, 0);
    return fails;
}
