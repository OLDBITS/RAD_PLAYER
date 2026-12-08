/* rad_parse.c - .RAD v1.1 reader/validator for the RAD engine (file layout in rad_format.h). Storage is core\store.c:
 * the pattern cursor gets its bytes through store_at() (TPA buffer or mapper window).
 * Every table is bounds-checked against the file size BEFORE a pointer is kept.                                         */
#include <stdint.h>
#include "rad_format.h"
#include "store.h"

static const char sig[16] = { 'R','A','D',' ','b','y',' ','R','E','A','L','i','T','Y','!','!' };

/* ------------------------------------------------------------------ pattern cursor */
void rad_cur_init(rad_cur_t *c, const rad_song_t *s, uint8_t pat)
{
    uint16_t off = (pat < RAD_MAX_PAT) ? s->pat_off[pat] : 0;
    c->row       = 0;
    c->err       = 0;
    c->last_cell = 1;                       /* no cell pending */
    if (off == 0) {                         /* empty pattern: behaves as "no rows" */
        c->p = c->end = s->buf;
        c->last_row = 1;
        return;
    }
    c->last_row = 0;
    c->p = store_at(off, &c->end);          /* mapper mode: pages the slice's segment into page 2 and reads from the window */
}

uint8_t rad_cell_next(rad_cur_t *c, rad_cell_t *cell)
{
    uint8_t ch, b1, b2;
    if (c->last_cell) return 0;
    if (c->end - c->p < 3) { c->err = 1; c->last_cell = 1; return 0; }
    ch = *c->p++; b1 = *c->p++; b2 = *c->p++;
    cell->chan  = ch & 0x0F;
    cell->note  = b1 & 0x0F;
    cell->oct   = (b1 >> 4) & 7;
    cell->inst  = (uint8_t)(((b1 & 0x80) ? 0x10 : 0) | (b2 >> 4));
    cell->fx    = b2 & 0x0F;
    cell->param = 0;
    if (cell->fx) {                         /* the parameter byte exists only when an effect is set */
        if (c->p >= c->end) { c->err = 1; c->last_cell = 1; return 0; }
        cell->param = *c->p++;
    }
    c->last_cell = (uint8_t)((ch & 0x80) ? 1 : 0);
    return 1;
}

uint8_t rad_row_next(rad_cur_t *c)
{
    rad_cell_t dummy;
    uint8_t b;
    while (!c->last_cell) rad_cell_next(c, &dummy);   /* skip cells the caller did not read */
    if (c->last_row || c->err) return 0;
    if (c->p >= c->end) { c->err = 1; return 0; }
    b = *c->p++;
    c->row       = b & 0x3F;
    c->last_row  = (uint8_t)((b & 0x80) ? 1 : 0);
    c->last_cell = 0;                       /* at least one cell follows every row byte (measured, 7 files) */
    return 1;
}

/* Walks a whole pattern: rows strictly ascending, channels 0..8, ends with the last-row flag inside the file/slice. */
static uint8_t pattern_ok(const rad_song_t *s, uint8_t pat)
{
    rad_cur_t c;
    rad_cell_t cell;
    int8_t prev = -1;
    rad_cur_init(&c, s, pat);
    while (rad_row_next(&c)) {
        if ((int8_t)c.row <= prev) return 0;
        prev = (int8_t)c.row;
        while (rad_cell_next(&c, &cell)) {
            if (cell.chan >= RAD_CHANNELS) return 0;
        }
        if (c.err) return 0;
    }
    return (uint8_t)!c.err;
}

/* ------------------------------------------------------------------------- parser */
uint8_t rad_probe(const uint8_t *b, uint16_t len)
{
    uint8_t i;
    if (len < 18) return 0;
    for (i = 0; i < 16; i++) if ((char)b[i] != sig[i]) return 0;
    return (uint8_t)(b[16] == RAD_VERSION);
}

