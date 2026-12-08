; crt0_hi.s - .COM that RELOCATES itself to 4000h before running (targets that hook the VDP interrupt).
;
; Why: while an interrupt is serviced, MSX-DOS 2 pages the BIOS ROM into PAGE 0 (0000h-3FFFh)
; (MSX-DOS 2 System Specification 2.5 "Interrupts"). Code or data in that page is invisible to the
; interrupt routine. So everything the H.TIMI hook touches (code + data) must live at >= 4000h.
; The file layout is:  [0100h stub, 16 bytes][image linked at 4000h ...]; build.ps1 builds that file.
	.module crt0_hi
	.globl _main
	.globl s__DATA
	.globl l__INITIALIZER
	.globl s__INITIALIZED
	.globl s__INITIALIZER

	.area _HEADER (ABS)
	.org 0x0100
	ld hl,#0x0110                 ; image starts right after the 16-byte stub
	ld de,#0x4000                 ; linked address of the image
	ld bc,#(s__DATA - 0x4000)     ; image length = everything below _DATA (RAM-only areas follow it)
	ldir
	jp 0x4000

	.area _HOME
	.area _CODE
_start::
	call gsinit
	call _main
	jp 0                          ; back to the DOS (warm boot)
	.area _INITIALIZER
	.area _GSINIT
	.area _GSFINAL
	.area _DATA
	.area _INITIALIZED
	.area _BSEG
	.area _BSS
	.area _HEAP
	.area _GSINIT
gsinit::
	ld bc, #l__INITIALIZER
	ld a, b
	or a, c
	jr Z, gsinit_next
	ld de, #s__INITIALIZED
	ld hl, #s__INITIALIZER
	ldir
gsinit_next:
	.area _GSFINAL
	ret
