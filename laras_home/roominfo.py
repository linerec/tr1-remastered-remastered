"""Room summary of the build: bounds, floor range, flags, portals, HD mesh extent.
Args: room numbers (default: all)."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from trg import read_trg

here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, 'build', 'GYM.PHD')); T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
rooms = [int(a) for a in sys.argv[1:]] or range(len(L.rooms))
for r in rooms:
    rm = L.rooms[r]; tr = T['rooms'][r]
    fl = [s[3] * 256 for s in rm.sectors if s[3] != -127]
    parts = []
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        parts.append(idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]])
    mesh = ''
    if parts and sum(len(p) for p in parts):
        q = np.concatenate(parts); p = V['p'][q][:, :3].astype(int)
        mesh = 'mesh x %d..%d z %d..%d y %d..%d' % (p[:, 0].min() + rm.x, p[:, 0].max() + rm.x,
                                                   p[:, 2].min() + rm.z, p[:, 2].max() + rm.z, p[:, 1].min(), p[:, 1].max())
    print(r, 'x %d..%d z %d..%d (%dx%d) y %d..%d floor %s..%s flags %04x/%04x' % (
        rm.x, rm.x + rm.nx * 1024, rm.z, rm.z + rm.nz * 1024, rm.nx, rm.nz, rm.yt, rm.yb,
        min(fl) if fl else '-', max(fl) if fl else '-', rm.flags, tr['flags']), mesh)
    for p in rm.portals:
        xs = [v[0] + rm.x for v in p['verts']]; ys = [v[1] for v in p['verts']]; zs = [v[2] + rm.z for v in p['verts']]
        print('    -> %d n%s x %d..%d y %d..%d z %d..%d' % (p['room'], tuple(p['normal']), min(xs), max(xs),
                                                          min(ys), max(ys), min(zs), max(zs)))
