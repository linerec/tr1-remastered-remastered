"""The place of the judgement (prison.film): a high plain before anybody wrote anything down, on it a square of black bronze, and in the
square a round hall without walls. What moves is models/tomb.py: the round floor with its columns and the roof, the ring, the cage, the ice.
0 0 0 is where she stands; the judges stand north of her (+z); the sun goes down in the west behind her right shoulder.
"""
import numpy as np

from art4 import art, grey
from setkit import fbm, smooth, tiling, value

SIDE = 1024
EDGE, HOLE = 23., 10.62                                             # half the square; the round hole in it, which the hall fills


def cast_bronze():
    c = art('bronze_plate')
    h = grey(c)
    return dict(colour=np.clip(c*np.array([1.55, 1.30, 1.0], np.float32), 0, 1), high=h, rough=np.clip(.58-.22*h, .25, .9), metal=.7)


def earth():
    n = SIDE
    a, b = tiling(n, 201, 3., 1, 20), tiling(n, 202, 1.2, 12, 500)
    c = np.array([112, 62, 44], np.float32)*(1+.13*a[..., None]+.10*b[..., None])
    return dict(colour=np.clip(c/255, 0, 1), high=np.clip(.5+.12*a+.10*b, 0, 1), rough=np.full((n, n), .95, np.float32), relief=.06)


def rock():
    c = art('island_rock')
    return dict(colour=np.clip(c*np.array([.80, .62, .60], np.float32), 0, 1), high=grey(c), rough=np.full((SIDE, SIDE), .92, np.float32), relief=.35)


def annulus(r0, r1, y, n=96, rows=1, cells=1.):
    """A flat ring seen from above."""
    a = np.linspace(0, 2*np.pi, n+1)
    r = np.linspace(r0, r1, rows+1)
    V = np.stack([r[:, None]*np.sin(a), np.full((rows+1, n+1), y), r[:, None]*np.cos(a)], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(rows), np.arange(n), indexing='ij')
    p, q, s, t = i*(n+1)+j, i*(n+1)+j+1, (i+1)*(n+1)+j+1, (i+1)*(n+1)+j
    F = np.concatenate([np.stack([p, s, q], -1).reshape(-1, 3), np.stack([p, t, s], -1).reshape(-1, 3)])
    return V, up(V, F)


def up(V, F):
    """Every face turned so that it looks upwards (x right, y up, z away: counter-clockwise from above)."""
    F = np.asarray(F).copy()
    n = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    F[n[:, 1] < 0] = F[n[:, 1] < 0][:, ::-1]
    return F


def pipe(r, y0, y1, inside=False, n=96):
    a = np.linspace(0, 2*np.pi, n+1)
    V = np.concatenate([np.stack([r*np.sin(a), np.full(n+1, y), r*np.cos(a)], -1) for y in (y0, y1)])
    i = np.arange(n)
    F = np.concatenate([np.stack([i, i+1, n+2+i], 1), np.stack([i, n+2+i, n+1+i], 1)])
    f = -np.cross(V[F[:, 1]]-V[F[:, 0]], V[F[:, 2]]-V[F[:, 0]])
    out = (f*V[F].mean(1)*[1, 0, 1]).sum(1) > 0
    F[out == inside] = F[out == inside][:, ::-1]
    return V, F


