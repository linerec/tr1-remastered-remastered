"""Westborough joined up: the River Wend, the seafront and open edges.

westborough.py's district (blocks of 22 x 24 sectors from x 12, z 80; heights in clicks above the street at
y 2560; north is +z) is reshaped here:
  - the River Wend runs west to east through the block row z 128..152: the channel z 130..150 with its water at
    the sea's level (y 5120), granite embankments with parapets and lamps, the walks z 128..130 and 150..152, and
    five bridges on the lines of the town's streets (BRIDGES); west of the town it goes on through fields, in the
    east it meets the sea;
  - the town's east side is the seafront: the esplanade x 164..171 (the road and a promenade), then the coast
    (shore.py: sandy crescents between rocky points, the bay south of the river mouth, the piers and their
    lighthouses, the sea);
  - the town's outer retaining walls are gone: low hedges on every land edge, with fields and hills beyond, drawn
    by the edge blocks and by scenery rooms north of the town.
Only the town and the beach are walkable; water and scenery are wall sectors. Trees are the countryside's TR2
tree (build/tree_proto.npz, saved by build_home.py): an HD copy, and TR2's static 9 for the classic renderer and
the trunk's collision."""
import math
import struct
from collections import defaultdict, deque

import numpy as np

import shore

S, Y = 1024, 2560
SKY = -24576
RZ0, RZ1 = 130, 150                     # the river channel (rows)
WATER = -10                             # water surface, clicks above the street (y 5120, the sea's level)
DEEP = -10.6                            # the dark water body under the moving layers
BED = -14                               # bottom of the embankment walls
BED_Y = Y - BED * 256                   # 6144: rooms and portals reach down to here
DECK = -2                               # underside of the bridge decks
BRIDGES = [(21, 26, 'Avenue Bridge'), (53, 59, 'Kings Bridge'), (87, 92, 'Market Bridge'),
           (131, 136, 'Church Bridge'), (164, 169, 'Esplanade Bridge')]
ESPL = 164                              # esplanade: road 164..168, promenade 168..171
SOUTH = 128                             # the district's south edge east of Gray City (x >= 100)
BAY_X = 148                             # the bay south of the river mouth: x >= BAY_X, z < SOUTH
Z_END = 248
NORTH = [(12, 42), (42, 72), (72, 102), (102, 132), (132, 162), (162, 190), (190, 216)]
NZ0, NZ1 = 248, 278                     # the scenery rooms north of the town
WEST = -19                              # the fields reach this far west
CLOCKS = {(45, 116), (133, 164), (155, 212)}
GREENS = {(1, 4), (3, 5), (4, 3), (6, 4), (5, 5), (0, 6), (2, 6), (6, 6)}
TREE_STATIC = 9
TREE_EVERY = 0                          # scenery trees: one per this many cells (0: none)


def rect(x0, z0, x1, z1):
    for x in range(x0, x1):
        for z in range(z0, z1):
            yield x, z


def kind(x, z):
    """what a district cell of the river row or the seafront becomes (None: unchanged)"""
    chan = RZ0 <= z < RZ1
    if x >= shore.PROM:
        if shore.pier(x, z):
            return 'flat'
        return 'water' if chan else shore.kind(x, z)
    if chan:
        for a, b, _ in BRIDGES:
            if a <= x < b:
                return 'deck'
        return 'water'
    if x >= ESPL or 128 <= z < 152:
        return 'flat'
    return None


class World:
    def __init__(self):
        self.water = set()              # river and sea cells of the district
        self.deck = set()               # bridge cells (walkable)
        self.beach = set()              # sand cells (walkable, sloped)
        self.rock = set()               # the coast's rocks (walls)

    def outside(self, q):
        """what lies beyond the district edge at cell q (q not in H)"""
        x, z = q
        if q in self.water or q in self.rock or (z < SOUTH and x >= BAY_X):
            return 'water'
        if q in self.beach:
            return 'beach'
        return 'hedge'


def reshape(H, P, parks):
    """turn the district's river row and seafront into river, bridges, walks, esplanade and beach"""
    W = World()
    for (x, z) in list(H):
        if z < 128:
            continue
        k = kind(x, z)
        if k is None:
            continue
        if k == 'water':
            del H[x, z]
            W.water.add((x, z))
        elif k in ('beach', 'rock'):
            del H[x, z]
            (W.beach if k == 'beach' else W.rock).add((x, z))
        else:
            H[x, z] = 0
            if k == 'deck':
                W.deck.add((x, z))
    parks.difference_update(W.water | W.beach | W.rock | W.deck)
    P[:] = [p for p in P if all(H.get(c, 0) > 0 for c in rect(p[0], p[1], p[0] + p[2], p[1] + p[3]))]
    return W


