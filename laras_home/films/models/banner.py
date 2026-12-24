"""The banner before the lens in `ancient.film`: it hangs still from its bar, then the evening wind takes it and shows who stands behind. The cloth is worked out by weight and wind, corner by corner.
0 0 0: the foot of the pole; the bar goes to +x, the wind comes along +z. Clip `lift`: 2.4 s nearly still, then the gust."""
import numpy as np

from modelkit import BOTH_SIDES, SOFT
from shapes import Bag, lin

SIDE = 64
W, H, WIDE, HIGH, TOP = 17, 27, 1.35, 2.15, 2.62


def cloth(seconds, wind, fps=15., steps=26):
    """rows from the bar down; tied to the bar at every second eyelet"""
    j, i = np.meshgrid(np.arange(W), np.arange(H)); a, b = WIDE/(W-1), HIGH/(H-1); P = np.stack([.14+j*a, TOP-i*b, .012*np.sin(j*1.7+i*.5)], -1).astype(float); Q = P.copy(); held = P[0, ::2].copy(); d = 1/fps/steps; out = []
    near = [((0, 1), a), ((1, 0), b), ((1, 1), np.hypot(a, b)), ((1, -1), np.hypot(a, b)), ((0, 2), 2*a), ((2, 0), 2*b)]
    for f in range(int((seconds+2)*fps)):
        if f >= 2*fps: out.append(P.copy())
        for s in range(steps):
            t = (f+s/steps)/fps-2; u, v = np.gradient(P, axis=0), np.gradient(P, axis=1); n = np.cross(u, v); n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-9); w = wind(t, P)-(P-Q)/d*.7; F = n*(n*w).sum(2, keepdims=True)*2.0+[0, -9.81, 0]; P, Q = P+(P-Q)*.990+F*d*d, P
            for _ in range(8):
                for (di, dj), l in near:
                    A, B = (slice(0, H-di), slice(max(0, -dj), W-max(0, dj))), (slice(di, H), slice(max(0, dj), W+min(0, dj))); e = P[B]-P[A]; m = np.linalg.norm(e, axis=2, keepdims=True); k = (1-l/np.maximum(m, 1e-9))*(.48 if di+abs(dj) < 2 else .20)*np.where(m > l, 1, .25); P[A] += e*k*.5; P[B] -= e*k*.5
                P[0, ::2] = held
    return np.array(out)


def gust(t, p):
    """a breath at first; from 2.4 s on the wind that brings the evening: 13 metres a second, and a little upwards"""
    g = np.clip((t-2.4)/.7, 0, 1); g = g*g*(3-2*g); k = 1+.28*np.sin(t*7.1+p[..., 0]*4)+.18*np.sin(t*11.3+p[..., 1]*3)
    return np.stack([1.2*np.sin(t*2.1+p[..., 1]*2)-2.5*g, (.2+4.6*g)*k, .7*np.sin(t*1.3+p[..., 0]*2)+13*g*k], -1)


def build(M):
    M.material('wood', colour=lin(74, 54, 38), rough=.8); M.material('cloth', colour=lin(120, 20, 16), rough=.85, flags=BOTH_SIDES | SOFT); B = Bag(); B.tube('wood', [(0, 0, 0), (0, 3.3, 0)], .022, 8); B.tube('wood', [(-.06, TOP+.03, 0), (WIDE+.26, TOP+.03, 0)], .013, 7)
    from facing import out
    V, F, U, C = B.out()['wood']; M.mesh(V, out(V, F)[0], 'wood')
    q = cloth(8., gust); a = (np.arange(H-1)[:, None]*W+np.arange(W-1)).ravel(); M.mesh(q[0].reshape(-1, 3), np.concatenate([np.stack([a, a+1, a+W+1], 1), np.stack([a, a+W+1, a+W], 1)]), 'cloth', smooth_=75); M.shapes('lift', q.reshape(len(q), -1, 3), 15.)
