"""run.py fit_far OLD NEW. The land outside Kingsmere and the estate, in city blocks, heights in metres.
The inner line follows HGHT and the wet cells of SURF. The level draws the rectangle south of town.
"""
import math
import struct
import sys
from pathlib import Path

import numpy as np
from numpy import sin, cos, exp, maximum as high, minimum as low
from scipy.spatial import cKDTree

M = 1024 / 434
SEA = -2560 / 434
SOUTH = -640
# RGB in sRGB, wood, normal xyz (biased), kind
VERTEX = np.dtype([('p', '<f4', 3), ('rgb', 'u1', 3), ('wood', 'u1'), ('n', 'u1', 3), ('kind', 'u1')])
SOIL, WATER, STONE, LEAF, LAMP, RED, FLARE, BEACON, STEAM, FERRY, WAKE, ROAD, CAR, BEAM, LAKE, WALL, ROOF = range(17)


def fields(path):
    # Read just the two maps.
    with path.open('rb') as f:
        magic, n, _ = struct.unpack('<8sII', f.read(16))
        if magic != b'TRCITY01':
            raise ValueError('city.trc')
        f.seek(32)
        table = {tag: (at, length) for tag, _, at, length in struct.iter_unpack('<4sIQQ', f.read(24*n))}
        def read(tag, dtype, side):
            at, count = table[tag]
            f.seek(at)
            return np.frombuffer(f.read(count), dtype).reshape(side, side)
        return read(b'HGHT', '<i2', 1025)/434., read(b'SURF', 'u1', 2048) & 7


def ease(a, b, x):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def bell(x):
    return exp(-x*x)


def river(x):
    d = high(0, -x)
    return 263.25 + d*.19 + (62*sin(d/129) - 104*sin(d/347) + 154*sin(d/720))*ease(0, 230, d)


def coast(z):
    n = high(0, z-512)
    s = high(0, -z-640)
    # The cliffs come out in long promontories, the next seen over the shoulder of the last.
    north = 489.5 + 98*sin(n/171) + .22*n + 360*bell((n-634)/178) + 684*bell((n-1330)/303) + 1090*bell((n-2690)/398)
    south = 330 + 68*sin(s/129) + 134*bell((s-330)/143) - .59*s - 550*bell((s-1710)/354)
    return np.where(z > 0, north, south) + ease(0, 80, n+s)*(9*sin(z/24)+3*sin(z/8))


def relief(x, z):
    # Four scarps, each with its own strike and cross-valleys. Keep the foreground low across the tidal reaches.
    u, v = x-216, z-137
    d = np.hypot(u, v)
    a = np.arctan2(v, u)
    wave = .52*sin(x/134+z/89+.93*sin(z/120))+.32*cos(z/61-x/96)+.16*sin(x/32+z/38)
    h = 10 + 7*wave + 3*cos(x/63+z/153)
    for i, (r, width, lift) in enumerate(((742, 163, 59), (1280, 282, 149), (2280, 492, 332), (4270, 911, 725), (8190, 2030, 1040))):
        axis = d/r + .12*sin((i+3)*a+i*2) + .049*sin((11+i)*a+1.7*i)
        folds = .73+.17*sin((5+i)*a+i*1.3)+.08*cos(13*a+i*3.8)+.033*sin(27*a+i)+.019*cos(51*a)
        h += lift*folds*bell((axis-1)*r/width)
    h += low(d/120, 24)*wave
    h *= 1-ease(10800, 16500, d)
    # The reservoir lies behind a saddle, with a low dam on the east.
    pool = np.hypot((x+703)/173, (z+187+34*sin(x/85))/62) + .062*sin(z/10+x/25)
    h += (64+14*ease(1, 1.32, pool)-h)*(1-ease(1.32, 1.86, pool))
    # Mud banks widen out west of the last crossing.
    bank = abs(z-river(x))-(8+ease(0, 540, -x)*(33+13*sin(x/127)))
    channel = SEA-3.8+4.9*ease(-10, 8, bank)+1.5*ease(8, 33, bank)
    h = np.where(x < 1, channel+(h-channel)*ease(9, 205+high(-x, 0)*.15, bank), h)
    # A saddle for the railway.
    h *= 1-.69*bell((x+415)/159)*bell((z-73)/165)
    land = coast(z)-x
    # Low chalk shelves cut into successive headlands; a broken lip, not a vertical planar slice.
    h = low(h, 31+.035*high(z-510, 0)+17*wave+ease(12, 225, land)*490)
    h = SEA-6+(h-SEA+6)*ease(-7, 17+6*sin(z/77)+4*cos(z/35), land)
    # Long, low island with a sea stack and a smaller outlier.
    for cx, cz, w, l, top in ((1340, 49, 115, 242, 53), (1432, -178, 26, 47, 20), (1260, 231, 39, 74, 32)):
        t = np.hypot((x-cx+.27*(z-cz))/w, (z-cz)/l)+.056*sin(z/22)+.035*sin(x/16)
        h = high(h, SEA-6+top*(1-ease(.42, 1.05, t))*(.86+.16*wave+.19*sin(z/88)))
    # Mask for mixed woods, not a texture repeated each kilometre.
    copse = .42*cos(z/43-x/31)+.23*sin(z/21+x/13)+.24*sin(x/113+z/107)+.11*sin(x/6-z/11)
    wood = ease(.05, .39, copse+.31*bell((d-980)/258)) * ease(1, 11, h) * (1-ease(2100, 3500, d))
    wood *= ease(1.05, 1.2, pool)
    return h, wood, pool


