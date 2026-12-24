"""Jacqueline Natla's room at the top of Tern Tower, after somebody has been through it. For before_folly.film.

Seen from the south: the wall behind (z 3) is oak panelling right of x -1.1 and glass with upright louvres left of it; the wall at x -4.2 is glass as well. Floor y 0, ceiling 2.9.
From right to left along the wall: basket, pot, two filing cabinets, the safe in the panelling, its papers; then the desk with the telephone and the white chair.
"""
import math

import numpy as np

from carpentry import Work, turn
from setkit import ball, tiling

SIDE = 1024
OAK, OAK2, STEEL, FRAME = (.46, .34, .24), (.34, .24, .16), (.075, .085, .095), (.03, .03, .033)
SAFE = (.02, .64, .34, .98)                                  # x from, to, y from, to


def cabinet(pulled):
    """Four drawers, .47 wide, 1.32 high, front to -z; pulled: how far each is out, from below."""
    w = Work()
    w.box((-.235, 0, 0), (.235, 1.32, .62), 'lacquer', (.32, .34, .36), bevel=.006)
    r = np.random.default_rng(3+int(100*sum(pulled)))
    for i, o in enumerate(pulled):
        y0, z = .05+i*.315, -.42*o
        w.box((-.215, y0, z-.022), (.215, y0+.30, z), 'lacquer', (.40, .42, .44), bevel=.005)
        w.tube([(-.06, y0+.17, z-.022), (-.06, y0+.17, z-.05), (.06, y0+.17, z-.05), (.06, y0+.17, z-.022)], .006, 'chrome', sides=6)
        w.box((-.045, y0+.215, z-.026), (.045, y0+.255, z-.022), 'paper')
        if not o:
            continue
        for x in (-.205, .195):
            w.box((x, y0+.02, z), (x+.01, y0+.18, 0), 'lacquer', (.32, .34, .36))
        w.box((-.2, y0+.02, z), (.2, y0+.03, 0), 'lacquer', (.32, .34, .36))
        n = int(14*o)
        for k in range(n):                                                               # files, some pulled up
            zz, up = z+.03+k*(.38*o/max(n, 1)), .03*r.random()+(.10 if r.random() < .25 else 0)
            w.box((-.18, y0+.03, zz), (.18, y0+.24+up, zz+.012), 'gloss', (.62, .60, .54) if r.random() < .4 else (.12, .24, .18) if r.random() < .8 else (.5, .4, .25))
    return w


def sheet(r, w, x, z, yaw, y):
    """A sheet of paper on the floor, a little warped."""
    u, v = np.meshgrid(np.linspace(-.105, .105, 5), np.linspace(-.148, .148, 6))
    h = y+.012*np.abs(np.sin(u*17+r.random()*6))*r.random()+.012*(np.abs(v)/.148)**3*r.random()
    w.grid(turn(np.stack([u, h, v], -1), yaw)+(x, 0, z), 'paper', both=True)


def chair():
    """A deep white shell on a chromed foot; who sits in it looks along +z."""
    from scipy.interpolate import CubicSpline
    w = Work()
    t = np.linspace(0, 1, 26)
    prof = np.array([(.40, .52), (.30, .455), (.05, .43), (-.14, .45), (-.27, .60), (-.36, .86), (-.44, 1.10), (-.52, 1.26)])
    c = CubicSpline(np.linspace(0, 1, len(prof)), prof)(t)
    g = np.gradient(c, axis=0)
    n = np.stack([-g[:, 1], g[:, 0]], 1)/np.linalg.norm(g, axis=1, keepdims=True)
    n = np.where((n[:, 1:] < 0) & (np.abs(n[:, 1:]) > .5), -n, n)
    n[:, 0], n[:, 1] = np.abs(n[:, 0])*np.sign(np.where(t > .3, 1, n[:, 0])), np.abs(n[:, 1])          # towards the sitter
    n[:4] = n[4]                                             # over the front lip as well: or seat and shell go through one another there
    a = np.linspace(-1, 1, 21)
    lift = .24*np.clip((np.abs(a)-.55)/.45, 0, 1)**1.7
    P = np.zeros((len(t), len(a), 3))
    for i in range(len(t)):
        k, much = 1-.25*max(0, (t[i]-.75)/.25), min(1, .15+t[i]/.14) if t[i] < .85 else 1-(t[i]-.85)/.3
        P[i, :, 0] = np.sign(a)*.36*np.abs(a)**.9*k
        P[i, :, 1], P[i, :, 2] = c[i, 1]+n[i, 1]*lift*.9*much, c[i, 0]+n[i, 0]*lift*.9*much
    q = P-.055*np.stack([0*n[:, 0], n[:, 1], n[:, 0]], 1)[:, None]
    w.grid(P[:, ::-1], 'hide', both=True)
    w.grid(q, 'shellback', both=True)
    ring = lambda B: np.concatenate([B[0], B[1:, -1], B[-1, ::-1][1:], B[::-1, 0][1:]])
    w.tube((ring(P)+ring(q))/2, .030, 'hide', sides=8, cap=False)
    w.lathe([(0, 0), (.30, 0), (.30, .015), (.06, .045), (.035, .09), (.035, .40), (0, .40)], 'chrome', sides=28)
    return w


