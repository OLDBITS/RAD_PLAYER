/* main.c - RADPLAY.COM: Reality Adlib Tracker (.RAD v1.1) player for MSX-DOS 2 + OPL4 (MoonSound FM).
 *
 *   RADPLAY.COM MUSIC.RAD       plays until ESC (or Ctrl-C); the song loops.
 *   RADPLAY.COM MUSIC.RAD /T    keeps the whole song in the TPA buffer instead of the RAM mapper (BUFSIZE bytes max).
 * While playing (ajuste #38):  SPACE = play/pause,  right/left arrow = next/previous .RAD file of the folder,  ESC / Ctrl-C = quit.
 *
 * Structure (see ARQUITETURA.TXT):  load file (mapper or TPA) -> detect/reset OPL -> play_init -> loop { halt; ticks; key; screen }.
 * Timing comes from polling the BIOS JIFFY (timer.c); the screen is written straight to VRAM (ui.c) so that it never delays
 * a tick. Every exit path silences the chip and gives DOS its page 2 back / frees the mapper segments: ESC / Ctrl-C
 * (_DIRIO returns 03h), and the DOS abort routine (_DEFAB -> aborth.s).
 */
#include <stdint.h>
#include "rad_format.h"
#include "rad_play.h"
#include "opl.h"
#include "timer.h"
#include "ui.h"
#include "flist.h"
#include "rdos.h"

extern void abort_entry(void);                 /* aborth.s */

#ifndef UI_BUDGET_WRITES
#define UI_BUDGET_WRITES 40                    /* FM writes in one pass above which the screen is skipped (~36 us each) */
#endif

/* TPA buffer: the whole song when there is no mapper (or with /T), only the header (<= 2 KB) otherwise.
 * It must END BELOW 8000h: page 2 is the mapper window, nothing of ours may live there (build.ps1 checks it).
 * 16 KB (was 19 KB until ajuste #38 needed the room for the file list); bigger songs play through the mapper only. */
#define BUFSIZE 16384
static uint8_t    filebuf[BUFSIZE];
static rad_song_t song;
static char       path[64];
static char       memtxt[32];
static uint8_t    force_tpa, paused;

static const char *const err_text[] = {
    "", "File not found", "Read error", "File too big", "Not a RAD file",
    "Unsupported RAD version (v1.1 only)", "File is truncated", "Bad instrument table", "Bad order list", "Bad pattern data",
    "File too big for the TPA buffer and no RAM mapper", "Not enough free RAM mapper segments"
};

static void put_c(char c) { dos_conout((uint8_t)c); }
static void put_s(const char *s) { while (*s) put_c(*s++); }
static void put_nl(void) { put_c('\r'); put_c('\n'); }
static void put_u(uint8_t v)
{
    if (v >= 100) put_c((char)('0' + v / 100));
    if (v >= 10)  put_c((char)('0' + (v / 10) % 10));
    put_c((char)('0' + v % 10));
}

/* "RAM mapper, N seg" / "TPA buffer" for the screen */
static void make_memtxt(void)
{
    uint8_t n = song.nseg, i = 0;
    const char *t = song.map ? "RAM mapper, " : "TPA buffer";
    while (*t) memtxt[i++] = *t++;
    if (song.map) {
        if (n >= 10) memtxt[i++] = (char)('0' + n / 10);
        memtxt[i++] = (char)('0' + n % 10);
        t = " seg"; while (*t) memtxt[i++] = *t++;
    }
    memtxt[i] = 0;
}

static void silence(void)                      /* key-off on every channel (pause): the instruments stay loaded */
{
    uint8_t c;
    for (c = 0; c < RAD_CHANNELS; c++) opl_key_off(c);
}

/* path[] -> song: rad_load (0 = ok, else the RAD_E_* code), then begin_song() = silent chip + play_init (0 = playing, 12 = empty order list).
 * (The first start detects the chip between the two; later starts, from the arrow keys, call them back to back.) */
static uint8_t load_song(void) { return rad_load(path, filebuf, BUFSIZE, (uint8_t)!force_tpa, &song); }
static uint8_t begin_song(void)
{
    opl_reset();
    if (!play_init(&song)) { rad_release(); return 12; }
    return 0;
}

/* SPACE-less part of the switch: NEXT (dir = +1) / PREVIOUS (-1) .RAD file; files that do not load are skipped. 0 = a song is playing. */
static uint8_t switch_song(int8_t dir)
{
    uint8_t t, n = flist_count();
    play_stop(); opl_reset(); rad_release();
    for (t = 0; t < n; t++) {
        flist_next(dir, path, sizeof(path));
        if (load_song() == RAD_OK && !begin_song()) {
            make_memtxt();
            ui_init(&song, path, timer_vdp_hz(), memtxt);        /* redraws everything (it also clears the screen) */
            timer_start(play_rate_x100());
            paused = 0;
            return 0;
        }
    }
    return 1;
}

