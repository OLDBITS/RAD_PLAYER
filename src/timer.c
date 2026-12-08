/* timer.c - JIFFY polling + fractional tick divider. See timer.h. */
#include <stdint.h>
#include "timer.h"

#define JIFFY    (*(volatile uint16_t *)0xFC9E)   /* BIOS: +1 per VDP interrupt */
#define RG9SAV   (*(volatile uint8_t *)0xFFE8)    /* shadow of VDP R#9: bit 1 = 1 -> 50 Hz */
#define MAX_CATCHUP 10                            /* frames of backlog we are willing to replay (~0.17 s) */

uint16_t timer_ticks;
static uint16_t t_rate, t_vdp, t_acc, last_j;

uint8_t timer_vdp_hz(void) { return (uint8_t)((RG9SAV & 0x02) ? 50 : 60); }

/* The BIOS updates JIFFY from the interrupt: read it with interrupts off so both bytes are consistent. */
static uint16_t jiffy_now(void)
{
    uint16_t v;
    __asm di __endasm;
    v = JIFFY;
    __asm ei __endasm;
    return v;
}

void timer_start(uint16_t rate_x100)
{
    t_rate = rate_x100;
    t_vdp = (uint16_t)timer_vdp_hz() * 100;
    t_acc = 0;
    timer_ticks = 0;
    last_j = jiffy_now();
}

uint8_t timer_poll(void)
{
    uint16_t j = jiffy_now();
    uint16_t d = (uint16_t)(j - last_j);
    uint8_t n = 0;
    last_j = j;
    if (d > MAX_CATCHUP) d = MAX_CATCHUP;       /* long stall (disk, pause): resume, do not burst */
    while (d--) {
        t_acc += t_rate;
        while (t_acc >= t_vdp) { t_acc -= t_vdp; n++; }
    }
    timer_ticks += n;
    return n;
}
