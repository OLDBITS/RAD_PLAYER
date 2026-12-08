/* store.h - song storage service shared by all engines: the file goes to the RAM MAPPER (slices mapped into page 2) or,
 * when there is no mapper / not enough free segments / forced with /T, into a buffer in the TPA.
 *
 * Mapper scheme (ajuste #11, now generic): segment k holds the file bytes [k*stride, k*stride + slice_bytes). Consecutive
 * segments OVERLAP by (slice_bytes - stride) bytes, so a record that STARTS in slice k and is not longer than the overlap
 * also ENDS inside segment k: a cursor never has to switch segments in the middle of a record. The engine chooses stride
 * and overlap (RAD: stride 13 KB, 16 KB per segment, longest pattern 2368 bytes < 3 KB overlap).
 * Page 2 (8000h-BFFFh) is the window: nothing of ours may live there; store_release() gives DOS its own page 2 back and
 * MUST run on every exit path (also from the DOS abort routine).
 *
 * Error codes are shared with the engines (the same numbers the RAD engine always used).                                  */
#ifndef STORE_H
#define STORE_H

#include <stdint.h>

#define STORE_MAX_SEG  5            /* segments per song (64 KB file / 13 KB stride)       */

#define ST_OK          0
#define ST_E_OPEN      1            /* file not found / cannot open                         */
#define ST_E_READ      2            /* DOS read error                                       */
#define ST_E_SIZE      3            /* file bigger than the buffer / than 64 KB             */
#define ST_E_TRUNC     6            /* empty or truncated file                              */
#define ST_E_NOMAP     10           /* too big for the TPA buffer and no RAM mapper         */
#define ST_E_SEGS      11           /* not enough free mapper segments                      */
/* 4, 5, 7, 8, 9 and up are engine-specific                                                 */

typedef struct {
    const uint8_t *buf;             /* TPA buffer: whole file (map = 0) or only the header (map = 1) */
    uint16_t       size;            /* size of the whole file                               */
    uint8_t        map;             /* 1 = the body lives in mapper segments                */
    uint8_t        nseg;
    uint8_t        mslot;           /* slot of the mapper the segments came from            */
    uint8_t        seg[STORE_MAX_SEG];
} store_t;

/* What the engine tells the store about its format. */
typedef struct {
    uint16_t stride;                /* distance between the starts of consecutive slices      */
    uint16_t slice_bytes;           /* bytes kept per segment (stride + overlap, <= 16384)    */
    uint16_t head_max;              /* bytes the engine needs in the TPA to parse its header  */
    /* validates the header inside head[0..len) (len <= head_max); size = size of the WHOLE file; keeps pointers into head */
    uint8_t  (*parse_head)(const uint8_t *head, uint16_t len, uint16_t size);
    /* file offset of the LAST record start (RAD: the highest pattern offset), 0 = no body to store; valid after parse_head */
    uint16_t (*body_last)(void);
    /* TPA mode: the whole file is in buf: validate header and body */
    uint8_t  (*parse_all)(const uint8_t *buf, uint16_t size);
    /* mapper mode: validate the stored body (the engine walks it through store_at) */
    uint8_t  (*check_body)(void);
} store_cfg_t;

extern store_t  g_store;
extern uint8_t  st_seg_need, st_seg_free;   /* set when store_load returns ST_E_SEGS */

/* want_map = 1: use the mapper if there is one; buf/bufsize = the TPA buffer. Returns ST_OK or an error code. */
uint8_t store_load(const char *path, uint8_t *buf, uint16_t bufsize, uint8_t want_map, const store_cfg_t *cfg);
void    store_init(void);           /* start-up: nothing allocated (the crt0 does not clear the data area; the abort routine may run before any load) */
void    store_release(void);        /* safe to call twice / when nothing was allocated */

/* Pointer to file offset 'off' and the end of the valid bytes around it. In mapper mode this PAGES IN the slice that holds
 * 'off' (page 2): the pointer stays valid until the next store_at() call. */
const uint8_t *store_at(uint16_t off, const uint8_t **end);

#endif
