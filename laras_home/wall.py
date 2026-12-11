import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import GAME, read_level
L = read_level(os.path.join(GAME,'1','DATA','GYM.PHD'))
T = read_trg(os.path.join(GAME,'1','DATA','GYM.TRG'), False)
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8)
V = np.frombuffer(blob, np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)]), nv, 8+ni*4)
ri = int(sys.argv[1]); X = float(sys.argv[2]); z0, z1 = float(sys.argv[3]), float(sys.argv[4]); y0, y1 = float(sys.argv[5]), float(sys.argv[6])
rm = L.rooms[ri]; tr = T['rooms'][ri]
print('room', ri, 'x', rm.x, 'z', rm.z)
for k in range(tr['n44']):
    rec = struct.unpack_from('<11i', tr['r44'], k*44)
    s, n = rec[5], rec[6]+rec[8]+rec[10]
    t = idx[s:s+n].reshape(-1,3)
    p = V['p'][t][:,:,:3].astype(float)  # (ntri,3,3)
    px = p[:,:,0] + rm.x; pz = p[:,:,2] + rm.z; py = p[:,:,1]
    near = (np.abs(px - X).max(1) < 300) & (pz.max(1) > z0 - 200) & (pz.min(1) < z1 + 200) & (py.max(1) > y0 - 100) & (py.min(1) < y1 + 100)
    if near.any():
        print(' rec', k, 'type', rec[0], 'near tris', int(near.sum()))
        for j in np.where(near)[0][:60]:
            print('   x', px[j].astype(int), 'y', py[j].astype(int), 'z', pz[j].astype(int), 'layer', V['n'][t[j],3])
print('classic faces near:')
for q in rm.quads + rm.tris:
    vs = q[:-1]
    P = [(rm.verts[v][0]+rm.x, rm.verts[v][1], rm.verts[v][2]+rm.z) for v in vs]
    if max(abs(p[0]-X) for p in P) < 300 and max(p[2] for p in P) > z0-200 and min(p[2] for p in P) < z1+200:
        print('  ', P, 'tex', q[-1])
for ix in range(rm.nx):
    for iz in range(rm.nz):
        s = rm.sectors[ix*rm.nz+iz]
        wx = (rm.x//1024)+ix; wz = (rm.z//1024)+iz
        if abs(wx*1024 - X) <= 1024 and z0-1024 <= wz*1024 <= z1+1024:
            print('  sector', wx, wz, s)
