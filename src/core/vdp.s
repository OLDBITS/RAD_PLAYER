; vdp.s - VDP / VRAM routines for SCREEN 7 (Graphics 6), reused from the OPL4_SAMPLER project (src\hwcom.s, tested on the user's
; MSX): CHGMOD by CALSLT, register writes, command wait, RLE/raw VRAM load, palette and 6x8 glyph drawn straight into VRAM.
; Calling convention: SDCC 4.6.4 sdcccall(1) (first u8 argument in A, second in L; first u16 in HL, second u16 in DE).
; VDP access rules (V9938 Data Sheet pp.134-135, MSX Top Secret 3 ch.5.5.4): >= 8 us between data bytes = 28 cycles at 3.58 MHz:
; OUTI + JR NZ (28) or OUT + NOP + DJNZ (28) serve, OTIR (21) does NOT. Interrupts are off around every port 99h sequence.
	.module vdp
	.globl _chgmod
	.globl _vdp_reg
	.globl _vdp_wait
	.globl _vram_begin
	.globl _vram_rle
	.globl _vdp_pal
	.globl _vtext_char
	.globl _tx_addr
	.globl _tx_gl
	.globl _tx_pal
	.globl _tx_hi
	.area _CODE

; void chgmod(u8 mode): CHGMOD (005Fh) of the main ROM through CALSLT (001Ch) - the BIOS is not in the memory map under MSX-DOS
_chgmod:
	push ix
	push iy
	ld ix,#0x005F
	ld iy,(0xFCC0)
	call 0x001C
	ei
	pop iy
	pop ix
	ret

