#include <gb/gb.h>
#include <stdio.h>
#include <stdint.h>
#define LAST 15
#ifdef SEED_B
#define SEED 0x5A
#define NAME "B"
#else
#define SEED 0xA3
#define NAME "A"
#endif
/* banks 1-15 hold  lo ^ hi*3 ^ bank*29 ^ SEED  in every byte (mk.py) */
static uint16_t bad; static uint8_t shown;
static void hit(uint8_t b, uint16_t a, uint8_t want, uint8_t got)
{
    bad++;
    if (shown < 10) { shown++; printf("%x:%x %x GOT %x\n", (uint16_t)b, a, (uint16_t)want, (uint16_t)got); }
}
void main(void)
{
    uint8_t b, k, h, l, got; const uint8_t *p;
    printf("LOAD TEST " NAME "\nCHECKING...\n\n");
    for (b = 1; b <= LAST; b++) {
        *(volatile uint8_t *)0x2000 = b;
        p = (const uint8_t *)0x4000;
        for (h = 0x40; h != 0x80; h++) {
            k = (uint8_t)(h * 3) ^ (uint8_t)(b * 29) ^ SEED;
            l = 0;
            do {
                got = *p;
                if (got != (uint8_t)(l ^ k)) hit(b, (uint16_t)p, l ^ k, got);
                p++;
            } while (++l);
        }
    }
    *(volatile uint8_t *)0x2000 = 1;
    if (bad) printf("\n%u BYTES WRONG", bad); else printf("ALL BYTES OK");
    while (1) vsync();
}
