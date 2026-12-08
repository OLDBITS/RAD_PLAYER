#!/usr/bin/env python
"""make_ui_player.py - desenha os FUNDOS ESTATICOS do RADGFX em SCREEN 7 (512x212, 16 cores) e grava build\\RADGFX.UI:
  pagina 0 = PLAYER (concept aprovado PLAYER_concept_v1, ajustes #15/#26)
  pagina 1 = LOADER (concept aprovado LOADER_concept_v1, ajuste #16)
Trocar de tela = trocar a pagina EXIBIDA (R#2): nao recarrega nada.

RADGFX.UI = "RUI1" + paleta (16 x 2 bytes: R<<4|B, G; 3 bits por canal, como o V9938) + UM fluxo RLE de pares (n, valor), n = 1..255, que decodificado
preenche a VRAM a partir do endereco 0: pagina 0 INTEIRA (256 linhas x 256 bytes = 65536; as linhas 212..255 ficam pretas) e depois a pagina 1
(212 linhas x 256 bytes = 54272). 2 pixels por byte, nibble alto = pixel da esquerda (mesmo formato do MSXSAMP4.UI do OPL4_SAMPLER).
Fica no fundo SO o que nao muda: moldura, logo, rotulos, caixas, botoes. Valores, barras, VU e a lista de arquivos sao desenhados pelo programa.
Paleta e fonte (FONTES\\FONTC128.MAC, 6x8) = as do sampler. Grava tambem out\\ui_player_preview.png e out\\ui_loader_preview.png (pixels dobrados)."""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__)); PROJ = os.path.abspath(os.path.join(HERE, '..'))
FONT = r'C:\FTP\MSX2_SDCC\PROJETOS\OPL4_SAMPLER\FONTES\FONTC128.MAC'
PAL = [(0,0,0),(2,2,2),(4,4,4),(1,1,1),(5,5,5),(7,7,7),(4,2,0),(7,4,0),(0,2,4),(1,5,7),(4,0,2),(7,0,7),(0,4,2),(1,7,4),(5,0,0),(7,6,0)]
BLK, PANEL, HI, SHADOW, GRAY, WHITE, ORD, ORL, BLD, BLL, _p1, MAG, GRD, GRL, RED, YEL = range(16)   # MAG = indice 11 = magenta (7,0,7) (ajuste #44)

def parse_font():
    g = {}; cur = None; rows = []; started = False
    for ln in open(FONT, encoding='latin1'):
        s = ln.split(';')[0].strip()
        if s.startswith('fnttab:'): started = True; continue
        if not started or not s.lower().startswith('defb'): continue
        v = s[4:].strip()
        if v.lower().endswith('b') and set(v[:-1]) <= {'0', '1'}:
            rows.append(int(v[:-1], 2))
            if len(rows) == 8: g[cur] = rows; cur = None; rows = []
        elif v.lower().endswith('h'):
            cur = int(v[:-1], 16); rows = []
    return g
GLY = parse_font()

class Scr:
    def __init__(self):
        self.im = Image.new('P', (512, 212), PANEL)
        pal = []
        for r, g, b in PAL: pal += [round(r*255/7), round(g*255/7), round(b*255/7)]
        self.im.putpalette(pal + [0]*(768-len(pal)))
        self.d = ImageDraw.Draw(self.im)
    def text(self, x, y, s, c, sc=1):
        for ch in s:
            rows = GLY.get(ord(ch))
            if rows:
                for ry, r in enumerate(rows):
                    for rx in range(6):
                        if r & (0x80 >> rx): self.d.rectangle([x+rx*sc, y+ry*sc, x+rx*sc+sc-1, y+ry*sc+sc-1], fill=c)
            x += 6*sc
    def bevel(self, x0, y0, x1, y1, hi, lo, fill=None):
        d = self.d
        if fill is not None: d.rectangle([x0, y0, x1, y1], fill=fill)
        d.line([x0, y0, x1, y0], fill=hi); d.line([x0, y0, x0, y1], fill=hi)
        d.line([x0, y1, x1, y1], fill=lo); d.line([x1, y0, x1, y1], fill=lo)
    def logo(self, x0, y0, scale):
        """listras /// + RAD PLAYER (logo inicial, ajuste #26)"""
        for i, col in enumerate([RED, ORL, YEL]):
            for k in range(5): self.d.line([x0+i*6+k, y0+28, x0+8+i*6+k, y0+1], fill=col)

