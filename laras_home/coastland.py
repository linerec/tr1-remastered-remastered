"""The coast east of the churchyard: a hedged lane over a crest, a combe down to a cove beach, a clifftop headland,
the sea at golden hour (coast.py holds the sky and the light, seasky.py the endless sea inside the sky dome).

World cells, sectors of 1024 (x east, z north), half-open ranges. Walkable:
  lane      x 133..140, z 83..84   gravel between hedges (z 82, 85), from the churchyard's east gate up to the crest
  crest     x 141..142, z 67..88   where the hedges end and the view opens
  headland  x 143..170, z 67..79   clifftop meadow: a fence on its north edge above the cove (the cells z 80 are the
                                   drop into it) and on the cliff edge (x 171), a stone hedge on the south (z 66)
  combe     x 143..166, z 81..88   down to the cove beach (sand from x 157); the sea from x 168, its edge is a wall
Rooms: CWS x 132..148 z 52..75 (fields, a copse), CWN x 133..148 z 76..95 (lane, crest), CE x 149..178 z 66..95
(headland, combe, beach and the near sea). A room's mesh reaches 32 blocks from its corner, so CE draws the sea out
to x 179 and the coast south to z 34. Beyond, sea rooms (FAR: walls only, nobody walks there) carry the seabed and the
water on: SE1..SE4 x 179..208 from z 16 to z 125 and SN x 149..178 z 96..125, about 40 blocks out from the beach,
where the haze has long had them; past that is the sky dome's endless sea.
South of the headland the mountain (mountain.py): rooms MN x 149..178 z 47..65 and MS x 149..178 z 22..46 draw the
track, the peak, the gateway and the sea east and south of them (to z 16).

Heights: one corner grid G in clicks (y down). The walkable regions are separable fields (every TR1 sector is one
plane); everything else is relaxed between anchors (the north ridge, cliff tops, the seabed) and roughened. Cliffs
are simply cells whose corners drop 20 to 40 clicks: they are meshed as rock faces in rows, their insides pushed
about by noise.
"""
import math

import numpy as np

from trg import VDT

import mountain

S = 1024
SL = 20                                 # sea level, clicks
SLY = SL * 256
ROOMS = {'CWS': (132, 149, 52, 76), 'CWN': (133, 149, 76, 96), 'CE': (149, 179, 66, 96),
         'MN': (149, 179, 47, 66), 'MS': (149, 179, 22, 47),
         'SE1': (179, 209, 16, 46), 'SE2': (179, 209, 46, 76), 'SE3': (179, 209, 76, 106), 'SE4': (179, 209, 106, 126),
         'SN': (149, 179, 96, 126)}
FAR = ('SE1', 'SE2', 'SE3', 'SE4', 'SN')     # the far sea: seabed and water only, coarser (a quad a cell)
# cells outside its rectangle that a room draws (the country's own scenery reaches x 135, z 98)
# (from x 134: the country's rooms reach x 133 at most (int16 room coordinates from x 103), so cells 134 and 135 were
# drawn by nobody, a gap where the sky showed under the Great Wall's spur)
EXTRA = {'CWS': [(134, 149, 34, 52)], 'CWN': [(136, 149, 96, 106)], 'CE': [],
         'MN': [], 'MS': [(134, 149, 16, 34), (149, 179, 16, 22), (134, 149, 34, 52)],   # MS: the west flank too, seen from the forecourt
         **{k: [] for k in FAR}}
# the mountain's west foot (Field): level with the country at x 134, then a cliff up to the massif at most this many
# clicks a sector (about 75 degrees), its line wandering by noise. The massif's corners met the country's flat grass
# at x 133/134 sixty clicks apart, one country cell stretched its grass up the whole height.
FOOT_SLOPE = 15.0
FOOT_REACH = 9                              # sectors east of x 133 (past them the massif is as it was)
FOOT_Z = (14, 56)                           # corner rows z it shapes (the massif's flank)
GX0, GX1, GZ0, GZ1 = 100, 211, 14, 132      # the corner grid: x GX0..GX1-1, z GZ0..GZ1-1
JOFF = GZ0 - 28                             # noise is indexed as when the grid began at z 28
WALK = ('gravel', 'grass', 'sand', 'mpath')

# ---------------------------------------------------------------- profiles (corner index -> clicks)
L_LANE = {133: -6, 134: -6, 135: -7, 136: -7, 137: -7, 138: -8, 139: -8, 140: -8, 141: -8}
Q = {66: -3, 67: -3, 68: -3, 69: -3, 70: -3, 71: -2, 72: -2, 73: -2, 74: -1, 75: -1, 76: -1, 77: 0, 78: 0, 79: 0,
     80: 0, 81: 0, 82: 0, 83: 0, 84: 0, 85: 0, 86: 0, 87: 0, 88: -1, 89: -2}
W = {141: -8, 142: -8, 143: -8, 144: -8, 145: -9, 146: -9, 147: -9, 148: -10, 149: -10, 150: -10, 151: -11,
     152: -11, 153: -11, 154: -11, 155: -12}
W.update({x: -12 for x in range(156, 172)})
V = {143: -8, 144: -6, 145: -4, 146: -2, 147: 0, 148: 2, 149: 4, 150: 6, 151: 8, 152: 9, 153: 10, 154: 11, 155: 12,
     156: 13, 157: 14, 158: 15, 159: 15, 160: 16, 161: 16, 162: 17, 163: 17, 164: 18, 165: 18, 166: 18, 167: 19}
V.update({168: 20, 169: 21, 170: 22})       # the shallows: walkable to knee depth (the sea is at 20)
Q.update({90: -2, 91: -3, 92: -3})          # the combe, 3 cells wider to the north


SEA_NOISE = 0.6                             # clicks of roughness on the seabed (none at the shallows' edge)


def seabed(db, dc, edge):
    """seabed height (clicks) db sectors from the nearest beach corner (height `edge`), dc from other land: the
    shallows' slope (a click a sector) carried on and easing off, so the floor stays in view to the far edge instead
    of falling away behind a bar; under the cliffs a shelf from 4 clicks down"""
    d_beach = 2.0 + 17.0 * (1.0 - math.exp(-db / 15.0)) + (edge - SL - 2.0) * math.exp(-db / 4.0)
    d_cliff = 4.0 + 15.0 * (1.0 - math.exp(-dc / 10.0))
    return SL + min(d_beach, d_cliff)


def coast_x(cz):
    """the cliff-top line of the south coast (corner x), south of the headland"""
    if cz >= 66:
        return 171
    w = 2.2 * math.sin(cz * 0.37 + 0.8) + 1.4 * math.sin(cz * 0.11 + 2.0)
    return int(round(171 + w))


def ridge(cx):
    """the low ridge north of the combe, falling toward the sea"""
    return float(np.interp(cx, [133, 137, 142, 148, 155, 165, 175], [-7, -9, -11, -10, -7, -3, 0]))


# ---------------------------------------------------------------- noise
def _hash(ix, iz, seed):
    h = (np.asarray(ix, np.int64) * 374761393 + np.asarray(iz, np.int64) * 668265263 + seed * 1442695) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFFFF) / float(0xFFFFFF)


def vnoise(x, z, seed=0):
    """value noise in 0..1, smooth, unit cells"""
    x = np.asarray(x, float); z = np.asarray(z, float)
    ix, iz = np.floor(x), np.floor(z)
    fx, fz = x - ix, z - iz
    ux, uz = fx * fx * (3 - 2 * fx), fz * fz * (3 - 2 * fz)
    ix = ix.astype(np.int64); iz = iz.astype(np.int64)
    a, b = _hash(ix, iz, seed), _hash(ix + 1, iz, seed)
    c, d = _hash(ix, iz + 1, seed), _hash(ix + 1, iz + 1, seed)
    return (a * (1 - ux) + b * ux) * (1 - uz) + (c * (1 - ux) + d * ux) * uz


