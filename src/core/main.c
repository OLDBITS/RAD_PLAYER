/* main.c - RADGFX.COM: module player for MSX-DOS 2 + OPL4 (MoonSound FM), SCREEN 7 interface (ajustes #13-#33).
 *
 *   RADGFX FILE[.RAD]     opens the PLAYER and plays (the song loops); a name without extension gets the default engine's one.
 *   RADGFX                opens the LOADER (browse folders/drives, pick a song).
 *   RADGFX FILE /T        keeps the whole song in the TPA buffer instead of the RAM mapper (8 KB max).
 *   RADGFX /? or /H       help (text only)
 * Keys - PLAYER: F3/F4 previous/next song (only with a play mode), TAB or F10 (SHIFT+F5) = LOADER, ESC = quit.  LOADER: arrows, RET, BS, A-H, TAB/ESC = back, Q = quit.
 * Ctrl-C leaves from anywhere.
 *
 * Structure: the two screens live in two pages of the VRAM (PLAYER = page 0, LOADER = page 1) loaded once from RADGFX.UI; switching is a single
 * register write (gfx_show). The music keeps playing while the LOADER is shown, and picking a file there stops it and starts the new one.
 * Timing comes from polling the BIOS JIFFY (timer.c); the screens are drawn by bounded operations after the engine ticks (ui.c, loader.c).
 * Every exit path silences the chip, gives DOS its page 2 back / frees the mapper segments and leaves SCREEN 7: ESC / Ctrl-C (_DIRIO returns 03h)
 * and the DOS abort routine (_DEFAB -> aborth.s, which calls only code below 8000h).
 *
 * The HIGH area (page 3) holds ui.c and loader.c: build.ps1 links them at C000h into RADGFX.HI, read there at start-up (ajuste #33). */
#include <stdint.h>
#include "engine.h"
#include "store.h"
#include "opl.h"
#include "timer.h"
#include "ui.h"
#include "loader.h"
#include "gfx.h"
#include "rdos.h"
#include "dosx.h"

extern void abort_entry(void);                 /* aborth.s */

/* ajuste #73: the folder the user was in when RADGFX started (drive + folder). The LOADER changes folders; on any exit DOS gets it back. */
extern const uint8_t *dd_p;                    /* loader.c (dosdir.s thunks) */
extern uint8_t dd_err;
void dd_chdir(void);
void dd_getcd(void);
void dd_seld(uint8_t drive);
uint8_t dd_curdrv(void);
static char    home[64];                       /* folder without drive and without leading backslash ("" = root) */
static uint8_t home_drv, home_ok;

static void home_save(void)                    /* before anything changes folder */
{
    home_drv = dd_curdrv();
    dd_p = (const uint8_t *)home;
    dd_getcd();
    home_ok = (uint8_t)(dd_err == 0);
}

void home_restore(void)                        /* on exit (also from aborth.s): drive, then folder as an absolute path */
{
    char tmp[66];
    uint8_t i = 0, j = 0;
    if (!home_ok) return;
    tmp[i++] = '\\';
    while (home[j] && i < sizeof(tmp) - 1) tmp[i++] = home[j++];
    tmp[i] = 0;
    dd_seld(home_drv);
    dd_p = (const uint8_t *)tmp;
    dd_chdir();
}

#ifndef UI_BUDGET_WRITES
#define UI_BUDGET_WRITES 40                    /* FM writes in one pass above which the screen is skipped (~36 us each) */
#endif

/* TPA buffer: the whole song when there is no mapper (or with /T), only the header (<= 2 KB) otherwise.
 * It must END BELOW 8000h: page 2 is the mapper window, nothing of ours may live there (build.ps1 checks it). */
#define BUFSIZE 8192                           /* (was 12288; ajuste #55 needed the room below 8000h - only /T and machines without a mapper are affected) */
static uint8_t    filebuf[BUFSIZE];
static char       path[64];
static char       emsg[44];                    /* why a song could not be started (shown in the LOADER, printed at start-up) */
static uint8_t    force_tpa, want_help, mode, playing, kprev, gfx_ok, paused, muted, drain, byloader, pmode, quitask;   /* quitask: "Quit? (Y/N)" is shown (ajustes #68, #70) */
static const engine_t *eng;                    /* the engine of the song that plays */

