"""Winding of each sky triangle as seen from the origin, grouped by side/top/bottom rows. Arg: build|backup|tr2."""
import sys, os, struct
from collections import Counter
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
q = idx[rec[5]:rec[5] + rec[6]].reshape(-1, 3)
cnt = Counter()
for t in q:
    P = V['p'][t][:, :3].astype(float)
    s = np.sign(np.dot(np.cross(P[1] - P[0], P[2] - P[0]), P.mean(0)))
    ymin, ymax = P[:, 1].min(), P[:, 1].max()
    el = np.degrees(np.arctan2(-P[:, 1].mean(), np.hypot(P[:, 0].mean(), P[:, 2].mean())))
    band = 'el %+3d' % (round(el / 5) * 5)
    cnt[(band, int(s))] += 1
for k in sorted(cnt, key=lambda k: -int(k[0][3:])):
    print(k, cnt[k])