# ---------------------------------------------------------------- ground beyond the district (scenery)
def _n(x, z):
    return (math.sin(x * 0.21 + z * 0.13) * 0.6 + math.sin(x * 0.07 - z * 0.17 + 1.3) * 1.0 +
            math.sin(x * 0.41 + 2.1) * math.cos(z * 0.33 + 0.7) * 0.35)


def ground_h(x, z):
    """scenery ground height (clicks above the street) at the corner (x, z)"""
    if (z <= SOUTH and x >= BAY_X) or (x >= shore.PROM and z >= Z_END):     # the coast
        return float(shore.G(x, z))
    if z <= 80:                                                     # the lane between the estate and the town
        return 0.0
    if x >= ESPL and z >= Z_END:                                    # the promenade goes on north
        return 0.0
    d = max(0.0, 12 - x, z - Z_END)
    h = 0.55 * d + 0.02 * d * d + 2.0 * _n(x, z) * min(1.0, d / 8)
    if x < 12:                                                      # the river's valley in the west fields
        a = max(0.0, RZ0 - z, z - RZ1)
        if a == 0:
            return DEEP
        bank = WATER + 5.0 * a
        if bank < 0:
            return bank
        h *= min(1.0, max(0.0, (a - 2) / 16) ** 1.3) if a < 18 else 1.0
    return h


def block_at(A, x, z):
    for ri, (x0, z0, x1, z1) in A.items():
        if x0 <= x < x1 and z0 <= z < z1:
            return ri
    return None


def scenery_owner(A):
    """cell -> room index for the cells beyond the district that the district's own rooms draw"""
    own = {}
    for x, z in rect(WEST, 80, 12, Z_END):                          # west fields: the west column's blocks
        own[x, z] = block_at(A, 12, z)
    for x, z in rect(WEST, 68, 12, 80):
        own[x, z] = block_at(A, 12, 80)
    for x, z in rect(12, 68, 100, 80):                              # the lane north of the estate
        if 20 <= x < 27 or (x >= 70 and z < 77):
            continue
        own[x, z] = block_at(A, x, 80)
    return own


def north_rooms(base):
    """the scenery rooms north of the town: index -> (x0, z0, x1, z1)"""
    return {base + k: (a, NZ0, b, NZ1) for k, (a, b) in enumerate(NORTH)}


def north_owner(rooms):
    own = {}
    for ri, (a, z0, b, z1) in rooms.items():
        lo = WEST if a == NORTH[0][0] else a
        for x, z in rect(lo, z0, b, z1):
            own[x, z] = ri
    return own


# ---------------------------------------------------------------- the tree
class Tree:
    def __init__(self, path):
        z = np.load(path)
        self.params = tuple(float(v) for v in z['params'])
        self.parts = []
        n = 0
        while f'type_{n}' in z:
            self.parts.append((int(z[f'type_{n}'][0]), tuple(float(v) for v in z[f'p_{n}']), z[f'V_{n}'], z[f'I_{n}']))
            n += 1

    def place(self, ox, oz, x, y, z, s, a):
        """-> [(type, params, VDT, local indices)] of one tree, trunk base at world units (x, y, z)"""
        out = []
        ca, sa = math.cos(a), math.sin(a)
        for rtype, params, V, I in self.parts:
            v = V.copy()
            p = V['p'][:, :3].astype(float)
            px = p[:, 0] * ca - p[:, 2] * sa
            pz = p[:, 0] * sa + p[:, 2] * ca
            X, Z = px * s + x - ox, pz * s + z - oz
            assert np.abs(X).max() < 32767 and np.abs(Z).max() < 32767
            v['p'][:, 0] = np.round(X)
            v['p'][:, 2] = np.round(Z)
            v['p'][:, 1] = np.round(p[:, 1] * s + y)
            n = V['n'][:, :3].astype(float) - 127
            nx, nz = n[:, 0] * ca - n[:, 2] * sa, n[:, 0] * sa + n[:, 2] * ca
            v['n'][:, 0] = np.clip(np.round(nx + 127), 0, 254)
            v['n'][:, 2] = np.clip(np.round(nz + 127), 0, 254)
            out.append((rtype, self.params if rtype == 7 else params, v, I))
        return out