def fbm(x, z, seed=0, oct=4):
    s, amp, tot = 0.0, 1.0, 0.0
    for o in range(oct):
        s = s + amp * (vnoise(x * 2 ** o, z * 2 ** o, seed + 17 * o) - 0.5)
        tot += amp; amp *= 0.5
    return s / tot * 2                                   # about -1..1


# ---------------------------------------------------------------- layout
def kinds():
    """cell kinds of the coast rooms' rectangles"""
    K = {}
    for key, (x0, x1, z0, z1) in ROOMS.items():
        for sx in range(x0, x1):
            for sz in range(z0, z1):
                K[(sx, sz)] = 'scen'
    for sx in range(133, 141):                          # the lane and its hedges
        K[(sx, 83)] = K[(sx, 84)] = 'gravel'
        K[(sx, 82)] = K[(sx, 85)] = 'hedge'
    for sz in list(range(66, 83)) + list(range(85, 93)):  # the crest's west hedge
        K[(140, sz)] = 'hedge'
    for sx in range(141, 143):                          # the crest
        for sz in range(67, 92):
            K[(sx, sz)] = 'grass'
    for sx in range(143, 171):                          # the headland
        for sz in range(67, 80):
            K[(sx, sz)] = 'grass'
    for sx in range(141, 171):                          # its stone hedge
        K[(sx, 66)] = 'cwall'
    for sx in range(143, 170):                          # the combe, the beach and the shallows
        for sz in range(81, 92):
            K[(sx, sz)] = 'sand' if sx >= 157 else 'grass'
    for sx in range(141, 157):                          # the combe's north hedge
        K[(sx, 92)] = 'hedge'
    mountain.kinds(K)
    return K


def layout(Kmap):
    """coast cells into the country layout, the churchyard's east gate"""
    Kmap[(132, 83)] = Kmap[(132, 84)] = 'gravel'
    Kmap.update(kinds())


# ---------------------------------------------------------------- heights
class Field:
    def __init__(self, base):
        """base(cx, cz) -> clicks: the country's field (used as is for x <= 133)"""
        nx, nz = GX1 - GX0, GZ1 - GZ0
        G = np.zeros((nx, nz))
        fix = np.zeros((nx, nz), bool)
        for i in range(nx):
            for j in range(nz):
                G[i, j] = base(GX0 + i, GZ0 + j)
        fix[:134 - GX0, :] = True                       # x <= 133: the country's own
        self.walk_c = set()

        def put(cx, cz, v, walk=False):
            G[cx - GX0, cz - GZ0] = v; fix[cx - GX0, cz - GZ0] = True
            if walk:
                self.walk_c.add((cx, cz))
        K = kinds()
        self.K = K
        # walkable regions (exact)
        for cx in range(133, 142):
            for cz in range(83, 86):
                put(cx, cz, L_LANE[cx] + Q[cz], True)
        for cx in range(141, 172):
            for cz in range(67, 81):
                put(cx, cz, W[cx] + Q[cz], True)
        for cx in range(141, 144):
            for cz in range(67, 93):
                put(cx, cz, W[cx] + Q[cz], True)
        for cx in range(143, 171):
            for cz in range(81, 93):
                put(cx, cz, V[cx] + Q[cz], True)
        mountain.anchors(put, W, fbm)
        # the west foot (FOOT_SLOPE): x 134 level with the country, the cliff above it no steeper than the slope
        for i in range(134 - GX0, 134 - GX0 + FOOT_REACH):
            d = GX0 + i - 133
            for j in range(FOOT_Z[0] - GZ0, FOOT_Z[1] - GZ0):
                if (GX0 + i, GZ0 + j) in self.walk_c:
                    continue
                g0 = G[133 - GX0, j]
                if d == 1:
                    G[i, j] = g0 - 2; fix[i, j] = True
                    continue
                t = max(d - 1 + 0.8 * fbm(j * 0.33, 1.7, 91), 0.5)
                cap = g0 - 2 - FOOT_SLOPE * t
                if fix[i, j] and G[i, j] < cap:
                    G[i, j] = cap
        # land / sea (corners)
        land = np.zeros((nx, nz), bool)
        for i in range(nx):
            cx = GX0 + i
            for j in range(nz):
                cz = GZ0 + j
                if cz < 18:
                    land[i, j] = cx <= 138                     # the sea south of the mountain
                elif cz >= 96:
                    land[i, j] = cx <= 148                     # the coast turns north
                elif cz >= 93:
                    land[i, j] = cx <= 175                     # the promontory north of the cove
                elif cz >= 81:
                    land[i, j] = cx <= 167
                else:
                    land[i, j] = cx <= coast_x(cz)
        self.land = land
        # the seabed: shelving gently on from the shallows' edge (no bar past it), deeper under the cliffs, far out a
        # wide floor that keeps going to the far sea rooms' edge (FAR), where the haze has it
        beach = np.zeros_like(land)
        beach[157 - GX0:171 - GX0, 81 - GZ0:93 - GZ0] = True
        li = np.argwhere(land & ~beach); bi = np.argwhere(beach)
        bh = np.array([G[i, j] for i, j in bi])                # the beach corners' heights (the shallows' edge: 19..22)
        for i, j in np.argwhere(~land):
            if (GX0 + i, GZ0 + j) in self.walk_c:
                continue                                       # the shallows keep their walkable heights
            dc = np.sqrt(((li - (i, j)) ** 2).sum(1)).min()
            dbs = np.sqrt(((bi - (i, j)) ** 2).sum(1)); k = int(dbs.argmin()); db = float(dbs[k])
            G[i, j] = seabed(db, dc, float(bh[k])) + SEA_NOISE * min(max((db - 0.5) / 4.0, 0.0), 1.0) * \
                fbm(i * 0.4, (j + JOFF) * 0.4, 5)
            fix[i, j] = True
        self.dist_c = None
        # the north ridge and the promontory
        for cx in range(134, 176):
            for cz in range(94, 98):
                if land[cx - GX0, cz - GZ0] and not fix[cx - GX0, cz - GZ0]:
                    put(cx, cz, ridge(cx) + 1.2 * fbm(cx * 0.3, cz * 0.3, 9) + 0.5 * (cz - 92))
        # (the south downs are the mountain now: mountain.anchors)
        # the fields of CWS / CWN west of the crest, a little above the lane (a sunken lane)
        for cx in range(134, 140):
            for cz in (82, 86):
                put(cx, cz, L_LANE[cx] - 2)
        # relax the rest (harmonic between the anchors), then roughen it
        free = ~fix
        for _ in range(2500):
            P = np.pad(G, 1, mode='edge')
            avg = (P[:-2, 1:-1] + P[2:, 1:-1] + P[1:-1, :-2] + P[1:-1, 2:]) / 4
            G = np.where(free, avg, G)
        ii, jj = np.meshgrid(np.arange(nx), np.arange(nz), indexing='ij')
        G = np.where(free, G + 1.3 * fbm(ii * 0.35, (jj + JOFF) * 0.35, 11), G)
        # the mountain is rougher the higher it gets
        hi = np.clip((-G - 25) / 30, 0, 1)
        G = np.where(free, G + 3.2 * hi * fbm(ii * 0.55, (jj + JOFF) * 0.55, 13), G)
        # nothing loose may poke out of the sea in the combe's mouth or under the walkable corners
        self.G = G
        self.fix = fix
        for (cx, cz) in self.walk_c:
            assert float(G[cx - GX0, cz - GZ0]).is_integer()
        # walkable cells must be planes
        for (sx, sz), k in K.items():
            if k in WALK:
                a, b = self.h(sx, sz), self.h(sx + 1, sz)
                c, d = self.h(sx, sz + 1), self.h(sx + 1, sz + 1)
                assert a + d == b + c, ((sx, sz), a, b, c, d)
                assert max(abs(b - a), abs(c - a)) <= 2, ((sx, sz), a, b, c, d)
        # smoothed gradient for normals and rock displacement
        Gs = G.copy()
        for _ in range(3):
            P = np.pad(Gs, 1, mode='edge')
            Gs = (P[:-2, 1:-1] + P[2:, 1:-1] + P[1:-1, :-2] + P[1:-1, 2:] + 4 * P[1:-1, 1:-1]) / 8
        self.Gs = Gs
        # distance (sectors) from every corner to the shore (sea corners next to land / the waterline)
        wet = G * 256 > SLY
        shore = np.argwhere(~wet)
        dist = np.zeros_like(G)
        for i, j in np.argwhere(wet):
            dist[i, j] = np.sqrt(((shore - (i, j)) ** 2).sum(1)).min()
        self.dist = dist

    def h(self, cx, cz):
        """corner height, clicks (int where walkable)"""
        v = float(self.G[cx - GX0, cz - GZ0])
        return int(v) if v.is_integer() else v

    def covers(self, cx, cz):
        return 134 <= cx < GX1 and GZ0 <= cz < GZ1

    def _bil(self, A, x, z):
        fx = np.asarray(x, float) / S - GX0; fz = np.asarray(z, float) / S - GZ0
        fx = np.clip(fx, 0, A.shape[0] - 1.001); fz = np.clip(fz, 0, A.shape[1] - 1.001)
        i = np.floor(fx).astype(int); j = np.floor(fz).astype(int)
        u, v = fx - i, fz - j
        return ((A[i, j] * (1 - u) + A[i + 1, j] * u) * (1 - v) + (A[i, j + 1] * (1 - u) + A[i + 1, j + 1] * u) * v)

    def Y(self, x, z):
        return 256.0 * self._bil(self.G, x, z)

    def normal(self, x, z, e=384.0):
        gx = (256 * self._bil(self.Gs, np.asarray(x) + e, z) - 256 * self._bil(self.Gs, np.asarray(x) - e, z)) / (2 * e)
        gz = (256 * self._bil(self.Gs, x, np.asarray(z) + e) - 256 * self._bil(self.Gs, x, np.asarray(z) - e)) / (2 * e)
        n = np.stack([gx, -np.ones_like(gx), gz], -1)
        return n / np.linalg.norm(n, axis=-1, keepdims=True)

    def shore_dist(self, x, z):
        return self._bil(self.dist, x, z)


