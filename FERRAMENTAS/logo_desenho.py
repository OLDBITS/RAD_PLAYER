#!/usr/bin/env python
"""logo_desenho.py - desenha o logo "RAD" do RADGFX a mao (formas por retangulos em quadrantes de 4 px) e o converte em MAPA DE CELULAS 8x8
(56 x 7 celulas: glifo + cor frente/fundo). Saidas em CONCEPT\\: LOGO_desenho.png (448x56 real), LOGO_desenho_mapa.txt/.bin, LOGO_desenho_prev.png.
Degrade vermelho -> azul por faixas de cor; as transicoes sao colunas de celulas em XADREZ (glifo redefinido) entre as duas cores."""
import os, itertools
from collections import Counter
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__)); CON = os.path.join(os.path.abspath(os.path.join(HERE, '..')), 'CONCEPT')
W, H, Q = 448, 56, 4
# paleta do logo: indice de paleta do RADGFX -> RGB (3 bits por canal, como no V9938)
PAL = {0: (0, 0, 0), 11: (7, 1, 1), 14: (5, 0, 0), 10: (3, 0, 4), 8: (0, 2, 4), 9: (1, 5, 7)}
def rgb(i): return tuple(round(v*255/7) for v in PAL[i])

# ---- formas (unidades de quadrante 4x4 px; letra de 30 x 14) ----
def R():
    s = set()
    def rect(x0, y0, x1, y1):
        for y in range(y0, y1+1):
            for x in range(x0, x1+1): s.add((x, y))
    rect(0, 0, 5, 13)                 # haste
    rect(6, 0, 25, 3); rect(6, 6, 25, 9)   # barra de cima e do meio
    rect(24, 2, 29, 7)                # barriga
    rect(16, 10, 21, 11); rect(22, 12, 29, 13)  # perna
    return s
def A():
    s = set()
    def rect(x0, y0, x1, y1):
        for y in range(y0, y1+1):
            for x in range(x0, x1+1): s.add((x, y))
    rect(4, 0, 25, 3)
    rect(0, 4, 5, 13); rect(24, 4, 29, 13)
    rect(6, 7, 23, 10)
    return s
def D():
    s = set()
    def rect(x0, y0, x1, y1):
        for y in range(y0, y1+1):
            for x in range(x0, x1+1): s.add((x, y))
    rect(0, 0, 5, 13); rect(6, 0, 25, 3); rect(6, 10, 25, 13)
    rect(24, 2, 29, 11)
    return s

mask = [[0]*(W//Q) for _ in range(H//Q)]
for off, shp in ((3, R()), (41, A()), (79, D())):
    for (x, y) in shp: mask[y][x+off] = 1

# ---- cor da face por coluna de celula: faixas e colunas de transicao (xadrez) ----
BANDS = [(11, 0, 6), (14, 8, 13), (10, 15, 27), (8, 29, 46), (9, 48, 55)]   # (cor, col ini, col fim)
TRANS = {7: (11, 14), 14: (14, 10), 28: (10, 8), 47: (8, 9)}
def face(px, py):
    c = px // 8
    if c in TRANS:
        a, b = TRANS[c]; return a if (px + py) % 2 == 0 else b
    for col, c0, c1 in BANDS:
        if c0 <= c <= c1: return col
    return 11

canvas = Image.new('RGB', (W, H), rgb(0)); cp = canvas.load()
idx = [[0]*W for _ in range(H)]
for y in range(H):
    for x in range(W):
        if mask[y//Q][x//Q]:
            i = face(x, y); idx[y][x] = i; cp[x, y] = rgb(i)
canvas.save(os.path.join(CON, 'LOGO_desenho.png'))

# ---- glifos redefinidos (8x8) ----
def m(f): return tuple(tuple(1 if f(x, y) else 0 for x in range(8)) for y in range(8))
GL = {'solid': m(lambda x, y: 1), 'checker': m(lambda x, y: (x+y) % 2 == 0), 'upper': m(lambda x, y: y < 4), 'left': m(lambda x, y: x < 4),
      'UL': m(lambda x, y: x < 4 and y < 4), 'UR': m(lambda x, y: x >= 4 and y < 4), 'LL': m(lambda x, y: x < 4 and y >= 4), 'LR': m(lambda x, y: x >= 4 and y >= 4),
      'diag1': m(lambda x, y: (x < 4) == (y < 4)), 'diag2': m(lambda x, y: (x < 4) != (y < 4))}
names = list(GL)
cells = []; err = 0
rec = Image.new('RGB', (W, H)); rp = rec.load()
for cy in range(H//8):
    row = []
    for cx in range(W//8):
        blk = [[idx[cy*8+y][cx*8+x] for x in range(8)] for y in range(8)]
        cols = list(Counter(c for r in blk for c in r))
        if len(cols) == 1: cols = cols*2
        best = None
        for g in names:
            for fg, bg in itertools.permutations(cols, 2) if len(cols) > 1 else [(cols[0], cols[0])]:
                e = sum(blk[y][x] != (fg if GL[g][y][x] else bg) for y in range(8) for x in range(8))
                if best is None or e < best[0]: best = (e, g, fg, bg)
        e, g, fg, bg = best; err += e; row.append((g, fg, bg))
        for y in range(8):
            for x in range(8): rp[cx*8+x, cy*8+y] = rgb(fg if GL[g][y][x] else bg)
    cells.append(row)
used = Counter(g for r in cells for g, _, _ in r)
combos = len(set(c for r in cells for c in r))
with open(os.path.join(CON, 'LOGO_desenho_mapa.bin'), 'wb') as f:
    for r in cells:
        for g, fg, bg in r: f.write(bytes([names.index(g), (fg << 4) | bg]))
with open(os.path.join(CON, 'LOGO_desenho_mapa.txt'), 'w') as f:
    f.write('LOGO desenhado: %dx%d celulas 8x8. Erro de reconstrucao: %d pixels. Glifos: %s. Combinacoes (glifo,frente,fundo): %d\n' % (W//8, H//8, err, dict(used), combos))
    f.write('Indices de paleta usados: ' + ' '.join('%d=%s' % (k, v) for k, v in PAL.items()) + '\n')
    f.write('Glifos: ' + ' '.join('%d=%s' % (i, n) for i, n in enumerate(names)) + '\n')
    for r in cells: f.write(' '.join('%d%X%X' % (names.index(g), fg, bg) for g, fg, bg in r) + '\n')
rec.resize((W*2, H*2), Image.NEAREST).save(os.path.join(CON, 'LOGO_desenho_prev.png'))
print('erro', err, 'px; glifos', dict(used), 'combinacoes', combos, 'bytes do mapa', 56*7*2)
