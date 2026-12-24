"""Croft Manor's parkland: the countryside outside the front gate, east of the estate.

World layout in sectors of 1024 (x east, z north). Walkable cells, half-open ranges:
  room 77 (TR2 98)  forecourt outside the gate, x 71..75, z 31..48 (cut back to x < 76: its bank and trees go)
  WS, WN            the strip along the estate wall south / north of the forecourt, x 71..75
  E1S E1M E1N       parkland, x 76..103, z 4..27 / 28..51 / 52..75
  E2S E2M E2N       the lane and the fields on the hill, x 104..131
The gate is opened (both leaves swing out into the forecourt), a lime avenue runs east from it to a north-south
lane with hedgerows; east of the lane are hedged fields on a hill. A boundary hedge with a belt of trees outside
it closes the world; the estate wall (x 70) closes it to the west.

Ground is one separable height field, height(x, z) = 10 - EX(x) - EZ(z) clicks: TR1 floors are one plane per
sector, and a continuous floor of planar sectors is necessarily separable. Slopes stay at 1 click per sector or less.

HD geometry is written as TRG room records (type 0 opaque, type 7 foliage, type 6 the gate), classic geometry as
PHD quads with object textures of the ported TR2 rooms; trees are TR2's static 9 in classic (its trunk is the
collision for both) and an instanced copy of a TR2 HD tree.
"""
import math

import numpy as np

from trg import VDT

S = 1024
CUT_X = 76 * S                                  # room 77 keeps x < CUT_X
GATE_X, GATE_Z0, GATE_Z1 = 70 * S, 38 * S, 42 * S
R77_WALK = (71, 76, 31, 49)
WALK = [('WS', (71, 76, 4, 31)), ('WN', (71, 76, 49, 76)),
        ('E1S', (76, 104, 4, 28)), ('E1M', (76, 104, 28, 52)), ('E1N', (76, 104, 52, 76)),
        ('E2S', (104, 132, 4, 28)), ('E2M', (104, 132, 28, 52)), ('E2N', (104, 132, 52, 76)),
        ('CY', (106, 133, 76, 92)),                     # the churchyard (church.py)
        ('CWS', (132, 149, 52, 76)), ('CWN', (133, 149, 76, 96)), ('CE', (149, 179, 66, 96)),   # coastland.py
        ('MN', (149, 179, 47, 66)), ('MS', (149, 179, 22, 47)),                                 # mountain.py
        ('SE1', (179, 209, 16, 46)), ('SE2', (179, 209, 46, 76)), ('SE3', (179, 209, 76, 106)),  # the far sea
        ('SE4', (179, 209, 106, 126)), ('SN', (149, 179, 96, 126))]                             # (coastland.FAR)
COAST = ('CWS', 'CWN', 'CE', 'MN', 'MS', 'SE1', 'SE2', 'SE3', 'SE4', 'SN')
CLASSIC_VMAX = 3900          # classic vertices per room: the engine's transform buffer holds 4096
# scenery ground outside the boundary hedge (sectors), as far as int16 room coordinates allow
SCENERY = (70, 136, -4, 99)
SOLID = ('hedge', 'cwall', 'swall', 'gwall', 'church', 'grave', 'scen')   # kinds of cell that are walls

# HD textures by DDS id (the layer is looked up in the build's list) and classic object textures
TEX = dict(grass=3041, gravel=1103, hedge=3032, stone=3037, stone_base=3034, roof=1153)
OT = dict(grass=1008, gravel=1004, hedge=1065, hedge_top=1049, stone=1011, stone_base=1013, roof=1016)
TREE_STATIC = 9                                 # TR1 id of TR2's tree static (trunk collision box +-64)

SUN = np.array([0.533, -0.71, -0.466]); SUN /= np.linalg.norm(SUN)      # toward the sun, y down (TR2's bake)
SUN_RGB = np.array([168, 165, 160], float)      # white: the gold goes by the hour (src/home_tone.h); it was 177 164 136
AMB_RGB = np.array([104, 107, 109], float)      # it was 110 108 95
HEDGE_H = 1536
HEDGE_CH = 224                                  # the rounded-off top edge of a hedge
CWALL_H = 1024                                  # the churchyard wall
CHURCH = (119 * 1024, 82.5 * 1024)              # the village church beyond the north fields (church.py)
CY_TOP = -14336                                 # the churchyard room reaches up past the tower's pinnacles
WALL_H = 2560
HEADROOM = 10240


def ramp(points, lo, hi):
    xs, ys = zip(*points)
    return {i: int(round(float(np.interp(i, xs, ys)))) for i in range(lo, hi + 1)}


# elevation in clicks (up), per corner index
# (the hilltop x 114..127, z 79.. is level at 10 - 12 - 7 = -9 clicks: the church floor)
EX = ramp([(60, 0), (84, 0), (90, -3), (96, -3), (104, 5), (112, 10), (114, 12), (127, 12), (140, 6)], 60, 140)
EZ = ramp([(-10, 6), (0, 4), (8, 5), (14, 1), (20, 3), (26, 1), (31, 0), (49, 0), (55, 2), (62, 6), (68, 4),
           (76, 6), (79, 7), (100, 7)], -10, 100)
EXa = np.array([EX[i] for i in range(60, 141)], float)
EZa = np.array([EZ[i] for i in range(-10, 101)], float)


def _base(cx, cz):
    return 10 - EX[min(max(cx, 60), 140)] - EZ[min(max(cz, -10), 100)]


def field():
    """the coast's height field (coastland.py), east of x 133"""
    import coastland
    return coastland.setup(_base)


def H(cx, cz):
    """floor at corner (cx, cz), clicks (y down)"""
    if cx >= 134:
        F = field()
        if F.covers(cx, cz):
            return F.h(cx, cz)
    return 10 - EX[cx] - EZ[cz]


def Y(x, z):
    """ground y at world points (bilinear of the corners: the sector planes exactly)"""
    x = np.asarray(x, float); z = np.asarray(z, float)
    old = 256.0 * (10 - np.interp(x / S, np.arange(60, 141), EXa) - np.interp(z / S, np.arange(-10, 101), EZa))
    m = x >= 133 * S
    if np.any(m):
        return np.where(m, field().Y(x, z), old)
    return old


