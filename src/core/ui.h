/* ui.h - the PLAYER screen of RADGFX in SCREEN 7 (page 0 of the VRAM): live status fields, 9-channel VU and the instrument panel, on top of
 * the static background of RADGFX.UI. Format-agnostic: everything comes through the engine interface (engine.h). Lives in the HIGH area.
 * The SCREEN 7 mode itself (gfx_open / gfx_close) and the LOADER (page 1) are separate; main.c ties them together. */
#ifndef UI_H
#define UI_H

#include <stdint.h>
#include "engine.h"

/* A song was (re)started: draws its static fields (file name, order count, tick rate, where it lives, column titles) and resets the live state.
 * gfx_open() must have succeeded. */
void ui_song(const engine_t *e, const char *file_name);
void ui_help(void);     /* F1: toggles the help text over the instrument panel (ajuste #48) */
void ui_flags(uint8_t paused, uint8_t muted, uint8_t pmode);   /* shows / clears the SEQ|SHUF, PAUSED and MUTED notices (pmode 0 none, 1 sequential, 2 shuffle) */
void ui_open(void);     /* right after gfx_open() succeeded: forget what was drawn (the PLAYER page is the plain background) */
void ui_update(void);   /* call once per main-loop pass while the PLAYER is shown (live fields, VU, panel; bounded work) */

#endif
