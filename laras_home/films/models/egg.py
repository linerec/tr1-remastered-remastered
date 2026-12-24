"""An egg taller than a man, for before_khamoon.film: leathery, veined, something in it. 0 its foot, the thin place with the eye towards -z.

Clips: stir (it moves under the skin, 4 s, goes on), eye (4 s: the lids part at 0.5 s, it looks to one side at 1.1, back at 1.9). Spots: heart, eye.
"""
import math

import numpy as np

from painted import painted
from setkit import fbm, tiling

SIDE = 1024
HIGH = 2.25


def skin(n=1024):
    a, b, c = tiling(n, 7, 2.2, 1, 40), tiling(n, 8, 1.3, 10, 400), tiling(n, 9, 2.6, 1, 60)
    v = np.exp(-(tiling(n, 10, 2.4, 1, 24)/.055)**2)+.7*np.exp(-(tiling(n, 11, 2.2, 3, 70)/.05)**2)
    v = np.clip(v, 0, 1)
    q = np.array([96, 92, 44], np.float32)*(1+.22*a[..., None]+.12*b[..., None])
    q = q*(1-.75*v[..., None])+np.array([70, 26, 18], np.float32)*.75*v[..., None]
    return np.clip(q, 0, 255).astype(np.uint8), np.clip(.4+.12*c+.08*b+.35*v, 0, 1), np.clip(.38+.10*b-.1*v, .1, 1)


def iris(n=512):
    """A reptile's: u round it, v from the pupil outwards. Fibres that fork, a bright ragged ring near the pupil, green gold outside, a dark rim."""
    v = ((np.arange(n)+.5)/n)[:, None]
    a, b, c = tiling(n, 31, 1.3, 9, 160, (.10, 1.)), tiling(n, 32, 1.4, 14, 200, (.45, 1.)), tiling(n, 33, 2.4, 2, 12)
    ring = np.exp(-((v-.36-.035*b-.02*c)/.10)**2)
    f = np.clip(.62+.24*a+.14*b, .15, 1.25)[..., None]
    q = np.array([.95, .62, .10])*(1-v[..., None])+np.array([.50, .52, .08])*v[..., None]
    q = q*f*(.55+.75*ring[..., None])
    dark = 1-np.clip((v-.80)/.17, 0, 1)**1.5*.93
    inner = np.clip((v-.02)/.16, .12, 1)
    return np.clip(q*dark[..., None]*inner[..., None], 0, 1), np.clip(.5+.16*a+.10*b, 0, 1)


def shape(u, a, t=0.):
    """A point of the shell: u 0 the foot .. 1 the top, a round it (0 towards -z)."""
    r = .84*np.sin(np.pi*np.clip(u, 0, 1)**.86)**.56*(1-.10*u)
    lump = .10*fbm(np.sin(a)*1.6+3+.25*math.sin(t*1.57), u*3.+np.cos(a)*1.6, 3, 5)
    push = .055*np.exp(-((u-.45-.12*math.sin(t*1.57))/.13)**2-((np.sin(a)-.4*math.cos(t*1.57))/.35)**2)*(np.cos(a) > 0)
    r = r*(1+lump)+push
    return np.stack([r*np.sin(a), HIGH*u, -r*np.cos(a)], -1)