# ================= PLAYER (pagina 0) =================
P = Scr()
P.bevel(0, 0, 511, 211, HI, SHADOW)
P.bevel(8, 6, 459, 47, SHADOW, HI, BLK)
P.logo(20, 10, 1)
P.text(52, 10, 'RAD', BLL, 3); P.text(52+56, 10, 'PLAYER', WHITE, 3)
P.text(52, 37, 'Reality Adlib Tracker v0.4  -  Moonsound OPL4 card', GRAY)      # ajustes #45 e #47
P.text(353, 10, 'MSX2/MSX2+/TurboR', MAG)
P.text(287, 19, 'Created by Nivardo OldBitsBR', GRAY)                                  # ajuste #53: cinza claro, alinhado a direita (168 px: x 287..455)                                          # ajuste #44: canto superior direito do visor
# ---- visor pequeno: VU de LINHA L / R (ajuste #60): 2 barras verticais de 11 segmentos (apagados), letras L e R embaixo ----
P.bevel(466, 6, 505, 60, SHADOW, HI, BLK)
for x in (472, 490):
    for seg in range(11): P.d.rectangle([x, 47-seg*4, x+7, 49-seg*4], fill=SHADOW)
P.text(473, 51, 'L', WHITE); P.text(491, 51, 'R', WHITE)
P.bevel(8, 49, 459, 60, SHADOW, HI, WHITE)                      # ajuste #65: linha de status com fundo BRANCO
for x, s in ((90, 'ORD'), (148, 'PAT'), (188, 'LINE'), (234, 'SPD')): P.text(x, 51, s, BLD)   # rotulos em azul escuro; o nome do arquivo ocupa ate 12 caracteres (x 12..84)
P.text(389, 37, 'F1 for help', BLL)                                                         # ajuste #66: no visor da logo, alinhado a direita (borda x 455)
P.d.rectangle([392, 50, 458, 59], fill=BLD); P.text(396, 51, 'MODE: NONE', WHITE)            # ajuste #67: campo MODE (ui_flags o redesenha)
# ---- painel: parametros dos 2 operadores em 4 COLUNAS de 7 linhas (ajuste #59) + VISOR NOVO dos canais (ajuste #58) ----
P.bevel(8, 63, 505, 195, SHADOW, HI, BLK)
P.d.line([256, 65, 256, 134], fill=SHADOW); P.d.line([257, 65, 257, 134], fill=HI)
LA = ['Tremolo', 'Vibrato', 'Sustaining', 'Scale Rate', 'Multiplier', 'ScaleLevel', 'Volume']
LB1 = ['Attack', 'Decay', 'Sustain', 'Release', 'Wave Type', 'Feedback', 'Algorithm']
LB2 = ['Attack', 'Decay', 'Sustain', 'Release', 'Wave Type', 'Channel', 'Note/Fx']
for x0, tag in ((12, '1'), (262, '2')):
    P.d.rectangle([x0, 66, x0+12, 74], fill=WHITE)
    rows = GLY[ord(tag)]; cols = [rx for r in rows for rx in range(6) if r & (0x80 >> rx)]; ys = [ry for ry, r in enumerate(rows) if r]
    gx = x0 + (13 - (max(cols) - min(cols) + 1)) // 2 - min(cols); gy = 66 + (9 - (max(ys) - min(ys) + 1)) // 2 - min(ys)       # ajuste #63: numero centrado pelos pixels reais do glifo
    P.text(gx, gy, tag, BLK)
for x, labs in ((12, LA), (134, LB1), (262, LA), (384, LB2)):
    for i, lab in enumerate(labs): P.text(x+4, 78+8*i, lab, GRAY)
P.bevel(10, 137, 503, 193, SHADOW, HI, BLK)                      # visor dos canais
P.text(14, 139, 'CHANNELS', YEL)
P.d.line([256, 148, 256, 191], fill=SHADOW); P.d.line([257, 148, 257, 191], fill=HI)
for ch in range(9):
    col = 0 if ch < 5 else 1; row = ch if ch < 5 else ch - 5
    x0 = 14 if col == 0 else 262; y = 149 + 9*row
    P.text(x0, y, str(ch+1), WHITE)
    for seg in range(24): P.d.rectangle([x0+44+seg*8, y+1, x0+44+seg*8+5, y+6], fill=SHADOW)
