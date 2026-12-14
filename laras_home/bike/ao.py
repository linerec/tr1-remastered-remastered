"""Ambient occlusion per triangle corner, traced in Blender: blender --background --python ao.py -- MOTORBIKE.npz"""
import math
import sys

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

path = sys.argv[sys.argv.index('--') + 1]
D = dict(np.load(path))
V, F, N = D['V'], D['F'], D['N']
tree = BVHTree.FromPolygons([Vector(v) for v in V], [tuple(int(i) for i in f) for f in F])
K, REACH = 48, 190.0
k = np.arange(K) + 0.5                                       # cosine-weighted directions about +z
r, a = np.sqrt(k / K), k * math.pi * (3 - math.sqrt(5))
dirs = np.stack([r * np.cos(a), r * np.sin(a), np.sqrt(1 - r * r)], 1)
key, ao = {}, np.ones((len(F), 3))
P = V[F]
C = P.mean(1)
for f in range(len(F)):
    for c in range(3):
        n = N[f, c]; p = P[f, c]
        h = (tuple(np.round(p, 1)), tuple(np.round(n, 1)))
        if h not in key:
            t = np.cross(n, (0, 1, 0) if abs(n[1]) < 0.9 else (1, 0, 0)); t /= np.linalg.norm(t); b = np.cross(n, t)
            q = p * 0.97 + C[f] * 0.03 + n * 0.7               # a little inside the face, off its surface
            o, s = Vector(q), 0.0
            for w in dirs:
                d = t * w[0] + b * w[1] + n * w[2]
                hit = tree.ray_cast(o, Vector(d), REACH)
                far = REACH if hit[0] is None else hit[3]
                g = -q[1] / d[1] if d[1] > 1e-3 else 1e9          # the ground (y = 0) shades too
                if g < far and g < REACH:
                    s += 0.45 + 0.55 * (g / REACH)
                else:
                    s += min(1.0, far / REACH) ** 0.7 if hit[0] is not None else 1.0
            key[h] = s / K
        ao[f, c] = key[h]
D['ao'] = np.clip((ao - 0.08) / 0.80, 0, 1)
np.savez_compressed(path, **D)
print('ao', len(key), 'points', ao.min(), ao.mean(), ao.max())
