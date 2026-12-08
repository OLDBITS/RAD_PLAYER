/* loader.c - the LOADER screen (see loader.h). Drawn into page 1 of the VRAM (gfx_pg = 1) over the background of RADGFX.UI.
 *
 * TIMING RULE (the music comes first): loader_update() does ONE operation per call and each operation is small:
 *   - reading the folder: ONE directory entry per call (DOS _FFIRST/_FNEXT, ~10-20 ms each);
 *   - a list row = 5 operations (HMMV of the row background, name in two halves of 6 glyphs, type, size);
 *   - the right panel = one text run of <= 8 glyphs per operation; the path = 6 runs of 6 glyphs.
 * Everything is compared/ordered so that a selection move redraws only 2 rows, and a page change redraws 16.
 * The folder listing is kept in RAM (MAXE entries of 16 bytes, sorted: folders first, then by name); longer folders show the first MAXE.
 * Only files the engines can play (extension) and folders are listed; the header of the SELECTED file is read to fill the right panel and to mark
 * versions the engine does not play (the list entry turns grey) - reading every header up front would cost ~50 ms per file. */
#include <stdint.h>
#include "loader.h"
#include "gfx.h"
#include "engine.h"
#include "dosx.h"

/* dosdir.s */
u8  fib[64];                      /* DOS file information block: +1 name (13), +14 attributes, +21 size (32 bits) */
const u8 *dd_p;
u8  dd_n, dd_err;
void dd_first(void);
void dd_next(void);
void dd_chdir(void);
void dd_getcd(void);
void dd_seld(u8 drive);
u8   dd_curdrv(void);

#define MAXE   96
#define ROWS   16
#define F_DIR  1
#define F_BAD  2                  /* a file the engine does not play (other version / invalid) */
typedef struct { char name[13]; uint8_t fl; uint16_t kb; } ent_t;     /* 16 bytes */
typedef struct { uint16_t x; uint8_t y, fg; char s[9]; } iop_t;      /* one text run of the right panel */

static ent_t ent[MAXE];
static uint8_t ne, sel, top, scanning, has_song, rstep, pstep, istep, ni, n_iop, mstep, chosen;
static uint16_t dirty;            /* one bit per visible row */
static uint8_t pathdirty, infodirty, msgdirty;
static char cwd[40], msg[41], dirbuf[66], dstr[37];
static uint8_t dmask;                  /* drives A..H that answered (ajuste #50) */
static uint8_t pmode, modedirty, infowait;   /* play mode 0 none / 1 sequential / 2 shuffle (#55); title-bar text pending; passes to wait before reading a header (#56) */
static uint16_t seed;                /* shuffle */
static iop_t iop[14];
static u8 hbuf[64];

static uint8_t up(uint8_t c) { return (uint8_t)((c >= 'a' && c <= 'z') ? c - 32 : c); }

/* ---- directory entries ---- */
static uint8_t lt(const ent_t *a, const ent_t *b)                      /* a sorts before b: folders first, then by name */
{
    uint8_t i, ca, cb;
    if ((a->fl ^ b->fl) & F_DIR) return (uint8_t)((a->fl & F_DIR) != 0);
    for (i = 0; i < 12; i++) {
        ca = up((uint8_t)a->name[i]); cb = up((uint8_t)b->name[i]);
        if (ca != cb) return (uint8_t)(ca < cb);
        if (!ca) break;
    }
    return 0;
}

static void add_entry(void)                                            /* the entry in fib -> the sorted list */
{
    ent_t e;
    uint8_t i, p;
    uint16_t lo, hi;
    for (i = 0; i < 12 && fib[1 + i]; i++) e.name[i] = (char)fib[1 + i];
    e.name[i] = 0;
    e.fl = 0;
    if (fib[14] & 0x10) { e.fl = F_DIR; if (e.name[0] == '.' && !e.name[1]) return; }     /* "." is of no use; ".." stays */
    else if (!engine_for(e.name)) return;                                                  /* files only if an engine plays that extension */
    lo = (uint16_t)(fib[21] | (fib[22] << 8)); hi = (uint16_t)(fib[23] | (fib[24] << 8));
    e.kb = (uint16_t)((lo >> 10) | (hi << 6)); if (lo & 1023) e.kb++;
    if (ne >= MAXE) return;
    for (p = 0; p < ne && !lt(&e, &ent[p]); p++) ;
    for (i = ne; i > p; i--) ent[i] = ent[i - 1];
    ent[p] = e; ne++;
}

/* ---- small text helpers ---- */
static void pad(char *d, const char *s, uint8_t n)                     /* d[0..n) = s padded with spaces; d[n] = 0 */
{
    uint8_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = ' ';
    d[n] = 0;
}

