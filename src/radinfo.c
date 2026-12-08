/* radinfo.c - step 3 test: RADINFO.COM file.rad  -> loads, validates and prints totals.
 * Totals are compared with an independent Python parser (scratchpad) on the same files. */
#include <stdint.h>
#include "rad_format.h"
#include "rdos.h"

static uint8_t     filebuf[32768];      /* BSS: not stored in the .COM */
static rad_song_t  song;
static char        path[64];

static void put_c(char c) { dos_conout((uint8_t)c); }
static void put_s(const char *s) { while (*s) put_c(*s++); }
static void put_nl(void) { put_c('\r'); put_c('\n'); }

static void put_u(uint16_t v)
{
    char t[5]; uint8_t n = 0;
    if (v == 0) { put_c('0'); return; }
    while (v) { t[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) put_c(t[--n]);
}

static void put_kv(const char *k, uint16_t v) { put_s(k); put_c('='); put_u(v); put_c(' '); }

void main(void)
{
    const uint8_t *cl = (const uint8_t *)0x0080;     /* command tail: length byte + text */
    uint8_t len = cl[0], i = 0, r, pat;
    uint16_t rows = 0, cells = 0, notes = 0, koff = 0, fx = 0, nrow_pat;
    rad_cur_t cur; rad_cell_t cell;

    cl++;
    while (len && *cl == ' ') { cl++; len--; }
    while (len && *cl > ' ' && i < sizeof(path) - 1) { path[i++] = (char)*cl++; len--; }
    path[i] = 0;
    if (!i) { put_s("Usage: RADINFO file.rad"); put_nl(); return; }

    r = rad_load(path, filebuf, sizeof(filebuf), 0, &song);
    if (r != RAD_OK) { put_s("Error "); put_u(r); put_s(" loading "); put_s(path); put_nl(); return; }

    put_s("Title: ");
    if (song.desc) { const uint8_t *d = song.desc; while (*d && *d != 1) put_c((char)*d++); }
    put_nl();
    put_kv("size", song.size); put_kv("speed", song.speed); put_kv("slow", song.slow); put_nl();
    put_kv("inst", song.n_inst); put_kv("order", song.order_len); put_kv("pats", song.n_pat); put_nl();
    put_kv("hdr_end", song.hdr_end); put_nl();

    for (pat = 0; pat < RAD_MAX_PAT; pat++) {
        if (!song.pat_off[pat]) continue;
        rad_cur_init(&cur, &song, pat);
        nrow_pat = 0;
        while (rad_row_next(&cur)) {
            nrow_pat++;
            while (rad_cell_next(&cur, &cell)) {
                cells++;
                if (cell.note >= 1 && cell.note <= 12) notes++;
                if (cell.note == RAD_NOTE_OFF) koff++;
                if (cell.fx) fx++;
            }
        }
        rows += nrow_pat;
    }
    put_kv("rows", rows); put_kv("cells", cells); put_kv("notes", notes); put_nl();
    put_kv("keyoff", koff); put_kv("fx", fx); put_nl();
    put_s("OK"); put_nl();
}
