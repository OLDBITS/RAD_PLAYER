/* ui.h - text screen of RADPLAY, written straight to VRAM (SCREEN 1 with 32 columns - the DOS default on the
 * CIEL Expert Turbo, measured - or SCREEN 0 with 40/80 columns).
 *
 * Why not the BDOS/BIOS console: _CONOUT is so slow that one status line stalled the main loop for up to
 * ~140 ms and turned the tick stream into bursts (measured, ARQUITETURA.TXT 5). Here ui_update() sends at most
 * ONE changed row (<= 80 bytes, ~0.7 ms) per call, so the music never waits for the screen.
 *
 * The screen is described by BIOS system variables: SCRMOD (FCAFh) = 0 or 1, LINLEN (F3B0h) = width, TXTNAM (F3B3h)
 * / T32NAM (F3BDh) = start of the name table of SCREEN 0 / SCREEN 1. In any other screen mode ui_init() returns 0 and
 * the caller falls back to a one-line message.
 */
#ifndef UI_H
#define UI_H

#include <stdint.h>
#include "rad_format.h"

uint8_t ui_init(const rad_song_t *s, const char *file_name, uint8_t vdp_hz, const char *mem);   /* 1 = UI active; mem = text for the "Mem" line */
void    ui_update(void);   /* call once per main-loop pass: rebuilds the screen text, writes <= 1 changed row */
void    ui_done(void);     /* puts the cursor below the UI */
void    ui_pause(uint8_t on);   /* shows / hides the PAUSED row (ajuste #38) */

#endif
