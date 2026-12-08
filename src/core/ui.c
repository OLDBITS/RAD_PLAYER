/* ui.c - PLAYER screen of RADGFX in SCREEN 7 (see ui.h): status fields, the instrument parameters of the 2 operators in 4 columns, the CHANNELS visor
 * (9 horizontal bars) and the L/R line-level VU, on top of the static background of RADGFX.UI (concept PLAYER_concept_v2_visores, ajustes #58-#60).
 * Colours: green (13) values, yellow (15) titles, grey (4) labels.
 *
 * TIMING RULE (the music comes first): ui_update() runs once per main-loop pass AFTER the engine ticks and does a BOUNDED amount of work:
 *   - the meters (channel bars + L/R): at most VU_BUDGET segments (each a small VDP command, ~0.15 ms) per pass;
 *   - plus at most ONE text operation (a field of <= 3 glyphs ~ 4 ms): status fields first (all four are compared every pass), then the title digits, then
 *     one channel's instrument number, then the parameter values round-robin (2 compared per pass).
 * main.c additionally skips the whole call when the engine just did many FM writes (UI_BUDGET_WRITES).
 * Everything the engine knows goes through engine.h; the parameter labels are in the background image.
 *
 * The L / R bars are DERIVED from the channel activity (the highest one): the OPL FM section is mono (OPL2 mode, RAD v1.1 has no panning) and has no
 * level register, so L = R and this is not the real audio signal. */
#include <stdint.h>
#include "ui.h"
#include "gfx.h"
#include "store.h"

#ifndef VU_BUDGET
#define VU_BUDGET 14             /* meter segments drawn per pass at most */
#endif
#define NPV   28                 /* parameter values: 14 per operator */
#define NSEG  24                 /* segments of a channel bar */
#define LSEG  11                 /* segments of the L / R bars */

static const engine_t *eng;
static uint8_t active, sel, autosel, rr, nch, crr, irr, ls;
static uint8_t cs[9], vu_l[9], ci[9];            /* per channel: segments drawn / last raw level / instrument number shown (0xFF = redraw) */
static uint8_t cur[NPV], pv[NPV];                /* parameters: current value, drawn value */
static uint8_t sh_ord, sh_pat, sh_row, sh_spd, sh_ti, sh_tc;
static uint8_t hmode, hq;                        /* F1 help (ajuste #48): 0 off, 1 drawing the help, 2 shown, 3 redrawing the labels; hq = next operation */

/* ---- tiny text builders (no printf; subtraction instead of / and %, library calls cost code space) ---- */
static void num(uint16_t x, uint8_t y, uint8_t v, uint8_t nd, uint8_t fg)
{
    static const uint8_t pw[3] = { 100, 10, 1 };
    char s[4];
    uint8_t i, d, o = 0;
    for (i = (uint8_t)(3 - nd); i < 3; i++) {
        for (d = 0; v >= pw[i]; d++) v -= pw[i];
        s[o++] = (char)('0' + d);
    }
    s[o] = 0;
    gfx_text(x, y, s, fg, (uint8_t)(y == 51 ? 5 : 0));                       /* the status line (y 51) has a white background (ajuste #65) */
}

/* ---- meters: bounded work per pass ---- */
static uint16_t cbx(uint8_t ch) { return (uint16_t)((ch < 5 ? 14 : 262) + 44); }                 /* x of the first segment of channel ch's bar */
static uint8_t  cby(uint8_t ch) { return (uint8_t)(149 + 9 * (ch < 5 ? ch : ch - 5) + 1); }        /* y of its segments (6 px high) */

