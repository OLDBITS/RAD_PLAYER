/* opl.c - FM driver for MSX (MoonSound OPL4, FM bank 1 in OPL2 mode).
 *
 * Z80 timing note: an IN instruction takes ~11 T-states (+1 wait state on MSX I/O),
 * i.e. ~3.35 us at 3.579 MHz. The OPL2 datasheet asks for >= 3.3 us after the
 * address write and >= 23 us after the data write. The "6 / 35 reads" in the PC
 * guidelines assume ~1 us ISA reads; on a Z80 the same TIMES need 1 and 8 reads.
 * Override with -DOPL_RD_ADDR=n -DOPL_RD_DATA=n (e.g. on a turbo R in R800 mode).
 * (The OPL4 FM section itself needs no BUSY wait: opl4tech.txt / hwcom.s of OPL4_SAMPLER.)
 */
#include <stdint.h>
#include "opl.h"

__sfr __at (0xC4) io_fm1_reg;   /* write: register select;  read: status          */
__sfr __at (0xC5) io_fm1_dat;
__sfr __at (0xC6) io_fm2_reg;
__sfr __at (0xC7) io_fm2_dat;
__sfr __at (0x7E) io_w_reg;
__sfr __at (0x7F) io_w_dat;

#ifndef OPL_RD_ADDR
#define OPL_RD_ADDR 1
#endif
#ifndef OPL_RD_DATA
#define OPL_RD_DATA 8
#endif

/* FM sample rate (Fs). Pitch: f = fnum * Fs / 2^(20 - block).
 * MEASURED in openMSX (CIEL_Expert-Turbo + moonsound), recording the OPLTEST scale and
 * analysing the WAV: the OPL4 FM section plays at 49716 Hz (same as an OPL3), NOT 44100 Hz
 * (the 44100 Hz is the PCM/wave section). All 8 notes came out x1.123 vs the 44100 table,
 * i.e. x49716/44100. Build with -DOPL_FS=44100 only for experiments.                      */
#ifndef OPL_FS
#define OPL_FS 49716
#endif

/* F-Number for the 12 notes C..B at block 4 (C4 = 261.63 Hz, A4 = 440 Hz):
 *   fnum = round(f * 2^(20-4) / Fs)    (Fs = 44100 / 49716)
 * The same value is used with block = octave, because each block doubles the
 * frequency. All values are < 1024 (10-bit F-Number): highest B = 651 (49716 Hz)
 * or 734 (44100 Hz). Default = 49716 Hz (measured, see OPL_FS above).             */
#if OPL_FS == 44100
static const uint16_t fnum_tab[12] = { 389, 412, 436, 462, 490, 519, 550, 583, 617, 654, 693, 734 };
#else
static const uint16_t fnum_tab[12] = { 345, 365, 387, 410, 435, 460, 488, 517, 547, 580, 615, 651 };
#endif

/* Operator offsets inside each register group. Modulator = table value,
 * carrier = value + 3. Channels 0..8 -> registers 0x20+off, 0x40+off, ...      */
static const uint8_t op_off[OPL_CHANNELS] = { 0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12 };

/* OPL registers are write-only: keep shadow copies. */
static uint8_t s_b0 [OPL_CHANNELS];   /* 0xB0+ch: Key-On(5) Block(4..2) FnumHi(1..0) */
static uint8_t s_m40[OPL_CHANNELS];   /* modulator 0x40 value at full volume          */
static uint8_t s_c40[OPL_CHANNELS];   /* carrier   0x40 value at full volume          */
static uint8_t s_con[OPL_CHANNELS];   /* connection bit (0xC0 bit 0)                  */
static uint8_t s_vol[OPL_CHANNELS];   /* current volume 0..64                         */

/* Dummy IN reads of the status port = hardware delay (see header comment). */
static void rd_delay(uint8_t n)
{
    do { (void)io_fm1_reg; } while (--n);
}

uint16_t opl_writes;            /* running count of FM writes: lets the UI measure how busy the engine was */
uint8_t  opl_muted;             /* 1 = MUTE (ajuste #48): the key-on bit of registers B0h-B8h is filtered out, the music keeps running */
static uint8_t opl_held;        /* 1 = PAUSE (ajuste #72): the engine stops, the chip is silent (same TL 63 as MUTE); opl_hold(0) on resume */

void opl_write(uint8_t reg, uint8_t val)
{
    opl_writes++;
    if (opl_muted && reg >= 0xB0 && reg <= 0xB8) val &= 0xDF;           /* key-on forced to 0 while muted */
    io_fm1_reg = reg;
    rd_delay(OPL_RD_ADDR);
    io_fm1_dat = val;
    rd_delay(OPL_RD_DATA);
}

void opl_write2(uint8_t reg, uint8_t val)
{
    io_fm2_reg = reg;
    rd_delay(OPL_RD_ADDR);
    io_fm2_dat = val;
    rd_delay(OPL_RD_DATA);
}