def estate(x, z):
    # land::hills, outside the last 60 blocks of the installed field.
    x, z = x-180, z+488
    d = np.hypot(high(0, high(-112-x, x-332)), high(0, high(-56-z, z-1000)))
    a = sin(.031*x+.013*z+1.1*sin(.011*z+.4))
    b = cos(.027*z-.019*x+.9*sin(.013*x))
    c = sin(.071*x-.043*z)*cos(.053*z+.029*x+1.7)
    t = .5+.5*(.58*a+.42*b)
    h = (900+(3800+5200*ease(40, 260, d)+7000*ease(260, 900, d))*t*t*(3-2*t)+620*c)/434
    return h+((2560-7700)/434-h)*ease(144, 152, x)


def perimeter(d, step):
    p = np.array([[-d, SOUTH-d], [512+d, SOUTH-d], [512+d, 512+d], [-d, 512+d], [-d, SOUTH-d]])
    out = []
    for a, b in zip(p, p[1:]):
        delta = b-a
        n = int(np.ceil(abs(delta).sum()/step))
        out.append(a+np.arange(n)[:, None]/n*delta)
    return np.concatenate(out)


def stitch(a, b, ia, ib):
    # Merge the two ordered sets of edge parameters. Every side has the same ends, even at a change of detail.
    edges = []
    for p in (a, b):
        starts = np.flatnonzero((p[:, 0] == p[:, 0].min()) | (p[:, 0] == p[:, 0].max()))
        starts = starts[(p[starts, 1] == p[:, 1].min()) | (p[starts, 1] == p[:, 1].max())]
        edges.append(np.concatenate([i+np.arange(n)/n for i, n in enumerate(np.diff(np.r_[starts, len(p)]))]))
    forward = np.argsort(np.concatenate(edges), kind='stable') < len(a)
    j = np.cumsum(forward)-forward
    k = np.arange(len(j))-j
    return np.column_stack([ia+j%len(a), ib+k%len(b), np.where(forward, ia+(j+1)%len(a), ib+(k+1)%len(b))])


def surface(height, surf):
    lines, tri, n = [], [], 0
    d = 0
    for stop, step in ((1, .5), (4, 1), (20, 2), (72, 4), (232, 8), (720, 12), (1520, 20), (3400, 40),
                       (6600, 80), (11000, 160), (17700, 320), (27200, 640)):
        while d <= stop:
            line = perimeter(d, step)
            if n:
                tri.append(stitch(lines[-1], line, n-len(lines[-1]), n))
            lines.append(line)
            n += len(line)
            d += step
    x, z = np.concatenate(lines).T
    d = high(high(-x, x-512), high(SOUTH-z, z-512))
    h, wood, pool = relief(x, z)
    ix = np.clip(np.rint(2*x).astype(int), 0, 1024)
    iz = np.clip(np.rint(2*z).astype(int), 0, 1024)
    rim = height[ix, iz]
    wet = surf[low(2047, ix*2), low(2047, iz*2)] == 6
    rim = np.where(wet, SEA-3, rim)
    country = estate(x, z)
    country += (rim-country)*(1-ease(0, 48, -z))
    rim = np.where(z < 0, country, rim)
    # Collinear subdivisions at the Home's four-block boundary samples.
    for axis, edge in ((x, z == SOUTH), (z, (x == 0) & (z <= 0)), (z, (x == 512) & (z <= 0))):
        mask = (d == 0) & edge
        knots = mask & (axis % 4 == 0)
        a, b = axis[knots], rim[knots]
        order = a.argsort()
        rim[mask] = np.interp(axis[mask], a[order], b[order])
    h = rim+(h-rim)*ease(0, np.where(wet & (z >= 0), 9, 60), d)
    wood *= ease(0, 63, d)
    v = np.zeros(n, VERTEX)
    # The channel and the rim meet the town's tide. Offshore the wave pass has right of way.
    waterline = SEA-.32*ease(0, 14, d)*ease(285, 330, x)
    v['p'] = np.column_stack([x*M, high(h, waterline), z*M])
    v['wood'] = np.rint(wood*255)
    v['kind'] = np.where(pool <= 1, LAKE, SOIL)
    v['rgb'] = np.clip(np.array([140, 149, 94]) + (15*sin(x/71+z/91)+12*cos(x/93-z/40))[:, None], 0, 255)
    t = np.vstack(tri)
    # Area-weighted normals across ring boundaries.
    pts = v['p'][t]
    a = np.cross(pts[:, 1]-pts[:, 0], pts[:, 2]-pts[:, 0])
    a *= np.where(a[:, 1:2] < 0, -1, 1)
    m = np.stack([np.bincount(t.ravel(), np.repeat(c, 3), minlength=n) for c in a.T], axis=1)
    v['n'] = np.rint(127+127*m/np.maximum(1.e-9, np.linalg.norm(m, axis=1)[:, None]))
    return v, t, len(lines[0])