def plant(b, tree, x, z, h, s, a):
    """a tree in Borough surface b: HD copy and classic static; (x, z) sectors, h clicks above the street"""
    r = b.r
    y = Y - round(h * 256)
    b.extra.extend(tree.place(r.x, r.z, x * S, y, z * S, s, a))
    r.statics.append((int(round(x * S)), y, int(round(z * S)), int(a / (2 * math.pi) * 65536) & 0xFFFF,
                      4608, TREE_STATIC))


# ---------------------------------------------------------------- the meshes added to a Borough room
WATER_LAYERS = [  # (texture id, (du, dv, wave amplitude, wave frequency), tile, colour)
    (1183, (0.10, 0.0, 6e-05, 100.0), 2048, (53, 90, 86)),
    (1184, (0.13, 0.015, 6e-05, 100.0), 2048, (46, 80, 75)),
    (1185, (0.05, -0.012, 6e-05, 100.0), 2048, (42, 42, 39)),
    (1185, (0.07, 0.018, 6e-05, 100.0), 2048, (42, 42, 39)),
]
SEA_LAYERS = [
    (1183, (0.0, -0.30, 6e-05, 100.0), 2048, (53, 88, 88)),
    (1184, (0.0, -0.35, 6e-05, 100.0), 2048, (46, 78, 78)),
    (1185, (-0.03, -0.015, 6e-05, 100.0), 2048, (42, 42, 40)),
    (1185, (0.025, 0.02, 6e-05, 100.0), 2048, (42, 42, 40)),
]


def tuv(a, a0, t):
    t0 = math.floor((a0 + 1e-3) / t) * t
    return (a - t0) / t * 255.0


def runs(keys, limit=4):
    """integers -> [start, end) runs of at most `limit`"""
    out = []
    for c in sorted(keys):
        if out and c == out[-1][1] and c - out[-1][0] < limit:
            out[-1][1] = c + 1
        else:
            out.append([c, c + 1])
    return out


def normal(q):
    p = np.array(q, float)
    n = np.cross(p[2] - p[0], p[1] - p[0])
    n /= np.linalg.norm(n)
    return tuple(float(v) for v in n)


