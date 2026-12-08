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
 * and patterns are decoded on the fly with rad_cur_t (step 4: player).
 */
#ifndef RAD_FORMAT_H
#define RAD_FORMAT_H

#include <stdint.h>
#include "opl.h"

#define RAD_VERSION      0x10
#define RAD_MAX_INST     31      /* instrument numbers 1..31                     */
#define RAD_MAX_PAT      32
#define RAD_MAX_ORDER    128
#define RAD_ROWS         64
#define RAD_CHANNELS     9
#define RAD_NOTE_OFF     15

/* ---- RAM mapper storage (see rad_load.c) ----------------------------------------------------------------------
 * The song may live in mapper segments mapped into PAGE 2 (8000h-BFFFh). Segment k holds the file bytes
 * [k*RAD_SLICE, k*RAD_SLICE + 16384): consecutive segments OVERLAP by 3 KB, so any pattern that STARTS in slice k also
 * ENDS inside segment k (a pattern is at most 64 rows x (1 + 9 cells x 4 bytes) = 2368 bytes < 3072). The pattern cursor
 * therefore never has to switch segments in the middle of a pattern. File offsets are 16 bits, so a song is at most
 * 65535 bytes = 5 slices.                                                                                          */
#define RAD_SLICE        13312u      /* stride between slices (13 KB)           */
#define RAD_SLICE_BYTES  16384u      /* bytes stored per segment                */
#define RAD_MAX_SLICES   5
#define RAD_WIN          0x8000u     /* page 2 window                           */
#define RAD_HEAD_MAX     2048u       /* header (tables) must fit in the first 2 KB, kept in the TPA buffer */

#define RAD_F_DESC       0x80
#define RAD_F_SLOW       0x40

/* result codes */
#define RAD_OK           0
#define RAD_E_OPEN       1   /* file not found / cannot open                  */
#define RAD_E_READ       2   /* DOS read error                                */
#define RAD_E_SIZE       3   /* file bigger than the buffer                   */
#define RAD_E_SIG        4   /* not "RAD by REALiTY!!"                        */
#define RAD_E_VER        5   /* version byte is not 10h                       */
#define RAD_E_TRUNC      6   /* header/tables run past the end of the file    */
#define RAD_E_INST       7   /* instrument number out of 1..31                */
#define RAD_E_ORDER      8   /* order list invalid                            */
#define RAD_E_PAT        9   /* pattern malformed / offset outside the file   */
#define RAD_E_NOMAP      10  /* file too big for the TPA buffer and no RAM mapper available */
#define RAD_E_SEGS       11  /* not enough free mapper segments (rad_seg_need / rad_seg_free) */

typedef struct {
    const uint8_t *buf;                  /* TPA buffer: the whole file (TPA mode) or just the header (mapper mode) */
    uint16_t       size;                 /* size of the whole file                  */
    uint8_t        map;                  /* 1 = patterns live in mapper segments     */
    uint8_t        nseg;                 /* mapper segments allocated               */
    uint8_t        mslot;                /* slot of the mapper they came from       */
    uint8_t        seg[RAD_MAX_SLICES];  /* segment number of each slice            */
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

/* ---- loading ---- */
/* Header only: validates the tables inside head[0..headlen) and fills s; size = size of the WHOLE file. */
uint8_t rad_parse_header(const uint8_t *head, uint16_t headlen, uint16_t size, rad_song_t *s);
/* Walks every pattern (through the mapper window when s->map) and checks it. */
uint8_t rad_check_patterns(rad_song_t *s);
/* Whole file in a buffer (no DOS, no mapper): header + patterns. */
uint8_t rad_parse(const uint8_t *buf, uint16_t size, rad_song_t *s);
/* Loads a file. want_map = 1: use the RAM mapper if there is one (needed above bufsize); 0: TPA buffer only.
 * buf (bufsize bytes) is the TPA buffer; in mapper mode only its first RAD_HEAD_MAX bytes are used.            */
uint8_t rad_load (const char *path, uint8_t *buf, uint16_t bufsize, uint8_t want_map, rad_song_t *s);
/* Frees the mapper segments and puts the ORIGINAL page-2 segment back. MUST run on every exit path (also from the
 * DOS abort routine): DOS expects its own page 2. Safe to call twice / when nothing was allocated.             */
void    rad_release(void);
extern uint8_t rad_seg_need, rad_seg_free;   /* set when rad_load returns RAD_E_SEGS */

/* ---- pattern access ---- */
void    rad_cur_init (rad_cur_t *c, const rad_song_t *s, uint8_t pat);  /* pat 0..31; empty pattern = no rows */
uint8_t rad_row_next (rad_cur_t *c);                  /* 1 = new row (c->row valid), 0 = no more rows */
uint8_t rad_cell_next(rad_cur_t *c, rad_cell_t *cell);/* 1 = cell filled, 0 = row finished             */

/* Note on pitch: RAD notes 1..12 (C#..C) are played with RAD's own F-Number table in rad_play.c
 * (note 12 = the C of the next octave, in the SAME block as C#).                                  */

#endif