static void num_str(char *d, uint16_t v, uint8_t w)                    /* v as decimal, space padded to w, d[w] = 0 (v < 1000) */
{
    uint8_t i = 0, k, q;
    static const uint16_t pw[3] = { 100, 10, 1 };
    for (k = 0; k < 3; k++) {
        for (q = 0; v >= pw[k]; q++) v -= pw[k];
        if (q || i || k == 2) d[i++] = (char)('0' + q);
    }
    for (; i < w; i++) d[i] = ' ';
    d[w] = 0;
}

static void add_iop(uint16_t x, uint8_t y, uint8_t fg, const char *s, uint8_t total)   /* a text run of 'total' glyphs, split in pieces of <= 8 */
{
    char t[25];
    uint8_t off = 0, n;
    pad(t, s, total);
    while (off < total && n_iop < 14) {
        n = (uint8_t)(total - off); if (n > 8) n = 8;
        iop[n_iop].x = (uint16_t)(x + 6 * off); iop[n_iop].y = y; iop[n_iop].fg = fg;
        { uint8_t i; for (i = 0; i < n; i++) iop[n_iop].s[i] = t[off + i]; iop[n_iop].s[n] = 0; }
        n_iop++; off = (uint8_t)(off + n);
    }
}

/* ---- the right panel: read the header of the selected entry (in 3 steps, one DOS call per loader_update call, so no single call stalls the music
 *      for long: measured, open + read + close in one go took ~100 ms) and queue the text runs ---- */
static u8 hh;                                     /* handle of the header being read */
static u16 got;                                   /* bytes read */
static engine_desc_t dsc;

static void queue_info(uint8_t st)                /* the text runs for entry 'sel' (st: 0 invalid / folder, 1 playable, 2 other version) */
{
    const ent_t *e = &ent[sel];
    uint8_t isdir = (uint8_t)(e->fl & F_DIR);
    char b[8];
    n_iop = 0;
    add_iop(306, 20, 7, e->name, 12);                                                     /* FILE */
    add_iop(306, 29, 7, isdir ? "" : dsc.title, 24);                                      /* TITLE */
    add_iop(306, 38, 13, isdir ? "" : dsc.ver, 6);                                        /* VERSION */
    if (isdir) add_iop(306, 47, 13, "", 7); else { num_str(b, e->kb, 3); b[3] = ' '; b[4] = 'K'; b[5] = 'B'; b[6] = 0; add_iop(306, 47, 13, b, 7); }   /* SIZE */
    if (isdir || !dsc.speed) add_iop(432, 20, 13, "", 3); else { num_str(b, dsc.speed, 3); add_iop(432, 20, 13, b, 3); }                           /* SPEED */
    add_iop(318, 85, 5, e->name, 12);                                                     /* SELECTED */
    add_iop(318, 94, st == 1 ? 13 : 15, isdir ? "FOLDER" : st == 1 ? "PLAYABLE" : st == 2 ? "VERSION NOT SUPPORTED" : "NOT A VALID FILE", 24);   /* TYPE */
}

static void abort_info(void)                      /* the selection moved: drop a header read in progress (and close its handle) */
{
    if ((istep == 1 || istep == 2) && hh != HANDLE_INVALID) rd_close(hh);
    istep = 0; ni = 0;
}

static void info_step(void)                       /* istep: 0 open, 1 read, 2 close + describe + queue, 3 draw the runs one per call */
{
    const ent_t *e;
    const engine_t *en;
    uint8_t st = 0;

    if (istep == 0) {
        n_iop = 0; ni = 0;
        if (!ne) { add_iop(306, 20, 13, "", 12); add_iop(306, 29, 13, "", 24); add_iop(318, 85, 5, "", 12); add_iop(318, 94, 13, "", 24); istep = 3; return; }
        e = &ent[sel];
        dsc.title[0] = 0; dsc.ver[0] = 0; dsc.speed = 0;
        if (e->fl & F_DIR) { queue_info(0); istep = 3; return; }
        got = 0;
        hh = rd_open((const c8 *)e->name, O_RDONLY);
        istep = (hh == HANDLE_INVALID) ? 2 : 1;
        return;
    }
    if (istep == 1) { got = rd_read(hh, hbuf, 64); istep = 2; return; }
    if (istep == 2) {
        e = &ent[sel];
        en = engine_for(e->name);
        if (hh != HANDLE_INVALID) rd_close(hh);
        if (en && got == 64) st = en->describe(hbuf, 64, 0, &dsc);
        if (st != 1 && !(e->fl & F_BAD)) { ent[sel].fl |= F_BAD; dirty |= (uint16_t)(1u << (sel - top)); }   /* the row turns grey */
        queue_info(st); istep = 3; ni = 0;
        return;
    }
    if (ni < n_iop) { gfx_text(iop[ni].x, iop[ni].y, iop[ni].s, iop[ni].fg, 0); ni++; return; }
    infodirty = 0; istep = 0;
}
/* ---- list rows ---- */
static uint8_t rowy(uint8_t r) { return (uint8_t)(40 + 9 * r); }