class Model:
    def __init__(self, v, t):
        self.v, self.t = [], []
        self.p = v['p'][t].astype(float)
        self.faces = cKDTree(self.p.mean(axis=1)[:, [0, 2]])
        self.kind = STONE

    def floor(self, x, z):
        # Intersect the actual triangle, including those on a change of grid spacing.
        ids = self.faces.query([x, z], 24)[1]
        p = self.p[ids]
        a, b, c = p.transpose(1, 0, 2)
        u, w = b-a, c-a
        d = u[:, 0]*w[:, 2]-u[:, 2]*w[:, 0]
        r = ((x-a[:, 0])*w[:, 2]-(z-a[:, 2])*w[:, 0])/d
        s = ((z-a[:, 2])*u[:, 0]-(x-a[:, 0])*u[:, 2])/d
        i = np.minimum(np.minimum(r, s), 1-r-s).argmax()
        return a[i, 1]+u[i, 1]*r[i]+w[i, 1]*s[i]

    def vertex(self, p, colour, n=(0, 1, 0), tag=0):
        self.v.append((p, colour, tag, [round(127+127*f) for f in n], self.kind))
        return len(self.v)-1

    def face(self, points, col, normal=(0, 1, 0)):
        a = len(self.v)
        for p in points:
            self.vertex(p, col, normal)
        self.t.extend((a, a+j, a+j+1) for j in range(1, len(points)-1))

    def join(self, a, b):
        for j in range(len(a)):
            self.t.extend([(a[j-1], a[j], b[j]), (b[j], b[j-1], a[j-1])])

    def tower(self, x, z, levels, col, sides=10):
        # (height, radius) or (height, radius, colour of the course above)
        dirs = [(math.cos(j*math.tau/sides), math.sin(j*math.tau/sides)) for j in range(sides)]
        last = None
        for y, r, *paint in levels:
            if paint:
                col = paint[0]
            pts = [(x+dx*r, y, z+dz*r) for dx, dz in dirs]
            row = [self.vertex(p, col, (dx, 0, dz)) for p, (dx, dz) in zip(pts, dirs)]
            if last:
                self.join(last, row)
            last = row
        if r > 0:
            self.face(pts, col)

    def block(self, x, y, z, w, h, l, col, roof=0, angle=0):
        c, s = math.cos(angle), math.sin(angle)
        def at(a, b, up):
            return x+a*c-b*s, y+up, z+a*s+b*c
        d = [(-w/2, -l/2), (w/2, -l/2), (w/2, l/2), (-w/2, l/2)]
        lo = [at(a, b, 0) for a, b in d]
        hi = [at(a, b, h) for a, b in d]
        if roof:
            self.kind = WALL
        self.join([self.vertex(p, col, tag=min(255, round(h*4)) if roof else 0) for p in lo],
                  [self.vertex(p, col) for p in hi])
        if roof:
            self.kind = ROOF
            r = [at(a, 0, h+roof) for a in (-w/2, w/2)]
            self.face([hi[0], hi[1], r[1], r[0]], SLATE)
            self.face([hi[3], hi[2], r[1], r[0]], SLATE)
            self.kind = STONE
            for j in range(2):
                self.face([hi[j], hi[3-j], r[j]], col)
        else:
            self.face(hi, col)

    def dot(self, x, y, z, colour, kind=LAMP, size=1):
        # Camera-facing light with an angular minimum, not a row of street-length polygons.
        old, self.kind = self.kind, kind
        a = len(self.v)
        for u, w in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            self.vertex((x, y, z), colour, (u, w, 0), size)
        self.t.extend([(a, a+1, a+2), (a, a+2, a+3)])
        self.kind = old

    def tree(self, x, y, z, h, radius, tone, rng, species=None):
        # Ragged multi-crowned English woodland tree (asymmetric deeply jagged lobes, dark underside, varied muted greens).
        PALETTE = (
            (52, 68, 38),   # 0: oak deep olive-green
            (66, 84, 50),   # 1: ash airy sage-green
            (44, 58, 32),   # 2: beech dark rich green
            (58, 78, 42),   # 3: sycamore mid-green
            (74, 90, 52),   # 4: silver birch lighter olive-green
            (54, 70, 38),   # 5: hawthorn/blackthorn
        )
        sp = int(rng.integers(0, len(PALETTE))) if species is None else species
        base = PALETTE[sp]
        shift = (tone - 85) * 0.42
        self.kind = STONE
        # Crooked dark trunk visible beneath ragged canopy
        lean_x, lean_z = rng.uniform(-0.42, 0.42, 2) * min(radius, 3.2)
        self.tower(x, z, [(y - 1.8, max(0.32, radius * 0.11)), (y + h * 0.46, max(0.16, radius * 0.055))], (62, 52, 42), 4)
        self.kind = LEAF
        # Tag encodes autumn/blossom variation read by downs::fs (wood byte)
        tag = int(rng.integers(228, 250)) if sp == 5 else int(rng.integers(45, 205))
        n_lobes = 4
        for j in range(n_lobes):
            ang_j = j * (math.tau / n_lobes) + rng.uniform(-0.55, 0.55)
            off_r = radius * (0.20 if j == 0 else rng.uniform(0.42, 0.84))
            cx = x + lean_x * 0.5 + math.cos(ang_j) * off_r
            cz = z + lean_z * 0.5 + math.sin(ang_j) * off_r
            r = radius * (rng.uniform(0.56, 0.84) if j == 0 else rng.uniform(0.38, 0.74))
            s = h * (rng.uniform(0.84, 1.08) if j == 0 else rng.uniform(0.46, 0.92))
            lift = h * (0.0 if j == 0 else rng.uniform(-0.14, 0.18))
            lobe_var = rng.uniform(0.78, 1.20)
            col_top = tuple(int(np.clip((c + shift) * lobe_var, 18, 165)) for c in base)
            col_mid = tuple(int(np.clip((c + shift) * lobe_var * 0.74, 14, 140)) for c in base)
            col_bot = tuple(int(np.clip((c + shift) * lobe_var * 0.36, 8, 95)) for c in base)
            # 5-sided deeply notched ragged silhouette with skewed offset spire peak (breaks up round ball contour!)
            sides = 5
            bot_ring, mid_ring = [], []
            for k in range(sides):
                a = math.tau * (k + j * 0.41) / sides + rng.uniform(-0.34, 0.34)
                c, b = math.cos(a), math.sin(a)
                notch = rng.uniform(0.36, 0.68) if (k % 2) else rng.uniform(1.08, 1.54)
                rb = r * 0.44 * notch
                rm = r * notch
                yb = y + lift + s * rng.uniform(0.18, 0.34)
                ym = y + lift + s * rng.uniform(0.50, 0.88)
                bot_ring.append(self.vertex((cx + c * rb, yb, cz + b * rb), col_bot, (c * 0.75, -0.52, b * 0.75), tag))
                mid_ring.append(self.vertex((cx + c * rm, ym, cz + b * rm), col_mid, (c * 0.86, 0.30, b * 0.86), tag))
            peak_p = (cx + rng.uniform(-0.52, 0.52) * r, y + lift + s * rng.uniform(0.88, 1.14), cz + rng.uniform(-0.52, 0.52) * r)
            peak_v = self.vertex(peak_p, col_top, (rng.uniform(-0.35, 0.35), 0.90, rng.uniform(-0.35, 0.35)), tag)
            self.join(bot_ring, mid_ring)
            for k in range(sides):
                self.t.append((mid_ring[k - 1], mid_ring[k], peak_v))
        self.kind = STONE

    def hedgerow(self, pts, height, width, rng):
        # Broken ragged dark-olive English hillside hedgerow following terrain contour (no white blotch stripes).
        self.kind = LEAF
        col_top = (54, 72, 38)
        col_side = (38, 52, 28)
        col_bot = (22, 30, 16)
        tag = int(rng.integers(140, 240))
        prev = None
        for i, (x, z) in enumerate(pts):
            y = self.floor(x, z)
            if y < 1.0:
                prev = None
                continue
            if i + 1 < len(pts):
                dx, dz = pts[i + 1][0] - x, pts[i + 1][1] - z
            else:
                dx, dz = x - pts[i - 1][0], z - pts[i - 1][1]
            l = max(math.hypot(dx, dz), 1e-3)
            nx, nz = -dz / l, dx / l
            w = width * rng.uniform(0.66, 1.38)
            h = height * rng.uniform(0.58, 1.48)
            v0 = self.vertex((x - nx * w, y - 0.5, z - nz * w), col_bot, (-nx, -0.30, -nz), tag)
            v1 = self.vertex((x - nx * w * 0.70, y + h * 0.62, z - nz * w * 0.70), col_side, (-nx * 0.82, 0.48, -nz * 0.82), tag)
            v2 = self.vertex((x + nx * rng.uniform(-0.38, 0.38) * w, y + h, z + nz * rng.uniform(-0.38, 0.38) * w), col_top, (rng.uniform(-0.2, 0.2), 0.94, rng.uniform(-0.2, 0.2)), tag)
            v3 = self.vertex((x + nx * w * 0.70, y + h * 0.62, z + nz * w * 0.70), col_side, (nx * 0.82, 0.48, nz * 0.82), tag)
            v4 = self.vertex((x + nx * w, y - 0.5, z + nz * w), col_bot, (nx, -0.30, nz), tag)
            ring = [v0, v1, v2, v3, v4]
            if prev is not None:
                for k in range(4):
                    self.t.extend([(prev[k], prev[k + 1], ring[k + 1]), (ring[k + 1], ring[k], prev[k])])
            prev = ring
        self.kind = STONE

    def rod(self, p, q, r, colour):
        x, y, z = p
        a, b, c = q
        # square section, perpendicular to the longest axis
        e = max(range(3), key=lambda j: abs(q[j]-p[j]))
        def corners(t):
            ps = []
            for dx, dz in ((-r, -r), (r, -r), (r, r), (-r, r)):
                v = list(t)
                v[(e+1)%3] += dx
                v[(e+2)%3] += dz
                ps.append(self.vertex(v, colour))
            return ps
        self.join(corners((x, y, z)), corners((a, b, c)))

    def arrays(self):
        return np.array(self.v, VERTEX), np.asarray(self.t)


