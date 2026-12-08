; aborth.s - routine registered with _DEFAB (63h). Runs on Ctrl-C / abort / termination (DOS2-FCS 3.79):
; A = error code, B = secondary code, user stack active, whole TPA paged in. If it executes RET the values of
; A and B are stored as the codes for _JOIN and the program terminates. So: silence the OPL (notes would
; otherwise keep sounding after the program is gone), keep A/B, RET.
	.module aborth
	.globl _abort_entry
	.globl _opl_reset
	.globl _store_release
	.globl _gfx_close
	.globl _home_restore
	.area _CODE
_abort_entry::
	push af
	push bc
	push de
	push hl
	push ix
	push iy
	call _opl_reset
	call _store_release           ; give DOS its own page 2 back and free our mapper segments
	call _gfx_close               ; leave SCREEN 7 (no-op when it was never entered)
	call _home_restore            ; ajuste #73: back to the folder the user started from (no-op before run() saved it)
	pop iy
	pop ix
	pop hl
	pop de
	pop bc
	pop af
	ret
