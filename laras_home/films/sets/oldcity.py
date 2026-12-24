"""The old country of before_khamoon.film: a round city, ring after ring of water and houses, a stepped mountain in the middle, the sea in the north.

0 0 0 the middle of the mountain, z north, metres; streets at y 2, water at y 0. The rulers' terrace lies on a tower in the south, its floor at 0 72 -520;
the vault with the eggs under the mountain, its floor at 0 -70 0. Nobody's map has it, and nothing of it is taken from anywhere but the idea of the rings,
which is Plato's.
"""
import math

import numpy as np

from carpentry import Work
from painted import painted
from setkit import fbm, smooth, tiling

SIDE = 1024
RINGS = ((178., 214.), (318., 352.), (468., 506.))           # the canals, from and to
EDGE = 640.                                                  # where the city wall stands
TERRACE, VAULT = (0., 72., -520.), -70.


def plaster(n):
    """Clay plaster over great blocks: ochre, cracked, remains of a red band."""
    a, b, c = tiling(n, 101, 2.2, 1, 60), tiling(n, 102, 1.2, 8, 500), tiling(n, 103, 2.4, 2, 120)
    k = np.exp(-(c/.05)**2)*smooth(tiling(n, 104, 3., 1, 8), 0, 1)
    y = (np.arange(n)/n)[:, None]
    band = smooth(np.abs(y-.18+.004*a), .05, .045)*smooth(tiling(n, 105, 1.8, 3, 200), -.6, .4)
    q = np.array([206, 160, 96], np.float32)*(1+.09*a[..., None]+.05*b[..., None])*(1-.4*k[..., None])
    q = q*(1-.55*band[..., None])+np.array([122, 44, 28], np.float32)*.55*band[..., None]
    return dict(colour=np.clip(q/255, 0, 1), high=np.clip(.55+.08*a+.05*b-.4*k, 0, 1), rough=np.full((n, n), .9, np.float32), relief=.02)