; void vdp_reg(u8 reg, u8 val)
_vdp_reg:
	di
	ld c,a
	ld a,l
	out (#0x99),a
	ld a,c
	or a,#0x80
	out (#0x99),a
	ei
	ret

; wait for the end of a VDP command (S#2 bit 0 = CE), then back to S#0
vwait:
	di
1$:	ld a,#2
	out (#0x99),a
	ld a,#0x8F
	out (#0x99),a
	in a,(#0x99)
	and a,#1
	jr z,2$
	ei
	di
	jr 1$
2$:	xor a,a
	out (#0x99),a
	ld a,#0x8F
	out (#0x99),a
	ei
	ret

; void vdp_wait(void)
_vdp_wait:
	jp vwait

; void vram_begin(void): write address 00000h (R#14 = 0, page 0)
_vram_begin:
	di
	xor a,a
	out (#0x99),a
	ld a,#0x8E
	out (#0x99),a
	xor a,a
	out (#0x99),a
	ld a,#0x40
	out (#0x99),a
	ei
	ret

; void vram_rle(u8 *p, u16 n): n bytes = n/2 pairs (count, value); dumps each value 'count' times to port 98h
_vram_rle:
	ld a,d
	or e
	ret z
	srl d
	rr e			; DE = number of pairs
1$:	ld b,(hl)
	inc hl
	ld a,(hl)
	inc hl
2$:	out (#0x98),a
	nop			; OUT (11) + NOP (4) + DJNZ (13) = 28 cycles = ~8 us between VRAM writes
	djnz 2$
	dec de
	ld c,a
	ld a,d
	or e
	ld a,c
	jr nz,1$
	ret

; void vdp_pal(u8 *p): 16 entries (R<<4|B, G) from colour 0
_vdp_pal:
	di
	xor a,a
	out (#0x99),a
	ld a,#0x90
	out (#0x99),a
	ld bc,#0x209A		; B = 32 bytes, C = port 9Ah
1$:	outi			; OUTI + JR NZ (not OTIR): 8 us between accesses
	jr nz,1$
	ei
	ret

; void vtext_char(void): draws ONE 6x8 glyph (3 bytes per line) at tx_addr (linear address of the top-left pixel, X even).
; tx_gl = the 8 lines of the glyph (bit 7 = left pixel); tx_pal[0..3] = byte for the pixel pair (bits 00,01,10,11) = (left<<4)|right.
; tx_hi = A16 of the address: 0 = page 0, 4 = page 1.
_vtext_char:
	di
	ld b,#8
1$:	ld hl,(_tx_addr)
	; 17-bit address: R#14 = A16..A14; low byte = A7..A0; high byte = 01 A13..A8 (bit 6 = write, bit 7 = 0)
	ld a,h
	rlca
	rlca
	and a,#3
	ld e,a
	ld a,(_tx_hi)
	or a,e
	out (#0x99),a
	ld a,#0x8E
	out (#0x99),a		; R#14
	ld a,l
	out (#0x99),a		; address low
	ld a,h
	and a,#0x3F
	or a,#0x40
	out (#0x99),a		; address high + write
	inc h			; next line = +256
	ld (_tx_addr),hl
	ld hl,(_tx_gl)
	ld c,(hl)		; glyph line
	inc hl
	ld (_tx_gl),hl
	ld a,c
	rlca
	rlca
	and a,#3
	ld e,a
	ld d,#0
	ld hl,#_tx_pal
	add hl,de
	ld a,(hl)
	out (#0x98),a		; byte 0 (pixels 0,1)
	ld a,c
	rrca
	rrca
	rrca
	rrca
	and a,#3
	ld e,a
	ld d,#0
	ld hl,#_tx_pal
	add hl,de
	ld a,(hl)
	out (#0x98),a		; byte 1 (pixels 2,3)
	ld a,c
	rrca
	rrca
	and a,#3
	ld e,a
	ld d,#0
	ld hl,#_tx_pal
	add hl,de
	ld a,(hl)
	out (#0x98),a		; byte 2 (pixels 4,5)
	djnz 1$
	ei
	ret


; void vdp_cmd(u8 *regs): waits for the previous command, then writes R#32..R#46 (15 bytes, auto-increment); the last one starts the command
	.globl _vdp_cmd
_vdp_cmd:
	push hl
	call vwait
	pop hl
	di
	ld a,#32
	out (#0x99),a
	ld a,#0x91		; R#17 = 32 (index with auto-increment)
	out (#0x99),a
	ld bc,#0x0F9B		; B = 15 bytes, C = port 9Bh
1$:	outi			; OUTI + JR NZ (28 cycles), not OTIR
	jr nz,1$
	ei
	ret

; void vseg(void): a VU segment, 4 pixels x 3 lines = 2 bytes per line, straight into VRAM page 0 (no read-modify-write, no VDP command).
; vs_addr = linear address of the top-left byte (y*256 + x/2, x even); vs_b1, vs_b2 = the two bytes of every line (3 pixels of colour + 1 black).
	.globl _vseg
	.globl _vs_addr
	.globl _vs_b1
	.globl _vs_b2
_vseg:
	di
	ld hl,(_vs_addr)
	ld b,#3
1$:	ld a,h
	rlca
	rlca
	and a,#3
	out (#0x99),a
	ld a,#0x8E
	out (#0x99),a		; R#14 = A16..A14
	ld a,l
	out (#0x99),a
	ld a,h
	and a,#0x3F
	or a,#0x40
	out (#0x99),a		; address + write
	inc h			; next line = +256
	nop
	nop
	nop
	ld a,(_vs_b1)
	out (#0x98),a
	ld a,(_vs_b2)
	nop
	nop			; OUT (11) + LD (13) + 2 NOP (8) = 32 cycles between the two data bytes
	out (#0x98),a
	djnz 1$
	ei
	ret

; u8 kbrow(u8 row): reads one row of the keyboard matrix (PPI port C bits 3..0 = row, port B = columns, 0 = pressed)
	.globl _kbrow
_kbrow:
	di
	ld c,a
	in a,(#0xAA)
	and a,#0xF0
	or a,c
	out (#0xAA),a
	in a,(#0xA9)
	ei
	ret