F = None                                # the field, made by country.layout() through setup()


def setup(base):
    global F
    if F is None:
        F = Field(base)
    return F


# ---------------------------------------------------------------- rooms
def room_extent(key):
    """yt, yb of a coast room (everything it draws)"""
    x0, x1, z0, z1 = ROOMS[key]
    hs = []
    for a0, a1, b0, b1 in [(x0, x1, z0, z1)] + EXTRA[key]:
        hs.append(F.G[a0 - GX0:a1 + 1 - GX0, b0 - GZ0:b1 + 1 - GZ0])
    lo = min(float(h.min()) for h in hs); hi = max(float(h.max()) for h in hs)
    yt = max(int((lo * 256 - 10240) // 256 * 256), -126 * 256)     # 16-bit portals; -127 clicks is NO_HEIGHT
    yb = int(math.ceil((max(hi, SL + 2) * 256 + 512) / 256) * 256)
    return yt, yb


def draw_cells(key):
    x0, x1, z0, z1 = ROOMS[key]
    cells = [(sx, sz) for sx in range(x0, x1) for sz in range(z0, z1)]
    for a0, a1, b0, b1 in EXTRA[key]:
        cells += [(sx, sz) for sx in range(a0, a1) for sz in range(b0, b1)]
    return cells


def trees(rng):
    """(x, z, scale, angle) of the coast's trees: along the lane, a copse in CWS, a thorn on the headland"""
    T = []
    for x, z, s in ((134.6, 81.3, 1.7), (137.4, 81.0, 1.9), (139.3, 81.4, 1.6), (135.8, 86.7, 1.8),
                    (138.6, 86.9, 2.0), (157.2, 71.2, 1.25), (144.5, 76.2, 1.5), (145.5, 69.0, 1.6)):
        T.append((x * S, z * S, s, rng.uniform(0, 2 * math.pi)))
    for cx, cz in ((134.5, 70.5), (137.0, 67.5), (134.0, 63.5), (137.5, 59.5), (134.5, 56.0), (138.5, 76.5),
                   (136.0, 74.0), (140.5, 62.0), (143.5, 58.5), (139.0, 54.5), (146.0, 61.5)):
        T.append((cx * S + rng.uniform(-300, 300), cz * S + rng.uniform(-300, 300), rng.uniform(1.6, 2.3),
                  rng.uniform(0, 2 * math.pi)))
    return T


# ---------------------------------------------------------------- lighting (golden hour, the sun low in the east)
import coast  # noqa: E402
import greatwall  # noqa: E402

SUN_TRUE = np.array(coast.SUN_DIR, float)
_az = math.radians(coast.SUN_AZ); _el = math.radians(30.0)
SUN_KEY = np.array([math.cos(_el) * math.sin(_az), -math.sin(_el), math.cos(_el) * math.cos(_az)])
SUN_C = np.array([214, 206, 193], float)       # white: the gold goes by the hour (src/home_tone.h); it was 255 196 128, whitelight.pale
AMB_C = np.array([92, 98, 112], float)


def shadow(P):
    """0 (in shadow) .. 1: the height field toward the real sun"""
    d = SUN_TRUE / np.linalg.norm(SUN_TRUE[[0, 2]])                 # per unit of horizontal travel
    occ = np.zeros(len(P))
    for t in np.arange(256, 20 * S, 256):
        x = P[:, 0] + d[0] * t; z = P[:, 2] + d[2] * t
        ry = P[:, 1] + d[1] * t
        inside = (x < (GX1 - 1) * S) & (z > GZ0 * S) & (z < (GZ1 - 1) * S)
        gy = F.Y(x, z)
        occ = np.maximum(occ, np.where(inside, ry - gy, 0))           # ground above the ray (y down)
    return np.clip(1 - (occ - 40) / 300, 0, 1)


# ---------------------------------------------------------------- the sea's own colour
# Deeper than knee depth the floor shows less and less, and what one sees is the sea itself: the light it gives back
# at that angle. The sky dome paints that sea all round (coast.SKY); the seabed's colour under deep water is the
# dome's sea seen from the beach (SEA_EYE) along the same line, its sun path left out (the near water has glints of its
# own), so the floor runs on into the painted sea instead of ending against it. As vertex colour: the engine shows
# texture * colour * 2, both linear, so the colour is the target over the sand's mean (SAND_LIN) and that factor.
SEA_EYE = np.array([166.0 * S, SLY - 1500.0, 86.5 * S])
SAND_LIN = np.array([0.4354, 0.3091, 0.1867])           # TR3 232.DDS (coast.TEXSRC['sand']), mean linear albedo
SEA_GAIN = 1.0                                          # (the measured screen colour over the painted one)
_SEA_TAB = None


def sea_table():
    """(az grid, el grid, rgb 0..1): the dome's sea (and the land haze where the panorama has land) by azimuth and
    elevation below the horizon, its sun path taken out (a low percentile over 24 degrees of azimuth), smoothed"""
    global _SEA_TAB
    if _SEA_TAB is None:
        from PIL import Image
        import farrange
        import skybake
        im = Image.open(coast.SKY).convert('RGB')
        im = im.resize((2048, 1024), Image.BOX)
        img = np.asarray(im, np.float32) / 255.0
        farrange.FOG_SRGB = tuple(float(c) ** (1 / 2.2) for c in coast.FOG_RGB)
        sample = farrange.wrap(skybake.equirect_sampler(img, coast.SKY_AZ0, coast.SKY_TOP, coast.SKY_BOT), coast.SUN_AZ)
        azs = np.arange(0.0, 360.0, 1.0); els = np.arange(-60.0, 0.01, 0.5)
        A, E = np.meshgrid(azs, els, indexing='ij')
        acc = []
        for da in np.arange(-12.0, 12.01, 2.0):
            a, e = np.radians(A.ravel() + da), np.radians(E.ravel())
            d = np.stack([np.cos(e) * np.sin(a), -np.sin(e), np.cos(e) * np.cos(a)], 1)
            acc.append(sample(d).reshape(len(azs), len(els), 3))
        acc = np.stack(acc, 0)
        lum = acc @ np.array([0.3, 0.5, 0.2])
        order = np.argsort(lum, 0)
        pick = np.take_along_axis(acc, order[3:4, :, :, None].repeat(3, -1), 0)[0]     # 4th darkest of 13
        for _ in range(3):                                                           # a little smoothing
            P = np.pad(pick, ((1, 1), (1, 1), (0, 0)), mode='wrap')
            P[:, 0] = P[:, 1]; P[:, -1] = P[:, -2]
            pick = (P[:-2, 1:-1] + P[2:, 1:-1] + P[1:-1, :-2] + P[1:-1, 2:] + 4 * P[1:-1, 1:-1]) / 8
        _SEA_TAB = (azs, els, pick)
    return _SEA_TAB


def sea_colour(P):
    """vertex colour (0..255, the ambient channel) that shows the dome's sea at points P (on or under the water)"""
    azs, els, tab = sea_table()
    d = np.stack([P[:, 0] - SEA_EYE[0], np.full(len(P), SLY - SEA_EYE[1]), P[:, 2] - SEA_EYE[2]], 1)
    az = np.mod(np.degrees(np.arctan2(d[:, 0], d[:, 2])), 360.0)
    el = -np.degrees(np.arctan2(d[:, 1], np.hypot(d[:, 0], d[:, 2])))
    fa = az / 1.0; fe = np.clip((el - els[0]) / 0.5, 0, len(els) - 1.001)
    i0 = np.floor(fa).astype(int) % len(azs); i1 = (i0 + 1) % len(azs); ta = (fa - np.floor(fa))[:, None]
    j0 = np.floor(fe).astype(int); j1 = np.minimum(j0 + 1, len(els) - 1); te = (fe - j0)[:, None]
    rgb = (tab[i0, j0] * (1 - ta) + tab[i1, j0] * ta) * (1 - te) + (tab[i0, j1] * (1 - ta) + tab[i1, j1] * ta) * te
    lin = np.clip(rgb, 0, 1) ** 2.2 / SEA_GAIN
    return 255.0 * np.clip(lin / (2.0 * SAND_LIN[None, :]), 0, 1) ** (1 / 2.2)


def light(P, N, under=None):
    f = np.clip(N @ SUN_KEY, 0, 1)
    sh = shadow(P)
    l = SUN_C[None, :] * (f * sh)[:, None]
    up = np.clip(-N[:, 1], 0, 1)
    c = AMB_C[None, :] * (0.62 + 0.38 * up)[:, None]
    depth = np.clip(P[:, 1] - SLY, 0, None)                           # under water: the floor fades into the sea
    k = np.exp(-depth / 650.0)[:, None]
    wet = depth > 0
    deep = np.zeros_like(c)
    if wet.any():
        deep[wet] = sea_colour(P[wet])
    l = l * k
    c = c * k + deep * (1 - k)
    # broad light / dark drifts (so no texture repeat lines up) and the wet band along the waterline
    var = 1.0 + 0.11 * fbm(P[:, 0] / 3100.0, P[:, 2] / 3100.0, 91) + 0.05 * fbm(P[:, 0] / 1100.0, P[:, 2] / 1100.0, 93)
    t = np.clip((P[:, 1] - (SLY - 460)) / 420.0, 0, 1)
    f = (var * (1 - 0.3 * t * t * (3 - 2 * t)))[:, None]
    return np.clip(l * f, 0, 255), np.clip(c * f, 0, 255)


# ---------------------------------------------------------------- mesh building
class Tris:
    """triangles of one room: per (type, params) lists of vertex rows"""

    def __init__(self, ox, oz):
        self.ox, self.oz = ox, oz
        self.lit = {}                   # (type, params) -> [P, N, layer, uv]
        self.fixed = {}                 # (type, params) -> [P, N, layer, uv, l, c, w]

    def tri(self, P, N, layer, uv, key=(0, (0.0, 0.0, 0.0, 0.0)), l=None, c=None, w=0):
        """P (3,3) world, N (3,3) or (3,), uv (3,2) 0..255; wound so that the engine sees the side N points to"""
        P = np.asarray(P, float); N = np.broadcast_to(np.asarray(N, float), (3, 3))
        fn = np.cross(P[1] - P[0], P[2] - P[0])
        if np.dot(fn, N.mean(0)) > 0:                                 # the HD winding sign is -1
            P = P[[0, 2, 1]]; N = N[[0, 2, 1]]; uv = np.asarray(uv)[[0, 2, 1]]
        if np.linalg.norm(fn) < 1.0:
            return
        if l is None:
            lst = self.lit.setdefault(key, [])
            for k in range(3):
                lst.append((P[k], N[k], layer, uv[k]))
        else:
            lst = self.fixed.setdefault(key, [])
            l = np.broadcast_to(np.asarray(l, float), (3, 3)); c = np.broadcast_to(np.asarray(c, float), (3, 3))
            w = np.broadcast_to(np.asarray(w, float), (3,))
            for k in range(3):
                lst.append((P[k], N[k], layer, uv[k], l[k], c[k], w[k]))

    def quad(self, P, N, layer, uv, **kw):
        for ix in ((0, 1, 2), (0, 2, 3)):
            k2 = dict(kw)
            for a in ('l', 'c'):
                if a in kw and kw[a] is not None and np.ndim(kw[a]) == 2:
                    k2[a] = np.asarray(kw[a])[list(ix)]
            if 'w' in kw and np.ndim(kw['w']) == 1:
                k2['w'] = np.asarray(kw['w'])[list(ix)]
            self.tri([P[i] for i in ix], [N[i] for i in ix] if np.ndim(N) == 2 else N, layer, [uv[i] for i in ix], **k2)

    def arrays(self):
        out = []
        for (rtype, params), lst in self.lit.items():
            P = np.array([e[0] for e in lst]); N = np.array([e[1] for e in lst])
            l, c = light(P, N)
            out.append(self._v(rtype, params, P, N, [e[2] for e in lst], [e[3] for e in lst], l, c, np.zeros(len(P))))
        for (rtype, params), lst in self.fixed.items():
            P = np.array([e[0] for e in lst]); N = np.array([e[1] for e in lst])
            out.append(self._v(rtype, params, P, N, [e[2] for e in lst], [e[3] for e in lst],
                               np.array([e[4] for e in lst]), np.array([e[5] for e in lst]),
                               np.array([e[6] for e in lst])))
        return out

    def _v(self, rtype, params, P, N, layers, uvs, l, c, w):
        v = np.zeros(len(P), VDT)
        dx, dz = P[:, 0] - self.ox, P[:, 2] - self.oz
        assert np.abs(dx).max() < 32767 and np.abs(dz).max() < 32767, (np.abs(dx).max(), np.abs(dz).max())
        v['p'][:, 0] = np.round(dx); v['p'][:, 1] = np.round(P[:, 1]); v['p'][:, 2] = np.round(dz)
        v['p'][:, 3] = np.round(np.clip(w, 0, 1) * 32767)
        v['n'][:, :3] = np.clip(np.round(N * 127 + 127), 0, 254).astype(np.uint8)
        v['n'][:, 3] = layers
        v['l'][:, :3] = np.clip(np.round(l), 0, 255).astype(np.uint8)
        v['c'][:, :3] = np.clip(np.round(c), 0, 255).astype(np.uint8)
        uv = np.clip(np.round(np.array(uvs, float)), 0, 255).astype(np.uint8)
        v['l'][:, 3] = uv[:, 0]; v['c'][:, 3] = uv[:, 1]
        return (rtype, tuple(float(p) for p in params), v, np.arange(len(v), dtype=np.uint32))


def tuv(a, a0, T):
    """0..255 coordinate of a in the texture tile (size T) that holds a0"""
    t0 = math.floor((a0 + 1e-3) / T) * T
    return (a - t0) / T * 255.0


STEEP = 7                               # clicks across a cell that make it a rock face


class Mesher:
    def __init__(self, L):
        """L: material -> (layer, T)"""
        self.L = L

    def steep(self, cx, cz):
        if not (GX0 <= cx < GX1 - 1 and GZ0 <= cz < GZ1 - 1):
            return False
        c = F.G[cx - GX0:cx - GX0 + 2, cz - GZ0:cz - GZ0 + 2]
        return float(c.max() - c.min()) > STEEP

    def material(self, x, z, y, ny, cell_kind, cx, cz):
        snowy = mountain.snowy(x, z, y, fbm)
        if cell_kind == 'mpath':
            return mountain.snow_mat(x, z) if snowy else 'gravel'
        if cell_kind == 'gravel':
            return 'gravel'
        if cell_kind == 'sand':
            return 'sand'
        if cell_kind == 'grass':
            return 'grass'
        if y > SLY - 300:
            return 'sand'
        if ny > (-0.6 if snowy else -0.72):              # steeper than ~44 degrees (~53 under snow)
            if snowy:
                return 'srock' if (cx + cz) % 3 else 'srock2'
            return 'rock' if (cx + cz) % 3 else 'rock2'
        if snowy:
            return 'snow'
        if 156 * S <= x <= 171 * S and 79.5 * S <= z <= 93 * S and y > (SL - 9) * 256:
            return 'sand'
        return 'grass'

    # ------------------------------------------------------------ gentle cells: 256 grid, bilinear
    def gentle(self, T, cx, cz, kind, n=4):
        xs = cx * S + np.arange(n + 1) * (S / n); zs = cz * S + np.arange(n + 1) * (S / n)
        X, Z = np.meshgrid(xs, zs, indexing='ij')
        Yv = F.Y(X, Z)
        Nn = F.normal(X, Z, e=640.0)
        for i in range(n):
            for j in range(n):
                idx = [(i, j + 1), (i + 1, j + 1), (i + 1, j), (i, j)]
                P = [(X[a, b], Yv[a, b], Z[a, b]) for a, b in idx]
                N = [Nn[a, b] for a, b in idx]
                xm, zm = X[i, j] + S / (2 * n), Z[i, j] + S / (2 * n)
                ym = float(np.mean([p[1] for p in P]))
                ny = float(np.mean([q[1] for q in N]))
                mat = self.material(xm, zm, ym, ny, kind, cx, cz)
                layer, Tm = self.L[mat]
                uv = [(tuv(p[0], X[i, j], Tm), tuv(-p[2], -Z[i, j + 1], Tm)) for p in P]
                T.quad(P, N, layer, uv)

    # ------------------------------------------------------------ steep cells: rows at y levels, rock
    def rock_face(self, T, cx, cz):
        a, b = F.h(cx, cz) * 256.0, F.h(cx + 1, cz) * 256.0
        c, d = F.h(cx, cz + 1) * 256.0, F.h(cx + 1, cz + 1) * 256.0
        gx = (b - a + d - c) / 2; gz = (c - a + d - b) / 2
        along_z = abs(gx) >= abs(gz)
        Tm = 2048.0
        mat = 'rock' if (cx * 7 + cz * 3) % 5 else 'rock2'
        mat = mountain.rock_mat(mat, (cx + 0.5) * S, (cz + 0.5) * S, min(a, b, c, d), fbm)
        layer = self.L[mat][0]
        steps = 4
        ss = np.arange(steps + 1) / steps

        def edge(t):
            """the cross-section line at fraction t along the strip axis: (h0, h1, point(frac across))"""
            if along_z:
                h0 = a + (c - a) * t; h1 = b + (d - b) * t
                z = (cz + t) * S
                return h0, h1, lambda f: np.array([(cx + f) * S, h0 + (h1 - h0) * f, z])
            h0 = a + (b - a) * t; h1 = c + (d - c) * t
            x = (cx + t) * S
            return h0, h1, lambda f: np.array([x, h0 + (h1 - h0) * f, (cz + f) * S])

        ymin, ymax = min(a, b, c, d), max(a, b, c, d)
        levels = sorted(set([ymin, ymax] + list(np.arange(math.ceil(ymin / 512) * 512, ymax, 512))))
        levels = np.array(levels)

        def pt(t, y):
            h0, h1, at = edge(t)
            lo, hi = min(h0, h1), max(h0, h1)
            yc = min(max(y, lo), hi)
            f = 0.0 if abs(h1 - h0) < 1e-6 else (yc - h0) / (h1 - h0)
            p = at(f)
            return p, f, yc

        # neighbours: displacement only between rock cells
        nb = {}
        for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            nb[(dx, dz)] = self.steep(cx + dx, cz + dz)

        def disp(p, t, f):
            on_t = t in (0.0, 1.0); on_f = f <= 1e-6 or f >= 1 - 1e-6
            # which cell borders the point lies on, in (dx, dz) terms
            bx = by = 0
            if along_z:
                if on_f:
                    bx = -1 if f <= 1e-6 else 1
                if on_t:
                    by = -1 if t == 0.0 else 1
            else:
                if on_t:
                    bx = -1 if t == 0.0 else 1
                if on_f:
                    by = -1 if f <= 1e-6 else 1
            if bx and by and not (nb[(bx, 0)] and nb[(0, by)] and nb[(bx, by)]):
                return p
            if bx and not nb[(bx, 0)]:
                return p
            if by and not nb[(0, by)]:
                return p
            g = np.array([F._bil(F.Gs, p[0] + 300, p[2]) - F._bil(F.Gs, p[0] - 300, p[2]), 0.0,
                          F._bil(F.Gs, p[0], p[2] + 300) - F._bil(F.Gs, p[0], p[2] - 300)])
            gl = np.hypot(g[0], g[2])
            if gl < 1e-6:
                return p
            g /= gl                                                     # toward the lower ground
            k = fbm(p[0] / 700.0 + p[2] / 700.0, p[1] / 330.0, 21) * 260 + fbm(p[0] / 230.0, p[2] / 230.0 + p[1] / 160.0, 23) * 90
            return p + g * k

        for s0, s1 in zip(ss[:-1], ss[1:]):
            for y0, y1 in zip(levels[:-1], levels[1:]):
                q = [pt(s0, y0), pt(s1, y0), pt(s1, y1), pt(s0, y1)]
                P = [disp(p, t, f) for (p, f, _), t in zip(q, (s0, s1, s1, s0))]
                if np.linalg.norm(P[1] - P[0]) + np.linalg.norm(P[2] - P[3]) < 1:
                    continue
                along = [p[2] if along_z else p[0] for p, _, _ in q]
                base = min(along)
                t0 = math.floor((y0 + 1e-3) / Tm) * Tm
                uv = [(tuv(al, base, Tm) if along_z else tuv(al, base, Tm), (lv - t0) / Tm * 255)
                      for al, lv in zip(along, (y0, y0, y1, y1))]
                n1 = np.cross(P[2] - P[0], P[1] - P[0]); n2 = np.cross(P[3] - P[0], P[2] - P[0])
                nrm = n1 + n2
                # outward: toward the lower side and up
                if np.dot(nrm, [gx, -abs(gx) - abs(gz), gz]) < 0:
                    nrm = -nrm
                nrm = nrm / (np.linalg.norm(nrm) + 1e-9)
                T.quad(P, nrm, layer, uv)

    def terrain(self, T, cells, Kc, coarse=False):
        """coarse: the far sea's floor, a quad a cell (it lies deep under the water and the haze)"""
        for cx, cz in cells:
            k = Kc.get((cx, cz), 'scen')
            if k in ('hedge', 'cwall', 'swall', 'gwall'):
                continue
            if cz == mountain.PASS_Z[1] - 1 and mountain.GATEWAY[0] <= cx < mountain.GATEWAY[1]:
                continue                                 # the gateway's carved front (mountain.gateway)
            if k == 'tunnel':
                k = 'scen'                               # the mountain over the passage
            if k not in WALK and self.steep(cx, cz):
                self.rock_face(T, cx, cz)
            else:
                self.gentle(T, cx, cz, k, n=1 if coarse else 4)


# ---------------------------------------------------------------- the sea
SEA_RECTS = {'CE': [(149, 179, 66, 96)], 'MN': [(149, 179, 47, 66)],     # where a room lays water (cells
             'MS': [(149, 179, 16, 47), (136, 149, 16, 22)],           # whose ground dips under the sea)
             **{k: [ROOMS[k]] for k in FAR}}


# gull sheets: (room, (x0, z0), (x1, z1) sectors, height of the sheet's foot above the sea, texture, u speed)
GULLS = [('CE', (171.0, 69.5), (178.5, 93.0), 1100, 'birds_a', 0.022),       # over the cove, beyond the surf
         ('CE', (173.5, 95.0), (171.5, 76.0), 250, 'birds_b', -0.03),        # low over the water
         ('CE', (178.0, 86.0), (174.0, 67.5), 3600, 'birds_b', 0.018),       # high, against the sky
         ('CE', (177.5, 92.0), (178.6, 68.0), 7400, 'birds_a', -0.016),      # far out at the headland's height
         ('CE', (150.5, 91.0), (156.5, 82.0), 9000, 'birds_b', -0.015),      # wheeling over the combe, crest height
         ('MN', (172.0, 64.5), (177.5, 49.5), 2400, 'birds_a', -0.02),       # off the foot of the mountain
         ('MN', (175.5, 48.5), (170.5, 63.0), 5200, 'birds_b', 0.025)]
GULL_COL = np.array([150, 142, 130], float)


def gulls(T, L, key):
    """gliding gulls: vertical sheets (both sides) one texture high, the texture sliding along them, faded at the
    ends; additive, the texture's alpha is the birds so far ones take the fog colour instead of a grey slab"""
    for room, (xa, za), (xb, zb), foot, tex, speed in GULLS:
        if room != key:
            continue
        lay = L[tex][0]
        L2 = math.hypot(xb - xa, zb - za) * S
        n = np.array([-(zb - za), 0.0, xb - xa]); n /= np.linalg.norm(n)
        nseg = int(round(L2 / 1024))
        y0, y1 = SLY - foot, SLY - foot - BIRD_TH
        for k in range(nseg):
            t0, t1 = k / nseg, (k + 1) / nseg
            pa = np.array([xa + (xb - xa) * t0, 0, za + (zb - za) * t0]) * S
            pb = np.array([xa + (xb - xa) * t1, 0, za + (zb - za) * t1]) * S
            ea = min(t0, 1 - t0) * L2 / 2048.0; eb = min(t1, 1 - t1) * L2 / 2048.0
            ea, eb = min(ea, 1.0), min(eb, 1.0)                                  # 2 sectors of fade at each end
            P = [np.array([pa[0], y0, pa[2]]), np.array([pb[0], y0, pb[2]]),
                 np.array([pb[0], y1, pb[2]]), np.array([pa[0], y1, pa[2]])]
            cs = np.array([GULL_COL * ea, GULL_COL * eb, GULL_COL * eb, GULL_COL * ea])
            u0 = (k * 1024 % BIRD_TW) / BIRD_TW * 255; u1 = u0 + 1024.0 / BIRD_TW * 255
            uv = [(u0, 255), (u1, 255), (u1, 0), (u0, 0)]                      # v grows downward (y down)
            for sgn in (1, -1):
                T.quad(P, n * sgn, lay, uv, key=(1, (speed, 0.0, 0.0, 0.0)), l=0, c=cs, w=0.0)


def sea(T, L, key):
    """additive water layers (record type 1) over the near sea"""
    cells = []
    for x0, x1, z0, z1 in SEA_RECTS[key]:
        for cx in range(x0, x1):
            for cz in range(z0, z1):
                g = F.G[cx - GX0:cx - GX0 + 2, cz - GZ0:cz - GZ0 + 2]
                if g.max() * 256 > SLY - 200:
                    cells.append((cx, cz))
    up = np.array([0.0, -1.0, 0.0])

    def fade(x, z):
        """1 inside, 0 at the outer edges of the far sea rooms (east x 209, north z 126, south z 16)"""
        fx = np.clip((208.6 * S - x) / (8 * S), 0, 1)
        fz = np.clip((z - 16.2 * S) / (4 * S), 0, 1) * np.clip((125.6 * S - z) / (8 * S), 0, 1)
        return fx * fz

    far = key in FAR
    SUB = 1024 if far else 512                       # the far sea: a quad a cell

    def plane(key, layer, tile, colf, wf, y=SLY, sub=None):
        sub = SUB if sub is None else sub
        for cx, cz in cells:
            for xa in np.arange(cx * S, (cx + 1) * S, sub):
                for za in np.arange(cz * S, (cz + 1) * S, sub):
                    xb, zb = xa + sub, za + sub
                    P = [(xa, y, zb), (xb, y, zb), (xb, y, za), (xa, y, za)]
                    cs = [colf(p[0], p[2]) for p in P]
                    if max(float(np.max(cc)) for cc in cs) < 0.5:
                        continue
                    uv = [(tuv(p[0], xa, tile), tuv(-p[2], -zb, tile)) for p in P]
                    w = [wf(p[0], p[2]) for p in P]
                    T.quad([np.array(p, float) for p in P], up, layer, uv, key=key, l=0, c=np.array(cs), w=np.array(w))

    def wave_w(x, z):
        return 1.0

    # 1. the water: TR3's sea textures, teal, scrolling; the surface heaves (noise displacement)
    teal = np.array([62, 104, 104], float)

    def body(gain):
        def f(x, z):
            return teal * gain * fade(x, z)
        return f
    plane((1, (0.0, -0.30, 6e-05, 100.0)), L['sea_a'][0], 2048, body(0.85), wave_w)
    plane((1, (0.0, -0.35, 6e-05, 100.0)), L['sea_b'][0], 2048, body(0.75), wave_w)
    grey = np.array([70, 70, 66], float)
    plane((1, (-0.03, -0.015, 6e-05, 100.0)), L['sea_n'][0], 2048, lambda x, z: grey * 0.6 * fade(x, z), wave_w)
    plane((1, (0.025, 0.02, 6e-05, 100.0)), L['sea_n'][0], 2048, lambda x, z: grey * 0.6 * fade(x, z), wave_w)

    # 2. churning foam where the sea meets the rocks
    def churn(x, z):
        d = F.shore_dist(x, z)
        k = np.clip(1.0 - (d - 0.15) / 1.3, 0, 1) ** 1.5
        return np.array([235, 232, 220], float) * k * fade(x, z)
    plane((1, (0.06, 0.03, 6e-05, 100.0)), L['sea_n'][0], 1024, churn, wave_w, sub=512)
    plane((1, (-0.05, 0.045, 6e-05, 100.0)), L['sea_n'][0], 1536, lambda x, z: churn(x, z) * 0.7, wave_w, sub=512)

    if key != 'CE':
        return
    # 3. breakers rolling into the cove: foam bands (TR3 surf strips) travelling west over the shallows,
    # brightest where they break, gone in deep water
    for tex, params, gain in (('surf_a', (0.0, 0.11, 6e-05, 100.0), 1.0), ('surf_b', (0.0, 0.083, 6e-05, 100.0), 0.8)):
        layer = L[tex][0]
        for cz in range(80, 93):
            for xa in range(166 * S, 174 * S, 512):
                xb = xa + 512
                za, zb = cz * S, (cz + 1) * S
                P = [np.array(p, float) for p in ((xa, SLY, zb), (xb, SLY, zb), (xb, SLY, za), (xa, SLY, za))]

                def inten(x, z):
                    t = (x / S - 167.4)                                   # sectors seaward of the waterline
                    k = np.clip(1 - abs(t - 1.2) / 3.4, 0, 1) if t > -1 else 0.0
                    edge = np.clip((z / S - 80.2) / 1.0, 0, 1) * np.clip((92.8 - z / S) / 1.0, 0, 1)
                    return np.array([255, 250, 236], float) * k * edge * gain
                cs = np.array([inten(p[0], p[2]) for p in P])
                if cs.max() < 0.5:
                    continue
                # u along the shore (z), v across it (x): one band per 2048 travelling toward -x
                uv = [(tuv(p[2], za, 1024), tuv(-p[0], -xb, 2048)) for p in P]
                T.quad(P, up, layer, uv, key=(1, params), l=0, c=cs, w=1.0)

    # 4. the low sun's path on the near water: glints toward the east
    def glit(x, z):
        k = np.clip((x / S - 166) / 6, 0, 1) * np.clip((200 - x / S) / 12, 0, 1) * np.exp(-((z / S - 84) / 9.0) ** 2) * \
            fade(x, z)
        return np.array([255, 196, 120], float) * 0.55 * k
    plane((1, (0.02, 0.04, 0.0, 0.0)), L['sparkle'][0], 384, glit, lambda x, z: 0.0, sub=512)
    plane((1, (-0.03, 0.025, 0.0, 0.0)), L['sparkle'][0], 512, lambda x, z: glit(x, z) * 0.8, lambda x, z: 0.0, sub=512)


# ---------------------------------------------------------------- sea stacks, the fence, the bench
STACKS = [(175.4, 71.6, 1.15, -4.0), (177.7, 74.3, 0.75, 5.0), (174.3, 77.6, 0.5, 13.0), (177.6, 91.8, 0.95, -1.0),
          (176.6, 64.0, 0.85, 3.0)]


def stacks(T, L, key):
    x0, x1, z0, z1 = ROOMS[key]
    for k, (sx, sz, r, top) in enumerate(STACKS):
        if not (x0 <= sx < x1 and z0 <= sz < z1):
            continue
        X, Z = sx * S, sz * S
        R = r * S
        ytop = top * 256
        ybot = (SL + 14) * 256
        nseg = max(10, int(2 * math.pi * R / 420))
        levels = list(np.arange(math.ceil(ytop / 512) * 512, ybot, 512))
        levels = [ytop] + [l for l in levels if l > ytop] + [ybot]

        def at(i, y):
            a = 2 * math.pi * i / nseg
            t = (y - ytop) / (ybot - ytop)
            rr = R * (0.78 + 0.32 * t) * (1 + 0.22 * fbm(math.cos(a) * 1.7 + k * 3, math.sin(a) * 1.7 + y / 900.0, 31))
            return np.array([X + rr * math.sin(a), y, Z + rr * math.cos(a)])
        circ = 2 * math.pi * R
        for i in range(nseg):
            for y0, y1 in zip(levels[:-1], levels[1:]):
                P = [at(i, y0), at(i + 1, y0), at(i + 1, y1), at(i, y1)]
                a0 = circ * i / nseg; a1 = circ * (i + 1) / nseg
                t0 = math.floor((y0 + 1e-3) / 2048) * 2048
                u0 = tuv(a0, a0, 2048); u1 = u0 + (a1 - a0) / 2048 * 255
                if u1 > 255:
                    u0, u1 = u0 - (u1 - 255), 255
                va, vb = (y0 - t0) / 2048 * 255, (y1 - t0) / 2048 * 255
                uv = [(u0, va), (u1, va), (u1, vb), (u0, vb)]
                n = np.cross(P[2] - P[0], P[1] - P[0]) + np.cross(P[3] - P[0], P[2] - P[0])
                c = np.array([(P[0][0] + P[1][0]) / 2 - X, 0, (P[0][2] + P[1][2]) / 2 - Z])
                if np.dot(n, c) < 0:
                    n = -n
                n = n / (np.linalg.norm(n) + 1e-9)
                T.quad(P, n, L['rock'][0], uv)
        # the top: a grassy cap
        cen = np.array([X, ytop - 60, Z])
        for i in range(nseg):
            p0, p1 = at(i, ytop), at(i + 1, ytop)
            uvs = [(tuv(p[0], X - R, 2048), tuv(-p[2], -(Z + R), 2048)) for p in (cen, p0, p1)]
            T.tri([cen, p0, p1], (0.0, -1.0, 0.0), L['grass'][0], uvs)


def fence(T, L, pts, top=720):
    """post-and-rail fence along a polyline of (x, z) on the ground"""
    lay = L['beam'][0]
    posts = []
    for (xa, za), (xb, zb) in zip(pts[:-1], pts[1:]):
        n = max(1, int(round(math.hypot(xb - xa, zb - za) / 1024)))
        for k in range(n):
            posts.append((xa + (xb - xa) * k / n, za + (zb - za) * k / n))
    posts.append(pts[-1])

    def box(x0, x1, y0, y1, z0, z1):
        for (nx, ny, nz), Q4 in (
                ((1, 0, 0), [(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)]),
                ((-1, 0, 0), [(x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)]),
                ((0, 0, 1), [(x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)]),
                ((0, 0, -1), [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)]),
                ((0, -1, 0), [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)])):
            P = [np.array(p, float) for p in Q4]
            L4 = [np.linalg.norm(P[1] - P[0]), np.linalg.norm(P[3] - P[0])]
            uv = [(0, 0), (min(255, L4[0] / 1024 * 255), 0), (min(255, L4[0] / 1024 * 255), min(255, L4[1] / 1024 * 255)),
                  (0, min(255, L4[1] / 1024 * 255))]
            T.quad(P, (nx, ny, nz), lay, uv)

    for x, z in posts:
        g = float(F.Y(x, z))
        box(x - 55, x + 55, g - top, g + 60, z - 55, z + 55)
    for (xa, za), (xb, zb) in zip(posts[:-1], posts[1:]):
        L2 = math.hypot(xb - xa, zb - za)
        ux, uz = (xb - xa) / L2, (zb - za) / L2
        for hgt in (top - 90, top * 0.45):
            ga, gb = float(F.Y(xa, za)) - hgt, float(F.Y(xb, zb)) - hgt
            # a thin rail: two long faces and the top
            ox, oz = -uz * 28, ux * 28
            for sgn in (1, -1):
                P = [np.array(p, float) for p in ((xa + sgn * ox, ga - 40, za + sgn * oz), (xb + sgn * ox, gb - 40, zb + sgn * oz),
                                                  (xb + sgn * ox, gb + 40, zb + sgn * oz), (xa + sgn * ox, ga + 40, za + sgn * oz))]
                T.quad(P, (sgn * -uz, 0, sgn * ux), lay, [(0, 0), (255, 0), (255, 20), (0, 20)])
            P = [np.array(p, float) for p in ((xa - ox, ga - 40, za - oz), (xb - ox, gb - 40, zb - oz),
                                              (xb + ox, gb - 40, zb + oz), (xa + ox, ga - 40, za + oz))]
            T.quad(P, (0, -1, 0), lay, [(0, 0), (255, 0), (255, 20), (0, 20)])


