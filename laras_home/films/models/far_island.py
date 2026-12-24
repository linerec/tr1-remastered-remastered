"""The island of pyramid.film (FILM4's sets/island.py: its shape, its rock) as one sees it from a ship, for before_mines.film: 0 its middle at the
sea's height, +z its north; the long beach looks to -z. Palms are outlines of a few triangles, the works at the landing five lamps and the jetty's two."""
import math

import numpy as np

import island
from setkit import smooth

SIDE = 512
STEP = 6.5


def ground(M):
    u = np.arange(-330, 330+STEP, STEP)
    X, Z = np.meshgrid(u, u, indexing='ij')
    Y = island.height(X, Z, True)
    n = len(u)
    i, j = [k.ravel() for k in np.meshgrid(np.arange(n-1), np.arange(n-1), indexing='ij')]
    a, b, c, d = i*n+j, i*n+j+1, (i+1)*n+j+1, (i+1)*n+j
    y = Y.ravel()
    dry = np.maximum.reduce([y[a], y[b], y[c], y[d]]) > -1.2
    F = np.concatenate([np.stack([a, c, b], -1)[dry], np.stack([a, d, c], -1)[dry]])
    V = np.stack([X, Y, Z], -1).reshape(-1, 3)
    e = np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    F = np.where(e[:, 1:2] > 0, F[:, ::-1], F)               # outside is up (left-handed)
    rocky = island.rock(X, Z).ravel()
    is_rock = rocky[F].mean(1) > 1.
    a = np.arctan2(V[:, 0], V[:, 2])
    r = np.hypot(V[:, 0], V[:, 2])
    uv = np.stack([a*2.2, -V[:, 1]/34-r/160], -1)
    M.mesh(V, F[is_rock], 'strata', uv=uv, smooth_=60)
    M.mesh(V, F[~is_rock], 'sand', smooth_=80)
    return lambda x, z: float(island.height(np.array([x]), np.array([z]), True)[0])


def palms(M, high):
    r = np.random.default_rng(12)
    V, F = [], []
    k = 0
    while k < 150:
        a = r.uniform(0, 360)
        out = island.shore(np.array([a]))[0]*r.uniform(.66, .90)
        x, z = out*math.sin(math.radians(a)), out*math.cos(math.radians(a))
        y = high(x, z)
        if not 1.2 < y < 14 or island.rock(np.array([x]), np.array([z]))[0] > .5:
            continue
        k += 1
        t, lean, way = r.uniform(7, 13), r.uniform(.5, 3), r.uniform(0, 6.28)
        top = np.array([x+lean*math.cos(way), y+t, z+lean*math.sin(way)])
        for q in (0, math.pi/2):                              # the trunk, crossed
            s = np.array([math.cos(q), 0, math.sin(q)])*.22
            n = len(V)
            V += [np.array([x, y-.5, z])-s, np.array([x, y-.5, z])+s, top+s*.7, top-s*.7]
            F += [(n, n+1, n+2), (n, n+2, n+3)]
        for f in range(9):
            b = f*math.tau/9+r.uniform(-.2, .2)
            d, s = np.array([math.cos(b), 0, math.sin(b)]), np.array([-math.sin(b), 0, math.cos(b)])
            l = r.uniform(3., 4.2)
            n = len(V)
            V += [top, top+d*l*.55+s*.6+[0, .7, 0], top+d*l*.55-s*.6+[0, .7, 0], top+d*l-[0, r.uniform(.6, 2.2), 0]]
            F += [(n, n+1, n+2), (n+1, n+3, n+2)]
    M.mesh(np.array(V), np.array(F), 'palm', smooth_=0)


def works(M, high):
    """Seen from the sea: a mast, two sheds, the jetty on its legs; the lamps burn."""
    def box(x0, y0, z0, x1, y1, z1, mat):
        V = np.array([(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], float)
        F = [(0, 1, 3), (0, 3, 2), (4, 6, 7), (4, 7, 5), (0, 4, 5), (0, 5, 1), (2, 3, 7), (2, 7, 6), (0, 2, 6), (0, 6, 4), (1, 5, 7), (1, 7, 3)]
        c = V.mean(0)
        F = [f if np.dot(np.cross(V[f[1]]-V[f[0]], V[f[2]]-V[f[0]]), V[list(f)].mean(0)-c) < 0 else f[::-1] for f in F]
        M.mesh(V, np.array(F), mat, smooth_=0)
    a = math.radians(222)
    s = float(island.shore(np.array([222.]))[0])
    at = lambda k, w=0.: (k*s*math.sin(a)+w*math.cos(a), k*s*math.cos(a)-w*math.sin(a))
    for k, w, h in ((.82, -9, 3.4), (.80, 6, 4.2)):
        x, z = at(k, w)
        y = high(x, z)
        box(x-5, y-1, z-3.5, x+5, y+h, z+3.5, 'shed')
        box(x-5.3, y+h, z-3.8, x+5.3, y+h+.25, z+3.8, 'dark')
        box(x-1., y+h-1.2, z-3.8, x+.2, y+h-.6, z-3.55, 'lamp')
    x, z = at(.76, 16)
    y = high(x, z)
    box(x-.18, y-1, z-.18, x+.18, y+19, z+.18, 'dark')
    box(x-.35, y+19, z-.35, x+.35, y+19.6, z+.35, 'red')
    for k in np.linspace(.93, 1.10, 8):
        x, z = at(k, 0)
        box(x-1.3, 1.0, z-3.4, x+1.3, 1.25, z+3.4, 'dark')
        for w in (-1.1, 1.1):
            box(x+w-.1, -3, z-.1, x+w+.1, 1.1, z+.1, 'dark')
    for k in (.95, 1.09):
        x, z = at(k, 1.2)
        box(x-.08, 1, z-.08, x+.08, 5, z+.08, 'dark')
        box(x-.28, 5, z-.28, x+.28, 5.4, z+.28, 'lamp')
    x, z = at(1.09, 1.2)
    M.spot('jetty', at=(x, 5.2, z))


def build(M):
    q = island.strata()
    M.material('strata', colour=q['colour'], high=q['high'], rough=q['rough'], relief=.55, metres=34.)
    M.material('sand', (.60, .42, .245), rough=.95)
    M.material('palm', (.055, .085, .030), rough=.8, flags=1)
    M.material('shed', (.32, .33, .31), rough=.8)
    M.material('dark', (.045, .040, .035), rough=.85)
    M.material('lamp', (1., .62, .26), emit=9., flags=8)
    M.material('red', (1., .06, .03), emit=9., flags=8)
    high = ground(M)
    palms(M, high)
    works(M, high)
