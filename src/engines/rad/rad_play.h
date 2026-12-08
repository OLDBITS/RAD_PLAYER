/* rad_play.h - RAD v1.1 playback engine: one call to play_tick() per timer tick, made by the main loop
 * (timer_poll() says how many are due). Not interrupt-safe by design: never call it from a hook.
 *
 * Time model (RAD docs, v2 page): a 50 Hz timer ("slow timer" tunes: 18.2 Hz); speed = ticks per row;
 * a row's notes are started on its first tick; "special effects are modified 50 times a second".
 */
#ifndef RAD_PLAY_H
#define RAD_PLAY_H

#include <stdint.h>
#include "rad_format.h"

/* 1 = ready, 0 = nothing to play (empty order list). opl_reset() must have been called. */
uint8_t  play_init(const rad_song_t *s);
uint16_t play_rate_x100(void);          /* tick rate to give timer_install(): 5000 or 1820 */
void     play_tick(void);               /* the engine: call once per tick                  */
void     play_stop(void);               /* stops the engine (does not touch the OPL)       */
uint8_t  play_chan_inst(uint8_t ch);    /* instrument number currently loaded in channel ch (0 = none), for the UI */

/* Status for the UI (written by play_tick, read by the main loop). */
extern volatile uint8_t  pl_playing;
extern volatile uint8_t  pl_order;      /* position in the order list              */
extern volatile uint8_t  pl_row;        /* row 0..63                               */
extern volatile uint8_t  pl_speed;      /* ticks per row                           */
extern volatile uint16_t pl_loops;      /* times the order list wrapped around     */
extern volatile uint8_t  pl_act[RAD_CHANNELS];   /* 0..64, set on note-on, decays   */

#endif
