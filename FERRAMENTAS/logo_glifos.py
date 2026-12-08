#!/usr/bin/env python
"""logo_glifos.py - converte CONCEPT\\LOGO.png em MAPA DE CELULAS 8x8 (glifo + cor de frente/fundo) para o visor do RADGFX.
Uso: python logo_glifos.py [NCORES]   (padrao 8)
Saidas (em CONCEPT\\): LOGO_mapa.txt (mapa legivel + glifos + paleta), LOGO_mapa.bin (56x7 x 2 bytes: glifo, frente<<4|fundo), LOGO_prev.png (original x reconstruido).
Metodo: fundo cinza -> preto; recorte do conteudo; reamostra para 448x56; quantiza em NCORES cores; cada celula 8x8 escolhe (glifo, frente, fundo) de erro minimo."""
import os, sys, itertools
from collections import Counter
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); PROJ = os.path.abspath(os.path.join(HERE, '..')); CON = os.path.join(PROJ, 'CONCEPT')
NC = int(sys.argv[1]) if len(sys.argv) > 1 else 8
CW, CH = 56, 7

im = Image.open(os.path.join(CON, 'LOGO.png')).convert('RGB'); px = im.load()
for y in range(im.height):
    for x in range(im.width):
        r, g, b = px[x, y]
        if r == g == b and r >= 150: px[x, y] = (0, 0, 0)
im = im.crop((18, 12, 854, 117)).resize((CW*8, CH*8), Image.BOX)
q = im.quantize(NC, method=Image.MEDIANCUT, dither=Image.NONE)
pal = q.getpalette()[:NC*3]; pal = [tuple(pal[i*3:i*3+3]) for i in range(NC)]
qp = q.load()

def mask(f): return tuple(tuple(1 if f(x, y) else 0 for x in range(8)) for y in range(8))
GLYPHS = {
    'solid':   mask(lambda x, y: 1),
    'light25': mask(lambda x, y: x % 2 == 0 and y % 2 == 0),
    'checker': mask(lambda x, y: (x + y) % 2 == 0),
    'upper':   mask(lambda x, y: y < 4),
    'left':    mask(lambda x, y: x < 4),
    'hlines':  mask(lambda x, y: y % 2 == 0),
    'vlines':  mask(lambda x, y: x % 2 == 0),
}
names = list(GLYPHS)

cells = []; err_total = 0
recon = Image.new('RGB', (CW*8, CH*8))
rp = recon.load()
for cy in range(CH):
    row = []
    for cx in range(CW):
        blk = [[qp[cx*8+x, cy*8+y] for x in range(8)] for y in range(8)]
        cnt = Counter(c for r in blk for c in r)
        top = [c for c, _ in cnt.most_common(4)]
        best = None
        for g in names:
            m = GLYPHS[g]
            for fg, bg in itertools.permutations(top if len(top) > 1 else top * 2, 2):
                e = sum((blk[y][x] != (fg if m[y][x] else bg)) for y in range(8) for x in range(8))
                if best is None or e < best[0]: best = (e, g, fg, bg)
        e, g, fg, bg = best; err_total += e; row.append((g, fg, bg))
        m = GLYPHS[g]
        for y in range(8):
            for x in range(8): rp[cx*8+x, cy*8+y] = pal[fg if m[y][x] else bg]
    cells.append(row)

used = Counter(g for r in cells for g, _, _ in r)
pairs = Counter((g, f, b) for r in cells for g, f, b in r)
tot = CW*CH*64
with open(os.path.join(CON, 'LOGO_mapa.bin'), 'wb') as f:
    for r in cells:
        for g, fg, bg in r: f.write(bytes([names.index(g), (fg << 4) | bg]))
with open(os.path.join(CON, 'LOGO_mapa.txt'), 'w') as f:
    f.write('LOGO %dx%d celulas 8x8, %d cores. Erro: %d de %d pixels (%.1f%%)\n' % (CW, CH, NC, err_total, tot, 100.0*err_total/tot))
    f.write('Glifos usados: ' + ', '.join('%s=%d' % (k, v) for k, v in used.most_common()) + '\n')
    f.write('Paleta (RGB 0-255 -> 3 bits): ' + ' '.join('%d:%s' % (i, tuple(round(c*7/255) for c in p)) for i, p in enumerate(pal)) + '\n')
    for r in cells: f.write(' '.join('%d%X%X' % (names.index(g), fg, bg) for g, fg, bg in r) + '\n')
prev = Image.new('RGB', (CW*8*2, CH*8*2*2+4), (40, 40, 40))
prev.paste(im.resize((CW*8*2, CH*8*2), Image.NEAREST), (0, 0)); prev.paste(recon.resize((CW*8*2, CH*8*2), Image.NEAREST), (0, CH*8*2+4))
prev.save(os.path.join(CON, 'LOGO_prev.png'))
print('cores', NC, 'erro %.1f%%' % (100.0*err_total/tot), 'glifos', dict(used), 'combinacoes (glifo,frente,fundo) distintas:', len(pairs))