def receiver(w=None, at=(0, 0, 0)):
    w = w or Work()
    a = np.linspace(-1, 1, 13)
    w.tube(np.stack([a*.092, .010*(1-a*a), 0*a], 1)+at, .013+.004*a*a, 'red', sides=10)
    for s in (-1, 1):
        w.lathe([(0, 0), (.028, 0), (.030, .012), (.024, .026), (0, .030)], 'red', sides=18, at=(at[0]+s*.088, at[1]-.018, at[2]))
    return w


def telephone():
    """A red desk telephone with keys; its receiver is a thing by itself (kind `receiver`, 0 .118 .062 of it). 0 its foot, front to -z."""
    w = Work()
    w.box((-.105, 0, -.10), (.105, .035, .11), 'red', bevel=.012)
    w.box((-.10, .03, -.09), (.10, .075, .10), 'red', bevel=.02, pitch=-14)
    for i in range(4):
        for j in range(3):
            w.box((-.010, 0, -.010), (.010, .010, .010), 'cream', at=(-.016+j*.027, .058+.0064*i, -.065+.0265*i), pitch=-14, bevel=.003)
    w.box((-.088, .060, -.055), (-.05, .066, -.03), 'signal')
    for s in (-1, 1):                                        # the cradle
        w.box((s*.088-.015, .045, .035), (s*.088+.015, .100, .045), 'red', bevel=.003)
        w.box((s*.088-.015, .045, .080), (s*.088+.015, .100, .090), 'red', bevel=.003)
    return w


def desk():
    w = Work()
    w.box((-1.0, .715, -.46), (1.0, .76, .46), 'veneer', bevel=.008)
    for s in (-1, 1):
        w.box((s*.72-.24, .06, -.40), (s*.72+.24, .715, .40), 'veneer', bevel=.006)
        for y in (.10, .31, .52):
            w.box((s*.72-.22, y, -.412), (s*.72+.22, y+.18, -.40), 'veneer', bevel=.004)
            w.tube([(s*.72-.05, y+.09, -.412), (s*.72-.05, y+.09, -.435), (s*.72+.05, y+.09, -.435), (s*.72+.05, y+.09, -.412)], .005, 'chrome', sides=6)
    w.box((-.5, .30, .30), (.5, .715, .32), 'veneer')
    return w