#define MODE_PLAYER 0
#define MODE_LOADER 1

static void put_c(char c) { dos_conout((uint8_t)c); }
static void put_s(const char *s) { while (*s) put_c(*s++); }
static void put_nl(void) { put_c('\r'); put_c('\n'); }

static void cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) ; }
static void cat_u(char *d, uint8_t v)          /* append v (0..255) in decimal; subtraction instead of / and % (library calls cost code space) */
{
    uint8_t h = 0, t = 0;
    while (v >= 100) { v -= 100; h++; }
    while (v >= 10)  { v -= 10;  t++; }
    while (*d) d++;
    if (h) *d++ = (char)('0' + h);
    if (h || t) *d++ = (char)('0' + t);
    *d++ = (char)('0' + v); *d = 0;
}

static void usage(void)
{
    put_s("RADGFX 0.4 - module player, MSX-DOS 2 + OPL4"); put_nl();
    put_s("Usage: RADGFX [file[.rad]] [/T]   (no file = LOADER)"); put_nl();
    put_s("  /T  song in the TPA buffer (8 KB max), not in the RAM mapper"); put_nl();
    put_s("Needs RADGFX.HI and RADGFX.UI in the current folder."); put_nl();
}

/* The HIGH area (page 3, C000h-CFFFh) holds the modules that do not fit below 8000h (page 2 is the mapper window): build.ps1 links them at
 * C000h and writes them to RADGFX.HI, which is read there at start-up (ajuste #33). Nothing in HIGH may be called before this succeeds,
 * and nothing the DOS abort routine needs may live there (aborth.s calls only low code). */
#define HIGH_ADDR 0xC000u
#define HIGH_MAX  0x1000u
static uint8_t load_high(void)                 /* 0 = ok, 1 = RADGFX.HI not found, 2 = bad file */
{
    u8 h; u32 sz;
    h = rd_open((const c8 *)"RADGFX.HI", O_RDONLY);
    if (h == HANDLE_INVALID) return 1;
    sz = rd_seek(h, 0, SEEK_END);
    if (sz == 0xFFFFFFFFUL || sz == 0 || sz > HIGH_MAX) { rd_close(h); return 2; }
    rd_seek(h, 0, SEEK_SET);
    if (rd_read(h, (void *)HIGH_ADDR, (u16)sz) != (u16)sz) { rd_close(h); return 2; }
    rd_close(h);
    return 0;
}

/* ---- the song ---- */
static void song_stop(void)
{
    if (!playing) return;
    eng->stop();
    opl_reset();
    eng->release();                            /* DOS gets its page 2 back; mapper segments are freed */
    playing = 0;
}

static uint8_t song_load(const char *name)     /* 0 = loaded and ready; else emsg says why (nothing is playing then) */
{
    const engine_t *e = engine_for(name);
    uint8_t r;
    emsg[0] = 0;
    if (!e) { cat(emsg, "No engine for this file type"); return 1; }
    r = e->load(name, filebuf, BUFSIZE, (uint8_t)!force_tpa);
    if (r != ST_OK) {
        cat(emsg, e->err_text(r));
        if (r == ST_E_SEGS) { cat(emsg, " ("); cat_u(emsg, st_seg_need); cat(emsg, "/"); cat_u(emsg, st_seg_free); cat(emsg, ")"); }
        return r;
    }
    opl_reset();
    if (!e->start()) { e->release(); cat(emsg, "Nothing to play (empty order list)"); return 1; }
    eng = e;
    return 0;
}

static void song_go(void) { timer_start(eng->rate_x100()); playing = 1; paused = 0; }

static void silence(void)                      /* PAUSE (ajuste #72): TL 63 + key-off on every channel, the instruments stay loaded */
{
    opl_hold(1);
}

static uint8_t f5_down(void)                    /* F5 without SHIFT (SHIFT + F5 is F10): matrix row 7 bit 1, row 6 bit 0 */
{
    return (uint8_t)(!(gfx_keyrow(7) & 0x02) && (gfx_keyrow(6) & 0x01));
}

