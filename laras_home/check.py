import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
from trg import read_vertices, read_trg
A = read_level(os.path.join(GAME, '1', 'DATA', 'GYM.PHD'))
B = read_level(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TR2'))
TB = read_trg(os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG'), False)
print('TR1 boxes sample', A.boxes[:4])
print('TR2 boxes sample', B.boxes[:4])
print('TR1 zones max', [max(z) for z in A.zones], 'TR2 zones max', [max(z) for z in B.zones])
EX = [0,1,2,3,4,5,6,12,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,81,82,83,84,85,86,87,88,89,90,91,92,93,97,98]
print('n exterior', len(EX), 'alts', [(e, B.rooms[e].alt) for e in EX if B.rooms[e].alt != -1])
print('sectors', sum(B.rooms[e].nx*B.rooms[e].nz for e in EX))
blob = TB['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
V = read_vertices(blob)
layers = set(); ntri = 0
idx = struct.unpack_from('<%dI' % ni, blob, 8)
for e in EX:
    tr = TB['rooms'][e]
    for k in range(tr['n44']):
        rec = struct.unpack_from('<11i', tr['r44'], k*44)
        s, n = rec[5], rec[6]+rec[8]+rec[10]
        ntri += n // 3
        for i in idx[s:s+n]:
            layers.add(int(V['n'][i, 3]))
print('HD tris', ntri, 'layers used', len(layers), 'of', len(TB['ids']))
used_ot = set(); tiles = set()
for e in EX:
    r = B.rooms[e]
    for q in r.quads: used_ot.add(q[4] & 0x7FFF)
    for t in r.tris: used_ot.add(t[3] & 0x7FFF)
for o in used_ot: tiles.add(B.objtex[o][1] & 0x7FFF)
print('objtex used', len(used_ot), 'tiles', sorted(tiles), 'tile flags', sorted({B.objtex[o][1] >> 14 for o in used_ot}), 'attrs', sorted({B.objtex[o][0] for o in used_ot}))
st = {}
for e in EX:
    for s in B.rooms[e].statics: st[s[-1]] = st.get(s[-1], 0) + 1
print('statics in exterior', st)
for sm in B.staticmeshes:
    if sm[0] in st: print('  static', sm[0], 'mesh', sm[1], 'flags', sm[-1], 'coll', sm[8:14])
print('room sprites', sum(len(B.rooms[e].sprites) for e in EX))
fdt = {}
for e in EX:
    for s in B.rooms[e].sectors:
        i = s[0]
        if i == 0: continue
        while True:
            w = B.floordata[i]; f = w & 0x1F; fdt[f] = fdt.get(f,0)+1
            if f in (1,2,3): i += 2
            elif f == 4:
                i += 2
                while True:
                    a = B.floordata[i]; i += 1
                    if ((a >> 10) & 15) in (1,):  # camera action has extra word
                        b2 = B.floordata[i]; i += 1
                        if b2 & 0x8000: break
                        continue
                    if a & 0x8000: break
            else: i += 1
            if w & 0x8000: break
print('fd functions', fdt)
