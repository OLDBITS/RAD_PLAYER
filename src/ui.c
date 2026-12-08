/* ui.c - RADPLAY text screen (see ui.h). The screen is rebuilt in RAM every pass and compared with a shadow copy of
 * what is on the screen; only the first differing row is sent to the VRAM, so the cost per frame is bounded.
 * Layout (ajustes #36-#40; W = 32, 40 or 80 columns - the bars scale with W):
 *   0  RADPLAY - Reality Adlib Tracker player for OPL4   (cut at the screen width)
 *   1  Created by OldBitsBR - 2026
 *   2  File : NAME.RAD
 *   3  Title: first line of the song description
 *   4  Mem  : RAM mapper, N seg / TPA buffer
 *   6  Order 03/27  Pattern 05
 *   7  Row 12/64  Speed 3  Loop 0
 *   8  Tick 50 Hz  VDP 60 Hz
 *  10  a line of byte C3h (the whole width)
 *  11..15  the 9 FM channels in TWO columns (1-5 left, 6-9 right): "n iNN" + bar of FEh (filled) / FAh (empty)
 *  16  a line of byte C0h
 *  17  PAUSED (only while paused)
 *  18  SPACE : pause  <-/-> : file  ESC : quit   (37 columns: cut in SCREEN 1 with 32)
 */
#include <stdint.h>
#include "ui.h"
#include "rad_play.h"
#include "rdos.h"

#define SCRMOD   (*(volatile uint8_t  *)0xFCAF)   /* BIOS: current screen mode            */
#define LINLEN   (*(volatile uint8_t  *)0xF3B0)   /* BIOS: width of the text screen        */
#define TXTNAM   (*(volatile uint16_t *)0xF3B3)   /* BIOS: SCREEN 0 name table address     */
#define T32NAM   (*(volatile uint16_t *)0xF3BD)   /* BIOS: SCREEN 1 name table address (32 columns) */

#define NROWS    19
#define MAXW     80
#define ROW_BAR0 11                               /* first bar row (5 rows)                 */
#define ROW_PAUSE 17
#define ROW_HELP 18
#define CH_LINE_TOP 0xC3                          /* ajuste #41: the line ABOVE the bars (was 57h, ajuste #36) */
#define CH_LINE_BOT 0xC0                          /* ajuste #41: the line BELOW the bars    */
#define CH_FULL  0xFE                             /* ajuste #42: filled part of a bar (was DDh, ajuste #37) */
#define CH_EMPTY 0xFA                             /* ajuste #37: empty part of a bar        */

extern uint16_t    vw_addr;                       /* uivram.s */
extern const void *vw_src;
extern uint8_t     vw_n;
void vram_put(void);

static uint8_t  W, active, next_row, paused;
static uint16_t base;                             /* VRAM address of the name table of the current screen mode */
/* Only the rows whose text changes are scanned and kept in a shadow copy; the static ones are drawn once in ui_init. */
static const uint8_t dyn_rows[] = { 6, 7, ROW_BAR0, ROW_BAR0 + 1, ROW_BAR0 + 2, ROW_BAR0 + 3, ROW_BAR0 + 4, ROW_PAUSE };
#define N_DYN (sizeof(dyn_rows))
static char     shadow[N_DYN][MAXW];              /* what is on the screen, dynamic rows only */
static char     line[MAXW];                       /* row being built                     */
static const rad_song_t *song;
static const char *fname, *memtext;
static uint8_t  vdp_hz;

/* ---- tiny text builders (no printf: it would cost ~2 KB) ---- */
static uint8_t put_s(uint8_t p, const char *s) { while (*s && p < W) line[p++] = *s++; return p; }
static uint8_t put_n(uint8_t p, uint16_t v, uint8_t digits)    /* zero padded; subtraction instead of / and % (library calls are slow on a Z80) */
{
    static const uint16_t pow10[3] = { 1, 10, 100 };
    uint8_t i, d;
    for (i = digits; i; i--) {
        uint16_t q = (i <= 3) ? pow10[i - 1] : 1;
        for (d = 0; v >= q; d++) v -= q;
        if (p < W) line[p] = (char)('0' + d);
        p++;
    }
    return p;
}

/* one channel cell of a bar row at column p0: "n iNN" then bw cells of bar */
static void put_chan(uint8_t p0, uint8_t ch, uint8_t bw)
{
    uint8_t n = play_chan_inst(ch), p = p0, filled, i;
    line[p++] = (char)('1' + ch);
    line[p++] = ' ';
    line[p++] = 'i';
    if (n) p = put_n(p, n, 2); else p = put_s(p, "--");
    line[p++] = ' ';
    filled = (uint8_t)(((uint16_t)pl_act[ch] * bw) >> 6);       /* act 0..64 -> 0..bw (shift, not divide) */
    for (i = 0; i < bw; i++) line[p++] = (char)(i < filled ? CH_FULL : CH_EMPTY);
}

