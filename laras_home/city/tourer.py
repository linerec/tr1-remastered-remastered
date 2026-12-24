"""The Eldermere Six of 1935, an open tourer: Lara's own, in the coach house at the manor.

Our own design of a firm that never was (Eldermere Motor Works, Kingsmere). Drawn in millimetres like the other vehicles, but
not with their shells: everything here is a surface laid over sections, or a turned or bent piece.
Axes: x the driver's left, y up, z ahead; the driver sits on the right, so at x < 0.

    Tourer(lod)      0 fine, 1 middle, 2 far, for cars.py: finish(), apart(), sockets, axles
"""
import math

import numpy as np
from scipy.interpolate import CubicSpline, PchipInterpolator

import kit
from bodywork import MM, PAINT, bar, cube, dye, put, turned
from kit import strokes
from mesh import Mesh

F, B = 1550., -1550.                             # the axles
R, T, OUT = 364., 142., 786.                     # tyre: radius, width; half the car over the tyres
DASH, SEAT_Z, X = -64., -610., 288.              # the board, where she sits, half the way between the seats
FLOOR, CUSHION = 340., 640.                      # 130 units of the game between them: her legs want no less
WHEEL = (-X, 1052., -450.)                       # no farther from her shoulders than her arms are long

CHROME, NICKEL, SILVER = dye(212, 214, 216, .13, True), dye(196, 190, 176, .24, True), dye(170, 172, 172, .36, True)
CREAM = dye(236, 226, 194, .17)
HIDE, HIDE_DARK, HIDE_WORN = dye(98, 46, 26, .56, False, True), dye(60, 28, 18, .72, False, True), dye(128, 70, 42, .48, False, True)
WALNUT, WALNUT_DARK = dye(104, 60, 30, .15), dye(66, 36, 18, .17)
CARPET = dye(56, 32, 24, .96, False, True)
CLOTH, CLOTH_FOLD = dye(150, 132, 96, .95), dye(104, 90, 64, .95)
BLACK, IRON, DARK = dye(16, 16, 17, .4), dye(30, 31, 32, .62), dye(9, 9, 10, .85)
RUBBER, TREAD = dye(20, 20, 21, .82), dye(26, 25, 24, .9)
FACE, INK = dye(20, 20, 22, .3), dye(232, 226, 204, .5)
STRAP, GLASS = dye(112, 62, 32, .6), ('carglass', (0., 0.))
RED, CLEAR = ('lens', (1., 0.)), ('lens', (0., 0.))


# ------------------------------------------------------------------------------------------------ surfaces
def curve(points, n=None, at=None):
    """A smooth line through points (any width), by the way along it."""
    q = np.asarray(points, float)
    t = np.r_[0, np.cumsum(np.maximum(np.linalg.norm(np.diff(q, axis=0), axis=1), 1e-6))]
    f = CubicSpline(t/t[-1], q)
    return f(np.linspace(0, 1, n) if at is None else np.asarray(at, float))


def outline(points, n):
    """n points at even distances along a smooth outline."""
    q = curve(points, 400)
    t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
    return np.stack([np.interp(np.linspace(0, t[-1], n), t, q[:, k]) for k in range(q.shape[1])], 1)


def normals(P):
    a, b = np.gradient(P, axis=0), np.gradient(P, axis=1)
    n = np.cross(a, b)
    l = np.linalg.norm(n, axis=-1, keepdims=True)
    return n/np.maximum(l, 1e-9)


def sheet(m, P, mat, ao=1., flip=False, skip=None, hard=False, both=False):
    """Quads over a grid of points (n, k, 3). mat, ao: one for all, or by (i, j). flip: the other side is the outside. skip(i, j): holes."""
    P = np.asarray(P, float)
    N = normals(P)*(-1 if flip else 1)
    light = np.broadcast_to(np.asarray(ao, float), P.shape[:2]) if not callable(ao) else None
    for i in range(P.shape[0]-1):
        for j in range(P.shape[1]-1):
            if skip and skip(i, j):
                continue
            k = [(i, j), (i+1, j), (i+1, j+1), (i, j+1)]
            if flip:
                k = k[::-1]
            p = np.array([P[a] for a in k])
            g = np.cross(p[1]-p[0], p[2]-p[0])+np.cross(p[2]-p[0], p[3]-p[0])
            if np.linalg.norm(g) < 1e-3:
                continue
            name, tex = (mat(i, j) if callable(mat) else mat), (0., 0.)
            if name is None:
                continue
            if isinstance(name, tuple):
                name, tex = name
            n = None if hard else np.array([N[a] for a in k])
            if n is not None and (n@g < 0).any():
                n = np.where((n@g < 0)[:, None], g/np.linalg.norm(g), n)
            a = np.array([light[c] for c in k]) if light is not None else ao(i, j)
            m.poly(p*MM, name, a, np.tile(tex, (4, 1)), n)
    if both:
        sheet(m, P, mat, ao, not flip, skip, hard)
    return m


def tube(m, path, r, mat, n=8, ao=1., cap=True):
    return bar(m, mat, np.asarray(path, float), r, n, cap, ao)


def spun(m, profile, n, mat, at, way='x', ao=1., sharp=40., arc=(0., 1.)):
    """bodywork.turned, about x, y or z through at; the profile runs from the outside inwards, (radius, along)."""
    if isinstance(mat, list):
        mat = mat+mat[-1:]*(len(profile)-1-len(mat))
    q = turned(Mesh(), profile, n, mat, sharp=sharp, ao=ao, arc=arc)
    o = np.asarray(at, float)*MM
    # x -> way, turned and not mirrored
    k = {'x': lambda p: p, '-x': lambda p: p*(-1, 1, -1), 'z': lambda p: np.stack([p[:, 2], p[:, 1], -p[:, 0]], 1)*(-1, 1, -1),
         '-z': lambda p: np.stack([p[:, 2], p[:, 1], -p[:, 0]], 1), 'y': lambda p: np.stack([-p[:, 1], p[:, 0], p[:, 2]], 1)}[way]
    for p, nn, mm, a, uv in q.f:
        m.f.append((k(p)+o, k(nn), mm, a, uv))
    return m


def words(m, text, at, right, up, high, mat, w=None, wide=None):
    """Letters of flat strokes: at is the middle of their foot."""
    lines, l = strokes(text, high)
    if wide and l > wide:
        high *= wide/l
        lines, l = strokes(text, high)
    w = (w or high*.16)/2
    o, r, u = (np.asarray(v, float) for v in (at, right, up))
    for q in lines:
        for a, b in zip(q[:-1], q[1:]):
            d = np.subtract(b, a)
            d = d/max(np.hypot(*d), 1e-9)*w
            s = np.array((-d[1], d[0]))
            p = [a-d-s, b+d-s, b+d+s, a-d+s]
            put(m, mat, [o+r*x+u*y for x, y in p])
    return m


def mirrored(m):
    """m and its mirror image in the car's middle."""
    q = Mesh()
    q.add(m)
    q.add(m, mirror=True)
    return q


