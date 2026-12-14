"""Lara's motorbike, built from code: the cafe racer of the Lara's Home loading screen (no TR1-3 game has a model of it).

  python model.py            -> MOTORBIKE.npz (triangles), then ao.py in Blender adds the ambient occlusion
  python texture.py          -> the two pictures (atlas, reflection map)
  python pack.py             -> MOTORBIKE.TRM (the HD model with placeholder texture ids)

Units are the game's (Lara is 750 tall). Origin: on the ground, midway between the axles; x right, y down, z forward.
Bones: 0 frame, 1 fork and handlebars (turn round STEER), 2 front wheel, 3 rear wheel, 4 side stand."""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from geom import (Mesh, P, box, grid, helix, hull2, interp, lathe, outward, plate, rot_x, round_poly, section,  # noqa
                  smooth_path, solid_lathe, tube, unit)

# ---------------------------------------------------------------- dimensions (heights are up from the ground)
RF, RR = 146.0, 145.0                    # tyre radii
ZF, ZR = 322.0, -322.0                   # axles
RAKE = math.radians(27.5)
FORK_UP = np.array([0.0, math.cos(RAKE), -math.sin(RAKE)])         # (x, h, z) up along the fork
FORK_FWD = np.array([0.0, math.sin(RAKE), math.cos(RAKE)])         # square to it, forward
FORK_X = 43.0
SEAT_H = 346.0
PEG = (92.0, 128.0, -104.0)              # foot pegs' middle: x, h, z
GRIP_IN, GRIP_OUT = 84.0, 156.0          # grips along x


def fork(l, fwd=0.0, x=0.0):
    """a point l up the fork from the front axle, fwd ahead of the tubes"""
    q = np.array([x, RF, ZF]) + FORK_UP * l + FORK_FWD * fwd
    return P(x, q[1], q[2])


STEER_BACK = -27.0
STEER = fork(276, STEER_BACK)            # a point on the steering axis: bone 1's origin
PIVOTS = {0: P(0, 0, 0), 1: STEER, 2: P(0, RF, ZF), 3: P(0, RR, ZR), 4: P(-34, 74, -30)}
BAR = np.array([1.0, 0.10, -0.34])       # the right handlebar's direction from its clamp on the fork
GRIP = fork(300, 0, FORK_X) + (0, 0, 2) + BAR * ((GRIP_IN + GRIP_OUT) / 2 - FORK_X)     # the right grip's middle

# ---------------------------------------------------------------- the picture: 512 x 512
STRIP = {n: k for k, n in enumerate(('paint', 'chrome', 'alu', 'cast', 'enamel', 'steel', 'rubber', 'leather', 'spring',
                                     'amber'))}
STRIP_H, STRIP_W = 48, 256
PIC = dict(tread=(256, 0, 128, 64), disc=(384, 0, 128, 128), speedo=(256, 64, 64, 64), tacho=(320, 64, 64, 64),
           lens=(256, 128, 128, 128), tail=(384, 128, 64, 64), drum=(448, 128, 64, 64), weave=(384, 192, 128, 64),
           fins=(256, 256, 64, 64))


def rect(name, u, v):
    x, y, w, h = PIC[name]
    return np.stack([(x + 1.5 + np.asarray(u) * (w - 3)) / 512, (y + 1.5 + np.asarray(v) * (h - 3)) / 512], -1)


def planar(part, name, ax, centre, half):
    """texture corners by projection: ax = two unit vectors (picture right, picture down)"""
    V, F = part[0], part[1]
    q = V[F] - np.asarray(centre, float)
    return V, F, rect(name, np.clip(q @ ax[0] / half / 2 + 0.5, 0, 1), np.clip(q @ ax[1] / half / 2 + 0.5, 0, 1))


X, DOWN, FWD = np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0])


def mirror(part):
    V, F = np.array(part[0], float), np.asarray(part[1])
    V[:, 0] *= -1
    return (V, F[:, ::-1]) if len(part) < 3 else (V, F[:, ::-1], np.asarray(part[2])[:, ::-1])


def both(M, part, *a, **k):
    M.add(part, *a, **k); M.add(mirror(part), *a, **k)