static void row_step(uint8_t r)                                       /* one operation for visible row r; the last one clears its dirty bit */
{
    uint8_t idx = (uint8_t)(top + r), y = rowy(r), bg, fg, fm, i, o;
    const ent_t *e;
    char b[8];

    if (rstep == 0) {                                                 /* background bar: white for the selected row */
        gfx_fill(6, (uint8_t)(y - 1), 242, 9, (idx < ne && idx == sel) ? 5 : 0);
        if (idx >= ne) dirty &= (uint16_t)~(1u << r); else rstep = 1;
        return;
    }
    e = &ent[idx];
    bg = (idx == sel) ? 5 : 0;
    fg = (idx == sel) ? 0 : (e->fl & F_DIR) ? 7 : (e->fl & F_BAD) ? 4 : 13;     /* folders orange, files green, unplayable grey */
    fm = (idx == sel) ? 0 : 4;
    if (rstep == 1 || rstep == 2) {                                   /* the name, 6 glyphs per operation */
        char nm[13];
        o = (uint8_t)((rstep - 1) * 6);
        pad(nm, e->name, 12);                                          /* the whole name padded once: after the NUL the buffer holds garbage */
        for (i = 0; i < 6; i++) b[i] = nm[o + i];
        b[6] = 0;
        gfx_text((uint16_t)(8 + o * 6), y, b, fg, bg);
        rstep++;
        return;
    }
    if (rstep == 3) {                                                 /* type: "<DIR>" or the extension */
        if (e->fl & F_DIR) pad(b, "<DIR>", 5);
        else { const char *p = e->name; const char *dot = 0; for (; *p; p++) if (*p == '.') dot = p; pad(b, dot ? dot + 1 : "", 5); }
        gfx_text(110, y, b, fm, bg);
        rstep = 4;
        return;
    }
    if (e->fl & F_DIR) pad(b, "", 4); else { char n[5]; num_str(n, e->kb, 3); { uint8_t k = 0, m = 0; while (n[k] == ' ') k++; for (; n[k] && n[k] != ' '; k++) n[m++] = n[k]; n[m++] = 'K'; n[m] = 0; } pad(b, n, 4); }
    gfx_text(158, y, b, fm, bg);                                      /* size in KB */
    rstep = 0;
    dirty &= (uint16_t)~(1u << r);
}

/* ---- public ---- */
void loader_init(void)
{
    uint8_t d;
    pmode = 0; modedirty = 1; infowait = 0; seed = 1;
    static char sp[3];
    dmask = 0; sp[1] = ':'; sp[2] = 0;
    for (d = 0; d < 8; d++) {                          /* the OPL4 Sampler's probe: _FFIRST on "X:" (attribute 10h); ok if the error is 0 or D7h (an empty root still counts) */
        sp[0] = (char)('A' + d); dd_p = (const u8 *)sp; dd_n = 0x10; dd_first();
        if (dd_err == 0 || dd_err == 0xD7) dmask |= (uint8_t)(1u << d);
    }
    istep = 0; ni = 0; hh = HANDLE_INVALID; has_song = 0; scanning = 0; dirty = 0; msgdirty = 0; pathdirty = 0; infodirty = 0; ne = 0; }   /* the crt0 does not clear the data area */
void loader_open(uint8_t hs)
{
    abort_info();                                                      /* a header read in progress is dropped (and its handle closed) */
    has_song = hs; ne = 0; sel = 0; top = 0; dirty = 0; rstep = 0;
    pathdirty = 1; pstep = 0; infodirty = 0; istep = 0; ni = 0; n_iop = 0;
    scanning = 1; dd_p = (const u8 *)"*.*"; dd_n = 0x10;                  /* files and folders */
    chosen = 0;
    loader_message("");                                                /* clears a stale message (and initialises msgdirty: the crt0 does not clear the data area) */
}

const char *loader_file(void) { return ent[chosen].name; }
uint8_t loader_mode(void) { return pmode; }

