; timerisr.s - entry of our H.TIMI hook (FD9Fh). Reached by "JP _isr_entry" written over the first 3 bytes
; of the hook; the ORIGINAL 5 hook bytes live in _hook_chain and are executed at the end (safe chaining).
; The BIOS interrupt routine runs with interrupts disabled; we never EI here, so no re-entry.
; Stack: the DOS gives a small page-3 stack, so we switch to our own (192 bytes, in high RAM).
	.module timerisr
	.globl _timer_isr_c
	.globl _isr_entry
	.globl _hook_chain
	.area _CODE
_isr_entry::
	push af
	push bc
	push de
	push hl
	push ix
	push iy
	exx
	push bc
	push de
	push hl
	exx
	ex af,af'
	push af
	ex af,af'
	ld (_isr_sp),sp
	ld sp,#_isr_stack_top
	call _timer_isr_c
	ld sp,(_isr_sp)
	ex af,af'
	pop af
	ex af,af'
	exx
	pop hl
	pop de
	pop bc
	exx
	pop iy
	pop ix
	pop hl
	pop de
	pop bc
	pop af
	jp _hook_chain                ; run the original hook (RET or a RST 30h far call + RET)

	.area _DATA
_isr_sp:
	.ds 2
_isr_stack:
	.ds 192
_isr_stack_top = .
_hook_chain::
	.ds 5
