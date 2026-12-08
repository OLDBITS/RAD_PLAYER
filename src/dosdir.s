; dosdir.s - MSX-DOS 2 / Nextor directory calls for the LOADER, from the OPL4_SAMPLER project (src\hwcom.s, tested on the user's MSX).
; Every call goes through BDOS (CALL 0005h) and the DOS corrupts IX/IY, so each thunk saves them (same reason as dosx.s).
; Arguments travel in globals (like the sampler): dd_p = pointer (ASCIIZ / buffer), dd_n = byte argument, dd_err = result of the last call (0 = ok).
	.module dosdir
	.globl _dd_first
	.globl _dd_next
	.globl _dd_chdir
	.globl _dd_getcd
	.globl _dd_seld
	.globl _dd_curdrv
	.globl _dd_p
	.globl _dd_n
	.globl _dd_err
	.globl _fib
	.area _CODE

; void dd_first(void): _FFIRST (40h): DE = dd_p (ASCIIZ file spec), B = dd_n (search attributes: 10h = also directories), IX = fib (64 bytes)
_dd_first:
	push ix
	push iy
	ld de,(_dd_p)
	ld a,(_dd_n)
	ld b,a
	ld ix,#_fib
	ld c,#0x40
	call 5
	ld (_dd_err),a
	pop iy
	pop ix
	ret

; void dd_next(void): _FNEXT (41h): IX = fib; dd_err = 0 when another entry was found
_dd_next:
	push ix
	push iy
	ld ix,#_fib
	ld c,#0x41
	call 5
	ld (_dd_err),a
	pop iy
	pop ix
	ret

; void dd_chdir(void): _CHDIR (5Ah): ASCIIZ folder in dd_p
_dd_chdir:
	push ix
	push iy
	ld de,(_dd_p)
	ld c,#0x5A
	call 5
	ld (_dd_err),a
	pop iy
	pop ix
	ret

; void dd_getcd(void): _GETCD (59h): current folder of the current drive (B = 0) into the 64-byte buffer dd_p (no drive letter, no leading backslash)
_dd_getcd:
	push ix
	push iy
	ld de,(_dd_p)
	ld b,#0
	ld c,#0x59
	call 5
	ld (_dd_err),a
	pop iy
	pop ix
	ret

; void dd_seld(u8 drive): _SELDSK (0Eh): E = drive (0 = A)
_dd_seld:
	push ix
	push iy
	ld e,a
	ld c,#0x0E
	call 5
	pop iy
	pop ix
	ret

; u8 dd_curdrv(void): _CURDRV (19h): current drive (0 = A) in A
_dd_curdrv:
	push ix
	push iy
	ld c,#0x19
	call 5
	pop iy
	pop ix
	ret
