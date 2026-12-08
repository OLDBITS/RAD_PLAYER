/* dosx.h - IX/IY-safe thunks (dosx.s) around the MSXgl DOS 2 handle functions: DOS corrupts IX/IY on every call and the MSXgl
 * functions do not save them, so a C caller with an IX frame would crash right after the call (measured, ajuste #10). Same signatures. */
#ifndef DOSX_H
#define DOSX_H

#include "dos.h"

u8  rd_open (const c8 *path, u8 mode);
u8  rd_close(u8 file);
u16 rd_read (u8 file, void *buffer, u16 size);
u32 rd_seek (u8 file, i32 offset, u8 mode) __CALLEE;

#endif