def bench(T, L, x, z):
    """a wooden bench facing east (the sea)"""
    lay = L['oak'][0]
    g = float(F.Y(x, z))

    def box(x0, x1, y0, y1, z0, z1):
        for (nx, ny, nz), Q4 in (
                ((1, 0, 0), [(x1, y0, z0), (x1, y0, z1), (x1, y1, z1), (x1, y1, z0)]),
                ((-1, 0, 0), [(x0, y0, z1), (x0, y0, z0), (x0, y1, z0), (x0, y1, z1)]),
                ((0, 0, 1), [(x1, y0, z1), (x0, y0, z1), (x0, y1, z1), (x1, y1, z1)]),
                ((0, 0, -1), [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)]),
                ((0, -1, 0), [(x0, y0, z1), (x1, y0, z1), (x1, y0, z0), (x0, y0, z0)]),
                ((0, 1, 0), [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)])):
            P = [np.array(p, float) for p in Q4]
            T.quad(P, (nx, ny, nz), lay, [(0, 0), (255, 0), (255, 64), (0, 64)])
    for dz in (-560, 560):                                    # legs
        box(x - 160, x + 160, g - 330, g + 40, z + dz - 40, z + dz + 40)
    box(x - 190, x + 170, g - 380, g - 330, z - 700, z + 700)  # seat
    for dy in (520, 700):                                      # back rails (west side: one sits facing east)
        box(x - 200, x - 160, g - dy - 70, g - dy, z - 700, z + 700)
    box(x - 210, x - 165, g - 760, g - 330, z - 640, z - 580)
    box(x - 210, x - 165, g - 760, g - 330, z + 580, z + 640)


