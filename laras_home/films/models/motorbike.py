"""Lara's own motorbike (laras_home/bike, the cafe racer of her house) as a film model. 0 on the ground between the axles, ahead +z, metres.

Bones: body (hinged where the rear tyre stands, so that `wheelie` can lift it), fork, front, rear. Spots: seat (her feet's middle, as the riding takes have it),
rear, front, lamp. The wheels turn by `spin bike.front 900` (turns a minute).
"""
import importlib.util
import os
import sys

import numpy as np

SIDE = 512
U = 434.
FLAT = dict(paint=(34, 17, 92, .16, .35), chrome=(150, 152, 156, .10, .95), alu=(120, 121, 124, .30, .8), cast=(105, 106, 110, .55, .6), enamel=(20, 19, 23, .20, .1), steel=(100, 100, 104, .34, .85), rubber=(16, 16, 17, .85, 0.),
            leather=(30, 28, 29, .55, 0.), spring=(140, 142, 146, .15, .9), amber=(230, 110, 26, .2, 0.))
AXLE = 322.0


def _bike():
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'bike')
    sys.path.insert(0, here)
    out = []
    for n in ('model', 'texture'):
        s = importlib.util.spec_from_file_location('bike_'+n, os.path.join(here, n+'.py'))
        q = importlib.util.module_from_spec(s)
        if n == 'texture':
            sys.modules['model'] = out[0]
        s.loader.exec_module(q)
        out.append(q)
    sys.path.remove(here)
    return out


def build(M):
    bike, tex = _bike()
    B = bike.build()
    N = B.corner_normals()
    at = np.asarray(tex.atlas())
    M.material('atlas', np.clip(at[..., :3].astype(float)*2.1, 0, 255).astype(np.uint8), rough=.4)
    for n, (r, g, b, rough, metal) in FLAT.items():
        M.material(n, tuple((np.array([r, g, b])/255.)**2.2), rough=rough, metal=metal)
    piv = np.array([bike.PIVOTS[k] for k in range(5)], float)*(1, -1, 1)/U
    rear = np.array([0, 0, -AXLE/U])
    M.bone('body', at=rear)
    for name, k in (('fork', 1), ('front', 2), ('rear', 3), ('stand', 4)):
        M.bone(name, 'body' if name != 'front' else 'fork', at=piv[k]-(rear if name != 'front' else piv[1]))
    names = {0: 'body', 1: 'fork', 2: 'front', 3: 'rear', 4: 'stand'}
    P = np.asarray(B.V, float)[np.asarray(B.F)]*(1, -1, 1)/U
    n = np.asarray(N, float)*(1, -1, 1)
    fn = -np.cross(P[:, 1]-P[:, 0], P[:, 2]-P[:, 0])
    back = (fn*n.sum(1)).sum(1) < 0
    P[back], n[back] = P[back][:, ::-1], n[back][:, ::-1]
    uv = np.array(B.uv, float)
    uv[back] = uv[back][:, ::-1]
    mat, bone = np.asarray(B.mat), np.asarray(B.bone)
    for m in np.unique(mat):
        for b in np.unique(bone[mat == m]):
            q = (mat == m) & (bone == b)
            v, w, t = P[q].reshape(-1, 3), n[q].reshape(-1, 3), uv[q].reshape(-1, 2)
            t = np.where(np.isnan(t), 0, t)
            _, first, inv = np.unique(np.round(np.concatenate([v, w, t], 1), 5), axis=0, return_index=True, return_inverse=True)
            M.mesh(v[first], inv.reshape(-1, 3), m if m in FLAT else 'atlas', uv=t[first], N=w[first], bone=names[int(b)])
    x = (1., 0, 0)
    M.turns('wheelie', {'body': [(0, 0, x), (.5, -24, x), (1.4, -29, x), (2.1, -26, x)]})
    M.turns('steer', {'fork': [(0, 0, (0, 1., 0)), (.6, 18, (0, 1., 0)), (1.2, 0, (0, 1., 0))]})
    M.rest[M.bone_names.index('stand')][3:] = (np.sin(np.radians(40)), 0, 0, np.cos(np.radians(40)))                # folded up: she rides
    M.spot('seat', 'body', (0, 0, AXLE/U))
    M.spot('rear', 'body', (0, .06, -.12))
    M.spot('front', 'front', (0, 0, 0))
    M.spot('lamp', 'fork', (0, .02, .22))
