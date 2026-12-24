"""Small tools for meshes: shapes as numbers in a box of points and their skin, cutting, sorting, simplifying. Metres."""
import ctypes
import os

import numba as nb
import numpy as np

LIB = None


def ease(x, a, b):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def normals(v, t):
    n = np.cross(v[t[:, 1]]-v[t[:, 0]], v[t[:, 2]]-v[t[:, 0]])
    o = np.zeros_like(v)
    for k in range(3):
        for a in range(3):
            o[:, a] += np.bincount(t[:, k], n[:, a], len(v))
    return o/np.maximum(np.linalg.norm(o, axis=1, keepdims=True), 1e-12)


class Space:
    """A box of points a step apart, in which shapes are numbers: below nothing is inside."""

    def __init__(self, lo, hi, step):
        self.lo, self.step = np.asarray(lo, float), step
        self.n = np.ceil((np.asarray(hi, float)-self.lo)/step).astype(int)+1
        self.p = np.stack(np.meshgrid(*[self.lo[k]+step*np.arange(self.n[k]) for k in range(3)], indexing='ij'), -1)
        self.x, self.y, self.z = self.p[..., 0], self.p[..., 1], self.p[..., 2]


    def skin(self, f, coarser=1):
        """The surface where f changes sign, outside up."""
        f = f[::coarser, ::coarser, ::coarser].astype(np.float64)
        idx = np.full(f.shape, -1, np.int64)
        n = int(((f[1:] < 0) != (f[:-1] < 0)).sum()+((f[:, 1:] < 0) != (f[:, :-1] < 0)).sum()+((f[:, :, 1:] < 0) != (f[:, :, :-1] < 0)).sum())+16
        vs, qs = np.zeros((n, 3)), np.zeros((n, 4), np.int64)
        nv, nq = _nets(f, idx, vs, qs)
        v, q = self.lo+vs[:nv]*self.step*coarser, qs[:nq]
        return v, np.concatenate([q[:, [0, 1, 2]], q[:, [0, 2, 3]]])


def merge(a, b, k):
    """The nearer of two surfaces, rounded where they meet."""
    h = np.clip(.5+.5*(b-a)/k, 0, 1)
    return b*(1-h)+a*h-k*h*(1-h)


@nb.njit(cache=True)
def _nets(f, idx, vs, qs):
    nx, ny, nz = f.shape
    nv = nq = 0
    for x in range(nx-1):
        for y in range(ny-1):
            for z in range(nz-1):
                c = 0.
                px = py = pz = 0.
                for a in range(12):
                    ax = a//4
                    b0, b1 = a & 1, a >> 1 & 1
                    if ax == 0:
                        p, q = (x, y+b0, z+b1), (x+1, y+b0, z+b1)
                    elif ax == 1:
                        p, q = (x+b0, y, z+b1), (x+b0, y+1, z+b1)
                    else:
                        p, q = (x+b0, y+b1, z), (x+b0, y+b1, z+1)
                    u, v = f[p], f[q]
                    if (u < 0) != (v < 0):
                        t = u/(u-v)
                        px += p[0]+t*(q[0]-p[0])
                        py += p[1]+t*(q[1]-p[1])
                        pz += p[2]+t*(q[2]-p[2])
                        c += 1
                if c > 0:
                    vs[nv, 0], vs[nv, 1], vs[nv, 2] = px/c, py/c, pz/c
                    idx[x, y, z] = nv
                    nv += 1
    for x in range(1, nx-1):
        for y in range(1, ny-1):
            for z in range(1, nz-1):
                a = f[x, y, z] < 0
                for ax in range(3):
                    if ax == 0:
                        b = f[x+1, y, z] < 0
                        q = (idx[x, y-1, z-1], idx[x, y, z-1], idx[x, y, z], idx[x, y-1, z])
                    elif ax == 1:
                        b = f[x, y+1, z] < 0
                        q = (idx[x-1, y, z-1], idx[x-1, y, z], idx[x, y, z], idx[x, y, z-1])
                    else:
                        b = f[x, y, z+1] < 0
                        q = (idx[x-1, y-1, z], idx[x, y-1, z], idx[x, y, z], idx[x-1, y, z])
                    if a != b:
                        for k in range(4):
                            qs[nq, k] = q[k] if a else q[3-k]
                        nq += 1
    return nv, nq


