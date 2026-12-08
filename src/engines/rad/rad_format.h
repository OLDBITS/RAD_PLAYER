/* rad_format.h - Reality Adlib Tracker .RAD v1.1 (file version byte 10h).
 *
 * Layout, validated on 7 real files (RAD Files\) - see ARQUITETURA.TXT section 4:
 *   00h  "RAD by REALiTY!!"                16 bytes
 *   10h  version                           1 byte  = 10h
 *   11h  flags                             bit7 = description present, bit6 = slow timer (18.2 Hz),
 *                                          bits4..0 = initial speed (ticks per row)
 *   ..   description                       ASCIIZ (only if bit7); 01h = line break
 *   ..   instruments                       repeat: number (1..31, 00h = end) + 11 bytes (opl_inst_t order)
 *   ..   order list                        1 byte length (<= 128) + entries
 *                                          entry 0..31 = pattern; bit7 = jump marker [UNVERIFIED: none in the 7 files]
 *   ..   pattern offsets                   32 x uint16 LE, from file start; 0 = empty pattern (64 silent rows)
 *   pattern: rows ascending (0..63); row byte: bit7 = last row, bits5..0 = row number
 *            then cells until channel byte bit7 (last cell of the row):
 *              channel byte: bit7 = last cell, bits3..0 = channel 0..8  (bits6..4 always 0 in the samples)
 *              b1: bit7 = instrument bit 4, bits6..4 = octave 0..7, bits3..0 = note (0 none, 1..12, 15 = key off)
 *              b2: bits7..4 = instrument bits 3..0, bits3..0 = effect; if effect != 0 a parameter byte follows
 * The song is NOT unpacked: rad_song_t keeps pointers into the file buffer (RAM is scarce on a Z80),
 * and patterns are decoded on the fly with rad_cur_t.
 *
 * Storage (TPA buffer / RAM mapper slices) is the job of core\store.c; this engine only tells it the geometry (rad_engine.c):
 * stride 13 KB, 16 KB per segment, so a pattern (at most 64 rows x (1 + 9 cells x 4 bytes) = 2368 bytes < 3 KB overlap) that
 * STARTS in a slice also ENDS inside its segment.
 */
#ifndef RAD_FORMAT_H
#define RAD_FORMAT_H

#include <stdint.h>
#include "opl.h"
#include "engine.h"

#define RAD_VERSION      0x10
#define RAD_MAX_INST     31      /* instrument numbers 1..31                     */
#define RAD_MAX_PAT      32
#define RAD_MAX_ORDER    128
#define RAD_ROWS         64
#define RAD_CHANNELS     9
#define RAD_NOTE_OFF     15

#define RAD_F_DESC       0x80
#define RAD_F_SLOW       0x40

/* result codes: 1, 2, 3, 6, 10, 11 are the generic ones of core\store.h (ST_E_*) */
#define RAD_OK           0
#define RAD_E_SIG        4   /* not "RAD by REALiTY!!"                        */
#define RAD_E_VER        5   /* version byte is not 10h                       */
#define RAD_E_TRUNC      6   /* header/tables run past the end of the file    */
#define RAD_E_INST       7   /* instrument number out of 1..31                */
#define RAD_E_ORDER      8   /* order list invalid                            */
#define RAD_E_PAT        9   /* pattern malformed / offset outside the file   */

typedef struct {
    const uint8_t *buf;                  /* TPA buffer: the whole file (TPA mode) or just the header (mapper mode) */
    uint16_t       size;                 /* size of the whole file                  */
    uint8_t        speed;                /* initial speed, ticks per row (1..31)    */
    uint8_t        slow;                 /* 1 = 18.2 Hz tick, 0 = 50 Hz tick        */
    const uint8_t *desc;                 /* ASCIIZ in buf, or 0                     */
    uint8_t        n_inst;               /* instruments present                     */
    uint8_t        has_inst[RAD_MAX_INST + 1];   /* [n] = 1 if instrument n exists  */
    opl_inst_t     inst[RAD_MAX_INST + 1];       /* [1..31]; [0] unused             */
    uint8_t        order_len;
    const uint8_t *order;                /* in buf                                  */
    uint16_t       pat_off[RAD_MAX_PAT]; /* offsets from file start, 0 = empty      */
    uint8_t        n_pat;                /* non-empty patterns                      */
    uint16_t       hdr_end;              /* file offset where pattern data begins   */
} rad_song_t;

/* One decoded cell. note 0 = none, 1..12 = C#..C (RAD naming), 15 = key off; inst 0 = none. */
typedef struct {
    uint8_t chan, note, oct, inst, fx, param;
} rad_cell_t;

/* Cursor over one pattern. */
typedef struct {
    const uint8_t *p, *end;
    uint8_t row;        /* row number of the current row (0..63)          */
    uint8_t last_row;   /* current row is the last one stored             */
    uint8_t last_cell;  /* all cells of the current row were consumed     */
    uint8_t err;        /* 1 = ran past the end of the file               */
} rad_cur_t;

/* ---- parsing (rad_parse.c) ---- */
uint8_t rad_probe(const uint8_t *head, uint16_t len);   /* 1 = signature and version ok */
/* LOADER: 0 = not RAD, 1 = v1.1 (playable), 2 = other version; fills the description from the first bytes (needs ~64) */
uint8_t rad_describe(const uint8_t *head, uint16_t len, uint16_t size, engine_desc_t *d);
/* Header only: validates the tables inside head[0..headlen) and fills s; size = size of the WHOLE file. */
uint8_t rad_parse_header(const uint8_t *head, uint16_t headlen, uint16_t size, rad_song_t *s);
/* Walks every pattern (through core\store.c's store_at) and checks it. */
uint8_t rad_check_patterns(rad_song_t *s);
/* Whole file in a buffer (no mapper): header + patterns. */
uint8_t rad_parse(const uint8_t *buf, uint16_t size, rad_song_t *s);

/* ---- pattern access ---- */
void    rad_cur_init (rad_cur_t *c, const rad_song_t *s, uint8_t pat);  /* pat 0..31; empty pattern = no rows */
uint8_t rad_row_next (rad_cur_t *c);                  /* 1 = new row (c->row valid), 0 = no more rows */
uint8_t rad_cell_next(rad_cur_t *c, rad_cell_t *cell);/* 1 = cell filled, 0 = row finished             */

/* Note on pitch: RAD notes 1..12 (C#..C) are played with RAD's own F-Number table in rad_play.c
 * (note 12 = the C of the next octave, in the SAME block as C#).                                  */

#endif