# ---------------------------------------------------------------- HD of a coast room
LAYERS = None                           # coast texture key -> layer (set by the build)
from seasky import BIRD_TW, BIRD_TH  # noqa: E402
TEXSRC = {}                             # (coast.py lists the files)


def hd(C, r, layer_of, tree_proto, foliage_params):
    """-> [(type, params, VDT, indices)] for coast room r of the Country C"""
    import country
    Lc = LAYERS
    L = dict(grass=(layer_of(country.TEX['grass']), 2048), gravel=(layer_of(country.TEX['gravel']), 1024),
             sand=(Lc['sand'], 2048), rock=(Lc['rock'], 2048), rock2=(Lc['rock2'], 2048),
             beam=(layer_of(1128), 1024), oak=(layer_of(25), 512), stone=(layer_of(country.TEX['stone']), 1280),
             sea_a=(Lc['sea_a'], 0), sea_b=(Lc['sea_b'], 0), sea_n=(Lc['sea_n'], 0), surf_a=(Lc['surf_a'], 0),
             surf_b=(Lc['surf_b'], 0), sparkle=(Lc['sparkle'], 0))
    for k in mountain.TEXIDS:
        L[k] = (Lc[k], 2048 if k.startswith('snow') or k.startswith('srock') else 1024)
    L['snowfall'] = (Lc['snowfall'], 0)
    L['birds_a'] = (Lc['birds_a'], 0); L['birds_b'] = (Lc['birds_b'], 0)
    T = Tris(r['x0'], r['z0'])
    m = country.Mesh(r['x0'], r['z0'])
    key = r['key']
    Mesher(L).terrain(T, draw_cells(key), F.K, coarse=key in FAR)
    x0, x1, z0, z1 = ROOMS[key]
    for sx in range(x0, x1):
        for sz in range(z0, z1):
            k = F.K.get((sx, sz))
            if k == 'hedge':
                C.hedge(m, layer_of(country.TEX['hedge']), sx, sz)
            elif k == 'cwall':
                up = mountain.snowy((sx + 0.5) * S, (sz + 0.5) * S, F.Y((sx + 0.5) * S, (sz + 0.5) * S) - 900, fbm)
                C.hedge(m, L['snowstone' if up else 'stone'][0], sx, sz, kind='cwall', height=country.CWALL_H,
                        ch=72, T=1024 if up else 1280)
            elif k == 'swall':
                C.hedge(m, L['snowstone'][0], sx, sz, kind='swall', height=900, ch=110, T=1024)
    if key in SEA_RECTS:
        sea(T, L, key)
        stacks(T, L, key)
    gulls(T, L, key)
    if key == 'MS':
        mountain.gateway(T, L, light)
        mountain.snowfall(T, L, F)
    if key in greatwall.ROOMS:
        for k in greatwall.TEXSRC:
            L[k] = (Lc[k], 1024)
        greatwall.hd(T, L, key, F, fbm)
    if key == 'CE':
        fence(T, L, [(149 * S, 79.86 * S), (170.86 * S, 79.86 * S), (170.86 * S, 67.0 * S)])
        bench(T, L, 167.2 * S, 73.5 * S)
    if key == 'CWN':
        fence(T, L, [(143 * S, 79.86 * S), (149 * S, 79.86 * S)])
    for (x, z, s, a), ri in zip(C.trees, C.tree_room):
        if ri == r['index']:
            C.tree(m, tree_proto, foliage_params, x, z, s, a)
    return m.arrays(C.can) + T.arrays()