static void meters(void)
{
    uint8_t n, ch, lv, s, o, c, y, budget = VU_BUDGET, mx = 0;
    uint16_t x;
    for (ch = 0; ch < nch; ch++) {
        lv = eng->chan_level(ch);
        if (lv > mx) mx = lv;
        if (autosel && (uint16_t)lv > (uint16_t)vu_l[ch] + 16) sel = ch;       /* a fresh note-on: the panel follows the channel */
        vu_l[ch] = lv;
    }
    for (n = 0; n < nch && budget; n++) {                                      /* the 9 channel bars, starting from a different channel each pass */
        ch = (uint8_t)(crr + n); if (ch >= nch) ch = (uint8_t)(ch - nch);
        s = (uint8_t)(((uint16_t)vu_l[ch] * NSEG) >> 6); o = cs[ch];
        x = cbx(ch); y = cby(ch);
        while (s > o && budget) { c = (o < 16) ? 13 : (o < 21) ? 15 : 14; gfx_fill((uint16_t)(x + 8 * o), y, 6, 6, c); o++; budget--; }     /* rising: light o .. s-1 */
        while (s < o && budget) { o--; gfx_fill((uint16_t)(x + 8 * o), y, 6, 6, 3); budget--; }                                              /* falling: the top one off */
        cs[ch] = o;
    }
    if (++crr >= nch) crr = 0;
    s = (uint8_t)(((uint16_t)mx * LSEG) >> 6); o = ls;                         /* L / R line VU: the highest channel activity, both bars alike */
    while (s > o && budget) { c = (o < 7) ? 13 : (o < 9) ? 15 : 14; y = (uint8_t)(47 - 4 * o); gfx_fill(472, y, 8, 3, c); gfx_fill(490, y, 8, 3, c); o++; budget--; }
    while (s < o && budget) { o--; y = (uint8_t)(47 - 4 * o); gfx_fill(472, y, 8, 3, 3); gfx_fill(490, y, 8, 3, 3); budget--; }
    ls = o;
}

/* ---- parameter value idx (0..27): 2 operators x 14, laid out in 4 columns of 7 rows (ajuste #59), text only ---- */
static const uint16_t pcx[4] = { 12, 134, 262, 384 };                       /* x of the 4 columns: OP 1 left/right, OP 2 left/right */

static void pos(uint8_t idx, uint16_t *x, uint8_t *y)
{
    uint8_t op = (uint8_t)(idx >= 14), r = (uint8_t)(idx - (op ? 14 : 0)), s = (uint8_t)(r >= 7);
    *x = (uint16_t)(pcx[op * 2 + s] + 4);
    *y = (uint8_t)(78 + 8 * (r - (s ? 7 : 0)));
}

static void draw_pv(uint8_t idx, uint8_t val)
{
    uint8_t op = (uint8_t)(idx >= 14), r = (uint8_t)(idx - (op ? 14 : 0)), y;
    uint16_t x;
    char t[5];
    pos(idx, &x, &y);
    x += 68;                                                                  /* the value sits after the 10-letter label */
    if (r < 4) gfx_text(x, y, val ? "ON!" : "Off", val ? 13 : 4, 0);
    else if (op && r == 12) { t[0] = 'C'; t[1] = 'H'; t[2] = ' '; t[3] = (char)('0' + val); t[4] = 0; gfx_text(x, y, t, 13, 0); }
    else if (!(op && r == 13)) num(x, y, val, 3, 13);                          /* (OP 2, row 13 = Note/Fx: not shown yet) */
}

static void draw_inst(uint8_t ch, uint8_t n)                              /* "iNN" of a channel in the CHANNELS visor */
{
    char t[4];
    uint8_t row = (ch < 5 ? ch : (uint8_t)(ch - 5));
    t[0] = 'i';
    if (n) { t[1] = (char)('0' + (n >= 20 ? (n >= 30 ? 3 : 2) : n >= 10 ? 1 : 0)); t[2] = (char)('0' + n - (n >= 30 ? 30 : n >= 20 ? 20 : n >= 10 ? 10 : 0)); }
    else { t[1] = '-'; t[2] = '-'; }
    t[3] = 0;
    gfx_text((uint16_t)((ch < 5 ? 14 : 262) + 12), (uint8_t)(149 + 9 * row), t, n ? 13 : 4, 0);
}

/* (ajuste #64: F3 / F4 are now previous / next song, handled in main.c; the panel always follows the channel that just played) */

/* ---- F1 HELP (ajuste #48): the parameter rows are replaced by a key list; closing redraws the labels by code (no disk read) ---- */
typedef struct { uint16_t x; uint8_t y, fg; const char *s; } hl_t;
static const hl_t hl[] = {
    { 14, 78, 15, "PLAYER KEYS" }, { 14, 88, 5, "F1   help" }, { 14, 98, 5, "F2   pause" }, { 14, 108, 5, "F3/4 prev/next" },
    { 138, 78, 5, "F5   mute" }, { 138, 88, 5, "F10  loader" }, { 138, 98, 5, "TAB  loader" }, { 138, 108, 5, "ESC  quit" },
    { 262, 78, 15, "LOADER KEYS" }, { 262, 88, 5, "UP/DN move" }, { 262, 98, 5, "LF/RT page" }, { 262, 108, 5, "RET   play" },
    { 386, 78, 5, "BS    up" }, { 386, 88, 5, "A-H   drive" }, { 386, 98, 5, "M     mode" }, { 386, 108, 5, "Q     quit" }
};
#define N_HL (sizeof(hl) / sizeof(hl[0]))
static const char *const plab[14] = { "Tremolo", "Vibrato", "Sustaining", "Scale Rate", "Multiplier", "ScaleLevel", "Volume", "Attack", "Decay", "Sustain",
                                      "Release", "Wave Type", "Feedback", "Algorithm" };

