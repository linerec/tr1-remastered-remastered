import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
T = read_trg(os.path.join(here, sys.argv[1] if len(sys.argv) > 1 else 'build', 'GYM.TRG'), False)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
print('indices', ni, 'vertices', nv)
rec = struct.unpack_from('<iffffiiiiii', T['rooms'][-1]['r44'], 0)
q = idx[rec[5]:rec[5] + rec[6]].reshape(-1, 3)
for k, t in enumerate(q):
    ys = V['p'][t][:, 1]
    if k % 8 == 0 or True:
        pass
rows = {}
for t in q:
    ys = tuple(sorted(V['p'][t][:, 1].tolist()))
    key = 'lower' if max(ys) == 320 and min(ys) < 0 else ('upper' if max(ys) < 0 else 'below')
    rows.setdefault(key, []).extend(t.tolist())
for k, v in rows.items():
    print(k, 'vertex idx %d..%d' % (min(v), max(v)), 'tris', len(v) // 3)
print('index positions of sky', rec[5], rec[5] + rec[6])