SLATE, STONE_GREY, WHITE = (69, 72, 79), (159, 150, 126), (235, 229, 206)
BRICK, RUST, IRON, GOLD = (156, 96, 70), (178, 56, 37), (71, 82, 89), (255, 177, 84)


def settlements(m, v, rng):
    # Terraces at the tram terminus, then increasingly scattered farmsteads and church villages.
    for i, (u, w, rows, angle) in enumerate(((-72, 142, 8, .17), (-93, 407, 7, -.22), (82, 615, 9, -.1),
            (361, 612, 6, .32), (-243, -145, 5, .37), (-509, 674, 4, -.4), (-856, 148, 5, .16),
            (600, 1081, 5, .68), (91, 935, 4, -.25), (-453, -823, 4, .41), (-1294, 1147, 3, -.2))):
        x, z = u*M, w*M
        c, s = math.cos(angle), math.sin(angle)
        for j in range(rows):
            for k in range(int(rng.integers(3, 8))):
                a, b = (k-3)*29+rng.uniform(-2, 2), (j-rows/2)*26
                if abs(a) < 29 and abs(b) < 33:
                    continue
                p, q = x+c*a-s*b, z+s*a+c*b
                h = m.floor(p, q)
                if h < 1:
                    continue
                l = rng.uniform(14, 26) if i < 4 else rng.uniform(9, 18)
                e = h+rng.uniform(5, 9)
                m.block(p, h-6, q, l, e-h+6, 9, [BRICK, STONE_GREY, (190, 151, 109)][k%3], 3.2, angle)
                m.block(p+l*.31*c, e+1, q+l*.31*s, 1.3, 3.4, 1.6, BRICK)
                m.dot(p, e-1, q-5, GOLD)
                if k%2:
                    m.dot(p+5, e-3, q+5, (255, 219, 154))
        h = m.floor(x, z)
        if h < 0:
            continue
        m.block(x+8, h-4, z, 31, 14, 12, STONE_GREY, 6)
        m.block(x+8, h-4, z, 11, 13, 23, STONE_GREY, 4)
        e = h+22+i%3*4
        m.block(x-9, h-6, z, 9, e-h+6, 9, STONE_GREY)
        m.block(x-9, e-6, z, 9.4, 3.6, 9.4, IRON)
        if i%2:
            m.tower(x-9, z, [(e, 6), (e+18, .32)], SLATE, 8)
        else:
            for dx in (-4, 4):
                for dz in (-4, 4):
                    m.block(x-9+dx, e, z+dz, 1.6, 3, 1.6, STONE_GREY)
        m.dot(x-9, e-4, z-5, GOLD)
    # Crowns on the crest and along lanes: mixed English woodland species with ragged silhouettes.
    p = v['p']
    candidates = np.flatnonzero((v['wood'] > 136) & (p[:, 1] > 3) & (p[:, 1] < 155))
    for i in rng.choice(candidates, min(1450, len(candidates)), replace=False):
        x, y, z = p[i]
        height = rng.uniform(7, 19)
        r = height * rng.uniform(.30, .54)
        tone = int(rng.integers(64, 108))
        sp = int(rng.integers(0, 6))
        m.tree(x, y, z, height, r, tone, rng, species=sp)
        if rng.random() < .42:
            a, b = x + rng.uniform(-11, 11), z + rng.uniform(-11, 11)
            m.tree(a, m.floor(a, b), b, height * rng.uniform(.62, .92), r * rng.uniform(.68, .92), tone + int(rng.integers(-10, 12)), rng, species=(sp + int(rng.integers(0, 3))) % 6)
    # Ragged continuous woodland shelterbelts & copses along the downs behind the north suburb and west hills.
    for i in range(118):
        a = rng.uniform(25, 485)
        x, z = (-rng.uniform(24, 110), a) if i % 2 else (a, 512 + rng.uniform(26, 175))
        h = m.floor(x * M, z * M)
        if h < 1:
            continue
        # Irregular woodland copse (overlapping mixed heights so trees fuse into ragged woods, not isolated green dots!)
        n_grp = int(rng.integers(4, 8))
        for j in range(n_grp):
            px, pz = x * M + rng.uniform(-20, 20), z * M + rng.uniform(-16, 16)
            th = rng.uniform(7, 17) if j < 2 else rng.uniform(4.5, 11.0)
            m.tree(px, m.floor(px, pz), pz, th, th * rng.uniform(.34, .54), int(rng.integers(60, 110)), rng)
    # Dedicated ragged mixed wood-edge crest crowning the chalk ridge visible behind 09_suburb (u 185..310, z 545..640)
    for _ in range(44):
        wu = rng.uniform(186.0, 318.0)
        wz = rng.uniform(544.0, 648.0)
        wx, wz_m = wu * M, wz * M
        for _ in range(int(rng.integers(2, 5))):
            px, pz = wx + rng.uniform(-16, 16), wz_m + rng.uniform(-14, 14)
            th = rng.uniform(6.0, 17.5)
            m.tree(px, m.floor(px, pz), pz, th, th * rng.uniform(0.38, 0.60), int(rng.integers(56, 106)), rng)
    # Contour-following English hawthorn hedgerows dividing hillside pastures behind 09_suburb and west valley
    for row_z in (534, 566, 608, 656):
        u = 30.0
        while u < 470.0:
            run_len = rng.uniform(22.0, 56.0)
            pts = []
            n_seg = max(3, int(run_len / 6.5))
            for k in range(n_seg + 1):
                uu = u + run_len * (k / n_seg)
                zz = row_z + 10.0 * math.sin(uu * 0.04 + row_z * 0.1) + rng.uniform(-2.2, 2.2)
                pts.append((uu * M, zz * M))
            m.hedgerow(pts, rng.uniform(2.2, 3.4), rng.uniform(1.3, 2.1), rng)
            # Occasional tall ragged hedgerow oak/ash breaking the hedgerow skyline
            if rng.random() < 0.78:
                hx, hz = pts[len(pts) // 2]
                m.tree(hx, m.floor(hx, hz), hz, rng.uniform(8.5, 15.5), rng.uniform(3.6, 6.0), int(rng.integers(64, 102)), rng)
            u += run_len + rng.uniform(8.0, 26.0)
    # Cross-slope field hedgerows running up the north downs behind the suburb
    for col_u in (95, 162, 224, 286, 355, 420):
        z0 = 526.0 + rng.uniform(0, 14)
        z1 = z0 + rng.uniform(65.0, 130.0)
        n_seg = max(4, int((z1 - z0) / 8.5))
        pts = [((col_u + 8.0 * math.sin(t * 3.0 + col_u) + rng.uniform(-1.8, 1.8)) * M, (z0 + (z1 - z0) * t) * M) for t in np.linspace(0, 1, n_seg + 1)]
        m.hedgerow(pts, rng.uniform(2.5, 3.6), rng.uniform(1.4, 2.2), rng)
    m.kind = STONE


def crossings(m, viaduct=(-415, 73)):
    def abutment(x, z, width, level, side):
        last = None
        for j in range(12):
            q = z+side*j*18
            ground = m.floor(x, q)
            up = level+(ground-1-level)*ease(0, 11, j)
            row = [m.vertex((x+w, y, q), STONE_GREY if i in (1, 2) else BRICK)
                   for i, (w, y) in enumerate(((-width, ground-12), (-width*.5, up), (width*.5, up), (width, ground-12)))]
            if last:
                m.join(last, row)
            last = row

    # Viaduct across the saddle. Through arches, not black paint on the face.
    x, z = viaduct[0]*M, viaduct[1]*M
    top = max(m.floor(x, z+j) for j in range(-180, 181, 12))+12
    m.block(x, top, z, 11, 3, 360, BRICK)
    for side in (-1, 1):
        abutment(x, z+side*179, 11, top+3, side)
    for dx in (-5, 5):
        m.block(x+dx, top+3, z, 1, 1.5, 360, STONE_GREY)
    for i in range(16):
        q = z-180+24*i
        bottom = m.floor(x, q)-9
        m.block(x, bottom, q, 9, top-bottom, 5, BRICK)
        if i == 15:
            break
        arch = [(q+12-9.5*math.cos(t), top-10+9.5*math.sin(t)) for t in np.linspace(0, math.pi, 11)]
        for (a, b), (c, d) in zip(arch, arch[1:]):
            for dx in (-4.5, 4.5):
                m.face([(x+dx, b, a), (x+dx, d, c), (x+dx, top, c), (x+dx, top, a)], BRICK)
            m.face([(x-4.5, b, a), (x-4.5, d, c), (x+4.5, d, c), (x+4.5, b, a)], SLATE)
    # Suspension bridge downriver of the generating station.
    x = -1170*M
    z = river(x/M)*M
    m.block(x, 30, z, 23, 6, 1260, IRON)
    for i in (-1, 1):
        abutment(x, z+i*629, 23, 36, i)
        q = z+i*254
        for side in (-11, 11):
            m.block(x+side, -21, q, 7, 170, 11, STONE_GREY)
        for y in (18, 44, 96, 137):
            m.block(x, y, q, 23, 6, 9, STONE_GREY)
        for j in (395, 536):
            m.block(x, -18, z+i*j, 12, 51, 7, STONE_GREY)
    for dx in (-11, 11):
        prev = None
        for q in np.linspace(-508, 508, 49):
            y = 41+107*(1-abs(abs(q)-254)/254)**2
            pt = x+dx, y, z+q
            if prev:
                m.rod(prev, pt, 1.55, STONE_GREY)
            m.rod((x+dx, 36, z+q), pt, .54, IRON)
            prev = pt
    # Traffic lamps travel over the deck. Their other coordinate is the middle of the crossing.
    for j in range(14):
        m.dot(x+(-5 if j%2 else 5), 38, z, (255, 85, 37) if j%2 else WHITE, CAR, 4+j*17)

def landmarks(m, mast=(-641, 862), station=(-1742, 1230), works=(1105, 1840), light=(863, 1094), plume=False):
    # A stayed relay mast on the first high shoulder, clear of the tidal valley.
    x, z = mast[0]*M, mast[1]*M
    y = m.floor(x, z)
    for i in range(11):
        m.tower(x, z, [(y+i*16, 3.9-i*.24), (y+i*16+16, 3.66-i*.24)], RUST if i%2 == 0 else WHITE, 5)
    for j in range(3):
        a = x+96*math.cos(j*math.tau/3)
        b = z+96*math.sin(j*math.tau/3)
        m.rod((a, m.floor(a, b)-2, b), (x, y+139, z), .52, IRON)
    for j in range(4):
        m.block(x, y+104+7*j, z, 13, 2, 4, SLATE)
    m.dot(x, y+177, z, (255, 36, 11), RED, 4)
    x, z = station[0]*M, station[1]*M
    y = max(m.floor(x+i, z) for i in (-235, 0, 235))
    m.block(x, y-48, z, 540, 54, 196, (122, 123, 120))
    m.block(x, y, z-66, 410, 38, 60, BRICK)
    for j in range(4):
        a, b = x+(j-1.5)*119, z+34
        h = y+136-j%2*12
        m.tower(a, b, [(y, 57), (y+28, 47), (y+60, 34), (h-22, 28), (h, 31), (h+3, 32, SLATE)], (185, 177, 160), 16)
        if plume:                                           # leaves the tower in balls, is bent by the wind, spreads and is gone
            for k in range(24):
                m.dot(a+8*k+1.55*k*k, h+6+17*k-.36*k*k, b+3*k+.42*k*k+9*math.sin(k*1.7+j), WHITE, STEAM, 23+3.1*k+.10*k*k)
        else:
            for k in range(6):
                m.dot(a+k*13, h+16+k*17, b+5*k, WHITE, STEAM, 26+k*6)
    for a in (x-241, x-201):
        m.tower(a, z-44, [(y, 10), (y+185, 6)], RUST)
        m.dot(a, y+186, z-44, (255, 62, 26), RED, 5)
    # Storage tanks, distillation columns, pipe racks and flare at the next head.
    x, z = works[0]*M, works[1]*M
    y = max(m.floor(x+i, z) for i in (-176, 0, 176))
    m.block(x, y-90, z, 430, 96, 150, IRON)
    for j in range(7):
        a = x+j*49-170
        m.tower(a, z-42, [(y, 22), (y+25, 22), (y+29, 12)], WHITE, 12)
        m.tower(a+19, z+24, [(y, 6), (y+52+(j*31)%57, 5)], IRON)
        m.dot(a, y+30, z-51, GOLD, LAMP, 3)
    for h in (32, 43, 56):
        m.block(x, y+h, z+24, 390, 3, 7, STONE_GREY)
    m.tower(x+193, z, [(y, 6), (y+121, 3)], RUST)
    m.dot(x+193, y+126, z, (255, 130, 19), FLARE, 11)
    # Light on the south tip of the nearer head.
    x, z = light[0]*M, light[1]*M
    y = m.floor(x, z)
    m.block(x-16, y-7, z, 23, 14, 11, WHITE, 4)
    for j in range(5):
        m.tower(x, z, [(y-4+j*10, 7-j*.6), (y+6+j*10, 6.4-j*.6)], WHITE if j%2 == 0 else RUST, 12)
    m.tower(x, z, [(y+46, 6), (y+48, 6), (y+48, 3), (y+54, 3), (y+54, 5), (y+58, .1)], IRON, 12)
    m.dot(x, y+51, z, WHITE, BEACON, 6)
    m.dot(x, y+51, z, WHITE, BEAM, 1)


def shipping(m):
    # Hull sections narrow at the bows and rise over the foredeck.
    for j, (u, v, angle, length, width) in enumerate(((918, -243, .28, 166, 31), (1698, 593, -.73, 218, 33),
            (1285, -594, .12, 118, 24), (1743, -311, .89, 260, 39), (644, 432, -.48, 129, 26))):
        ferry = j == 4
        m.kind = FERRY if ferry else STONE
        x, z = u*M, v*M
        c, s = math.cos(angle), math.sin(angle)
        def at(a, b, h):
            return (x+a*length*c-b*width*s, SEA+h, z+a*length*s+b*width*c)
        outline = [(-.5, -.31), (-.39, -.5), (.29, -.5), (.45, -.28), (.5, 0),
                   (.45, .28), (.29, .5), (-.39, .5), (-.5, .31)]
        row = None
        for height, scale, colour in ((-3, .84, RUST), (2.5, .95, RUST), (3, .95, IRON), (11, 1, IRON)):
            pts = [at(a, b*scale, height+max(0, a-.3)*13) for a, b in outline]
            corners = [m.vertex(p, colour) for p in pts]
            if row:
                m.join(row, corners)
            row = corners
        m.face(pts, SLATE)
        def deck(a, h, w, high_, l, paint):
            m.block(*at(a, 0, h), w, high_, l, paint, angle=angle)
        if ferry:
            for k in range(3):
                deck(-.04, 11+4*k, 106-9*k, 3, 24-2*k, WHITE)
                deck(-.04, 14+4*k, 106-9*k, 1, 24-2*k, IRON)
            deck(.19, 23, 15, 4, 23, WHITE)
            deck(-.23, 23, 14, 9, 10, RUST)
            deck(-.23, 32, 14, 2, 10, IRON)
            m.kind = WAKE
            for side in (-1, 1):
                m.face([at(-.4, side*.35, .7), at(-2.2, side*2.3, .6), at(-1.85, side*1.35, .6)], WHITE)
            m.kind = FERRY
        else:
            deck(-.33, 11, 23, 15, width*.82, WHITE)
            deck(-.33, 23, 24, 2, width*.87, SLATE)
            deck(-.42, 11, 9, 20, 8, RUST)
            for k in range(3):
                a = -.18+.19*k
                deck(a, 11, .14*length, 3, .8*width, (132, 78, 56))
                if j%2:
                    m.rod(at(a, 0, 11), at(a, 0, 27), 1.1, WHITE)
                    m.rod(at(a, 0, 27), at(a+.13, 0, 23), .75, WHITE)
            m.dot(*at(-.33, 0, 32), GOLD, LAMP, 3)
        m.rod(at(.32, 0, 11), at(.32, 0, 27), .7, WHITE)
    m.kind = STONE


def inshore(m, surf):
    # Only drawn when the city stands by itself without Home's ocean (tools/cityview).
    m.kind = WATER
    wet = (surf == 6).reshape(128, 16, 128, 16).any(axis=(1,3))
    for z in range(128):
        ends = np.flatnonzero(np.diff(np.r_[False, wet[:,z], False])).reshape(-1,2)
        for a, b in ends:
            m.face([(x*4*M, SEA-.05, q*4*M) for x, q in ((a,z), (a,z+1), (b,z+1), (b,z))], IRON)
    m.face([(x*M, SEA-.05, q*M) for x,q in ((331,0),(512,0),(512,SOUTH),(331,SOUTH))], IRON)
    m.kind = STONE


def save(path, v, t, rim, places=None):
    # Coherent tiles for a single multi-draw. Soft lights, wake and plume follow the opaque geometry.
    pts = v['p'][t]
    centre = pts.mean(axis=1)
    step = np.exp2(np.floor(np.log2(np.maximum(1000, np.linalg.norm(centre, axis=1))))-1)
    soft = np.isin(v['kind'][t[:, 0]], [LAMP, RED, FLARE, BEACON, STEAM, WAKE, CAR, BEAM])
    if places:  # JOY places
        places.tiles(v, t, step, soft)
    keys = np.column_stack([soft, step, np.floor(centre[:, [0, 2]]/step[:, None])])
    _, group = np.unique(keys, axis=0, return_inverse=True)
    group = group.ravel()
    order = group.argsort(kind='stable')
    first = np.r_[0, np.cumsum(np.bincount(group))]
    rows = []
    for a, b in zip(first[:-1], first[1:]):
        idx = order[a:b]
        p = pts[idx].reshape(-1, 3)
        c = (p.max(axis=0)+p.min(axis=0))*.5
        r = np.max(np.linalg.norm(p-c, axis=1))
        kinds = v['kind'][t[idx, 0]]
        r += 660 if np.isin(kinds, [FERRY, WAKE, BEAM, CAR]).any() else 85 if soft[idx[0]] else 0
        if places:
            r += places.reach(kinds)
        rows.append(struct.pack('<4fIII', *c, r, a*3, (b-a)*3, int(soft[idx[0]])))
    t = t[order]
    if places:  # JOY places
        v, t, rows = places.pack(v, t, rows)
    output = path.with_suffix('.new')
    with output.open('wb') as f:
        f.write(struct.pack('<8s4I', b'KMSFAR01', len(v), t.size, len(rows), rim))
        f.writelines(rows)
        v.tofile(f)
        t.astype('<u4').tofile(f)
    output.replace(path)
    print(path, len(v), 'vertices', len(t), 'triangles', len(rows), 'tiles', path.stat().st_size, 'bytes')


def fit(old, new):
    new.mkdir(parents=True, exist_ok=True)
    if not (old/'city.trc').exists() and (old/'far').exists():
        data = (old/'far').read_bytes()
        if data.startswith(b'KMSFAR01'):
            (new/'far.new').write_bytes(data)
            (new/'far.new').replace(new/'far')
            return
    height, surf = fields(old/'city.trc')
    v, t, rim = surface(height, surf)
    m = Model(v, t)
    settlements(m, v, np.random.default_rng(1997))
    crossings(m)
    landmarks(m)
    shipping(m)
    inshore(m, surf)
    more, tris = m.arrays()
    save(new/'far', np.concatenate([v, more]), np.vstack([t, tris+len(v)]), rim)


if __name__ == '__main__':
    fit(Path(sys.argv[1]), Path(sys.argv[2]))