static void panel_clear(void)                                          /* black over the 4 parameter columns, keeping the titles and the centre divider */
{
    gfx_fill(10, 75, 244, 58, 0);
    gfx_fill(260, 75, 244, 58, 0);
}

void ui_help(void)
{
    if (hmode == 0 || hmode == 3) { if (hmode == 3) return; panel_clear(); hmode = 1; hq = 0; return; }    /* open (ignored while the labels are being redrawn) */
    panel_clear(); hmode = 3; hq = 0;                                                                         /* close: redraw the labels */
}

static void help_step(void)                                            /* one text operation per call */
{
    uint8_t op, r;
    uint16_t x;
    uint8_t y;
    if (hmode == 1) {
        gfx_text(hl[hq].x, hl[hq].y, hl[hq].s, hl[hq].fg, 0);
        if (++hq >= N_HL) hmode = 2;
        return;
    }
    if (hmode == 3) {
        if (hq < 28) {                                                 /* the 28 labels (14 per operator; OP 2 rows 12/13 are Channel / Note/Fx) */
            op = (uint8_t)(hq >= 14); r = (uint8_t)(hq - (op ? 14 : 0));
            pos(hq, &x, &y);
            gfx_text(x, y, (op && r == 12) ? "Channel" : (op && r == 13) ? "Note/Fx" : plab[r], 4, 0);
            hq++;
            return;
        }
        { uint8_t i; for (i = 0; i < NPV; i++) pv[i] = 0xFF; }          /* every value is drawn again */
        hmode = 0;
    }
}

void ui_flags(uint8_t paused, uint8_t muted, uint8_t pmode)           /* MODE field (ajuste #67), F3/F4 buttons (enabled only with a play mode, #64), PAUSED and MUTED notices in the logo window (y = 28) */
{
    gfx_text(396, 51, pmode == 1 ? "MODE: SEQ " : pmode == 2 ? "MODE: SHUF" : "MODE: NONE", 5, 8);       /* white on dark blue */
    gfx_text(136, 200, "F3", pmode ? 9 : 4, 3); gfx_text(154, 200, "PREVIOUS", pmode ? 5 : 4, 3);          /* the buttons keep the footer's grey fill (3) */
    gfx_text(218, 200, "F4", pmode ? 9 : 4, 3); gfx_text(236, 200, "NEXT", pmode ? 5 : 4, 3);
    gfx_text(353, 28, paused ? "PAUSED" : "      ", 15, 0);
    gfx_text(401, 28, muted ? "MUTED" : "     ", 15, 0);
}

void ui_open(void)                                                    /* right after gfx_open(): the PLAYER page is exactly the background image */
{
    uint8_t i;
    for (i = 0; i < 9; i++) { cs[i] = 0; vu_l[i] = 0; ci[i] = 0xFF; }
    ls = 0; hmode = 0; hq = 0; crr = 0; irr = 0;
}

