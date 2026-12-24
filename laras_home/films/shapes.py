"""Shapes for the films' sets and models: a Bag of triangles by material. Metres, x right, y up, z away; pictures laid on in repeats (0..1 is once)."""
import math
import numpy as np


class Bag:
    def __init__(self):
        self.parts = {}                     # material -> [V], [F], [UV], [C]
        self.size = {}                      # material -> metres one picture covers

    def _put(self, m, V, F, UV, C):
        p = self.parts.setdefault(m, [[], [], [], [], 0])
        V = np.asarray(V, float)
        C = np.broadcast_to(np.asarray(C, float), (len(V), 3)) if np.ndim(C) < 2 else np.asarray(C, float)
        p[0].append(V); p[1].append(np.asarray(F, np.int64)+p[4]); p[2].append(np.asarray(UV, float)); p[3].append(C); p[4] += len(V)

    def tri(self, m, V, F, uv=None, tint=(1, 1, 1), metres=None):
        """any triangles; without uv the picture lies on from the side a face looks to, `metres` wide"""
        V, F = np.asarray(V, float), np.asarray(F, np.int64)
        if uv is not None:
            return self._put(m, V, F, uv, tint)
        n = np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
        a = np.abs(n).argmax(1)
        P = V[F].reshape(-1, 3)
        k = np.repeat(a, 3)
        s = metres or self.size.get(m, 1.)
        uv = np.where((k == 0)[:, None], np.stack([P[:, 2], -P[:, 1]], 1), np.where((k == 1)[:, None], P[:, [0, 2]], np.stack([P[:, 0], -P[:, 1]], 1)))/s
        C = np.repeat(np.asarray(tint, float)[F].reshape(-1, 3)[None], 1, 0)[0] if np.ndim(tint) == 2 else tint
        self._put(m, P, np.arange(len(P)).reshape(-1, 3), uv, C)

    def quad(self, m, A, B, C, D, uv=None, tint=(1, 1, 1)):
        self.tri(m, [A, B, C, D], [(0, 1, 2), (0, 2, 3)], uv, tint)

    def grid(self, m, P, uv=None, tint=(1, 1, 1), close=False, metres=None):
        """P: rows x columns x 3; close: the last column joins the first (give it once)"""
        P = np.asarray(P, float)
        if close:
            P = np.concatenate([P, P[:, :1]], 1)
            if np.ndim(tint) == 3: tint = np.concatenate([tint, tint[:, :1]], 1)
        h, w = P.shape[:2]
        if uv is None:
            s = metres or self.size.get(m, 1.)
            du = np.linalg.norm(np.diff(P, axis=1), axis=2).mean(0); dv = np.linalg.norm(np.diff(P, axis=0), axis=2).mean(1)
            u, v = np.r_[0, np.cumsum(du)], np.r_[0, np.cumsum(dv)]
            if close: u = u*max(1, round(u[-1]/s))/max(u[-1], 1e-9)*s
            uv = np.stack(np.broadcast_arrays(u[None], v[:, None]), -1)/s
        i = (np.arange(h-1)[:, None]*w+np.arange(w-1)[None]).ravel()
        F = np.concatenate([np.stack([i, i+1, i+w+1], 1), np.stack([i, i+w+1, i+w], 1)])
        self._put(m, P.reshape(-1, 3), F, np.asarray(uv).reshape(-1, 2), tint if np.ndim(tint) == 1 else np.asarray(tint).reshape(-1, 3))

    def box(self, m, lo, hi, tint=(1, 1, 1), at=None, turn=0., skip='', metres=None):
        """from lo to hi; at, turn: then turned about y (degrees, 0 looks along z) and set down"""
        (x0, y0, z0), (x1, y1, z1) = lo, hi
        q = {'f': [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], 'b': [(x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)],
             'l': [(x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)], 'r': [(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)],
             'u': [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], 'd': [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)]}
        s = metres or self.size.get(m, 1.)
        for k, p in q.items():
            if k in skip: continue
            p = np.array(p, float)
            uv = (p[:, [2, 1]] if k in 'lr' else p[:, [0, 1]] if k in 'fb' else p[:, [0, 2]])*(1, -1 if k not in 'ud' else 1)/s
            if at is not None: p = turned(p, turn)+np.asarray(at, float)
            self.tri(m, p, [(0, 1, 2), (0, 2, 3)], uv, tint)

    def tube(self, m, path, r, n=8, tint=(1, 1, 1), cap=True, close=False, metres=None):
        p = np.asarray(path, float); r = np.broadcast_to(np.asarray(r, float), (len(p),))
        t = np.gradient(p, axis=0) if not close else np.roll(p, -1, 0)-np.roll(p, 1, 0)
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-9)
        a = np.cross((0, 1, 0) if abs(t[0][1]) < .9 else (1, 0, 0), t[0]); a /= np.linalg.norm(a)
        w = np.linspace(0, 2*math.pi, n, endpoint=False); G = np.empty((len(p), n, 3))
        for i in range(len(p)):
            a = a-t[i]*(a@t[i]); a /= np.linalg.norm(a); b = np.cross(t[i], a)
            G[i] = p[i]+r[i]*(np.cos(w)[:, None]*a+np.sin(w)[:, None]*b)
        if close: G = np.concatenate([G, G[:1]])
        self.grid(m, G, tint=tint, close=True, metres=metres)
        if cap and not close:
            for g in (G[0], G[-1]):
                self.tri(m, np.concatenate([g, g.mean(0, keepdims=True)]), [(i, (i+1) % n, n) for i in range(n)], tint=tint, metres=metres)

    def lathe(self, m, profile, n=24, at=(0, 0, 0), tint=(1, 1, 1), metres=None, axis='y'):
        """profile: (radius, height) upwards"""
        q = np.asarray(profile, float); w = np.linspace(0, 2*math.pi, n, endpoint=False)
        G = np.stack([q[:, :1]*np.cos(w), np.broadcast_to(q[:, 1:], (len(q), n)), q[:, :1]*np.sin(w)], -1)
        if axis == 'z': G = G[..., [0, 2, 1]]
        if axis == 'x': G = G[..., [1, 0, 2]]
        self.grid(m, G+np.asarray(at, float), close=True, tint=tint, metres=metres)

    def add(self, other, at=(0, 0, 0), turn=0., scale=1., matrix=None):
        for m, (V, F, UV, C, _) in other.parts.items():
            V = np.concatenate(V)*np.asarray(scale, float)
            V = V@np.asarray(matrix).T if matrix is not None else turned(V, turn)
            b = 0
            FF = []
            for f, v in zip(F, V if False else [None]*len(F)): FF.append(f)
            self._put(m, V+np.asarray(at, float), np.concatenate(FF), np.concatenate(UV), np.concatenate(C))
        return self

    def out(self):
        """material -> V, F, UV, tint"""
        return {m: (np.concatenate(p[0]), np.concatenate(p[1]), np.concatenate(p[2]), np.concatenate(p[3])) for m, p in self.parts.items()}


