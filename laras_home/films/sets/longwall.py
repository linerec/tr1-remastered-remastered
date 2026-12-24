"""The Wall for the films: a run of it over any hills, its watchtowers. Grey brick on a footing of ashlar, battlements on the outer side, a plain breast wall on the inner one."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
from shapes import Bag, spline, turned                      # noqa: E402

WIDE, HIGH = 5.6, 7.4                                       # over the walk; from the ground to it
PARAPET, MERLON, GAP, TALL = .95, 1.55, .52, .85            # breast wall; a merlon's length, the gap, its height over the breast wall
THICK = .48


class Run:
    """pts: (x, z, ground) keys. ground(x, z) may be given afterwards for the footing."""
    def __init__(self, pts, high=HIGH, wide=WIDE, outer=-1):
        p, self.s = spline([(x, z, y) for x, z, y in pts], 1.)
        self.c, self.g = p[:, :2], p[:, 2]
        k = np.hanning(25); k /= k.sum()
        self.g = np.convolve(np.pad(self.g, 12, mode='edge'), k, 'valid')
        self.y = self.g+high
        t = np.gradient(self.c, axis=0); self.t = t/np.linalg.norm(t, axis=1, keepdims=True)
        self.n = np.stack([self.t[:, 1], -self.t[:, 0]], 1)*outer*-1     # to the outer side
        self.high, self.wide = high, wide

    def at(self, i, off, y):
        """points beside the line at samples i"""
        q = self.c[i]+self.n[i]*np.asarray(off, float)[..., None] if np.ndim(off) else self.c[i]+self.n[i]*off
        return np.stack([q[..., 0], np.broadcast_to(y, q.shape[:-1]), q[..., 1]], -1)

    def build(self, B, a=0, b=None, brick='wall_brick', flag='wall_flag', foot='ashlar'):
        i = np.arange(a, len(self.c) if b is None else b); s = self.s[i]; y = self.y[i]; W = self.wide/2
        size = 1.6
        def strip(m, o0, y0, o1, y1, v0, v1, metres):
            P = np.stack([self.at(i, np.full(len(i), o0) if np.ndim(o0) == 0 else o0, y0), self.at(i, np.full(len(i), o1) if np.ndim(o1) == 0 else o1, y1)])
            uv = np.stack([np.stack([s, np.broadcast_to(v0, s.shape)], -1), np.stack([s, np.broadcast_to(v1, s.shape)], -1)])/metres
            B.grid(m, P, uv)
        down = self.high+4.                                 # it goes on into the hill
        bat = .07
        for side in (1, -1):
            strip(foot, side*(W+bat*down+.10), y-down, side*(W+bat*(self.high-1.3)+.10), y-self.high+1.3, down, self.high-1.3, 3.)
            strip(foot, side*(W+bat*(self.high-1.3)+.10), y-self.high+1.3, side*(W+bat*(self.high-1.3)), y-self.high+1.34, .2, 0., 3.)
            strip(brick, side*(W+bat*(self.high-1.3)), y-self.high+1.34, side*W, y-.32, self.high-1.34, .32, size)
            # the string course: two courses that stand out
            strip(brick, side*W, y-.32, side*(W+.14), y-.28, .1, 0, size); strip(brick, side*(W+.14), y-.28, side*(W+.14), y-.04, .24, 0, size); strip(brick, side*(W+.14), y-.04, side*W, y, .14, 0, size)
        strip(flag, W, y, -W, y, 0, self.wide, 2.)
        # breast walls
        for side, tall in ((1, PARAPET), (-1, .92)):
            strip(brick, side*W, y, side*W, y+tall, tall, 0, size); strip(brick, side*(W-THICK), y+tall, side*(W-THICK), y, 0, tall, size)
            strip(flag, side*W, y+tall, side*(W-THICK), y+tall, 0, THICK, 2.)
        # merlons, each level, stepping down with the hill
        L = self.s[-1]; k = 0; d = MERLON+GAP; lo, hi = self.s[i[0]], self.s[i[-1]]
        f = lambda q, x: np.interp(q, self.s, x)
        while k*d+MERLON < hi:
            q0, q1 = k*d, k*d+MERLON; k += 1
            if q0 < lo: continue
            qm = (q0+q1)/2
            c, n = np.array([f(qm, self.c[:, 0]), f(qm, self.c[:, 1])]), np.array([f(qm, self.n[:, 0]), f(qm, self.n[:, 1])]); n /= np.linalg.norm(n)
            ya, yb = f(q0, self.y), f(q1, self.y); top = max((ya+yb)/2, min(ya, yb)+.25)+PARAPET+TALL; low = min(ya, yb)+PARAPET-.02
            turn = math.degrees(math.atan2(n[0], n[1])); m = c+n*(W-THICK/2)
            B.box(brick, (-MERLON/2, low, -THICK/2), (MERLON/2, top-.09, THICK/2), at=(m[0], 0, m[1]), turn=turn, skip='du', metres=size)
            B.box(flag, (-MERLON/2-.04, top-.09, -THICK/2-.05), (MERLON/2+.04, top, THICK/2+.05), at=(m[0], 0, m[1]), turn=turn, metres=2.)
            B.box('dark', (-.11, low+.18, THICK/2-.01), (.11, low+.46, THICK/2+.012), at=(m[0], 0, m[1]), turn=turn, skip='fdu')          # the loophole

    def pieces(self, S, name='run', long=8., **k):
        """the whole run as things of the set, each in its own axes (x along the Wall), so that the courses lie level and go on from piece to piece"""
        from facing import emit
        n = max(1, int(round(self.s[-1]/long))); e = np.rint(np.linspace(0, len(self.c)-1, n+1)).astype(int)
        for a, b in zip(e[:-1], e[1:]):
            B = Bag(); self.build(B, a, b+1, **k); t = self.c[b]-self.c[a]; yaw = math.degrees(math.atan2(-t[1], t[0])); o = np.array([self.c[a][0], 0, self.c[a][1]]); shift = np.array([self.s[a] % 48., 0, 0]); L = Bag()
            for m, p in B.parts.items(): L.parts[m] = [[turned(np.concatenate(p[0])-o, -yaw)+shift], [np.concatenate(p[1])], [np.concatenate(p[2])], [np.concatenate(p[3])], p[4]]
            q = o-turned(shift, yaw); emit(S, f'{name}{a}', L, q, yaw)

    def where(self, s):
        """walk's middle, height, heading at s metres"""
        f = lambda x: float(np.interp(s, self.s, x))
        return f(self.c[:, 0]), f(self.y), f(self.c[:, 1]), math.degrees(math.atan2(f(self.t[:, 0]), f(self.t[:, 1])))