def build(M):
    c, h, ro = skin()
    q = painted('egg_skin', lambda: dict(colour=c, high=h, rough=ro), .02, .42)
    M.material('skin', q['colour'], high=q['high'], rough=q['rough'], relief=.02, metres=1.6, flags=4)
    M.material('root', (.05, .032, .018), rough=.6)
    M.material('lid', (.10, .070, .030), rough=.35)
    M.material('ball', (.17, .115, .025), rough=.05)
    q, hi = iris()
    M.material('iris', q, high=hi, rough=.05, relief=.0012, emit=.55)
    M.material('pupil', (.004, .003, .002), rough=.03)
    m, k = 46, 64
    U, A = np.meshgrid(np.linspace(0, 1, m), np.linspace(-math.pi, math.pi, k), indexing='ij')
    uv = np.stack([(A/math.tau+.5)*3, 1.6*(1-U)], -1).reshape(-1, 2)
    i, j = np.meshgrid(np.arange(m-1), np.arange(k-1), indexing='ij')
    a = (i*k+j).ravel()
    F = np.concatenate([np.stack([a, a+1, a+k+1], 1), np.stack([a, a+k+1, a+k], 1)])
    first = M.mesh(shape(U, A).reshape(-1, 3), F, 'skin', uv=uv)
    from carpentry import Work
    w, r = Work(), np.random.default_rng(3)
    for n in range(13):                                       # roots that hold it
        a = n*math.tau/13+r.normal(0, .1)
        s = np.linspace(0, 1, 9)
        l = r.uniform(.5, 1.3)
        w.tube(np.stack([(.35+l*s)*np.sin(a+.4*s*r.normal()), .42*(1-s)**2.2+.02, -(.35+l*s)*np.cos(a)], 1), .085*(1-.75*s), 'root', sides=8)
    w.into_model(M, smooth_=70)
    p = shape(np.array(1.36/HIGH), np.array(.06))              # the eye, sunk into the skin
    at = np.array([p[0], 1.36, p[2]+.062])
    a = np.linspace(0, math.tau, 41)
    for q, w_ in ((.118, .030), (.158, .024), (.200, .017)):     # folds of skin round it
        r_ = np.stack([q*1.25*np.cos(a), q*.86*np.sin(a), 0*a-.052-.0*a+.35*(q-.118)], 1)
        f = Work().tube(r_+at, w_*(1+.25*np.sin(a*5+q*40)), 'lid', sides=9, cap=False)
        f.into_model(M, smooth_=80)
    for n in ('lid_up', 'lid_low', 'eyeball'):
        M.bone(n, at=at)
    from setkit import ball
    V, F = ball(3)
    M.mesh(V*.112+at, F, 'ball', bone='eyeball')
    for name in ('iris', 'pupil'):
        a = np.linspace(0, math.tau, 33)[:-1]
        if name == 'iris':                                    # it lies on the ball everywhere: ten rings, not two
            q, b = np.meshgrid(np.linspace(.004, .082, 11), np.linspace(0, math.tau, 65), indexing='ij')
            P = np.stack([q*np.cos(b), q*np.sin(b), -np.sqrt(.1138**2-q*q)], -1).reshape(-1, 3)
            i, j = np.meshgrid(np.arange(10), np.arange(64), indexing='ij')
            n = (i*65+j).ravel()
            G = np.concatenate([np.stack([n, n+66, n+1], 1), np.stack([n, n+65, n+66], 1)])
            M.mesh(P+at, np.concatenate([G, G[:, ::-1]]), name, uv=np.stack([b*3/math.tau, (q-.004)/.078*.996+.002], -1).reshape(-1, 2), bone='eyeball')
            continue
        else:                                                 # upright, like a cat's
            y_, u = np.meshgrid(np.linspace(-1, 1, 25), np.linspace(-1, 1, 5), indexing='ij')         # a slit that lies on the ball from tip to tip
            y_, x_ = .056*y_, u*.0115*np.sqrt(np.clip(1-y_**2, 0, 1))
            P = np.stack([x_, y_, -np.sqrt(.1146**2-x_*x_-y_*y_)], -1).reshape(-1, 3)
            i, j = np.meshgrid(np.arange(24), np.arange(4), indexing='ij')
            n = (i*5+j).ravel()
            G = np.concatenate([np.stack([n, n+6, n+1], 1), np.stack([n, n+5, n+6], 1)]).tolist()
        G = np.array(G+[g[::-1] for g in G])
        M.mesh(P+at, G, name, bone='eyeball')
    for s, name in ((1, 'lid_up'), (-1, 'lid_low')):          # half shells that turn over the ball
        T, B = np.meshgrid(np.linspace(-.1, math.pi/2, 9), np.linspace(0, math.pi, 25), indexing='ij')
        P = np.stack([.122*np.cos(B), s*.122*np.sin(T)*np.sin(B), -.122*np.cos(T)*np.sin(B)], -1).reshape(-1, 3)
        i, j = np.meshgrid(np.arange(8), np.arange(24), indexing='ij')
        a = (i*25+j).ravel()
        G = np.concatenate([np.stack([a, a+1, a+26], 1), np.stack([a, a+26, a+25], 1)])
        M.mesh(P+at, np.concatenate([G, G[:, ::-1]]), 'lid', bone=name)
    frames = np.array([shape(U, A, t).reshape(-1, 3) for t in np.arange(0, 60)/15.])
    rest = np.concatenate([v['p'] for v in M.v])
    full = np.broadcast_to(rest, (60, len(rest), 3)).copy()
    full[:, first[0]:first[1]] = frames
    M.shapes('stir', full, fps=15., loop=True)
    x, y = (1., 0, 0), (0, 1., 0)
    M.turns('eye', {'lid_up': [(0, 0, x), (.5, 0, x), (.75, 46, x), (3.2, 50, x), (3.35, 5, x), (3.6, 50, x), (4, 50, x)], 'lid_low': [(0, 0, x), (.5, 0, x), (.8, -30, x), (4, -30, x)],
                    'eyeball': [(0, 0, y), (1.05, 0, y), (1.15, 26, y), (1.9, 24, y), (2.0, -8, y), (4, -6, y)]})
    M.spot('heart', at=(0, 1.05, 0))
    M.spot('eye', 'eyeball', (0, 0, -.12))