class Extras:
    """river, seafront and scenery faces for one Borough surface b"""

    def __init__(self, b, W, H, box, tree):
        self.b, self.W, self.H, self.box, self.tree = b, W, H, box, tree
        self.lines = defaultdict(list)          # (kind, dx, dz, plane, h) -> along

    # water
    def blend(self, x0, z0, x1, z1, layers, y=Y - WATER * 256):
        """the moving additive layers over one rectangle (sectors), split on texture tiles"""
        for tex, params, tile, col in layers:
            t = tile / S
            xs = sorted({x0, x1} | {k * t for k in range(math.ceil(x0 / t), math.floor(x1 / t) + 1) if x0 < k * t < x1})
            zs = sorted({z0, z1} | {k * t for k in range(math.ceil(z0 / t), math.floor(z1 / t) + 1) if z0 < k * t < z1})
            for xa, xb in zip(xs, xs[1:]):
                for za, zb in zip(zs, zs[1:]):
                    P = [(xa * S, y, zb * S), (xb * S, y, zb * S), (xb * S, y, za * S), (xa * S, y, za * S)]
                    uv = [(tuv(p[0], xa * S, tile), tuv(-p[2], -zb * S, tile)) for p in P]
                    self.b.blend.append((P, tex, params, uv, col))

    def water(self, cells, sea=False, hd_only=False):
        """the dark body and the moving layers over a set of cells, in rectangles"""
        cells = set(cells)
        while cells:
            x, z = min(cells)
            x1 = x + 1
            while (x1, z) in cells and x1 - x < 8:
                x1 += 1
            z1 = z + 1
            while z1 - z < 8 and all((u, z1) in cells for u in range(x, x1)):
                z1 += 1
            for c in rect(x, z, x1, z1):
                cells.discard(c)
            if hd_only:
                a, c, e, f = x * S, z * S, x1 * S, z1 * S
                y = Y - round(DEEP * 256)
                self.b.face_hd(((a, y, f), (e, y, f), (e, y, c), (a, y, c)), (0, -1, 0), 'sea' if sea else 'deep')
            else:
                self.b.flat(x, z, x1, z1, DEEP, 'sea' if sea else 'deep')
            self.blend(x, z, x1, z1, SEA_LAYERS if sea else WATER_LAYERS)

    # edges of the district
    def edge(self, x, z, h, dx, dz, q):
        """an edge from district cell (x, z) (height h) toward q, which is not in H"""
        import green
        if green.opens(q):                                              # the Church Green meets the street
            return
        b = self.b
        what = self.W.outside(q)
        plane = (x + 1 if dx > 0 else x) if dx else (z + 1 if dz > 0 else z)
        along = z if dx else x
        pier = shore.pier(x, z)                                         # the piers: concrete
        if what == 'beach':
            if dx <= 0:                                                 # a pier's side down to the sand
                b.side(dx, dz, plane, along, along + 1, BED, h, 'cap' if pier else 'stone')
            self.lines['kerb', dx, dz, plane, h].append(along)
            return
        if what == 'water':
            low = DECK if (x, z) in self.W.deck else BED
            b.side(dx, dz, plane, along, along + 1, low, h - .4, 'cap' if pier else 'stone')
            b.side(dx, dz, plane, along, along + 1, h - .4, h, 'cap')
            if pier:                    # a low kerb on the harbour side, the breakwater's wall toward the sea
                inner = shore.CHANNEL[0] <= q[1] < shore.CHANNEL[1] and q[0] >= shore.PROM
                self.lines['quay' if inner else 'breakwater', dx, dz, plane, h].append(along)
            else:
                self.lines['parapet', dx, dz, plane, h].append(along)
            return
        self.lines['hedge', dx, dz, plane, h].append(along)

    def finish(self):
        b = self.b
        for (what, dx, dz, plane, h), alongs in self.lines.items():
            for s, e in runs(alongs, 6 if what == 'hedge' else 4):
                mid, length = (s + e) / 2, e - s
                if what == 'parapet':
                    t, top, mat, cap = .3, 1.8, 'stone', 'cap'
                elif what == 'kerb':
                    t, top, mat, cap = .16, .35, 'cap', 'cap'
                elif what == 'quay':
                    t, top, mat, cap = .22, .3, 'cap', 'cap'
                elif what == 'breakwater':
                    t, top, mat, cap = .55, 1.5, 'cap', 'cap'
                else:
                    t, top, mat, cap = .8, 2.4, 'hedge', 'hedge'
                off = plane + (dx + dz) * t / 2 * (-1 if what in ('kerb', 'quay') else 1)
                if dx:
                    b.box(off, mid, t, length, h, h + top, mat, cap)
                else:
                    b.box(mid, off, length, t, h, h + top, mat, cap)
                if what in ('parapet', 'quay'):                 # Embankment lamps, every 8 sectors
                    for k in range(s, e):
                        if k % 8 == 4:
                            lx, lz = (off, k + .5) if dx else (k + .5, off)
                            self.lamp(lx, lz, h + top)

    def lamp(self, x, z, base):
        b = self.b
        b.box(x, z, .26, .26, base, base + .6, 'iron')
        b.box(x, z, .09, .09, base + .6, base + 5.2, 'iron')
        b.box(x, z, .34, .34, base + 5.2, base + 6.0, 'bulb')
        b.box(x, z, .42, .42, base + 6.0, base + 6.25, 'iron')

    # river works
    def river(self):
        W = self.W
        x0, z0, x1, z1 = self.box
        cells = [c for c in rect(*self.box) if c in W.water]
        self.water([c for c in cells if c[0] < shore.PROM])          # east of the promenade: shore.py's sea
        under = [c for c in rect(*self.box) if c in W.deck]
        for c in under:                                                 # water under the bridges
            self.b.flat(c[0], c[1], c[0] + 1, c[1] + 1, DEEP, 'deep')
            self.blend(c[0], c[1], c[0] + 1, c[1] + 1, WATER_LAYERS)
        for a, c, _ in BRIDGES:
            lo, hi = max(a, x0), min(c, x1)
            if lo >= hi or not (z0 <= RZ0 < z1):
                continue
            yd = Y - DECK * 256
            self.b.face(((lo * S, yd, RZ0 * S), (hi * S, yd, RZ0 * S), (hi * S, yd, RZ1 * S), (lo * S, yd, RZ1 * S)),
                        (0, 1, 0), 'stone')
            for pz in (133.5, 140.0, 146.5):                            # piers with cutwaters
                w = hi - lo - .5
                self.b.box((lo + hi) / 2, pz, w, 1.4, BED, DECK, 'stone')
                self.b.box((lo + hi) / 2, pz, w + .3, 1.7, WATER - .6, WATER + 1.2, 'cap')

    def promenade(self):
        """lamps, benches and shelters along the promenade (x 168..171)"""
        b, H = self.b, self.H
        x0, z0, x1, z1 = self.box
        if not (x0 <= 170 < x1):
            return
        for z in range(max(z0, 152), z1):
            if H.get((170, z)) != 0:
                continue
            if z % 6 == 2:
                self.lamp(170.7, z + .5, 0)
            if z % 12 == 8:
                b.box(170.45, z + .5, .5, 2.2, 0, .55, 'bark')
                b.box(170.75, z + .5, .1, 2.2, .55, 1.6, 'bark')
            if z % 24 == 20:                                            # a little shelter
                for dz in (-1.3, 1.3):
                    b.box(170.3, z + .5 + dz, .14, .14, 0, 4.5, 'iron')
                b.box(170.3, z + .5, 1.4, 3.2, 4.5, 4.9, 'green')

    def trees(self, sites):
        for x, z, h in sites:
            r = (int(x * 7) * 73856093 ^ int(z * 7) * 19349663) & 0xFFFF
            plant(self.b, self.tree, x, z, h, 1.3 + (r % 7) * .06, (r >> 3) % 628 / 100)

    # scenery
    def scenery(self, cells):
        b = self.b
        b.hd_mode = True
        try:
            self._scenery(b, set(cells))
        finally:
            b.hd_mode = False

    def _scenery(self, b, cells):
        water, land = set(), []
        for c in sorted(cells):
            hs = [ground_h(c[0], c[1]), ground_h(c[0] + 1, c[1]), ground_h(c[0], c[1] + 1), ground_h(c[0] + 1, c[1] + 1)]
            if max(hs) <= DEEP + 1e-6:
                water.add(c)
            else:
                land.append(c)
        done = set()
        for x, z in land:
            if (x, z) in done:
                continue
            two = x % 2 == 0 and z % 2 == 0 and all(c in cells and c not in water and c not in done
                                                    for c in rect(x, z, x + 2, z + 2))
            n = 2 if two else 1
            done.update(rect(x, z, x + n, z + n))
            h = lambda u, v: Y - round(ground_h(u, v) * 256)
            q = ((x * S, h(x, z + n), (z + n) * S), ((x + n) * S, h(x + n, z + n), (z + n) * S),
                 ((x + n) * S, h(x + n, z), z * S), (x * S, h(x, z), z * S))
            if ground_h(x + n / 2, z + n / 2) < WATER + 3:
                mat = 'bank'
            elif z < 80 or (x >= 100 and z < SOUTH):
                mat = 'grass'
            else:
                mat = 'field'
            b.face_hd(q, normal(q), mat)
        if water:
            self.water(water, sea=min(c[0] for c in water) >= BAY_X, hd_only=True)
        sites = []
        if TREE_EVERY:
            for x, z in land:
                r = (x * 73856093 ^ z * 19349663) & 0xFFFFFF
                if r % TREE_EVERY or x >= ESPL and z >= Z_END:
                    continue
                u, v = x + .2 + (r >> 8) % 7 / 10, z + .2 + (r >> 12) % 7 / 10
                hh = ground_h(u, v)
                if hh < 1 or abs(ground_h(u + 1, v) - hh) > 3 or abs(ground_h(u, v + 1) - hh) > 3:
                    continue
                sites.append((u, v, hh - .3))
        self.trees(sites)
        for x, z in land:                                               # hedgerows between the fields
            if z >= 80 and x < 12 and x % 8 == 3 and not RZ0 - 4 <= z < RZ1 + 4:
                hh = min(ground_h(x, z), ground_h(x + 1, z), ground_h(x, z + 1), ground_h(x + 1, z + 1))
                b.box(x + .5, z + .5, .7, 1.0, hh - .3, hh + 2.1, 'hedge')
            if z >= Z_END + 2 and z % 9 == 0 and x < ESPL:
                hh = min(ground_h(x, z), ground_h(x + 1, z), ground_h(x, z + 1), ground_h(x + 1, z + 1))
                b.box(x + .5, z + .5, 1.0, .7, hh - .3, hh + 2.1, 'hedge')


