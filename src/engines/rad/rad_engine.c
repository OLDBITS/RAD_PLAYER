/* rad_engine.c - the RAD v1.1 ENGINE: wires rad_parse.c (format) and rad_play.c (playback) to the engine_t interface
 * (core\engine.h) and tells core\store.c the slice geometry. One song at a time (the static 'song'). */
#include <stdint.h>
#include "engine.h"
#include "store.h"
#include "rad_format.h"
#include "rad_play.h"

static rad_song_t song;

/* ---- store callbacks ---- */
static uint8_t cb_head(const uint8_t *h, uint16_t len, uint16_t size) { return rad_parse_header(h, len, size, &song); }
static uint16_t cb_last(void)                                          /* highest pattern offset = last record start */
{
    uint8_t i; uint16_t m = 0;
    for (i = 0; i < RAD_MAX_PAT; i++) if (song.pat_off[i] > m) m = song.pat_off[i];
    return m;
}
static uint8_t cb_all(const uint8_t *b, uint16_t size) { return rad_parse(b, size, &song); }
static uint8_t cb_check(void)                          { return rad_check_patterns(&song); }

/* stride 13 KB, 16 KB per segment (3 KB overlap > longest pattern, 2368 bytes), header (tables) in the first 2 KB */
static const store_cfg_t cfg = { 13312u, 16384u, 2048u, cb_head, cb_last, cb_all, cb_check };

/* ---- engine_t ---- */
static const char *const err_tab[] = {
    "", "File not found", "Read error", "File too big", "Not a RAD file",
    "Unsupported RAD version (v1.1 only)", "File is truncated", "Bad instrument table", "Bad order list", "Bad pattern data",
    "File too big for the TPA buffer and no RAM mapper", "Not enough free RAM mapper segments"
};

static uint8_t e_load(const char *path, uint8_t *buf, uint16_t bufsize, uint8_t want_map) { return store_load(path, buf, bufsize, want_map, &cfg); }
static uint8_t e_start(void)  { return play_init(&song); }
static const char *e_err(uint8_t code) { return code < sizeof(err_tab) / sizeof(err_tab[0]) ? err_tab[code] : "Unknown error"; }
static uint8_t e_level(uint8_t ch) { return (ch < RAD_CHANNELS) ? pl_act[ch] : 0; }

static void e_info(engine_info_t *i)
{
    uint8_t n = song.order[pl_order < song.order_len ? pl_order : 0];
    i->title     = (const char *)song.desc;
    i->order     = pl_order;
    i->order_len = song.order_len;
    i->pattern   = (n & 0x80) ? (uint8_t)(n & 0x7F) : n;
    i->row       = pl_row;
    i->rows      = RAD_ROWS;
    i->speed     = pl_speed;
    i->loops     = pl_loops;
}

/* Panel: column 0 = modulator ("OP 1"), column 1 = carrier ("OP 2") - OPL naming, ASSUMED to match the RAD tracker's two columns (ajuste #32).
 * RAD's "Volume" = 63 - TL (0 = silent, 63 = loudest). */
static void e_panel(uint8_t ch, uint8_t col, uint8_t *v)
{
    uint8_t n = play_chan_inst(ch), i, r20, r40, r60, r80, re0;
    const opl_inst_t *in;
    for (i = 0; i < 14; i++) v[i] = 0;
    if (!n || !song.has_inst[n]) return;
    in = &song.inst[n];
    if (col == 0) { r20 = in->m20; r40 = in->m40; r60 = in->m60; r80 = in->m80; re0 = in->mE0; }
    else          { r20 = in->c20; r40 = in->c40; r60 = in->c60; r80 = in->c80; re0 = in->cE0; }
    v[0] = (uint8_t)(r20 >> 7); v[1] = (uint8_t)((r20 >> 6) & 1); v[2] = (uint8_t)((r20 >> 5) & 1); v[3] = (uint8_t)((r20 >> 4) & 1);
    v[4] = (uint8_t)(r20 & 15); v[5] = (uint8_t)(r40 >> 6); v[6] = (uint8_t)(63 - (r40 & 63));
    v[7] = (uint8_t)(r60 >> 4); v[8] = (uint8_t)(r60 & 15); v[9] = (uint8_t)(r80 >> 4); v[10] = (uint8_t)(r80 & 15); v[11] = (uint8_t)(re0 & 3);
    if (col == 0) { v[12] = (uint8_t)((in->rC0 >> 1) & 7); v[13] = (uint8_t)(in->rC0 & 1); }
}

const engine_t rad_engine = {
    "RAD v1.1", ".RAD", RAD_CHANNELS,
    rad_probe, e_load, store_release, e_start, play_stop, play_tick, play_rate_x100, e_err, e_info, play_chan_inst, e_level, e_panel, rad_describe
};