static void build_row(uint8_t r)
{
    uint8_t i, p, n, half, bw;
    for (i = 0; i < W; i++) line[i] = ' ';
    switch (r) {
    case 0: put_s(0, "RADPLAY - Reality Adlib Tracker player for OPL4"); break;
    case 1: put_s(0, "Created by OldBitsBR - 2026"); break;
    case 2: p = put_s(0, "File : "); put_s(p, fname); break;
    case 3:
        p = put_s(0, "Title: ");
        if (song->desc) {
            const uint8_t *d = song->desc;
            while (*d && *d != 1 && p < W) { n = *d++; line[p++] = (char)(n >= 32 ? n : ' '); }   /* first line only */
        }
        break;
    case 4: p = put_s(0, "Mem  : "); put_s(p, memtext); break;
    case 6:
        p = put_s(0, "Order "); p = put_n(p, pl_order, 2); p = put_s(p, "/"); p = put_n(p, song->order_len, 2);
        p = put_s(p, "  Pattern ");
        n = song->order[pl_order < song->order_len ? pl_order : 0];
        put_n(p, (n & 0x80) ? (uint8_t)(n & 0x7F) : n, 2);
        break;
    case 7:
        p = put_s(0, "Row "); p = put_n(p, pl_row, 2); p = put_s(p, "/64  Speed "); p = put_n(p, pl_speed, 2);
        p = put_s(p, "  Loop "); put_n(p, pl_loops, 3);
        break;
    case 8:
        p = put_s(0, "Tick "); p = put_s(p, song->slow ? "18.2" : "50"); p = put_s(p, " Hz  VDP "); p = put_n(p, vdp_hz, 2); put_s(p, " Hz");
        break;
    case 10: case 16: for (i = 0; i < W; i++) line[i] = (char)(r == 10 ? CH_LINE_TOP : CH_LINE_BOT); break;
    case ROW_PAUSE: if (paused) put_s(0, "PAUSED"); break;
    case ROW_HELP: put_s(0, "SPACE : pause  <-/-> : file  ESC : quit"); break;
    default:
        if (r >= ROW_BAR0 && r < ROW_BAR0 + 5) {                 /* left column: channel k, right column: channel k + 5 */
            i = (uint8_t)(r - ROW_BAR0);
            half = (uint8_t)(W >> 1);
            bw = (uint8_t)(half - 7);                            /* label 6 + 1 spare column: the bars scale with the screen width */
            put_chan(0, i, bw);
            if (i + 5 < RAD_CHANNELS) put_chan(half, (uint8_t)(i + 5), bw);
        }
        break;
    }
}

static void send_line(uint8_t r)                          /* the row just built -> VRAM (synchronous: line[] can be reused at once) */
{
    vw_addr = (uint16_t)(base + (uint16_t)r * W);
    vw_src = line;
    vw_n = W;
    vram_put();
}

static void keep_shadow(uint8_t idx)                      /* remember what is now on the screen for dynamic row idx */
{
    uint8_t i;
    for (i = 0; i < W; i++) shadow[idx][i] = line[i];
}

static uint8_t differs(uint8_t idx)
{
    uint8_t i;
    for (i = 0; i < W; i++) if (shadow[idx][i] != line[i]) return 1;
    return 0;
}

static void conout_esc_y(uint8_t row, uint8_t col)       /* BIOS/DOS console: ESC Y row col (cursor position) */
{
    dos_conout(27); dos_conout('Y'); dos_conout((uint8_t)(32 + row)); dos_conout((uint8_t)(32 + col));
}

uint8_t ui_init(const rad_song_t *s, const char *file_name, uint8_t hz, const char *mem)
{
    uint8_t r;
    song = s; fname = file_name; vdp_hz = hz; memtext = mem; active = 0; next_row = 0; paused = 0;
    /* W = the row STRIDE of the name table, which is fixed by the video mode. It is NOT LINLEN: in SCREEN 1 LINLEN is the
     * logical BASIC width (29 by default, measured) while the table always has 32 columns; using 29 scrambled the screen. */
    if (SCRMOD == 0) {                                    /* SCREEN 0: 40 columns (TEXT 1) or 80 columns (TEXT 2) */
        base = TXTNAM;
        W = (LINLEN > 40) ? 80 : 40;
    } else if (SCRMOD == 1) {                             /* SCREEN 1: 32 columns (the DOS default of the CIEL, measured) */
        base = T32NAM;
        W = 32;
    } else return 0;                                      /* graphic modes: no live screen */
    dos_conout(27); dos_conout('E');                      /* clear the screen (once, before the music starts) */
    conout_esc_y(NROWS + 1, 0);                           /* cursor below the UI */
    for (r = 0; r < NROWS; r++) { build_row(r); send_line(r); }  /* first full draw, before the timer starts */
    for (r = 0; r < N_DYN; r++) { build_row(dyn_rows[r]); keep_shadow(r); }   /* what the dynamic rows show now */
    active = 1;
    return 1;
}

void ui_pause(uint8_t on) { paused = on; }                /* the PAUSED row is picked up by the next ui_update passes */

#ifndef ROWS_PER_PASS
#define ROWS_PER_PASS 2      /* rows examined per call. Measured (HILLZONE, 10 s): 1 or 2 rows keep the tick intervals equal to
                              * the engine alone (p95 33.5 ms); 4 rows push p95 to ~48 ms. */
#endif

void ui_update(void)
{
    uint8_t n, idx;
    if (!active) return;
    for (n = 0; n < ROWS_PER_PASS; n++) {                 /* examine a few rows, round-robin; send the first that changed */
        idx = next_row;
        next_row = (uint8_t)((next_row + 1) % N_DYN);
        build_row(dyn_rows[idx]);
        if (differs(idx)) { keep_shadow(idx); send_line(dyn_rows[idx]); return; }
    }
}

void ui_done(void)
{
    if (active) conout_esc_y(NROWS + 1, 0);
}