# ---------------------------------------------------------------- rooms
class Lazy(dict):
    def __missing__(self, k):
        return 0


def sector(r, x, z):
    ix, iz = x - r.x // S, z - r.z // S
    assert 0 <= ix < r.nx and 0 <= iz < r.nz
    return r.sectors[ix * r.nz + iz]


def fd_append(fd, funcs):
    at = len(fd)
    for k, (w, data) in enumerate(funcs):
        fd.append((w & 0x7FFF) | (0x8000 if k == len(funcs) - 1 else 0))
        fd.extend(data)
    return at


def fix_sectors(L, A, H, W):
    """the cells the reshape took out of H: walls, or the beach's sloped sand"""
    for ri, box in A.items():
        r = L.rooms[ri]
        for x, z in rect(*box):
            if (x, z) in H:
                continue
            s = sector(r, x, z)
            if (x, z) in W.beach:                                       # shore.py's sand: its plane
                b, tx, tz, _ = shore.plane(x, z)
                top = max(b, b + tx, b + tz, b + tx + tz)
                fd = fd_append(L.floordata, [(2, [((tz & 0xFF) << 8) | (tx & 0xFF)])]) if tx or tz else 0
                s[:] = [fd, 65535, 255, 10 - top, 255, SKY // 256]
            else:
                s[:] = [0, 65535, 255, -127, 255, -127]


def scenery_room(L, box):
    import trlev
    x, z, x1, z1 = box
    r = trlev.Room()
    r.x, r.z, r.nx, r.nz = (x - 1) * S, (z - 1) * S, x1 - x + 2, z1 - z + 2
    r.yt, r.yb, r.flags, r.ambient, r.alt = SKY, BED_Y, 0x100, 4400, -1
    for k in 'verts quads tris sprites portals statics lights sectors vattr vlight2'.split():
        setattr(r, k, [])
    r.sectors = [[0, 65535, 255, -127, 255, -127] for _ in range(r.nx * r.nz)]
    L.rooms.append(r)
    return r


def deepen(L, first):
    """rooms from `first` on reach the river bed: their bounds and the bottoms of their side portals"""
    for r in L.rooms[first:]:
        r.yb = max(r.yb, BED_Y)
        for p in r.portals:
            if p['normal'][1] == 0:
                p['verts'] = [(vx, BED_Y if vy == Y else vy, vz) for vx, vy, vz in p['verts']]


# ---------------------------------------------------------------- HD
PACK = '<i4f6i'
CLASSIC_ONLY = {}                       # room -> its quads only the classic renderer draws (the last ones)


def hd(T, L, rooms, H, factory):
    """as gray_city.hd, with any number of records a room: the faces (type 0, first; the tree bark joins them),
    foliage (type 7) and the water's additive layers (type 1, the blended range)"""
    import gray_city as g
    from interior import VDT
    b = T['blob']
    ni, nv = struct.unpack_from('<II', b)
    ix = np.frombuffer(b, '<u4', ni, 8).copy()
    vertices = np.frombuffer(b, VDT, nv, 8 + 4 * ni)
    assert len(b) == 8 + 4 * ni + nv * 20 and len(T['rooms']) == g.AVENUE + 1
    rec = T['rooms'][g.MARKET]
    head = struct.unpack(PACK, rec['r44'])
    a, c = head[5:7]
    old = ix[a:a + c].reshape(-1, 3)
    points = vertices['p'][old][:, :, :3]
    cap = (points[:, :, 0].min(1) >= 20 * S) & (points[:, :, 2].min(1) >= (15 * S - 112))
    assert cap.sum() == 1266 and head[8] == head[10] == 0
    keep = old[~cap].ravel()
    end = a + len(keep)
    ix[a:end] = keep
    ix[end:a + c] = 0
    rec['r44'] = struct.pack(PACK, *head[:5], a, len(keep), end, 0, end, 0)
    shore.cut(T, L, ix, vertices, PACK)                             # the bay replaces the base's sea there
    layer = T['ids'].index(1200) + 1
    sample_start = 24 * sum(r.nx * r.nz for r in L.rooms[:g.MARKET])
    sample = T['amb'][sample_start:sample_start + 24]
    sky = T['rooms'].pop()
    grid = np.zeros((260, 300), float)
    for (x, z), h in H.items():
        grid[x, z] = h
    lay = {n: i + 1 for i, n in enumerate(T['ids'])}
    parts = []                      # VDT arrays; their indices are made after one global unique
    plan = []                       # per room: {(type, params): [(part, local indices)]}
    for i, box in rooms.items():
        r = L.rooms[i]
        s = factory(r)
        s.mesh(i, box, H, None)
        v = s.bake(grid, layer)
        parts.append(v)
        quads = np.arange(len(v), dtype=np.int64).reshape(-1, 4)[:, [0, 1, 2, 0, 2, 3]].ravel()
        recs = {(0, (0.0, 0.0, 0.0, 0.0)): [(len(parts) - 1, quads)]}
        if len(s.hd_only):
            parts.append(s.hd_only)
            recs[0, (0.0, 0.0, 0.0, 0.0)].append(
                (len(parts) - 1, np.arange(len(s.hd_only), dtype=np.int64).reshape(-1, 4)[:, [0, 1, 2, 0, 2, 3]].ravel()))
        for rtype, params, V, I in s.extra:
            parts.append(V)
            recs.setdefault((rtype, tuple(params)), []).append((len(parts) - 1, I.astype(np.int64)))
        for P, tex, params, uv, col, *wave in s.blend:
            V = np.zeros(4, VDT)
            V['p'][:, :3] = np.round(np.array(P, float) - [r.x, 0, r.z])
            assert np.abs(np.array(P, float)[:, [0, 2]] - [r.x, r.z]).max() < 32767
            if wave:                                                    # how much each vertex heaves
                V['p'][:, 3] = np.round(np.clip(wave[0], 0, 1) * 32767)
            V['n'][:, :3] = (127, 0, 127)
            V['n'][:, 3] = lay[tex]
            V['c'][:, :3] = np.clip(np.round(col), 0, 255)
            u = np.clip(np.round(np.array(uv, float)), 0, 255).astype(np.uint8)
            V['l'][:, 3], V['c'][:, 3] = u[:, 0], u[:, 1]
            parts.append(V)
            recs.setdefault((1, tuple(params)), []).append((len(parts) - 1, np.array([0, 1, 2, 0, 2, 3], np.int64)))
        plan.append((i, r, recs))
    raw = np.concatenate(parts).view('V20')
    unique, remap = np.unique(raw, return_inverse=True)
    remap = remap.ravel()
    starts = np.cumsum([0] + [len(p) for p in parts])
    cursor = ni
    chunks = []
    for i, r, recs in plan:
        assert i == len(T['rooms'])
        packed = b''
        order = sorted(recs, key=lambda k: (k[0] != 0, k[0] == 1, k))
        for rtype, params in order:
            q = np.concatenate([remap[starts[p] + loc] for p, loc in recs[rtype, params]]).astype(np.int64) + nv
            chunks.append(q.astype('<u4'))
            if rtype == 1:
                packed += struct.pack(PACK, 1, *params, cursor, 0, cursor, 0, cursor, len(q))
            else:
                packed += struct.pack(PACK, rtype, *params, cursor, len(q), cursor + len(q), 0, cursor + len(q), 0)
            cursor += len(q)
        T['rooms'].append(dict(n44=len(order), r44=packed, flags=0, pad=0, m=0, r28=b''))
        T['amb'] += sample * (r.nx * r.nz)
        T['nsec'] += r.nx * r.nz
    T['rooms'].append(sky)
    T['blob'] = b''.join([struct.pack('<II', cursor, nv + len(unique)), ix.tobytes(), np.concatenate(chunks).tobytes(),
                          vertices.tobytes(), unique.tobytes()])
    return (cursor - ni) // 3


# ---------------------------------------------------------------- checks
def verify(out, A, H, W, scenery):
    """gray_city.verify for the reshaped district: serialized data, the first record of each room is its classic
    quads, floors where the collision is, every walkable street sector reachable on foot from the estate"""
    import trlev
    import trg
    import people
    import gray_city as g
    from interior import VDT
    L = trlev.read_level(out / 'GYM.PHD')
    T = trg.read_trg(out / 'GYM.TRG', False)
    R = L.rooms
    assert trlev.write_tr1(L) == (out / 'GYM.PHD').read_bytes()
    assert trg.write_trg(T) == (out / 'GYM.TRG').read_bytes()
    assert len(R) < 255 and len(T['rooms']) == len(R) + 1 and len(L.floordata) < 65536
    assert len(T['amb']) == T['nsec'] * 24 == sum(r.nx * r.nz for r in R) * 24
    assert len(T['ids']) <= 250
    assert 84 < len(L.items) < 256 and len(L.objtex) == 3772 and max(len(r.verts) for r in R) <= 4096
    assert sum(r['m'] for r in T['rooms']) == T['cnt1c']
    people.check_routes(L, say=lambda *args: None)
    b = T['blob']
    ni, nv = struct.unpack_from('<II', b)
    ix = np.frombuffer(b, '<u4', ni, 8)
    v = np.frombuffer(b, VDT, nv, 8 + 4 * ni)
    assert ix.max() < nv
    for ri in list(A) + list(scenery):
        r = R[ri]
        r44 = T['rooms'][ri]['r44']
        recs = [struct.unpack(PACK, r44[k:k + 44]) for k in range(0, len(r44), 44)]
        assert recs[0][0] == 0
        a, c = recs[0][5:7]
        nq = len(r.quads) - CLASSIC_ONLY.get(ri, 0)                    # the classic renderer's own coast is last
        assert len(r.quads) * 6 <= c                                    # (its HD twins collapsed to a point)
        m = v[ix[a:a + nq * 6]].reshape(-1, 6)
        qp = m['p'][:, [0, 1, 2, 5], :3].astype('i4')
        if nq:
            assert (qp == np.array(r.verts)[np.array(r.quads)[:nq, :4], :3]).all()
        for rec in recs:
            lo = rec[5] if rec[0] != 1 else rec[9]
            n = rec[6] + rec[8] + rec[10]
            assert n % 3 == 0 and lo + n <= ni
            assert not n or v['n'][ix[lo:lo + n], 3].min() > 0 and v['n'][ix[lo:lo + n], 3].max() <= len(T['ids'])
        if ri not in A:
            continue
        tops = {}
        for q in qp[m['n'][:, 0, 1] == 0]:
            x, y, z = q[0]
            u, _, z2 = q[2]
            if y % 256 or x % S or z % S or u % S or z2 % S:
                continue
            for p in rect((x + r.x) // S, (z2 + r.z) // S, (u + r.x) // S, (z + r.z) // S):
                tops[p] = y
        for p in rect(*A[ri]):
            if p in H:
                assert tops[p] == sector(r, *p)[3] * 256 == Y - 256 * H[p], (ri, p)
        for po in r.portals:
            assert any(k['room'] == ri for k in R[po['room']].portals)

    def step(i, x, z):
        r = R[i]
        u, w = x - r.x // S, z - r.z // S
        if not (0 <= u < r.nx and 0 <= w < r.nz):
            return None
        s = sector(r, x, z)
        if s[0] and (L.floordata[s[0]] & 31) == 1:
            j = L.floordata[s[0] + 1]
            if j not in (24, 101, 103, 104) and j < g.AVENUE:
                return None
            assert any(k['room'] == j for k in r.portals)
            i, s = j, sector(R[j], x, z)
        return (i, x, z) if s[3] == 10 and s[5] <= 6 else None
    start = (24, 28, 44)
    q = deque([start])
    seen = {start}
    while q:
        i, x, z = q.popleft()
        for dx, dz in g.CARD:
            dest = step(i, x + dx, z + dz)
            if not dest or dest[0] not in (24, 101, 103, 104) and dest[0] < g.AVENUE:
                continue
            if dest[0] != i:
                assert step(dest[0], x, z) == (i, x, z)
            if dest not in seen:
                q.append(dest)
                seen.add(dest)
    import green
    reachable = {(x, z) for i, x, z in seen if i >= g.AVENUE} - W.beach     # the sand's top row is level too
    foot = {p for p in reachable if green.walkable(*p)}             # the Church Green's foot, at street level
    assert foot and all(p[1] >= green.Z1 - 8 for p in foot), sorted(foot)[:10]     # only by the walk
    reachable -= foot
    assert reachable == {p for p in H if H[p] == 0}, (sorted({p for p in H if H[p] == 0} - reachable)[:20],
                                                      sorted(reachable - {p for p in H if H[p] == 0})[:20])
    for x, z in W.beach:                                            # the sand: shore.py's planes
        ri = block_at(A, x, z)
        s = sector(R[ri], x, z)
        b, tx, tz, err = shore.plane(x, z)
        assert s[3] == 10 - max(b, b + tx, b + tz, b + tx + tz) and abs(tx) <= 2 and abs(tz) <= 2, (x, z, s)
    return {'reachable': len(reachable), 'green_foot': len(foot), 'rooms': len(R), 'sectors': T['nsec'],
            'beach': len(W.beach),
            'max_new_vertices': max(len(r.verts) for r in R[g.AVENUE:]), 'items': len(L.items),
            'trees': sum(1 for r in R for st in r.statics if st[5] == TREE_STATIC)}