def build(S):
    e, r, b = earth(), rock(), cast_bronze()
    S.ground_material('plain', e, r, metres=9.)
    S.material('bronze_floor', colour=b['colour'], high=b['high'], rough=b['rough'], metal=.7, relief=.012, metres=2.4)
    S.material('shaft', colour=(.02, .017, .014), rough=.9)

    def height(x, z):
        x, z = np.asarray(x, float), np.asarray(z, float)
        d = np.maximum(abs(x), abs(z))
        far = np.hypot(x, z)
        y = -2.3+.5*fbm(x*.02, z*.02, 4, 7)+.12*fbm(x*.3, z*.3, 3, 9)*smooth(d, EDGE, EDGE+8)
        y = y-46*smooth(far, 120, 620)                              # the plain falls away: it is high
        y = y+(60+90*fbm(x*.0016+4, z*.0016, 5, 13, ridged=True))*smooth(far, 900, 1900)
        return np.where(d < EDGE-.3, -4., y)

    def mix(x, z, y, slope):
        return smooth(1-slope, .06, .22), 0*x
    S.terrain(height, [(40, .5), (120, 2.), (600, 9.), (2350, 34.)], 'plain', mix)
    # The square: plates 4.6 m a side with a joint, each a little out of level with its neighbours; a hole for the hall; its edge and three steps.
    rnd = np.random.default_rng(5)
    q = 4.6
    k = 0
    for i in range(10):
        for j in range(10):
            x0, z0 = -EDGE+i*q, -EDGE+j*q
            m = 9
            u = np.linspace(.03, q-.03, m)
            X, Z = np.meshgrid(x0+u, z0+u, indexing='ij')
            d = np.hypot(X, Z)
            if d.max() < HOLE:
                continue
            # corners inside the hole are drawn out to its edge
            f = np.where(d < HOLE, HOLE/np.maximum(d, 1e-6), 1.)
            inside = (d < HOLE-q*.5)
            X, Z = X*f, Z*f
            y = rnd.uniform(-.018, 0)
            V = np.stack([X, np.full_like(X, y), Z], -1).reshape(-1, 3)
            a, b_ = np.meshgrid(np.arange(m-1), np.arange(m-1), indexing='ij')
            p = a*m+b_
            keep = ~(inside[:-1, :-1] & inside[1:, :-1] & inside[1:, 1:] & inside[:-1, 1:])
            F = np.concatenate([np.stack([p, p+m, p+m+1], -1)[keep], np.stack([p, p+m+1, p+1], -1)[keep]])
            S.mesh(f'plate{k}', V, up(V, F), 'bronze_floor', smooth_=0)
            S.put(f'plate{k}', 0, 0, 0)
            k += 1
    S.box('under', 2*EDGE, .02, 2*EDGE, 'shaft')
    for name, (r0, r1, y) in dict(under_ring=(HOLE, EDGE*1.41, -.06)).items():
        V, F = annulus(r0, r1, y)
        S.mesh(name, np.stack([np.clip(V[:, 0], -EDGE, EDGE), V[:, 1], np.clip(V[:, 2], -EDGE, EDGE)], 1), F, 'shaft')
        S.put(name, 0, 0, 0)
    V, F = pipe(HOLE, -14, -.04, inside=True)
    S.mesh('shaft_wall', V, F, 'bronze_floor')
    S.put('shaft_wall', 0, 0, 0)
    V, F = annulus(0., HOLE, -13.9)
    S.mesh('shaft_ground', V, F, 'shaft')
    S.put('shaft_ground', 0, 0, 0)
    S.box('edge', 2*EDGE+.8, 2.6, .8, 'bronze_floor', bevel=.05)
    for x, z, yaw in ((0, EDGE+.4, 0), (0, -EDGE-.4, 0), (EDGE+.4, 0, 90), (-EDGE-.4, 0, 90)):
        S.put('edge', x, -2.58, z, yaw)
    for i in range(6):
        S.box(f'step{i}', 7.5, 2.6-.40*(i+1), .62, 'bronze_floor', bevel=.03)
        S.put(f'step{i}', 0, -2.6, EDGE+1.1+.6*i)
    # Stones that somebody has set up out there, one leaning: older than the hall.
    for i, (x, z, s, yaw) in enumerate(((-52, 61, 5.2, 20), (-46, 66, 4.1, 80), (60, 40, 6.0, 130), (74, -20, 4.4, 10), (-70, -30, 5.0, 50))):
        S.rock(f'stone{i}', 700+i, (1, 2.2+.4*(i % 3), .7), 'shaft' if False else 'bronze_floor', rough=.2, cuts=8, detail=3, sink=.12)
        S.put(f'stone{i}', x, None, z, yaw, s)
    S.stand_on(-24, -24, 1., np.zeros((49, 49)))
    S.mark('keeper', -11.9, 0, 4.4, 96)
    S.mark('near_lever', -13.4, 2.25, 6.1, 0)
    S.sky(hour=18.55)