# ---------------------------------------------------------------- classic geometry
def classic(C, rm, r):
    """plain classic quads: the ground of the rectangle, hedges as boxes"""
    import country
    OT = country.OT
    verts = {}
    rm.verts, rm.quads, rm.tris = [], [], []

    def vid(x, y, z, lit=4200):
        key = (int(x), int(y), int(z))
        if key not in verts:
            verts[key] = len(rm.verts)
            rm.verts.append((int(x) - rm.x, int(y), int(z) - rm.z, lit))
        return verts[key]
    x0, x1, z0, z1 = ROOMS[r['key']]
    for sx in range(x0, x1):
        for sz in range(z0, z1):
            k = F.K[(sx, sz)]
            h = lambda cx, cz: int(round(F.h(cx, cz) * 256))
            xa, za, xb, zb = sx * S, sz * S, (sx + 1) * S, (sz + 1) * S
            if k in ('hedge', 'cwall', 'swall', 'gwall'):
                hh = {'hedge': country.HEDGE_H, 'cwall': country.CWALL_H, 'swall': 900, 'gwall': 600}[k]
                ot = OT['hedge_top'] if k == 'hedge' else OT['stone']
                ids = [vid(xa, h(sx, sz + 1) - hh, zb), vid(xb, h(sx + 1, sz + 1) - hh, zb), vid(xb, h(sx + 1, sz) - hh, za),
                       vid(xa, h(sx, sz) - hh, za)]
                rm.quads.append((*ids, ot))
                continue
            if sz == mountain.PASS_Z[1] - 1 and mountain.GATEWAY[0] <= sx < mountain.GATEWAY[1]:
                continue                                       # the gateway (mountain.classic)
            g = F.G[sx - GX0:sx - GX0 + 2, sz - GZ0:sz - GZ0 + 2]
            if g.min() * 256 > SLY + 256:
                continue                                       # under the sea
            steep = float(g.max() - g.min()) > STEEP
            ot = OT['gravel'] if k in ('gravel', 'sand', 'mpath') else (OT['stone'] if steep else OT['grass'])
            ids = [vid(xa, h(sx, sz + 1), zb), vid(xb, h(sx + 1, sz + 1), zb), vid(xb, h(sx + 1, sz), za), vid(xa, h(sx, sz), za)]
            rm.quads.append((*ids, ot))
    if r['key'] == 'MS':
        mountain.classic(lambda pts, ot: rm.quads.append((*[vid(*p, lit=2600) for p in pts], OT[ot])))
    rm.vattr = [0] * len(rm.verts); rm.vlight2 = [v[3] for v in rm.verts]
    assert len(rm.verts) <= 3900, len(rm.verts)          # engine buffer: 4096 per room


def sector_override(cell):
    """(floor, ceiling, floordata functions) for cells whose floor is not the height field (the passage)"""
    return mountain.sector(cell)
