"""mkbigrad.py - gera .RAD v1.1 SINTETICOS validos e densos para testar a mapper (arquivos acima do buffer da TPA, varias fatias,
pattern que atravessa a fronteira entre fatias). Instrumentos copiados de KABOOM.RAD.
Uso: python mkbigrad.py <KABOOM.RAD> <saida.RAD> <npat> <speed> [<k> <alvo>]
  k/alvo: o pattern k COMECA no offset 'alvo' (preenche com zeros antes dele): ex. k=5 alvo=13272 = 40 bytes antes da fronteira da fatia 0/1.
Cada pattern: 64 linhas x 9 canais x 3-4 bytes (= 2368 bytes no maximo, o tamanho maximo possivel de um pattern)."""
import sys
src, out, npat, speed = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4])
gap_k = int(sys.argv[5]) if len(sys.argv) > 5 else None
gap_to = int(sys.argv[6]) if len(sys.argv) > 6 else None
b = open(src, 'rb').read(); p = 18
if b[17] & 0x80: p = b.index(0, p) + 1
insts = []
while b[p] != 0: insts.append((b[p], b[p+1:p+12])); p += 12
ids = [n for n, _ in insts][:12]
def pattern(pat):
    o = bytearray()
    for row in range(64):
        cells = []
        for ch in range(9):
            note = (row * 3 + ch * 5 + pat * 7) % 12 + 1
            octv = 2 + (ch + pat) % 4
            inst = ids[(ch + pat) % len(ids)] if row == 0 else 0          # instrumento so na linha 0 (menos escritas no FM)
            fx = (0, 0, 12, 10, 1, 2, 3, 0)[(row + ch) % 8]
            par = {12: 40 + (row % 25), 10: 3, 1: 5, 2: 4, 3: 6, 0: 0}[fx]
            b1 = note | (octv << 4) | ((inst >> 4) << 7)
            b2 = ((inst & 15) << 4) | fx
            cells.append((ch, b1, b2, par if fx else None))
        for i, (ch, b1, b2, par) in enumerate(cells):
            o.append(ch | (0x80 if i == len(cells) - 1 else 0)) if i else None
            if i == 0: pass
        # (reescrito abaixo com o byte de linha)
    return o
def pattern2(pat):
    o = bytearray()
    for row in range(64):
        o.append(row | (0x80 if row == 63 else 0))                         # byte da linha (bit 7 = ultima linha)
        for ch in range(9):
            note = (row * 3 + ch * 5 + pat * 7) % 12 + 1
            octv = 2 + (ch + pat) % 4
            inst = ids[(ch + pat) % len(ids)] if row == 0 else 0
            fx = (0, 0, 12, 10, 1, 2, 3, 0)[(row + ch) % 8]
            par = {12: 40 + (row % 25), 10: 3, 1: 5, 2: 4, 3: 6, 0: 0}[fx]
            o.append(ch | (0x80 if ch == 8 else 0))                         # byte do canal (bit 7 = ultima celula da linha)
            o.append(note | (octv << 4) | ((inst >> 4) << 7))
            o.append(((inst & 15) << 4) | fx)
            if fx: o.append(par)
    return bytes(o)
hdr = bytearray(b'RAD by REALiTY!!'); hdr.append(0x10); hdr.append(0x80 | speed)
hdr += b'SYNTHETIC BIG TEST\x00'
for n, d in insts[:12]: hdr.append(n); hdr += d
hdr.append(0)                                                                # fim dos instrumentos
hdr.append(npat); hdr += bytes(range(npat))                                  # order list 0..npat-1
offs = []; body = bytearray(); base = len(hdr) + 64
for k in range(npat):
    if gap_k is not None and k == gap_k:
        need = gap_to - (base + len(body))
        assert need >= 0, 'alvo ja ultrapassado: use um k menor ou alvo maior (%d < %d)' % (gap_to, base + len(body))
        body += bytes(need)
    offs.append(base + len(body)); body += pattern2(k)
tab = bytearray()
for k in range(32): tab += (offs[k] if k < npat else 0).to_bytes(2, 'little')
data = bytes(hdr) + bytes(tab) + bytes(body)
assert offs[-1] < 65536 and len(data) < 65536, 'arquivo grande demais (offsets de 16 bits)'
open(out, 'wb').write(data)
print('%s: %d bytes, %d patterns, offsets: %s' % (out.split('\\')[-1], len(data), npat, ' '.join(str(o) for o in offs)))