# ---------------------------------------------------------------- wheels
def wheel(M, bone, z, R, hw, rim_r, front):
    o = P(0, R, z)
    n = 64
    # tyre: the tread carries its own picture, the walls are plain rubber
    walls = [(hw * 0.70, rim_r + 3), (hw * 0.92, rim_r + 11), (hw, rim_r + 21), (hw * 0.95, R - 13), (hw * 0.82, R - 6.5)]
    tread = [(hw * 0.82, R - 6.5), (hw * 0.62, R - 2.8), (hw * 0.32, R - 0.7), (0, R), (-hw * 0.32, R - 0.7),
             (-hw * 0.62, R - 2.8), (-hw * 0.82, R - 6.5)]
    both(M, outward(lathe(walls, o, X, n), inside=o), bone, 'rubber', crease=60)
    V, F = lathe(tread, o, X, n)
    uv = []
    m = len(tread)
    for f in F:                                       # ring i = across, j = round; two steps to one picture
        i = f // n; j = f % n
        jj = np.where((j == 0) & ((f % n).max() == n - 1), n, j)
        uv.append(rect('tread', (jj - 2 * (jj.min() // 2)) / 2.0, i / (m - 1.0)))
    M.add(outward((V, F, np.array(uv)), inside=o), bone, 'tread', crease=60)
    # rim
    r = rim_r
    prof = [(hw * 0.74, r + 5), (hw * 0.80, r + 3), (hw * 0.80, r - 1), (hw * 0.70, r - 3), (hw * 0.52, r - 4),
            (hw * 0.36, r - 9), (0, r - 11), (-hw * 0.36, r - 9), (-hw * 0.52, r - 4), (-hw * 0.70, r - 3),
            (-hw * 0.80, r - 1), (-hw * 0.80, r + 3), (-hw * 0.74, r + 5)]
    V, F = lathe(prof, o, X, n)
    f = F[6 * n * 2]                                  # a face of the well: must look at the axle
    nrm = np.cross(V[f[1]] - V[f[0]], V[f[2]] - V[f[0]])
    M.add((V, F if nrm @ (o - V[f].mean(0)) > 0 else F[:, ::-1]), bone, 'chrome', crease=50)
    # hub
    if front:
        hub = [(-25, 0), (-25, 8), (-19, 9), (-18, 20), (-14, 20), (-11, 12), (11, 12), (14, 20), (18, 20), (19, 14), (26, 14), (26, 0)]
        fl = (16, 18.5)
    else:
        hub = [(-27, 0), (-27, 12), (-22, 14), (-20, 24), (-16, 24), (-12, 17), (4, 17), (8, 33), (24, 34), (26, 30), (28, 0)]
        fl = (18, 22.5)
    M.add(solid_lathe(hub, o, X, 24), bone, 'cast', crease=35)
    # spokes: 4 sets of 9, crossed
    for s in range(36):
        side = 1 if s % 2 else -1
        lean = 1 if (s // 2) % 2 else -1
        a = s * math.pi / 18
        hr = 31.0 if (side > 0 and not front) else fl[1]
        b = a + lean * math.radians(52 if hr < 30 else 40)
        p0 = o + np.array([side * fl[0], math.cos(b) * hr, math.sin(b) * hr])
        p1 = o + np.array([side * hw * 0.18, math.cos(a) * (r - 9), math.sin(a) * (r - 9)])
        M.add(tube([p0, p1], 1.35, 4, caps=False), bone, 'chrome', crease=100)
    if front:
        # drilled brake disc on the right
        for x, d in ((29.0, -1), (32.0, 1)):
            ring = lathe([(0, 22), (0, 60)], o + X * x, X, 40)
            V, F = ring
            f = F[0]; nrm = np.cross(V[f[1]] - V[f[0]], V[f[2]] - V[f[0]])
            part = (V, F if nrm[0] * d > 0 else F[:, ::-1])
            M.add(planar(part, 'disc', (FWD, DOWN), o, 61.0), bone, 'disc')
        M.add(outward(lathe([(29, 60), (32, 60)], o, X, 40), inside=o), bone, 'steel')
        M.add(solid_lathe([(26, 0), (26, 24), (33, 24), (36, 12), (36, 0)], o, X, 20), bone, 'cast')
    else:
        # chain wheel on the left, brake drum plate on the right
        M.add(solid_lathe([(-31, 0), (-31, 40), (-34, 42), (-34, 0)], o, X, 36), bone, 'steel')
        V, F = lathe([(0, 1), (0, 33)], o + X * 28.3, X, 32)
        f = F[-1]; nrm = np.cross(V[f[1]] - V[f[0]], V[f[2]] - V[f[0]])
        M.add(planar((V, F if nrm[0] > 0 else F[:, ::-1]), 'drum', (FWD, DOWN), o, 34.0), bone, 'drum')


# ---------------------------------------------------------------- bodywork
def tank(M):
    zs = (-132, -112, -70, -20, 30, 80, 118, 142)
    top = (342, 366, 397, 420, 430, 425, 412, 396)
    bot = (322, 312, 302, 297, 297, 301, 312, 334)
    wid = (24, 42, 57, 65, 66, 61, 51, 33)
    st = np.concatenate([np.linspace(-132, 142, 26)])
    rings = []
    for z in st:
        w, t, b = interp(zs, wid, z), interp(zs, top, z), interp(zs, bot, z)
        rings.append(section(w, t, b, z, 32, 2.35, 0.42))
    # the ends are drawn in to soft noses
    first, last = rings[0], rings[-1]
    c0, c1 = first.mean(0), last.mean(0)
    rings = [c0 + (first - c0) * 0.55 - FWD * 5] + rings + [c1 + (last - c1) * 0.6 + FWD * 6]
    M.add(outward(grid(rings, True, True, True)), 0, 'paint', crease=70)
    # seam along the bottom edge
    M.add(solid_lathe([(0, 0), (0, 19), (4, 20), (7, 18), (9, 15), (9, 0)], P(0, 427, 52), [0, -1, -0.02], 28), 0, 'chrome', crease=30)
    for k in range(14):
        a = k * 2 * math.pi / 14
        M.add(box(P(19.3 * math.cos(a), 430.5, 52 + 19.3 * math.sin(a)), (2.6, 5, 2.6), 0.6), 0, 'chrome')


def seat(M):
    # the pad
    st = np.linspace(-296, -120, 18)
    rings = []
    for z in st:
        u = (z + 296) / 176.0
        w = interp((-296, -270, -200, -150, -120), (44, 53, 52, 44, 35), z)
        t = interp((-296, -280, -210, -150, -120), (344, 352, SEAT_H, 349, 357), z)
        rings.append(section(w, t, 318, z, 26, 3.4, 0.45))
    a, b = rings[0], rings[-1]
    ca, cb = a.mean(0), b.mean(0)
    rings = [ca + (a - ca) * (0.84, 0.75, 1) - FWD * 5] + rings + [cb + (b - cb) * (0.84, 0.75, 1) + FWD * 5]
    M.add(outward(grid(rings, True, True, True)), 0, 'leather', crease=75)
    # the pan under it and the tail: one painted shell
    zs = np.array([-112, -122, -150, -200, -250, -282, -292, -306, -330, -400, -470, -486])
    top = np.array([326, 327, 326, 323, 324, 330, 372, 394, 396, 389, 380, 377])
    bot = np.array([316, 306, 301, 298, 297, 299, 301, 303, 308, 324, 341, 346])
    wid = np.array([30, 38, 47, 55, 57, 57, 57, 56, 55, 48, 40, 37])
    rings = []
    for z, t, b, w in zip(zs, top, bot, wid):
        hump = t > 360
        n = 28
        a = np.linspace(0, 2 * math.pi, n, endpoint=False) + math.pi / n
        c, s = np.cos(a), np.sin(a)
        p = 5.0
        x = np.sign(c) * np.abs(c) ** (2 / p); y = np.sign(s) * np.abs(s) ** (2 / p)
        h = b + (t - b) * (y + 1) / 2
        # the hump narrows to its flat top
        k = np.clip((h - 330) / 60.0, 0, 1) if hump else np.zeros(n)
        rings.append(np.stack([x * w * (1 - 0.34 * k), -h, np.full(n, float(z)) + (k * 12 if hump and z > -310 else 0)], 1))
    M.add(outward(grid(rings, True, True, False)), 0, 'paint', crease=32)
    e = rings[-1]; c = e.mean(0)
    cap = [e, c + (e - c) * 0.93 - FWD * 3]
    M.add(outward(grid(cap, True, False, True), inside=c + FWD * 30), 0, 'paint', crease=30)
    # tail light and its rim
    tl = P(0, 362, -488)
    M.add(solid_lathe([(0, 0), (0, 13.5), (5, 13.5), (6, 12), (6, 0)], tl, -FWD, 24), 0, 'chrome', crease=30)
    V, F = solid_lathe([(5, 0), (5, 11.4), (9, 9.6), (11, 5), (11.6, 0)], tl, -FWD, 24)
    M.add(planar((V, F), 'tail', (X, DOWN), tl, 12.0), 0, 'tail', crease=60)


def panels(M):
    side = round_poly([(-304, 306), (-132, 312), (-150, 246), (-180, 160), (-232, 160), (-258, 236), (-300, 284)], 11, 4)
    for s in (1, -1):
        M.add(plate(side, s * 38, s * 52, 5, 3, 2.5), 0, 'paint', crease=38)
    # oil tank on the right, battery box on the left
    tankp = round_poly([(-152, 292), (-76, 296), (-70, 208), (-146, 200)], 15, 4)
    M.add(plate(tankp, 16, 58, 9, 3, 2), 0, 'enamel', crease=38)
    M.add(plate(tankp, -16, -54, 9, 3, 2), 0, 'enamel', crease=38)
    M.add(solid_lathe([(0, 0), (0, 8), (3, 8), (4.5, 6), (4.5, 0)], P(59, 282, -100), X, 16), 0, 'chrome')


def frame(M):
    # steering head
    a, b = fork(240, STEER_BACK), fork(312, STEER_BACK)
    M.add(tube([a, b], 17, 18), 0, 'paint')
    for q, d in ((a, 1), (b, -1)):
        M.add(tube([q, q + unit(b - a) * 7 * d], 19, 18), 0, 'chrome')
    top, low = fork(296, STEER_BACK - 10), fork(252, STEER_BACK - 10)
    for s in (1, -1):
        M.add(tube(smooth_path([low * (1, 1, 1) + X * s * 9, P(s * 22, 270, 142), P(s * 32, 170, 126), P(s * 36, 92, 108),
                                P(s * 37, 64, 70), P(s * 37, 58, 20), P(s * 37, 58, -90), P(s * 38, 70, -142),
                                P(s * 39, 120, -160), P(s * 37, 200, -158), P(s * 34, 292, -150)], 5), 8.5, 10), 0, 'paint')
        M.add(tube(smooth_path([top + X * s * 9, P(s * 24, 352, 40), P(s * 32, 312, -90), P(s * 36, 300, -200),
                                P(s * 38, 310, -330), P(s * 30, 330, -420)], 5), 8, 10), 0, 'paint')
        # swinging arm
        M.add(tube([P(s * 39, 118, -150), P(s * 37, 130, -240), P(s * 36, RR, ZR - 12)], 9.5, 10), 0, 'enamel')
        M.add(solid_lathe([(0, 0), (0, 9), (6, 9), (6, 0)], P(s * 44, RR, ZR), X * s, 6), 0, 'chrome')
        M.add(plate(hull2([(ZR - 12, RR, 11), (ZR + 14, RR, 11)], 20), s * 34, s * 45, 1.5), 0, 'steel')
        # rear shock: body, spring, eyes
        t, l = P(s * 53, 304, -282), P(s * 51, 162, -316)
        d = unit(l - t)
        M.add(solid_lathe([(0, 0), (0, 9), (8, 12.5), (34, 12.5), (36, 8), (60, 5), (118, 5), (119, 11), (126, 11), (134, 7), (146, 7), (146, 0)],
                          t, d, 16), 0, 'chrome', crease=35)
        M.add(helix(t + d * 36, t + d * 119, 11.0, 2.3, 8.5, 10, 5), 0, 'spring', crease=100)
        for q in (t, l):
            M.add(tube([q - X * s * 8, q + X * s * 9], 7.5, 12), 0, 'steel')
        # pegs, their plates
        x, h, z = PEG
        M.add(plate(round_poly([(-92, 150), (-72, 120), (-112, 104), (-168, 122), (-160, 152)], 10), s * 38, s * 46, 2), 0, 'alu')
        M.add(tube([P(s * 44, h, z), P(s * 62, h, z)], 6, 10), 0, 'alu')
        M.add(solid_lathe([(0, 0), (0, 8.5), (4, 9.5), (8, 8.5), (12, 9.5), (16, 8.5), (20, 9.5), (24, 8.5), (28, 9.5), (32, 8.5), (36, 9.5),
                           (40, 8.5), (44, 9.5), (49, 9), (51, 6), (51, 0)], P(s * 62, h, z), X * s, 14), 0, 'rubber', crease=60)
    M.add(tube([P(-38, 120, -150), P(38, 120, -150)], 11, 12), 0, 'enamel')
    for z, h in ((-60, 58), (40, 58)):
        M.add(tube([P(-37, h, z), P(37, h, z)], 7, 8), 0, 'paint')
    # brake pedal (right), gear lever (left)
    for s, fz in ((1, -34), (-1, -30)):
        M.add(tube(smooth_path([P(s * 50, 124, -120), P(s * 70, 108, -90), P(s * 78, 108, -56), P(s * 80, 116, fz)], 4), 4, 8), 0, 'chrome')
        M.add(tube([P(s * 78, 117, fz), P(s * 104, 117, fz)], 6, 10), 0, 'rubber')
    # chain, left
    for h0, h1 in ((178, RR + 39), (112, RR - 39)):
        M.add(box(P(-32.5, (h0 + h1) / 2, (-84 + ZR) / 2), (5, 7, math.hypot(ZR + 84, h1 - h0)), 1,
                  rot_x(math.degrees(math.atan2(-(h0 - h1), -84 - ZR)) * -1)), 0, 'steel')


# ---------------------------------------------------------------- engine
def engine(M):
    # crankcase and gearbox
    M.add(plate(hull2([(52, 130, 46), (0, 150, 40), (20, 190, 12), (80, 190, 12)], 44), -50, 50, 8, 2), 0, 'cast', crease=40)
    M.add(plate(hull2([(-66, 148, 38), (-20, 140, 38), (-40, 190, 14)], 40), -44, 44, 8, 2), 0, 'cast', crease=40)
    M.add(box(P(0, 92, 30), (70, 26, 110), 10), 0, 'cast')
    # right: the timing cover and the gearbox cover
    M.add(plate(hull2([(62, 132, 38), (28, 168, 26), (4, 158, 22)], 44), 46, 66, 9, 4, 5), 0, 'alu', crease=45)
    M.add(plate(hull2([(70, 120, 27), (52, 112, 24)], 36), 60, 73, 7, 3, 3), 0, 'alu', crease=45)
    M.add(plate(hull2([(-72, 152, 30), (-34, 136, 30)], 40), 40, 62, 9, 4, 4), 0, 'alu', crease=45)
    # left: the long primary chain cover
    M.add(plate(hull2([(58, 134, 40), (-66, 148, 46)], 52), -46, -70, 10, 4, 5), 0, 'alu', crease=45)
    M.add(solid_lathe([(0, 0), (0, 13), (3, 13), (4, 10), (4, 0)], P(-74, 148, -66), -X, 20), 0, 'chrome')
    # cover screws
    for pts, x in ((((92, 148), (62, 92), (34, 190), (90, 104), (4, 178)), 64), (((-96, 162), (-70, 180), (-36, 108), (-10, 130)), 60)):
        for z, h in pts:
            M.add(solid_lathe([(0, 0), (0, 3.6), (2.4, 3.6), (2.4, 0)], P(x, h, z), X, 8), 0, 'steel')
    # barrel: finned, black; head: finned, bare alloy; rocker box
    tilt = math.radians(7)
    up = np.array([0, math.cos(tilt), math.sin(tilt)])           # (x, h, z)

    def lvl(d, x=0.0, z=0.0):
        q = np.array([0, 190.0, 44.0]) + up * d
        return P(x, q[1] - z * math.sin(tilt), q[2] + z * math.cos(tilt))
    R = rot_x(math.degrees(tilt) * -1)
    for k in range(8):
        w = 58 + 1.5 * min(k, 4)
        M.add(box(lvl(8 + k * 7.6), (2 * w, 3.0, 2 * (w - 18)), 1.4, R), 0, 'enamel', crease=50)
    M.add(box(lvl(34), (2 * 48, 70, 2 * 31), 14, R), 0, 'enamel')
    for k in range(4):
        w = 63 - 2 * k
        M.add(box(lvl(72 + k * 7.6), (2 * w, 3.2, 2 * (w - 19)), 1.5, R), 0, 'cast', crease=50)
    M.add(box(lvl(84), (2 * 50, 34, 2 * 32), 12, R), 0, 'cast')
    for s in (1, -1):
        M.add(box(lvl(107, s * 27), (44, 22, 56), 9, R), 0, 'alu', crease=50)
        for z in (-17, 17):
            M.add(solid_lathe([(0, 0), (0, 5.5), (5, 5.5), (6, 4), (6, 0)], lvl(117, s * 27, z), P(*up) * 1.0, 6), 0, 'chrome')
        # carburettors behind the head: body, bell mouth, float bowl
        c = lvl(84, s * 25, -30)
        M.add(tube([c, c + P(0, 4, -26)], 12, 14), 0, 'cast')
        M.add(solid_lathe([(0, 10), (0, 13), (14, 13), (18, 15), (32, 19), (34, 18), (30, 12), (14, 9)], c + P(0, 4, -26), -FWD, 18), 0, 'chrome', crease=60)
        M.add(tube([c + P(0, 10, -18), c + P(0, 34, -18)], 8.5, 12), 0, 'cast')
        M.add(solid_lathe([(0, 0), (0, 10), (16, 10), (20, 7), (20, 0)], c + P(0, -8, -18), DOWN, 14), 0, 'alu')
        # spark plug leads
        M.add(tube(smooth_path([lvl(98, s * 40, 34), lvl(112, s * 46, 46), P(s * 30, 318, 108), P(s * 12, 330, 70)], 4), 2.4, 5), 0, 'rubber')
    # magneto / dynamo in front of the barrel
    M.add(solid_lathe([(-26, 0), (-26, 15), (-22, 17), (30, 17), (33, 14), (33, 0)], P(6, 196, 108), X, 18), 0, 'alu')


def exhaust(M):
    for s in (1, -1):
        path = smooth_path([P(s * 28, 262, 88), P(s * 36, 268, 112), P(s * 52, 254, 138), P(s * 66, 208, 150), P(s * 74, 150, 142),
                            P(s * 80, 102, 118), P(s * 84, 78, 76), P(s * 86, 72, 20), P(s * 87, 72, -60), P(s * 88, 76, -150)], 5)
        M.add(tube(path, 11.5, 16), 0, 'chrome', crease=60)
        M.add(solid_lathe([(0, 11), (0, 17), (8, 18), (12, 14), (12, 11)], P(s * 28, 262, 84), P(s * 0.35, 0.3, 1), 16), 0, 'chrome')
        a, b = P(s * 88, 76, -140), P(s * 96, 136, -470)
        d = unit(b - a)
        L = np.linalg.norm(b - a)
        M.add(solid_lathe([(0, 11.5), (2, 13.6), (14, 13.8), (20, 13), (60, 18), (110, 22.5), (150, 24), (L - 60, 24), (L - 22, 21),
                           (L - 6, 16), (L, 14), (L, 10), (L - 14, 9.5), (L - 14, 0)], a, d, 24), 0, 'chrome', crease=45)
        M.add(box(P(s * 74, 112, -270), (34, 9, 16), 2), 0, 'steel')


def stand_and_kick(M):
    o = PIVOTS[4]
    foot = P(-100, 17, -6)
    M.add(tube([o, o + (foot - o) * 0.5, foot], [8.5, 7, 6], 10), 4, 'chrome')
    M.add(box(foot + P(-3, -3, 0), (30, 6, 20), 2.5), 4, 'chrome')
    M.add(solid_lathe([(-9, 0), (-9, 10), (9, 10), (9, 0)], o, X, 12), 4, 'steel')
    M.add(box(P(-37, 70, -30), (12, 30, 30), 4), 0, 'steel')
    # kick starter on the right, folded up
    a = P(64, 152, -74)
    M.add(solid_lathe([(-4, 0), (-4, 13), (12, 13), (13, 11), (13, 0)], a, X, 16), 0, 'chrome')
    M.add(tube([a + X * 5, P(74, 190, -104), P(78, 236, -134)], [8, 6, 5.5], 10, squash=(X, 0.6)), 0, 'chrome')
    M.add(tube([P(76, 240, -136), P(108, 240, -136)], 7, 12), 0, 'rubber')


# ---------------------------------------------------------------- the front end
def front(M):
    B = 1
    for s in (1, -1):
        x = s * FORK_X
        M.add(tube([fork(120, 0, x), fork(334, 0, x)], 8.2, 16), B, 'chrome')
        M.add(solid_lathe([(-14, 0), (-14, 9), (-8, 12.5), (128, 12.5), (132, 14), (142, 14), (146, 10), (150, 8.4)], fork(0, 0, x),
                          fork(1, 0, 0) - fork(0, 0, 0), 18), B, 'alu', crease=35)
        M.add(tube([fork(150, 0, x), fork(166, 0, x)], 11, 16), B, 'rubber')
        M.add(solid_lathe([(0, 0), (0, 10), (5, 10), (7, 7), (7, 0)], fork(333, 0, x), fork(1, 0, 0) - fork(0, 0, 0), 12), B, 'chrome')
        M.add(solid_lathe([(0, 0), (0, 8), (7, 8), (7, 0)], P(s * 55, RF, ZF), X * s, 6), B, 'steel')
        # headlight ear
        M.add(box(fork(281, 22, s * 43), (5, 30, 44), 2, rot_x(27.5)), B, 'enamel')
        # clip-on bar, grip, lever
        c = fork(300, 0, x)
        M.add(tube([fork(290, 0, x), fork(310, 0, x)], 14, 16), B, 'enamel')
        bar = unit(BAR * (s, 1, 1))
        c0 = c + FWD * 2

        def at(dx):
            return c0 + bar * (dx / abs(bar[0]))
        M.add(tube([at(4), at(GRIP_OUT - FORK_X - 2)], 6.4, 12), B, 'chrome')
        g0, g1 = GRIP_IN - FORK_X, GRIP_OUT - FORK_X
        L = np.linalg.norm(at(g1) - at(g0))
        prof = [(0, 0), (0, 13), (4, 13.6), (6, 10)]
        for k in range(8):
            prof += [(9 + k * 8, 10.6), (13 + k * 8, 9.6)]
        prof += [(L - 4, 10.8), (L - 1, 12), (L, 9), (L, 0)]
        M.add(solid_lathe(prof, at(g0), bar, 16), B, 'rubber', crease=70)
        M.add(solid_lathe([(0, 0), (0, 9), (14, 9), (14, 0)], at(g0 - 16), bar, 12), B, 'alu')
        M.add(tube([at(g0 - 14), at(g0 - 10)], 9.6, 12), B, 'amber')
        lev = smooth_path([at(g0 - 8) + P(0, -2, 6), at(g0 + 4) + P(0, -4, 26), at(g0 + 34) + P(0, -5, 30), at(g0 + 64) + P(0, -5, 27),
                           at(g0 + 70) + P(0, -5, 30)], 4)
        M.add(tube(lev, np.r_[np.full(len(lev) - 2, 3.2), 4.2, 4.2], 8, squash=(DOWN, 0.7)), B, 'alu')
        # cables
        M.add(tube(smooth_path([at(g0 - 6) + P(0, 4, 8), at(g0 - 22) + P(0, 22, 30), fork(318, 46, s * 18), fork(268, 34, s * 8),
                                fork(236, 4, s * 12)], 5), 2.2, 6), B, 'rubber')
        # mudguard stays
        M.add(tube([P(s * 27, RF + 141, ZF - 62), P(s * 38, RF + 100, ZF - 44)], 2.6, 6), B, 'chrome')
        M.add(tube([P(s * 27, RF + 88, ZF - 127), P(s * 46, RF + 8, ZF - 8)], 2.6, 6), B, 'chrome')
    # yokes
    for l, th in ((228, 20), (318, 13)):
        poly = hull2([(0, 0, 15), (STEER_BACK, 0, 19)], 24)     # in (fwd, x) about the fork line; swept across x
        c, b = fork(l), fork(l, STEER_BACK)
        ax = unit(fork(1) - fork(0))
        for s in (1, -1):
            M.add(tube([c + X * s * FORK_X - ax * th / 2, c + X * s * FORK_X + ax * th / 2], 15.5, 18), B, 'enamel', crease=35)
        M.add(box((c * 0.6 + b * 0.4), (2 * FORK_X - 4, th - 4, 24), 4, rot_x(27.5)), B, 'enamel')
        M.add(tube([b - ax * th / 2, b + ax * th / 2], 18, 18), B, 'enamel', crease=35)
    M.add(solid_lathe([(0, 0), (0, 14), (6, 14), (9, 10), (9, 0)], fork(324, STEER_BACK), fork(1) - fork(0), 6), B, 'chrome')
    # headlight: chrome bowl, rim, the lit picture of its reflector, a domed glass edge
    o = fork(281, 48)
    face = unit([0, 0.05, 1.0])
    o = np.array([0, o[1], o[2]])
    bowl = [(-40, 0), (-39, 12), (-33, 26), (-22, 36), (-8, 41), (4, 42.5), (4, 44.5), (9, 45.5), (14, 44.5), (15.5, 41), (13, 39)]
    M.add(outward(lathe(bowl, o, face, 36), inside=o), B, 'chrome', crease=45)
    V, F = outward(lathe([(13, 39.5), (17, 30), (19.5, 16), (20.5, 0)], o, face, 36), inside=o)
    M.add(planar((V, F), 'lens', (X, DOWN), o, 40.0), B, 'lens', crease=80)
    # two instruments on the top yoke
    for s, pic in ((1, 'speedo'), (-1, 'tacho')):
        d = unit(np.array([0, -0.80, -0.60]))
        c = fork(336, 16, s * 24)
        M.add(tube([fork(322, 2, s * 22), c], 4, 8), B, 'enamel')
        M.add(solid_lathe([(-6, 0), (-6, 15), (0, 19.5), (20, 20), (22, 20.5), (24, 19.5), (24, 17.5), (22, 17)], c, d, 24), B, 'enamel', crease=40)
        V, F = outward(lathe([(22, 17.4), (22.4, 0)], c, d, 24), inside=c)
        up = unit(np.cross(X, d)) * 1.0
        if up[1] < 0:
            up = -up
        M.add(planar((V, F), pic, (-X, up), c, 17.5), B, pic)
    # mudguard: a painted blade round the tyre
    o = P(0, RF, ZF)
    rings = []
    for a in np.linspace(math.radians(-20), math.radians(82), 20):       # from ahead of the top to behind
        e = min(a - math.radians(-20), math.radians(82) - a)
        w = 29 * min(1, 0.80 + e * 1.2)
        prof = [(-w, RF + 2), (-w * 0.93, RF + 8.5), (-w * 0.6, RF + 13.5), (0, RF + 16), (w * 0.6, RF + 13.5), (w * 0.93, RF + 8.5), (w, RF + 2),
                (w * 0.9, RF + 6.5), (w * 0.58, RF + 11), (0, RF + 13.4), (-w * 0.58, RF + 11), (-w * 0.9, RF + 6.5)]
        rings.append(np.array([o + P(x, r * math.cos(a), -r * math.sin(a)) for x, r in prof]))
    part = grid(rings, True, True, True)
    V, F = part
    f = F[3 * 2]; nrm = np.cross(V[f[1]] - V[f[0]], V[f[2]] - V[f[0]])
    M.add((V, F if nrm @ (V[f].mean(0) - o) > 0 else F[:, ::-1]), B, 'paint', crease=50)
    # brake caliper
    c = o + P(31, 34, -44)
    M.add(box(c, (22, 42, 26), 6, rot_x(52)), B, 'cast', crease=50)
    M.add(box(c + X * 8, (12, 28, 18), 4, rot_x(52)), B, 'steel', crease=50)


def build():
    M = Mesh()
    wheel(M, 2, ZF, RF, 22.0, 104.0, True)
    wheel(M, 3, ZR, RR, 25.0, 102.0, False)
    tank(M); seat(M); panels(M); frame(M); engine(M); exhaust(M); stand_and_kick(M); front(M)
    return M.done()


if __name__ == '__main__':
    M = build()
    N = M.corner_normals()
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'MOTORBIKE.npz')
    np.savez_compressed(out, V=M.V, F=M.F, N=N, uv=M.uv, bone=M.bone, mat=M.mat, part=M.part,
                        pivots=np.array([PIVOTS[k] for k in range(5)]), grip=GRIP, peg=np.array(PEG))
    print('triangles', len(M.F), 'points', len(M.V), 'bounds', M.V.min(0).round().tolist(), M.V.max(0).round().tolist(), 'grip', GRIP.round(1).tolist(),
          'steer', STEER.round(1).tolist())
    for m in np.unique(M.mat):
        print('  ', m, int((M.mat == m).sum()))