/* ---------------------------------------------------------------- detection */
#ifdef USE_MSXGL
/* MSXgl audio/opl4.c: OPL4_Detect() = FM port connected (read != FFh) + NEW|NEW2 set + wave register 02h ID bits == OPL4.
 * It does NOT start an FM timer, so the IRQ-on-/INT hazard of the classic timer test does not exist. */
#include "audio/opl4.h"
uint8_t opl_detect(void)
{
    if (!OPL4_Detect()) return OPL_NONE;
    opl_write2(0x05, 0x00);                    /* OPL4_Detect left NEW|NEW2 on: back to OPL2-compatible mode (9 channels) */
    return OPL_OPL4;
}
#else
uint8_t opl_detect(void)
{
    uint8_t st1, st2, id;
    uint8_t i;

    /* Classic timer test: reset timers, read status (bits 7..5 must be 0),
     * start Timer 1 (80 us/tick, value 0xFF = 1 tick), wait, status must be 0xC0 (IRQ+T1).
     * MSX: the OPL4 IRQ line reaches the MSX /INT. An unacknowledged Timer-1 flag keeps /INT
     * asserted and the BIOS ISR (which knows nothing about it) re-enters forever (measured in
     * openMSX: program froze right after reg 04h = 21h). So: DI around the test and always
     * finish with reg 04h = 80h (IRQ reset) BEFORE the EI.                                    */
    __asm di __endasm;
    opl_write(0x04, 0x60);          /* mask timers, reset flags */
    opl_write(0x04, 0x80);          /* IRQ reset                */
    st1 = io_fm1_reg & 0xE0;
    opl_write(0x02, 0xFF);          /* Timer 1 preset: overflow after 1 tick */
    opl_write(0x04, 0x21);          /* start Timer 1            */
    for (i = 0; i < 100; i++) (void)io_fm1_reg;   /* ~300 us >> 80 us */
    st2 = io_fm1_reg & 0xE0;
    opl_write(0x04, 0x60);          /* stop + mask both timers  */
    opl_write(0x04, 0x80);          /* clear IRQ flag -> /INT released */
    __asm ei __endasm;              /* DOS programs run with interrupts enabled */

    if (st1 != 0x00 || st2 != 0xC0) return OPL_NONE;

    /* OPL4: set NEW2 (bits 0 and 1 of FM bank 2 reg 5) to open the wave registers,
     * then wave register 02h bits 7..5 = Device ID (1 = OPL4; opl4tech.txt line 320+).
     * Absent hardware floats the bus (0xFF -> 7), so it is not mistaken for 1.        */
    opl_write2(0x05, 0x03);
    io_w_reg = 0x02;
    rd_delay(OPL_RD_ADDR);
    id = io_w_dat >> 5;
    opl_write2(0x05, 0x00);         /* back to OPL2-compatible mode */

    return (id == 1) ? OPL_OPL4 : OPL_OPL2;
}
#endif /* USE_MSXGL */

/* -------------------------------------------------------------------- reset */
static void silence_bank(uint8_t bank2)
{
    uint8_t r;
    for (r = 0x40; r <= 0x55; r++) { if (bank2) opl_write2(r, 0x3F); else opl_write(r, 0x3F); } /* TL = max attenuation */
    for (r = 0xB0; r <= 0xB8; r++) { if (bank2) opl_write2(r, 0x00); else opl_write(r, 0x00); } /* Key-On = 0 */
}

void opl_reset(void)
{
    uint8_t r;

    opl_write2(0x05, 0x00);         /* OPL2-compatible mode (NEW = 0, NEW2 = 0) */
    silence_bank(0);
    for (r = 0x20; r <= 0x35; r++) opl_write(r, 0x00);   /* AM/VIB/EG/KSR/MULT */
    for (r = 0x60; r <= 0x95; r++) opl_write(r, 0x00);   /* AR/DR, SL/RR       */
    for (r = 0xA0; r <= 0xA8; r++) opl_write(r, 0x00);   /* F-Number low       */
    for (r = 0xC0; r <= 0xC8; r++) opl_write(r, 0x00);   /* FB/CNT             */
    for (r = 0xE0; r <= 0xF5; r++) opl_write(r, 0x00);   /* waveform           */
    opl_write(0x08, 0x00);          /* CSM / note-select off                    */
    opl_write(0xBD, 0x00);          /* tremolo/vibrato depth, rhythm mode off   */
    opl_write(0x01, 0x20);          /* WSE = 1: enable waveform select (rE0)    */

    for (r = 0; r < OPL_CHANNELS; r++) {
        s_b0[r] = 0; s_m40[r] = 0x3F; s_c40[r] = 0x3F; s_con[r] = 0; s_vol[r] = 64;
    }
}

/* ------------------------------------------------------------------ channel */
/* TL scaling: vol 0..64 (RAD range). tl = 63 - (63 - base) * vol / 64.
 * vol = 64 keeps the instrument's own level, vol = 0 gives TL 63 (-47 dB).      */
