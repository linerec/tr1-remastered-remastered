"""Church Green: the lawn between Westborough's south river walk and the churchyard on the hill.

The green (x 100..148, z 92..128; north is +z) climbs from the river walk (street level, z 128) to the
churchyard's north wall (z 91), where a gate (church.NORTH_GATE) lets Lara through. Its slope is the country's own
terrain along that wall (country.EX, EZ) scaled down to the walk, f(x, z) = (EX[x] + EZ[92]) * (128 - z) / 36,
in whole clicks at the sector corners, so it meets the churchyard and the fields west of it without a step. Each
sector's collision plane is the nearest whole-click tilt of its four corners (half a click off at most).

Four rooms, each inside the 16 bit coordinate reach, are joined to each other, to the churchyard, to the river
row's blocks and to Gray City's east blocks. West the green is a grassy bank above Gray City's east road (a brick
retaining face, open where it comes down to the walk), east a low wall over the bay (shore.py). A gravel walk runs from
the churchyard gate to Church Bridge, with lamps; trees stand on the grass. The rooms also draw what lies south
and east of them that no portal shows: the fields west of the churchyard, the coast and the bay (coastland's
height field, the sea at its level)."""
import math

import riverside as rv

S, Y, SKY = rv.S, rv.Y, rv.SKY
CY = 86                                     # the churchyard (country.py's room CY)
X0, X1, Z0, Z1 = 100, 148, 92, 128
SPLIT_X, SPLIT_Z = 130, 111
ROOMS = [(X0, Z0, SPLIT_X, SPLIT_Z), (SPLIT_X, Z0, X1, SPLIT_Z),     # south-west, south-east,
         (X0, SPLIT_Z, SPLIT_X, Z1), (SPLIT_X, SPLIT_Z, X1, Z1)]     # north-west, north-east
COAST = (132, 97)                           # x >= 132, z < 97: under the coast room (88); drawn, not walkable
PATH = [(119.5, 91.0), (119.5, 101.0), (133.5, 119.0), (133.5, 128.0)]   # the gate to Church Bridge
PATH_W = 1.05                               # cells whose centre is this near the walk's line are gravel
SCENERY = {0: [(100, 78, 106, 92)],                                   # the fields west of the churchyard
           1: [(133, 66, 160, 92), (X1, 92, 160, 96)]}                         # the coast (shore.py: the bay)


def e(x):
    import country
    return country.EX[min(max(x, 60), 140)] + country.EZ[92]


def hc(x, z):
    """corner height of the green, clicks above the street"""
    return int(round(e(x) * (Z1 - z) / (Z1 - Z0)))


def height(u, v):
    """the green's surface at a point (sectors): bilinear between the corners"""
    x, z = int(math.floor(u)), int(math.floor(v))
    fx, fz = u - x, v - z
    return ((hc(x, z) * (1 - fx) + hc(x + 1, z) * fx) * (1 - fz) +
            (hc(x, z + 1) * (1 - fx) + hc(x + 1, z + 1) * fx) * fz)


def walkable(x, z):
    return X0 <= x < X1 and Z0 <= z < Z1 and not (x >= COAST[0] and z < COAST[1])


def opens(q):
    """is a district edge toward cell q open (q walkable green that meets the street there)?"""
    x, z = q
    if not walkable(x, z):
        return False
    if z == Z1 - 1:                                                 # along the river walk
        return True
    return x == X0 and hc(X0, z) <= 1 and hc(X0, z + 1) <= 1          # the bank's foot by Gray City's road


def plane(x, z):
    """a sector's collision plane: (height at its (x, z) corner, x tilt, z tilt), whole clicks"""
    c00, c10, c01, c11 = hc(x, z), hc(x + 1, z), hc(x, z + 1), hc(x + 1, z + 1)
    tx = round(((c10 - c00) + (c11 - c01)) / 2)
    tz = round(((c01 - c00) + (c11 - c10)) / 2)
    b = round((c00 + (c10 - tx) + (c01 - tz) + (c11 - tx - tz)) / 4)
    return b, tx, tz