def clip(v, t, g, *more):
    """Keeps what has g > 0; the cut runs exactly along g = 0. more: values of the corners to carry along."""
    g = np.asarray(g, float).copy()
    g[np.abs(g) < 1e-9] = 1e-9
    a = g[t] > 0
    k = a.sum(1)
    out, new, cut = [t[k == 3]], [], {}
    vs, ms = [v], [[m] for m in more]
    n = len(v)

    def cross(i, j):
        nonlocal n
        key = (min(i, j), max(i, j))
        if key not in cut:
            s = g[i]/(g[i]-g[j])
            new.append((i, j, s))
            cut[key] = n
            n += 1
        return cut[key]
    for tri, s in zip(t[(k == 1) | (k == 2)], a[(k == 1) | (k == 2)]):
        r = int(np.flatnonzero(s if s.sum() == 1 else ~s)[0])
        p, q, w = tri[r], tri[(r+1) % 3], tri[(r+2) % 3]
        x, y = cross(p, q), cross(p, w)
        out.append(np.array([[p, x, y]] if s.sum() == 1 else [[x, q, w], [x, w, y]]))
    if new:
        i, j, s = np.array([c[0] for c in new]), np.array([c[1] for c in new]), np.array([c[2] for c in new])[:, None]
        vs.append(v[i]*(1-s)+v[j]*s)
        for m, l in zip(more, ms):
            z = s if m.ndim > 1 else s[:, 0]
            l.append(m[i]*(1-z)+m[j]*z)
    return tidy(np.concatenate(vs), np.concatenate(out), *[np.concatenate(l) for l in ms])


def tidy(v, t, *more):
    t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
    used = np.zeros(len(v), bool)
    used[t] = True
    new = np.cumsum(used)-1
    return (v[used], new[t])+tuple(m[used] for m in more)


def pieces(t, n):
    """Which connected piece each corner belongs to, the largest first."""
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    k, l = connected_components(coo_matrix((np.ones(len(t)*2), (np.r_[t[:, 0], t[:, 1]], np.r_[t[:, 1], t[:, 2]])), shape=(n, n)), directed=False)
    order = np.argsort(-np.bincount(l, minlength=k))
    rank = np.empty(k, int)
    rank[order] = np.arange(k)
    return rank[l]


def edges(t):
    e = np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), 1)
    o = np.concatenate([t[:, 2], t[:, 0], t[:, 1]])
    order = np.lexsort((e[:, 1], e[:, 0]))
    e, o = e[order], o[order]
    same = (e[1:] == e[:-1]).all(1)
    first = np.r_[True, ~same]
    pair = np.flatnonzero(same)
    border = np.zeros(len(e), bool)
    border[first] = True
    border[pair] = False
    return e[first], np.stack([o[pair], o[pair+1]], 1), e[border & np.r_[~same, True]]


def relax(v, t, rounds, k=.5, fixed=None):
    e = edges(t)[0]
    n = len(v)
    deg = np.bincount(e.ravel(), minlength=n)[:, None]
    for _ in range(rounds):
        s = np.stack([np.bincount(e[:, 0], v[e[:, 1], a], n)+np.bincount(e[:, 1], v[e[:, 0], a], n) for a in range(v.shape[1])], 1)
        w = v+k*(s/np.maximum(deg, 1)-v)
        v = np.where(fixed[:, None], v, w) if fixed is not None else w
    return v


# ------------------------------------------------------------------------------------------------- fewer triangles
def lib():
    global LIB
    if LIB is None:
        LIB = ctypes.CDLL(os.environ.get('TRR_MESHOPT', 'meshopt.dll'))
        LIB.meshopt_simplifyWithAttributes.restype = ctypes.c_size_t
        LIB.meshopt_optimizeVertexFetchRemap.restype = ctypes.c_size_t
    return LIB


def fewer(v, t, a, weight, count, options=0, lock=None, error=.5):
    """meshoptimizer: at most count triangles over the same corners. a: attributes a collapse should not smear."""
    if len(t) <= count:
        return t
    L = lib()
    v, a = np.ascontiguousarray(v, np.float32), np.ascontiguousarray(a, np.float32)
    i = np.ascontiguousarray(t, np.uint32).ravel()
    out = np.zeros(len(i), np.uint32)
    w = np.broadcast_to(np.asarray(weight, np.float32), (a.shape[1],)).copy()
    k = None if lock is None else np.ascontiguousarray(lock, np.uint8)
    P = ctypes.c_void_p
    n = L.meshopt_simplifyWithAttributes(P(out.ctypes.data), P(i.ctypes.data), ctypes.c_size_t(len(i)), P(v.ctypes.data), ctypes.c_size_t(len(v)), ctypes.c_size_t(12),
                                         P(a.ctypes.data), ctypes.c_size_t(a.shape[1]*4), P(w.ctypes.data), ctypes.c_size_t(a.shape[1]),
                                         P(k.ctypes.data) if k is not None else None, ctypes.c_size_t(count*3), ctypes.c_float(error), ctypes.c_uint(options), None)
    return out[:n].reshape(-1, 3).astype(np.int64)


def order(t, n):
    """Triangles in the order the card's cache likes."""
    i = np.ascontiguousarray(t, np.uint32).ravel()
    out = np.zeros(len(i), np.uint32)
    P = ctypes.c_void_p
    lib().meshopt_optimizeVertexCache(P(out.ctypes.data), P(i.ctypes.data), ctypes.c_size_t(len(i)), ctypes.c_size_t(n))
    return out.reshape(-1, 3).astype(np.int64)