static uint8_t f10_down(void)                  /* F10 = SHIFT + F5 (keyboard matrix: row 6 bit 0 = SHIFT, row 7 bit 1 = F5; 0 = pressed) */
{
    return (uint8_t)(!(gfx_keyrow(6) & 0x01) && !(gfx_keyrow(7) & 0x02));
}

static uint8_t play_file(void)                 /* path[] -> stop what plays, load, show, start: 0 = playing (emsg says why not) */
{
    song_stop();
    if (song_load(path)) return 1;
    ui_song(eng, path); song_go(); ui_flags(0, muted, pmode);
    return 0;
}

/* ajuste #68 / #69 / #70: ESC (PLAYER) or Ctrl-C (any screen) asks "Quit? (Y/N)": Y leaves, any other key cancels */
static void ask_quit(void)
{
    quitask = 1;
    if (mode == MODE_PLAYER) gfx_text(287, 28, "Quit? (Y/N)", 15, 0);
    else loader_message("Quit? (Y/N)");
}

static void cancel_quit(void)
{
    quitask = 0;
    if (mode == MODE_PLAYER) { gfx_fill(287, 28, 66, 8, 0); ui_flags(paused, muted, pmode); }
    else loader_message("");
}

static void to_loader(void)                    /* TAB / F10:the music PAUSES (key-off: the notes die away with their own release, none is held or cut short; ajuste #54) */
{
    byloader = 0; quitask = 0;
    if (playing && !paused) { paused = 1; byloader = 1; silence(); }
    mode = MODE_LOADER; loader_open(playing); gfx_show(1); drain = 20;
}

static void to_player(void)                    /* ESC / TAB in the LOADER: the music goes on from where it stopped, unless the user had paused it with F2 */
{
    if (byloader) { paused = 0; byloader = 0; opl_hold(0); timer_start(eng->rate_x100()); }
    mode = MODE_PLAYER; gfx_show(0); kprev = 63; drain = 20;
    ui_flags(paused, muted, pmode);
}

static char prevp[64];                         /* the song played before the current one (SHUF "previous", ajuste #64) */

static void copy_path(char *d, const char *s) { uint8_t n; for (n = 0; s[n] && n < 63; n++) d[n] = s[n]; d[n] = 0; }

/* another song of the folder the LOADER shows: how 0 = next (SEQ), 1 = random (SHUF), 2 = previous (SEQ; in SHUF the one played before).
 * Used at the end of a song and by F3 / F4 (ajuste #64). 0 = playing, 1 = nothing could be started. */
static uint8_t go_other(uint8_t how)
{
    uint8_t t;
    const char *nm;
    char cur[64];
    copy_path(cur, path);
    if (how == 2 && pmode == 2) {              /* SHUF "previous": back to the song played before (one level) */
        if (!prevp[0]) return 1;
        copy_path(path, prevp);
        if (play_file()) return 1;
        copy_path(prevp, cur);
        return 0;
    }
    for (t = 0; t < 6; t++) {                  /* a file that does not load is skipped */
        nm = loader_pick(path, how);
        if (!nm) return 1;
        copy_path(path, nm);
        if (!play_file()) { copy_path(prevp, cur); return 0; }
    }
    return 1;
}

static uint8_t auto_next(void) { return go_other((uint8_t)(pmode == 2)); }   /* end of a song in SEQ / SHUF */

static void nothing_next(void) { song_stop(); mode = MODE_LOADER; loader_open(0); gfx_show(1); loader_message("Nothing to play next"); drain = 20; }