uint8_t rad_describe(const uint8_t *b, uint16_t len, uint16_t size, engine_desc_t *d)
{
    uint8_t i, v, n = 0;
    (void)size;
    d->title[0] = 0; d->ver[0] = '?'; d->ver[1] = '.'; d->ver[2] = '?'; d->ver[3] = 0; d->speed = 0;
    if (len < 18) return 0;
    for (i = 0; i < 16; i++) if ((char)b[i] != sig[i]) return 0;
    v = b[16];
    if (v == RAD_VERSION) { d->ver[0] = '1'; d->ver[2] = '1'; d->speed = (uint8_t)(b[17] & 0x1F); }
    else if (v == 0x21)   { d->ver[0] = '2'; d->ver[2] = '1'; }
    if (v == RAD_VERSION && (b[17] & RAD_F_DESC)) {                     /* first line of the description (01h = line break) */
        for (i = 18; i < len && n < sizeof(d->title) - 1 && b[i] && b[i] != 1; i++) d->title[n++] = (char)((b[i] >= 32 && b[i] < 127) ? b[i] : ' ');
        d->title[n] = 0;
    }
    return (uint8_t)(v == RAD_VERSION ? 1 : 2);
}

uint8_t rad_parse_header(const uint8_t *b, uint16_t headlen, uint16_t size, rad_song_t *s)
{
    const uint8_t *p, *end = b + headlen;     /* tables must lie inside the bytes we were given */
    uint8_t i, n;

    if (headlen < 18) return RAD_E_TRUNC;
    for (i = 0; i < 16; i++) if ((char)b[i] != sig[i]) return RAD_E_SIG;
    if (b[16] != RAD_VERSION) return RAD_E_VER;

    s->buf = b; s->size = size;
    s->speed = b[17] & 0x1F;
    s->slow  = (uint8_t)((b[17] & RAD_F_SLOW) ? 1 : 0);
    s->desc  = 0; s->n_inst = 0; s->n_pat = 0;
    for (i = 0; i <= RAD_MAX_INST; i++) s->has_inst[i] = 0;
    p = b + 18;

    if (b[17] & RAD_F_DESC) {               /* ASCIIZ description */
        s->desc = p;
        while (p < end && *p) p++;
        if (p >= end) return RAD_E_TRUNC;
        p++;
    }

    for (;;) {                              /* instruments: number + 11 bytes, 00h ends the list */
        if (p >= end) return RAD_E_TRUNC;
        n = *p++;
        if (n == 0) break;
        if (n > RAD_MAX_INST) return RAD_E_INST;
        if (end - p < 11) return RAD_E_TRUNC;
        for (i = 0; i < 11; i++) ((uint8_t *)&s->inst[n])[i] = p[i];   /* raw copy: opl_inst_t has the file order */
        if (!s->has_inst[n]) { s->has_inst[n] = 1; s->n_inst++; }
        p += 11;
    }

    if (p >= end) return RAD_E_TRUNC;       /* order list */
    s->order_len = *p++;
    if (s->order_len > RAD_MAX_ORDER) return RAD_E_ORDER;
    if ((uint16_t)(end - p) < (uint16_t)s->order_len + 64) return RAD_E_TRUNC;
    s->order = p;
    p += s->order_len;
    for (i = 0; i < s->order_len; i++) {
        n = s->order[i];
        if (n & 0x80) { if ((uint8_t)(n & 0x7F) >= s->order_len) return RAD_E_ORDER; }   /* jump target must exist */
        else if (n >= RAD_MAX_PAT) return RAD_E_ORDER;
    }

    for (i = 0; i < RAD_MAX_PAT; i++) {     /* pattern offsets (relative to the whole file) */
        s->pat_off[i] = (uint16_t)(p[0] | (p[1] << 8));
        p += 2;
    }
    s->hdr_end = (uint16_t)(p - b);
    for (i = 0; i < RAD_MAX_PAT; i++) {
        if (s->pat_off[i] == 0) continue;
        if (s->pat_off[i] < s->hdr_end || s->pat_off[i] >= size) return RAD_E_PAT;
        s->n_pat++;
    }
    return RAD_OK;
}

uint8_t rad_check_patterns(rad_song_t *s)
{
    uint8_t i;
    for (i = 0; i < RAD_MAX_PAT; i++)
        if (s->pat_off[i] && !pattern_ok(s, i)) return RAD_E_PAT;
    return RAD_OK;
}

uint8_t rad_parse(const uint8_t *buf, uint16_t size, rad_song_t *s)
{
    uint8_t r = rad_parse_header(buf, size, size, s);
    if (r != RAD_OK) return r;
    return rad_check_patterns(s);
}
