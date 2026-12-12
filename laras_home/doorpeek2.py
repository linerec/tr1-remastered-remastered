import sys, os, struct, subprocess
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level
B = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build')
L = read_level(os.path.join(B, 'GYM.PHD')); T = read_trg(os.path.join(B, 'GYM.TRG'), False)
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
V = np.frombuffer(blob, np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)]), nv, 8+ni*4)
rm = L.rooms[60]; tr = T['rooms'][60]
rec = struct.unpack_from('<11i', tr['r44'], 0)
s, n = rec[5], rec[6]+rec[8]+rec[10]
t = idx[s:s+n].reshape(-1,3)
p = V['p'][t][:,:,:3].astype(float)
px = p[:,:,0]+rm.x; pz = p[:,:,2]+rm.z; py = p[:,:,1]
sel = (px.min(1) > 58000) & (px.max(1) < 59900) & (pz.max(1) > 40900) & (pz.min(1) < 42600) & (py.max(1) > 1300) & (py.min(1) < 2550)
area = {}
for j in np.where(sel)[0]:
    a = np.linalg.norm(np.cross(p[j,1]-p[j,0], p[j,2]-p[j,0])) / 2
    l = int(V['n'][t[j,0],3]); nrm = tuple((V['n'][t[j,0],:3].astype(int)-127).tolist())
    key = (l, nrm)
    area[key] = area.get(key, 0) + a
    if l in (166,):
        pass
for (l, nrm), a in sorted(area.items(), key=lambda kv: -kv[1])[:10]:
    j = [jj for jj in np.where(sel)[0] if int(V['n'][t[jj,0],3]) == l][0]
    print('layer', l, 'id', T['ids'][l - 1], 'normal', nrm, 'area', int(a), 'sample x', px[j].astype(int), 'z', pz[j].astype(int), 'y', py[j].astype(int))
