; uivram.s - write a run of bytes straight to VRAM (text screen), no BIOS, no BDOS.
; Rules taken from OPL4_SAMPLER\src\hwcom.s (vram_begin / vram_raw) and MSX Top Secret 3 ch.5.5.4:
;  - R#14 is set explicitly (VRAM address bits A16..A14 = 0);
;  - interrupts are OFF while the VDP address is half-written: the BIOS interrupt reads the status register,
;    which resets the VDP's first/second-byte latch and would corrupt the address;
;  - >= 8 us between VRAM accesses: OUTI + JR NZ = 28 T-states at 3.58 MHz (OTIR = 21 would be too fast).
; Parameters travel in globals (cheap on the Z80): vw_addr (14-bit VRAM address), vw_src (bytes), vw_n (1..255).
	.module uivram
	.globl _vw_addr
	.globl _vw_src
	.globl _vw_n
	.globl _vram_put
	.area _CODE

_vram_put:
	ld a,(_vw_n)
	or a,a
	ret z
	ld b,a
	ld hl,(_vw_src)
	push ix
	push iy
	di
	xor a,a
	out (#0x99),a
	ld a,#0x8E                    ; R#14 = 0
	out (#0x99),a
	ld a,(_vw_addr)
	out (#0x99),a                 ; address bits 7..0
	ld a,(_vw_addr+1)
	and a,#0x3F
	or a,#0x40                    ; bit 6 = write
	out (#0x99),a                 ; address bits 13..8
	ld c,#0x98
1$:	outi
	jr nz,1$
	ei
	pop iy
	pop ix
	ret

	.area _DATA
_vw_addr:
	.ds 2
_vw_src:
	.ds 2
_vw_n:
	.ds 1