static uint8_t scale_tl(uint8_t reg40, uint8_t vol)
{
    uint8_t base = reg40 & 0x3F;
    uint16_t att = (uint16_t)(63 - base) * vol;
    return (uint8_t)((reg40 & 0xC0) | (63 - (uint8_t)(att >> 6)));
}

static void apply_volume(uint8_t ch)
{
    uint8_t off = op_off[ch];
    uint8_t v = s_vol[ch];
    if (opl_muted || opl_held) {                              /* ajuste #71/#72: MUTE or PAUSE = TL 63 on both operators (key-off alone does not silence: RR 0 holds the level) */
        opl_write(0x43 + off, (uint8_t)((s_c40[ch] & 0xC0) | 63));
        opl_write(0x40 + off, (uint8_t)((s_m40[ch] & 0xC0) | 63));
        return;
    }
    opl_write(0x43 + off, scale_tl(s_c40[ch], v));            /* carrier always */
    /* additive connection: both operators are audible, scale the modulator too */
    opl_write(0x40 + off, s_con[ch] ? scale_tl(s_m40[ch], v) : s_m40[ch]);
}

void opl_set_instrument(uint8_t ch, const opl_inst_t *in)
{
    uint8_t off;
    if (ch >= OPL_CHANNELS) return;
    off = op_off[ch];

    opl_write(0x20 + off,     in->m20);   opl_write(0x23 + off, in->c20);
    opl_write(0x60 + off,     in->m60);   opl_write(0x63 + off, in->c60);
    opl_write(0x80 + off,     in->m80);   opl_write(0x83 + off, in->c80);
    opl_write(0xE0 + off,     in->mE0);   opl_write(0xE3 + off, in->cE0);
    opl_write(0xC0 + ch,      in->rC0);   /* OPL2 mode: bits 5..4 (pan) are ignored */

    s_m40[ch] = in->m40;
    s_c40[ch] = in->c40;
    s_con[ch] = in->rC0 & 1;
    apply_volume(ch);                     /* writes both 0x40 registers */
}

void opl_set_volume(uint8_t ch, uint8_t vol)
{
    if (ch >= OPL_CHANNELS) return;
    s_vol[ch] = (vol > 64) ? 64 : vol;
    apply_volume(ch);
}

/* Updates pitch; leaves Key-On as it is (portamento / vibrato). */
void opl_set_freq(uint8_t ch, uint8_t block, uint16_t fnum)
{
    if (ch >= OPL_CHANNELS) return;
    opl_write(0xA0 + ch, (uint8_t)fnum);                                   /* F-Number bits 7..0 */
    s_b0[ch] = (uint8_t)((s_b0[ch] & 0x20) | ((block & 7) << 2) | ((fnum >> 8) & 3));
    opl_write(0xB0 + ch, s_b0[ch]);                                        /* Key|Block|Fnum 9..8 */
}

/* Retrigger: clear Key-On first so the ADSR envelope restarts cleanly. */
void opl_key_on(uint8_t ch, uint8_t block, uint16_t fnum)
{
    if (ch >= OPL_CHANNELS) return;
    if (s_b0[ch] & 0x20) {
        s_b0[ch] &= (uint8_t)~0x20;
        opl_write(0xB0 + ch, s_b0[ch]);
    }
    opl_write(0xA0 + ch, (uint8_t)fnum);
    s_b0[ch] = (uint8_t)(0x20 | ((block & 7) << 2) | ((fnum >> 8) & 3));
    opl_write(0xB0 + ch, s_b0[ch]);
}

void opl_mute(uint8_t on)                     /* MUTE on/off: key-off + TL 63 on every channel (ajuste #71); off restores the volume */
{
    uint8_t c;
    opl_muted = on;
    for (c = 0; c < OPL_CHANNELS; c++) {
        if (on) opl_key_off(c);
        apply_volume(c);
    }
}

void opl_hold(uint8_t on)                     /* PAUSE on/off (ajuste #72): same silence as MUTE; the engine decides when it runs */
{
    uint8_t c;
    opl_held = on;
    for (c = 0; c < OPL_CHANNELS; c++) {
        if (on) opl_key_off(c);
        apply_volume(c);
    }
}

void opl_key_off(uint8_t ch)
{
    if (ch >= OPL_CHANNELS) return;
    s_b0[ch] &= (uint8_t)~0x20;
    opl_write(0xB0 + ch, s_b0[ch]);
}

uint16_t opl_fnum(uint8_t note)
{
    return fnum_tab[note % 12];
}

void opl_note_on(uint8_t ch, uint8_t note, uint8_t octave)
{
    /* RAD note 12 ("C") of octave 7 maps to octave 8, which has no block (blocks are 0..7).
     * C8 = block 7 with the C F-Number doubled (2 x 345 = 690 < 1024), same pitch.        */
    if (octave > 7) { opl_key_on(ch, 7, (uint16_t)(fnum_tab[note % 12] * 2)); return; }
    opl_key_on(ch, octave, fnum_tab[note % 12]);
}
