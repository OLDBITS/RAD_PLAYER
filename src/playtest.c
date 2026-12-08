/* playtest.c - step 4 test program (the real CLI is step 5): PLAYTEST.COM file.rad
 * Loads, plays until ESC, prints "Order nn/mm Row rr Spd s". The engine is driven from the main loop by
 * JIFFY polling (timer.c). Silences the OPL on ESC and on Ctrl-C/abort (_DEFAB -> aborth.s).            */
#include <stdint.h>
#include "rad_format.h"
#include "rad_play.h"
#include "opl.h"
#include "timer.h"
#include "rdos.h"

extern void abort_entry(void);                 /* aborth.s */

static uint8_t    filebuf[24576];              /* 24 KB: the largest sample is 19 KB; mapper comes later */
static rad_song_t song;
static char       path[64];

static void put_c(char c) { dos_conout((uint8_t)c); }
static void put_s(const char *s) { while (*s) put_c(*s++); }
static void put_nl(void) { put_c('\r'); put_c('\n'); }
static void put_2(uint8_t v) { put_c((char)('0' + v / 10)); put_c((char)('0' + v % 10)); }
static void put_u(uint16_t v)
{
    char t[5]; uint8_t n = 0;
    if (v == 0) { put_c('0'); return; }
    while (v) { t[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) put_c(t[--n]);
}

void main(void)
{
    const uint8_t *cl = (const uint8_t *)0x0080;
    uint8_t len = cl[0], i = 0, r, o = 0xFF, w = 0xFF;

    cl++;
    while (len && *cl == ' ') { cl++; len--; }
    while (len && *cl > ' ' && i < sizeof(path) - 1) { path[i++] = (char)*cl++; len--; }
    path[i] = 0;
    if (!i) { put_s("Usage: PLAYTEST file.rad"); put_nl(); return; }

    r = rad_load(path, filebuf, sizeof(filebuf), 0, &song);
    if (r != RAD_OK) { put_s("Error "); put_u(r); put_s(" loading "); put_s(path); put_nl(); return; }
    if (opl_detect() == OPL_NONE) { put_s("No FM chip found."); put_nl(); return; }

    opl_reset();
    dos_defab(abort_entry);                    /* Ctrl-C / abort: remove hook + silence, then DOS terminates us */
    if (!play_init(&song)) { put_s("Nothing to play."); put_nl(); return; }

    put_s("Playing: ");
    if (song.desc) { const uint8_t *d = song.desc; while (*d && *d != 1) put_c((char)*d++); }
    put_nl();
    put_s("VDP "); put_u(timer_vdp_hz()); put_s(" Hz, tick x100 = "); put_u(play_rate_x100()); put_s("  (ESC = quit)"); put_nl();
    timer_start(play_rate_x100());

    for (;;) {
        uint8_t n;
        __asm halt __endasm;                   /* sleep until the next interrupt (one per VDP frame) */
        for (n = timer_poll(); n; n--) play_tick();   /* the engine runs here, in the foreground */
        { uint8_t k = dos_key(); if (k == 27 || k == 3) break; }   /* ESC or Ctrl-C (_DIRIO returns 03h, it does not abort) */
#ifdef STATUS_LINE   /* OFF by default: BDOS _CONOUT is so slow that printing a row (~25 chars) stalls the loop for up to
                      * ~140 ms (measured), turning the tick stream into bursts. The step-5 UI writes straight to VRAM. */
        if (pl_order != o || pl_row != w) {
            o = pl_order; w = pl_row;
            put_s("\rOrder "); put_2(o); put_c('/'); put_2(song.order_len);
            put_s(" Row "); put_2(w); put_s(" Spd "); put_2(pl_speed);
            put_s(" Loop "); put_u(pl_loops); put_s("  ");
        }
#endif
    }
    play_stop();
    opl_reset();
    dos_defab(0);
    put_nl(); put_s("Stopped."); put_nl();
}