# ------------------------------------------------------------------------------------------------ wheels
def wire_wheel(lod=0, fast=False):
    """Centre at the origin, axle along x, outside at +x: wire spokes in two rows, a hub nut with two ears. fast: they have run into a haze."""
    m, h = Mesh(), T/2
    n = (30, 14, 8)[lod]
    if lod == 2:
        turned(m, [(R, h), (250, h)], n, RUBBER)
        return turned(m, [(250, h-8), (0, h-20)], n, SILVER)
    if lod:
        turned(m, [(R-10, -h), (R, -h*.5), (R, h*.5), (R-14, h-6), (268, h-10), (246, h-14)], n, [RUBBER, TREAD, RUBBER, RUBBER, SILVER], sharp=60)
        turned(m, [(246, h-14), (228, 20), (226, -40)], n, SILVER)
    else:
        rib = [(R, -30), (R, -21), (R-6, -19), (R-6, -15), (R, -13), (R, -3), (R-6, -1.5), (R-6, 1.5), (R, 3), (R, 13), (R-6, 15), (R-6, 19), (R, 21), (R, 30)]
        turned(m, [(262, -56), (292, -h+4), (322, -h), (348, -h+14), (R-5, -44), *rib, (R-5, 44), (348, h-14), (322, h), (292, h-4), (262, 56)], n,
               [RUBBER]*4+[TREAD]*15+[RUBBER]*4, sharp=52)
        turned(m, [(262, 56), (268, 60), (262, 64), (246, 62), (240, 48), (228, 40), (224, 20), (224, -36), (236, -50), (262, -56)], n, SILVER, sharp=50)
        turned(m, [(262, -56), (262, -62), (236, -58), (218, -36), (218, 20), (222, 40), (236, 50)][::-1], n, SILVER, sharp=50, inside=True, ao=.7)
    count = 12 if lod else 24
    if fast:                                                    # as much of it as the wires cover at that radius (city_shaders.h, pane)
        rings, n_ = (46., 80., 130., 180., 226.), 28 if not lod else 14
        for a, b in zip(rings[:-1], rings[1:]):
            for k in range(n_):
                t0, t1 = math.tau*k/n_, math.tau*(k+1)/n_
                q = [(a, t0), (b, t0), (b, t1), (a, t1)]
                p = np.array([(-4., r*math.cos(t), r*math.sin(t)) for r, t in q])
                uv = [(.62, 4+min(.8, 48*5.4/(math.tau*r))) for r, _ in q]
                m.poly(p*MM, 'carglass', 1., uv, (1., 0, 0))
                m.poly(p[::-1]*MM, 'carglass', 1., uv[::-1], (-1., 0, 0))
    for i in range(0 if fast else count):                                      # the outer row, straight out, and the inner, crossed
        for row in ((1,) if lod else (0, 1, 1)):
            a = math.tau*(i+.5*row)/count
            for s in ((0,) if not row or lod else (-1, 1)):
                b = a+s*.42
                p = np.array((44. if not row else -26., 46*math.cos(b), 46*math.sin(b)))
                q = np.array((6. if not row else -14., 226*math.cos(a), 226*math.sin(a)))
                r = 6.5 if lod else 2.6
                tube(m, [p, q], r, SILVER, 3, cap=False)
                if row:
                    break_ = True
    turned(m, [(172, -62), (174, -16), (150, -8), (60, -6)], (24, 10)[lod], IRON, ao=.55)                   # the drum behind
    turned(m, [(62, -34), (58, -26), (40, -20), (37, 20), (54, 38), (56, 46), (42, 52), (40, 66), (30, 76), (0, 80)], (18, 8)[lod], CHROME, sharp=35)
    if fast and not lod:
        turned(m, [(78, 20), (78, 24), (52, 26)], 18, ('carglass', (.8, 4.3)))
    elif not lod:                                               # the ears
        for s in (1, -1):
            prof = [(66, -9*s), (66, 13*s), (72, 46*s), (69, 78*s), (60, 80*s), (56, 44*s), (52, 14*s)]
            for x, side in ((8, 1), (-8, -1)):
                p = [(u, v, x) for u, v in prof]
                g = np.cross(np.subtract(p[1], p[0]), np.subtract(p[2], p[0]))[2]
                put(m, CHROME, p if g*side > 0 else p[::-1])
            for a, b in zip(prof, prof[1:]+prof[:1]):
                q = [(*a, -8), (*b, -8), (*b, 8), (*a, 8)]
                c = np.mean(prof, 0)
                g = np.cross(np.subtract(q[1], q[0]), np.subtract(q[2], q[0]))
                put(m, CHROME, q if g[:2]@(np.mean([a, b], 0)-c) > 0 else q[::-1])
    return m


# ------------------------------------------------------------------------------------------------ the shapes
WING_F = [(2086, 452), (2052, 590), (1950, 728), (1780, 822), (1570, 852), (1350, 832), (1130, 752), (900, 624), (650, 494), (420, 410), (230, 374), (110, 366)]
WING_B = [(-800, 366), (-900, 392), (-1010, 480), (-1130, 632), (-1300, 780), (-1530, 846), (-1750, 812), (-1920, 706), (-2040, 556), (-2094, 420)]


