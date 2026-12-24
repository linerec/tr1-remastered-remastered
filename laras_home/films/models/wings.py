"""What the third of the three wears over herself in prison.film: a collar of plates and a cloak that stands up behind her like two shut
wings. It is played in her frame (`act wings shut with natla`): stiff, on her shoulders, and it only stirs in the wind. Clips: shut, stir."""
import math

import numpy as np

from art4 import art, grey
from modelkit import qaxis
from setkit import smooth, tube

SIDE = 1024
NECK = 1.615                                                        # her neck's height (prison.film casts her 1.88 m tall, in heels)


def build(M):
    c, s = art('mantle_cloth'), art('collar_scales', 1024, 'L')
    M.material('cloth', colour=np.clip(c*np.array([1.5, .9, .95], np.float32), 0, 1), high=grey(c), rough=.82, relief=.002, metres=1.)
    M.material('scales', colour=np.clip(np.array([.42, .29, .13], np.float32)*(.4+.8*s[..., None]), 0, 1), high=s, rough=np.clip(.55-.25*s, .2, .9), metal=.85, relief=.012, metres=.26)
    M.material('edge', colour=(.60, .42, .18), rough=.26, metal=.95)
    M.bone('back', at=(0, NECK-.10, -.10))
    # the collar
    a = np.linspace(0, 2*math.pi, 57)
    G = []
    for t in np.linspace(0, 1, 9):
        rx = .070+.185*t                                          # measured on her: shoulders .19 out and 1.60 high, .16 to the front at 1.46
        rz = np.where(np.cos(a) > 0, .078+.135*t**.8, .072+.095*t)
        G.append(np.stack([rx*np.sin(a), NECK+.012+.030*math.sin(math.pi*min(1.15*t, 1))-.105*t**1.6-.05*t*np.cos(a)**2+.050*np.sin(a)**2*math.sin(math.pi*min(.95*t, 1)), .005+rz*np.cos(a)], 1))
    G = np.array(G)
    n, m = G.shape[:2]
    i, j = np.meshgrid(np.arange(n-1), np.arange(m-1), indexing='ij')
    p, q, s_, t_ = i*m+j, i*m+j+1, (i+1)*m+j+1, (i+1)*m+j
    F = np.concatenate([np.stack([p, q, s_], -1).reshape(-1, 3), np.stack([p, s_, t_], -1).reshape(-1, 3)])
    V = G.reshape(-1, 3)
    f = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    F[f[:, 1] < 0] = F[f[:, 1] < 0][:, ::-1]
    uv = np.stack([np.broadcast_to(a/(2*math.pi)*4, (n, m)), np.broadcast_to(np.linspace(0, 1, n)[:, None]*.75, (n, m))], -1).reshape(-1, 2)
    M.mesh(V, F, 'scales', uv=uv)
    M.mesh(V-[0, .008, 0], F[:, ::-1], 'cloth', uv=uv)
    V, F = tube(G[-1], .007, 8)
    M.mesh(V, F, 'edge')
    M.spot('clasp', at=(0, NECK-.190, .226))                      # her third hangs there (models/third.py) until it is taken
    # two wings that stand shut: from the shoulders up over the head, folded forward at their edges, down to the calves
    for side in (-1, 1):
        u, v = np.meshgrid(np.linspace(0, 1, 15), np.linspace(0, 1, 40), indexing='ij')           # u from the middle outwards, v from the tip down
        tip = NECK+.485-.10*u-.34*u**2.2
        foot = .34+.10*u
        y = tip+(foot-tip)*v
        wide = .055+.33*smooth(v, 0, .20)*(1-.42*smooth(v, .30, 1.))+.04*np.sin(v*5)
        x = side*(.012+wide*u)
        z = -.135-.05*smooth(v, 0, .3)-.10*smooth(v, .5, 1.)+(.16*u**2.4)*(1-.35*v)-.012*np.cos(u*math.pi*5)*smooth(v, .05, .3)
        P = np.stack([x, y, z], -1)
        n, m = P.shape[:2]
        i, j = np.meshgrid(np.arange(n-1), np.arange(m-1), indexing='ij')
        p, q, s_, t_ = i*m+j, i*m+j+1, (i+1)*m+j+1, (i+1)*m+j
        F = np.concatenate([np.stack([p, q, s_], -1).reshape(-1, 3), np.stack([p, s_, t_], -1).reshape(-1, 3)])
        V = P.reshape(-1, 3)
        uv = np.stack([u*.42*side, v*1.7], -1).reshape(-1, 2)
        M.mesh(V, F, 'cloth', uv=uv, bone='back')
        M.mesh(V, F[:, ::-1], 'cloth', uv=uv, bone='back')
        for line in (P[-1], P[:, 0], P[7]):
            V, F = tube(line, .0055, 7)
            M.mesh(V, F, 'edge', bone='back')
    rest = np.array(M.rest, float)
    M.clip('shut', rest[None], 24)
    t = np.arange(96)/24.
    o = np.tile(rest, (96, 1, 1))
    o[:, 1, 3:] = qaxis(np.broadcast_to([1., 0, 0], (96, 3)), np.radians(1.3*np.sin(t*math.pi/2)+.6*np.sin(t*math.pi*1.5)))
    M.clip('stir', o, 24, loop=True)