static void run(void)                          /* path[] holds the file name from the command line (empty = open the LOADER) */
{
    uint8_t r, k, n, kb, ed, b;
    uint16_t w0;
    engine_info_t inf;

    if (want_help) { usage(); return; }
    home_save();                               /* ajuste #73: before the LOADER can change folder */
    r = load_high();
    if (r) { put_s(r == 1 ? "RADGFX: RADGFX.HI not found in the current folder" : "RADGFX: RADGFX.HI is not valid"); put_nl(); return; }
    store_init();                              /* before anything can call store_release (the abort routine) */
    if (opl_detect() == OPL_NONE) { put_s("RADGFX: no FM chip found (OPL4 MoonSound expected on ports C4h-C7h)"); put_nl(); return; }

    if (path[0]) {                             /* a song on the command line: load it in TEXT mode, so a failure can be printed */
        if (!engine_has_ext(path)) {           /* "kaboom" -> "kaboom.rad" (ajuste #28 a) */
            const char *x = engine_default()->ext;
            for (n = 0; path[n]; n++) ;
            while (*x && n < sizeof(path) - 1) path[n++] = *x++;
            path[n] = 0;
        }
        if (song_load(path)) { put_s("RADGFX: "); put_s(emsg); put_s(": "); put_s(path); put_nl(); return; }
        playing = 1;                           /* (song_go starts the timer later, after the screens are loaded) */
    }
    dos_defab(abort_entry);                    /* Ctrl-C / disk-error abort: silence the chip, free the mapper, leave SCREEN 7, then DOS ends us */

    r = gfx_open("RADGFX.UI");                 /* SCREEN 7 + both backgrounds (PLAYER in page 0, LOADER in page 1) */
    gfx_ok = (uint8_t)(r == GFX_OK);
    if (gfx_ok) { ui_open(); loader_init(); }
    if (!gfx_ok) {
        if (!playing) { dos_defab(0); put_s("RADGFX: RADGFX.UI not found/valid in the current folder: no screen to show"); put_nl(); return; }
        put_s("Playing "); put_s(path); put_s(" - ESC = quit (RADGFX.UI missing: no graphic screen)"); put_nl();
    } else if (playing) {
        ui_song(eng, path); gfx_show(0); mode = MODE_PLAYER; ui_flags(0, 0, 0);
    } else {
        opl_reset();                           /* nothing plays yet: start from a silent chip (with a song, song_load already did it) */
        loader_open(0); gfx_show(1); mode = MODE_LOADER;
    }
    if (playing) song_go();

    for (;;) {
        __asm halt __endasm;                   /* sleep until the next interrupt (one per VDP frame) */
#ifdef TEST_ABORT
        dos_conout(0);                         /* TEST ONLY: _CONOUT checks Ctrl-C, so Ctrl-C triggers a real DOS abort (-> _DEFAB -> aborth.s) */
#endif
        w0 = opl_writes;
        if (playing && !paused) for (n = timer_poll(); n; n--) eng->tick();    /* the engine runs here, in the foreground (not while paused) */
        kb = 0;                                                            /* function keys held: F10 (SHIFT+F5), F1, F2, F5, F3, F4 */
        if (gfx_ok) kb = (uint8_t)((f10_down() ? 1 : 0) | (!(gfx_keyrow(6) & 0x20) ? 2 : 0) | (!(gfx_keyrow(6) & 0x40) ? 4 : 0) | (f5_down() ? 8 : 0)
                                   | (!(gfx_keyrow(6) & 0x80) ? 16 : 0) | (!(gfx_keyrow(7) & 0x01) ? 32 : 0));
        ed = (uint8_t)(kb & (uint8_t)~kprev); kprev = kb;                  /* the ones that just went down */
        if (kb) drain = 12;                                                /* a function key is down: for it and ~0.2 s after (the text arrives with a delay, measured) ... */
        if (drain) {                                                       /* ... the key buffer is emptied and ignored: the MSX queues the TEXT of a function key (F5 = "run" + RET ...) and the LOADER would read it as keys (measured: it went up a folder and quit) */
            drain--;
            for (n = 0; n < 40 && dos_key(); n++) ;
            k = 0;
        } else k = dos_key();                                                /* _DIRIO (ajuste #69 tentado com a BIOS: a tela quebrou, ver AJUSTES.TXT) */
        if (quitask) {
            if (k == 'Y' || k == 'y') break;
            if (k && k != 3) { cancel_quit(); k = 0; }                       /* any other key cancels; the key is used up */
        } else if (k == 3 || (k == 27 && mode == MODE_PLAYER)) { ask_quit(); k = 0; }   /* Ctrl-C (any screen) or ESC in the PLAYER */
        if (mode == MODE_PLAYER) {
            if (gfx_ok) {
                if (k == 9 || (ed & 1)) to_loader();                                                                                          /* TAB or F10 (keys are ignored for ~0.3 s after a screen change) */
                else {
                    if (ed & 2) ui_help();                                                                                                      /* F1 */
                    if (ed & 4) {                                                                                                               /* F2 = pause */
                        paused = (uint8_t)!paused;
                        if (paused) silence(); else { opl_hold(0); timer_start(eng->rate_x100()); }                                              /* resume: volume back, a fresh time base */
                        byloader = 0;
                        ui_flags(paused, muted, pmode);
                    }
                    if (ed & 8) { muted = (uint8_t)!muted; opl_mute(muted); ui_flags(paused, muted, pmode); }                                        /* F5 = mute */
                }
                if (pmode && playing && (ed & 48)) {                                                                                            /* F3 = previous, F4 = next (disabled without a play mode, ajuste #64) */
                    if (go_other((uint8_t)((ed & 16) ? 2 : (pmode == 2))) ) nothing_next();
                }
                if (pmode && playing && !paused) {                                                                                              /* SEQ / SHUF: no loop, the next song when the order list wraps (ajuste #55) */
                    eng->info(&inf);
                    if (inf.loops && auto_next()) nothing_next();
                }
#ifndef NO_UI_UPDATE                           /* -DNO_UI_UPDATE: timing experiments only */
                /* The screen yields to the music: if the engine just did a lot of FM writes this pass is already close to a full frame,
                 * so skip the screen now and let it catch up in a lighter pass. */
                if (mode == MODE_PLAYER && (uint16_t)(opl_writes - w0) < UI_BUDGET_WRITES) ui_update();
#endif
            }
        } else {
            r = loader_key(k);
            pmode = loader_mode();
            if (r == LK_QUIT) break;
            if (r == LK_BACK) to_player();
            else if (r == LK_PLAY) {
                if (playing && path[0]) copy_path(prevp, path);                    /* what was playing becomes "previous" (ajuste #64) */
                for (n = 0; loader_file()[n] && n < sizeof(path) - 1; n++) path[n] = loader_file()[n];
                path[n] = 0;
                byloader = 0;
                if (play_file()) { loader_has_song(0); loader_message(emsg); }
                else { loader_has_song(1); mode = MODE_PLAYER; gfx_show(0); kprev = 63; drain = 20; }
            }
            b = (playing && !paused) ? 1 : 8;                        /* the music is paused in the LOADER: a bigger drawing budget per pass = a fluid list (ajuste #56) */
            if ((uint16_t)(opl_writes - w0) < UI_BUDGET_WRITES) while (b-- && loader_update()) ;
        }
    }
    song_stop();
    opl_reset();
    store_release();
    dos_defab(0);
    gfx_close();
    home_restore();                            /* ajuste #73 */
    put_s("Stopped."); put_nl();
}

