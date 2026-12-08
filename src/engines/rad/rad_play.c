/* rad_play.c - RAD v1.1 engine (state machine per tick / per row).
 *
 * Source status of each rule (see ARQUITETURA.TXT section 4/7):
 *   [FONTE v2 doc] effect 1 = slide down, 2 = slide up, 3 = slide to note (param 00 = continue),
 *                  5 = 3 + volume slide, A = volume slide (1-49 down, 51-99 up), C = set volume 0..64,
 *                  D = break to row N of the next pattern, F = set speed; 50 Hz timer; order jump markers.
 *   [MEDIDO nos 7 .RAD] effect parameters are decimal 0..99 (C = 30/40/50/60..., F = 5/6, D = 0).
 *   [FONTE AdPlug rad2.cpp, lido] 1 = slide UP, 2 = slide DOWN (param added to the F-Number every tick, raw units);
 *                  continuous effects run on EVERY tick including the first; octave wrap = +/-0x158 across 0x156..0x2AE;
 *                  volume slide A: <50 = down by value, >=50 = up by value-50, per tick; new instrument -> volume 64;
 *                  carrier TL = 63 - (63-TL)*vol/64; the 12 F-Numbers below; key-off before key-on.
 *   [FONTE tela do RAD Player/Windows, KABOOM inst 01] byte order of the instrument (operator 1 = carrier first) confirmed.
 *   [MEMORIA] the 12 RAD F-Numbers below (semitone ratios 1.058-1.061 checked; A = 577 fits a ~50 kHz FM clock).
 */
#include <stdint.h>
#include "rad_play.h"
#include "opl.h"

/* RAD pitch window: one octave is 342..686 (0x156..0x2AE). Note 12 (C) = 686 in the SAME block as C#,
 * i.e. the C of the next octave; crossing the window moves to the neighbour block (x2 / /2).         */
#define RAD_LOW   342
#define RAD_HIGH  686
static const uint16_t rad_freq[12] = { 363, 385, 408, 432, 458, 485, 514, 544, 577, 611, 647, 686 };

#ifndef RAD_FX1_IS_UP
#define RAD_FX1_IS_UP 1      /* 1: effect 1 = slide UP, 2 = DOWN (AdPlug rad2.cpp: PortamentoUp = 1, PortamentoDown = 2).
                              * The v2 doc summary said the opposite; the player code wins. -DRAD_FX1_IS_UP=0 swaps. */
#endif
#define RAD_WRAP  344        /* 0x158: sliding past the window moves one octave by adding/subtracting this (AdPlug) */

typedef struct {
    uint8_t  inst, vol, oct, keyon;
    uint8_t  fx, par;                    /* effect of the current row (0 = none) */
    uint8_t  tgt_oct, tp_speed;
    uint16_t freq, tgt_freq;
} chan_t;

static chan_t ch[RAD_CHANNELS];
static const rad_song_t *song;
static rad_cur_t cur;
static uint8_t pend;                     /* 1 = cur.row is the next row that has data */
static uint8_t order_pos, row, tick, speed;
static uint8_t jump_pending, jump_row;

volatile uint8_t  pl_playing, pl_order, pl_row, pl_speed;
volatile uint16_t pl_loops;
volatile uint8_t  pl_act[RAD_CHANNELS];

/* ----------------------------------------------------------------- pitch helpers */
static void apply_pitch(uint8_t i) { opl_set_freq(i, ch[i].oct, ch[i].freq); }

static void slide_up(uint8_t i, uint8_t amt)
{
    chan_t *h = &ch[i];
    uint16_t f = h->freq + amt;
    if (f > RAD_HIGH) {
        if (h->oct < 7) { h->oct++; f -= RAD_WRAP; } else f = RAD_HIGH;
    }
    h->freq = f;
    apply_pitch(i);
}

static void slide_down(uint8_t i, uint8_t amt)
{
    chan_t *h = &ch[i];
    int16_t f = (int16_t)h->freq - amt;
    if (f < RAD_LOW) {
        if (h->oct > 0) { h->oct--; f += RAD_WRAP; } else f = RAD_LOW;
    }
    h->freq = (uint16_t)f;
    apply_pitch(i);
}

static void tone_porta(uint8_t i)
{
    chan_t *h = &ch[i];
    uint8_t up;
    if (h->oct == h->tgt_oct && h->freq == h->tgt_freq) return;
    up = (uint8_t)((h->oct < h->tgt_oct) || (h->oct == h->tgt_oct && h->freq < h->tgt_freq));
    if (up) {
        slide_up(i, h->tp_speed);
        if (h->oct > h->tgt_oct || (h->oct == h->tgt_oct && h->freq >= h->tgt_freq)) { h->oct = h->tgt_oct; h->freq = h->tgt_freq; apply_pitch(i); }
    } else {
        slide_down(i, h->tp_speed);
        if (h->oct < h->tgt_oct || (h->oct == h->tgt_oct && h->freq <= h->tgt_freq)) { h->oct = h->tgt_oct; h->freq = h->tgt_freq; apply_pitch(i); }
    }
}

static void vol_slide(uint8_t i, uint8_t par)
{
    chan_t *h = &ch[i];
    int16_t v = h->vol;
    if (par >= 1 && par <= 49)       v -= par;            /* 1-49 = fade down */
    else if (par >= 51 && par <= 99) v += (par - 50);     /* 51-99 = fade up  */
    else return;
    if (v < 0) v = 0; else if (v > 64) v = 64;
    if ((uint8_t)v != h->vol) { h->vol = (uint8_t)v; opl_set_volume(i, h->vol); }
}

