import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import read_level
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
L = read_level(os.path.join(here, 'build', 'GYM.PHD')); T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False)
VDT = np.dtype([('p','<i2',4),('n','u1',4),('l','u1',4),('c','u1',4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
tris, owner, lays, rty = [], [], [], []
for r, rm in enumerate(L.rooms):
    tr = T['rooms'][r]
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        q = idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]].reshape(-1, 3)
        p = V['p'][q][:, :, :3].astype(np.float64)
        p[:, :, 0] += rm.x; p[:, :, 2] += rm.z
        tris.append(p); owner.append(np.full(len(p), r)); lays.append(V['n'][q[:, 0], 3]); rty.append(np.full(len(p), rec[0]))
P = np.concatenate(tris); O = np.concatenate(owner); LY = np.concatenate(lays); RT = np.concatenate(rty)
cam = np.array([float(a) for a in sys.argv[1:4]]); tgt = np.array([float(a) for a in sys.argv[4:7]])
yaw, pitch = float(sys.argv[7]), float(sys.argv[8])
f = tgt - cam; f[1] = 0; f /= np.linalg.norm(f)
up = np.array([0, -1.0, 0]); right = np.cross(up, f)
v0, e1, e2 = P[:, 0], P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]
a, b = np.radians(yaw), np.radians(pitch)
d = np.cos(b) * (np.cos(a) * f + np.sin(a) * right) + np.sin(b) * up
h = np.cross(d, e2); det = np.einsum('ij,ij->i', e1, h)
ok = np.abs(det) > 1e-9
inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
s = cam - v0; u = np.einsum('ij,ij->i', s, h) * inv
qv = np.cross(s, e1); v = np.einsum('j,ij->i', d, qv) * inv
t = np.einsum('ij,ij->i', e2, qv) * inv
hit = ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1)
for j in np.where(hit)[0][np.argsort(t[hit])][:12]:
    pt = cam + d * t[j]; l = int(LY[j])
    print('room %3d  t %6d  at x %6d y %6d z %6d  layer %3d id %s  rectype %d  facing %s' % (O[j], t[j], pt[0], pt[1], pt[2], l, T['ids'][l - 1] if 0 < l <= len(T['ids']) else 'eng', RT[j], 'toward' if det[j] * 1 < 0 else 'away'))
