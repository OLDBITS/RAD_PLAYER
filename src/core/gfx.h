/* gfx.h - SCREEN 7 (Graphics 6: 512x212, 16 of 512 colours) layer of RADGFX: enter/leave the mode, load the static background
 * (RADGFX.UI) into VRAM, draw 6x8 text straight into VRAM (no VDP commands, see vdp.s for the timing rules).
 *
 * RADGFX.UI is looked up in the CURRENT directory, like the OPL4_SAMPLER files (assumption of ajuste #31). The mode is entered through
 * the BIOS (CHGMOD); gfx_close() puts the original screen mode and the MSX2 default palette back. gfx_close() is also called by the DOS abort
 * routine (aborth.s), so it must be safe when the mode was never entered: gfx_active is set to 0 by main() at start-up.
 */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#define GFX_OK        0
#define GFX_E_NOFILE  1      /* RADGFX.UI not found (the text mode is untouched)  */
#define GFX_E_BAD     2      /* not a RADGFX.UI of this version                    */

extern uint8_t gfx_active;   /* 1 = SCREEN 7 entered by gfx_open() and not left yet */
extern uint8_t gfx_pg;       /* page gfx_text / gfx_fill draw into (0 = PLAYER, 1 = LOADER); the shown page is set by gfx_show() */
void    gfx_show(uint8_t page);  /* shows page 0 or 1 (one register write: no reload) */

uint8_t gfx_open(const char *ui_path);   /* GFX_OK, or an error code with the text mode untouched */
void    gfx_close(void);                 /* leaves SCREEN 7 (no-op when not active)               */
/* x must be EVEN (2 pixels per VRAM byte); one glyph = 6 pixels wide, 8 high; fg/bg = palette indexes */
void    gfx_text(uint16_t x, uint8_t y, const char *s, uint8_t fg, uint8_t bg);
/* filled rectangle by the VDP (HMMV, page 0): x and w EVEN (2 pixels per byte); returns at once, the next gfx_* call waits for the command */
void    gfx_fill(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t col);
/* VU segment (4 x 3 pixels, 3 of colour + 1 black) with the left edge at x (EVEN) and the top at y, written straight into VRAM */
void    gfx_vseg(uint16_t x, uint8_t y, uint8_t col);
/* one row of the keyboard matrix (bit = 0: key pressed) */
uint8_t gfx_keyrow(uint8_t row);

#endif

