; dosio.s - BDOS calls (MSX-DOS 2 / Nextor). Same code as OPL4_SAMPLER\src\hwcom.s (measured working).
	.module dosio
	.globl _d_h
	.globl _d_err
	.globl _d_p
	.globl _d_n
	.globl _dos_open
	.globl _dos_read
	.globl _dos_close
	.globl _dos_conout
	.globl _dos_defab
	.globl _dos_key
	.area _CODE

; void dos_defab(void (*f)(void)): _DEFAB (63h): DE = abort routine (0 = remove). Called on Ctrl-C, aborted
; disk error and any termination except a direct jp 0 (DOS2-FCS 3.79). f arrives in HL (sdcccall(1)).
_dos_defab:
	push ix
	push iy
	ex de,hl
	ld c,#0x63
	call 5
	pop iy
	pop ix
	ret

; u8 dos_key(void): _DIRIO (06h) with E = FFh: returns the key (A) or 0 if none. _DIRIO does NOT check
; Ctrl-C (DOS2-FCS 3.x), so polling it never aborts the program behind our back.
_dos_key:
	push ix
	push iy
	ld e,#0xFF
	ld c,#0x06
	call 5
	pop iy
	pop ix
	ret

; void dos_conout(u8 c): _CONOUT (02h); c in A (sdcccall(1))
_dos_conout:
	push ix
	push iy
	ld e,a
	ld c,#0x02
	call 5
	pop iy
	pop ix
	ret

; void dos_open(void): _OPEN (43h), ASCIIZ name at d_p, A = 1 (read only); returns d_err, d_h
_dos_open:
	push ix
	push iy
	ld de,(_d_p)
	ld a,#1
	ld c,#0x43
	call 5
	ld (_d_err),a
	ld a,b
	ld (_d_h),a
	pop iy
	pop ix
	ret

; void dos_read(void): _READ (48h): handle d_h, buffer d_p, d_n bytes; returns d_err, d_n = bytes read
_dos_read:
	push ix
	push iy
	ld a,(_d_h)
	ld b,a
	ld de,(_d_p)
	ld hl,(_d_n)
	ld c,#0x48
	call 5
	ld (_d_err),a
	ld (_d_n),hl
	pop iy
	pop ix
	ret

; void dos_close(void): _CLOSE (45h), handle d_h
_dos_close:
	push ix
	push iy
	ld a,(_d_h)
	ld b,a
	ld c,#0x45
	call 5
	pop iy
	pop ix
	ret