#include "core.h"
/* MSXgl crt0_dos with DOS_PARSEARG=1 builds argc/argv from the command tail (argv[0] = first argument) and exits with
 * _TERM using the value returned here. Errors were already reported on screen, so the exit code stays 0. */
u8 main(u8 argc, const c8 **argv)
{
    uint8_t a, i;
    /* The crt0 does NOT clear the data area (RAM holds 0xFF/garbage at start): every static used before it is written must
     * be set here. (Measured: `if (path[0])` read 0xFF, so the file name was never copied and DOS_OpenHandle got "ÿÿÿ...".) */
    path[0] = 0; emsg[0] = 0; force_tpa = 0; want_help = 0; gfx_active = 0; mode = MODE_PLAYER; playing = 0; kprev = 0; gfx_ok = 0; paused = 0; muted = 0; drain = 0; byloader = 0; pmode = 0; prevp[0] = 0; quitask = 0; opl_mute(0); opl_hold(0);   /* gfx_active: read by the abort routine */
    for (a = 0; a < argc; a++) {
        const c8 *s = argv[a];
        if (s[0] == '/' && s[2] == 0) {                                      /* options, any case, any position */
            if (s[1] == 'T' || s[1] == 't') { force_tpa = 1; continue; }
            if (s[1] == '?' || s[1] == 'H' || s[1] == 'h') { want_help = 1; continue; }
        }
        if (path[0]) continue;                                               /* first file name wins */
        for (i = 0; s[i] && i < sizeof(path) - 1; i++) path[i] = s[i];
        path[i] = 0;
    }
    run();
    return 0;
}
