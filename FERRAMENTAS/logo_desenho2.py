#!/usr/bin/env python
"""logo_desenho2.py - logo "RAD" v2: letras desenhadas EM CELULAS 8x8 (56 x 7) com extrusao 3D: meia celula de SOMBRA nas bordas direita e de baixo de cada
forma (cada celula continua com so 2 cores: face + sombra). Degrade vermelho -> violeta -> azul por faixas, com colunas de transicao em XADREZ onde a celula e so face.
Saidas em CONCEPT\\: LOGO_desenho2.png (448x56), LOGO_desenho2_prev.png, LOGO_desenho2_mapa.txt/.bin."""
import os, itertools
from collections import Counter
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); CON = os.path.join(os.path.abspath(os.path.join(HERE, '..')), 'CONCEPT')
CW, CH = 56, 7; W, H = CW*8, CH*8
PAL = {0: (0, 0, 0), 11: (7, 1, 1), 14: (5, 0, 0), 10: (4, 1, 5), 8: (0, 2, 4), 9: (1, 5, 7)}
def rgb(i): return tuple(round(v*255/7) for v in PAL[i])

# letras em celulas (1 = face); largura 15 x altura 7
Rr = ['111111111111100', '110000000000011', '111111111111100', '110000111000000', '110000001110000', '110000000011100', '110000000000111']
Aa = ['001111111111100', '110000000000011', '110000000000011', '111111111111111', '110000000000011', '110000000000011', '110000000000011']
Dd = ['111111111111100', '110000000000011', '110000000000011', '110000000000011', '110000000000011', '110000000000011', '111111111111100']
F = [[0]*CW for _ in range(CH)]
for off, L in ((2, Rr), (21, Aa), (40, Dd)):
    for r, s in enumerate(L):
        for c, ch in enumerate(s):
            if ch == '1': F[r][c+off] = 1
def f(r, c): return F[r][c] if 0 <= r < CH and 0 <= c < CW else 0

def pair(c):   # (face, sombra) pela coluna
    if c <= 11: return (11, 14)
    if c <= 29: return (10, 14)
    return (9, 8)
TR = {12: (11, 10), 30: (10, 9)}      # colunas de transicao (xadrez entre as faces)

idx = [[0]*W for _ in range(H)]
for r in range(CH):
    for c in range(CW):
        if not F[r][c]: continue
        face, shade = pair(c)
        re, be, de = not f(r, c+1), not f(r+1, c), not f(r+1, c+1)
        pure = not (re or be or (de and f(r, c+1) and f(r+1, c)))
        for y in range(8):
            for x in range(8):
                px, py = c*8+x, r*8+y
                sh = (re and x >= 4) or (be and y >= 4) or (de and x >= 4 and y >= 4)
                if sh: i = shade
                elif c in TR and pure: i = TR[c][0] if (px+py) % 2 == 0 else TR[c][1]
                else: i = face
                idx[py][px] = i
canvas = Image.new('RGB', (W, H)); cp = canvas.load()
for y in range(H):
    for x in range(W): cp[x, y] = rgb(idx[y][x])
canvas.save(os.path.join(CON, 'LOGO_desenho2.png'))

def m(fn): return tuple(tuple(1 if fn(x, y) else 0 for x in range(8)) for y in range(8))
GL = {'solid': m(lambda x, y: 1), 'checker': m(lambda x, y: (x+y) % 2 == 0), 'upper': m(lambda x, y: y < 4), 'left': m(lambda x, y: x < 4),
      'UL': m(lambda x, y: x < 4 and y < 4), 'UR': m(lambda x, y: x >= 4 and y < 4), 'LL': m(lambda x, y: x < 4 and y >= 4), 'LR': m(lambda x, y: x >= 4 and y >= 4),
      'diag1': m(lambda x, y: (x < 4) == (y < 4)), 'diag2': m(lambda x, y: (x < 4) != (y < 4))}
names = list(GL); cells = []; err = 0
rec = Image.new('RGB', (W, H)); rp = rec.load()
for cy in range(CH):
    row = []
    for cx in range(CW):
        blk = [[idx[cy*8+y][cx*8+x] for x in range(8)] for y in range(8)]
        cols = list(Counter(c for r in blk for c in r))
        cand = list(itertools.permutations(cols, 2)) if len(cols) > 1 else [(cols[0], cols[0])]
        best = None
        for g in names:
            for fg, bg in cand:
                e = sum(blk[y][x] != (fg if GL[g][y][x] else bg) for y in range(8) for x in range(8))
                if best is None or e < best[0]: best = (e, g, fg, bg)
        e, g, fg, bg = best; err += e; row.append((g, fg, bg))
        for y in range(8):
            for x in range(8): rp[cx*8+x, cy*8+y] = rgb(fg if GL[g][y][x] else bg)
    cells.append(row)
used = Counter(g for r in cells for g, _, _ in r); combos = len(set(c for r in cells for c in r))
with open(os.path.join(CON, 'LOGO_desenho2_mapa.bin'), 'wb') as fo:
    for r in cells:
        for g, fg, bg in r: fo.write(bytes([names.index(g), (fg << 4) | bg]))
with open(os.path.join(CON, 'LOGO_desenho2_mapa.txt'), 'w') as fo:
    fo.write('LOGO v2: %dx%d celulas 8x8. Erro de reconstrucao: %d pixels. Glifos: %s. Combinacoes (glifo,frente,fundo): %d\n' % (CW, CH, err, dict(used), combos))
    fo.write('Indices de paleta: ' + ' '.join('%d=%s' % (k, v) for k, v in PAL.items()) + '\n')
    fo.write('Glifos: ' + ' '.join('%d=%s' % (i, n) for i, n in enumerate(names)) + '\n')
    for r in cells: fo.write(' '.join('%d%X%X' % (names.index(g), fg, bg) for g, fg, bg in r) + '\n')
rec.resize((W*2, H*2), Image.NEAREST).save(os.path.join(CON, 'LOGO_desenho2_prev.png'))
print('erro', err, 'px; glifos', dict(used), 'combinacoes', combos, 'bytes do mapa', CW*CH*2)
