"""radmodel.py - modelo de REFERENCIA independente do motor (src/rad_play.c + opl.c): simula o mesmo conjunto de regras
a partir do arquivo .RAD e gera a sequencia de escritas no FM (reg, val). Compara com a captura do openMSX (capopl.tcl).
Uso: python -I radmodel.py <arquivo.RAD> <captura.txt>
Isto testa a IMPLEMENTACAO contra as regras escolhidas; nao prova que as regras sao as do RAD (isso e de ouvido)."""
import sys
RAD_FREQ = [363, 385, 408, 432, 458, 485, 514, 544, 577, 611, 647, 686]
LOW, HIGH = 342, 686
OFF = [0, 1, 2, 8, 9, 10, 16, 17, 18]
FX1_IS_UP = True      # AdPlug rad2.cpp: effect 1 = slide UP, 2 = DOWN (espelha RAD_FX1_IS_UP do rad_play.c)
WRAP = 344            # 0x158: virada de oitava no slide (AdPlug)

def parse(b):
    fl = b[17]; p = 18
    if fl & 0x80: p = b.index(0, p) + 1
    inst = {}
    while b[p] != 0:
        inst[b[p]] = list(b[p+1:p+12]); p += 12
    p += 1
    olen = b[p]; order = list(b[p+1:p+1+olen]); p += 1 + olen
    offs = [b[p+2*i] | (b[p+2*i+1] << 8) for i in range(32)]
    pats = {}
    for pi, o in enumerate(offs):
        rows = {}
        if o:
            q = o
            while True:
                row = b[q]; q += 1; cells = []
                while True:
                    ch = b[q]; b1 = b[q+1]; b2 = b[q+2]; q += 3
                    fx = b2 & 15; par = 0
                    if fx: par = b[q]; q += 1
                    cells.append(dict(chan=ch & 15, note=b1 & 15, oct=(b1 >> 4) & 7, inst=((b1 >> 7) << 4) | (b2 >> 4), fx=fx, par=par))
                    if ch & 0x80: break
                rows[row & 0x3F] = cells
                if row & 0x80: break
        pats[pi] = rows
    return dict(speed=fl & 31 or 6, inst=inst, order=order, pats=pats)

def scale_tl(r40, vol):
    base = r40 & 0x3F; att = (63 - base) * vol
    return (r40 & 0xC0) | (63 - (att >> 6))