void ui_song(const engine_t *e, const char *file_name)
{
    char name[13], buf[16];
    uint8_t i = 0;
    const char *p, *base = file_name;
    engine_info_t inf;

    eng = e; active = 0;
    if (hmode == 1 || hmode == 2) { panel_clear(); hmode = 3; hq = 0; }      /* a new song while the help is open: close it (labels come back) */
    nch = e->n_chan; if (nch > 9) nch = 9;
    sel = 0; autosel = 1; rr = 0; crr = 0;
    for (i = 0; i < NPV; i++) { cur[i] = 0; pv[i] = 0xFF; }          /* every value is drawn again; cs[] / ls (the meters ON THE SCREEN) are kept: a new song must erase the old bars */
    for (i = 0; i < 9; i++) ci[i] = 0xFF;                             /* ... and every instrument number */
    sh_ord = sh_pat = sh_row = sh_spd = sh_ti = sh_tc = 0xFF;

    /* file name without the folder, upper case */
    for (p = file_name; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') base = p + 1;
    for (i = 0; base[i] && i < 12; i++) name[i] = (char)((base[i] >= 'a' && base[i] <= 'z') ? base[i] - 32 : base[i]);
    for (; i < 12; i++) name[i] = ' ';                               /* padded: a new song must wipe the previous name */
    name[12] = 0;
    gfx_text(12, 51, name, 0, 5);

    /* static parts of the live fields */
    e->info(&inf);
    gfx_text(124, 51, "/", 14, 5); num(130, 51, inf.order_len, 2, 14);              /* ORD nn/LL (the file name takes up to 12 characters = x 12..84) */
    {                                                                              /* tick rate: "50.0Hz" */
        uint16_t t = e->rate_x100(); uint8_t ip = 0, j = 0;
        while (t >= 100) { t -= 100; ip++; }
        if (ip >= 10) { uint8_t tens = 0; while (ip >= 10) { ip -= 10; tens++; } buf[j++] = (char)('0' + tens); }
        buf[j++] = (char)('0' + ip); buf[j++] = '.';
        { uint8_t dg = 0; while (t >= 10) { t -= 10; dg++; } buf[j++] = (char)('0' + dg); }
        buf[j++] = 'H'; buf[j++] = 'z'; buf[j] = 0;
        gfx_text(276, 51, buf, 14, 5);
    }
    if (g_store.map) { buf[0] = 'M'; buf[1] = 'A'; buf[2] = 'P'; buf[3] = ' '; buf[4] = (char)('0' + g_store.nseg); buf[5] = ' '; buf[6] = 'S'; buf[7] = 'E'; buf[8] = 'G'; buf[9] = 0; }
    else { buf[0] = 'T'; buf[1] = 'P'; buf[2] = 'A'; buf[3] = ' '; buf[4] = ' '; buf[5] = ' '; buf[6] = ' '; buf[7] = ' '; buf[8] = ' '; buf[9] = 0; }
    gfx_text(320, 51, buf, 14, 5);                                                 /* where the song lives (9 glyphs: wipes the previous text) */
    gfx_text(30, 66, "Instrument [", 15, 0);  gfx_text(114, 66, "]: OP 1", 15, 0);  /* column titles (the digits are live) */
    gfx_text(280, 66, "CH ", 15, 0);
    buf[0] = ' '; buf[1] = '/'; buf[2] = ' '; buf[3] = 'F'; buf[4] = 'M'; buf[5] = ' '; buf[6] = ' '; buf[7] = '('; buf[8] = 'o'; buf[9] = 'f'; buf[10] = ' '; buf[11] = (char)('0' + nch); buf[12] = ')'; buf[13] = 0;
    gfx_text(304, 66, buf, 15, 0);                                                 /* "CH n / FM  (of 9)" */
    active = 1;
}

void ui_update(void)
{
    engine_info_t inf;
    uint8_t i, s, n;
    if (!active) return;

    meters();
    eng->info(&inf);

    /* status fields: all four compared every pass, one drawn */
    if (inf.order   != sh_ord) { sh_ord = inf.order;   num(112, 51, inf.order, 2, 14);   return; }
    if (inf.pattern != sh_pat) { sh_pat = inf.pattern; num(170, 51, inf.pattern, 2, 14); return; }
    if (inf.row     != sh_row) { sh_row = inf.row;     num(216, 51, inf.row, 2, 14);     return; }
    if (inf.speed   != sh_spd) { sh_spd = inf.speed;   num(256, 51, inf.speed, 2, 14);   return; }

    /* one channel's instrument number in the CHANNELS visor (round-robin) */
    n = eng->chan_inst(irr);
    if (n != ci[irr]) { ci[irr] = n; draw_inst(irr, n); if (++irr >= nch) irr = 0; return; }
    if (++irr >= nch) irr = 0;

    if (hmode) { help_step(); return; }                                   /* F1 help open / closing: it owns the parameter area */

    /* the parameters of the selected channel */
    eng->panel(sel, 0, cur);
    eng->panel(sel, 1, cur + 14);
    cur[26] = (uint8_t)(sel + 1);                                         /* "Channel" row of OP 2 */
    n = eng->chan_inst(sel);
    if (n != sh_ti) { sh_ti = n; num(102, 66, n, 2, 15); return; }        /* "Instrument [nn]" */
    if ((uint8_t)(sel + 1) != sh_tc) { sh_tc = (uint8_t)(sel + 1); { char t[2]; t[0] = (char)('0' + sh_tc); t[1] = 0; gfx_text(298, 66, t, 15, 0); } return; }
    for (i = 0; i < 2; i++) {                                             /* 2 values examined per pass, round-robin; the first that changed is drawn */
        s = rr; if (++rr >= NPV) rr = 0;
        if (cur[s] != pv[s]) { pv[s] = cur[s]; draw_pv(s, cur[s]); return; }
    }
}