def room(S, r):
    q = Work()
    q.quad((-4.2, 0, -3.4), (4.4, 0, -3.4), (4.4, 0, 3), (-4.2, 0, 3), 'pile')
    q.quad((-4.2, 2.9, 3), (4.4, 2.9, 3), (4.4, 2.9, -3.4), (-4.2, 2.9, -3.4), 'stucco', (.62, .6, .57))
    q.quad((4.4, 0, 3), (4.4, 0, -3.4), (4.4, 2.9, -3.4), (4.4, 2.9, 3), 'oak', OAK2)
    q.quad((4.4, 0, -3.4), (-4.2, 0, -3.4), (-4.2, 2.9, -3.4), (4.4, 2.9, -3.4), 'oak', OAK2)
    x0, x1, y0, y1 = SAFE
    for a, b, c, d in ((-1.1, x0, 0, 2.9), (x1, 4.4, 0, 2.9), (x0, x1, 0, y0), (x0, x1, y1, 2.9)):     # the panelling round the safe
        q.quad((a, c, 3), (b, c, 3), (b, d, 3), (a, d, 3), 'oak', OAK)
    for x in (-1.1, -.55, .96, 1.88, 2.80, 3.72, 4.36):
        q.box((x-.045, 0, 2.965), (x+.045, 2.9, 3), 'oak', OAK2, skip='b')
    for y, h in ((0, .14), (1.12, .07), (2.62, .06)):
        for a, b in ((-1.1, x0-.03), (x1+.03, 4.4)) if y < .2 else ((-1.1, 4.4),):
            q.box((a, y, 2.95), (b, y+h, 3), 'oak', OAK2, skip='b')
    q.box((-1.1, 1.40, 2.72), (4.4, 1.435, 3), 'oak', OAK)                                # a shelf, books on it
    x = .95
    while x < 4.2:
        wide, high = r.uniform(.022, .05), r.uniform(.19, .27)
        if r.random() < .93:
            c = [(.30, .035, .03), (.05, .09, .16), (.09, .13, .06), (.22, .13, .05), (.38, .33, .24)][r.integers(5)]
            q.box((x, 1.435, 2.78), (x+wide, 1.435+high, 2.95), 'gloss', c)
        x += wide+.002
    for x in (-4.2, -3.17, -2.13, -1.1):                                                  # glass: mullions, sill
        q.box((x-.03, 0, 2.97), (x+.03, 2.9, 3.05), 'metal', FRAME)
    q.box((-4.2, 0, 2.95), (-1.1, .09, 3.05), 'metal', FRAME)
    for z in (-3.4, -1.8, -.2, 1.4, 3.):
        q.box((-4.25, 0, z-.03), (-4.17, 2.9, z+.03), 'metal', FRAME)
    q.box((-4.25, 0, -3.4), (-4.15, .09, 3.), 'metal', FRAME)
    q.into_set(S, 'room', smooth_=0)
    l = Work()                                                                            # upright louvres, drawn aside
    slat = lambda x, z, yaw: l.box((-.045, .12, -.001), (.045, 2.78, .001), 'fabric', (.66, .63, .55), at=(x, 0, z), yaw=yaw+r.uniform(-4, 4))
    for i in range(13):
        slat(-1.20-.070*i, 2.86, 62)
    for i in range(16):
        slat(-4.05, 2.75-.075*i if i < 6 else -3.2+.08*(i-6), 30)
    l.box((-4.15, 2.78, 2.82), (-1.1, 2.84, 2.90), 'metal', (.5, .5, .48))
    l.box((-4.10, 2.78, -3.4), (-4.02, 2.84, 2.9), 'metal', (.5, .5, .48))
    l.into_set(S, 'louvres', smooth_=0)


