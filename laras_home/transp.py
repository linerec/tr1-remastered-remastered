"""List pass-0 HD triangles whose texture is transparent where they sample it.

Such triangles write depth in the opaque pass. TR1 draws the sky after that pass, so anything behind them stays
unpainted (stale frame content). Arg: build | backup (default build).
"""
import sys, os, struct
from collections import defaultdict
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level, GAME
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
which = sys.argv[1] if len(sys.argv) > 1 else 'build'
L = read_level(os.path.join(here, which, 'GYM.PHD')); T = read_trg(os.path.join(here, which, 'GYM.TRG'), False)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
TEX = os.path.join(GAME, '1', 'TEX')
cache = {}


def alpha(tid):
    if tid not in cache:
        try:
            cache[tid] = np.asarray(Image.open(os.path.join(TEX, '%d.DDS' % tid)).convert('RGBA'))[:, :, 3]
        except Exception as e:
            print('cannot read', tid, e); cache[tid] = None
    return cache[tid]


stat = defaultdict(lambda: [0, 0, None])
for r in range(len(T['rooms'])):
    tr = T['rooms'][r]
    ox, oz = (L.rooms[r].x, L.rooms[r].z) if r < len(L.rooms) else (0, 0)
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        for ps, (s, n) in enumerate(((rec[5], rec[6]), (rec[7], rec[8]), (rec[9], rec[10]))):
            if n == 0:
                continue
            q = idx[s:s + n].reshape(-1, 3)
            lay = V['n'][q[:, 0], 3]
            u = V['l'][q, 3].mean(1) / 255.0; v = V['c'][q, 3].mean(1) / 255.0
            for j in range(len(q)):
                l = int(lay[j])
                if not 0 < l <= len(T['ids']):
                    continue
                tid = T['ids'][l - 1]
                a = alpha(tid)
                if a is None:
                    continue
                h, w = a.shape
                av = a[min(h - 1, int(v[j] * h)), min(w - 1, int(u[j] * w))]
                key = (r, ps, rec[0], tid)
                st = stat[key]; st[0] += 1
                if av < 32:
                    st[1] += 1
                    p = V['p'][q[j]][:, :3].astype(float); p[:, 0] += ox; p[:, 2] += oz
                    st[2] = p if st[2] is None else np.vstack([st[2], p])
print('room pass rectype id: transparent/total  bounds')
for key in sorted(stat):
    n, t, p = stat[key]
    if t:
        print(key, '%d/%d' % (t, n), 'x %d..%d y %d..%d z %d..%d' % (p[:, 0].min(), p[:, 0].max(), p[:, 1].min(), p[:, 1].max(), p[:, 2].min(), p[:, 2].max()))