def tower(B, x, y, z, turn=0., wide=10.6, high=6.2, below=14., brick='wall_brick', flag='wall_flag', foot='ashlar', hut=True):
    """a watchtower standing on the Wall: y is the walk's height"""
    T = Bag(); T.size = B.size; h = wide/2; bat = .05; size = 1.6
    def ring(r0, y0, r1, y1, m, v0, v1, metres):
        for k in range(4):
            a = turned(np.array([(-r0, y0, -r0), (r0, y0, -r0), (r1, y1, -r1), (-r1, y1, -r1)]), 90*k)
            T.tri(m, a, [(0, 1, 2), (0, 2, 3)], np.array([(-r0, v0), (r0, v0), (r1, v1), (-r1, v1)])/metres)
    ring(h+bat*below, -below, h+bat*3, -3, foot, below, 3, 3.)
    # each face with three arched openings: the wall round them cut by hand
    top = high
    ring(h+bat*3, -3, h, 0, brick, 3, 0, size)
    aw, ab, ah = .62, 1.0, 1.35
    cx = (-2.9, 0., 2.9)
    th = np.linspace(0, math.pi, 9)
    for k in range(4):
        P = lambda a, b_: turned(np.array([a, b_, -h]), 90*k)
        V, F, U = [], [], []
        def q(x0, y0, x1, y1):
            b = len(V); V.extend([P(x0, y0), P(x1, y0), P(x1, y1), P(x0, y1)]); U.extend([(x0, -y0), (x1, -y0), (x1, -y1), (x0, -y1)]); F.extend([(b, b+1, b+2), (b, b+2, b+3)])
        q(-h, 0, h, ab); xs = [-h]
        for c in cx: xs += [c-aw, c+aw]
        xs.append(h); yt = ab+ah+aw+.05
        for a in range(0, len(xs), 2): q(xs[a], ab, xs[a+1], yt)
        q(-h, yt, h, top)
        for c in cx:
            arch = [(c+aw*math.cos(t), ab+ah+aw*math.sin(t)) for t in th]
            for j in range(8):
                (x0, y0), (x1, y1) = arch[j], arch[j+1]; b = len(V)
                V.extend([P(x0, y0), P(x1, y1), P(x1, yt), P(x0, yt)]); U.extend([(x0, -y0), (x1, -y1), (x1, -yt), (x0, -yt)]); F.extend([(b, b+1, b+2), (b, b+2, b+3)])
            rim = np.array([(c-aw, ab), (c+aw, ab)]+arch); rim = np.concatenate([rim, rim[:1]])
            back = np.array([[turned(np.array([p[0], p[1], -h+e]), 90*k) for p in rim] for e in (0, .7)])
            T.grid(brick, back, metres=size)
            T.tri('dark', [turned(np.array([p[0], p[1], -h+.7]), 90*k) for p in rim[:-1]], [(0, i, i+1) for i in range(1, len(rim)-2)])
        T.tri(brick, V, F, np.array(U)/size)
    ring(h, top, h+.18, top+.05, brick, .2, 0, size); ring(h+.18, top+.05, h+.18, top+.32, brick, .3, 0, size); ring(h+.18, top+.32, h, top+.36, brick, .2, 0, size)
    T.box(flag, (-h, top+.30, -h), (h, top+.36, h), skip='lrfb', metres=2.)
    for k in range(4):
        for a in np.linspace(-h+.95, h-.95, 6):
            T.add(_merlon(T, a, top+.36, -h+.25, brick, flag), turn=90*k)
        T.add(_breast(T, h, top+.36, brick, flag), turn=90*k)
    if hut:                                                 # the sentries' house on top, with a tiled roof
        r, w0, w1 = 2.7, 2.1, top+.36
        T.box(brick, (-r, w1, -r*.8), (r, w1+w0, r*.8), skip='du', metres=size)
        T.box('dark', (-.5, w1, -r*.8-.02), (.5, w1+1.6, -r*.8+.05), skip='d')
        e = .75; y0, y1 = w1+w0-.05, w1+w0+1.75
        for sgn in (1, -1):
            n = 13; t = np.linspace(0, 1, 7); X = np.linspace(-r-e, r+e, n)
            G = np.array([[(x_, y1+(y0-y1)*(1-(1-u)**1.35), sgn*(r*.8+e)*u) for x_ in X] for u in t])
            T.grid('roof_tile', G, metres=1.6)
        for sx in (1, -1):
            T.tri(brick, [(sx*r, y0, -r*.8), (sx*r, y0, r*.8), (sx*r, y1-.15, 0)], [(0, 1, 2)], metres=size)
        T.tube('roof_tile', [(-r-e-.1, y1+.16, 0), (-r, y1+.05, 0), (0, y1+.02, 0), (r, y1+.05, 0), (r+e+.1, y1+.16, 0)], .16, 8)
    B.add(T, at=(x, y, z), turn=turn)


def _merlon(T, x, y, z, brick, flag):
    b = Bag(); b.size = T.size
    b.box(brick, (x-.62, y+.80, z-.24), (x+.62, y+1.62, z+.24), skip='d', metres=1.6); b.box(flag, (x-.67, y+1.62, z-.29), (x+.67, y+1.71, z+.29), metres=2.)
    return b


def _breast(T, h, y, brick, flag):
    b = Bag(); b.size = T.size
    b.box(brick, (-h, y, -h+.01), (h, y+.82, -h+.49), skip='du', metres=1.6); b.box(flag, (-h, y+.80, -h+.01), (h, y+.83, -h+.49), skip='lrfbd', metres=2.)
    return b
