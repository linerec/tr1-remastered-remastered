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
# all triangles of all rooms in the box x 58000..59800, z 40900..42600, y 1200..2600
for ri, tr in enumerate(T['rooms'][:-1]):
    rm = L.rooms[ri]
    for k in range(tr['n44']):
        rec = struct.unpack_from('<11i', tr['r44'], k*44)
        s, n = rec[5], rec[6]+rec[8]+rec[10]
        t = idx[s:s+n].reshape(-1,3)
        p = V['p'][t][:,:,:3].astype(float)
        px = p[:,:,0]+rm.x; pz = p[:,:,2]+rm.z; py = p[:,:,1]
        sel = (px.min(1) > 58000) & (px.max(1) < 59900) & (pz.max(1) > 40900) & (pz.min(1) < 42600) & (py.max(1) > 1300) & (py.min(1) < 2550)
        if sel.any():
            nrm = V['n'][t[sel][:,0], :3].astype(int) - 127
            lay = V['n'][t[sel][:,0], 3]
            print('room', ri, 'rec', k, 'type', rec[0], 'tris', int(sel.sum()), 'x', int(px[sel].min()), int(px[sel].max()), 'z', int(pz[sel].min()), int(pz[sel].max()), 'y', int(py[sel].min()), int(py[sel].max()), 'layers', sorted(set(lay.tolist()))[:8], 'normal sample', nrm[:3].tolist())
