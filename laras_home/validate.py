import sys, os, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, read_tex
from build_home import fd_parse
d = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build')
L = read_level(os.path.join(d, 'GYM.PHD'))
ids, lay = read_tex(os.path.join(d, 'GYM.TEX'))
nr, nb, no = len(L.rooms), len(L.boxes), len(L.objtex)
err = []
sids = {s[0] for s in L.staticmeshes}
nmesh = L.meshptrs[0]
for s in L.staticmeshes:
    if s[1] >= nmesh: err.append(('static mesh idx', s))
for ri, r in enumerate(L.rooms):
    nv = len(r.verts)
    for q in r.quads:
        if max(q[:4]) >= nv or (q[4] & 0x7FFF) >= no: err.append((ri, 'quad', q)); break
    for t in r.tris:
        if max(t[:3]) >= nv or (t[3] & 0x7FFF) >= no: err.append((ri, 'tri', t)); break
    for p in r.portals:
        if p['room'] >= nr: err.append((ri, 'portal', p['room']))
        # reverse portal exists?
        back = [q for q in L.rooms[p['room']].portals if q['room'] == ri] if p['room'] < nr else []
        if not back: err.append((ri, 'portal without way back', p['room']))
    assert len(r.sectors) == r.nx * r.nz
    for k, s in enumerate(r.sectors):
        if s[1] != 0xFFFF and (s[1] & 0x7FFF) >= nb: err.append((ri, 'box', s[1]))
        for v in (s[2], s[4]):
            if v != 255 and v >= nr: err.append((ri, 'vroom', v))
        try:
            for w, dd in fd_parse(L.floordata, s[0]):
                if (w & 0x1F) == 1 and dd[0] >= nr: err.append((ri, 'fd portal', dd[0]))
        except IndexError:
            err.append((ri, 'fd overrun', s[0]))
    for st in r.statics:
        if st[5] not in sids: err.append((ri, 'static id', st[5]))
for b in L.boxes:
    if b[5] == 0xFFFF: continue
    i = b[5] & 0x3FFF
    while True:
        v = L.overlaps[i]; i += 1
        if (v & 0x7FFF) >= nb: err.append(('overlap', v)); break
        if v & 0x8000: break
print('rooms', nr, 'boxes', nb, 'objtex', no, 'tex layers', len(lay), 'tex ids', len(ids), 'max layer', max(l for l in lay if l != 0xFFFF))
if len(lay) != no: err.append(('tex count', len(lay), no))
print('errors', len(err))
for e in err[:40]: print(' ', e)
