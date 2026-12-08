/* timer.h - tick source for the player: polling of the BIOS JIFFY counter, called from the main loop.
 *
 * Why polling and not an H.TIMI hook: MSX-DOS 2 does not restore the RAM paging on an interrupt, so a hook may
 * only touch page-3 memory (spec 2.5; measured in openMSX, see src\_futuro_isr\LEIAME.TXT). In the foreground
 * everything lives in the normal TPA and DOS calls cannot corrupt anything.
 *
 * JIFFY (FC9Eh) is incremented by the BIOS on every VDP interrupt: 50 Hz (PAL) or 60 Hz (NTSC), RG9SAV bit 1 = 1
 * -> 50 Hz (the rule OPL4_SAMPLER uses). The player wants a fixed rate (RAD: 50 Hz, "slow timer": 18.2 Hz), so a
 * fractional accumulator turns N jiffies into the right number of ticks (50 Hz on a 60 Hz machine = 5 ticks per
 * 6 frames: the tick instants are quantised to frames, a small unavoidable swing).
 *
 * Usage:  timer_start(rate); loop { halt; n = timer_poll(); while (n--) play_tick(); ... }
 */
#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

void     timer_start(uint16_t rate_x100);   /* ticks per second * 100: 5000 = 50 Hz, 1820 = 18.2 Hz */
uint8_t  timer_poll(void);                  /* ticks due since the last call (0..N); catch-up capped */
uint8_t  timer_vdp_hz(void);                /* 50 or 60                                              */

extern uint16_t timer_ticks;                /* ticks delivered since timer_start                     */

#endif
