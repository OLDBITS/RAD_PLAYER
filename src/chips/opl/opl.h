/* opl.h - FM driver (OPL2-compatible 9 channels) for MSX: MoonSound OPL4 FM section.
 *
 * Ports (measured from C:\FTP\MSX SOURCE LIBRARY\opl4tech.txt, lines 40-50):
 *   0C4h FM bank 1 register (write) / status (read)      0C5h FM data
 *   0C6h FM bank 2 register                              0C7h FM data (mirror)
 *   07Eh wave register, 07Fh wave data
 * NOTE: the PC ports 0x388/0x389 do NOT exist on MSX.
 *
 * Only bank 1 is used for playback (OPL2 mode: 9 channels, "NEW" bit = 0).
 */
#ifndef OPL_H
#define OPL_H

#include <stdint.h>

#define OPL_CHANNELS   9

/* opl_detect() results */
#define OPL_NONE       0   /* no FM chip answered on C4h/C5h               */
#define OPL_OPL2       1   /* OPL2-compatible timers found, no wave section */
#define OPL_OPL4       2   /* OPL4 (MoonSound): wave device ID = 1          */

/* One FM instrument = 11 bytes, 2 operators + feedback/connection.
 * Field order = byte order of a RAD v1.1 instrument in the file (CARRIER FIRST),
 * validated on 7 real .RAD files (see ARQUITETURA.TXT section 4): a raw
 * memcpy of the 11 file bytes is a valid opl_inst_t. m = modulator, c = carrier.
 * (The E0 order c/m is inferred: both bytes only ever hold 0..3.)
 *   r20: AM(7) VIB(6) EG-TYP(5) KSR(4) MULT(3..0)
 *   r40: KSL(7..6) TL(5..0)               (TL: 0 = loudest, 0.75 dB/step)
 *   r60: Attack(7..4) Decay(3..0)
 *   r80: Sustain level(7..4) Release(3..0)
 *   rE0: waveform select (0..3 on OPL2)
 *   rC0: Feedback(3..1) Connection(0)  (0 = FM, 1 = additive)                */
typedef struct {
    uint8_t c20, m20;
    uint8_t c40, m40;
    uint8_t c60, m60;
    uint8_t c80, m80;
    uint8_t rC0;
    uint8_t cE0, mE0;
} opl_inst_t;

extern uint8_t  opl_muted;    /* MUTE flag: opl_mute() */
void    opl_mute(uint8_t on);  /* ajuste #48: on = silence the chip (key-off) and filter key-on writes; the engine keeps running */
void    opl_hold(uint8_t on);  /* ajuste #72: PAUSE = silence the chip (TL 63 + key-off) while the engine is stopped; 0 restores the volume */
extern uint16_t opl_writes;   /* number of opl_write() calls so far (wraps); the main loop uses its delta as a "work done" gauge */

/* ---- low level ---- */
void    opl_write (uint8_t reg, uint8_t val);   /* FM bank 1, with hardware delays */
void    opl_write2(uint8_t reg, uint8_t val);   /* FM bank 2 (OPL3/OPL4 only)      */

/* ---- chip ---- */
uint8_t opl_detect(void);   /* returns OPL_NONE / OPL_OPL2 / OPL_OPL4             */
void    opl_reset (void);   /* silences everything, enables waveform select       */

/* ---- channels (ch = 0..8) ---- */
void    opl_set_instrument(uint8_t ch, const opl_inst_t *in);
void    opl_set_volume    (uint8_t ch, uint8_t vol);            /* vol 0..64      */
void    opl_set_freq      (uint8_t ch, uint8_t block, uint16_t fnum);  /* keeps key state */
void    opl_key_on        (uint8_t ch, uint8_t block, uint16_t fnum);  /* retriggers      */
void    opl_key_off       (uint8_t ch);
void    opl_note_on       (uint8_t ch, uint8_t note, uint8_t octave);  /* note 0..11 = C..B, octave 0..7 */
uint16_t opl_fnum         (uint8_t note);                       /* F-Number at block = octave */

#endif
