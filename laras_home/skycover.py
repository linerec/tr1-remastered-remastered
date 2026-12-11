"""Directional coverage of the TRG sky room: which azimuth/elevation rays from the origin hit a sky triangle.
Azimuth 0 = +z (north), 90 = +x (east). Elevation positive = up (-y). Arg: build|backup."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
here = os.path.dirname(os.path.abspath(__file__))
T = read_trg(os.path.join(here, sys.argv[1] if len(sys.argv) > 1 else 'build', 'GYM.TRG'), False)
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
blob = T['blob']; ni, nv = struct.unpack_from('<II', blob, 0)
idx = np.frombuffer(blob, '<u4', ni, 8); V = np.frombuffer(blob, VDT, nv, 8 + ni * 4)
sky = T['rooms'][-1]
rec = struct.unpack_from('<iffffiiiiii', sky['r44'], 0)
q = idx[rec[5]:rec[5] + rec[6]].reshape(-1, 3)
P = V['p'][q][:, :, :3].astype(float)
ids = [T['ids'][l - 1] for l in V['n'][q[:, 0], 3]]
v0, e1, e2 = P[:, 0], P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]
print('elev\\az ' + ''.join('%-6d' % a for a in range(0, 360, 30)))
for el in range(60, -45, -5):
    row = ''
    for az in range(0, 360, 5):
        a, b = np.radians(az), np.radians(el)
        d = np.array([np.cos(b) * np.sin(a), -np.sin(b), np.cos(b) * np.cos(a)])
        h = np.cross(d, e2); det = np.einsum('ij,ij->i', e1, h)
        ok = np.abs(det) > 1e-9; inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
        s = -v0; u = np.einsum('ij,ij->i', s, h) * inv
        qv = np.cross(s, e1); v = np.einsum('j,ij->i', d, qv) * inv
        t = np.einsum('ij,ij->i', e2, qv) * inv
        hit = ok & (u >= -1e-6) & (v >= -1e-6) & (u + v <= 1 + 1e-6) & (t > 0)
        if not hit.any():
            row += '.'
        else:
            j = np.where(hit)[0][np.argmin(t[hit])]
            row += '%x' % ((ids[j] - 2000) % 16) if ids[j] < 2012 else ('j' if ids[j] < 2019 else 'J')
    print('%4d    %s' % (el, row))
