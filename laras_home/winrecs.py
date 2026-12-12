"""Per window opening: which HD records/types/textures of a room cover a wall plane, grouped by 1024-unit cell.
usage: python winrecs.py room axis plane tol [h0,h1]   (axis x|z: the wall's normal axis; plane in world units)"""
import os
import struct
import sys
from collections import defaultdict

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level  # noqa: E402
from trg import read_trg  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
ri = int(sys.argv[1])
axis = sys.argv[2]
plane = float(sys.argv[3])
tol = float(sys.argv[4])
hr = [float(v) for v in sys.argv[5].split(',')] if len(sys.argv) > 5 else None
which = os.environ.get('WALLSLAB', 'build')
L = read_level(os.path.join(here, which, 'GYM.PHD'))
T = read_trg(os.path.join(here, which, 'GYM.TRG'), False)
blob = T['blob']
ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
r = L.rooms[ri]
tr = T['rooms'][ri]
ai = 0 if axis == 'x' else 2
hi = 2 if axis == 'x' else 0
agg = defaultdict(lambda: [0, 1e9, -1e9, 1e9, -1e9])
for k in range(tr['n44']):
    rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
    s, n = rec[5], rec[6] + rec[8] + rec[10]
    tri = idx[s:s + n].reshape(-1, 3)
    if not len(tri):
        continue
    p = V['p'][tri][:, :, :3].astype(float)
    p[:, :, 0] += r.x
    p[:, :, 2] += r.z
    on = (np.abs(p[:, :, ai] - plane) <= tol).all(1)
    if hr:
        on &= (p[:, :, hi] >= hr[0]).all(1) & (p[:, :, hi] <= hr[1]).all(1)
    lay = V['n'][tri[:, 0], 3]
    for t in np.where(on)[0]:
        l = int(lay[t])
        tid = T['ids'][l - 1] if 0 < l <= len(T['ids']) else -l
        c = p[t].mean(0)
        cell = int(c[hi] // 1024)
        a = agg[(cell, k, rec[0], tid)]
        a[0] += 1
        a[1] = min(a[1], p[t][:, hi].min()); a[2] = max(a[2], p[t][:, hi].max())
        a[3] = min(a[3], p[t][:, 1].min()); a[4] = max(a[4], p[t][:, 1].max())
print('room', ri, 'plane', axis, plane)
for key in sorted(agg):
    a = agg[key]
    print('  cell %3d rec %d type %2d tex %5d: %3d tris  h %d..%d  y %d..%d' % (key + tuple(int(v) for v in a)))
