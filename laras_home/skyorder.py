"""Order of sky triangles in the index range: row label per triangle, as runs."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
rec = struct.unpack_from('<iffffiiiiii', T['rooms'][-1]['r44'], 0)
q = idx[rec[5]:rec[5] + rec[6]].reshape(-1, 3)
lab = []
for t in q:
    ys = V['p'][t][:, 1]
    lab.append('L' if ys.max() > 0 and ys.min() < 0 else ('U' if ys.max() < 0 else 'B'))
runs = []
for k, c in enumerate(lab):
    if runs and runs[-1][0] == c: runs[-1][2] = k
    else: runs.append([c, k, k])
print('sky start', rec[5])
for c, a, b in runs:
    print(c, 'tris %d..%d' % (a, b), 'index start %d count %d' % (rec[5] + 3 * a, 3 * (b - a + 1)))
