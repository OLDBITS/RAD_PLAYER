/* store.c - song storage (mapper slices / TPA buffer), shared by all engines. See store.h for the scheme.
 * Taken from rad_load.c (ajustes #10/#11) with the RAD-specific parts moved behind store_cfg_t.
 *
 * Mapper mode: header in the TPA buffer, body in mapper segments. The segments are filled by reading the file straight into
 * the page-2 window: MSX-DOS 2 accesses a transfer buffer "in whichever RAM segment was paged into the page when the function
 * call was made" (System Specification 2.3.1), and restores the paging afterwards (2.4).                                  */
#include <stdint.h>
#include "store.h"
#include "dos.h"
#include "dos_mapper.h"

#define WIN 0x8000u                       /* page 2 window */

store_t g_store;
uint8_t st_seg_need, st_seg_free;

static const store_cfg_t *g_cfg;
static uint8_t g_orig_p2;                 /* page-2 segment DOS had when we started: MUST be put back */
static uint8_t g_p2_saved;

/* IX/IY-safe thunks (dosx.s) around the MSXgl handle functions: DOS corrupts IX/IY on every call and the MSXgl functions
 * do not save them, so a C caller with an IX frame would crash right after the call (measured). Same signatures. */
u8  rd_open (const c8 *path, u8 mode);
u8  rd_close(u8 file);
u16 rd_read (u8 file, void *buffer, u16 size);
u32 rd_seek (u8 file, i32 offset, u8 mode) __CALLEE;

#ifdef TEST_LEAVE                         /* TEST ONLY (-DTEST_LEAVE=n): hog mapper segments until only n are free, to test the shortage paths */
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

void store_init(void) { g_store.map = 0; g_store.nseg = 0; g_p2_saved = 0; }

void store_release(void)
{
    uint8_t i;
    if (g_p2_saved) { DOSMapper_SetPage2(g_orig_p2); g_p2_saved = 0; }      /* first the page, then the segments */
    if (g_store.nseg) {
        for (i = 0; i < g_store.nseg; i++) DOSMapper_Free(g_store.seg[i], g_store.mslot);
        g_store.nseg = 0; g_store.map = 0;
    }
#ifdef TEST_LEAVE
    for (i = 0; i < g_nhog; i++) DOSMapper_Free(g_hog[i], g_hog_slot);
    g_nhog = 0;
#endif
}

/* offset -> (slice number, offset inside the slice) by repeated subtraction (the Z80 cannot divide; at most 4 steps) */
static uint8_t slice_of(uint16_t off, uint16_t *win)
{
    uint8_t k = 0;
    while (off >= g_cfg->stride) { off -= g_cfg->stride; k++; }
    *win = off;
    return k;
}

const uint8_t *store_at(uint16_t off, const uint8_t **end)
{
    if (g_store.map) {                    /* page in the slice's segment and point into the window */
        uint16_t win, left;
        uint8_t k = slice_of(off, &win);
        DOSMapper_SetPage2(g_store.seg[k]);
        left = (uint16_t)(g_store.size - (uint16_t)(k * g_cfg->stride));      /* bytes of the file from the start of this slice */
        if (left > g_cfg->slice_bytes) left = g_cfg->slice_bytes;
        *end = (const uint8_t *)(WIN + left);
        return (const uint8_t *)(WIN + win);
    }
    *end = g_store.buf + g_store.size;
    return g_store.buf + off;
}

/* MSXgl (dos.c): DOS 2 handle functions. With DOS_USE_VALIDATOR a failed DOS_ReadHandle returns 0xFFFF (it loses the
 * partial count at end of file), so the size is asked FIRST (seek to the end) and exactly that many bytes are read:
 * no end-of-file error can happen, and a too-big file is refused before any byte is read.                          */
static uint8_t read_at(uint8_t h, uint16_t pos, void *dst, uint16_t n)
{
    if (rd_seek(h, (i32)pos, SEEK_SET) == 0xFFFFFFFFUL) return 0;
    return (uint8_t)(rd_read(h, dst, n) == n);
}