/* ------------------------------------------------------------------ cell handling */
static void load_inst(uint8_t i, uint8_t n)
{
    if (n == 0 || n > RAD_MAX_INST || !song->has_inst[n]) return;
    opl_set_instrument(i, &song->inst[n]);
    ch[i].inst = n;
    ch[i].vol = 64;                                       /* [SUPOSICAO] new instrument = full volume */
    opl_set_volume(i, 64);
}

static void do_cell(const rad_cell_t *c)
{
    chan_t *h;
    uint8_t i = c->chan;
    if (i >= RAD_CHANNELS) return;
    h = &ch[i];

    if (c->inst) load_inst(i, c->inst);

    if (c->note == RAD_NOTE_OFF) {
        opl_key_off(i); h->keyon = 0; pl_act[i] = 0;
    } else if (c->note >= 1 && c->note <= 12) {
        if (c->fx == 3) {                                 /* slide TO the note: do not retrigger */
            h->tgt_oct = c->oct; h->tgt_freq = rad_freq[c->note - 1];
        } else if (h->inst) {
            h->oct = c->oct; h->freq = rad_freq[c->note - 1];
            opl_key_on(i, h->oct, h->freq);               /* key-off first, then key-on (clean ADSR retrigger) */
            h->keyon = 1;
            pl_act[i] = h->vol;
        }
    }

    h->fx = c->fx; h->par = c->param;
    switch (c->fx) {
    case 3:  if (c->param) h->tp_speed = c->param; break;
    case 12: h->vol = (c->param > 64) ? 64 : c->param; opl_set_volume(i, h->vol); break;       /* C */
    case 13: jump_pending = 1; jump_row = (c->param < RAD_ROWS) ? c->param : 0; break;          /* D */
    case 15: if (c->param) speed = (c->param > 99) ? 99 : c->param; break;                      /* F */
    default: break;
    }
}

/* ---------------------------------------------------------------- order / pattern */
static void enter_pattern(uint8_t pos, uint8_t start_row)
{
    uint8_t guard = 0, e;
    for (;;) {                                            /* follow jump markers (bit 7) */
        e = song->order[pos];
        if (!(e & 0x80)) break;
        pos = e & 0x7F;
        if (++guard > song->order_len) { pl_playing = 0; return; }   /* only jumps: nothing to play */
    }
    order_pos = pos; row = start_row;
    rad_cur_init(&cur, song, e);
    pend = rad_row_next(&cur);
    while (pend && cur.row < start_row) pend = rad_row_next(&cur);
}

static void next_order(uint8_t start_row)
{
    uint8_t p = order_pos + 1;
    if (p >= song->order_len) { p = 0; pl_loops++; }
    enter_pattern(p, start_row);
}

static void advance(void)
{
    if (jump_pending) { jump_pending = 0; next_order(jump_row); return; }
    if (++row >= RAD_ROWS) next_order(0);
}

static void start_row(void)
{
    rad_cell_t cell;
    uint8_t i;
    for (i = 0; i < RAD_CHANNELS; i++) ch[i].fx = 0;      /* effects last for the row that carries them */
    if (pend && cur.row == row) {
        while (rad_cell_next(&cur, &cell)) do_cell(&cell);
        pend = rad_row_next(&cur);
    }
    pl_order = order_pos; pl_row = row;
}

static void run_fx(void)                                  /* ticks 1 .. speed-1 */
{
    uint8_t i;
    chan_t *h;
    for (i = 0; i < RAD_CHANNELS; i++) {
        h = &ch[i];
        switch (h->fx) {
#if RAD_FX1_IS_UP
        case 1:  slide_up(i, h->par); break;
        case 2:  slide_down(i, h->par); break;
#else
        case 1:  slide_down(i, h->par); break;                /* v2 doc: 1 = slide note down */
        case 2:  slide_up(i, h->par); break;                  /*         2 = slide note up   */
#endif
        case 3:  tone_porta(i); break;
        case 5:  tone_porta(i); vol_slide(i, h->par); break;
        case 10: vol_slide(i, h->par); break;
        default: break;
        }
    }
}

/* -------------------------------------------------------------------------- API */
uint8_t play_init(const rad_song_t *s)
{
    uint8_t i;
    song = s;
    pl_playing = 0; pl_loops = 0;
    if (s->order_len == 0) return 0;
    speed = s->speed ? s->speed : 6;
    for (i = 0; i < RAD_CHANNELS; i++) {
        ch[i].inst = 0; ch[i].vol = 64; ch[i].oct = 0; ch[i].keyon = 0; ch[i].fx = 0; ch[i].par = 0;
        ch[i].tgt_oct = 0; ch[i].tp_speed = 0; ch[i].freq = RAD_LOW; ch[i].tgt_freq = RAD_LOW;
        pl_act[i] = 0;
    }
    tick = 0; jump_pending = 0;
    pl_playing = 1;
    enter_pattern(0, 0);
    pl_speed = speed;
    return pl_playing;
}

uint16_t play_rate_x100(void) { return song->slow ? 1820 : 5000; }

void play_tick(void)
{
    uint8_t i;
    if (!pl_playing) return;
    if (tick == 0) start_row();
    run_fx();                                             /* AdPlug: continuous effects also run on the row's first tick */
    for (i = 0; i < RAD_CHANNELS; i++)                    /* activity (the VU) decays 1 step EVERY tick: 64 steps = 1,3 s at 50 Hz (ajuste #57; was every 2nd tick = 2,6 s) */
        if (pl_act[i]) pl_act[i]--;
    if (++tick >= speed) { tick = 0; advance(); }
    pl_speed = speed;
}

void play_stop(void) { pl_playing = 0; }

uint8_t play_chan_inst(uint8_t i) { return (i < RAD_CHANNELS) ? ch[i].inst : 0; }