def safe(S):
    x0, x1, y0, y1 = SAFE
    s, g = Work(), (.34, .36, .36)
    s.quad((x0, y0, 3.4), (x1, y0, 3.4), (x1, y1, 3.4), (x0, y1, 3.4), 'lacquer', (.85, .85, .82), both=True)
    s.quad((x0, y0, 3), (x0, y0, 3.4), (x0, y1, 3.4), (x0, y1, 3), 'lacquer', (.85, .85, .82), both=True)
    s.quad((x1, y0, 3), (x1, y0, 3.4), (x1, y1, 3.4), (x1, y1, 3), 'lacquer', (.85, .85, .82), both=True)
    s.quad((x0, y0, 3), (x1, y0, 3), (x1, y0, 3.4), (x0, y0, 3.4), 'lacquer', (.85, .85, .82), both=True)
    s.quad((x0, y1, 3), (x1, y1, 3), (x1, y1, 3.4), (x0, y1, 3.4), 'lacquer', (.85, .85, .82), both=True)
    for a, b, c, d in ((x0-.05, x0, y0-.05, y1+.05), (x1, x1+.05, y0-.05, y1+.05), (x0, x1, y0-.05, y0), (x0, x1, y1, y1+.05)):
        s.box((a, c, 2.955), (b, d, 3.01), 'lacquer', (1., 1., .97))
    s.box((x0, .66, 3.02), (x1, .672, 3.40), 'lacquer', (.75, .75, .75))
    s.box((.10, .672, 3.08), (.36, .70, 3.34), 'gloss', (.36, .10, .08))                 # one file left on the shelf
    s.tube([(.14, .365, 3.06), (.44, .37, 3.2)], .022, 'paper', sides=10)
    door = Work()
    door.box((0, 0, -.075), (.62, .64, 0), 'lacquer', (.8, .8, .8), bevel=.01)
    door.lathe([(0, 0), (.055, 0), (.05, .03), (0, .035)], 'chrome', sides=24, at=(.31, .36, -.075), pitch=90)
    for k in range(3):
        door.bar((.31, .22, -.10), (.31+.07*math.cos(k*2.094), .22+.07*math.sin(k*2.094), -.10), .012, .012, 'chrome')
    s.join(door, (x1+.04, y0, 2.95), yaw=63)
    s.into_set(S, 'safe', smooth_=30)


def litter(S, r):
    b, k = Work(), 26                                                                     # the basket on its side
    for i in range(k):
        for s in (-1, 1):
            t = np.linspace(0, 1, 9)
            a, rad = i*math.tau/k+s*t*.9, .115+.045*t
            b.tube(np.stack([rad*np.cos(a), .30*t, rad*np.sin(a)], 1), .0035, 'wicker', sides=4, cap=False)
    a = np.linspace(0, math.tau, 33)
    for y, rad in ((0, .115), (.30, .160)):
        b.tube(np.stack([rad*np.cos(a), 0*a+y, rad*np.sin(a)], 1), .008, 'wicker', sides=6, cap=False)
    b.lathe([(0, 0), (.115, 0), (.115, .006), (0, .006)], 'wicker', sides=20)
    g = Work().join(b, (3.52, .162, 2.35), roll=84, yaw=20)
    V, F = ball(2)
    for x, z in ((3.05, 2.05), (2.90, 2.22), (3.12, 2.30), (2.72, 1.85)):                  # crumpled sheets
        g.add(V*(.036*(1+.35*np.sin(V@np.array([9., 7, 5])+x*9)))[:, None]+(x, .034, z), F, 'paper')
    g.into_set(S, 'basket')
    p = Work()                                                                            # the pot, its plant, its earth
    p.lathe([(0, 0), (.075, 0), (.105, .17), (.118, .17), (.118, .20), (.10, .20), (.09, .17), (0, .165)], 'terracotta', sides=26)
    for i in range(9):
        a, t = i*2.4, np.linspace(0, 1, 9)
        R, H = .30*t**1.2, .17+.34*t-.30*t**2.4*(.4+.3*(i % 3))
        wide = .030*np.sin(np.pi*np.clip(t*.92+.06, 0, 1))
        p.grid(np.stack([np.stack([R*math.cos(a)-s*wide*math.sin(a), H, R*math.sin(a)+s*wide*math.cos(a)], 1) for s in (-1, 1)], 1), 'leafy', both=True)
    e = Work().join(p, (2.50, .10, 1.70), roll=78, yaw=-35)
    a = np.linspace(0, math.tau, 24, endpoint=False)
    e.add(np.concatenate([[(2.24, .03, 1.56)], np.stack([2.24+.20*np.cos(a)*(1+.3*np.sin(a*3)), 0*a+.003, 1.56+.14*np.sin(a)], 1)]), [(0, 1+i, 1+(i+1) % 24) for i in range(24)], 'soil2')
    e.into_set(S, 'pot', smooth_=50)
    f = Work()
    for _ in range(46):
        x = r.uniform(-1.2, 3.0)
        sheet(r, f, x, r.uniform(1.15, 2.25) if x > .3 else r.uniform(1.4, 2.6), r.uniform(0, 360), .004+.004*r.random())
    for x, z, yaw, c in ((.95, 1.45, 20, (.03, .07, .30)), (.62, 1.80, -35, (.10, .22, .16)), (1.35, 1.55, 60, (.30, .06, .04))):
        f.box((-.12, 0, -.16), (.12, .012, .16), 'gloss', c, at=(x, .012, z), yaw=yaw)
    for x, z, yaw in ((.35, 1.75, 15), (.52, 1.62, -20), (.18, 1.58, 50), (.30, 1.88, 80)):   # banknotes
        f.box((-.075, 0, -.035), (.075, .002, .035), 'gloss', (.36, .42, .30), at=(x, .014, z), yaw=yaw)
    f.into_set(S, 'papers', smooth_=60)


