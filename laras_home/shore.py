"""Westborough's coast: a ragged shoreline, sandy crescents between rocky points, a sea that heaves and breaks.

One height field G(x, z) (clicks above the street, y 2560; the sea's level is WATER, y 5120; north is +z) covers
the coast from the bay south of the river (z 96, where the base's cove coast ends) to the north headland:
  - the bay (z 96..128, east of the Church Green's wall at x 148): a rocky shore under the green's bank, its line
    wandering in and out (points, little inlets, one pebble cove), the cove's north ridge running out into it;
  - the river mouth (z 128..152): two stone piers (the river's walks carried out to x PIER_END) with a lighthouse
    on each head, red on the south pier and white on the north, as at Busan's harbour mouth;
  - the seafront (z 152..248): two sandy crescents, the Sands and the Cove, between rocky points (Gull Rocks, the
    rocks at the north pier's root); the beaches are walkable, from the promenade (x 171) down to the water;
  - the north headland (z 240..284): grassy cliffs jutting out to x 210, the coast turning back west beyond it.
The shoreline is where G crosses the sea's level: a curve xs(z) designed knot by knot (KNOTS), roughened by noise
where the shore is rock, and the rock's own relief (2D noise) on top, so the waterline wanders at every scale and
sea stacks stand off the points. Beaches have no noise: their sand is the plane the collision uses.

The sea: TR3's water layers (coastland.py's recipe) over a sea bed that darkens with depth; the surface heaves
(every layer vertex weighted 1), foam churns where it meets rock and in the shallows, breakers roll in on the sand.
"""
import math

import numpy as np

S, Y = 1024, 2560
WATER = -10                     # the sea's level, clicks above the street
FLOOR = -26                     # the sea bed far out
SLY = Y - WATER * 256           # 5120
FLOOR_Y = Y - (FLOOR - 2) * 256     # rooms that hold sea reach down to here
X_OUT = 218                     # the sea's east edge (the east rooms' reach)
Z_TOP = 278                     # the north end of what is drawn (the north rooms' reach)
PROM = 171                      # the promenade's edge (the seafront beaches start here)
GREEN_X = 148                   # the Church Green's east wall (the bay's land starts here)
BAY_Z = (96, 128)
PIER_END = 194                  # the piers reach x 171..PIER_END on the river's walks (z 128..130, 150..152)
PIER_HEAD = (190, 194, 150, 154)    # the north pier's head, widened north
LIGHTS = [(192.5, 152.5, 'white'), (193.0, 129.0, 'scarlet')]     # lighthouses on the pier heads
CHANNEL = (130, 150)

# the bay's waterline: (z, x, rock 0..1); z 96 is where the base's cove coast ends (its ridge reaches x 176)
BAY_KNOTS = [(92, 177, 1), (95, 176, 1), (97, 171, 1), (99, 165, 1), (101, 157, 1), (104, 152, 1), (107, 154, 1),
             (110, 159, 1), (112, 163, 1), (114, 158, 1), (117, 153, .5), (120, 151, .35), (123, 153, .7),
             (126, 151, 1), (129, 150, 1)]
# the seafront's: crescents (rock 0) between points (rock 1)
SEA_KNOTS = [(126, 171, 1), (152, 173, 1), (155, 180, .6), (158, 184, .15), (164, 182, 0), (170, 179, 0),
             (176, 178, 0), (182, 179, 0), (188, 181, 0), (193, 184, .1), (197, 188, .5), (200, 195, 1),
             (203, 200, 1), (206, 196, 1), (208, 190, .6), (211, 186, .2), (216, 183, 0), (222, 181, 0),
             (228, 181, 0), (234, 183, 0), (238, 186, .2), (241, 190, .6), (244, 196, 1), (250, 203, 1),
             (256, 208, 1), (262, 210, 1), (268, 206, 1), (274, 198, 1), (280, 190, 1), (290, 184, 1)]