def path_dist(u, v):
    best = 1e9
    for (ax, az), (bx, bz) in zip(PATH, PATH[1:]):
        dx, dz = bx - ax, bz - az
        t = max(0.0, min(1.0, ((u - ax) * dx + (v - az) * dz) / (dx * dx + dz * dz)))
        best = min(best, math.hypot(u - ax - t * dx, v - az - t * dz))
    return best


# ---------------------------------------------------------------- rooms
def add_rooms(L, base, fds):
    """the green's rooms (indices base..base+3), their sectors and every portal; -> {index: interior box}"""
    import gray_city as g
    rooms = {}
    for k, box in enumerate(ROOMS):
        r = rv.scenery_room(L, box)
        for x, z in rv.rect(*box):
            if not walkable(x, z):
                continue
            b, tx, tz = plane(x, z)
            top = max(b, b + tx, b + tz, b + tx + tz)
            fd = rv.fd_append(L.floordata, [(2, [((tz & 0xFF) << 8) | (tx & 0xFF)])]) if tx or tz else 0
            rv.sector(r, x, z)[:] = [fd, 65535, 255, 10 - top, 255, SKY // 256]
        rooms[base + k] = box
    sw, se, nw, ne = sorted(rooms)
    cy = L.rooms[CY]
    bottom = cy.yb                                                  # the churchyard's floor is far above the street
    join(L, CY, sw, 1, Z0, 106, SPLIT_X, fds, (bottom, bottom))
    join(L, CY, se, 1, Z0, SPLIT_X, 133, fds, (bottom, bottom))
    join(L, sw, se, 0, SPLIT_X, Z0, SPLIT_Z, fds)
    join(L, sw, nw, 1, SPLIT_Z, X0, SPLIT_X, fds)
    join(L, se, ne, 1, SPLIT_Z, SPLIT_X, X1, fds)
    join(L, nw, ne, 0, SPLIT_X, SPLIT_Z, Z1, fds)
    for ri, (a, z, b, _) in [(136, (100, 128, 122, 152)), (137, (122, 128, 144, 152)), (138, (144, 128, 166, 152))]:
        for gi, (x, _, x1, _) in ((nw, ROOMS[2]), (ne, ROOMS[3])):
            lo, hi = max(a, x), min(b, x1)
            if lo < hi:
                join(L, gi, ri, 1, Z1, lo, hi, fds)
    gray = {g.section(3, 0): (80, 104), g.section(3, 1): (104, 128)}   # Gray City's east blocks
    for ri, (a, b) in gray.items():
        for gi, (_, z, _, z1) in ((sw, ROOMS[0]), (nw, ROOMS[2])):
            lo, hi = max(a, z), min(b, z1)
            if lo < hi:
                join(L, ri, gi, 0, X0, lo, hi, fds)
    return rooms


def join(L, left, right, axis, at, lo, hi, fds, bottom=(Y, Y)):
    """gray_city.portal_both with each side's own bottom"""
    from country import Country
    for (src, dst, side, offset), bot in zip([(left, right, 'E' if axis == 0 else 'N', 0),
                                              (right, left, 'W' if axis == 0 else 'S', -1)], bottom):
        r = L.rooms[src]
        if dst not in fds:
            fds[dst] = len(L.floordata)
            L.floordata.extend([0x8001, dst])
        for t in range(lo, hi):
            x, z = (at + offset, t) if axis == 0 else (t, at + offset)
            sec = rv.sector(r, x, z)
            assert sec == [0, 65535, 255, -127, 255, -127], (src, x, z, sec)
            sec[0] = fds[dst]
        Country.portal(r, dst, side, at * S, lo * S, hi * S, SKY, bot)


# ---------------------------------------------------------------- meshes
def yv(h):
    return Y - round(h * 256)


def face(b, q, n, mat, hd_only=False):
    """a face with the winding its normal n asks for (a triangle as a quad with a repeated corner: that corner
    goes last, so the first three span it)"""
    def side(p):
        a, c = [p[2][k] - p[0][k] for k in range(3)], [p[1][k] - p[0][k] for k in range(3)]
        x = (a[1] * c[2] - a[2] * c[1], a[2] * c[0] - a[0] * c[2], a[0] * c[1] - a[1] * c[0])
        return sum(u * m for u, m in zip(x, n))
    q = list(q)
    for _ in range(4):
        if side(q):
            break
        q = q[1:] + q[:1]
    if side(q) < 0:
        q = q[::-1]
        while not side(q):
            q = q[1:] + q[:1]
    (b.face_hd if hd_only else b.face)(tuple(q), n, mat)


def draw(b, X, k, box):
    """room k (0..3 in ROOMS) of the green, drawn into Borough surface b (its Extras X)"""
    x0, z0, x1, z1 = box
    for x, z in rv.rect(x0, z0, x1, z1):                            # the grass and the walk
        q = ((x * S, yv(hc(x, z + 1)), (z + 1) * S), ((x + 1) * S, yv(hc(x + 1, z + 1)), (z + 1) * S),
             ((x + 1) * S, yv(hc(x + 1, z)), z * S), (x * S, yv(hc(x, z)), z * S))
        b.face(q, rv.normal(q), 'court' if path_dist(x + .5, z + .5) <= PATH_W else 'grass')
    if x0 == X0:                                                    # the bank over Gray City's road
        for z in range(z0, z1):
            a, c = hc(X0, z), hc(X0, z + 1)
            if a or c:
                face(b, ((X0 * S, Y, z * S), (X0 * S, Y, (z + 1) * S), (X0 * S, yv(c), (z + 1) * S),
                         (X0 * S, yv(a), z * S)), (-1, 0, 0), 'brick2')
    if x1 == X1:                                                    # the cliff over the bay, a low wall on top
        WALL, IN = 1.3, X1 - .3                                     # its height (clicks), its inner face
        for z in range(z0, z1):
            if not walkable(X1 - 1, z):
                continue
            t0, t1 = hc(X1, z) + WALL, hc(X1, z + 1) + WALL
            face(b, ((X1 * S, yv(rv.WATER - 1), z * S), (X1 * S, yv(rv.WATER - 1), (z + 1) * S),
                     (X1 * S, yv(t1), (z + 1) * S), (X1 * S, yv(t0), z * S)), (1, 0, 0), 'stone')
            face(b, ((IN * S, yv(height(IN, z) - .2), z * S), (IN * S, yv(height(IN, z + 1) - .2), (z + 1) * S),
                     (IN * S, yv(t1), (z + 1) * S), (IN * S, yv(t0), z * S)), (-1, 0, 0), 'stone')
            q = ((IN * S, yv(t1), (z + 1) * S), (X1 * S, yv(t1), (z + 1) * S),
                 (X1 * S, yv(t0), z * S), (IN * S, yv(t0), z * S))
            b.face(q, rv.normal(q), 'cap')
    lamps, sites = [], []
    for (ax, az), (bx, bz) in zip(PATH, PATH[1:]):                 # lamps along the walk, every 7 sectors
        n = max(1, int(math.hypot(bx - ax, bz - az) // 7))
        for i in range(n):
            t = (i + .5) / n
            u, v = ax + (bx - ax) * t, az + (bz - az) * t
            d = math.hypot(bx - ax, bz - az)
            u, v = u + (bz - az) / d * 1.6, v - (bx - ax) / d * 1.6
            if x0 <= u < x1 and z0 <= v < z1:
                lamps.append((u, v))
    for u, v in lamps:
        X.lamp(u, v, height(u, v) - .2)
    for x, z in rv.rect(x0 + 1, z0 + 1, x1 - 1, z1 - 2):            # trees on the grass, a few sectors apart
        r = (x * 73856093 ^ z * 19349663) & 0xFFFFFF
        u, v = x + .2 + (r >> 8) % 7 / 10, z + .2 + (r >> 12) % 7 / 10
        if r % 11 or not walkable(x, z) or path_dist(u, v) < 3.2 or any(math.hypot(u - p, v - q) < 3.5
                                                                         for p, q, _ in sites):
            continue
        if any(math.hypot(u - p, v - q) < 2.5 for p, q in lamps):
            continue
        sites.append((u, v, height(u, v) - .3))
    X.trees(sites)
    scenery(b, X, SCENERY.get(k, []))


def scenery(b, X, rects):
    """ground no portal shows from here: coastland's field (country.H), the sea at its level"""
    import country
    hs = lambda cx, cz: 10 - country.H(cx, cz)                     # clicks above the street
    water = set()
    for x0, z0, x1, z1 in rects:
        for x, z in rv.rect(x0, z0, x1, z1):
            if X0 <= x < X1 and Z0 <= z < Z1 or 106 <= x < 133 and z < 92:     # the green, the churchyard
                continue
            c = [hs(x, z), hs(x + 1, z), hs(x, z + 1), hs(x + 1, z + 1)]
            if min(c) < rv.WATER:                                   # under the sea, or its shore
                water.add((x, z))
            if max(c) <= rv.WATER + .05:
                continue
            q = ((x * S, yv(c[2]), (z + 1) * S), ((x + 1) * S, yv(c[3]), (z + 1) * S),
                 ((x + 1) * S, yv(c[1]), z * S), (x * S, yv(c[0]), z * S))
            mat = 'sand' if min(c) < rv.WATER + 3 else 'stone' if max(c) - min(c) > 3 else 'grass'
            b.face_hd(q, rv.normal(q), mat)
    if water:
        X.water(water, sea=True, hd_only=True)


# ---------------------------------------------------------------- checks
def check(L):
    """on foot from the river walk up the green to the churchyard's north gate, no step over one click between
    sectors and no tilt that slides; the gate's sectors in the churchyard at the green's height"""
    from collections import deque
    import church
    import gray_city as g

    def at(x, z, u, v):
        b, tx, tz = plane(x, z)
        return b + tx * (u - x) + tz * (v - z)
    start = [(x, Z1 - 1) for x in range(X0, X1) if walkable(x, Z1 - 1)]
    seen, q = set(start), deque(start)
    while q:
        x, z = q.popleft()
        for dx, dz in g.CARD:
            n = (x + dx, z + dz)
            if n in seen or not walkable(*n):
                continue
            if dx:
                u = x + (dx > 0)
                pts = [(u, z), (u, z + 1)]
            else:
                v = z + (dz > 0)
                pts = [(x, v), (x + 1, v)]
            if max(abs(at(x, z, *p) - at(*n, *p)) for p in pts) <= 1:
                seen.add(n)
                q.append(n)
    tilt = max(max(abs(plane(x, z)[1]), abs(plane(x, z)[2])) for x, z in seen)
    assert tilt <= 2, tilt
    cy = L.rooms[CY]
    for gx in church.NORTH_GATE:
        assert (gx, Z0) in seen, gx
        s = rv.sector(cy, gx, Z0 - 1)
        assert s[3] != -127 and abs((10 - s[3]) - at(gx, Z0, gx + .5, Z0)) <= .5, (gx, s)
        ring = rv.sector(cy, gx, Z0)
        assert ring[0] and L.floordata[ring[0]] & 31 == 1 and L.floordata[ring[0] + 1] >= len(L.rooms) - 11, ring
    return {'green_cells': len(seen), 'green_walkable': sum(walkable(x, z) for x, z in rv.rect(X0, Z0, X1, Z1)),
            'green_max_tilt': tilt}
