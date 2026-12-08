/* gfx.c - SCREEN 7 layer (see gfx.h). Loading follows OPL4_SAMPLER (sampler.c ui_load): CHGMOD(7) by the BIOS, sprites off, 212 lines,
 * palette from the file, screen OFF while the RLE stream goes into VRAM in 1 KB chunks, screen back ON. The file size is asked FIRST
 * (seek to the end): with DOS_USE_VALIDATOR the MSXgl DOS_ReadHandle loses the count at end of file (ARQUITETURA.TXT / ajuste #10). */
#include <stdint.h>
#include "gfx.h"
#include "dos.h"
#include "font6.h"

/* BIOS system variables */
volatile __at(0xFCAF) u8 scrmod;        /* SCRMOD: current screen mode */
volatile __at(0xF3E9) u8 forclr;
volatile __at(0xF3EA) u8 bakclr;
volatile __at(0xF3EB) u8 bdrclr;
volatile __at(0xF3E0) u8 rg1sav;
volatile __at(0xFFE7) u8 rg8sav;
volatile __at(0xFFE8) u8 rg9sav;

/* gfx.s */
void chgmod(u8 mode);
void vdp_reg(u8 reg, u8 val);
void vdp_wait(void);
void vram_begin(void);
void vram_rle(const u8 *p, u16 n);
void vdp_pal(const u8 *p);
void vtext_char(void);
void vdp_cmd(const u8 *regs);
void vseg(void);
u8  kbrow(u8 row);
u16 vs_addr;                           /* used by vseg */
u8 vs_b1, vs_b2;
u16 tx_addr;                            /* used by vtext_char */
const u8 *tx_gl;
u8 tx_pal[4];
u8 tx_hi;                               /* A16 of the text address: 0 = page 0 */

/* IX/IY-safe thunks (dosx.s), same as in store.c */
u8  rd_open (const c8 *path, u8 mode);
u8  rd_close(u8 file);
u16 rd_read (u8 file, void *buffer, u16 size);
u32 rd_seek (u8 file, i32 offset, u8 mode) __CALLEE;

#define CHUNK 256                       /* read block (even): the sampler uses 1 KB, but here every byte counts: data must stay below 8000h
                                         * (1 KB made the build overflow by 866 bytes); 18 KB of RLE = ~71 reads, well under a second */
uint8_t gfx_active;
uint8_t gfx_pg;                         /* page that gfx_text / gfx_fill draw into: 0 = PLAYER, 1 = LOADER (the shown page is separate: gfx_show) */
static u8 oldmode, oldfor, oldbak, oldbdr;
static u8 uibuf[CHUNK];
static u8 pal[32];
/* MSX2 default palette, put back on exit (text modes use it) */
static const u8 pal_msx2[32] = { 0x00,0x00, 0x00,0x00, 0x11,0x06, 0x33,0x07, 0x17,0x01, 0x27,0x03, 0x51,0x01, 0x27,0x06,
                                 0x71,0x01, 0x73,0x03, 0x61,0x06, 0x64,0x06, 0x11,0x04, 0x65,0x02, 0x55,0x05, 0x77,0x07 };

uint8_t gfx_open(const char *path)
{
    u8 h, i;
    u32 size32;
    u16 rem, n;

    h = rd_open((const c8 *)path, O_RDONLY);
    if (h == HANDLE_INVALID) return GFX_E_NOFILE;
    size32 = rd_seek(h, 0, SEEK_END);
    if (size32 < 38UL || size32 > 0xFFFFUL) { rd_close(h); return GFX_E_BAD; }
    rd_seek(h, 0, SEEK_SET);
    if (rd_read(h, uibuf, 36) != 36 || uibuf[0] != 'R' || uibuf[1] != 'U' || uibuf[2] != 'I' || uibuf[3] != '1') { rd_close(h); return GFX_E_BAD; }
    for (i = 0; i < 32; i++) pal[i] = uibuf[4 + i];
    rem = (u16)size32 - 36;

    oldmode = scrmod; oldfor = forclr; oldbak = bakclr; oldbdr = bdrclr;
    bakclr = 0; bdrclr = 0; forclr = 15;                    /* black backdrop and border before CHGMOD */
    tx_hi = 0; gfx_pg = 0;
    chgmod(7);
    gfx_active = 1;
    vdp_reg(8, (u8)(rg8sav | 0x02));                        /* no sprites */
    rg9sav |= 0x80; vdp_reg(9, rg9sav);                     /* 212 lines */
    vdp_pal(pal);
    rg1sav &= (u8)~0x40; vdp_reg(1, rg1sav);                /* screen off while loading */
    vram_begin();
    while (rem) {
        n = (rem > CHUNK) ? CHUNK : rem;
        if (rd_read(h, uibuf, n) != n) break;
        vram_rle(uibuf, (u16)(n & 0xFFFE));
        rem -= n;
    }
    rd_close(h);
    vdp_wait();
    rg1sav |= 0x40; vdp_reg(1, rg1sav);                     /* screen on */
    if (rem) { gfx_close(); return GFX_E_BAD; }
    return GFX_OK;
}

void gfx_close(void)
{
    if (!gfx_active) return;
    gfx_active = 0;
    vdp_wait();
    bakclr = oldbak; forclr = oldfor; bdrclr = oldbdr;      /* the text screen comes back with its own colours */
    chgmod(oldmode);
    vdp_pal(pal_msx2);
}

void gfx_text(uint16_t x, uint8_t y, const char *s, uint8_t fg, uint8_t bg)
{
    u8 c;
    vdp_wait();                                             /* no CPU access to the VRAM while a VDP command runs */
    tx_pal[0] = (u8)((bg << 4) | bg); tx_pal[1] = (u8)((bg << 4) | fg); tx_pal[2] = (u8)((fg << 4) | bg); tx_pal[3] = (u8)((fg << 4) | fg);
    tx_hi = gfx_pg ? 4 : 0;                                 /* A16 of the VRAM address: page 1 = 10000h */
    while (*s) {
        c = (u8)*s++;
        if (c < 32 || c > 126) c = '?';
        tx_gl = font6[c - 32]; tx_addr = (u16)(((u16)y << 8) | (u16)(x >> 1));
        vtext_char();
        x += 6;
    }
}

void gfx_fill(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t col)
{
    static u8 cmd[15];                                      /* HMMV: R#32..R#46 */
    cmd[0] = 0; cmd[1] = 0; cmd[2] = 0; cmd[3] = 0;         /* SX, SY (unused) */
    cmd[4] = (u8)x; cmd[5] = (u8)(x >> 8); cmd[6] = y; cmd[7] = gfx_pg;   /* DX, DY (DY bit 8 = page 1) */
    cmd[8] = (u8)w; cmd[9] = (u8)(w >> 8); cmd[10] = h; cmd[11] = 0;   /* NX, NY */
    cmd[12] = (u8)((col << 4) | col); cmd[13] = 0; cmd[14] = 0xC0;     /* colour, ARG, HMMV */
    vdp_cmd(cmd);
}

void gfx_vseg(uint16_t x, uint8_t y, uint8_t col)
{
    vdp_wait();
    vs_addr = (u16)(((u16)y << 8) | (u16)(x >> 1));
    vs_b1 = (u8)((col << 4) | col); vs_b2 = (u8)(col << 4);
    vseg();
}

uint8_t gfx_keyrow(uint8_t row) { return kbrow(row); }

void gfx_show(uint8_t page) { vdp_reg(2, page ? 0x3F : 0x1F); }       /* R#2: name table = page 0 (1Fh) or page 1 (3Fh) in Graphics 6 */