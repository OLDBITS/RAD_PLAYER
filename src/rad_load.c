/* rad_load.c - .RAD v1.1 reader/validator + RAM mapper storage. See rad_format.h for the file layout and the slice scheme.
 *
 * Two storage modes, chosen per file by rad_load():
 *   mapper : header (tables) in the TPA buffer, patterns in mapper segments mapped into page 2 (needed for files bigger than
 *            the TPA buffer; also the default when a mapper exists). The segments are filled by reading the file straight
 *            into the page-2 window: MSX-DOS 2 accesses a transfer buffer "in whichever RAM segment was paged into the page
 *            when the function call was made" (System Specification 2.3.1), and restores the paging afterwards (2.4).
 *   TPA    : the whole file in the TPA buffer (machine without mapper / not enough free segments / forced with /T).
 * Every table is bounds-checked against the file size BEFORE a pointer is kept.                                           */
#include <stdint.h>
#include "rad_format.h"
#include "rdos.h"

uint8_t rad_seg_need, rad_seg_free;

/* ------------------------------------------------------------------ slices / mapper */
/* offset -> (slice number, offset inside the slice) by repeated subtraction (the Z80 cannot divide; at most 4 steps) */
static uint8_t slice_of(uint16_t off, uint16_t *win)
{
    uint8_t k = 0;
    while (off >= RAD_SLICE) { off -= RAD_SLICE; k++; }
    *win = off;
    return k;
}

#ifdef USE_MSXGL
#include "dos.h"
#include "dos_mapper.h"

static rad_song_t *g_song;        /* the song that owns the segments (for rad_release from the abort routine) */
static uint8_t     g_orig_p2;     /* page-2 segment DOS had when we started: MUST be put back */
static uint8_t     g_p2_saved;

#ifdef TEST_LEAVE                 /* TEST ONLY (-DTEST_LEAVE=n): hog mapper segments until only n are free, to test the shortage paths */
static uint8_t g_hog[64], g_nhog, g_hog_slot;
static void hog_segments(void)
{
    DOS_Segment sg;
    g_nhog = 0;
    while (g_DOS_VarTable->FreeSeg > TEST_LEAVE && g_nhog < sizeof(g_hog)) {
        if (!DOSMapper_Alloc(DOS_ALLOC_USER, DOS_SEGSLOT_PRIM | DOS_SEGSLOT_THIS, &sg)) break;
        g_hog[g_nhog++] = sg.Number; g_hog_slot = sg.Slot;
    }
}
#endif

void rad_release(void)
{
    uint8_t i;
    if (g_p2_saved) { DOSMapper_SetPage2(g_orig_p2); g_p2_saved = 0; }      /* first the page, then the segments */
    if (g_song && g_song->nseg) {
        for (i = 0; i < g_song->nseg; i++) DOSMapper_Free(g_song->seg[i], g_song->mslot);
        g_song->nseg = 0; g_song->map = 0;
    }
#ifdef TEST_LEAVE
    for (i = 0; i < g_nhog; i++) DOSMapper_Free(g_hog[i], g_hog_slot);
    g_nhog = 0;
#endif
}
#else
void rad_release(void) { }
#endif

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
#ifdef USE_MSXGL
    if (s->map) {                           /* select the slice's segment in page 2 and read straight from the window */
        uint16_t win, left;
        uint8_t k = slice_of(off, &win);
        DOSMapper_SetPage2(s->seg[k]);
        left = (uint16_t)(s->size - (uint16_t)(k * RAD_SLICE));      /* bytes of the file from the start of this slice */
        if (left > RAD_SLICE_BYTES) left = RAD_SLICE_BYTES;
        c->p   = (const uint8_t *)(RAD_WIN + win);
        c->end = (const uint8_t *)(RAD_WIN + left);
        return;
    }
