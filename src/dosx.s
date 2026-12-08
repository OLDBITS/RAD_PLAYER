; dosx.s - IX/IY-safe thunks around the MSXgl DOS 2 handle functions (msxgl\src\dos.c).
;
; WHY: "All registers including the alternate and index registers are corrupted by all function calls"
; (MSX-DOS 2 System Specification 2.3.1). SDCC keeps its frame pointer in IX, and the MSXgl handle functions call BDOS
; without saving IX/IY, so a C caller that uses locals (IX frame) crashes right after the call (measured: the program died
; right after DOS_OpenHandle as soon as rad_load() grew enough locals to use IX). The MSXgl DOS_Call (generic) does push/pop
; IX; the handle functions do not. These thunks make them safe without changing the C interface.
;
; HOW: the thunk saves IX/IY, takes the caller's return address off the stack, pushes the address of its own "after" label
; instead (so the MSXgl function sees the stack exactly as after a normal CALL: [return][args...]), and jumps to it. At
; "after" it restores IX/IY and jumps to the saved return address through a patched JP, so A / DE / HL:DE (the return
; values) are never touched. Not reentrant (nothing calls these from an interrupt).
	.module dosx
	.globl _DOS_OpenHandle
	.globl _DOS_CloseHandle
	.globl _DOS_ReadHandle
	.globl _DOS_SeekHandle
	.globl _rd_open
	.globl _rd_close
	.globl _rd_read
	.globl _rd_seek
	.area _CODE

; u8 rd_open(const c8 *path, u8 mode)
_rd_open:
	ld	(_dx_ix),ix
	ld	(_dx_iy),iy
	pop	iy
	ld	(open_ret+1),iy
	ld	iy,#open_after
	push	iy
	jp	_DOS_OpenHandle
open_after:
	ld	ix,(_dx_ix)
	ld	iy,(_dx_iy)
open_ret:
	jp	0

; u8 rd_close(u8 file)
_rd_close:
	ld	(_dx_ix),ix
	ld	(_dx_iy),iy
	pop	iy
	ld	(close_ret+1),iy
	ld	iy,#close_after
	push	iy
	jp	_DOS_CloseHandle
close_after:
	ld	ix,(_dx_ix)
	ld	iy,(_dx_iy)
close_ret:
	jp	0

; u16 rd_read(u8 file, void *buffer, u16 size)
_rd_read:
	ld	(_dx_ix),ix
	ld	(_dx_iy),iy
	pop	iy
	ld	(read_ret+1),iy
	ld	iy,#read_after
	push	iy
	jp	_DOS_ReadHandle
read_after:
	ld	ix,(_dx_ix)
	ld	iy,(_dx_iy)
read_ret:
	jp	0

; u32 rd_seek(u8 file, i32 offset, u8 mode) __z88dk_callee
_rd_seek:
	ld	(_dx_ix),ix
	ld	(_dx_iy),iy
	pop	iy
	ld	(seek_ret+1),iy
	ld	iy,#seek_after
	push	iy
	jp	_DOS_SeekHandle
seek_after:
	ld	ix,(_dx_ix)
	ld	iy,(_dx_iy)
seek_ret:
	jp	0

	.area _DATA
_dx_ix:
	.ds 2
_dx_iy:
	.ds 2