static void run(void)                          /* path[] holds the file name (empty = none given) */
{
    uint8_t r, k, n;

    if (!path[0]) {
        put_s("RADPLAY - Reality Adlib Tracker player for OPL4"); put_nl();
        put_s("Usage: RADPLAY file.rad [/T]"); put_nl();
        put_s("  /T  song in the TPA buffer (16 KB max), not in the RAM mapper"); put_nl();
        put_s("Keys : SPACE : pause, <- -> : previous/next file, ESC : quit"); put_nl();
        return;
    }

    r = load_song();
    if (r != RAD_OK) {
        put_s("RADPLAY: "); put_s(err_text[r]);
        if (r == RAD_E_SIZE) put_s(force_tpa ? " (TPA buffer: 16 KB max)" : " (64 KB max)");
        if (r == RAD_E_SEGS) { put_s(" (need "); put_u(rad_seg_need); put_s(", free "); put_u(rad_seg_free); put_c(')'); }
        put_s(": "); put_s(path); put_nl();
        return;
    }

    if (opl_detect() == OPL_NONE) {
        rad_release();
        put_s("RADPLAY: no FM chip found (OPL4 MoonSound expected on ports C4h-C7h)"); put_nl();
        return;
    }
    r = begin_song();                          /* opl_reset + play_init */
    if (r) { rad_release(); put_s("RADPLAY: nothing to play (empty order list)"); put_nl(); return; }
    dos_defab(abort_entry);                    /* Ctrl-C / disk-error abort: silence the chip, free the mapper, then DOS ends us */
    flist_scan(path);                          /* the .RAD files of this folder, for the arrow keys */

    make_memtxt();
    if (!ui_init(&song, path, timer_vdp_hz(), memtxt)) { /* not SCREEN 0/1: no live screen */
        put_s("Playing "); put_s(path); put_s(" ("); put_s(memtxt); put_s(") - ESC = quit"); put_nl();
    }
    timer_start(play_rate_x100());

    for (;;) {
        uint16_t w0;
        __asm halt __endasm;                   /* sleep until the next interrupt (one per VDP frame) */
#ifdef TEST_ABORT
        dos_conout(0);                         /* TEST ONLY: _CONOUT checks Ctrl-C, so Ctrl-C triggers a real DOS abort (-> _DEFAB -> aborth.s) */
#endif
        w0 = opl_writes;
        if (!paused) for (n = timer_poll(); n; n--) play_tick();   /* the engine runs here, in the foreground */
        k = dos_key();                         /* _DIRIO: never aborts on Ctrl-C, returns 03h instead */
        if (k == 27 || k == 3) break;
        if (k == ' ') {                        /* play / pause */
            paused = (uint8_t)!paused;
            if (paused) silence(); else timer_start(play_rate_x100());   /* resume: a fresh time base, no burst of late ticks */
            ui_pause(paused);
        } else if ((k == 0x1C || k == 0x1D) && flist_count() > 1) {      /* right / left arrow: next / previous file */
            if (switch_song((int8_t)(k == 0x1C ? 1 : -1))) break;         /* nothing loadable (cannot happen: the current file is in the list) */
        }
#ifndef NO_UI_UPDATE                           /* -DNO_UI_UPDATE: timing experiments only */
        /* The screen yields to the music: if the engine just did a lot of FM writes (new instruments, many notes) this
         * pass is already close to a full frame, so skip the screen now and let it catch up in a lighter pass. */
        if ((uint16_t)(opl_writes - w0) < UI_BUDGET_WRITES) ui_update();
#endif
    }

    play_stop();
    opl_reset();
    rad_release();                             /* DOS gets its page 2 back; mapper segments are freed */
    dos_defab(0);
    ui_done();
    put_s("Stopped."); put_nl();
}

#ifdef USE_MSXGL
#include "core.h"
/* MSXgl crt0_dos with DOS_PARSEARG=1 builds argc/argv from the command tail (argv[0] = first argument) and exits with
 * _TERM using the value returned here. Errors were already reported on screen, so the exit code stays 0. */
u8 main(u8 argc, const c8 **argv)
{
    uint8_t a, i;
    /* The crt0 does NOT clear the data area (RAM holds 0xFF/garbage at start): every static used before it is written must
     * be set here. (Measured: `if (path[0])` read 0xFF, so the file name was never copied and DOS_OpenHandle got "ÿÿÿ...".) */
    path[0] = 0; memtxt[0] = 0; force_tpa = 0; paused = 0;
    for (a = 0; a < argc; a++) {
        const c8 *s = argv[a];
        if (s[0] == '/' && (s[1] == 'T' || s[1] == 't') && s[2] == 0) { force_tpa = 1; continue; }   /* /T */
        if (path[0]) continue;                                                                       /* first file name wins */
        for (i = 0; s[i] && i < sizeof(path) - 1; i++) path[i] = s[i];
        path[i] = 0;
    }
    run();
    return 0;
}
#else
/* legacy build (own crt0): the command tail is read by hand from 0080h */
void main(void)
{
    const uint8_t *cl = (const uint8_t *)0x0080;      /* length byte + text */
    uint8_t len = cl[0], i = 0;
    force_tpa = 0; memtxt[0] = 0; paused = 0;         /* the crt0 does not clear the data area */
    cl++;
    while (len && *cl == ' ') { cl++; len--; }
    while (len && *cl > ' ' && i < sizeof(path) - 1) { path[i++] = (char)*cl++; len--; }
    path[i] = 0;
    run();
}
#endif