def wing(path, inner, outer, lod, crown=44., lip=34.):
    """A crowned strip along a path (z, y) from the front; inner, outer: its edges by the way along."""
    n, k = (46, 13, 7)[lod], (11, 5, 3)[lod]
    s = np.linspace(0, 1, n)
    q = curve(path, at=s)
    d = np.gradient(q, axis=0)
    d /= np.linalg.norm(d, axis=1, keepdims=True)
    up = np.stack([d[:, 1], -d[:, 0]], 1)                       # outwards from the wheel
    up *= np.sign(up[len(up)//2, 1])
    a, b = np.interp(s, *np.transpose(inner)), np.interp(s, *np.transpose(outer))
    e = np.linspace(0, 1, k)
    x = a[:, None]+(b-a)[:, None]*(e+.06*np.sin(math.pi*2*e))
    c = crown*np.minimum(1, (b-a)/250)
    r = np.where(e < .12, 1-e/.12, 0)
    lift = c[:, None]*(1-np.abs(2*e-1)**2.6)-lip*(np.maximum(0, e-.86)/.14)**1.6-10*r
    return np.stack([x, q[:, 1][:, None]+up[:, 1][:, None]*lift, q[:, 0][:, None]+up[:, 0][:, None]*lift], -1), q, up


RADIATOR = [(168, 424), (214, 520), (240, 660), (248, 820), (232, 946), (178, 1030), (96, 1074), (0, 1088)]
COWL = [(420, 452), (458, 560), (484, 700), (490, 840), (462, 960), (372, 1052), (206, 1104), (0, 1120)]


def top_line(z):
    """The waist: high at the scuttle, down for her elbow, up again behind the seats and away to the tail."""
    return float(PchipInterpolator([-2300, -2150, -1950, -1650, -1350, -1120, -980, -860, -700, -470, -300, -190, -90, -40][::1],
                                   [742, 806, 882, 962, 1006, 1016, 996, 936, 872, 858, 906, 990, 1050, 1062])(z))


def stripe_y(z):
    """The cream line: level along the bonnet, then with the waist, nearer to it towards the tail."""
    if z > -168:
        return float(PchipInterpolator([-168, -60, 130, 700, 1470], [931, 940, 934, 908, 872])(z))
    return top_line(z)-74*float(np.clip((z+2230)/500+.4, .4, 1))


def half_wide(z):
    return float(PchipInterpolator([-2300, -2150, -1950, -1650, -1350, -1100, -800, -400, -100, 0], [352, 420, 484, 556, 604, 624, 632, 616, 532, 500])(z))


def side(z, k):
    """The flank at z from the sill to the waist: k points (x, y)."""
    w, h = half_wide(z), top_line(z)
    low = 404+max(0., (-1500-z)*.17)
    return outline([(w-74, low), (w-30, low+.16*(h-low)), (w-4, low+.42*(h-low)), (w+2, low+.66*(h-low)), (w-6, low+.88*(h-low)), (w-22, h)], k)


DOOR = (-792., -168.)                            # where the doors are cut out of the flanks: rear, front
SILL = 466.


class Tourer:
    sizes, rim, wheels = None, .69, 'wire'

    def __init__(self, lod=0):
        self.lod, self.fine = lod, lod == 0
        self.axles, self.R, self.T, self.wide = [(F, 1), (B, 1)], R, T, OUT
        self.doors, self.fits, self.flaps, self.shown, self.signs = {}, {}, {}, {}, {}
        self.main, self.loose = Mesh(), {}       # what stays; {name: (Mesh about its hinge, hinge, axis, degrees)}
        self.extent = (2210, -2470, 1330)
        self.sockets = dict(
            seat_driver=(-X, CUSHION, SEAT_Z), seat_front=(X, CUSHION, SEAT_Z), wheel=WHEEL,
            head_left=(352, 806, 1760), head_right=(-352, 806, 1760), tail_left=(664, 640, -2080), tail_right=(-664, 640, -2080),
            exhaust=(330, 270, -2290), plate_front=(0, 400, 2140), plate_rear=(0, 520, -2440), handle_0=(-650, 700, -700))
        half = Mesh()                            # the left one, mirrored
        for part in (self.wings, self.bonnet_sides, self.flanks, self.frame, self.lamps):
            part(half)
        self.main.add(half)
        self.main.add(half, mirror=True)
        for part in (self.radiator, self.bonnet_top, self.scuttle, self.deck, self.tail, self.middle):
            part(self.main)
        if lod < 2:
            self.cockpit(self.main)
            self.hood(self.main)
            self.screen(self.main)
        for s, name in ((1, 'left'), (-1, 'right')):
            d = self.door(s)
            o = np.array((s*half_wide(DOOR[0]), 0., DOOR[0]))             # hung at the back edge, as doors were
            self.loose[f'door_front_{name}'] = (Mesh().add(d, -o*MM), tuple(o), (0, 1, 0), -72.*s)
        if lod < 2:
            self.bake()

    # ---------------------------------------------------------------------------------------- wings and running boards
    def wings(self, m):
        f, lod = self.fine, self.lod
        P, q, up = wing(WING_F, [(0, 596), (.10, 520), (.3, 500), (.55, 506), (.75, 530), (1, 540)], [(0, 742), (.07, 812), (.2, 858), (.5, 866), (.8, 860), (1, 856)], lod)
        H, _, _ = wing(WING_B, [(0, 540), (.2, 540), (.5, 500), (.8, 500), (1, 520)], [(0, 856), (.2, 860), (.5, 866), (.8, 852), (.95, 806), (1, 770)], lod)
        for G in (P, H):
            sheet(m, G, PAINT, .98, flip=True)
            if lod < 2:
                N = normals(G)
                N = N*np.sign(N[len(N)//2, N.shape[1]//2, 1])
                sheet(m, G-N*5, DARK, .45)
                if f:                                            # a bead along the outer edge
                    tube(m, G[:, -1], 5.5, PAINT, 5)
                    tube(m, G[:, 0], 4., PAINT, 4)
        if lod == 2:
            put(m, IRON, [(540, 372, -800), (540, 372, 130), (856, 372, 130), (856, 372, -800)])
            return
        # the valance between wing and frame, and the board one steps on
        for G in (P, H):
            z, y, x = G[:, 0, 2], G[:, 0, 1], G[:, 0, 0]
            keep = y > 420
            low = np.where(keep, np.minimum(y-4, 430), y)
            V = np.stack([np.stack([x-2, y, z], 1), np.stack([x-26, y*.45+low*.55, z], 1), np.stack([np.full_like(x, 372.), low, z], 1)], 1)
            sheet(m, V, PAINT, .62, flip=G is H)
            sheet(m, V, DARK, .4, flip=G is P)
        cube(m, IRON, 536, 350, -806, 858, 366, 128, 'u')
        z = np.linspace(430, -900, 14 if f else 5)
        e = np.array([(half_wide(min(a, -60))-74 if a < 0 else 426., 408. if a < 0 else 456., a) for a in z])
        sheet(m, np.stack([e, np.stack([np.full(len(z), 540.), np.full(len(z), 366.), z], 1)], 1), PAINT, .6, flip=True)
        cube(m, RUBBER, 548, 366, -796, 846, 371, 118, 'd', ao=.9)
        if f:
            for i in range(9):                                   # its ribs, and strips of bright metal round it
                x = 570+i*31.
                cube(m, RUBBER, x, 371, -780, x+13, 375.5, 104, 'd', ao=.95)
            for x0, x1 in ((536, 548), (846, 860)):
                cube(m, NICKEL, x0, 352, -808, x1, 376, 130, 'd', 2)
        else:
            cube(m, NICKEL, 848, 352, -808, 860, 374, 130, 'd')

    # ---------------------------------------------------------------------------------------- the front
    def radiator(self, m):
        f, lod = self.fine, self.lod
        k = (17, 9, 6)[lod]
        q = outline(RADIATOR, k)
        half = lambda s, z: [np.stack([w*q[:, 0]*s, 424+(q[:, 1]-424)*(.5+.5*s)+(1-s)*40, np.full(k, z)], 1) for w in (1, -1)]

        def ring(s, z):
            a, b = half(s, z)
            return np.concatenate([a, b[-2::-1]])
        rows = [ring(.88, 1548), ring(.90, 1566), ring(.96, 1572), ring(1.004, 1562), ring(1.004, 1470)] if f else [ring(.88, 1550), ring(.95, 1572), ring(1.004, 1470)]
        sheet(m, np.array(rows), CHROME, 1.)
        core = ring(.89, 1540)
        c = np.array((0, 740, 1540.))
        for a, b in zip(core[:-1], core[1:]):
            put(m, DARK, [c, b, a] if np.cross(b-c, a-c)[2] > 0 else [c, a, b], .5)
        put(m, DARK, [core[0], core[-1], c][::-1] if np.cross(core[-1]-core[0], c-core[0])[2] < 0 else [core[0], core[-1], c], .5)
        cube(m, CHROME, -176, 412, 1474, 176, 446, 1566, 'b', 8 if f else 0)
        if lod == 2:
            return
        n = 25 if f else 9
        w, y = ring(.89, 0)[:, 0], ring(.89, 0)[:, 1]
        for i in range(n):                                       # upright slats, painted, and a bright one in the middle
            x = (i-(n-1)/2)*(430/n)
            top = np.interp(abs(x), q[::-1, 0]*.89, ring(.89, 0)[:k, 1][::-1])
            if abs(x) > q[:, 0].max()*.86:
                continue
            low = np.interp(abs(x), q[:4, 0]*.89, ring(.89, 0)[:4, 1], left=440)
            mid = i == (n-1)//2
            r = 9 if mid else 3.4 if f else 7
            put(m, CHROME if mid else PAINT, [(x-r, low, 1550), (x+r, low, 1550), (x+r, top, 1550), (x-r, top, 1550)], .9)
            if f:
                for s in (-1, 1):
                    e = [(x+s*r, low, 1536), (x+s*r, top, 1536), (x+s*r, top, 1550), (x+s*r, low, 1550)]
                    put(m, CHROME if mid else PAINT, e if s > 0 else e[::-1], .6)
        # filler cap with its thermometer, an enamel badge: E in a ring
        spun(m, [(40, 0), (40, 8), (33, 12), (30, 30), (34, 34), (32, 42), (0, 47)], 14 if f else 7, CHROME, (0, 1084, 1516), 'y')
        spun(m, [(24, -6), (26, 0), (24, 6), (19, 7), (0, 7)], 14 if f else 7, [CHROME, CHROME, CHROME, FACE], (0, 1156, 1516), 'z')
        spun(m, [(24, -6), (0, -7)], 14 if f else 7, CHROME, (0, 1156, 1516), 'z', ao=.8) if not f else spun(m, [(26, 0), (24, 6), (0, 6)], 14, CHROME, (0, 1156, 1516), '-z')
        if f:
            put(m, INK, [(-1.5, 1142, 1524), (1.5, 1142, 1524), (1.5, 1168, 1524), (-1.5, 1168, 1524)])
        spun(m, [(38, 0), (38, 5), (32, 7), (0, 7)], 18 if f else 8, [CHROME, CHROME, dye(18, 44, 78, .14)], (0, 1016, 1573), 'z')
        if f:
            words(m, 'E', (0, 1001, 1581), (1, 0, 0), (0, 1, 0), 30, CHROME, 5)

    def hull(self, zs):
        """Radiator to scuttle: the sections of the bonnet, from the lower edge on the left over the ridge."""
        k = (15, 8, 5)[self.lod]
        a, b = outline(RADIATOR, k)*(.985, .99)+(0, 4), outline(COWL, k)
        out = []
        for z in zs:
            t = np.clip((1470-z)/(1470-130), 0, 1)
            e = t**.86
            q = a*(1-e)+b*e
            q[:, 0] += 16*math.sin(math.pi*t)*np.sin(np.linspace(0, math.pi, k))
            out.append(np.concatenate([np.stack([q[:, 0], q[:, 1], np.full(k, z)], 1)]))
        return np.array(out)

    def bonnet_sides(self, m):
        f, lod = self.fine, self.lod
        zs = np.linspace(1470, 130, (22, 9, 4)[lod])
        P = self.hull(zs)
        sheet(m, P, PAINT, lambda i, j: .93)
        if lod == 2:
            return
        if f:
            for z, w in ((1462, 5), (126, 5)):                   # where it opens
                e = self.hull([z+w, z])
                sheet(m, e+normals(e)*1.2, DARK, .6)
        # louvres: a row of slits, each a lip that stands away behind
        n = 26 if f else 0
        S = self.hull(np.linspace(1470, 130, 120))
        t = np.linspace(0, 1, S.shape[1])

        def on(z, v, out=0.):
            i = np.clip((1470-z)/(1470-130)*119, 0, 118.999)
            j = np.clip(v, 0, 1)*(S.shape[1]-1)
            a, b, u, w = int(i), min(int(j), S.shape[1]-2), i % 1, j-min(int(j), S.shape[1]-2)
            p = (S[a, b]*(1-w)+S[a, b+1]*w)*(1-u)+(S[a+1, b]*(1-w)+S[a+1, b+1]*w)*u
            g = np.cross(S[a+1, b]-S[a, b], S[a, b+1]-S[a, b])
            g = g/np.linalg.norm(g)
            return p+g*np.sign(g[0])*out
        for i in range(n):
            z = 1330-i*42.
            for v0, v1 in ((.10, .44),):
                fr, re = 6., -20.
                vs = np.linspace(v0, v1, 4)
                front, back = np.array([on(z+fr, v, .8) for v in vs]), np.array([on(z+re, v, 12. if 0 < c < 3 else 1.) for c, v in enumerate(vs)])
                sheet(m, np.array([front, back]), PAINT, .95)
                root = np.array([on(z+re, v, -1.) for v in vs])
                sheet(m, np.array([back, root]), DARK, .3, hard=True)
        # a belt of hide round it, buckled on the flank
        for z in (930.,) if f else ():
            e = np.array([[on(z+dz, v, 5.) for v in np.linspace(0, 1, 13)] for dz in (22, -22)])
            sheet(m, e, STRAP, .95)
            for dz, up in ((22, True), (-22, False)):
                edge = np.array([[on(z+dz, v, o) for v in np.linspace(0, 1, 13)] for o in (0., 5.)])
                sheet(m, edge, STRAP, .8, flip=up)
            c = on(z, .30, 9.)
            for a, b in ((-30, -20), (20, 30)):
                put(m, CHROME, [on(z+a, .22, 9.), on(z+b, .22, 9.), on(z+b, .36, 9.), on(z+a, .36, 9.)][::-1])
            for v in (.22, .36, .29):
                put(m, CHROME, [on(z-30, v-.012, 9.5), on(z+30, v-.012, 9.5), on(z+30, v+.012, 9.5), on(z-30, v+.012, 9.5)])
        if f:                                                    # catches below
            for z in (1180, 430):
                p = on(z, .03, 4.)
                cube(m, CHROME, p[0]-6, p[1]-6, z-34, p[0]+7, p[1]+20, z+34, 'l', 4)
        self.stripe(m, np.linspace(1470, 130, 24 if f else 8), lambda z: self.hull([z])[0, :, :2])

    def stripe(self, m, zs, section, wide=7., mat=CREAM, out=1.8):
        """The coach line: at stripe_y on whatever the section (x, y) at z is."""
        P = []
        for z in zs:
            q, y = np.asarray(section(z)), stripe_y(z)
            k = np.argmax(q[:, 1] > q[:, 1].max()-1)+1
            P.append([(float(np.interp(y+d, q[:k, 1], q[:k, 0]))+out, y+d, z) for d in (-wide/2, wide/2)])
        P = np.array(P)
        sheet(m, P, mat, flip=normals(P)[len(P)//2, 0, 0] < 0)

    def brow_at(self, z):
        t = (126-z)/(126-DASH)
        a, b = self.brow[0], self.brow[-1]
        k = len(a)//2+1
        return (a*(1-t)+b*t)[:k, :2]

    def line(self, m, zs, v, wide, mat, out):
        """A painted or bright line along the bonnet at the share v of its section."""
        P = self.hull(zs)
        k = P.shape[1]-1
        j = v*k
        a = min(int(j), k-1)
        c = P[:, a]*(1-(j-a))+P[:, a+1]*(j-a)
        g = P[:, a+1]-P[:, a]
        g /= np.linalg.norm(g, axis=1, keepdims=True)
        n = np.cross(np.gradient(P[:, a], axis=0), g)
        n /= np.linalg.norm(n, axis=1, keepdims=True)
        n *= np.sign(n[:, :1])
        sheet(m, np.stack([c-g*wide/2+n*out, c+g*wide/2+n*out], 1), mat)

    def bonnet_top(self, m):
        f = self.fine
        if self.lod == 2:
            return
        zs = np.linspace(1466, 134, 12 if f else 4)
        y = np.array([self.hull([z])[0, -1, 1] for z in zs])
        P = np.array([[(-9, a-1.5, z), (-6, a+4, z), (6, a+4, z), (9, a-1.5, z)] for a, z in zip(y, zs)])
        sheet(m, P, NICKEL, flip=False)

    # ---------------------------------------------------------------------------------------- the tub
    def scuttle(self, m):
        """From the bonnet to the board: closed above, its end rolled over with hide."""
        f, lod = self.fine, self.lod
        k = (15, 8, 5)[lod]
        a = outline(COWL, k)
        zs = np.linspace(126, DASH, (7, 3, 2)[lod])
        end = outline([(half_wide(-60)-60, 410), (half_wide(-60)-6, 560), (half_wide(-60)+2, 760), (half_wide(-60)-4, 930), (half_wide(-60)-40, 1040), (356, 1112), (190, 1150), (0, 1160)], k)
        P = []
        for z in zs:
            t = (126-z)/(126-DASH)
            q = a*(1-t)+end*t
            P.append(np.concatenate([np.stack([q[:, 0], q[:, 1], np.full(k, z)], 1), np.stack([-q[-2::-1, 0], q[-2::-1, 1], np.full(k-1, z)], 1)]))
        self.brow = np.array(P)
        sheet(m, self.brow, PAINT, .95)
        if lod == 2:
            return
        q = Mesh()
        self.stripe(q, np.linspace(126, DASH, 5), self.brow_at)
        m.add(q)
        m.add(q, mirror=True)
        e = self.brow[-1]
        top = e[e[:, 1] > 1030]
        tube(m, top+(0, -2, -4), 15, HIDE, 8 if f else 4, .95)
        inner = [[(x*.945, 410+(y-410)*.965, z) for x, y, z in row] for row in self.brow[(1 if f else 0):]]      # follows the skin from within
        sheet(m, np.array(inner), HIDE_DARK, .5, both=True)

    def flanks(self, m):
        """The left side from the scuttle to the tail, less the door."""
        f, lod = self.fine, self.lod
        k = (12, 6, 4)[lod]
        zs = np.unique(np.concatenate([np.linspace(DASH, DOOR[1], (4, 2, 2)[lod]), np.linspace(DOOR[1], DOOR[0], (14, 5, 3)[lod]), np.linspace(DOOR[0], -2230, (26, 9, 5)[lod])]))[::-1]
        P = np.array([[(x, y, z) for x, y in side(z, k)] for z in zs])
        b = self.brow[-1][:P.shape[1]] if False else None
        inside = lambda i: DOOR[0]-.1 <= zs[i+1] and zs[i] <= DOOR[1]+.1
        sheet(m, P, PAINT, .95, skip=lambda i, j: inside(i))
        # under and round the door: the sill, and the thickness of the wall at both posts
        rows = [i for i in range(len(zs)) if DOOR[0]-.1 <= zs[i] <= DOOR[1]+.1]
        Q = []
        for i in rows:
            x = np.interp(SILL, P[i, :, 1], P[i, :, 0])
            Q.append([P[i, 0], (x-10, SILL*.6+P[i, 0, 1]*.4, zs[i]), (x, SILL, zs[i])])
        sheet(m, np.array(Q), PAINT, .85)
        if lod == 2:
            return
        sheet(m, np.array([[q[2], (q[2][0]-46, SILL, q[2][2])] for q in Q]), NICKEL if f else PAINT, .9)
        for z, way in ((DOOR[1], -1), (DOOR[0], 1)):
            q = np.array(side(z, k))
            e = [np.array([(x, y, z) for x, y in q]), np.array([(x-44, y, z) for x, y in q])]
            sheet(m, np.array(e), PAINT, .7, flip=way > 0, hard=True)
        # the lining, the roll of hide along the edge
        zi = [z for z in zs if z > -1330]
        L = np.array([[(x-44, y, z) for x, y in side(z, k)] for z in zi])
        sheet(m, L, HIDE_DARK, .7, flip=True, skip=lambda i, j: DOOR[0]-.1 <= zi[i+1] and zi[i] <= DOOR[1]+.1)
        for a, b_ in ((-46, DOOR[1]), (DOOR[0], -1250)):
            z = np.linspace(a, b_, 8 if f else 4)
            tube(m, [(half_wide(q)-44, top_line(q)+4, q) for q in z], 19, HIDE, 8 if f else 4, .97)
        if f:                                                    # the line from the bonnet runs on to the tail
            z = zs[(zs < DOOR[0]+1)]
            self.stripe(m, z, lambda q: side(q, 40))
            self.stripe(m, zs[(zs > DOOR[1]-1)], lambda q: side(q, 40))

    def door(self, s):
        """One door as it stands shut; s: 1 the left one."""
        f, lod = self.fine, self.lod
        m = Mesh()
        k = (12, 6, 4)[lod]
        zs = np.linspace(DOOR[1]-3, DOOR[0]+3, (14, 5, 3)[lod])
        P = []
        for z in zs:
            q = np.array(side(z, 40))
            y = np.linspace(SILL+3, top_line(z), k)
            P.append([(np.interp(v, q[:, 1], q[:, 0]), v, z) for v in y])
        P = np.array(P)
        sheet(m, P, PAINT, .95)
        if lod < 2:
            C = P-(38., 0., 0.)
            sheet(m, C, HIDE_DARK, .8, flip=True)
            for i, way in ((0, 1), (-1, -1)):
                sheet(m, np.array([P[i], C[i]]), PAINT, .7, flip=way < 0, hard=True)
            sheet(m, np.array([P[:, 0], C[:, 0]]), PAINT, .6, flip=False, hard=True)
            tube(m, [(p[0]-19, p[1]+4, p[2]) for p in P[:, -1]], 19, HIDE, 8 if f else 4, .97)
        if f:
            # a pocket with a flap, a panel with a bead, the lever, the handle outside
            x = float(C[:, 3, 0].min())
            cube(m, HIDE, x-16, 520, -700, x+4, 690, -300, 'r', 5, .9)
            cube(m, HIDE_WORN, x-20, 660, -706, x-2, 712, -294, 'r', 4, .95)
            for z in (-600, -400):
                spun(m, [(7, 0), (6, 4), (0, 5)], 8, NICKEL, (x-20, 676, z), '-x')
            tube(m, [(x-2, 800, -232), (x-24, 800, -232), (x-26, 796, -300)], 6.5, CHROME, 6)
            q = np.array(side(-250, 40))
            hx = float(np.interp(792, q[:, 1], q[:, 0]))
            spun(m, [(17, 0), (15, 5), (0, 6)], 12, CHROME, (hx, 792, -250), 'x')
            tube(m, [(hx+4, 792, -250), (hx+26, 792, -250), (hx+30, 789, -300), (hx+24, 786, -352)], [7, 7, 7, 5], CHROME, 7)
            for y in (560, 790):                                 # hinges, at the rear
                q = np.array(side(DOOR[0]+10, 40))
                hx2 = float(np.interp(y, q[:, 1], q[:, 0]))
                tube(m, [(hx2+5, y-34, DOOR[0]+4), (hx2+5, y+34, DOOR[0]+4)], 8.5, CHROME, 8)
            self.stripe(m, zs, lambda q: side(q, 40))
        if s > 0:
            return m
        o = Mesh()
        o.add(m, mirror=True)
        return o

    def deck(self, m):
        """Behind the seats: closed, falling away to the tail, a lid in it."""
        f, lod = self.fine, self.lod
        zs = np.linspace(-1215, -2230, (16, 7, 4)[lod])
        k = (13, 7, 5)[lod]
        P = []
        for z in zs:
            w, h = side(z, 9)[-1]
            a = np.linspace(-1, 1, k)
            c = 46*np.clip((-1180-z)/240, 0, 1)*np.clip((z+2420)/420, .3, 1)
            P.append(np.stack([a*w, h+c*(1-np.abs(a)**2.4), np.full(k, z)], 1))
        P = np.array(P)
        sheet(m, P, PAINT, 1., flip=True)
        self.back = P
        if f:                                                    # the lid of the boot, with two bright handles
            q = curve([(-300, -1480), (-318, -1520), (-300, -2040), (-250, -2096), (250, -2096), (300, -2040), (318, -1520), (300, -1480), (0, -1470), (-300, -1480)], 61)
            y = lambda x, z: float(np.interp(z, zs[::-1], [np.interp(x, p[:, 0], p[:, 1]) for p in P[::-1]]))
            e = np.array([(x, y(x, z)+1.2, z) for x, z in q])
            d = np.gradient(e, axis=0)
            n = np.stack([d[:, 2], 0*d[:, 0], -d[:, 0]], 1)
            n /= np.linalg.norm(n, axis=1, keepdims=True)
            sheet(m, np.stack([e-n*2.5, e+n*2.5], 1), DARK, .6, both=True)
            for x in (-190, 190):
                p = np.array((x, y(x, -2060)+8, -2060.))
                tube(m, [p+(-34, -4, 0), p+(-30, 10, 0), p+(30, 10, 0), p+(34, -4, 0)], 5, CHROME, 6)
            for x in (-210, 210):                                # hinges
                p = y(x, -1492)
                tube(m, [(x-32, p+4, -1486), (x+32, p+4, -1486)], 7, CHROME, 7)

    def tail(self, m):
        """The rounded end, the spare wheel on it, lamps, plate and the bumper."""
        f, lod = self.fine, self.lod
        q = side(-2230, (12, 6, 4)[lod])
        top = self.back[-1]
        ring = np.concatenate([np.stack([q[:, 0], q[:, 1], np.full(len(q), -2230.)], 1), top[::-1][1:-1], np.stack([-q[::-1, 0], q[::-1, 1], np.full(len(q), -2230.)], 1)])
        c = np.array((0, 610., -2282.))
        mid = ring*(.86, .86, 1)+(0, .14*610, 0)
        mid[:, 2] = -2272.
        G = np.array([ring, mid, np.tile(c, (len(ring), 1))])
        sheet(m, G, PAINT, .9)
        put(m, DARK, [ring[0], ring[-1], (-300, 440, -2160), (300, 440, -2160)][::-1], .4)
        w = wire_wheel(min(lod, 1) if lod else 0)
        s = Mesh()
        for p, n, mm, a, uv in w.f:                              # its outside looks back
            r = lambda v: np.stack([v[:, 2], v[:, 1], -v[:, 0]], 1)
            s.f.append((r(p), r(n), mm, a, uv))
        m.add(s, np.array((0, 700, -2356))*MM)
        if lod == 2:
            return
        tube(m, [(0, 700, -2240), (0, 700, -2330)], 40, IRON, 8, .6)
        # number plates of the time, white on black; a nought in front, as nobody's ever had
        for z, y, s, l in ((-2446, 446, -1, 520), (2150, 312, 1, 470)):
            cube(m, BLACK, -l/2, y, z-5, l/2, y+104, z+5, '', 3 if f else 0)
            if f:
                a, r = z+s*6, (s, 0, 0)
                words(m, 'KMR 035', (0, y+18, a), r, (0, 1, 0), 68, INK, 10)
                for y0, y1 in ((y+3, y+6), (y+98, y+101)):
                    p = [(-l/2+4, y0, a), (l/2-4, y0, a), (l/2-4, y1, a), (-l/2+4, y1, a)]
                    put(m, INK, p if s > 0 else p[::-1])
        if f:                                                    # a hooded lamp over the rear one
            tube(m, [(-34, 566, -2446), (34, 566, -2446)], 13, CHROME, 8)
            tube(m, [(0, 566, -2446), (0, 574, -2400)], 6, CHROME, 5)
        tube(m, [(-150, 460, -2280), (-150, 460, -2440)], 7, IRON, 5)
        tube(m, [(150, 460, -2280), (150, 460, -2440)], 7, IRON, 5)
        # bumpers: one slender blade each
        for z, y, w_, bow in ((2196, 474, 735, -70), (-2510, 384, 700, 60)):
            n = 21 if f else 9
            x = np.linspace(-w_, w_, n)
            zz = z+bow*(x/w_)**2+np.sign(bow)*70*np.maximum(0, np.abs(x)/w_-.86)**1.2*6
            prof = [(0, -36), (9, -22), (12, 0), (9, 22), (0, 36), (-5, 22), (-7, 0), (-5, -22), (0, -36)] if f else [(0, -36), (11, 0), (0, 36), (-6, 0), (0, -36)]
            s = 1 if z > 0 else -1
            sheet(m, np.array([[(a, y+v, b+s*u) for u, v in prof] for a, b in zip(x, zz)]), CHROME, flip=s < 0)
            for a in (-330, 330):
                tube(m, [(a, 380, z-s*170), (a, y, z-s*8)], 12, IRON, 5)

    def middle(self, m):
        """Under it: axles, the gearbox and shaft, the pipe."""
        lod, f = self.lod, self.fine
        put(m, DARK, [(-372, 398, -2150), (372, 398, -2150), (372, 398, 1440), (-372, 398, 1440)], .35)
        if lod == 2:
            return
        n = 8 if f else 5
        tube(m, [(-640, 362, F), (-420, 300, F), (420, 300, F), (640, 362, F)], 25, IRON, n, .7)
        tube(m, [(-640, 362, B), (640, 362, B)], 38, IRON, n, .6)
        spun(m, [(60, -120), (128, -70), (140, 0), (128, 70), (60, 120)], 12 if f else 7, IRON, (0, 362, B), 'x', .6)
        tube(m, [(0, 362, B+110), (0, 392, -300)], 32, IRON, n, .5)
        tube(m, [(-560, 330, F-150), (560, 330, F-150)], 11, IRON, 5, .7)                   # the track rod
        pipe = [(230, 420, 900), (262, 330, 600), (270, 280, 200), (270, 268, -500), (300, 268, -1300), (330, 268, -1900), (330, 268, -2290)]
        tube(m, curve(pipe, 18 if f else 7), 24, SILVER, n, .75)
        spun(m, [(24, -560), (62, -540), (64, 160), (24, 180)], 12 if f else 7, SILVER, (284, 268, -900), '-z', .7)
        if f:                                                    # a fishtail
            sheet(m, np.array([[(330+w*c, 268+h*s_, z) for c, s_ in ((1, 0), (.7, .8), (0, 1), (-.7, .8), (-1, 0), (-.7, -.8), (0, -1), (.7, -.8), (1, 0))]
                               for z, w, h in ((-2270, 25, 25), (-2330, 44, 17), (-2380, 60, 14))]), SILVER, both=True)
        # the apron between the horns of the frame
        a = np.linspace(-1, 1, 9 if f else 5)
        P = np.array([[(x*348, 420-60*u**1.4-14*x*x, 1480+u*560) for x in a] for u in np.linspace(0, 1, 7 if f else 3)])
        sheet(m, P, PAINT, .85, flip=False)

    def frame(self, m):
        f, lod = self.fine, self.lod
        if lod == 2:
            return
        cube(m, IRON, 316, 322, -2096, 376, 396, 1560, 'u', ao=.6)
        tube(m, curve([(346, 360, 1540), (346, 372, 1760), (346, 352, 1960), (346, 296, 2092)], 9 if f else 4), 30, IRON, 7 if f else 4, .85)
        for zc, z0, z1, y0 in ((F, 2076, 1040, 292), (B, -1010, -2100, 330)):             # springs, leaf on leaf
            for i in range(4 if f else 1):
                k = 1-.2*i
                z = np.linspace(zc+(z0-zc)*k, zc+(z1-zc)*k, 9 if f else 4)
                y = y0-44*(1-((z-zc)/((z0-z1)/2))**2)-i*8
                w = 26
                top = np.array([[(346-w, b+4, a), (346+w, b+4, a), (346+w, b-4, a), (346-w, b-4, a), (346-w, b+4, a)] for a, b in zip(z, y)])
                sheet(m, top, IRON, .7, hard=True)
        if f:                                                    # friction dampers
            for z in (F-90, B+120):
                spun(m, [(44, 0), (44, 14), (30, 20), (0, 22)], 12, IRON, (378, 380, z), 'x', .8)
                tube(m, [(394, 380, z), (400, 330, z+(90 if z > 0 else -110))], 9, IRON, 5, .7)

    # ---------------------------------------------------------------------------------------- lamps and bright work
    def lamps(self, m):
        f, lod = self.fine, self.lod
        n = (24, 10, 6)[lod]
        at = (352, 806, 1690)
        bowl = [(14, -168), (52, -140), (92, -84), (118, -18), (126, 30), (133, 34), (135, 46), (130, 56), (118, 58)][::-1]
        spun(m, [(r, z) for r, z in bowl], n, CHROME, at, 'z')
        self.glass(m, at[0], at[1], at[2]+52, 119, CLEAR, n, 1, 16)
        if lod == 2:
            return
        if f:                                                    # three bright bars over the glass
            for x in (-40, 0, 40):
                h = math.sqrt(119**2-x*x)-3
                tube(m, [(at[0]+x, at[1]-h, at[2]+56), (at[0]+x, at[1], at[2]+76), (at[0]+x, at[1]+h, at[2]+56)], 3, CHROME, 5)
        bar_ = curve([(0, 744, 1668), (180, 752, 1672), (352, 762, 1676), (520, 776, 1672), (640, 800, 1640)], 9 if f else 4)
        tube(m, bar_, 15, CHROME, 8 if f else 5)
        tube(m, [(352, 762, 1676), (352, 700, 1676)], 17, CHROME, 7 if f else 4)
        # horns: a trumpet under each lamp
        spun(m, [(66, 66), (60, 60), (34, 22), (20, -40), (15, -120), (24, -126), (26, -176), (0, -180)], n, CHROME, (196, 610, 1700), 'z')
        spun(m, [(64, 65), (32, 22), (14, -40), (0, -50)], n, DARK, (196, 610, 1700), 'z', .4) if not f else self.throat(m, (196, 610, 1700), n)
        tube(m, [(196, 632, 1690), (196, 752, 1672)], 8, CHROME, 6 if f else 4)
        # side lamps on the wings, tail lamps on the rear ones
        w = (686, 912, 1560)
        spun(m, [(3, -86), (22, -60), (36, -14), (38, 14), (41, 18), (38, 26), (33, 27)][::-1], 14 if f else 6, CHROME, w, 'z')
        self.glass(m, w[0], w[1], w[2]+26, 33, CLEAR, 14 if f else 6, 1, 8)
        tube(m, [(686, 884, 1552), (686, 878, 1552)], 12, CHROME, 6)
        t = (664, 640, -2074)
        spun(m, [(12, 60), (40, 46), (48, 10), (50, -10), (46, -18), (40, -19)][::-1], 14 if f else 6, CHROME, t, 'z')
        self.glass(m, t[0], t[1], t[2]-18, 41, RED, 14 if f else 6, -1, 9)

    def throat(self, m, at, n):
        q = spun(Mesh(), [(65, 66), (58, 58), (32, 20), (17, -40), (0, -60)], n, dye(120, 20, 18, .35), at, 'z', .6)
        for p, nn, mm, a, uv in q.f:                             # from within
            m.f.append((p[::-1], -nn[::-1], mm, a[::-1], uv[::-1]))

    def glass(self, m, x, y, z, r, mat, n, s, bulge):
        """A round lens with the whole picture of a lamp on it (city_shaders.h, lens); s: 1 it looks ahead."""
        name, (code, _) = mat
        rings = (r, r*.55, 0.) if self.fine else (r, 0.)
        for a, b in zip(rings[:-1], rings[1:]):
            for i in range(n):
                t0, t1 = math.tau*i/n, math.tau*(i+1)/n
                q = [(a, t0), (a, t1), (b, t1), (b, t0)] if b else [(a, t0), (a, t1), (0., 0.)]
                p = np.array([(x+s*k*math.cos(t), y+k*math.sin(t), z+s*bulge*(1-(k/r)**2)) for k, t in q])
                nn = np.array([(s*.35*k/r*math.cos(t), .35*k/r*math.sin(t), s) for k, t in q])
                uv = [(code+.4*k/r*math.cos(t), .5+.5*k/r*math.sin(t)) for k, t in q]
                m.poly(p*MM, name, 1., uv, nn/np.linalg.norm(nn, axis=1, keepdims=True))

    # ---------------------------------------------------------------------------------------- inside
    def cockpit(self, m):
        f = self.fine
        w = lambda z: half_wide(z)-52
        zs = np.linspace(110, -1240, 9 if f else 4)
        sheet(m, np.array([[(-min(w(min(z, -60)), 540), FLOOR+max(0, (z+20)*1.1), z), (min(w(min(z, -60)), 540), FLOOR+max(0, (z+20)*1.1), z)] for z in zs]), CARPET, .55, both=True)
        x = np.linspace(-430, 430, 9 if f else 3)
        sheet(m, np.array([np.stack([x, np.full(len(x), FLOOR), np.full(len(x), 112.)], 1), np.stack([x*.98, 1050-120*(np.abs(x)/430)**2.2, np.full(len(x), 116.)], 1)]), CARPET, .5, flip=False)
        z = np.linspace(100, -1236, 13 if f else 5)                    # its edge turned up against the sills
        for s in (-1, 1):
            e = [[(s*min(w(min(a, -60)), 540), FLOOR+max(0, (a+20)*1.1), a), (s*(half_wide(min(a, -60))-(50 if a < -60 else 92)), 474., a)] for a in z]
            e = np.array(e)
            way = normals(e)[len(e)//2, 0, 0]*s > 0
            sheet(m, e, CARPET, .5, flip=way)
            sheet(m, e, DARK, .4, flip=not way)
        # the tunnel
        a = np.linspace(0, math.pi, 9 if f else 5)
        sheet(m, np.array([[(118*math.cos(t), FLOOR-6+130*math.sin(t)*(1 if z < -200 else 1.15), z) for t in a] for z in (110, -200, -640, -1230)]), CARPET, .7, flip=False)
        # the wall behind the seats, up to the deck
        k = 9 if f else 5
        x = np.linspace(-w(-1230), w(-1230), k)
        y = np.array([top_line(-1230)+46*(1-abs(v/w(-1230))**2.4)*.2 for v in x])
        sheet(m, np.array([np.stack([x, np.full(k, FLOOR), np.full(k, -1236.)], 1), np.stack([x, y, np.full(k, -1236.)], 1)]), HIDE_DARK, .6, flip=True)
        for s in (-1, 1):
            self.seat(m, s*X)
        self.rug(m)
        self.board(m)
        self.wheel_(m)
        # levers: gears in the middle, the brake at her left hand
        knob = np.array((-30., 850., -540.))
        g = curve([(0, FLOOR+130, -318), (-4, 600, -336), (-14, 740, -420), knob-(0, 12, 0)], 9 if f else 4)
        tube(m, g, 8, CHROME, 7 if f else 4)
        spun(m, [(27, -8), (24, 14), (12, 25), (0, 27)][::1], 12 if f else 6, BLACK, knob, 'y')
        if f:
            spun(m, [(27, -8), (24, -18), (12, -26)][::-1], 12, BLACK, knob, 'y')
        spun(m, [(52, 0), (44, 12), (20, 34), (0, 40)], 12 if f else 6, HIDE, (0, FLOOR+130, -318), 'y', .8)
        tube(m, [(40, FLOOR+120, -300), (44, 640, -262), (46, 716, -246)], 9, CHROME, 7 if f else 4)
        tube(m, [(46, 706, -249), (49, 776, -234)], 13, BLACK, 8 if f else 5)
        if f:                                                    # pedals, a rest for the other foot
            for x, h in ((-X-86, 452), (-X, 462), (-X+92, 458)):
                tube(m, [(x, 640, 90), (x, h+40, 40), (x, h, 14)], 7, IRON, 5, .6)
                cube(m, NICKEL, x-26, h-34, 2, x+26, h+22, 12, 'b', 3, .8)
            put(m, HIDE_DARK, [(X-150, 420, 40), (X+150, 420, 40), (X+150, 540, 100), (X-150, 540, 100)][::-1], .6)

    def rug(self, m):
        """A tartan rug, folded twice, on the seat beside her."""
        if not self.fine:
            return
        red, green, navy, pale = dye(122, 24, 30, .95), dye(24, 58, 42, .95), dye(22, 28, 52, .95), dye(206, 190, 140, .95)
        n = 25                                                   # as many threads as the pattern has
        stripe = lambda i: {2: green, 3: navy, 4: green, 7: pale, 10: green, 11: navy, 12: green, 15: pale, 18: green, 19: navy, 20: green, 23: pale}.get(i)
        x, z = np.linspace(X-150, X+162, n), np.linspace(-470, -770, n)
        turn = math.radians(9)
        for fold, (y, grow) in enumerate(((652, 1.), (672, .985), (691, .965))):
            P = np.array([[(X+((a-X)*math.cos(turn)+(b+620)*math.sin(turn))*grow, y+16+3.5*math.sin(a*.021+fold)*math.cos(b*.024)-9*max(0, abs(a-X-6)/156-.86)/.14, -620+((b+620)*math.cos(turn)-(a-X)*math.sin(turn))*grow) for a in x] for b in z])
            if fold == 2:
                sheet(m, P, lambda i, j: (stripe(i) if (i+j) % 2 else stripe(j)) or stripe(j) or stripe(i) or red, .97, both=True)
            for e, flip in ((P[0], False), (P[-1], True), (P[:, 0], True), (P[:, -1], False)):
                sheet(m, np.array([e, e-(0, 17, 0)]), lambda i, j: stripe(j) or red, .8, both=True)

    def seat(self, m, x):
        """A bucket in pleated hide; its back stands well behind her, for what she carries on it."""
        f = self.fine
        half, n = 236, 8
        k = n*4+1 if f else 5
        a = np.linspace(-1, 1, k)
        pleat = (np.abs(np.sin(math.pi*(a+1)/2*n))**.6*13-13)*(np.abs(a) < .86) if f else 0*a
        roll = 46*np.maximum(0, np.abs(a)-.74)/.26
        # cushion, from its rear edge over the front down to the floor
        rows = [(-880, 616), (-760, 630), (-600, 642), (-450, 652), (-372, 648), (-340, 618), (-334, 540), (-340, 400)]
        P = np.array([[(x+half*v*(1 if z > -860 else .96), y+(p+r if i < 5 else p*.6+r*.3), z) for v, p, r in zip(a, pleat, roll)] for i, (z, y) in enumerate(rows)])
        sheet(m, P, lambda i, j: HIDE_WORN if f and i in (1, 2) and abs(a[j]) < .5 else HIDE, .92, flip=False)
        for s in (-1, 1):
            e = P[:, -1 if s > 0 else 0]
            sheet(m, np.array([e, e*(1, 0, 1)+(0, 380, 0)]), HIDE_DARK, .6, both=True)
        # the back: leans, dished in the middle, a roll round its edge
        rows = [(-862, 616), (-880, 710), (-908, 830), (-938, 950), (-960, 1036), (-980, 1072), (-1010, 1074), (-1026, 1040)]
        dish = 40*(1-np.abs(a)**2.2)
        P = np.array([[(x+half*v*(1 if y < 990 else .985-.05*(y-990)/80), y+(24*(1-v*v) if y > 1020 else 0),
                        z+(p+r*1.1-d*min(1, (y-596)/120)*(1 if i < 5 else .55 if i == 5 else 0) if i < 6 else 0)) for v, p, r, d in zip(a, pleat, roll, dish)] for i, (z, y) in enumerate(rows)])
        sheet(m, P, HIDE, .94, flip=False)
        b = [(-1026, 1040), (-1012, 820), (-982, 600), (-956, 400)]
        Q = np.array([[(x+half*v*.97, y+(24*(1-v*v) if y > 1020 else 0), z-14*(1-v*v)) for v in np.linspace(-1, 1, 9 if f else 3)] for z, y in b])
        sheet(m, Q, HIDE_DARK, .7, flip=False)
        for s in (-1, 1):
            e = [P[i, -1 if s > 0 else 0] for i in range(7)]
            g = [(x+s*half*.97, y, -1008+(1040-y)*.12) for _, y, _ in e]
            sheet(m, np.array([e, g]), HIDE_DARK, .8, both=True)
        t = [P[7], Q[0, np.linspace(0, Q.shape[1]-1, k).round().astype(int)]]          # and over the top to the back of it
        sheet(m, np.array(t), HIDE_DARK, .8, both=True)

    def board(self, m):
        """Walnut from side to side, two large dials before her, small ones in the middle, the maker's plate."""
        f = self.fine
        e = self.brow[-1]
        e = e[e[:, 1] > 880]
        z = DASH-14
        top = np.array([(x*.93, 860+(y-860)*.955, z) for x, y, _ in e])
        low = np.array([(x*.93, 868+18*(1-(x/480)**2)*0, z) for x, _, _ in e])
        sheet(m, np.array([low, top]), WALNUT, .95, flip=True, hard=True)
        sheet(m, np.array([low+(0, 0, 0), low+(0, -14, 10), low+(0, -14, 60)]), WALNUT_DARK, .7, flip=True)
        if not f:
            for x in (-X-74, -X+74, 0):
                spun(m, [(50, 2), (0, 3)], 8, FACE, (x, 1010, z), '-z')
            return
        a = z-1
        tube(m, [(x, y, z-1) for x, y, _ in top], 5, WALNUT_DARK, 5)

        def dial(x, y, r, ticks, angle, text=''):
            spun(m, [(r+7, 0), (r+7, -9), (r+3, -13), (r, -9)][::-1] if False else [(r+7, 0), (r+7, 9), (r+3, 13), (r, 7), (0, 7)], 26 if r > 40 else 18, [CHROME, CHROME, CHROME, FACE], (x, y, a), '-z')
            f0 = a-8
            for i in range(ticks):                               # from seven o'clock round to five, as one looks ahead
                t = math.radians(225-270*i/(ticks-1))
                c, s = math.cos(t), math.sin(t)
                l = .20 if i % 2 == 0 else .11
                p = [np.array((x-c*r*q-(-s)*v, y+s*r*q+c*v, f0)) for q, v in ((.94, -1.4), (.94, 1.4), (.94-l, 1.4), (.94-l, -1.4))]
                g = np.cross(p[1]-p[0], p[2]-p[0])[2]
                put(m, INK, p if g < 0 else p[::-1])
            t = math.radians(angle)
            c, s = math.cos(t), math.sin(t)
            p = [np.array((x-c*r*q+s*v, y+s*r*q+c*v, f0-2)) for q, v in ((-.18, -2.4), (-.18, 2.4), (.80, .7), (.80, -.7))]
            g = np.cross(p[1]-p[0], p[2]-p[0])[2]
            put(m, CREAM, p if g < 0 else p[::-1])
            spun(m, [(5, 0), (4, 3), (0, 4)], 8, BLACK, (x, y, f0-1), '-z')
            if text:
                words(m, text, (x, y-r*.52, f0-.5), (-1, 0, 0), (0, 1, 0), r*.17, INK, r*.028)
        dial(-X-78, 1000, 60, 15, 214, 'MILES')
        dial(-X+78, 1000, 60, 13, 208, 'REVS')
        for i, (x, y, t, n) in enumerate(((-84, 1042, 96, 5), (-84, 958, 60, 5), (6, 1042, 130, 5), (6, 958, 24, 13), (96, 1000, 150, 5))):
            dial(x, y, 30, n, t, ('OIL', 'WATER', 'PETROL', '', 'AMPS')[i])
        for i in range(5):                                       # a row of switches, the starter, the lock
            spun(m, [(9, 0), (8, 5), (3, 6), (4, 18), (0, 19)], 9, CHROME, (-150+i*48-10, 902, a), '-z')
        spun(m, [(17, 0), (17, 5), (12, 8), (11, 14), (0, 15)], 12, [CHROME, CHROME, dye(130, 22, 18, .3)], (112, 904, a), '-z')
        # glove box, a rail to hold on to, the maker's plate
        put(m, WALNUT_DARK, [(180, 890, a-.6), (430, 890, a-.6), (420, 1030, a-.6), (186, 1050, a-.6)][::-1], 1.)
        put(m, WALNUT, [(185, 895, a-1.2), (425, 895, a-1.2), (415, 1025, a-1.2), (191, 1045, a-1.2)][::-1], 1.)
        spun(m, [(9, 0), (9, 5), (0, 8)], 10, CHROME, (206, 966, a-1), '-z')
        tube(m, [(236, 1072, a+2), (236, 1072, a-34), (380, 1056, a-34), (380, 1056, a+2)], 8, CHROME, 7)
        cube(m, NICKEL, 232, 940, a-5, 396, 984, a-1, 'f', 2)
        words(m, 'ELDERMERE', (314, 961, a-5.6), (-1, 0, 0), (0, 1, 0), 15, BLACK, 2.2)
        words(m, 'KINGSMERE 1935', (314, 946, a-5.6), (-1, 0, 0), (0, 1, 0), 9, BLACK, 1.4)

    def wheel_(self, m):
        """Thin rimmed, four sprung spokes; it stays with the body, and turns with .loose['steer'] when taken apart."""
        f = self.fine
        q = Mesh()
        r, n = 204, 40 if f else 14
        ring = [(r*math.cos(t), r*math.sin(t), 0.) for t in np.linspace(0, math.tau, n+1)]
        tube(q, ring, 11.5, BLACK, 8 if f else 4, cap=False)
        if f:                                                    # a grip bound with cord where her hands lie
            for c in (math.radians(12), math.radians(168)):
                tube(q, [(r*math.cos(t), r*math.sin(t), 0.) for t in np.linspace(c-.3, c+.3, 8)], 12.8, HIDE_WORN, 8)
        for i in range(4):
            t = math.pi/4+i*math.pi/2
            for d in ((-9, 0, 9) if f else (0,)):
                p = np.array((-math.sin(t), math.cos(t), 0))*d
                tube(q, [p+np.array((math.cos(t)*38, math.sin(t)*38, -14.)), p+np.array((math.cos(t)*(r-6), math.sin(t)*(r-6), 0.))], 2.6 if f else 5, CHROME, 4, cap=False)
        spun(q, [(46, -20), (46, -8), (34, 2), (20, 6), (0, 8)], 18 if f else 8, [BLACK, BLACK, CHROME, CHROME], (0, 0, 0), 'z')
        spun(q, [(46, -20), (0, -20)], 18 if f else 8, BLACK, (0, 0, 0), '-z', .5) if not f else None
        # it looks at her: tilted back
        a = math.radians(33)
        self.steer_at = np.array(WHEEL)
        self.steer_axis = np.array((0., math.sin(a), -math.cos(a)))
        self.rim_ = Mesh()
        T_ = np.array([(-1, 0, 0), (0, math.cos(a), math.sin(a)), tuple(self.steer_axis)])       # its own x, y, z in the car's axes
        for p, nn, mm, ao, uv in q.f:
            self.rim_.f.append((p@T_, nn@T_, mm, ao, uv))
        self.loose['steer'] = (self.rim_, tuple(self.steer_at), tuple(self.steer_axis), 0.)
        o = self.steer_at
        tube(m, [o-self.steer_axis*14, o-self.steer_axis*430], 19, BLACK, 9 if f else 5, .8)
        if f:
            tube(m, [o-self.steer_axis*40+(0, 0, 0), o-self.steer_axis*40+(-96, 14, 0)], 4, CHROME, 5)
            spun(m, [(9, -8), (9, 8), (0, 10)], 8, BLACK, o-self.steer_axis*40+(-100, 15, 0), '-x')
            # the bulb of a horn beside the pillar of the screen
            h = np.array((-half_wide(-60)-6, 1010., 40.))
            spun(m, [(6, -52), (30, -36), (40, -6), (36, 24), (18, 44), (13, 60)][::-1], 14, BLACK, h, 'z')
            tube(m, [h+(0, 0, 55), h+(-4, 6, 130), h+(-10, 40, 190), h+(-14, 40, 330)], 9, NICKEL, 7)
            spun(m, [(48, 74), (40, 62), (18, 20), (10, -30)], 16, NICKEL, h+(-14, 40, 360), 'z')
            spun(m, [(47, 73), (0, 40)], 16, DARK, h+(-14, 40, 360), 'z', .4)

    def hood(self, m):
        """Folded down behind the seats: cloth in folds, its irons and two straps."""
        f = self.fine
        path = curve([(-592, 1040, -1010), (-596, 1066, -1150), (-520, 1084, -1290), (-300, 1096, -1372), (0, 1100, -1396), (300, 1096, -1372), (520, 1084, -1290), (596, 1066, -1150), (592, 1040, -1010)], 25 if f else 9)
        d = np.gradient(path, axis=0)
        d /= np.linalg.norm(d, axis=1, keepdims=True)
        out = np.stack([d[:, 2], 0*d[:, 0], -d[:, 0]], 1)
        out /= np.linalg.norm(out, axis=1, keepdims=True)
        out *= -np.sign((out*(path-(0, 0, -1100))).sum(1, keepdims=True))*-1
        k = 25 if f else 8
        a = np.linspace(0, math.tau, k)
        fold = 1+(.10*np.cos(a*7+.6) if f else 0*a)              # five folds lie on one another
        size = np.interp(np.linspace(0, 1, len(path)), [0, .08, .3, .5, .7, .92, 1], [.55, .8, 1.05, 1.1, 1.05, .8, .55])
        P = np.array([[p+o*math.cos(t)*78*s*g+np.array((0, math.sin(t)*50*s*g, 0)) for t, g in zip(a, fold)] for p, o, s in zip(path, out, size)])
        sheet(m, P, lambda i, j: CLOTH if not f or (j % 4) else CLOTH_FOLD, .95, flip=True)
        for e in (0, -1):
            c = P[e].mean(0)
            for i in range(k-1):
                q = [c, P[e, i], P[e, i+1]]
                put(m, CLOTH_FOLD, q if e else q[::-1], .8)
                put(m, CLOTH_FOLD, q[::-1] if e else q, .8)
        if f:
            for i in (8, 16):                                    # straps
                e = P[i]+(P[i]-P[i].mean(0))*.05
                w = d[i]*17
                sheet(m, np.stack([e-w, e+w], 1), STRAP, both=True)
            for s in (-1, 1):                                    # irons
                tube(m, [(s*612, 985, -900), (s*616, 1046, -1010), (s*622, 1086, -1140)], 9, IRON, 6)
                tube(m, [(s*606, 996, -960), (s*618, 1100, -1080)], 7, CHROME, 6)

    def screen(self, m):
        """Low, in a bright frame, leaning back; it folds flat at two wing nuts."""
        f = self.fine
        lean, h = math.radians(17), 246.
        z0, xs = 20., 452.
        y0 = lambda x: float(np.interp(abs(x), [0, 190, 356, 470], [1158, 1148, 1114, 1066]))+6
        up = np.array((0, math.cos(lean), -math.sin(lean)))
        n = 13 if f else 5
        x = np.linspace(-xs, xs, n)
        low = np.array([(v, y0(v), z0) for v in x])
        top = np.array([(v*.97, 0, 0) for v in x])+np.array((0, 1082, z0))+up*(h+0)+np.array([(0, 26*(1-(v/xs)**2), 0) for v in x])
        G = np.array([low, top])
        name, tex = GLASS
        for i in range(n-1):
            q = [G[0, i], G[0, i+1], G[1, i+1], G[1, i]]
            for k in (q, q[::-1]):
                m.poly(np.array(k)*MM, name, 1., np.tile(tex, (4, 1)))
        for a, r in ((low, 7.5), (top, 9.)):
            tube(m, a, r, CHROME, 7 if f else 4)
        for i in (0, -1):
            tube(m, [low[i]-(0, 40, 0), low[i], top[i]], 10, CHROME, 7 if f else 4)
        tube(m, [low[n//2], top[n//2]], 5, CHROME, 6 if f else 4)
        if f:
            for s in (-1, 1):
                p = np.array((s*(xs+4), 1072., z0))
                spun(m, [(20, 0), (20, 12), (12, 18), (0, 20)], 10, CHROME, p, 'x' if s > 0 else '-x')
                for t in (-1, 1):
                    tube(m, [p+(s*18, 0, 0), p+(s*24, t*30, t*8)], [6, 4], CHROME, 5)
            # a round mirror over the middle, two wipers
            c = top[n//2]+(0, 38, -30)
            tube(m, [top[n//2], c+(0, 0, 14)], 5, CHROME, 6)
            spun(m, [(44, -10), (46, 0), (42, 8), (0, 9)], 18, [CHROME, CHROME, CHROME], c, 'z')
            spun(m, [(46, 0), (43, 10), (0, 10)], 18, [CHROME, CHROME], c, '-z')
            for s in (-1, 1):
                a = np.array((s*150-20, y0(150)+8, z0+10))
                tube(m, [a, a+up*30+(s*-40, 0, 4), a+up*150+(s*-110, 0, 6)], [6, 4, 3], CHROME, 5)
                tube(m, [a+up*70+(s*-150, 0, 4), a+up*220+(s*-74, 0, 4)], 4, RUBBER, 4)

    def bake(self):
        """How much sky each corner sees, the car being whole, its wheels on, the ground below; kept beside the kit's models."""
        own = [self.main, *(q for q, *_ in self.loose.values())]
        code = kit.hashlib.sha1(b''.join(kit._source(n).encode() if isinstance(kit._source(n), str) else kit._source(n) for n in ('tourer', 'bodywork', 'kit'))).hexdigest()[:12]
        where = kit.CACHE/f'tourer_{self.lod}_{code}.npy'
        count = sum(len(f[0]) for q in own for f in q.f)
        light = np.load(where) if where.exists() else None
        if light is None or len(light) != count:
            m = Mesh()
            m.add(self.main)
            for q, at, _, _ in self.loose.values():
                m.add(q, np.array(at)*MM)
            p, n, mm, ao, _, tri = self.rolling(m).arrays()
            clear = np.isin(mm, [kit.mat('carglass')])
            light = kit.lighten(p/434., n, tri, ao, 1.6, True, 64 if self.fine else 32, skip=clear)[:count].astype(np.float32)
            kit.CACHE.mkdir(parents=True, exist_ok=True)
            np.save(where, light)
        at = 0
        for q in own:
            for i, (p, n, mm, a, uv) in enumerate(q.f):
                q.f[i] = (p, n, mm, light[at:at+len(p)].astype(float), uv)
                at += len(p)

    # ---------------------------------------------------------------------------------------- put together
    def wheel(self):
        return wire_wheel(self.lod)

    def rolling(self, m):
        w = wire_wheel(self.lod)
        for z, _ in self.axles:
            for s in (1, -1):
                m.add(w, np.array([s*(OUT-T/2), R-(4 if self.lod < 2 else 0), z])*MM, 0 if s > 0 else 180)
        return m

    def shade(self, m):
        """The dark patch below, see-through, as under the other cars."""
        from carbody import blot
        blot(m, 700, -2150, 2000, .62, 170.)

    def finish(self, wheels=True):
        m = Mesh()
        m.add(self.main)
        for q, at, _, _ in self.loose.values():
            m.add(q, np.array(at)*MM)
        self.shade(m)
        return self.rolling(m) if wheels else m

    def apart(self):
        """What stays, and {part: (Mesh about its hinge, hinge, axis, degrees)}."""
        m = Mesh()
        m.add(self.main)
        self.shade(m)
        w = wire_wheel(self.lod, True)
        haze = {f'haze_{n}': (Mesh().add(w, turn=t), (0., 0., 0.), (1, 0, 0), 0.) for n, t in (('left', 0), ('right', 180))}
        return m, {**self.loose, **haze}