def build(S):
    for name, colour, rough in (('paper', (.80, .78, .72), .9), ('cream', (.75, .72, .62), .4), ('red', (.52, .012, .010), .16), ('hide', (.42, .40, .36), .46), ('shellback', (.42, .41, .39), .22),
                                ('veneer', (.115, .05, .026), .44), ('soil2', (.035, .022, .014), 1.), ('wicker', (.34, .17, .07), .7), ('terracotta', (.36, .15, .075), .8), ('leafy', (.03, .085, .025), .45)):
        S.material(name, colour=colour, rough=rough)
    a, b = tiling(SIDE, 41, 1.0, 20, 500), tiling(SIDE, 42, 2.2, 2, 60)                    # a deep blue pile, flecked
    S.material('pile', colour=np.clip(np.array([.085, .11, .20], np.float32)*(1+.42*a[..., None]+.10*b[..., None])+.05*np.clip(a-1.2, 0, 1)[..., None], 0, 1), high=np.clip(.5+.2*a, 0, 1), rough=.97, relief=.006, metres=1.1)
    S.material('lacquer', colour=(.24, .26, .28), rough=.34, metal=.15, flags=2)
    S.material('signal', colour=(1., .25, .12), rough=.4, flags=32)
    S.material('reading', colour=(1., .80, .52), rough=.4, flags=32)
    r = np.random.default_rng(8)
    room(S, r)
    safe(S)
    for x, o, n in ((1.55, (1., 0, .55, 0), 'cab_a'), (2.14, (.35, .9, 0, .2), 'cab_b')):
        cabinet(o).into_set(S, n, at=(x, 0, 2.30), smooth_=20)
    litter(S, r)
    desk().into_set(S, 'desk', at=(-.88, 0, .66), smooth_=30)
    chair().into_set(S, 'chair', put=False, smooth_=70)            # the film puts it (cast seat): it turns
    telephone().into_set(S, 'telephone', at=(-1.47, .76, .30), yaw=8, smooth_=50)
    receiver().into_set(S, 'receiver', put=False)
    m = Work()
    m.lathe([(0, 0), (.09, 0), (.09, .012), (.012, .03), (.012, .10), (0, .10)], 'chrome', sides=20)
    m.tube([(0, .1, 0), (0, .36, .02), (-.18, .50, .02)], .008, 'chrome', sides=8)
    m.lathe([(.085, 0), (.03, .06), (.0, .06)], 'gloss', (.05, .05, .05), sides=20, at=(-.20, .46, .02))
    m.lathe([(0, .0), (.05, .015), (0, .02)], 'reading', sides=12, at=(-.20, .47, .02))
    m.into_set(S, 'desklamp', at=(-1.62, .76, .92), smooth_=50)
    S.lamp(-1.80, 1.17, .90, 1.9, (1., .70, .40), 2.0, name='desk')
    S.lamp(-3.9, 1.6, 1.2, 6., (1., .30, .13), -.22, name='dusk')                       # what comes in of the sky
    S.lamp(-2.2, 1.7, 2.7, 5., (1., .32, .14), -.18, name='dusk')
    S.lamp(1.6, 2.6, .2, 6.5, (.50, .60, 1.), -.15, name='room')
    S.inside(-4.2, 0, -3.4, 4.4, 2.9, 3.4, .05)
    S.stand_on(-5, -4, 1., np.zeros((11, 9)))
    S.mark('chair', -2.62, .46, .66, 90)
    S.sky(hour=19.05)