#endif
    c->p   = s->buf + off;
    c->end = s->buf + s->size;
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
uint8_t rad_parse_header(const uint8_t *b, uint16_t headlen, uint16_t size, rad_song_t *s)
{
    const uint8_t *p, *end = b + headlen;     /* tables must lie inside the bytes we were given */
    uint8_t i, n;
    static const char sig[16] = { 'R','A','D',' ','b','y',' ','R','E','A','L','i','T','Y','!','!' };

    if (headlen < 18) return RAD_E_TRUNC;
    for (i = 0; i < 16; i++) if ((char)b[i] != sig[i]) return RAD_E_SIG;
    if (b[16] != RAD_VERSION) return RAD_E_VER;

    s->buf = b; s->size = size;
    s->map = 0; s->nseg = 0;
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

/* ---------------------------------------------------------------------- file read */
#ifdef USE_MSXGL
/* MSXgl (dos.c): DOS 2 handle functions. With DOS_USE_VALIDATOR a failed DOS_ReadHandle returns 0xFFFF (it loses the
 * partial count at end of file), so the size is asked FIRST (seek to the end) and exactly that many bytes are read:
 * no end-of-file error can happen, and a too-big file is refused before any byte is read.                          */
/* IX/IY-safe thunks (dosx.s) around the MSXgl handle functions: DOS corrupts IX/IY on every call and the MSXgl functions
 * do not save them, so a C caller with an IX frame would crash right after the call (measured). Same signatures. */
u8  rd_open (const c8 *path, u8 mode);
u8  rd_close(u8 file);
u16 rd_read (u8 file, void *buffer, u16 size);
u32 rd_seek (u8 file, i32 offset, u8 mode) __CALLEE;

static uint8_t read_at(uint8_t h, uint16_t pos, void *dst, uint16_t n)
{
    if (rd_seek(h, (i32)pos, SEEK_SET) == 0xFFFFFFFFUL) return 0;
    return (uint8_t)(rd_read(h, dst, n) == n);
}

uint8_t rad_load(const char *path, uint8_t *buf, uint16_t bufsize, uint8_t want_map, rad_song_t *s)
{
    uint8_t  h, r, i, n, can_map;
    uint32_t size32;
    uint16_t size, base, len, win;
    DOS_Segment sg;

    rad_seg_need = rad_seg_free = 0;
    s->map = 0; s->nseg = 0;
    g_song = 0; g_p2_saved = 0;                             /* the crt0 does NOT clear the data area: set before first use */

    h = rd_open((const c8 *)path, O_RDONLY);
    if (h == HANDLE_INVALID) return RAD_E_OPEN;
    size32 = rd_seek(h, 0, SEEK_END);                /* file size */
    if (size32 == 0xFFFFFFFFUL) { rd_close(h); return RAD_E_READ; }
    if (size32 == 0)            { rd_close(h); return RAD_E_TRUNC; }          /* empty file */
    if (size32 > 0xFFFFUL)      { rd_close(h); return RAD_E_SIZE; }           /* offsets are 16 bits */
    size = (uint16_t)size32;

    can_map = (uint8_t)(want_map && DOSMapper_Init());      /* DOS 2 extended BIOS + mapper routines present? */
#ifdef TEST_LEAVE
    if (can_map) { g_nhog = 0; hog_segments(); }
#endif

    if (!can_map) {                                         /* ---- TPA mode */
tpa_mode:
        if (size > bufsize) { rd_close(h); return want_map ? RAD_E_NOMAP : RAD_E_SIZE; }
        r = read_at(h, 0, buf, size);
        rd_close(h);
        if (!r) return RAD_E_READ;
        return rad_parse(buf, size, s);
    }

    /* ---- mapper mode: header in the TPA buffer ... */
    len = (size < RAD_HEAD_MAX) ? size : RAD_HEAD_MAX;
    if (!read_at(h, 0, buf, len)) { rd_close(h); return RAD_E_READ; }
    r = rad_parse_header(buf, len, size, s);
    if (r != RAD_OK) { rd_close(h); return r; }

    n = 0;                                                  /* slices needed = slice of the last pattern START + 1 */
    for (i = 0; i < RAD_MAX_PAT; i++)
        if (s->pat_off[i]) { uint8_t k = slice_of(s->pat_off[i], &win); if ((uint8_t)(k + 1) > n) n = (uint8_t)(k + 1); }
    rad_seg_need = n;
    rad_seg_free = g_DOS_VarTable->FreeSeg;                 /* entry 0 of the variable table = primary mapper */
    if (n == 0) { rd_close(h); return RAD_OK; }      /* only empty patterns: nothing to store */
    /* Plan B: not enough free segments, but the whole file fits the TPA buffer -> use the TPA instead of failing. */
    if (n > rad_seg_free) { if (size <= bufsize) goto tpa_mode; rd_close(h); return RAD_E_SEGS; }

    g_song = s;
    for (i = 0; i < n; i++) {                               /* ... and the patterns in mapper segments */
        if (!DOSMapper_Alloc(DOS_ALLOC_USER, DOS_SEGSLOT_PRIM | DOS_SEGSLOT_THIS, &sg)) {
            rad_release();                                  /* give back what we got ... */
            if (size <= bufsize) goto tpa_mode;             /* ... and fall back to the TPA if the file fits */
            rd_close(h); return RAD_E_SEGS;
        }
        s->seg[i] = sg.Number; s->mslot = sg.Slot; s->nseg = (uint8_t)(i + 1);
    }
    g_orig_p2 = DOSMapper_GetPage2(); g_p2_saved = 1;       /* remember DOS's own page 2 BEFORE the first change */
    for (i = 0; i < n; i++) {
        base = (uint16_t)(i * RAD_SLICE);
        len = (uint16_t)(size - base);                      /* base <= last pattern start < size, so len >= 1 */
        if (len > RAD_SLICE_BYTES) len = RAD_SLICE_BYTES;
        DOSMapper_SetPage2(s->seg[i]);
        if (!read_at(h, base, (void *)RAD_WIN, len)) { rad_release(); rd_close(h); return RAD_E_READ; }
    }
    rd_close(h);
    s->map = 1;
    r = rad_check_patterns(s);                              /* walks every pattern through the window */
    if (r != RAD_OK) { rad_release(); return r; }
    return RAD_OK;
}
#else
/* legacy build (own crt0 + dosio.s): TPA only; reads past the end to learn the size */
uint8_t rad_load(const char *path, uint8_t *buf, uint16_t bufsize, uint8_t want_map, rad_song_t *s)
{
    uint16_t got;
    uint8_t extra;
    (void)want_map;
    rad_seg_need = rad_seg_free = 0;

    d_p = (void *)path; dos_open();
    if (d_err) return RAD_E_OPEN;
    d_p = buf; d_n = bufsize; dos_read();
    if (d_err && d_n == 0) { dos_close(); return RAD_E_READ; }   /* EOF on an empty file is reported by size below */
    got = d_n;
    if (got == bufsize) {                   /* buffer full: is there more? */
        d_p = &extra; d_n = 1; dos_read();
        if (d_n != 0) { dos_close(); return RAD_E_SIZE; }
    }
    dos_close();
    return rad_parse(buf, got, s);
}
#endif /* USE_MSXGL */
