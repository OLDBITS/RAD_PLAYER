/* loader.h - the LOADER screen of RADGFX (page 1 of the VRAM, concept LOADER_concept_v1, ajuste #16): browse folders and drives, pick a song.
 * Lives in the HIGH area (page 3) with ui.c. All drawing is incremental: loader_update() does ONE small operation per call (the music
 * must not wait for the screen, see ui.c), so the directory is also read one entry per call. */
#ifndef LOADER_H
#define LOADER_H

#include <stdint.h>

#define LK_NONE  0
#define LK_PLAY  1       /* a file was chosen: loader_file() is its name, relative to the CURRENT folder (the LOADER changes folder/drive itself) */
#define LK_QUIT  2       /* leave the program */
#define LK_BACK  3       /* leave the LOADER, back to the PLAYER (only offered when a song is playing) */

void        loader_init(void);               /* once, right after gfx_open(): initialises the state */
void        loader_open(uint8_t has_song);   /* (re)start: read the current folder; has_song = ESC/TAB return to the PLAYER */
uint8_t     loader_key(uint8_t k);           /* k = key code from the DOS console (0 = none); returns LK_* */
uint8_t     loader_update(void);             /* one bounded operation: read an entry, draw part of a row, a field...; 1 = it did one (call again to use a bigger budget) */
uint8_t     loader_mode(void);               /* play mode (ajuste #55): 0 none, 1 sequential, 2 shuffle - key M in the LOADER */
const char *loader_pick(const char *cur, uint8_t how);       /* song of the playlist after/before 'cur' (0 = none): how 0 next, 1 random, 2 previous */
const char *loader_file(void);               /* the chosen file name (valid after LK_PLAY) */
void        loader_has_song(uint8_t has);    /* whether ESC/TAB may return to the PLAYER (a song is playing) */
void        loader_message(const char *s);   /* a message line in the lower right panel (e.g. a load error); "" clears it */

#endif