x = 10
for k, n in (('F1','HELP'),('F2','PAUSE'),('F3','PREVIOUS'),('F4','NEXT'),('F5','MUTE'),('F10','LOAD'),('ESC','QUIT')):    # ajustes #62 (1 px acima) e #64 (larguras variaveis)
    w = 6*(len(k)+1+len(n)) + 8
    P.bevel(x, 198, x+w, 209, HI, SHADOW, 3); P.d.rectangle([x+1, 199, x+w-1, 208], fill=3)
    dis = k in ('F3', 'F4')                                       # F3/F4 nascem DESABILITADOS (sem modo): cinza; o ui.c os acende com SEQ/SHUF
    P.text(x+4, 200, k, GRAY if dis else BLL); P.text(x+4+6*(len(k)+1), 200, n, GRAY if dis else WHITE)
    x += w + 8
print('rodape termina em x', x - 8)

# ================= LOADER (pagina 1) =================
L = Scr()
L.bevel(0, 0, 511, 211, HI, SHADOW)
L.d.rectangle([4, 4, 507, 15], fill=HI)
L.text(8, 6, 'LOADER', WHITE)
for i, col in enumerate([RED, ORL, YEL]):
    for k in range(2): L.d.line([402+i*4+k, 14, 406+i*4+k, 6], fill=col)
L.text(420, 6, 'RADGFX V0.4', WHITE)
L.bevel(4, 17, 250, 195, SHADOW, HI, BLK)
L.text(8, 20, 'PATH', GRAY); L.text(8, 29, 'DRIVE', GRAY)
L.d.line([5, 38, 249, 38], fill=HI)
L.bevel(254, 17, 507, 80, SHADOW, HI, BLK)
for lab, x, y in (('FILE', 258, 20), ('TITLE', 258, 29), ('VERSION', 258, 38), ('SIZE', 258, 47), ('SPEED', 384, 20)): L.text(x, y, lab, GRAY)
L.bevel(254, 82, 507, 112, SHADOW, HI, BLK)
L.text(258, 85, 'SELECTED', GRAY); L.text(258, 94, 'TYPE', GRAY)
L.bevel(254, 114, 507, 195, SHADOW, HI, BLK)
L.logo(300, 124, 1)
L.text(332, 128, 'RAD', BLL, 2); L.text(332+36, 128, 'PLAYER', WHITE, 2)
L.text(300, 160, 'Reality Adlib Tracker v0.4', GRAY)
L.text(300, 172, 'Created by OldBitsBR', GRAY)                                       # ajuste #49
x = 8
for k, n in (('UP/DN', 'Move'), ('LF/RT', 'Page'), ('BS', 'Up'), ('A-H', 'Drive'), ('M', 'Mode'), ('RET', 'Play'), ('ESC', 'Back'), ('Q', 'Quit')):          # ajuste #61: M Mode
    L.text(x, 200, k, BLL); x += 6*(len(k)+1)
    L.text(x, 200, n, WHITE); x += 6*(len(n)+2)

# ================= grava =================
def raw_of(img, rows):
    px = img.load(); raw = bytearray()
    for y in range(rows):
        for xb in range(256): raw.append(((px[xb*2, y] << 4) | px[xb*2+1, y]) if y < 212 else 0)
    return raw
raw = raw_of(P.im, 256) + raw_of(L.im, 212)           # pagina 0 inteira (256 linhas) + pagina 1 (212 linhas)
rle = bytearray(); i = 0
while i < len(raw):
    j = i
    while j < len(raw) and raw[j] == raw[i] and j - i < 255: j += 1
    rle += bytes([j-i, raw[i]]); i = j
hdr = b'RUI1' + b''.join(bytes([(r << 4) | b, g]) for r, g, b in PAL)
os.makedirs(os.path.join(PROJ, 'build'), exist_ok=True)
open(os.path.join(PROJ, 'build', 'RADGFX.UI'), 'wb').write(hdr + rle)
os.makedirs(os.path.join(PROJ, 'out'), exist_ok=True)
P.im.convert('RGB').resize((1024, 424), Image.NEAREST).save(os.path.join(PROJ, 'out', 'ui_player_preview.png'))
L.im.convert('RGB').resize((1024, 424), Image.NEAREST).save(os.path.join(PROJ, 'out', 'ui_loader_preview.png'))
print('RADGFX.UI = %d bytes (cabecalho 36 + RLE %d); bytes decodificados %d (pagina 0: 65536 + pagina 1: 54272)' % (len(hdr) + len(rle), len(rle), len(raw)))
