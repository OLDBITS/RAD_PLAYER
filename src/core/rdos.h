/* rdos.h (era dos.h; renomeado porque o MSXgl tem um dos.h) - minimal MSX-DOS 2 / Nextor access (same proven calls as OPL4_SAMPLER\src\hwcom.s).
 * Parameters/results go through globals (cheap on Z80, no stack frame):
 *   dos_open : d_p = ASCIIZ name           -> d_err, d_h   (_OPEN  43h, read-only)
 *   dos_read : d_h, d_p = buffer, d_n = n  -> d_err, d_n   (_READ  48h, d_n = bytes read)
 *   dos_close: d_h                                         (_CLOSE 45h)
 *   dos_conout: A = char                                   (_CONOUT 02h)
 * IX and IY are preserved (SDCC keeps its frame pointer in IX).                          */
#ifndef DOS_H
#define DOS_H

#include <stdint.h>

extern uint8_t  d_h, d_err;
extern void    *d_p;
extern uint16_t d_n;

void dos_open(void);
void dos_read(void);
void dos_close(void);
void dos_conout(uint8_t c);
void dos_defab(void (*f)(void));   /* _DEFAB 63h: abort routine (Ctrl-C etc.); 0 removes it */
uint8_t dos_key(void);             /* _DIRIO 06h: key or 0 (NOT used by the main loop since ajuste #69: it checks Ctrl-C) */

#endif
