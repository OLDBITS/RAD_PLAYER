/* opltest.c - OPL driver smoke test (step 2). Not the final main.c (step 5).
 * Detects the chip, resets it and plays a C-major scale on channel 0.        */
#include <stdint.h>
#include "opl.h"

/* BDOS function 9: print '$'-terminated string. sdcccall(1): HL = pointer. */
static void dos_puts(const char *s) __naked
{
    (void)s;
    __asm
        ex de,hl
        ld c,#9
        jp 5
    __endasm;
}

static void delay(uint16_t n) { while (n--) { __asm nop __endasm; } }

/* Simple bell-like patch: sine carrier, FM modulator. */
static const opl_inst_t patch = {
    0x01, 0x01,     /* c20, m20: MULT = 1                                  */
    0x00, 0x10,     /* c40, m40: carrier TL = 0, modulator TL = 16         */
    0xF0, 0xF0,     /* c60, m60: attack 15, decay 0                        */
    0x77, 0x77,     /* c80, m80: sustain level 7, release 7                */
    0x04,           /* rC0: feedback 2, FM connection                      */
    0x00, 0x00      /* cE0, mE0: sine                                      */
};

void main(void)
{
    static const uint8_t scale[8] = { 0, 2, 4, 5, 7, 9, 11, 12 };
    uint8_t chip, i, n, oct;

    chip = opl_detect();
    if (chip == OPL_NONE) { dos_puts("No FM chip found on ports C4h-C7h.\r\n$"); return; }
    dos_puts(chip == OPL_OPL4 ? "OPL4 (MoonSound) detected.\r\n$" : "OPL2-compatible chip detected.\r\n$");

    opl_reset();
    opl_set_instrument(0, &patch);
    opl_set_volume(0, 64);

    for (i = 0; i < 8; i++) {
        n = scale[i]; oct = 4;
        if (n >= 12) { n = 0; oct = 5; }
        opl_note_on(0, n, oct);
        delay(30000);
        opl_key_off(0);
        delay(8000);
    }
    opl_reset();
    dos_puts("Done.\r\n$");
}