class Model:
    def __init__(self, song):
        self.s = song; self.w = []
        self.b0 = [0]*9; self.m40 = [0x3F]*9; self.c40 = [0x3F]*9; self.con = [0]*9; self.svol = [64]*9
        self.ch = [dict(inst=0, vol=64, oct=0, freq=LOW, fx=0, par=0, tgt_oct=0, tgt_freq=LOW, tp=0) for _ in range(9)]
        self.speed = song['speed']; self.tick = 0; self.jump = None; self.pos = 0; self.row = 0
        self.enter(0, 0)
    def wr(self, r, v): self.w.append((r, v & 0xFF))
    # --- opl.c
    def apply_volume(self, i):
        o = OFF[i]; v = self.svol[i]
        self.wr(0x43 + o, scale_tl(self.c40[i], v))
        self.wr(0x40 + o, scale_tl(self.m40[i], v) if self.con[i] else self.m40[i])
    def set_instrument(self, i, d):
        o = OFF[i]; c20, m20, c40, m40, c60, m60, c80, m80, c0, ce0, me0 = d
        self.wr(0x20 + o, m20); self.wr(0x23 + o, c20); self.wr(0x60 + o, m60); self.wr(0x63 + o, c60)
        self.wr(0x80 + o, m80); self.wr(0x83 + o, c80); self.wr(0xE0 + o, me0); self.wr(0xE3 + o, ce0); self.wr(0xC0 + i, c0)
        self.m40[i] = m40; self.c40[i] = c40; self.con[i] = c0 & 1
        self.apply_volume(i)
    def set_volume(self, i, v):
        self.svol[i] = min(v, 64); self.apply_volume(i)
    def set_freq(self, i, blk, fn):
        self.wr(0xA0 + i, fn & 0xFF)
        self.b0[i] = (self.b0[i] & 0x20) | ((blk & 7) << 2) | ((fn >> 8) & 3)
        self.wr(0xB0 + i, self.b0[i])
    def key_on(self, i, blk, fn):
        if self.b0[i] & 0x20:
            self.b0[i] &= ~0x20; self.wr(0xB0 + i, self.b0[i])
        self.wr(0xA0 + i, fn & 0xFF)
        self.b0[i] = 0x20 | ((blk & 7) << 2) | ((fn >> 8) & 3)
        self.wr(0xB0 + i, self.b0[i])
    def key_off(self, i):
        self.b0[i] &= ~0x20; self.wr(0xB0 + i, self.b0[i])
    # --- rad_play.c
    def slide_up(self, i, a):
        h = self.ch[i]; f = h['freq'] + a
        if f > HIGH:
            if h['oct'] < 7: h['oct'] += 1; f -= WRAP
            else: f = HIGH
        h['freq'] = f; self.set_freq(i, h['oct'], f)
    def slide_down(self, i, a):
        h = self.ch[i]; f = h['freq'] - a
        if f < LOW:
            if h['oct'] > 0: h['oct'] -= 1; f = (f + WRAP) & 0xFFFF
            else: f = LOW
        h['freq'] = f & 0xFFFF; self.set_freq(i, h['oct'], h['freq'])
    def tone_porta(self, i):
        h = self.ch[i]
        if h['oct'] == h['tgt_oct'] and h['freq'] == h['tgt_freq']: return
        up = h['oct'] < h['tgt_oct'] or (h['oct'] == h['tgt_oct'] and h['freq'] < h['tgt_freq'])
        if up:
            self.slide_up(i, h['tp'])
            if h['oct'] > h['tgt_oct'] or (h['oct'] == h['tgt_oct'] and h['freq'] >= h['tgt_freq']):
                h['oct'] = h['tgt_oct']; h['freq'] = h['tgt_freq']; self.set_freq(i, h['oct'], h['freq'])
        else:
            self.slide_down(i, h['tp'])
            if h['oct'] < h['tgt_oct'] or (h['oct'] == h['tgt_oct'] and h['freq'] <= h['tgt_freq']):
                h['oct'] = h['tgt_oct']; h['freq'] = h['tgt_freq']; self.set_freq(i, h['oct'], h['freq'])
    def vol_slide(self, i, par):
        h = self.ch[i]; v = h['vol']
        if 1 <= par <= 49: v -= par
        elif 51 <= par <= 99: v += par - 50
        else: return
        v = max(0, min(64, v))
        if v != h['vol']: h['vol'] = v; self.set_volume(i, v)
    def load_inst(self, i, n):
        if n == 0 or n > 31 or n not in self.s['inst']: return
        self.set_instrument(i, self.s['inst'][n]); self.ch[i]['inst'] = n; self.ch[i]['vol'] = 64; self.set_volume(i, 64)
    def do_cell(self, c):
        i = c['chan']
        if i >= 9: return
        h = self.ch[i]
        if c['inst']: self.load_inst(i, c['inst'])
        if c['note'] == 15: self.key_off(i)
        elif 1 <= c['note'] <= 12:
            if c['fx'] == 3: h['tgt_oct'] = c['oct']; h['tgt_freq'] = RAD_FREQ[c['note'] - 1]
            elif h['inst']:
                h['oct'] = c['oct']; h['freq'] = RAD_FREQ[c['note'] - 1]; self.key_on(i, h['oct'], h['freq'])
        h['fx'] = c['fx']; h['par'] = c['par']
        if c['fx'] == 3:
            if c['par']: h['tp'] = c['par']
        elif c['fx'] == 12: h['vol'] = min(c['par'], 64); self.set_volume(i, h['vol'])
        elif c['fx'] == 13: self.jump = c['par'] if c['par'] < 64 else 0
        elif c['fx'] == 15:
            if c['par']: self.speed = min(c['par'], 99)
    def enter(self, pos, start):
        order = self.s['order']; g = 0
        while True:
            e = order[pos]
            if not e & 0x80: break
            pos = e & 0x7F; g += 1
            if g > len(order): self.stopped = True; return
        self.pos = pos; self.row = start; self.rows = self.s['pats'][e]
        self.keys = sorted(r for r in self.rows if r >= start)
    def next_order(self, start):
        p = self.pos + 1
        if p >= len(self.s['order']): p = 0
        self.enter(p, start)
    def advance(self):
        if self.jump is not None:
            j = self.jump; self.jump = None; self.next_order(j); return
        self.row += 1
        if self.row >= 64: self.next_order(0)
    def start_row(self):
        for h in self.ch: h['fx'] = 0
        if self.keys and self.keys[0] == self.row:
            for c in self.rows[self.row]: self.do_cell(c)
            self.keys.pop(0)
    def run_fx(self):
        for i, h in enumerate(self.ch):
            f = h['fx']
            if f == 1: (self.slide_up if FX1_IS_UP else self.slide_down)(i, h['par'])
            elif f == 2: (self.slide_down if FX1_IS_UP else self.slide_up)(i, h['par'])
            elif f == 3: self.tone_porta(i)
            elif f == 5: self.tone_porta(i); self.vol_slide(i, h['par'])
            elif f == 10: self.vol_slide(i, h['par'])
    def play_tick(self):
        if self.tick == 0: self.start_row()
        self.run_fx()                      # AdPlug: efeitos continuos tambem no 1o tick da linha
        self.tick += 1
        if self.tick >= self.speed: self.tick = 0; self.advance()

def reset_stream():
    """opl_reset(): ... ends with (0x08,0) (0xBD,0) (0x01,0x20)"""
    return [(0x08, 0), (0xBD, 0), (0x01, 0x20)]

if __name__ == '__main__':
    b = open(sys.argv[1], 'rb').read(); song = parse(b)
    cap = [l.split() for l in open(sys.argv[2])]
    # reconstrói pares (reg,val) da captura
    pairs = []; reg = None
    for k, v in cap:
        if k == 'A': reg = int(v, 16)
        else: pairs.append((reg, int(v, 16)))
    marker = reset_stream()
    idx = None
    for i in range(len(pairs) - 3):
        if pairs[i:i+3] == marker: idx = i + 3; break          # primeira opl_reset (antes da musica)
    if idx is None: print('marcador do opl_reset nao achado na captura'); sys.exit(1)
    got = pairs[idx:]
    m = Model(song); n = 0
    while len(m.w) < len(got) + 200 and n < 20000: m.play_tick(); n += 1
    exp = m.w
    N = min(len(got) - 2, len(exp))                              # as ultimas escritas da captura podem estar incompletas
    bad = next((i for i in range(N) if got[i] != exp[i]), None)
    print('arquivo=%s  escritas capturadas apos o reset=%d  modelo=%d (%d ticks)  comparadas=%d' % (sys.argv[1].split('\\')[-1], len(got), len(exp), n, N))
    if bad is None: print('IGUAIS: captura == modelo nas %d escritas' % N)
    else:
        print('PRIMEIRA DIFERENCA no indice %d: captura=%s modelo=%s' % (bad, got[bad], exp[bad]))
        print('contexto captura:', got[max(0, bad-4):bad+4]); print('contexto modelo :', exp[max(0, bad-4):bad+4])
        sys.exit(2)