uint8_t store_load(const char *path, uint8_t *buf, uint16_t bufsize, uint8_t want_map, const store_cfg_t *cfg)
{
    uint8_t  h, r, i, n, can_map;
    uint32_t size32;
    uint16_t size, base, len, win, last;
    DOS_Segment sg;

    st_seg_need = st_seg_free = 0;
    g_store.map = 0; g_store.nseg = 0; g_store.buf = buf; g_store.size = 0;     /* the crt0 does NOT clear the data area */
    g_p2_saved = 0; g_cfg = cfg;

    h = rd_open((const c8 *)path, O_RDONLY);
    if (h == HANDLE_INVALID) return ST_E_OPEN;
    size32 = rd_seek(h, 0, SEEK_END);                /* file size */
    if (size32 == 0xFFFFFFFFUL) { rd_close(h); return ST_E_READ; }
    if (size32 == 0)            { rd_close(h); return ST_E_TRUNC; }          /* empty file */
    if (size32 > 0xFFFFUL)      { rd_close(h); return ST_E_SIZE; }           /* offsets are 16 bits */
    size = (uint16_t)size32;
    g_store.size = size;

    can_map = (uint8_t)(want_map && DOSMapper_Init());      /* DOS 2 extended BIOS + mapper routines present? */
#ifdef TEST_LEAVE
    if (can_map) { g_nhog = 0; hog_segments(); }
#endif

    if (!can_map) {                                         /* ---- TPA mode */
tpa_mode:
        if (size > bufsize) { rd_close(h); return want_map ? ST_E_NOMAP : ST_E_SIZE; }
        r = read_at(h, 0, buf, size);
        rd_close(h);
        if (!r) return ST_E_READ;
        return cfg->parse_all(buf, size);
    }

    /* ---- mapper mode: header in the TPA buffer ... */
    len = (size < cfg->head_max) ? size : cfg->head_max;
    if (!read_at(h, 0, buf, len)) { rd_close(h); return ST_E_READ; }
    r = cfg->parse_head(buf, len, size);
    if (r != ST_OK) { rd_close(h); return r; }

    last = cfg->body_last();                                /* slices needed = slice of the last record START + 1 */
    n = 0;
    if (last) n = (uint8_t)(slice_of(last, &win) + 1);
    if (n > STORE_MAX_SEG) { rd_close(h); return ST_E_SIZE; }
    st_seg_need = n;
    st_seg_free = g_DOS_VarTable->FreeSeg;                  /* entry 0 of the variable table = primary mapper */
    if (n == 0) { rd_close(h); return ST_OK; }              /* only empty records: nothing to store */
    /* Plan B: not enough free segments, but the whole file fits the TPA buffer -> use the TPA instead of failing. */
    if (n > st_seg_free) { if (size <= bufsize) goto tpa_mode; rd_close(h); return ST_E_SEGS; }

    for (i = 0; i < n; i++) {                               /* ... and the body in mapper segments */
        if (!DOSMapper_Alloc(DOS_ALLOC_USER, DOS_SEGSLOT_PRIM | DOS_SEGSLOT_THIS, &sg)) {
            store_release();                                /* give back what we got ... */
            if (size <= bufsize) goto tpa_mode;             /* ... and fall back to the TPA if the file fits */
            rd_close(h); return ST_E_SEGS;
        }
        g_store.seg[i] = sg.Number; g_store.mslot = sg.Slot; g_store.nseg = (uint8_t)(i + 1);
    }
    g_orig_p2 = DOSMapper_GetPage2(); g_p2_saved = 1;       /* remember DOS's own page 2 BEFORE the first change */
    for (i = 0; i < n; i++) {
        base = (uint16_t)(i * cfg->stride);
        len = (uint16_t)(size - base);                      /* base <= last record start < size, so len >= 1 */
        if (len > cfg->slice_bytes) len = cfg->slice_bytes;
        DOSMapper_SetPage2(g_store.seg[i]);
        if (!read_at(h, base, (void *)WIN, len)) { store_release(); rd_close(h); return ST_E_READ; }
    }
    rd_close(h);
    g_store.map = 1;
    r = cfg->check_body();                                  /* walks the whole body through the window */
    if (r != ST_OK) { store_release(); return r; }
    return ST_OK;
}