def steps(n):
    """The mountain's skin: courses of stone with a maze of sunk lines, an own pattern, once in a square."""
    from PIL import Image, ImageDraw, ImageFilter
    im = Image.new('L', (n, n), 150)
    d = ImageDraw.Draw(im)
    u = n//16
    r = np.random.default_rng(33)
    for j in range(0, 16, 4):
        d.rectangle((0, j*u, n, j*u+u//3), fill=230)
        for i in range(0, 16, 4):
            x, y = i*u, j*u+u
            k = r.integers(3)
            for s in range(2):
                o = s*u*.62
                if k == 0: d.line([(x+u*.4+o, y+u*2.7), (x+u*.4+o, y+u*.3+o*.5), (x+u*3.4-o, y+u*.3+o*.5), (x+u*3.4-o, y+u*1.8), (x+u*1.6+o, y+u*1.8)], fill=60, width=u//5)
                elif k == 1: d.line([(x+u*3.6-o, y+u*2.7), (x+u*3.6-o, y+u*.9), (x+u*2-o*.2, y+u*.9), (x+u*2-o*.2, y+u*2.3), (x+u*.3+o, y+u*2.3), (x+u*.3+o, y+u*.3)], fill=60, width=u//5)
                else: d.rectangle((x+u*.5+o, y+u*.3+o*.45, x+u*3.4-o, y+u*2.7-o*.45), outline=60, width=u//5)
    h = np.asarray(im.filter(ImageFilter.GaussianBlur(2.2)), np.float32)/255
    a, b = tiling(n, 111, 1.8, 2, 200), tiling(n, 112, 1., 20, 500)
    q = np.array([198, 150, 88], np.float32)*(.55+.55*h[..., None])*(1+.09*a[..., None]+.05*b[..., None])
    return dict(colour=np.clip(q/255, 0, 1), high=np.clip(h+.03*a, 0, 1), rough=np.full((n, n), .82, np.float32), relief=.35)


def land(S):
    """Rings of streets with quays, the plain round the city, the shore in the north, hills far off."""
    w = Work()
    n = 144
    a = np.linspace(0, math.tau, n, endpoint=False)
    disc = lambda r, y: np.stack([r*np.sin(a), 0*a+y, r*np.cos(a)], -1)
    edges = [0.]+[e for c in RINGS for e in c]+[EDGE]
    for i in range(0, len(edges), 2):
        r0, r1 = edges[i], edges[i+1]
        rows = [disc(max(r0, .1)+(r1-max(r0, .1))*t, 2.) for t in np.linspace(0, 1, max(2, int((r1-r0)/40)+1))]
        w.grid(np.array(rows)[:, ::-1], 'street', close=True)
        if i:
            w.grid(np.array([disc(r0, 2.), disc(r0, -4.)]), 'plaster', close=True, both=True)
        w.grid(np.array([disc(r1, -4.), disc(r1, 2.)]), 'plaster', close=True, both=True)
    t = np.linspace(0, 1, 7)                                  # the wall
    w.grid(np.array([disc(EDGE, 2.), disc(EDGE-1.5, 15.), disc(EDGE-7, 15.), disc(EDGE-7, 2.)]), 'plaster', close=True, both=True)
    w.into_set(S, 'rings', smooth_=20, far=5000)

    def height(x, z):
        x, z = np.asarray(x, float), np.asarray(z, float)
        r = np.hypot(x, z)
        shore = smooth(z+60*fbm(x*.003, 0*x+2, 3, 9), 720, 860)
        y = 1.2+5*fbm(x*.004, z*.004, 4, 3)*smooth(r, 660, 900)
        y = y+smooth(r, 1000, 2200)*(150*fbm(x*.0014, z*.0014, 5, 5, .5, ridged=True)**1.3+20)*(1-smooth(z, 100, 700))
        return y*(1-shore)-9*shore
    S.terrain(height, [(900, 18.75), (2350, 48.95)], 'plain', hole=lambda x, z: np.hypot(x, z) < EDGE-16, patch=48)
    # the water is the renderer's own: `air sea 0 ...` in the film
    for c, (r0, r1) in enumerate(RINGS):                      # bridges, broad ones on the four ways and small ones between
        for k in range(12):
            b = k*math.tau/12
            wide = 5.5 if k % 3 == 0 else 2.2
            p = Work()
            for u0, u1 in zip(np.linspace(0, 1, 7)[:-1], np.linspace(0, 1, 7)[1:]):
                y0, y1 = 2+3.2*math.sin(u0*math.pi), 2+3.2*math.sin(u1*math.pi)
                z0, z1 = r0-2+(r1-r0+4)*u0, r0-2+(r1-r0+4)*u1
                p.quad((-wide, y0, z0), (wide, y0, z0), (wide, y1, z1), (-wide, y1, z1), 'street', both=True)
                for s in (-1, 1):
                    p.quad((s*wide, y0-1.2, z0), (s*wide, y1-1.2, z1), (s*wide, y1+1, z1), (s*wide, y0+1, z0), 'plaster', both=True)
            p.into_set(S, f'bridge{c}_{k % 3 == 0}', put=False, smooth_=0) if f'bridge{c}_{k % 3 == 0}' not in S.number else None
            S.put(f'bridge{c}_{k % 3 == 0}', 0, 0, 0, math.degrees(b))


def mountain(S):
    """Nine great steps, a stair on each side, a room without a roof on top, where the light comes from."""
    w = Work()
    half, y = 132., 2.
    for k in range(9):
        h = 25-1.35*k
        q = half-6.8
        a, b = [(-half, y, -half), (half, y, -half), (half, y, half), (-half, y, half)], [(-q, y+h, -q), (q, y+h, -q), (q, y+h, q), (-q, y+h, q)]
        for i in range(4):
            j = (i+1) % 4
            w.quad(a[i], a[j], b[j], b[i], 'maze', (1-.03*k,)*3)
        n = q-4.6
        for i in range(4):
            j = (i+1) % 4
            c = [(p[0]*n/q, p[1], p[2]*n/q) for p in b]
            w.quad(b[i], b[j], c[j], c[i], 'street')
        half, y = n, y+h
    for i in range(4):                                       # the stairs
        t = Work()
        for s in (-1, 1):
            t.quad(*((s*9, 2, -134), (s*9, y-6, -half*1.0-2), (s*12, y-6, -half*1.0-2), (s*12, 2, -134)), 'plaster', both=True)
        m = 74
        for j in range(m):
            a, b = j/m, (j+1)/m
            za, zb = -134+(132-half)*a, -134+(132-half)*b
            ya, yb = 2+(y-8)*a, 2+(y-8)*b
            t.quad((-9, ya, za), (9, ya, za), (9, yb, za), (-9, yb, za), 'street')
            t.quad((-9, yb, za), (9, yb, za), (9, yb, zb), (-9, yb, zb), 'street')
        w.join(t, yaw=90*i)
    for sx in (-1, 1):                                       # on top: four horns and a ring between them
        for sz in (-1, 1):
            w.tube([(sx*half*.8, y, sz*half*.8), (sx*half*.95, y+10, sz*half*.95), (sx*half*.72, y+22, sz*half*.72)], [3.2, 2.4, .5], 'plaster', sides=10)
    w.lathe([(half*.62, y), (half*.62, y+5), (half*.5, y+6), (half*.42, y+2), (half*.42, y-6)], 'plaster', sides=40)
    w.into_set(S, 'mountain', smooth_=20, far=5000)
    S.mark('top', 0, y, 0, 0)
    print('the top lies at', round(y, 1))


def houses(S):
    """Tapered blocks with flat roofs, thick as teeth; towers at the crossings; palms along the water."""
    r = np.random.default_rng(77)
    kinds = []
    for k in range(9):
        w = Work()
        x, z, h = r.uniform(5, 9), r.uniform(5, 8), r.uniform(5, 13) if k < 7 else r.uniform(20, 30)
        t = .90 if k < 7 else .80
        a = [(-x, 0, -z), (x, 0, -z), (x, 0, z), (-x, 0, z)]
        b = [(p[0]*t, h, p[2]*t) for p in a]
        c = [(p[0]*(t-.09), h, p[2]*(t-.09)) for p in a]
        d = [(p[0], h-1.1, p[2]) for p in c]
        for i in range(4):
            j = (i+1) % 4
            w.quad(a[i], a[j], b[j], b[i], 'plaster')
            w.quad(b[i], b[j], c[j], c[i], 'plaster', (1.1, 1.08, 1.05))
            w.quad(c[i], c[j], d[j], d[i], 'plaster', both=True)
        w.quad(*d, 'street')
        for i in range(r.integers(2, 6)):                     # windows: dark, narrow
            s, u, v = r.integers(4), r.uniform(.2, .8), r.uniform(.3, .85)
            A, B, C, D = (np.array(p) for p in (a[s], a[(s+1) % 4], b[(s+1) % 4], b[s]))
            p = (A+(B-A)*u)*(1-v)+(D+(C-D)*u)*v
            e, f = (B-A)/np.linalg.norm(B-A)*.45, np.array([0, 1.5, 0])
            o = np.array([(0, 0, -1), (1, 0, 0), (0, 0, 1), (-1, 0, 0)][s])*.07
            w.quad(p-e+o, p+e+o, p+e+f+o, p-e+f+o, 'dark')
        if k < 7 and r.random() < .6:                         # a smaller room on the roof
            q = Work()
            q.box((-x*.35, 0, -z*.35), (x*.35, 3, z*.35), 'plaster', skip='d')
            w.join(q, (x*.2, h-1.1, -z*.2))
        kinds.append(w.into_set(S, f'house{k}', put=False, smooth_=0, far=3000))
    edges = [150.]+[e for c in RINGS for e in c]+[EDGE-14]
    bays = [(edges[0]+4, edges[1]-6)]+[(edges[i]+7, edges[i+1]-8) for i in range(2, len(edges), 2)]
    xs, zs, ks, yaws, ss = [], [], [], [], []
    for r0, r1 in bays:
        rad = r0+6
        while rad < r1-4:
            n = int(math.tau*rad/19)
            for i in range(n):
                a = (i+.5*(int(rad/18) % 2))*math.tau/n+r.normal(0, .02)
                off = (a+math.pi/4) % (math.pi/2)-math.pi/4
                if abs(off)*rad < 13 or r.random() < .07 or max(abs(rad*math.sin(a)), abs(rad*math.cos(a))) < 146:
                    continue                                  # the four great ways stay open
                if math.hypot(rad*math.sin(a)-TERRACE[0], rad*math.cos(a)-TERRACE[2]) < 46:
                    continue
                xs.append(rad*math.sin(a)); zs.append(rad*math.cos(a)); yaws.append(math.degrees(a)+r.normal(0, 3))
                ks.append(r.integers(7) if r.random() > .025 else r.integers(7, 9)); ss.append(r.uniform(.8, 1.15))
            rad += 18
    xs, zs, ks, yaws, ss = map(np.array, (xs, zs, ks, yaws, ss))
    for k in range(9):
        q = ks == k
        if q.any():
            S.scatter(f'house{k}', xs[q], zs[q], yaws[q], ss[q], far=3000., y=np.full(q.sum(), 1.8))
    print('houses', len(xs))


def palms(S):
    w = Work()
    y = np.linspace(0, 1, 8)
    w.tube(np.stack([.9*y**2, 9*y, 0*y], 1), .28-.10*y, 'bark', sides=7)
    for i in range(13):
        a = i*2.4
        t = np.linspace(0, 1, 7)
        l = 3.6+.7*math.sin(i*3)
        c = np.stack([.9+l*t*math.cos(a), 9+1.5*np.sin(t*2.4)-1.9*t*t*(1+.2*(i % 3)), l*t*math.sin(a)], 1)
        s = np.array([-math.sin(a), -.35, math.cos(a)])
        wide = .55*np.sin(np.clip(t*.95+.05, 0, 1)*math.pi)**.6
        for sgn in (-1, 1):
            w.grid(np.stack([c, c+sgn*wide[:, None]*s*(1, sgn, 1)], 1), 'frond', both=True)
    w.into_set(S, 'palm', put=False, smooth_=50, far=1200)
    r = np.random.default_rng(5)
    for r0, r1 in RINGS:
        for rad in (r0-3.2, r1+3.2):
            n = int(rad/2.6)
            for i in range(n):
                a = i*math.tau/n+r.normal(0, .01)
                if abs((a+math.pi/4) % (math.pi/2)-math.pi/4)*rad > 9:
                    S.put('palm', rad*math.sin(a), 2, rad*math.cos(a), r.uniform(0, 360), r.uniform(.8, 1.2))


def terrace(S):
    """Where the rulers stand: a floor on a tower, four pillars, a low step behind; before it nothing but air and the mountain."""
    x, y, z = TERRACE
    w = Work()
    w.box((-15, -1.4, -7), (15, 0, 7), 'street', skip='d')
    w.box((-15.6, -2.4, -7.6), (15.6, -1.4, 7.6), 'plaster')
    q = [(-14, -72, -6.6), (14, -72, -6.6), (14, -72, 6.6), (-14, -72, 6.6)]
    b = [(-13, -2.4, -6), (13, -2.4, -6), (13, -2.4, 6), (-13, -2.4, 6)]
    for i in range(4):
        w.quad(q[i], q[(i+1) % 4], b[(i+1) % 4], b[i], 'maze')
    for s in (-1, 1):
        for zz in (-4.6, 4.6):
            w.lathe([(1.15, 0), (1.15, .5), (.85, .8), (.72, 6.6), (.95, 7.4), (1.35, 8.2), (0, 8.2)], 'plaster', sides=20, at=(s*10.5, 0, zz))
        w.box((s*10.5-1.5, 8.2, -6.4), (s*10.5+1.5, 9.6, 6.4), 'plaster')
    w.into_set(S, 'terrace', at=(x, y, z), smooth_=30, far=5000)
    S.mark('terrace', x, y, z, 0)


def vault(S):
    """The dark under the mountain: a round low room, ribs, puddles, more eggs far back."""
    y = VAULT
    w = Work()
    n = 48
    a = np.linspace(0, math.tau, n, endpoint=False)
    prof = [(9.5, 0), (10.2, 1.6), (9.6, 3.6), (7., 5.4), (3., 6.2), (.1, 6.4)]
    P = np.array([np.stack([r*(1+.03*np.sin(a*12))*np.cos(a), 0*a+h, r*(1+.03*np.sin(a*12))*np.sin(a)], 1) for r, h in prof])
    w.grid(P, 'wet', close=True, both=True)
    g = np.linspace(-10.5, 10.5, 43)
    X, Z = np.meshgrid(g, g, indexing='ij')
    H = .10*fbm(X*.6, Z*.6, 4, 3)
    w.grid(np.stack([X.T, H.T, Z.T], -1), 'wet')
    w.into_set(S, 'vault', at=(0, y, 0), smooth_=70)
    S.inside(-11, y-1, -11, 11, y+7, 11, .02)
    S.mark('vault', 0, y, 0, 0)


def build(S):
    n = SIDE
    S.material('plaster', metres=7., **painted('old_plaster', lambda: plaster(n), .03, .9))
    S.material('maze', metres=26., **steps(n))
    a, b = tiling(n, 121, 1.8, 2, 200), tiling(n, 122, 1., 20, 500)
    S.material('street', colour=np.clip(np.array([190, 152, 104], np.float32)/255*(1+.12*a[..., None]+.08*b[..., None]), 0, 1), high=np.clip(.5+.12*a+.06*b, 0, 1), rough=.92, relief=.03, metres=5.)
    S.material('plain', like='street', metres=60., tint=(.86, .80, .52))
    S.material('wet', like='street', metres=2.2, tint=(.16, .15, .16))
    S.material('dark', colour=(.006, .004, .003), rough=.9)
    S.material('frond', colour=(.035, .075, .02), rough=.6)
    land(S)
    mountain(S)
    houses(S)
    palms(S)
    terrace(S)
    vault(S)
    S.lamp(0, 40, 0, 3., (0, 0, 0), .0, name='ring1')
    S.lamp(0, 40, 0, 3., (0, 0, 0), .0, name='ring2')
    S.fine = (-700., -700., 700., np.full((3, 3), 2., np.float32))
    S.sky(hour=17.6, cloud=.5, fog=.3)
