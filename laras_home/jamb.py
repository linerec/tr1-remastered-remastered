import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level
B = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build')
L = read_level(os.path.join(B, 'GYM.PHD')); T = read_trg(os.path.join(B, 'GYM.TRG'), False)
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
V = np.frombuffer(blob, np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)]), nv, 8+ni*4)
X0, X1, Z0, Z1 = [int(a) for a in sys.argv[1:5]] if len(sys.argv) > 4 else (58300, 59450, 39800, 41100)
for r, (rm, tr) in enumerate(zip(L.rooms, T['rooms'])):
    area = {}
    for k in range(tr['n44']):
        rec = struct.unpack_from('<11i', tr['r44'], k * 44)
        s, n = rec[5], rec[6] + rec[8] + rec[10]
        if n <= 0: continue
        t = idx[s:s + n].reshape(-1, 3)
        p = V['p'][t][:, :, :3].astype(float)
        px = p[:, :, 0] + rm.x; pz = p[:, :, 2] + rm.z; py = p[:, :, 1]
        sel = (px.min(1) >= X0) & (px.max(1) <= X1) & (pz.min(1) >= Z0) & (pz.max(1) <= Z1) & (py.max(1) > 1200) & (py.min(1) < 2600)
        for j in np.where(sel)[0]:
            a = np.linalg.norm(np.cross(p[j, 1] - p[j, 0], p[j, 2] - p[j, 0])) / 2
            l = int(V['n'][t[j, 0], 3]); nrm = tuple((V['n'][t[j, 0], :3].astype(int) - 127).tolist())
            key = (l, nrm)
            if key not in area: area[key] = [0, px[j].mean(), pz[j].mean(), py[j].min(), py[j].max()]
            area[key][0] += a
    for (l, nrm), v in sorted(area.items(), key=lambda kv: -kv[1][0])[:8]:
        if v[0] > 20000:
            print('room', r, 'layer', l, 'id', T['ids'][l - 1] if 0 < l <= len(T['ids']) else '-', 'n', nrm, 'area', int(v[0]), 'at x %d z %d y %d..%d' % tuple(v[1:]))