def turned(p, deg):
    """about y; 0 looks along z, 90 along x"""
    if not deg: return np.asarray(p, float)
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    p = np.asarray(p, float)
    return np.stack([p[..., 0]*c+p[..., 2]*s, p[..., 1], -p[..., 0]*s+p[..., 2]*c], -1)


def spline(pts, step):
    """Catmull-Rom through points, sampled every `step` metres (over the first two or three numbers alike)"""
    P = np.asarray(pts, float); E = np.vstack([2*P[0]-P[1], P, 2*P[-1]-P[-2]]); d = []
    t = np.linspace(0, 1, 60, endpoint=False)[:, None]
    for i in range(1, len(E)-2):
        a, b, c, e = E[i-1:i+3]
        d.append(.5*(2*b+(c-a)*t+(2*a-5*b+4*c-e)*t*t+(3*b-a-3*c+e)*t**3))
    d = np.concatenate(d+[P[-1:]]); s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(d[:, :2] if step < 0 else d, axis=0), axis=1))]
    g = np.linspace(0, s[-1], max(2, int(round(s[-1]/abs(step)))+1))
    return np.stack([np.interp(g, s, d[:, k]) for k in range(d.shape[1])], 1), g


def lin(r, g, b):
    """a colour as painters name it, 0..255, to the light it gives back, 0..1"""
    return tuple(round((v/255)**2.2, 4) for v in (r, g, b))


