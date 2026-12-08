/* engine.h - the player ENGINE interface (ajuste #29).
 *
 * The shell (main loop, LOADER, PLAYER screen) knows nothing about file formats: it talks to an engine through this table.
 * One engine per format; engines are linked in at build time (registry in engine.c) and only ONE song is loaded at a time.
 *
 * Call order of the shell:  engine_for(path) -> load -> (opl_detect/opl_reset) -> start -> { tick x N, info, chan_* } -> stop -> release
 * release() must be callable from the DOS abort routine (aborth.s) and twice in a row.
 *
 * The "panel" (instrument values of a channel, ajuste #32) is filled by the engine; the labels live in the UI background (RADGFX.UI).
 */
#ifndef ENGINE_H
#define ENGINE_H

#include <stdint.h>

typedef struct {
    const char *title;        /* ASCIIZ (a 01h byte ends the first line), or 0                         */
    uint8_t     order;        /* position in the order list                                            */
    uint8_t     order_len;
    uint8_t     pattern;      /* pattern number at 'order'                                             */
    uint8_t     row, rows;    /* current row / rows per pattern                                        */
    uint8_t     speed;        /* ticks per row                                                         */
    uint16_t    loops;        /* times the song wrapped around                                         */
} engine_info_t;

/* What an engine can tell about a file from its first bytes (for the LOADER; see engine_t.describe). */
typedef struct {
    char    title[24];        /* first line of the song title/description, upper case kept as is, ASCIIZ (empty if none) */
    char    ver[4];           /* format version text, e.g. "1.1" */
    uint8_t speed;            /* initial speed (ticks per row), 0 = unknown                                          */
} engine_desc_t;

typedef struct {
    const char *name;         /* "RAD v1.1"                                                            */
    const char *ext;          /* ".RAD" (upper case, with the dot)                                      */
    uint8_t     n_chan;       /* channels shown by the VU                                              */
    /* 1 = this engine can play a file that starts with head[0..len) (signature + version). Used by the LOADER. */
    uint8_t     (*probe)(const uint8_t *head, uint16_t len);
    /* Reads and validates the file (mapper or TPA, see store.h). 0 = OK, else an error code for err_text(). */
    uint8_t     (*load)(const char *path, uint8_t *buf, uint16_t bufsize, uint8_t want_map);
    void        (*release)(void);                      /* frees the mapper segments, gives DOS its page 2 back */
    uint8_t     (*start)(void);                        /* after opl_reset(): 1 = ready, 0 = nothing to play    */
    void        (*stop)(void);
    void        (*tick)(void);                         /* one tick; called from the main loop, never from an interrupt */
    uint16_t    (*rate_x100)(void);                    /* tick rate x 100 for timer_start() (50 Hz = 5000)     */
    const char *(*err_text)(uint8_t code);
    void        (*info)(engine_info_t *i);             /* snapshot of the status for the UI (cheap)             */
    uint8_t     (*chan_inst)(uint8_t ch);              /* instrument loaded in channel ch (0 = none)            */
    uint8_t     (*chan_level)(uint8_t ch);             /* 0..64: activity, set on note-on and decaying          */
    /* Panel of the instrument playing in channel ch: 14 values for column col (0/1), in the order of the rows drawn by RADGFX.UI:
     *   0 Tremolo 1 Vibrato 2 Sustaining 3 Scale Rate (0/1)  4 Multiplier 5 ScaleLevel 6 Volume 7 Attack 8 Decay 9 Sustain 10 Release 11 Wave Type
     *   12, 13 = the two extra rows (RAD: column 0 = Feedback, Algorithm; column 1 = channel number, unused).  All zero when the channel has no instrument. */
    void        (*panel)(uint8_t ch, uint8_t col, uint8_t *v);
    /* Looks at the first len bytes of a file (size = size of the whole file) without loading it: 0 = not a file of this format, 1 = playable,
     * 2 = recognised but a version this engine does not play. Fills d (also for 2 when it can). */
    uint8_t     (*describe)(const uint8_t *head, uint16_t len, uint16_t size, engine_desc_t *d);
} engine_t;

/* registry (engine.c) */
const engine_t *engine_for(const char *path);   /* by file extension, case-insensitive; 0 = no engine plays it */
const engine_t *engine_default(void);           /* the engine a name without extension is tried with            */
uint8_t         engine_has_ext(const char *path);   /* 1 = the file name has an extension                       */

#endif
