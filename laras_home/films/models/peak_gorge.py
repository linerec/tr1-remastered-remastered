"""Blue walls beyond the track, where the level has open sea: far scenery of one shot of the film before Caves (shot 1), in the place of the gate's 0 0 0."""
import importlib.util
import os

import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

_s = importlib.util.spec_from_file_location('film_peak_set', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'sets', 'peak.py'))
peak = importlib.util.module_from_spec(_s)
_s.loader.exec_module(peak)


WIDE = 150.                                            # metres to one picture


def sheet(x0, z0, x1, z1, seed, yaw=None):
    """one stretch of walls; yaw: turned about the track until what stood in the east stands there"""
    x, z, H = peak.crags(x0, z0, x1, z1, 2.4, seed)
    X, Z = np.meshgrid(x, z, indexing='ij')
    V = np.stack([X, H, Z], -1).reshape(-1, 3)
    F = peak.toward(V, peak.grid(len(x), len(z)), (0, 1, 0))
    F = F[(V[F][:, :, 1] > peak.SEA-4).any(1)]
    use, F = np.unique(F, return_inverse=True)
    V, F = V[use], F.reshape(-1, 3)
    # every face takes the picture from the side it looks to, none of them half from here and half from there
    a, b, d = V[F[:, 0]], V[F[:, 1]], V[F[:, 2]]
    fn = np.cross(b-a, d-a)
    fn /= np.maximum(np.linalg.norm(fn, axis=1), 1e-9)[:, None]
    ew = np.abs(fn[:, 0]) > np.abs(fn[:, 2])
    flat = np.abs(fn[:, 1]) > .62
    # snow only where it can lie broad: a single flat face among steep ones is no ledge, it looks like a sheet of paper
    k = np.nonzero(flat)[0]
    link = coo_matrix((np.ones(3*len(k)), (F[k].ravel(), np.repeat(np.arange(len(k)), 3)+len(V))), shape=(len(V)+len(k),)*2)
    _, part = connected_components(link, directed=False)
    part = part[len(V):]
    flat[k] = np.bincount(part)[part] >= 60
    N = np.zeros_like(V)
    for k in range(3):
        np.add.at(N, F[:, k], np.cross(b-a, d-a))
    N /= np.maximum(np.linalg.norm(N, axis=1), 1e-9)[:, None]
    W = V[F].reshape(-1, 3)
    N = N[F].reshape(-1, 3)
    e = np.repeat(ew, 3)
    # the beds dip, and nothing repeats at the height one looks at
    u = np.where(e, W[:, 2], W[:, 0])
    uv = np.stack([u+.22*W[:, 1], -W[:, 1]+.17*u], 1)/WIDE
    V, F = W, np.arange(len(W)).reshape(-1, 3)
    if yaw is not None:
        c, q = np.sin(np.radians(yaw)), np.cos(np.radians(yaw))
        p, r = V[:, 0]-16, V[:, 2]-24
        V = np.stack([16+c*p-q*r, V[:, 1], 24+q*p+c*r], 1)
    return V, F, uv, flat


def walls():
    """in the east, and in the north, where the track comes from"""
    return [sheet(20, -140, 300, 190, 70), sheet(98, -84, 300, 120, 170, yaw=2.)]


def build(M):
    c, h = peak.crag_picture()
    M.material('crag', colour=c, high=h, rough=.85, relief=3.5, metres=WIDE)
    M.material('snow', colour=(.62, .68, .78), rough=.8)
    for V, F, uv, flat in walls():
        for word, k in (('crag', ~flat), ('snow', flat)):
            use, f = np.unique(F[k], return_inverse=True)
            M.mesh(V[use], f.reshape(-1, 3), word, uv=uv[use], smooth_=60)
