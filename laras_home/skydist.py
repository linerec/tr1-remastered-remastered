import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME
here = os.path.dirname(os.path.abspath(__file__))
w = sys.argv[1] if len(sys.argv) > 1 else 'build'
p = os.path.join(GAME, '2', 'DATA', 'ASSAULT.TRG') if w == 'tr2' else os.path.join(here, w, 'GYM.TRG')
T = read_trg(p, False)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
rec = struct.unpack_from('<iffffiiiiii', T['rooms'][-1]['r44'], 0)
q = np.unique(idx[rec[5]:rec[5] + rec[6]])
P = V['p'][q][:, :3].astype(float)
for y in sorted(set(P[:, 1].tolist())):
    s = P[P[:, 1] == y]
    r = np.hypot(s[:, 0], s[:, 2]); d = np.sqrt(r ** 2 + y ** 2)
    print('y %6d  n %2d  horiz r %6.0f..%6.0f  dist %6.0f..%6.0f  elev %5.1f..%5.1f  uv %s' % (y, len(s), r.min(), r.max(), d.min(), d.max(),
          np.degrees(np.arctan2(-y, r.max())), np.degrees(np.arctan2(-y, r.min())), sorted(set(zip(V['l'][q][P[:, 1] == y, 3].tolist(), V['c'][q][P[:, 1] == y, 3].tolist())))[:3]))
