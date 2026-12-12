"""HD triangles of some rooms (BUILD GYM.TRG) inside a world box, by texture: what lies at a wall / window.
usage: python wallslab.py rooms x0,x1,y0,y1,z0,z1 [full]"""
import os
import struct
import sys
from collections import defaultdict

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level  # noqa: E402
from trg import read_trg  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
rooms = [int(v) for v in sys.argv[1].split(',')]
x0, x1, y0, y1, z0, z1 = [float(v) for v in sys.argv[2].split(',')]
full = len(sys.argv) > 3
which = os.environ.get('WALLSLAB', 'build')
L = read_level(os.path.join(here, which, 'GYM.PHD'))
T = read_trg(os.path.join(here, which, 'GYM.TRG'), False)
blob = T['blob']
ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
for ri in rooms:
    r = L.rooms[ri]
    tr = T['rooms'][ri]
    agg = defaultdict(list)
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        s, n = rec[5], rec[6] + rec[8] + rec[10]
        tri = idx[s:s + n].reshape(-1, 3)
        if not len(tri):
            continue
        p = V['p'][tri][:, :, :3].astype(float)
        p[:, :, 0] += r.x; p[:, :, 2] += r.z
        inb = ((p[:, :, 0] >= x0) & (p[:, :, 0] <= x1) & (p[:, :, 1] >= y0) & (p[:, :, 1] <= y1) &
               (p[:, :, 2] >= z0) & (p[:, :, 2] <= z1)).all(1)
        lay = V['n'][tri[:, 0], 3]
        nrm = V['n'][tri[:, 0], :3].astype(int) - 127
        for t in np.where(inb)[0]:
            l = int(lay[t]); tid = T['ids'][l - 1] if 0 < l <= len(T['ids']) else -l
            agg[(k, rec[0], tid)].append((p[t], tuple(nrm[t])))
    print('room', ri, 'origin', r.x, r.z)
    for key, lst in sorted(agg.items()):
        P = np.concatenate([a[0] for a in lst])
        ns = sorted({a[1] for a in lst})[:4]
        print('  rec %d type %d tex %d: %d tris  x %d..%d  y %d..%d  z %d..%d  normals %s' % (
            key + (len(lst), P[:, 0].min(), P[:, 0].max(), P[:, 1].min(), P[:, 1].max(), P[:, 2].min(), P[:, 2].max(), ns)))
        if full:
            for P3, nn in lst:
                print('     ', [tuple(int(c) for c in v) for v in P3], nn)