static uint8_t same_name(const char *a, const char *b)                 /* 12-character upper-case compare */
{
    uint8_t i;
    for (i = 0; i < 12; i++) { if (up((uint8_t)a[i]) != up((uint8_t)b[i])) return 0; if (!a[i]) return 1; }
    return 1;
}

/* Next song of the playlist = the playable files (not folders, not marked bad) of the folder the LOADER shows (ajuste #55): the one after 'cur'
 * (sequential, wrapping) or a random other one (shuffle). 0 = nothing to play. */
const char *loader_pick(const char *cur, uint8_t how)       /* how: 0 next, 1 shuffle, 2 previous (ajuste #64) */
{
    uint8_t shuffle = (uint8_t)(how == 1);
    uint8_t i, cnt = 0, idx = 0xFF, pick;
    const char *p, *base = cur;
    for (p = cur; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') base = p + 1;
    for (i = 0; i < ne; i++)
        if (!(ent[i].fl & (F_DIR | F_BAD))) { if (idx == 0xFF && same_name(ent[i].name, base)) idx = cnt; cnt++; }
    if (!cnt) return 0;
    if (shuffle) {
        seed = (uint16_t)(seed * 25173u + 13849u + *(volatile uint16_t *)0xFC9E);            /* LCG + the BIOS JIFFY as the entropy */
        pick = (uint8_t)((seed >> 4) % cnt);
        if (cnt > 1 && pick == idx) pick = (uint8_t)(pick + 1 >= cnt ? 0 : pick + 1);          /* never the same song twice in a row */
    } else if (how == 2) pick = (idx == 0xFF || idx == 0) ? (uint8_t)(cnt - 1) : (uint8_t)(idx - 1);
    else pick = (idx == 0xFF || idx + 1 >= cnt) ? 0 : (uint8_t)(idx + 1);
    for (i = 0; i < ne; i++)
        if (!(ent[i].fl & (F_DIR | F_BAD))) { if (!pick) return ent[i].name; pick--; }
    return 0;
}
void loader_has_song(uint8_t has) { has_song = has; }

void loader_message(const char *s)
{
    uint8_t i;
    for (i = 0; i < 40 && s[i]; i++) msg[i] = s[i];
    for (; i < 40; i++) msg[i] = ' ';
    msg[40] = 0; msgdirty = 1; mstep = 0;
}

static void move_sel(uint8_t ns)
{
    uint8_t old = sel, ot = top;
    if (!ne) return;
    if (ns >= ne) ns = (uint8_t)(ne - 1);
    sel = ns;
    if (sel < top) top = sel; else if (sel >= (uint8_t)(top + ROWS)) top = (uint8_t)(sel - ROWS + 1);
    if (top != ot) dirty = 0xFFFF; else dirty |= (uint16_t)((1u << (old - top)) | (1u << (sel - top)));
    rstep = 0; infodirty = 1; abort_info(); infowait = 6;                 /* the header is read ~0.1 s after the selection stops (ajuste #56) */
}

static void goto_dir(const char *name)                                 /* change folder (relative) and read it */
{
    uint8_t i;
    for (i = 0; i < 12 && name[i]; i++) dirbuf[i] = name[i];
    dirbuf[i] = 0;
    dd_p = (const u8 *)dirbuf; dd_chdir();
    if (dd_err) { loader_message("CANNOT OPEN THE FOLDER"); return; }
    loader_open(has_song);
}

uint8_t loader_key(uint8_t k)
{
    uint8_t c = up(k), old;
    if (infowait) infowait--;                                                           /* one pass = 1/60 s */
    if (!k) return LK_NONE;
    if (c == 'M') { pmode = (uint8_t)(pmode >= 2 ? 0 : pmode + 1); modedirty = 1; return LK_NONE; }       /* play mode: none -> sequential -> shuffle (ajuste #55) */
    if (k == 0x1E) { if (sel) move_sel((uint8_t)(sel - 1)); return LK_NONE; }          /* UP */
    if (k == 0x1F) { move_sel((uint8_t)(sel + 1)); return LK_NONE; }                    /* DOWN */
    if (k == 0x1D) { move_sel(sel > ROWS ? (uint8_t)(sel - ROWS) : 0); return LK_NONE; }       /* LEFT = page up */
    if (k == 0x1C) { move_sel((uint8_t)(sel + ROWS)); return LK_NONE; }                 /* RIGHT = page down */
    if (k == 0x08) { goto_dir(".."); return LK_NONE; }                                  /* BS = folder up */
    if (k == 0x1B || k == 0x09) return has_song ? LK_BACK : LK_QUIT;                    /* ESC, TAB */
    if (c == 'Q') return LK_QUIT;
    if (k == 0x0D) {                                                                    /* RET */
        if (!ne) return LK_NONE;
        if (ent[sel].fl & F_DIR) { goto_dir(ent[sel].name); return LK_NONE; }
        chosen = sel; return LK_PLAY;
    }
    if (c >= 'A' && c <= 'H') {                                                         /* drive */
        old = dd_curdrv();
        dd_seld((uint8_t)(c - 'A'));
        dd_p = (const u8 *)dirbuf; dd_getcd();
        if (dd_err) { dd_seld(old); loader_message("DRIVE NOT READY"); return LK_NONE; }
        loader_open(has_song);
    }
    return LK_NONE;
}

static uint8_t upd(void)
{
    uint8_t r, i, d;
    if (scanning) {                                                    /* one directory entry per call */
        if (scanning == 1) dd_first(); else dd_next();
        if (dd_err) {
            scanning = 0;
            dirty = 0xFFFF; rstep = 0; infodirty = 1; istep = 0;       /* everything is drawn from the top (no read is in progress here) */
        } else { add_entry(); scanning = 2; }
        return 1;
    }
    if (dirty) {                                                       /* the lowest dirty row, step by step */
        for (r = 0; r < ROWS && !(dirty & (1u << r)); r++) ;
        if (r < ROWS) { row_step(r); return 1; }
    }
    if (pathdirty) {                                                   /* PATH (6 runs of 6, 34 glyphs) then the DRIVES row (6 runs of 6) */
        if (pstep == 0) {
            d = dd_curdrv();
            dd_p = (const u8 *)dirbuf; dd_getcd();
            cwd[0] = (char)('A' + d); cwd[1] = ':'; cwd[2] = '\\';
            for (i = 0; dirbuf[i] && i < 33; i++) cwd[3 + i] = dirbuf[i];
            cwd[3 + i] = 0;
            for (i = 0; i < 36; i++) dstr[i] = ' ';                    /* "[A:] B: C: ...": every drive found, the current one in brackets (as in the OPL4 Sampler) */
            for (r = 0; r < 8; r++)
                if (dmask & (1u << r)) { dstr[4 * r] = (char)(r == d ? '[' : ' '); dstr[4 * r + 1] = (char)('A' + r); dstr[4 * r + 2] = ':'; dstr[4 * r + 3] = (char)(r == d ? ']' : ' '); }
            pstep = 1; return 1;
        }
        {
            char t[7]; uint8_t o = (uint8_t)(6 * ((pstep - 1) % 6)), l = 0, k;
            if (pstep <= 6) {                                          /* the path, y = 20 */
                while (cwd[l]) l++;
                for (k = 0; k < 6; k++) t[k] = (char)((uint8_t)(o + k) < l ? cwd[o + k] : ' ');
                t[pstep == 6 ? 4 : 6] = 0;                             /* the last run has 4 glyphs: 34 in all, the panel ends at x = 250 */
                gfx_text((uint16_t)(44 + 36 * (pstep - 1)), 20, t, 7, 0);
            } else {                                                   /* the drives, y = 29 */
                for (k = 0; k < 6; k++) t[k] = dstr[o + k];
                t[pstep == 12 ? 4 : 6] = 0;
                gfx_text((uint16_t)(44 + 36 * (pstep - 7)), 29, t, 15, 0);
            }
        }
        if (++pstep > 12) { pathdirty = 0; pstep = 0; }
        return 1;
    }
    if (infodirty && !infowait) { info_step(); return 1; }              /* right panel: one small step per call (see info_step); waits ~0.1 s after the selection stops (ajuste #56) */
    if (modedirty) {                                                   /* play mode text in the title bar (ajuste #55) */
        gfx_text(140, 6, pmode == 1 ? "PLAY: SEQ " : pmode == 2 ? "PLAY: SHUF" : "PLAY: NONE", 5, 2);
        modedirty = 0;
        return 1;
    }
    if (msgdirty) {                                                    /* message line: 5 runs of 8 glyphs */
        char t[9]; uint8_t j;
        for (j = 0; j < 8; j++) t[j] = msg[mstep * 8 + j];
        t[8] = 0;
        gfx_text((uint16_t)(258 + 48 * mstep), 184, t, 15, 0);
        if (++mstep >= 5) { msgdirty = 0; mstep = 0; }
        return 1;
    }
    return 0;
}

uint8_t loader_update(void)                       /* 1 = did an operation (the caller may call again within its budget) */
{
    uint8_t r;
    gfx_pg = 1;                       /* draw into page 1 */
    r = upd();
    gfx_pg = 0;
    return r;
}
