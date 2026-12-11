"""Rays from a camera point: every HD triangle hit (room, rec, type, pass, ids, distance).
Args: x y z [az0 az1 step] [el0 el1 step]. TR axes: y down, azimuth 0 = +z, 90 = +x."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level
here = os.path.dirname(os.path.abspath(__file__))
a = [float(v) for v in sys.argv[1:]]
cam = np.array(a[0:3])
az0, az1, azs = a[3:6] if len(a) >= 6 else (0, 360, 10)
el0, el1, els = a[6:9] if len(a) >= 9 else (2, 26, 4)
T = read_trg(os.path.join(here, 'build', 'GYM.TRG'), False); L = read_level(os.path.join(here, 'build', 'GYM.PHD'))
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
tris, tag = [], []
info = []
for r, tr in enumerate(T['rooms'][:len(L.rooms)]):
    ox, oz = L.rooms[r].x, L.rooms[r].z
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        for ps, (s, c) in enumerate([(rec[5], rec[6]), (rec[7], rec[8]), (rec[9], rec[10])]):
            if c == 0:
                continue
            q = idx[s:s + c].reshape(-1, 3)
            p = V['p'][q][:, :, :3].astype(np.float64); p[:, :, 0] += ox; p[:, :, 2] += oz
            tris.append(p); tag.append(np.full(len(q), len(info)))
            ids = sorted(set(T['ids'][l - 1] for l in set(V['n'][q.ravel(), 3].tolist()) if 0 < l <= len(T['ids'])))
            info.append((r, k, rec[0], ps, ids[:6]))
P = np.concatenate(tris); TG = np.concatenate(tag)
v0, e1, e2 = P[:, 0], P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]
print('triangles', len(P))
hits = {}
for az in np.arange(az0, az1, azs):
    for el in np.arange(el0, el1, els):
        d = np.array([np.sin(np.radians(az)) * np.cos(np.radians(el)), -np.sin(np.radians(el)), np.cos(np.radians(az)) * np.cos(np.radians(el))])
        pv = np.cross(d, e2); det = (e1 * pv).sum(1)
        ok = np.abs(det) > 1e-9
        inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
        tv = cam - v0; u = (tv * pv).sum(1) * inv
        qv = np.cross(tv, e1); vv = (qv @ d) * inv; t = (qv * e2).sum(1) * inv
        m = ok & (u >= 0) & (vv >= 0) & (u + vv <= 1) & (t > 1)
        hl = sorted(zip(t[m], TG[m], np.sign(det[m])))
        seq = ' '.join('%s@%d%s' % ('%d.%d/t%d/p%d' % info[g][:4], tt, '+' if sg > 0 else '-') for tt, g, sg in hl[:4])
        print('az %5.1f el %4.1f: %s' % (az, el, seq or '-- nothing (sky)'))
        for tt, g, sg in hl:
            hits.setdefault(g, []).append((az, el, tt))
print()
for g, h in sorted(hits.items(), key=lambda x: -len(x[1])):
    print('%-28s ids %-34s rays %3d  dist %6.0f..%6.0f' % ('room %d rec %d type %d pass %d' % info[g][:4], info[g][4], len(h), min(x[2] for x in h), max(x[2] for x in h)))