def ground_normal(x, z):
    """smoothed up normal (y down) of the ground"""
    e = 640.0
    gx = (Y(x + e, z) - Y(x - e, z)) / (2 * e)
    gz = (Y(x, z + e) - Y(x, z - e)) / (2 * e)
    n = np.stack([gx, -np.ones_like(gx), gz], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


# ---------------------------------------------------------------- layout
def layout():
    K = {}
    for sx in range(SCENERY[0], SCENERY[1]):
        for sz in range(SCENERY[2], SCENERY[3]):
            K[(sx, sz)] = 'grass'
    for sx in range(76, 112):                       # the avenue from the gate to the lane
        for sz in range(38, 42):
            K[(sx, sz)] = 'gravel'
    for sz in range(5, 75):                         # the lane
        K[(112, sz)] = K[(113, sz)] = 'gravel'
    for sx in range(71, 76):                        # the path along the estate wall
        for sz in list(range(5, 31)) + list(range(49, 75)):
            if sx in (72, 73) or 27 <= sz <= 30 or 49 <= sz <= 52:
                K[(sx, sz)] = 'gravel'
    for sz in range(5, 75):                         # hedgerows along the lane
        K[(111, sz)] = K[(114, sz)] = 'hedge'
    for sz in range(37, 43):                        # the avenue meets the lane, a field gate opposite
        K[(111, sz)] = 'gravel' if 38 <= sz <= 41 else 'grass'
    for sz in (12, 13, 62, 63):                     # gaps into the park
        K[(111, sz)] = 'grass'
    for sz in (14, 15, 39, 40, 54, 55, 68, 69):     # field gates
        K[(114, sz)] = 'grass'
    for sz in (22, 48, 62):                         # field hedges
        for sx in range(115, 131):
            K[(sx, sz)] = 'hedge' if sx not in (122, 123) else 'grass'
    for sx in range(71, 132):                       # boundary hedge
        K[(sx, 4)] = K[(sx, 75)] = 'hedge'
    for sz in range(4, 76):
        K[(131, sz)] = 'hedge'
    for c in ((74, 30), (75, 30), (76, 31), (76, 32), (76, 33)):   # where room 77's bank corner is higher
        K[c] = 'hedge'
    import church
    church.churchyard(K)
    import coastland
    coastland.layout(K)
    return K


def plant(K, rng):
    """(x, z, scale, angle) trunk positions"""
    T = []

    def ok(x, z, kinds=('grass',)):
        return K.get((int(x // S), int(z // S))) in kinds

    for sx in range(79, 111, 4):                    # the avenue
        for sz in (36, 43):
            T.append((sx * S + 512, sz * S + 512, rng.uniform(1.55, 1.8), rng.uniform(0, 2 * math.pi)))
    clumps = [(85, 12), (96, 18), (104, 9), (88, 26), (82, 58), (94, 64), (103, 70), (91, 49), (100, 55), (79, 68),
              (98, 31), (84, 46)]
    for cx, cz in clumps:
        for k in range(3):
            for _ in range(20):
                x = cx * S + 512 + rng.uniform(-1900, 1900); z = cz * S + 512 + rng.uniform(-1900, 1900)
                if ok(x, z) and all(math.hypot(x - t[0], z - t[1]) > 1400 for t in T):
                    T.append((x, z, rng.uniform(1.3, 2.1), rng.uniform(0, 2 * math.pi))); break
    for sx, sz, s in ((114, 30, 2.0), (114, 50, 1.9), (111, 20, 1.8), (111, 52, 2.1), (119, 22, 2.2),
                      (127, 48, 1.9), (117, 62, 2.0), (126, 22, 1.7), (128, 62, 2.2), (122, 34, 2.5),
                      (120, 70, 2.1), (125, 12, 1.9)):
        T.append((sx * S + 512, sz * S + 512, s, rng.uniform(0, 2 * math.pi)))
    # the belt outside the boundary hedge
    for sx in range(72, 134, 3):
        for zc in (2.6, 0.9, 77.4, 79.2):
            if zc < 4 or zc > 76:
                if zc > 76 and 104 * S <= sx * S <= 134 * S:            # the churchyard
                    continue
                T.append((sx * S + rng.uniform(-400, 900), zc * S + rng.uniform(-300, 300), rng.uniform(1.6, 2.4),
                          rng.uniform(0, 2 * math.pi)))
    for sz in range(5, 76, 3):                      # (room coordinates are 16 bit: E2 reaches x 138239)
        T.append((132.2 * S + rng.uniform(-150, 150), sz * S + rng.uniform(-500, 900), rng.uniform(1.6, 2.0),
                  rng.uniform(0, 2 * math.pi)))
    import church
    for x, z, s in church.YEWS:                     # the churchyard
        T.append((x * S, z * S, s, rng.uniform(0, 2 * math.pi)))
    # the estate garden behind the wall
    for sz in list(range(5, 30, 4)) + list(range(51, 75, 4)):
        T.append((68.6 * S + rng.uniform(-500, 300), sz * S + rng.uniform(0, 1000), rng.uniform(1.7, 2.3),
                  rng.uniform(0, 2 * math.pi)))
    import coastland
    T += coastland.trees(rng)
    return T


def swing_pt(x, z, left):
    """the gate leaves turned 90 degrees about their hinges, out into the forecourt (left: the south leaf, hinge
    at GATE_Z0, turned by -90 degrees; the north leaf by +90)"""
    if left:
        return GATE_X + (z - GATE_Z0), GATE_Z0 - (x - GATE_X)
    return GATE_X + (GATE_Z1 - z), GATE_Z1 + (x - GATE_X)


def swing_n(nx, nz, left):
    return (nz, -nx) if left else (-nz, nx)


_EXT = []


def church_ext():
    """world faces of the church, the lychgate and the headstones (church.py), made once"""
    if not _EXT:
        import church
        _EXT.extend(church.exterior())
        Fc = church.Faces()
        for k, (sx, sz) in enumerate(church.GRAVES):
            church.headstone(Fc, sx, sz, cross=(k % 4 == 1))
        _EXT.extend(Fc.f)
    return _EXT


def face_cells(pts, T=1024):
    """a planar quad (TL, TR, BR, BL) cut into about T-sized cells (bilinear), each one texture tile"""
    P = [np.array(p, float) for p in pts]
    nu = max(1, int(math.ceil(max(np.linalg.norm(P[1] - P[0]), np.linalg.norm(P[2] - P[3])) / T - 0.15)))
    nv = max(1, int(math.ceil(max(np.linalg.norm(P[3] - P[0]), np.linalg.norm(P[2] - P[1])) / T - 0.15)))
    at = lambda s, t: (1 - t) * ((1 - s) * P[0] + s * P[1]) + t * ((1 - s) * P[3] + s * P[2])
    out = []
    for i in range(nu):
        for j in range(nv):
            s0, s1, t0, t1 = i / nu, (i + 1) / nu, j / nv, (j + 1) / nv
            out.append([tuple(at(s0, t0)), tuple(at(s1, t0)), tuple(at(s1, t1)), tuple(at(s0, t1))])
    return out


# ---------------------------------------------------------------- lighting
def canopy(trees):
    """canopy spheres (cx, cy, cz, r) of planted trees (the prototype is ~3000 tall, canopy radius ~950)"""
    out = []
    for x, z, s, a in trees:
        g = float(Y(x, z))
        out.append((x, g - 1800 * s, z, 950 * s))
    return np.array(out, float).reshape(-1, 4)


def shade(P, N, can):
    """direct (l) and ambient (c) colours for points P (n,3 world) with normals N (n,3)"""
    f = np.clip((N @ SUN) / 0.71, 0, 1)
    sh = np.ones(len(P))
    occ = np.ones(len(P))
    for cx, cy, cz, r in can:
        d = np.array([cx, cy, cz]) - P
        near = (np.abs(d[:, 0]) < r * 4) & (np.abs(d[:, 2]) < r * 4)
        if not near.any():
            continue
        dn = d[near]
        t = dn @ SUN
        perp = np.linalg.norm(dn - t[:, None] * SUN[None, :], axis=1)
        a = np.clip((r - perp) / (0.6 * r), 0, 1) * (t > 0)
        sh[near] *= 1 - 0.82 * a
        hd = np.hypot(dn[:, 0], dn[:, 2])
        occ[near] *= 1 - 0.25 * np.clip((1.2 * r - hd) / r, 0, 1)
    l = SUN_RGB[None, :] * (f * sh)[:, None]
    up = np.clip(-N[:, 1], 0, 1)
    c = AMB_RGB[None, :] * ((1.0 + 0.2 * (1 - up)) * occ)[:, None]       # walls get the sky's fill too
    return np.clip(l, 0, 255), np.clip(c, 0, 255), sh


# ---------------------------------------------------------------- mesh building
class Mesh:
    """HD triangles of one room: per (type, params) a vertex list; every triangle gets its own 3 vertices."""

    def __init__(self, ox, oz):
        self.ox, self.oz = ox, oz
        self.parts = {}
        self.extra = []                     # (type, params, VDT array, local index array) for copied meshes

    def quad(self, rtype, params, layer, pts, uvs, normal=None):
        """pts: 4 world points TL, TR, BR, BL as seen from the visible side; uvs: 4 (u, v) 0..255"""
        P = np.array(pts, float)
        if normal is None:
            n = np.cross(P[2] - P[0], P[1] - P[0])
            normal = n / (np.linalg.norm(n) + 1e-9)
        lst = self.parts.setdefault((rtype, params), [])
        for tri in ((0, 1, 2), (0, 2, 3)):
            for k in tri:
                lst.append((P[k], np.asarray(normal, float), layer, uvs[k]))

    def arrays(self, can):
        """-> list of (type, params, VDT vertices, local indices)"""
        out = []
        for (rtype, params), lst in self.parts.items():
            P = np.array([e[0] for e in lst]); N = np.array([e[1] for e in lst])
            if N.ndim == 1:
                N = N[None, :]
            l, c, _ = shade(P, N, can)
            v = np.zeros(len(lst), VDT)
            v['p'][:, 0] = np.round(P[:, 0] - self.ox); v['p'][:, 1] = np.round(P[:, 1])
            v['p'][:, 2] = np.round(P[:, 2] - self.oz)
            assert np.abs(P[:, 0] - self.ox).max() < 32767 and np.abs(P[:, 2] - self.oz).max() < 32767
            v['n'][:, :3] = np.clip(np.round(N * 127 + 127), 0, 254).astype(np.uint8)
            v['n'][:, 3] = [e[2] for e in lst]
            v['l'][:, :3] = np.round(l).astype(np.uint8); v['c'][:, :3] = np.round(c).astype(np.uint8)
            v['l'][:, 3] = [e[3][0] for e in lst]; v['c'][:, 3] = [e[3][1] for e in lst]
            out.append((rtype, params, v, np.arange(len(v), dtype=np.uint32)))
        return out + self.extra


def tile_uv(a, a0, T):
    """0..255 coordinate of a inside the tile of size T that starts at or before a0 (a0 is the patch start)"""
    t0 = math.floor((a0 + 1e-3) / T) * T
    return int(round((a - t0) / T * 255))


def ground_patch(mesh, layer, x0, z0, x1, z1, T):
    """ground from (x0, z0) to (x1, z1), 512 sub-quads, UVs tiled every T"""
    for xa in range(int(x0), int(x1), 512):
        for za in range(int(z0), int(z1), 512):
            xb, zb = xa + 512, za + 512
            u = lambda x: tile_uv(x, xa, T)
            v = lambda z: tile_uv(z, za, T)
            pts = [(xa, float(Y(xa, zb)), zb), (xb, float(Y(xb, zb)), zb), (xb, float(Y(xb, za)), za),
                   (xa, float(Y(xa, za)), za)]
            ns = ground_normal(np.array([p[0] for p in pts]), np.array([p[2] for p in pts]))
            lst = mesh.parts.setdefault((0, (0.0, 0.0, 0.0, 0.0)), [])
            uvs = [(u(xa), v(zb)), (u(xb), v(zb)), (u(xb), v(za)), (u(xa), v(za))]
            for tri in ((0, 1, 2), (0, 2, 3)):
                for k in tri:
                    lst.append((np.array(pts[k], float), ns[k], layer, uvs[k]))


def wall_patch(mesh, layer, a, b, top_off, bot_off, n, T=1024, anchor=None):
    """vertical face between ground points a=(x, z) (viewer's left) and b (right), from bot_off to top_off above
    the ground, outward normal n (3,). Sub-quads of at most 512, split at texture tile boundaries: u runs left to
    right from a, v runs downward, v = ((anchor - h) mod T) / T with h the height above the ground (anchor defaults
    to top_off: the texture's top at the top of the face)."""
    anchor = top_off if anchor is None else anchor
    ax, az = a; bx, bz = b
    L = math.hypot(bx - ax, bz - az)
    steps = max(1, int(math.ceil(L / 512 - 1e-6)))
    hb = {float(bot_off), float(top_off)}
    h = bot_off
    while h < top_off:
        hb.add(float(min(h, top_off))); h += 512
    k = math.floor((anchor - top_off) / T)
    while anchor - k * T > bot_off:
        if bot_off < anchor - k * T < top_off:
            hb.add(float(anchor - k * T))
        k += 1
    hb = sorted(hb)
    for i in range(steps):
        t0, t1 = i / steps, (i + 1) / steps
        p0 = (ax + (bx - ax) * t0, az + (bz - az) * t0); p1 = (ax + (bx - ax) * t1, az + (bz - az) * t1)
        g0 = float(Y(*p0)); g1 = float(Y(*p1))
        u0 = tile_uv(L * t0, L * t0, 1024); u1 = tile_uv(L * t1, L * t0, 1024)
        for lo, hi in zip(hb[:-1], hb[1:]):
            t0v = math.floor((anchor - hi + 1e-3) / T) * T
            va = int(round((anchor - hi - t0v) / T * 255)); vb = int(round((anchor - lo - t0v) / T * 255))
            pts = [(p0[0], g0 - hi, p0[1]), (p1[0], g1 - hi, p1[1]), (p1[0], g1 - lo, p1[1]), (p0[0], g0 - lo, p0[1])]
            mesh.quad(0, (0.0, 0.0, 0.0, 0.0), layer, pts, [(u0, va), (u1, va), (u1, vb), (u0, vb)], normal=n)


# ---------------------------------------------------------------- the countryside
class Country:
    def __init__(self, A, idx, fd_append, say):
        """idx: dict with level room indices r60, r76, r77"""
        self.A, self.say, self.fd_append = A, say, fd_append
        self.r60, self.r76, self.r77 = idx['r60'], idx['r76'], idx['r77']
        self.K = layout()
        self.rng = np.random.default_rng(1996)
        self.trees = plant(self.K, self.rng)
        self.can = canopy(self.trees)
        self.statics77 = list(A.rooms[self.r77].statics)
        self.rooms = []                                  # dicts: key, rect, index, x0, z0, nx, nz, yt, yb
        base = len(A.rooms)
        for k, (key, rect) in enumerate(WALK):
            sx0, sx1, sz0, sz1 = rect
            self.rooms.append(dict(key=key, rect=rect, index=base + k, x0=(sx0 - 1) * S, z0=(sz0 - 1) * S,
                                   nx=sx1 - sx0 + 2, nz=sz1 - sz0 + 2))
        self.own = {}
        for r in self.rooms:
            sx0, sx1, sz0, sz1 = r['rect']
            for sx in range(sx0, sx1):
                for sz in range(sz0, sz1):
                    self.own[(sx, sz)] = r['index']
        sx0, sx1, sz0, sz1 = R77_WALK
        for sx in range(sx0, sx1):
            for sz in range(sz0, sz1):
                self.own[(sx, sz)] = self.r77
        for sz in range(38, 42):
            self.own[(70, sz)] = self.r77
        # tree -> room: the room whose footprint (with border) holds it, else the nearest walkable room
        # (a room's mesh coordinates are 16 bit from its corner: a tree must fit, canopy included)
        trees, self.tree_room = [], []
        for x, z, s, a in self.trees:
            best = None
            for r in self.rooms:
                e = 1300 * s
                if not (-32700 < x - e - r['x0'] and x + e - r['x0'] < 32700 and
                        -32700 < z - e - r['z0'] and z + e - r['z0'] < 32700):
                    continue
                dx = max(r['x0'] - x, 0, x - (r['x0'] + r['nx'] * S))
                dz = max(r['z0'] - z, 0, z - (r['z0'] + r['nz'] * S))
                d = math.hypot(dx, dz)
                if best is None or d < best[0]:
                    best = (d, r['index'])
            if best is not None:
                trees.append((x, z, s, a)); self.tree_room.append(best[1])
        self.trees = trees
        self.can = canopy(self.trees)
        import coastland
        for r in self.rooms:
            if r['key'] in COAST:
                r['yt'], r['yb'] = coastland.room_extent(r['key'])
                continue
            ys = [H(cx, cz) * 256 for cx in range(r['x0'] // S, r['x0'] // S + r['nx'] + 1)
                  for cz in range(r['z0'] // S, r['z0'] // S + r['nz'] + 1)]
            r['yb'] = max(ys)
            r['yt'] = (min(ys) - HEADROOM) // 256 * 256
            # The spire is seen across both northern fields; their shared portal must reach it too.
            if r['key'] in ('E1N', 'E2N', 'CY'):
                import church
                r['yt'] = min(CY_TOP, (church.SPIRE_FINIAL - 256) // 256 * 256)
        # scenery ground outside the walkable rooms: each cell drawn by the nearest room whose 16 bit mesh
        # coordinates reach it
        self.scen = {}
        for sx in range(71, SCENERY[1]):
            for sz in range(SCENERY[2], SCENERY[3]):
                if (sx, sz) in self.own or (sx >= 100 and sz >= 92):     # north of the churchyard: Westborough's
                    continue                                            # Church Green draws it (green.py)
                best = None
                for r in self.rooms:
                    if r['key'] in COAST:
                        continue
                    if max((sx + 1) * S - r['x0'], (sz + 1) * S - r['z0']) > 32000 or \
                            min(sx * S - r['x0'], sz * S - r['z0']) < -32000:
                        continue
                    a0, a1, b0, b1 = r['rect']
                    d = math.hypot(max(a0 - sx - 1, 0, sx - a1), max(b0 - sz - 1, 0, sz - b1))
                    if best is None or d < best[0]:
                        best = (d, r['index'])
                if best is not None:
                    self.scen[(sx, sz)] = best[1]
        say('country: rooms', [(r['key'], r['index']) for r in self.rooms], 'trees', len(self.trees))

    # ------------------------------------------------------------ PHD
    def door(self, room):
        return self.fd_append(self.A.floordata, [(1, [room])])

    def edit_phd(self):
        A = self.A
        r60, r76, r77 = A.rooms[self.r60], A.rooms[self.r76], A.rooms[self.r77]
        # the gate opens: room 60's wall sectors in the gateway lead to 77, 77's to 60
        for sz in range(38, 42):
            s = r60.sectors[(70 - r60.x // S) * r60.nz + (sz - r60.z // S)]
            s[:] = [self.door(self.r77), 0xFFFF, 255, -127, 255, -127]
            s = r77.sectors[(69 - r77.x // S) * r77.nz + (sz - r77.z // S)]
            s[:] = [self.door(self.r60), 0xFFFF, 255, -127, 255, -127]
        # the open leaves lie on z = 38912 and z = 43008 from x 71680 to 73728: walls behind them
        for sx in (71,):
            for sz in (37, 42):
                r77.sectors[(sx - r77.x // S) * r77.nz + (sz - r77.z // S)][:] = [0, 0xFFFF, 255, -127, 255, -127]
        # classic gate quads: rotate open, both rooms' copies end in room 77
        gq = []
        for rm in (r60, r77):
            keep = []
            for q in rm.quads:
                vs = [rm.verts[k] for k in q[:4]]
                xs = [v[0] + rm.x for v in vs]; zs = [v[2] + rm.z for v in vs]
                if max(xs) == min(xs) == GATE_X and min(zs) >= GATE_Z0 and max(zs) <= GATE_Z1 and \
                        (q[4] & 0x7FFF) == 1130:
                    gq.append([(v[0] + rm.x, v[1], v[2] + rm.z, v[3]) for v in vs] + [q[4]])
                else:
                    keep.append(q)
            rm.quads = keep
        for g in gq:
            base = len(r77.verts)
            left = sum(v[2] for v in g[:4]) / 4 < (GATE_Z0 + GATE_Z1) / 2
            for x, y, z, l in g[:4]:
                X, Z = swing_pt(x, z, left)
                r77.verts.append((int(round(X)) - r77.x, y, int(round(Z)) - r77.z, l))
            r77.quads.append((base, base + 1, base + 2, base + 3, g[4]))
        self.say('country: gate opened, classic quads swung', len(gq))
        # room 77 keeps x < CUT_X: 8 columns, the last one leads to the parkland
        nz = r77.nz
        old = r77.sectors
        r77.nx = (CUT_X - r77.x) // S + 1
        r77.sectors = old[:r77.nx * nz]
        mx = lambda ks: sum(r77.verts[k][0] + r77.x for k in ks) / len(ks)
        r77.quads = [q for q in r77.quads if mx(q[:4]) < CUT_X - 1]
        r77.tris = [t for t in r77.tris if mx(t[:3]) < CUT_X - 1]
        r77.statics = [s for s in r77.statics if s[0] < CUT_X]
        r77.lights = [l for l in r77.lights if l[0] < CUT_X + S]
        for p in r77.portals:
            if p['room'] == self.r76:
                p['verts'] = [(min(v[0], CUT_X - r77.x), v[1], v[2]) for v in p['verts']]
        self.border(r77, self.r77, rows=range(1, nz - 1))
        # room 76, the air above 77, likewise
        old = r76.sectors
        r76.nx = (CUT_X - r76.x) // S + 1
        r76.sectors = old[:r76.nx * r76.nz]
        for p in r76.portals:
            if p['room'] == self.r77:
                p['verts'] = [(min(v[0], CUT_X - r76.x), v[1], v[2]) for v in p['verts']]
        self.border(r76, self.r76, rows=range(1, r76.nz - 1))
        # new rooms
        for r in self.rooms:
            A.rooms.append(self.make_room(r))
        # portals between everything
        self.link()

    def border(self, rm, ri, rows):
        """border sectors of an existing room that now face new rooms become doors (east column, end rows)"""
        ix = rm.nx - 1
        for iz in rows:
            cell = (rm.x // S + ix, rm.z // S + iz)
            o = self.own.get(cell)
            if o is not None and o != ri:
                rm.sectors[ix * rm.nz + iz][:] = [self.door(o), 0xFFFF, 255, -127, 255, -127]
        for iz in (0, rm.nz - 1):
            for ix in range(1, rm.nx - 1):
                cell = (rm.x // S + ix, rm.z // S + iz)
                o = self.own.get(cell)
                s = rm.sectors[ix * rm.nz + iz]
                if o is not None and o != ri:
                    s[:] = [self.door(o), 0xFFFF, 255, -127, 255, -127]
                elif s[2] != 255 or s[4] != 255:
                    pass

    def make_room(self, r):
        A = self.A
        rm = type(A.rooms[0])()
        rm.x, rm.z, rm.nx, rm.nz = r['x0'], r['z0'], r['nx'], r['nz']
        rm.yt, rm.yb = r['yt'], r['yb']
        ceil = max(-126, r["yt"] // 256)          # -127 (-32512) is NO_HEIGHT: the camera calls it a wall
        sx0, sx1, sz0, sz1 = r['rect']
        rm.sectors = []
        for ix in range(rm.nx):
            for iz in range(rm.nz):
                cell = (rm.x // S + ix, rm.z // S + iz)
                inside = sx0 <= cell[0] < sx1 and sz0 <= cell[1] < sz1
                ov = None
                if inside and r['key'] in COAST:
                    import coastland
                    ov = coastland.sector_override(cell)
                if ov is not None:                      # the mountain's passage: its own floor and ceiling
                    fl, ce, funcs = ov
                    rm.sectors.append([self.fd_append(A.floordata, funcs), 0xFFFF, 255, fl, 255, ce])
                elif inside and self.K[cell] not in SOLID:
                    a, b = H(cell[0], cell[1]), H(cell[0] + 1, cell[1])
                    c, d = H(cell[0], cell[1] + 1), H(cell[0] + 1, cell[1] + 1)
                    assert a + d == b + c
                    dx, dz = b - a, c - a
                    funcs = []
                    if dx or dz:
                        funcs.append((2, [((-dz) & 0xFF) << 8 | ((-dx) & 0xFF)]))
                    rm.sectors.append([self.fd_append(A.floordata, funcs), 0xFFFF, 255, min(a, b, c, d), 255, ceil])
                elif not inside and self.own.get(cell) is not None and self.own[cell] != r['index']:
                    rm.sectors.append([self.door(self.own[cell]), 0xFFFF, 255, -127, 255, -127])
                else:
                    rm.sectors.append([0, 0xFFFF, 255, -127, 255, -127])
        self.classic(rm, r)
        rm.sprites, rm.portals, rm.lights = [], [], []
        rm.ambient = A.rooms[self.r77].ambient
        rm.statics = []
        for (x, z, s, a), ri in zip(self.trees, self.tree_room):
            if ri == r['index']:
                rm.statics.append((int(x), int(round(float(Y(x, z)))), int(z), int(a / (2 * math.pi) * 65536) & 0xFFFF,
                                   4608, TREE_STATIC))
        rm.alt = -1
        rm.flags = 0x100
        return rm

    def classic(self, rm, r):
        """classic quads: ground, hedges, the estate wall"""
        if r['key'] in COAST:
            import coastland
            return coastland.classic(self, rm, r)
        verts = {}
        rm.verts, rm.quads, rm.tris = [], [], []
        wpos, wbase = [], []

        def vid(x, y, z, base):
            key = (int(x), int(y), int(z))
            if key not in verts:
                verts[key] = len(rm.verts)
                rm.verts.append((int(x) - rm.x, int(y), int(z) - rm.z, 0))
                wpos.append((x, float(Y(x, z)), z)); wbase.append(base)
            return verts[key]

        def quad(pts, ot, base):
            ids = [vid(p[0], p[1], p[2], base) for p in pts]
            rm.quads.append((ids[0], ids[1], ids[2], ids[3], ot))

        sx0, sx1, sz0, sz1 = r['rect']
        for sx in range(sx0, sx1):
            for sz in range(sz0, sz1):
                k = self.K[(sx, sz)]
                x0, z0, x1, z1 = sx * S, sz * S, (sx + 1) * S, (sz + 1) * S
                if k == 'church':
                    continue
                if k not in ('hedge', 'cwall'):
                    quad([(x0, H(sx, sz + 1) * 256, z1), (x1, H(sx + 1, sz + 1) * 256, z1),
                          (x1, H(sx + 1, sz) * 256, z0), (x0, H(sx, sz) * 256, z0)], OT['grass' if k == 'grave' else k],
                         4000)
                    continue
                hh = HEDGE_H if k == 'hedge' else CWALL_H
                ot_top, ot_side = (OT['hedge_top'], OT['hedge']) if k == 'hedge' else (OT['stone'], OT['stone'])
                t = lambda cx, cz: H(cx, cz) * 256 - hh
                quad([(x0, t(sx, sz + 1), z1), (x1, t(sx + 1, sz + 1), z1), (x1, t(sx + 1, sz), z0),
                      (x0, t(sx, sz), z0)], ot_top, 3600)
                for (nx, nz), (a, b) in (((1, 0), ((x1, z0), (x1, z1))), ((-1, 0), ((x0, z1), (x0, z0))),
                                         ((0, 1), ((x1, z1), (x0, z1))), ((0, -1), ((x0, z0), (x1, z0)))):
                    if self.K.get((sx + nx, sz + nz)) == k:
                        continue
                    lit = 4400 if (nx > 0 or nz < 0) else 5300
                    ga, gb = H(a[0] // S, a[1] // S) * 256, H(b[0] // S, b[1] // S) * 256
                    quad([(a[0], ga - hh, a[1]), (b[0], gb - hh, b[1]), (b[0], gb, b[1]), (a[0], ga, a[1])],
                         ot_side, lit)
        for sx, sz in self.scenery_cells(r):            # ground beyond the boundary hedge
            x0, z0, x1, z1 = sx * S, sz * S, (sx + 1) * S, (sz + 1) * S
            quad([(x0, float(Y(x0, z1)), z1), (x1, float(Y(x1, z1)), z1), (x1, float(Y(x1, z0)), z0),
                  (x0, float(Y(x0, z0)), z0)], OT['grass'], 4200)
        if r['key'] in ('WS', 'WN'):                    # the estate wall's outer face and top, x = 72704
            X = 71 * S
            for sz in range(sz0, sz1):
                za, zb = sz * S, (sz + 1) * S
                ga, gb = H(71, sz) * 256, H(71, sz + 1) * 256
                quad([(X, ga - 1280, za), (X, gb - 1280, zb), (X, gb, zb), (X, ga, za)], OT['stone_base'], 4300)
                quad([(X, ga - WALL_H, za), (X, gb - WALL_H, zb), (X, gb - 1280, zb), (X, ga - 1280, za)],
                     OT['stone'], 4300)
                quad([(X - S, gb - WALL_H, zb), (X, gb - WALL_H, zb), (X, ga - WALL_H, za), (X - S, ga - WALL_H, za)],
                     OT['stone'], 4000)
        if r['key'] == 'CY':                            # the church, gravestones, the lychgate
            import interior
            # classic pieces as small as the room's vertex budget allows (the engine holds 4096 per room)
            snap = (dict(verts), len(rm.verts), len(rm.quads), len(rm.tris), len(wpos))
            for scale in (1, 1.5, 2, 3, 4, 6, 8):
                verts.clear(); verts.update(snap[0])
                del rm.verts[snap[1]:], rm.quads[snap[2]:], rm.tris[snap[3]:], wpos[snap[4]:], wbase[snap[4]:]
                for mat, pts, n in church_ext():
                    hd, T, ot, _ = interior.mat_of(mat)
                    f = float(np.clip(np.dot(n, SUN) / 0.71, 0, 1))
                    pts, _ = interior.orient(pts, n)
                    for q, _uv in interior.classic_pieces(pts, n, T * scale if T > 0 else T):
                        if q[0] is q[1] or np.allclose(q[0], q[1]):
                            ids = [vid(p[0], p[1], p[2], int(5800 - 2000 * f)) for p in q]
                            rm.tris.append((ids[0], ids[2], ids[3], ot))
                        else:
                            quad(q, ot, int(5800 - 2000 * f))
                if len(rm.verts) <= CLASSIC_VMAX:
                    break
            self.say(f'CY classic: church pieces x{scale}, {len(rm.verts)} vertices, {len(rm.quads)} quads')
        P = np.array(wpos, float)
        _, _, sh = shade(P, np.tile([[0, -1.0, 0]], (len(P), 1)), self.can)
        lit = np.array(wbase) + (1 - sh) * 2200
        rm.verts = [(v[0], v[1], v[2], int(min(8000, l))) for v, l in zip(rm.verts, lit)]
        rm.vattr = [0] * len(rm.verts); rm.vlight2 = [v[3] for v in rm.verts]
        assert len(rm.verts) <= CLASSIC_VMAX, (r['key'], len(rm.verts))

    def link(self):
        """portals between the new rooms, room 77 and room 76 (the air above it)"""
        A = self.A
        boxes = [(r['index'], r['rect'], A.rooms[r['index']]) for r in self.rooms]
        boxes += [(self.r77, R77_WALK, A.rooms[self.r77]), (self.r76, R77_WALK, A.rooms[self.r76])]
        n = 0
        for ia, ra, ma in boxes:
            for ib, rb, mb in boxes:
                if ia == ib or {ia, ib} <= {self.r77, self.r76}:
                    continue
                if ia in (self.r77, self.r76) and ib in (self.r77, self.r76):
                    continue
                top = max(ma.yt, mb.yt); bot = min(ma.yb, mb.yb)
                if 'CY' in (self.key_of(ia), self.key_of(ib)):
                    top = min(ma.yt, mb.yt)
                coastal = bool({self.key_of(ia), self.key_of(ib)} & set(COAST))
                if coastal:                              # the coast: the union (cliffs, the sea far below)
                    top, bot = min(ma.yt, mb.yt), max(ma.yb, mb.yb)
                if top >= bot:
                    continue
                # a's east edge = b's west edge
                if ra[1] == rb[0]:
                    z0, z1 = max(ra[2], rb[2]), min(ra[3], rb[3])
                    if z0 < z1:
                        X = ra[1] * S
                        bot2 = min(bot, max(H(ra[1], cz) for cz in range(z0, z1 + 1)) * 256)
                        if ia in (self.r77, self.r76) or ib in (self.r77, self.r76) or coastal:
                            bot2 = bot
                        self.portal(ma, ib, 'E', X, z0 * S, z1 * S, top, bot2)
                        self.portal(mb, ia, 'W', X, z0 * S, z1 * S, top, bot2); n += 1
                if ra[3] == rb[2]:
                    x0, x1 = max(ra[0], rb[0]), min(ra[1], rb[1])
                    if (self.key_of(ia), self.key_of(ib)) == ('E2N', 'CY'):
                        # The view from the manor crosses scenery just west of the churchyard's walkable cells.
                        x0 = ra[0]
                    if x0 < x1:
                        Z = ra[3] * S
                        bot2 = min(bot, max(H(cx, ra[3]) for cx in range(x0, x1 + 1)) * 256)
                        if ia in (self.r77, self.r76) or ib in (self.r77, self.r76) or coastal:
                            bot2 = bot
                        self.portal(ma, ib, 'N', Z, x0 * S, x1 * S, top, bot2)
                        self.portal(mb, ia, 'S', Z, x0 * S, x1 * S, top, bot2); n += 1
        self.say('country: portal pairs', n)

    def key_of(self, index):
        return {r['index']: r['key'] for r in self.rooms}.get(index)

    def index_of(self, key):
        return {r['key']: r['index'] for r in self.rooms}[key]

    @staticmethod
    def portal(rm, to, side, at, a0, a1, top, bot):
        if side == 'E':
            X = at - rm.x; z0, z1 = a0 - rm.z, a1 - rm.z
            v = [(X, top, z0), (X, bot, z0), (X, bot, z1), (X, top, z1)]; n = (-1, 0, 0)
        elif side == 'W':
            X = at - rm.x - 1; z0, z1 = a0 - rm.z, a1 - rm.z
            v = [(X, bot, z0), (X, top, z0), (X, top, z1), (X, bot, z1)]; n = (1, 0, 0)
        elif side == 'N':
            Z = at - rm.z; x0, x1 = a0 - rm.x, a1 - rm.x
            v = [(x0, bot, Z), (x0, top, Z), (x1, top, Z), (x1, bot, Z)]; n = (0, 0, -1)
        else:
            Z = at - rm.z - 1; x0, x1 = a0 - rm.x, a1 - rm.x
            v = [(x0, top, Z), (x0, bot, Z), (x1, bot, Z), (x1, top, Z)]; n = (0, 0, 1)
        rm.portals.append(dict(room=to, normal=n, verts=v))

    # ------------------------------------------------------------ TRG
    def hd_rooms(self, layer_of, tree_proto, foliage_params):
        """-> {room index: [(type, params, VDT verts, local indices)]}, room order as self.rooms"""
        L = {k: layer_of(v) for k, v in TEX.items()}
        out = {}
        for r in self.rooms:
            if r['key'] in COAST:
                import coastland
                out[r['index']] = coastland.hd(self, r, layer_of, tree_proto, foliage_params)
                continue
            m = Mesh(r['x0'], r['z0'])
            sx0, sx1, sz0, sz1 = r['rect']
            for sx in range(sx0, sx1):
                for sz in range(sz0, sz1):
                    k = self.K[(sx, sz)]
                    if k == 'church':
                        continue
                    if k == 'hedge':
                        self.hedge(m, L['hedge'], sx, sz)
                    elif k == 'cwall':
                        self.hedge(m, L['stone'], sx, sz, kind='cwall', height=CWALL_H, ch=72, T=1280)
                    else:
                        kk = 'grass' if k == 'grave' else k
                        ground_patch(m, L[kk], sx * S, sz * S, (sx + 1) * S, (sz + 1) * S, 2048 if kk == 'grass' else 1024)
            # scenery ground outside the boundary (only the rooms on the edge, as far as their coordinates go)
            for sx, sz in self.scenery_cells(r):
                ground_patch(m, L['grass'], sx * S, sz * S, (sx + 1) * S, (sz + 1) * S, 2048)
            if r['key'] in ('WS', 'WN'):
                self.estate_wall(m, L, sz0, sz1)
            if r['key'] == 'CY':
                self.church_hd(m, layer_of)
            for (x, z, s, a), ri in zip(self.trees, self.tree_room):
                if ri == r['index']:
                    self.tree(m, tree_proto, foliage_params, x, z, s, a)
            out[r['index']] = m.arrays(self.can)
        return out

    def scenery_cells(self, r):
        """the ground cells outside the walkable rooms that room r draws (see __init__)"""
        return [c for c, ri in self.scen.items() if ri == r['index']]

    def hedge(self, m, layer, sx, sz, kind='hedge', height=HEDGE_H, ch=HEDGE_CH, T=1024):
        """a hedge cell (or a churchyard wall): sides up to height - ch, a 45 degree strip on every open side
        (mitred at the corners), the top inset on the open sides"""
        HEDGE_H = height
        x0, z0, x1, z1 = sx * S, sz * S, (sx + 1) * S, (sz + 1) * S
        C = ch
        op = {d: self.K.get((sx + dx, sz + dz)) != kind for d, (dx, dz) in
              dict(e=(1, 0), w=(-1, 0), n=(0, 1), s=(0, -1)).items()}
        ix0, ix1 = (C if op['w'] else 0), (C if op['e'] else 0)
        iz0, iz1 = (C if op['s'] else 0), (C if op['n'] else 0)
        P0 = (0.0, 0.0, 0.0, 0.0)
        xs = sorted({x0 + ix0, x1 - ix1} | {x for x in range(x0, x1, 512) if x0 + ix0 < x < x1 - ix1})
        zs = sorted({z0 + iz0, z1 - iz1} | {z for z in range(z0, z1, 512) if z0 + iz0 < z < z1 - iz1})
        for xa, xb in zip(xs[:-1], xs[1:]):                 # top
            for za, zb in zip(zs[:-1], zs[1:]):
                t0x = math.floor((xa + 1e-3) / 1024) * 1024; t0z = math.floor((za + 1e-3) / 1024) * 1024
                u = lambda x: int(round((x - t0x) / 1024 * 255)); v = lambda z: int(round((z - t0z) / 1024 * 255))
                pts = [(xa, float(Y(xa, zb)) - HEDGE_H, zb), (xb, float(Y(xb, zb)) - HEDGE_H, zb),
                       (xb, float(Y(xb, za)) - HEDGE_H, za), (xa, float(Y(xa, za)) - HEDGE_H, za)]
                m.quad(0, P0, layer, pts, [(u(xa), v(zb)), (u(xb), v(zb)), (u(xb), v(za)), (u(xa), v(za))],
                       normal=(0.0, -1.0, 0.0))
        # open sides: (key, outward (nx, nz), a = viewer's left end, b = right end, inset of a's / b's inner end)
        sides = (('e', (1, 0), (x1, z0), (x1, z1), (0, iz0), (0, -iz1)),
                 ('w', (-1, 0), (x0, z1), (x0, z0), (0, -iz1), (0, iz0)),
                 ('n', (0, 1), (x1, z1), (x0, z1), (-ix1, 0), (ix0, 0)),
                 ('s', (0, -1), (x0, z0), (x1, z0), (ix0, 0), (-ix1, 0)))
        for key, (nx, nz), a, b, ia, ib in sides:
            if not op[key]:
                continue
            wall_patch(m, layer, a, b, HEDGE_H - C, 0, np.array([nx, 0.0, nz]), T=T)
            n = np.array([nx, -1.0, nz]) / math.sqrt(2)
            ai = (a[0] - nx * C + ia[0], a[1] - nz * C + ia[1]); bi = (b[0] - nx * C + ib[0], b[1] - nz * C + ib[1])
            for t0, t1 in ((0.0, 0.5), (0.5, 1.0)):
                lerp = lambda p, q, t: (p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t)
                o0, o1 = lerp(a, b, t0), lerp(a, b, t1); i0, i1 = lerp(ai, bi, t0), lerp(ai, bi, t1)
                pts = [(i0[0], float(Y(*i0)) - HEDGE_H, i0[1]), (i1[0], float(Y(*i1)) - HEDGE_H, i1[1]),
                       (o1[0], float(Y(*o1)) - HEDGE_H + C, o1[1]), (o0[0], float(Y(*o0)) - HEDGE_H + C, o0[1])]
                m.quad(0, P0, layer, pts, [(int(t0 * 255), 0), (int(t1 * 255), 0), (int(t1 * 255), 80), (int(t0 * 255), 80)],
                       normal=n)

    def church_hd(self, m, layer_of):
        import interior
        for mat, pts, n in church_ext():
            hd, T, ot, _ = interior.mat_of(mat)
            pts, _ = interior.orient(pts, n)
            for q, uv in interior._split(pts, n, T):
                m.quad(0, (0.0, 0.0, 0.0, 0.0), layer_of(hd), q, uv, normal=n)

    def estate_wall(self, m, L, sz0, sz1):
        X = 71 * S
        for sz in range(sz0, sz1):
            a, b = (X, sz * S), (X, (sz + 1) * S)
            wall_patch(m, L['stone'], a, b, WALL_H, 1280, np.array([1.0, 0, 0]), T=1280)
            wall_patch(m, L['stone_base'], a, b, 1280, 0, np.array([1.0, 0, 0]), T=1024, anchor=279)
            for za in range(sz * S, (sz + 1) * S, 512):     # top of the wall
                zb = za + 512
                ya, yb = float(Y(X, za)) - WALL_H, float(Y(X, zb)) - WALL_H
                for xa in range(X - S, X, 512):
                    xb = xa + 512
                    u = lambda x: tile_uv(x, xa, 1024); v = lambda z: tile_uv(z, za, 1024)
                    m.quad(0, (0.0, 0.0, 0.0, 0.0), L['stone'], [(xa, yb, zb), (xb, yb, zb), (xb, ya, za), (xa, ya, za)],
                           [(u(xa), v(zb)), (u(xb), v(zb)), (u(xb), v(za)), (u(xa), v(za))], normal=(0.0, -1.0, 0.0))

    def tree(self, m, proto, foliage_params, x, z, s, a):
        g = float(Y(x, z))
        ca, sa = math.cos(a), math.sin(a)
        for rtype, params, V, I in proto:
            v = V.copy()
            p = V['p'][:, :3].astype(float)
            px = p[:, 0] * ca - p[:, 2] * sa; pz = p[:, 0] * sa + p[:, 2] * ca
            v['p'][:, 0] = np.round(px * s + x - m.ox); v['p'][:, 2] = np.round(pz * s + z - m.oz)
            v['p'][:, 1] = np.round(p[:, 1] * s + g)
            n = V['n'][:, :3].astype(float) - 127
            nx = n[:, 0] * ca - n[:, 2] * sa; nz = n[:, 0] * sa + n[:, 2] * ca
            v['n'][:, 0] = np.clip(np.round(nx + 127), 0, 254); v['n'][:, 2] = np.clip(np.round(nz + 127), 0, 254)
            assert np.abs(px * s + x - m.ox).max() < 32767 and np.abs(pz * s + z - m.oz).max() < 32767
            m.extra.append((rtype, foliage_params if rtype == 7 else params, v, I))

    def amb(self, sample):
        """per-sector ambient cubes of the new rooms (all the same: a sunny sector of the forecourt)"""
        return b''.join(sample * (r['nx'] * r['nz']) for r in self.rooms)
