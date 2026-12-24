"""The hoist's lever at the building site, for `modern.film`: a steel post with a box and one lever. 0 0 0 is the middle between the feet of who stands at it, +z ahead; the knob is .34 m to his right, 1.02 m
high, .30 m ahead (BODY lays the foreman's palm on it), and `push` moves it .16 forward and .05 down from 2.6 to 3.1 s."""
import math

import numpy as np

KNOB, FPS = np.array([.34, 1.02, .30]), 30


def box(a, b):
    a, b = np.minimum(a, b), np.maximum(a, b); V = np.array([(x, y, z) for x in (a[0], b[0]) for y in (a[1], b[1]) for z in (a[2], b[2])], float); q = ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)); P, F = [], []
    for f in q:                                             # each face its own corners, seen from outside
        c = V[list(f)]; n = np.cross(c[1]-c[0], c[2]-c[0]); out = c.mean(0)-(a+b)/2; i = len(P); P += list(c); F += [(i, i+1, i+2), (i, i+2, i+3)] if n@out < 0 else [(i, i+2, i+1), (i, i+3, i+2)]
    return np.array(P), np.array(F)


def rod(a, b, r, k=14):
    a, b = np.asarray(a, float), np.asarray(b, float); d = (b-a)/np.linalg.norm(b-a); u = np.cross(d, (0, 0, 1.) if abs(d[2]) < .9 else (1., 0, 0)); u /= np.linalg.norm(u); v = np.cross(d, u); t = np.arange(k)*2*math.pi/k; ring = np.outer(np.cos(t), u)+np.outer(np.sin(t), v)
    V = np.concatenate([a+ring*r, b+ring*r]); F = [f for i in range(k) for f in ((i, (i+1) % k, k+(i+1) % k), (i, k+(i+1) % k, k+i))]; V, F = np.array(V), np.array(F); c = V[F].mean(1)-(a+b)/2; c -= np.outer(c@d, d); n = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]]); F = np.where(((n*c).sum(1) > 0)[:, None], F, F[:, ::-1]); return V, F


def ball(c, r, k=16):
    t, p = np.meshgrid(np.linspace(0, math.pi, k//2+1), np.arange(k)*2*math.pi/k, indexing='ij'); V = np.stack([np.sin(t)*np.cos(p), np.cos(t), np.sin(t)*np.sin(p)], -1).reshape(-1, 3); F = [f for i in range(k//2) for j in range(k) for f in ((i*k+j, i*k+(j+1) % k, (i+1)*k+(j+1) % k), (i*k+j, (i+1)*k+(j+1) % k, (i+1)*k+j))]
    F = np.array(F); n = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]]); F = np.where(((n*V[F].mean(1)).sum(1) >= 0)[:, None], F, F[:, ::-1]); return V*r+c, F


def build(M):
    foot = KNOB+[0, -.30, .10]; turn = np.array([KNOB[0], foot[1], foot[2]]); M.bone('arm', 'root', tuple(turn))
    paint, steel, black, red = M.material('paint', colour=(.62, .33, .035), rough=.62), M.material('steel', colour=(.30, .30, .31), rough=.45, metal=.8), M.material('black', colour=(.03, .03, .032), rough=.6), M.material('knob', colour=(.42, .03, .02), rough=.35)
    M.mesh(*box(turn+[-.13, -.24, -.10], turn+[.13, .02, .16]), paint); M.mesh(*rod([turn[0], 0, turn[2]+.03], turn+[0, -.23, .03], .045), steel); M.mesh(*box([turn[0]-.17, 0, turn[2]-.14], [turn[0]+.17, .02, turn[2]+.20]), steel); M.mesh(*box(turn+[-.022, .018, -.085], turn+[.022, .026, .13]), black)
    M.mesh(*rod(turn+[.09, -.10, -.10], turn+[.09, -.10, -.118], .022), red); M.mesh(*rod(turn+[.03, -.10, -.10], turn+[.03, -.10, -.112], .018), black)
    M.mesh(*rod(turn+[0, -.02, 0], KNOB, .011), steel, bone='arm'); M.mesh(*ball(KNOB, .023), black, bone='arm')
    a0 = math.atan2(KNOB[2]-turn[2], KNOB[1]-turn[1]); a1 = math.atan2(KNOB[2]+.16-turn[2], KNOB[1]-.05-turn[1]); t = np.arange(121)/FPS; s = np.clip((t-2.6)/.5, 0, 1); s = s*s*(3-2*s)*(a1-a0); R = np.zeros((121, 2, 7)); R[:, :, 6] = 1; R[:, 1, :3] = turn; R[:, 1, 3] = np.sin(s/2); R[:, 1, 6] = np.cos(s/2); M.clip('push', R, FPS)