def smooth(x): x = np.clip(x, 0, 1); return x*x*(3-2*x)


def rough(P, seed, size, high):
    """smooth noise for any points: a few waves of random ways, about -1..1 times high"""
    r = np.random.default_rng(seed); P = np.asarray(P, float); o = np.zeros(P.shape[:-1]); a = 1.; f = 2*math.pi/size
    for k in range(4):
        for j in range(5):
            w = r.normal(size=P.shape[-1]); w /= np.linalg.norm(w); o += a*np.sin(P@w*f*(1+.3*r.random())+r.random()*6.283)
        a *= .5; f *= 2.03
    return o/3.4*high


def eye(B, c, look, r, ball, slit, lid=None, open_=(.52, .40), wide=.86, glint=None, metres=.5):
    """a beast's eye at c that looks along `look`: a ball with bright, dark and black rings (one material `ball` in tints), an upright slit, lids that meet in two corners (wide: radians), a wet point"""
    c, o = np.asarray(c, float), np.asarray(look, float); o = o/np.linalg.norm(o); w = np.cross((0, 1., 0), o); w /= np.linalg.norm(w); v = np.cross(o, w); n = 28; a = np.linspace(0, 2*math.pi, n, endpoint=False)
    at = lambda t, q, k=1.: c+r*k*(o*math.cos(t)+(w*math.cos(q)+v*math.sin(q))*math.sin(t))
    for t0, t1, tone in ((0, .30, (1, 1, 1)), (.30, .52, (.52, .40, .30)), (.52, .64, (.10, .07, .06)), (.64, 1.7, (.30, .24, .20))):
        B.grid(ball, np.array([[at(max(t, 1e-3), q) for q in a] for t in np.linspace(t1, t0, 4)]), close=True, metres=metres, tint=tone)
    y = np.linspace(-1, 1, 15); x = .19*(1-y*y)+.004                       # the slit, pointed above and below
    B.grid(slit, np.array([[c+r*1.015*(o*math.sqrt(1-(s_*k)**2-(.60*e)**2)+w*s_*k+v*.60*e) for e, k in zip(y, x)] for s_ in (-1, -.4, .4, 1)]), metres=metres)
    if glint: B.lathe(glint, [(0, .05*r), (.055*r, .03*r), (.09*r, -.02*r)], 10, at=at(.40, 2.1, 1.0))
    if lid:
        q = np.linspace(-1.5, 1.5, 25); gap = np.clip(np.cos(q*math.pi/2/wide), 0, 1)**.65*(np.abs(q) < wide)
        on = lambda p_, q_, k: c+r*k*(o*math.cos(p_)*math.cos(q_)+w*math.cos(p_)*math.sin(q_)+v*math.sin(p_))
        for sg, h in ((1, open_[0]), (-1, open_[1])):
            e = np.maximum(gap*h, .0); B.grid(lid, np.array([[on(sg*(e_+(1.45-e_)*u), q_, 1.13) for q_, e_ in zip(q, e)] for u in np.linspace(0, 1, 8)]), metres=metres)
            i = np.abs(q) < wide+.13; B.tube(lid, [on(sg*e_, q_, 1.10) for q_, e_ in zip(q[i], e[i])], .085*r, 6, metres=metres)      # the lid's thick edge