STACKS = [(202.5, 205.5, 1.3, 7.0), (205.8, 201.2, .8, 4.0), (198.4, 209.6, .6, 2.5),     # off Gull Rocks
          (213.0, 258.0, 1.5, 12.0), (215.5, 264.5, .9, 6.0),                             # off the north head
          (170.5, 113.5, .9, 5.0), (168.0, 104.0, .7, 3.0), (176.5, 99.0, 1.0, 6.0)]      # in the bay


# ---------------------------------------------------------------- noise
def _hash(ix, iz, seed):
    h = (ix.astype(np.int64) * 374761393 + iz.astype(np.int64) * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 32767.5 - 1.0


def vnoise(x, z, seed):
    """value noise in -1..1, lattice 1"""
    x, z = np.asarray(x, float), np.asarray(z, float)
    ix, iz = np.floor(x), np.floor(z)
    fx, fz = x - ix, z - iz
    fx, fz = fx * fx * (3 - 2 * fx), fz * fz * (3 - 2 * fz)
    ix, iz = ix.astype(np.int64), iz.astype(np.int64)
    a, b = _hash(ix, iz, seed), _hash(ix + 1, iz, seed)
    c, d = _hash(ix, iz + 1, seed), _hash(ix + 1, iz + 1, seed)
    return (a + (b - a) * fx) * (1 - fz) + (c + (d - c) * fx) * fz


def fbm(x, z, seed, octaves=3):
    out, amp, f = 0.0, 1.0, 1.0
    for k in range(octaves):
        out = out + amp * vnoise(np.asarray(x) * f, np.asarray(z) * f, seed + 17 * k)
        amp, f = amp * .5, f * 2.03
    return out / (2 - 2 ** (1 - octaves))


# ---------------------------------------------------------------- the line
def _spline(knots, z):
    """Catmull-Rom through (z, x, r) knots: -> x, r at z (arrays)"""
    K = np.array(knots, float)
    z = np.clip(np.asarray(z, float), K[0, 0], K[-1, 0])
    i = np.clip(np.searchsorted(K[:, 0], z, side='right') - 1, 0, len(K) - 2)
    z0, z1 = K[i, 0], K[i + 1, 0]
    t = (z - z0) / (z1 - z0)
    p0, p1 = K[np.maximum(i - 1, 0), 1], K[i, 1]
    p2, p3 = K[i + 1, 1], K[np.minimum(i + 2, len(K) - 1), 1]
    x = .5 * (2 * p1 + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3)
    r = K[i, 2] + (K[i + 1, 2] - K[i, 2]) * t
    return x, np.clip(r, 0, 1)


def line(z, bay):
    """the waterline x at z and how rocky the shore is there (0 sand .. 1 rock)"""
    x, r = _spline(BAY_KNOTS if bay else SEA_KNOTS, z)
    z = np.asarray(z, float)
    x = x + r * (2.0 * fbm(z * .42, 3.7, 11) + .8 * fbm(z * 1.35, 9.1, 23))
    return x, r


# ---------------------------------------------------------------- heights
def _green_h(z):
    """the Church Green's corner height at its east wall (green.hc(148, z)), clicks above the street"""
    return 13.0 * np.clip((128 - np.asarray(z, float)) / 36, 0, None)


def G(x, z):
    """the coast's height (clicks above the street) at points x, z (sectors; arrays or scalars)"""
    x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
    bay = z < BAY_Z[1]
    xs_b, r_b = line(z, True)
    xs_s, r_s = line(z, False)
    xs, r = np.where(bay, xs_b, xs_s), np.where(bay, r_b, r_s)
    land_x = np.where(bay, GREEN_X, PROM)
    # the land behind the shore: the green's bank sloping to the cliff top / the promenade, the north headland
    ridge = (20 - .42 * (x - GREEN_X)) * np.exp(-((z - 95) / 3.2) ** 2)     # the base's ridge north of the cove
    top_bay = np.maximum(_green_h(z) - .6 - .12 * (x - GREEN_X), ridge)
    head = np.clip((z - 241) / 9, 0, 1) * np.clip((292 - z) / 10, 0, 1)
    rise = np.clip((x - PROM) / 3, 0, 1)                                # level with the promenade at its edge
    top_sea = rise * (1.0 + head * np.clip((x - PROM - 2) / 10, 0, 1) * 8.0)
    top = np.where(bay, top_bay, top_sea)
    d = xs - x                                                          # sectors inland of the waterline
    width = np.maximum(xs - land_x, 3.0)
    ref = np.where(bay, top_bay, 0.0)
    beach = np.where(d >= 0, WATER + (ref - WATER) * np.clip(d / width, 0, 1), WATER + .9 * d)
    rough = (2.4 * fbm(x * .55, z * .55, 5) + 1.0 * fbm(x * 1.6, z * 1.6, 41)) * np.where(bay, 1.0, rise)
    rock = np.where(d >= 0, WATER + (top + rough - WATER) * (1 - np.exp(-d / 1.1)), WATER + 2.6 * d + rough)
    h = (1 - r) * beach + r * rock
    for sx, sz, rad, ht in STACKS:                                     # sea stacks
        q = ((x - sx) ** 2 + (z - sz) ** 2) / (rad * rad)
        h = np.maximum(h, WATER - 4 + (ht + 4 + 1.2 * rough) * np.exp(-q ** 1.6))
    h = np.maximum(h, FLOOR + 1.5 * fbm(x * .2, z * .2, 77))
    # by the land: no higher than its top allows, nor than the green's wall or the promenade's parapet leave showing
    near = np.where(bay, np.clip(x - GREEN_X, 0, None), np.clip(x - PROM, 0, None))
    h = np.minimum(h, top + 3)
    h = np.minimum(h, np.where(bay, _green_h(z) - .4, 2.0) + 1.3 * near)
    # the harbour: the piers' walls (down to WATER - 4) stand on its floor, which falls away from them
    inner = (x >= PROM - .01) & (z > CHANNEL[0] - .01) & (z < CHANNEL[1] + .01)          # the promenade's wall
    wall = np.minimum(_pier_dist(x, z), np.where(inner, np.clip(x - PROM, 0, None), 99.0))
    basin = WATER - 4 - 5.5 * np.clip(wall / 2.5, 0, 1)
    h = np.where(wall < 2.5, np.maximum(h, basin), h)
    mouth = (z > CHANNEL[0] - .01) & (z < CHANNEL[1] + .01) & (x >= PROM - .01)
    h = np.where(mouth, basin, h)
    return np.maximum(h, FLOOR - 1.5)


PIER_RECTS = [(PROM, 128, PIER_END, 130), (PROM, 150, PIER_END, 152), (190, 150, 194, 154)]


def _pier_dist(x, z):
    """sectors from (x, z) to the nearest pier"""
    d = np.full(np.shape(x), 99.0)
    for x0, z0, x1, z1 in PIER_RECTS:
        dx = np.maximum(np.maximum(x0 - x, x - x1), 0)
        dz = np.maximum(np.maximum(z0 - z, z - z1), 0)
        d = np.minimum(d, np.hypot(dx, dz))
    return d


def rocky(x, z):
    """how rocky the shore is at (x, z) (0..1)"""
    z = np.asarray(z, float)
    return np.where(z < BAY_Z[1], line(z, True)[1], line(z, False)[1])


def covers(x, z):
    """is cell (x, z) part of the coast (drawn here)?"""
    if z >= Z_TOP or x >= X_OUT:
        return False
    if BAY_Z[0] <= z < BAY_Z[1]:
        return x >= GREEN_X
    return z >= BAY_Z[1] and x >= PROM


def pier(x, z):
    if PROM <= x < PIER_END and z in (128, 129, 150, 151):
        return True
    x0, x1, z0, z1 = PIER_HEAD
    return x0 <= x < x1 and z0 <= z < z1


def corners(x, z):
    return G(np.array([x, x + 1, x, x + 1], float), np.array([z, z, z + 1, z + 1], float))


def plane(x, z):
    """a beach sector's collision plane: (height at its (x, z) corner, x tilt, z tilt), whole clicks, and the
    largest gap between the plane and the sand there"""
    c00, c10, c01, c11 = [float(v) for v in corners(x, z)]
    tx = round(((c10 - c00) + (c11 - c01)) / 2)
    tz = round(((c01 - c00) + (c11 - c10)) / 2)
    b = round((c00 + (c10 - tx) + (c01 - tz) + (c11 - tx - tz)) / 4)
    err = max(abs(b - c00), abs(b + tx - c10), abs(b + tz - c01), abs(b + tx + tz - c11))
    return b, tx, tz, err


def kind(x, z):
    """a seafront district cell (x >= PROM, not the piers or the channel): 'beach', 'rock' or 'water'"""
    c = corners(x, z)
    if c.max() < WATER:
        return 'water'
    if 152 <= z < 248 and max(float(rocky(x, z)), float(rocky(x, z + 1))) <= .12 and c.min() >= WATER + .25:
        b, tx, tz, err = plane(x, z)
        if abs(tx) <= 2 and abs(tz) <= 2 and err <= .75:
            return 'beach'
    return 'rock'


# ---------------------------------------------------------------- the meshes
# the water: coastland.py's layers (TR3's sea textures, scrolling), every vertex heaving
# (tiled a sector, as TR3 tiles them: at coastland's two the cells read as cracked rock from the piers)
SEA_BODY = [(1183, (0.0, -0.30, 6e-05, 100.0), 1024, (53, 88, 88)),
            (1184, (0.0, -0.35, 6e-05, 100.0), 1024, (46, 78, 78)),
            (1185, (-0.03, -0.015, 6e-05, 100.0), 1536, (42, 42, 40)),
            (1185, (0.025, 0.02, 6e-05, 100.0), 1024, (42, 42, 40))]
CHURN = [(1185, (0.06, 0.03, 6e-05, 100.0), 1024, 1.0), (1185, (-0.05, 0.045, 6e-05, 100.0), 1536, .7)]
SURF = [(1186, (0.0, 0.11, 6e-05, 100.0), 1.0), (1187, (0.0, 0.083, 6e-05, 100.0), .8)]
FOAM = np.array([235, 232, 220], float)
BREAK = np.array([255, 250, 236], float)
DEEP = -10.6                    # the classic renderer's flat sea


def tuv(a, a0, t):
    t0 = math.floor((a0 + 1e-3) / t) * t
    return (a - t0) / t * 255.0


def normal(q):
    p = np.array(q, float)
    n = np.cross(p[2] - p[0], p[1] - p[0])
    return tuple(float(v) for v in n / np.linalg.norm(n))


def fade(x, z):
    """the layers fade out at the sea's far edges"""
    return np.clip((X_OUT - .5 - np.asarray(x, float)) / 6, 0, 1) * np.clip((Z_TOP - .5 - np.asarray(z, float)) / 5, 0, 1)


DEEP_TINT = np.array([.16, .24, .28])     # the seabed's colour far down, times its own


def seabed(g):
    """a colour factor a corner (heights g): the seabed darkening and going blue-green with depth, the sand
    dark and wet just above the waterline"""
    g = np.asarray(g, float)
    k = 1 - np.exp(-np.clip(WATER - g, 0, None) / 2.8)
    wet = 1 - .3 * np.clip(1 - (g - WATER) / 1.2, 0, 1)
    return ((1 - k)[:, None] + k[:, None] * DEEP_TINT) * wet[:, None]


def material(g, size, r):
    """a terrain quad's material from its corner heights g, its size (sectors) and how rocky it is there r"""
    gc = float(np.mean(g))
    slope = (float(np.max(g)) - float(np.min(g))) / size
    if gc < WATER - .3:
        return 'wetrock' if r > .5 or slope > 3.2 else 'bed1'
    if slope > 3.2:
        return 'crag'
    if r > .5 and gc < WATER + 1.2:
        return 'wetrock'
    if r > .5 and gc < 2.0:
        return 'crag'
    if r <= .5 and gc < .3:
        return 'sand'
    return 'grass'


def draw(b, cells, classic=()):
    """the coast's cells (x, z) into Borough surface b: terrain (HD finely, the classic renderer a quad a cell for
    the cells in `classic`), the water's layers over every cell the sea reaches"""
    cells = sorted(set(cells))
    if not cells:
        return
    classic = set(classic)
    k = 4
    x0, x1 = min(c[0] for c in cells), max(c[0] for c in cells) + 1
    z0, z1 = min(c[1] for c in cells), max(c[1] for c in cells) + 1
    XX, ZZ = np.meshgrid(x0 + np.arange((x1 - x0) * k + 1) / k, z0 + np.arange((z1 - z0) * k + 1) / k, indexing='ij')
    Gq = G(XX, ZZ)
    zc = np.arange(z0, z1) + .5
    Rz = rocky(None, zc)
    XS = np.where(zc < BAY_Z[1], line(zc, True)[0], line(zc, False)[0])     # the waterline's x a row
    yv = lambda g: Y - int(round(float(g) * 256))
    for x, z in cells:
        i0, j0 = (x - x0) * k, (z - z0) * k
        cg = Gq[i0:i0 + k + 1, j0:j0 + k + 1]
        lo, hi = float(cg.min()), float(cg.max())
        r, xs = float(Rz[z - z0]), float(XS[z - z0])
        # one division wherever it shows (mixed ones leave hairline cracks where they meet), coarser deep down
        n = 4 if hi > WATER - 8 or hi - lo > 3 else 2 if hi > WATER - 14 else 1
        st = k // n
        for a in range(n):
            for c in range(n):
                ia, ja = a * st, c * st
                g4 = (cg[ia, ja + st], cg[ia + st, ja + st], cg[ia + st, ja], cg[ia, ja])
                xa, xb = round((x + a / n) * S), round((x + (a + 1) / n) * S)
                za, zb = round((z + c / n) * S), round((z + (c + 1) / n) * S)
                q = ((xa, yv(g4[0]), zb), (xb, yv(g4[1]), zb), (xb, yv(g4[2]), za), (xa, yv(g4[3]), za))
                off = x + (a + .5) / n - xs                             # sectors out to sea from the waterline
                rq = r * float(np.clip(1 - off / 2.5, 0, 1))            # rock by the shore, sand further out
                if off > 0 and min(g4) > WATER:                         # the stacks
                    rq = 1.0
                wet = min(g4) < WATER + 1.2
                b.face_hd(q, normal(q), material(g4, 1 / n, rq), seabed(g4) if wet else None)
        if (x, z) in classic:
            if hi < WATER:
                y = Y - round(DEEP * 256)
                b.face_classic(((x * S, y, (z + 1) * S), ((x + 1) * S, y, (z + 1) * S), ((x + 1) * S, y, z * S),
                                (x * S, y, z * S)), (0, -1, 0), 'sea')
            else:
                g4 = (cg[0, k], cg[k, k], cg[k, 0], cg[0, 0])
                q = ((x * S, yv(g4[0]), (z + 1) * S), ((x + 1) * S, yv(g4[1]), (z + 1) * S),
                     ((x + 1) * S, yv(g4[2]), z * S), (x * S, yv(g4[3]), z * S))
                b.face_classic(q, normal(q), material(g4, 1, r))
        if lo < WATER + .3:
            water(b, x, z, cg, 2 if lo > WATER - 9 else 1, r)


def water(b, x, z, cg, n, r):
    """the sea's layers over cell (x, z) in n x n quads (cg: its heights, 4 a sector)"""
    st = 4 // n
    for a in range(n):
        for c in range(n):
            ia, ja = a * st, c * st
            xa, xb = round((x + a / n) * S), round((x + (a + 1) / n) * S)
            za, zb = round((z + c / n) * S), round((z + (c + 1) / n) * S)
            P = [(xa, SLY, zb), (xb, SLY, zb), (xb, SLY, za), (xa, SLY, za)]
            depth = WATER - np.array([cg[ia, ja + st], cg[ia + st, ja + st], cg[ia + st, ja], cg[ia, ja]])
            if depth.max() <= -.3:
                continue
            f = fade(np.array([p[0] for p in P]) / S, np.array([p[2] for p in P]) / S)
            if f.max() <= 0:
                continue
            w = np.ones(4)
            for tex, params, tile, col in SEA_BODY:
                uv = [(tuv(p[0], xa, tile), tuv(-p[2], -zb, tile)) for p in P]
                b.blend.append((P, tex, params, uv, np.outer(f, col), w))
            if n < 2:
                continue
            kc = np.clip(1 - (depth - .15) / 1.3, 0, 1) ** 1.5 * (.45 + .55 * r) * f
            if kc.max() > .02:
                for tex, params, tile, gain in CHURN:
                    uv = [(tuv(p[0], xa, tile), tuv(-p[2], -zb, tile)) for p in P]
                    b.blend.append((P, tex, params, uv, np.outer(kc * gain, FOAM), w))
            if r < .6:
                t = depth / .9                                          # sectors out from the waterline
                ks = np.where(t > -1, np.clip(1 - np.abs(t - 1.2) / 3.4, 0, 1), 0) * (1 - r) * f
                if ks.max() > .02:
                    for tex, params, gain in SURF:
                        uv = [(tuv(p[2], za, 1024), tuv(-p[0], -xb, 2048)) for p in P]
                        b.blend.append((P, tex, params, uv, np.outer(ks * gain, BREAK), w))


def face(b, q, n, mat):
    """a face (classic and HD) with the winding its normal asks for; a triangle repeats its last corner"""
    def side(p):
        u, v = np.subtract(p[2], p[0]), np.subtract(p[1], p[0])
        return float(np.dot(np.cross(u, v), n))
    q = list(q)
    for _ in range(4):
        if side(q):
            break
        q = q[1:] + q[:1]
    if side(q) < 0:
        q = q[::-1]
        while not side(q):
            q = q[1:] + q[:1]
    b.face(tuple(tuple(int(round(c)) for c in p) for p in q), n, mat)


def tower(b, x, z, h0, h1, r0, r1, mat, cap=None, sides=10):
    """a round tower (sides faces) from height h0 to h1 (clicks above the street), radius r0 to r1 (sectors)"""
    y0, y1 = Y - round(h0 * 256), Y - round(h1 * 256)
    for i in range(sides):
        a0, a1 = 2 * math.pi * i / sides, 2 * math.pi * (i + 1) / sides
        am = (a0 + a1) / 2
        p = lambda a, r, y: ((x + r * math.cos(a)) * S, y, (z + r * math.sin(a)) * S)
        q = (p(a0, r1, y1), p(a1, r1, y1), p(a1, r0, y0), p(a0, r0, y0))
        face(b, q, (math.cos(am), 0, math.sin(am)), mat)
        if cap:
            face(b, ((x * S, y1, z * S), p(a0, r1, y1), p(a1, r1, y1), p(a1, r1, y1)), (0, -1, 0), cap)


def furniture(b, box):
    """the lighthouses on the pier heads in room box"""
    x0, z0, x1, z1 = box
    for x, z, colour in LIGHTS:
        if not (x0 <= x < x1 and z0 <= z < z1):
            continue
        tower(b, x, z, 0, .9, 1.05, 1.05, 'cap', 'cap')                # the plinth
        tower(b, x, z, .9, 15.0, .78, .55, colour)                      # the tower
        tower(b, x, z, 15.0, 15.4, .82, .82, 'iron', 'iron')            # the gallery
        tower(b, x, z, 15.4, 17.6, .42, .42, 'bulb')                    # the lantern
        tower(b, x, z, 17.6, 18.6, .5, .08, colour, colour)             # the roof
        for k in range(8):                                              # the gallery's rail
            a = 2 * math.pi * k / 8
            b.box(x + .78 * math.cos(a), z + .78 * math.sin(a), .06, .06, 15.4, 16.3, 'iron')


# ---------------------------------------------------------------- rooms
BAYS = [(GREEN_X, 98, 178, 128), (178, 98, 208, 128)]      # interiors of the bay's two scenery rooms
BASE_CUTS = [((148, 95), None), ((178, 105), None), ((178, 75), lambda x, z: z < 96 * S)]
# the base's sea rooms the bay replaces: SN and SE4 whole, SE3 north of z 96 (coastland.py's names, by corner)


def add_rooms(L, base, fds, greens, A):
    """the bay's rooms (indices base, base+1), joined to the green, each other and the river row's blocks"""
    import green
    import riverside as rv
    rooms = {}
    for k, box in enumerate(BAYS):
        r = rv.scenery_room(L, box)
        r.yb = FLOOR_Y
        rooms[base + k] = box
    bw, be = sorted(rooms)
    sw, se, nw, ne = sorted(greens)
    green.join(L, se, bw, 0, GREEN_X, 98, green.SPLIT_Z, fds)
    green.join(L, ne, bw, 0, GREEN_X, green.SPLIT_Z, 128, fds)
    green.join(L, bw, be, 0, 178, 98, 128, fds)
    for ri, (a, z, c, _) in A.items():
        if z != 128:
            continue
        for bi, (bx0, _, bx1, _) in ((bw, BAYS[0]), (be, BAYS[1])):
            lo, hi = max(a, bx0), min(c, bx1)
            if lo < hi:
                green.join(L, bi, ri, 1, 128, lo, hi, fds)
    return rooms


def owner(A, north, bays):
    """coast cell -> the room that draws it"""
    import riverside as rv
    bw, be = sorted(bays)
    norths = sorted(north.items(), key=lambda t: t[1][0])
    own = {}
    for x in range(GREEN_X, X_OUT):
        for z in range(BAY_Z[0], Z_TOP):
            if not covers(x, z) or pier(x, z):
                continue
            if z < BAY_Z[1]:
                own[x, z] = bw if x < 178 else be if x < 208 else rv.block_at(A, 200, 128)
            elif z < 248:
                own[x, z] = rv.block_at(A, min(x, 209), z)
            else:
                own[x, z] = next((ri for ri, (a, _, c, _) in norths if a <= x < c), norths[-1][0])
            assert own[x, z] is not None, (x, z)
    return own


def deepen(L, rooms):
    """rooms that hold sea reach down to its floor, and so do the portals between them and their neighbours"""
    rooms = set(rooms)
    for ri in rooms:
        L.rooms[ri].yb = max(L.rooms[ri].yb, FLOOR_Y)
    for ri, r in enumerate(L.rooms):
        for p in r.portals:
            if p['normal'][1] != 0 or not (ri in rooms or p['room'] in rooms):
                continue
            bot = max(vy for _, vy, _ in p['verts'])
            if bot < FLOOR_Y:
                p['verts'] = [(vx, FLOOR_Y if vy == bot else vy, vz) for vx, vy, vz in p['verts']]
                r.yb = max(r.yb, FLOOR_Y)


def cut(T, L, ix, vertices, pack):
    """take the base's sea out where the bay replaces it (BASE_CUTS): those rooms' triangles dropped from their
    records (the index slots after the kept ones zeroed, as gray_city's cap cut does)"""
    import struct
    for key, keep in BASE_CUTS:
        ri = [i for i, r in enumerate(L.rooms) if (r.x // S, r.z // S) == key]
        assert len(ri) == 1, key
        ri = ri[0]
        r, rec = L.rooms[ri], T['rooms'][ri]
        out = b''
        for k in range(0, len(rec['r44']), 44):
            h = list(struct.unpack(pack, rec['r44'][k:k + 44]))
            for s_i in (5, 7, 9):
                a, c = h[s_i], h[s_i + 1]
                if not c:
                    continue
                tri = ix[a:a + c].reshape(-1, 3)
                if keep is None:
                    m = np.zeros(len(tri), bool)
                else:
                    p = vertices['p'][tri][:, :, :3].astype(float)
                    cx, cz = p[:, :, 0].mean(1) + r.x, p[:, :, 2].mean(1) + r.z
                    assert (cz > r.z - S).all() and (cz < r.z + (r.nz + 1) * S).all(), key
                    m = keep(cx, cz)
                kept = tri[m].ravel()
                ix[a:a + len(kept)] = kept
                ix[a + len(kept):a + c] = 0
                h[s_i + 1] = len(kept)
            out += struct.pack(pack, *h)
        rec['r44'] = out
