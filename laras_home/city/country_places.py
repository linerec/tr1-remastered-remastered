"""The Haven, the mill valley and the coast, in metres of far. See tools/look/places_check.py."""
from collections import Counter, defaultdict
from dataclasses import dataclass
from math import atan2, ceil, cos, floor, hypot, pi, sin, tau
import random
import struct

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as nd
import shapely as g

import country_plan as C
import fit_far as F

BLOCK, SAIL, FLOW = 17, 18, 19
ASH, SAND, TILE, LEAD = (133, 127, 116), (187, 163, 123), (170, 78, 44), (83, 94, 98)
GLASS, DARK, CLAY = (92, 122, 130), (46, 48, 47), (109, 69, 54)
CREAM, CHALK, RED = (211, 197, 166), (239, 233, 219), (144, 74, 50)
BRICK, SLATE, WHITE, SEA = F.BRICK, F.SLATE, F.WHITE, F.SEA


PITS = ((-3440, 3590, 147, 128, 143), (-2070, -806, 130, 112, 156))


def shape(p):
    """Shape the west bank and the two sides of the fishing beck."""
    import west_bank  # JOY west
    west_bank.shape(p)
    x, y, z = p.T
    for a, b, width, depth, level in PITS:
        r = np.hypot((x-a)/width, (z-b)/depth)
        y[:] = np.minimum(y, level-9+np.maximum(0, r-.73)*130)
    k = (x > 1430) & (x < 2100) & (z > 2690) & (z < 3320) & (y > -4)
    a, b = x[k], z[k]
    bank = b-2990-.55*(a-1720)-11*np.sin((a-1700)/55)
    y[k] += (F.ease(1430, 1600, a)*F.ease(2100, 1900, a)*F.ease(2690, 2830, b)
             * F.ease(3320, 3180, b)*F.ease(-4, .5, y[k])*F.ease(6, 170, abs(bank))
             * (19+7*np.cos((a-1620)/85)))


def heights(m, points):
    """Batch version of Model.floor, on the actual stitched triangles."""
    xy = np.asarray(points).reshape(-1, 2)
    y = np.empty(len(xy))
    for start in range(0, len(xy), 4096):
        k = slice(start, start+4096)
        a, b, c = m.p[m.faces.query(xy[k], 16)[1]].transpose(2, 0, 1, 3)
        u, v = b-a, c-a
        x, z = (xy[k, None]-a[..., ::2]).transpose(2, 0, 1)
        d = u[..., 0]*v[..., 2]-u[..., 2]*v[..., 0]
        d[abs(d) < 1.e-10] = 1.e-10
        r, s = (x*v[..., 2]-z*v[..., 0])/d, (z*u[..., 0]-x*u[..., 2])/d
        i = np.minimum(np.minimum(r, s), 1-r-s).argmax(1)
        j = np.arange(len(i))
        y[k] = a[j, i, 1]+u[j, i, 1]*r[j, i]+v[j, i, 1]*s[j, i]
    return y.reshape(np.shape(points)[:-1])


def rect(x, z, w, d, angle=0):
    c, s = cos(angle), sin(angle)
    return [(x+i*w*c-j*d*s, z+i*w*s+j*d*c) for i, j in ((-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5))]


def tilt(col, step):
    return tuple(min(255, max(0, v+step)) for v in col)


def body(m, foot, bottom, eaves, colour, roof=0, slate=SLATE, kind=F.WALL, ridge=.5):
    """A closed gable at either end. Both roof pitches share their ridge, walls carry height above foot."""
    m.kind = kind
    lo = [m.vertex((x, bottom, z), colour) for x, z in foot]
    def wall(p, h):
        return m.vertex((p[0], h, p[1]), colour, tag=min(255, round((h-bottom)*(3 if kind == BLOCK else 4))))
    hi = [wall(p, eaves) for p in foot]
    m.join(lo, hi)
    top = [(x, eaves, z) for x, z in foot]
    if roof:
        ends = [(a+(c-a)*ridge, b+(d-b)*ridge) for (a, b), (c, d) in zip(foot[:2], foot[3:1:-1])]
        for j, p in enumerate(ends):
            m.t.append((hi[j], hi[3-j], wall(p, eaves+roof)))
        m.kind = F.ROOF
        row = [m.vertex(p, slate) for p in top]+[m.vertex((x, eaves+roof, z), slate) for x, z in ends]
        m.t.extend(tuple(row[j] for j in t) for t in ((0, 1, 5), (5, 4, 0), (4, 5, 2), (2, 3, 4)))
    else:
        m.kind = F.STONE
        m.face(top, slate)
    m.kind = F.STONE


class Mesh(F.Model):
    def __init__(self):
        self.v, self.t, self.runs = [], [], []
        self.kind = F.STONE

    def mark(self, x, z):
        self.runs.append((len(self.t), (floor(x/300), floor(z/300))))


class Levels:
    def __init__(self, m):
        self.begin = len(m.v)
        self.near, self.far = Mesh(), Mesh()

    def tiles(self, v, t, step, soft):
        first = self.begin+(v['kind'] == F.SOIL).sum()
        step[(t[:, 0] >= first) & (t[:, 0] < first+self.always)] = 300
        soft |= v['kind'][t[:, 0]] == FLOW

    @staticmethod
    def reach(kinds):
        return 160 if FLOW in kinds else 22 if SAIL in kinds else 0

    def pack(self, v, t, rows):
        """Insert the pairs between the solid and blended passes. Share one sphere, including stacks."""
        groups = defaultdict(lambda: [[], []])
        vs = [v]
        for level, mesh in enumerate((self.near, self.far)):
            add, tri = mesh.arrays()
            tri += sum(map(len, vs))
            vs.append(add)
            for (i, key), (j, _) in zip(mesh.runs, mesh.runs[1:]+[(len(tri), None)]):
                groups[key][level].append(tri[i:j])
        v = np.concatenate(vs)
        split = next((j for j, row in enumerate(rows) if row[-4] & 1), len(rows))
        start = struct.unpack_from('<I', rows[split], 16)[0] if split < len(rows) else t.size
        out, parts, first = rows[:split], [t[:start//3]], start
        for key, pair in sorted(groups.items()):
            pair = list(map(np.vstack, pair))
            p = v['p'][np.vstack(pair).ravel()]
            c = (p.min(0)+p.max(0))*.5
            r = np.linalg.norm(p-c, axis=1).max()+.01
            if len(pair[1])*3 > len(pair[0]):
                raise ValueError(('too many far triangles', key))
            for flag, tri in zip((2, 4), pair):
                out.append(struct.pack('<4fIII', *c, r, first, tri.size, flag))
                parts.append(tri)
                first += tri.size
        for row in rows[split:]:
            a, b, soft = struct.unpack_from('<III', row, 16)
            out.append(row[:16]+struct.pack('<III', a+first-start, b, soft))
        t = np.vstack(parts+[t[start//3:]])
        if len(v) > 1300000 or t.size > 7000000 or len(out) > 16384:
            raise ValueError('far full')
        return v, t, out


@dataclass
class House:
    town: str
    style: str
    row: int
    x: float
    z: float
    w: float
    d: float
    angle: float
    side: int
    high: float
    rise: float
    wall: tuple
    roof: tuple
    bottom: float = 0.
    eaves: float = 0.

    def corners(self):
        return rect(self.x, self.z, self.w, self.d, self.angle)

    def draw(self, m, single):
        body(m, self.corners(), self.bottom, self.eaves, self.wall, self.rise, self.roof)
        c, s = cos(self.angle), sin(self.angle)
        def piece(u, v, y, w, h, d, col):
            p = rect(self.x+c*u-s*v, self.z+s*u+c*v, w, d, self.angle)
            lo, hi = [[m.vertex((x, up, z), col) for x, z in p] for up in (y, y+h)]
            m.join(lo, hi)
            m.t.extend([(hi[0], hi[1], hi[2]), (hi[0], hi[2], hi[3])])
        fishing = self.style == 'bay'
        # Stacks straddle the ridge above party walls. Some cottages have two clay pots.
        for u in ([self.w*.5-.65] if self.w < 10 else [-self.w*.24, self.w*.24]):
            y = self.eaves+self.rise
            piece(u, 0, y-.85, .85, 2.1, 1.35, RED if self.wall != SAND else ASH)
            if single and self.style in ('mill', 'coast', 'row') and u > 0:
                piece(u, 0, y+1.25, 1.04, .27, 1.56, CLAY)
                if self.w < 10:
                    piece(u, .25, y+1.52, .39, .59, .39, TILE)
            if fishing or self.style == 'old':
                piece(u, 0, y+1.25, 1, .22, 1.5, CLAY)
                for j in (-.38, .38):
                    piece(u, j, y+1.47, .28, .56, .28, TILE)
        if fishing:
            # Rounded ridge tiles and a dark gutter make two fine lines along each stepped roof.
            piece(0, 0, self.eaves+self.rise-.08, self.w, .21, .33, tilt(self.roof, 22))
            v = -self.side*(self.d/2+.04)
            piece(0, v, self.eaves-.12, self.w, .15, .17, DARK)
            door = self.w*(.29 if int(self.x) % 2 else -.29)
            piece(door, v, self.bottom+.24, 1.12, 2.64, .13, CREAM)
            piece(door, v*1.02, self.bottom+.28, .93, 2.41, .13, (DARK, (53, 81, 81), RED)[int(self.z) % 3])
            piece(door, v*1.04, self.bottom+2.89, 1.37, .16, .52, LEAD)
            piece(-.47*self.w, v*1.02, self.bottom, .11, self.eaves-self.bottom, .12, DARK)
        if self.style in ('semi', 'bay', 'old'):
            # Paired projecting fronts, and little attic windows in the older seaward roofs.
            v = -self.side
            if self.style == 'semi':
                for u in (-.32*self.w, .32*self.w):
                    piece(u, v*(self.d*.5-.5), self.bottom, 2.6, self.eaves-self.bottom+.1, 1.9, CREAM)
                    piece(u, v*self.d*.5, self.eaves+.1, 2.8, .32, 1.2, self.roof)
            elif int(self.x+self.z) % 3:
                piece(0, v*self.d*.27, self.eaves+.25, 1.5, 1.55, 1.6, self.wall)
                piece(0, v*self.d*.27, self.eaves+1.8, 1.8, .19, 2, LEAD)
                piece(0, v*(self.d*.27+.81), self.eaves+.87, 1., .78, .07, DARK)


def terrace(levels, row):
    """One unbroken frontage per far body, split at a step, passage or change of pitch."""
    a, b = row[0], row[-1]
    for mesh in (levels.near, levels.far):
        mesh.mark(a.x, a.z)
    for h in row:
        h.draw(levels.near, len(row) == 1)
    p, q = a.corners(), b.corners()
    body(levels.far, [p[0], q[1], q[2], p[3]], min(h.bottom for h in row),
         sum(h.eaves for h in row)/len(row), a.wall, a.rise, a.roof)


# Frontage, depth, street width, distance back from kerb, average eaves, pitch rise.
STYLES = dict(row=(10.6, 9, 7, 1.6, 5.9, 2.8), old=(9.4, 10, 6, .95, 8.4, 3.5),
              semi=(13, 9, 7, 5.4, 5.8, 3.5), bay=(5.7, 7.2, 4, .85, 5.5, 2.6),
              mill=(16, 8.6, 6, 1.3, 5.8, 3), coast=(8.8, 7, 5, 2, 5.1, 2.7))


class Streets:
    def __init__(self, m, plan, stand, where):
        self.m, self.plan, self.levels = m, plan, Levels(m)
        self.rng = random.Random(1897)
        self.sites, self.roads, self.avenues, self.lots, self.groves = [], [], [], [], []
        self.houses, self.buildings = [], []
        self.kept = [g.Point(x, z).buffer(max(15, r+5)) for x, z, r in stand]
        for (x, z), w, d in zip(where.values(), (22, 560, 440, 59), (22, 214, 170, 30)):
            self.kept.append(g.Polygon(rect(x*F.M, z*F.M, w, d)))
        for r, path in plan['ways']:
            if len(path) > 1:
                self.roads.append(g.LineString(C.wander(g.get_coordinates(g.segmentize(g.LineString(path), 12))))
                                  .buffer((2, 3, 4.2)[r]))
        self.serial = 0

    def reserve(self, x, z, w, d, angle=0):
        self.sites.append(g.Polygon(rect(x, z, w, d, angle)))

    def park(self, x, z, radius, number):
        for j in range(number):
            a, r = self.rng.random()*tau, radius*self.rng.random()**.5
            self.groves.append((x+r*cos(a), z+r*sin(a), self.rng.uniform(7, 17)))

    def way(self, path, width=9, style=None, density=1):
        line = g.LineString(path)
        if line.length < 1:
            return
        # Keep the old village greens and the closes round the churches open.
        for region in self.clear.query(line, predicate='dwithin', distance=width/2):
            line = line.difference(self.clear.geometries[region].buffer(width/2+.1))
        for part in g.get_parts(line):
            if part.length < 9:
                continue
            points = np.asarray(part.coords)
            self.avenues.append((points, width))
            self.roads.append(part.buffer(width/2))
            if style:
                for a, b in zip(points, points[1:]):
                    if hypot(*(b-a)) > 7:
                        self.fronts(a, b, style, density)

    def fronts(self, a, b, style, density):
        rng = self.rng
        w, d, road, back, high, rise = STYLES[style]
        length = hypot(*(b-a))
        u, v = (b-a)/length
        angle = atan2(v, u)
        for side in (-1, 1):
            if style == 'mill':
                wall, tile = rng.choice((ASH, (124, 99, 76), (134, 117, 94))), rng.choice((SLATE, DARK, LEAD))
            elif style in ('coast', 'bay'):
                wall, tile = rng.choice((CHALK, CREAM, SAND, BRICK)), rng.choice((TILE, TILE, TILE, CLAY, SLATE))
            elif style == 'semi':
                wall, tile = rng.choice((BRICK, RED, CREAM)), rng.choice((CLAY, (125, 68, 51), SLATE))
            else:
                wall, tile = rng.choice((BRICK, RED, (129, 89, 69), SAND)), rng.choice((SLATE, SLATE, LEAD, CLAY))
            step = rng.uniform(.9, 1.14)
            gap = 3.6 if style == 'semi' else 2.3 if style == 'coast' else .01
            n = max(1, round((length-2)/(step*w+gap)))
            span = (length-2)/n
            if span-gap < .72*w:
                continue
            height = high+rng.uniform(-.3, .3)
            offset = road/2+back+d/2+rng.uniform(-.23, .45)
            for j in range(n):
                if j % (5 if style != 'old' else 3) == 0:
                    self.serial += 1
                if rng.random() > density:
                    self.serial += 1
                    continue
                along = 1+(j+.5)*span
                x, z = a[0]+u*along-v*offset*side, a[1]+v*along+u*offset*side
                change = style in ('bay', 'old', 'coast')
                col = rng.choice((CREAM, CHALK, BRICK, SAND, RED)) if change and rng.random() < .52 else wall
                top = tile if not change or rng.random() < .74 else rng.choice((SLATE, TILE, CLAY))
                e = height+rng.uniform(-.12, .12)+(rng.choice((-1, 0, 0, .6, 2.3)) if change else 0)
                self.lots.append(House(self.town, style, self.serial, x, z, span-gap, d, angle, side,
                                       e, rise, tilt(col, rng.randint(-10, 9)), tilt(top, rng.randint(-7, 7))))

    def district(self, style, corners, pitch, bow=0., density=1., cuts=()):
        """Two bounding lanes, streets between. Taper, fan and bow them with the contours."""
        a, b, c, d = np.array(corners, float)
        n = max(1, round((hypot(*(a-d))+hypot(*(b-c)))/(2*pitch)))
        rows = []
        for i in range(n+1):
            t = i/n
            p, q = a+(d-a)*t, b+(c-b)*t
            across = (q-p)/hypot(*(q-p))
            count = max(1, round(hypot(*(q-p))/(61 if style in ('semi', 'bay') else 122)))
            s = np.linspace(0, 1, count+1)[:, None]
            bend = bow*(1+.32*cos(pi*t))*4*s*(1-s)
            path = p+(q-p)*s+bend*np.array([-across[1], across[0]])
            rows.append(path)
            self.way(path, STYLES[style][2], style, density*(.74 if style == 'semi' and i in (0, n) else 1))
        for u in (0, *cuts, 1):
            self.way([p[round(u*(len(p)-1))] for p in rows], 5 if style == 'bay' else 8)

    def settle(self):
        lots = self.lots
        corners = np.array([h.corners() for h in lots])
        polys = g.polygons(corners)
        barrier = g.STRtree(self.roads+self.sites+self.kept)
        ok = np.ones(len(lots), bool)
        ok[barrier.query(polys, predicate='dwithin', distance=.51)[0]] = False
        x, z = corners.transpose(2, 0, 1)
        ok &= (C.dry(x, z, 4) | ((x > 2700) & (z < 1000))).all(1)
        ground = np.zeros((len(lots), 4))
        ground[ok] = heights(self.m, corners[ok])
        ok &= (ground.min(1) > .05) & (np.ptp(ground, axis=1) < 3.35)
        # Reserve even the projecting windows of a semi.
        front = corners.copy()
        for j in np.flatnonzero(ok):
            h = lots[j]
            if h.style == 'semi':
                if h.side == 1:
                    front[j, :2] += [sin(h.angle)*.51, -cos(h.angle)*.51]
                else:
                    front[j, 2:] += [-sin(h.angle)*.51, cos(h.angle)*.51]
        polys = g.polygons(front)
        i, j = g.STRtree(polys).query(polys, predicate='intersects')
        conflicts = defaultdict(list)
        for a, b in zip(i[i < j], j[i < j]):
            conflicts[a].append(b)
        row, count = [], Counter()
        for j, h in enumerate(lots):
            if not ok[j] or (h.style == 'bay' and count['Staithe'] >= 260):
                continue
            ok[conflicts[j]] = False
            h.bottom = float(ground[j].min())-.48
            h.eaves = float(ground[j].max())+h.high
            if row and (row[-1].row != h.row or abs(row[0].eaves-h.eaves) > 1.65
                        or hypot(row[-1].x-h.x, row[-1].z-h.z) > h.w+.1
                        or max(abs(a-b) for a, b in zip(row[0].roof, h.roof)) > 27):
                terrace(self.levels, row)
                row = []
            self.houses.append(h)
            count[h.town] += 1
            row.append(h)
        if row:
            terrace(self.levels, row)
        print('places', count, Counter(h.style for h in self.houses))

    def gardens(self):
        # Carry the streets into the same two maps as the country lanes and hedges.
        image = Image.new('L', (C.SIDE, C.SIDE))
        ink = ImageDraw.Draw(image)

        def px(p):
            return list(map(tuple, np.floor((np.array(p)-[C.X0, C.Z0])/C.CELL).astype(int)))
        for p, w in self.avenues:
            ink.line(px(p), 255, max(1, round(w/C.CELL)), joint='curve')
        for h in self.houses:
            ink.polygon(px(h.corners()), 94)
        street = np.array(image).T
        plots = nd.maximum_filter(street, 9) > 0
        for key, value in (('dark', 0), ('wood', 0), ('kind', 64), ('shade', 108)):
            self.plan[key][plots] = value
        self.plan['pale'] = np.maximum(self.plan['pale'], street)
        for p, w in self.avenues:
            line = g.LineString(p)
            for q in np.arange(7, line.length, self.rng.uniform(12, 23)):
                a, b = line.interpolate(q-1), line.interpolate(q+1)
                side = self.rng.choice((-1, 1))
                r = side*(w/2+self.rng.uniform(1.7, 16))/2
                self.groves.append((a.x-r*(b.y-a.y), a.y+r*(b.x-a.x), self.rng.uniform(6, 13)))
                if w >= 6 and self.rng.random() < .30:
                    self.m.dot(a.x, self.m.floor(a.x, a.y)+6, a.y, F.GOLD, size=2)
        for h in self.houses:
            if self.rng.random() < (.87 if h.style == 'semi' else .47):
                r = (h.d/2+self.rng.uniform(3, 8))*h.side
                self.groves.append((h.x-r*sin(h.angle), h.z+r*cos(h.angle), self.rng.uniform(6, 14)))
        trees = np.array(self.groves)
        obstacles = g.STRtree(self.roads+self.kept+self.buildings+[g.Polygon(h.corners()) for h in self.houses])
        free = np.ones(len(trees), bool)
        free[obstacles.query(g.points(trees[:, :2]), predicate='dwithin', distance=2)[0]] = False
        free &= heights(self.m, trees[:, :2]) > 0
        free &= (trees[:, 0] > -3800) | (trees[:, 1] < 3300)
        trees = trees[free]
        old = self.plan['trees']
        keep = np.ones(len(old), bool)
        new = g.STRtree(self.roads[len(self.plan['ways']):]+self.sites+[g.Polygon(h.corners()) for h in self.houses])
        keep[new.query(g.points(old[:, :2]), predicate='dwithin', distance=3)[0]] = False
        x, z = trees[:, :2].T
        near = np.hypot(np.maximum.reduce([-x, x-512*F.M, x*0]), np.maximum.reduce([-1512-z, z-1024*F.M, z*0])) < 1500
        self.plan['trees'] = np.vstack([old[keep], np.column_stack([trees[near], np.zeros(near.sum())])])
        distant = trees[~near]
        for (x, z, h), y in zip(distant, heights(self.m, distant[:, :2])):
            crown(self.levels, x, y, z, h, self.rng)
        print('tree rows', near.sum(), 'mesh crowns', len(distant))
        # Distant crowns survive the limit on individual hill trees.
        image = Image.new('L', image.size)
        ink = ImageDraw.Draw(image)
        for x, z in px(trees[:, :2]):
            ink.ellipse((x-1, z-1, x+1, z+1), 234)
        self.plan['wood'] = np.maximum(self.plan['wood'], np.asarray(image).T)
        print('street and park trees', len(trees), 'retained', keep.sum())


def ground_building(s, x, z, w, d, h, col, roof=0, angle=0, slate=SLATE, kind=BLOCK):
    p = rect(x, z, w, d, angle)
    y = heights(s.m, p)
    s.buildings.append(g.Polygon(p))
    body(s.m, p, y.min()-.6, y.max()+h, col, roof, slate, kind)
    return y.max()+h


def church(s, x, z, scale=1., great=False, twins=False):
    m = s.m
    a = -.13 if twins else .07
    c, t = cos(a), sin(a)
    s.reserve(x, z, 58*scale, 40*scale, a)
    s.park(x, z, 25*scale, 42)
    def pt(u, v):
        return x+scale*(c*u-t*v), z+scale*(t*u+c*v)
    def hall(u, v, w, d, h, rise):
        return ground_building(s, *pt(u, v), w*scale, d*scale, h*scale, SAND, rise*scale, a, LEAD, F.STONE)
    y = hall(0, 0, 42, 8.5, 10, 4)
    ground_building(s, *pt(4, 0), 24*scale, 9*scale, 9.6*scale, SAND, 4*scale, a+pi/2, LEAD, F.STONE)
    for sign in (-1, 1):
        hall(-4, sign*5.7, 31, 4, 5.6, 1.7)
        for u in range(-18, 12, 4):
            p, q = pt(u, sign*7.7)
            low = m.floor(p, q)-1
            m.block(p, low, q, .85*scale, y-low-3.5*scale, 1.7*scale, ASH, angle=a)
            if great:
                m.rod((p, y-4*scale, q), (pt(u, sign*4)[0], y-.5*scale, pt(u, sign*4)[1]), .38*scale, SAND)
            m.block(*xyz(pt(u, sign*4.29), y-3.4*scale), 1.55*scale, 2.7*scale, .14*scale, DARK, angle=a)
    towers = [(-19, -5, 5.7, 20), (-19, 5, 5.7, 20), (4, 0, 8.6, 25)] if twins else [
        (4, 0, 8.5, 29) if great else (-19, 0, 6.8, 19)]
    for u, v, w, h in towers:
        p, q = pt(u, v)
        top = hall(u, v, w, w, h, 0)
        for k in (h-5, h-1):
            m.block(p, top+(k-h)*scale, q, (w+.45)*scale, .52*scale, (w+.45)*scale, CREAM, angle=a)
        for i in (-1, 1):
            for j in (-1, 1):
                b, d = pt(u+i*(w/2-.34), v+j*(w/2-.34))
                m.block(b, y-2*scale, d, scale, top-y+4.3*scale, scale, SAND, angle=a)
                if great:
                    m.tower(b, d, [(top+2.3*scale, .67*scale), (top+4*scale, .03)], SAND, 5)
                for du, dv, rot in ((i*1.1, j*w/2, a), (j*w/2, i*1.1, a+pi/2)):
                    m.block(*xyz(pt(u+du, v+dv), top-4.3*scale), 1.23*scale, 2.6*scale, .12*scale, DARK, angle=rot)
        if not great:
            m.tower(p, q, [(top, 3.8*scale), (top+19*scale, .13)], SLATE, 8)
        m.dot(p, top+.5, q, F.GOLD, size=2)
        if great:
            for j in range(4):
                angle = a+j*pi/2
                centre = p+cos(angle)*w*scale*.502, q+sin(angle)*w*scale*.502
                for k in (-1, 1):
                    lancet(m, *centre, top-11*scale, angle, k*1.22*scale, 1.6*scale, 4.2*scale)
                for h in (5.5, 12.5):
                    m.block(p, top-h*scale, q, (w+.3)*scale, .27*scale, (w+.3)*scale, ASH, angle=a)
                if u < 0:
                    lancet(m, *centre, top-18*scale, angle, 0, 2.8*scale, 5*scale)
    if great:
        for sign in (-1, 1):
            for i in (-1, 0, 1):
                lancet(m, *pt(4, 12.02*sign), y-7*scale, a+sign*pi/2, i*2.24*scale, 1.86*scale, 6.8*scale)
            for u in range(-16, 12, 4):
                lancet(m, *pt(u, sign*7.72), y-8.7*scale, a+sign*pi/2, 0, 2.15*scale, 3.35*scale)
            lancet(m, *pt(sign*21.02, 0), y-8.6*scale, a+(pi if sign < 0 else 0), 0, 4.2*scale, 8.5*scale)


def xyz(point, y):
    return point[0], y, point[1]


def light(m, x, z, bottom, h):
    m.tower(x, z, [(bottom, 3.7), (bottom+h, 2.2), (bottom+h, 3), (bottom+h+.9, 3)], WHITE, 12)
    m.tower(x, z, [(bottom+h+.9, 1.6), (bottom+h+3.1, 1.6), (bottom+h+3.1, 2.3),
                   (bottom+h+4.7, .1)], RED, 12)
    m.dot(x, bottom+h+2, z, WHITE, F.BEACON, 4)


def haven(s):
    m = s.m
    church(s, 2560, 3955, 2.6, True, True)
    for x, z, scale in ((1885, 4405, 1.25), (2860, 4510, 1.1), (2140, 3800, 1), (2460, 4840, .9)):
        church(s, x, z, scale)
    s.reserve(2400, 4020, 92, 80)
    y = ground_building(s, 2400, 4020, 62, 23, 13, SAND, 5)
    m.block(2400, y-4, 4008, 11, 27, 11, SAND)
    for i in range(4):
        c, t = cos(i*pi/2), sin(i*pi/2)
        for r, paint in ((2.5, DARK), (2.17, CREAM)):
            m.face([(2400+c*5.56-t*r*cos(j*pi/8), y+18+r*sin(j*pi/8), 4008+t*5.56+c*r*cos(j*pi/8))
                    for j in range(16)], paint)
        for du, dv in ((.3, 1.85), (-1.2, -.27)):
            m.rod((2400+c*5.65, y+18, 4008+t*5.65), (2400+c*5.65-t*du, y+18+dv, 4008+t*5.65+c*du), .14, DARK)
    m.tower(2400, 4008, [(y+23, 8), (y+28, 3), (y+32, 3), (y+40, .25)], LEAD, 8)
    s.reserve(2490, 4074, 90, 71)
    for i in (-1, 0, 1):
        ground_building(s, 2490, 4074+13*i, 68, 13, 9, RED, 5, slate=GLASS if not i else SLATE)
    for i, (x, z) in enumerate(((2200, 4210), (2288, 4234), (2314, 4182), (2214, 4147), (2253, 4132),
                                 (2368, 4236), (2378, 4165))):
        w, d = (37, 21) if i % 2 else (23, 32)
        s.reserve(x, z, w+16, d+18, .18)
        top = ground_building(s, x, z, w, d, (6+i*3 % 5)*3.6, (ASH, GLASS, CREAM)[i % 3], angle=.18)
        m.block(x, top, z, 13, 3, 9, LEAD, angle=.18)
    # Three tower estates facing their own shared lawns.
    for i, (x, z) in enumerate(((1660, 4500), (1720, 4565), (1660, 4620), (2010, 4700),
                                 (2060, 4770), (3010, 4340), (3070, 4390), (3065, 4305))):
        a = (.31, .31, .31, -.49, -.49, .85, .85, .85)[i]
        s.reserve(x, z, 66, 52, a)
        s.park(x, z, 43, 22)
        top = ground_building(s, x, z, 32, 14, (12+i*4 % 7)*2.9, (182, 177, 163), angle=a, slate=ASH)
        m.block(x, top, z, 10, 3, 8, ASH, angle=a)
        m.block(x-7*sin(a), top-33, z+7*cos(a), 7, 37, 4, BRICK, angle=a)
        m.dot(x, top+4, z, (255, 67, 23), F.RED, 2)
    # A covered end, a lower open stand and two roofs pitched towards the pitch.
    x, z = 2620, 4600
    s.reserve(x, z, 176, 146)
    y = max(heights(m, rect(x, z, 154, 120)))+.4
    m.block(x, y-10, z, 150, 10, 116, (63, 111, 54))
    for sign in (-1, 1):
        m.block(x, y, z+sign*34, 105, .05, .38, WHITE)
        m.block(x+sign*52, y, z, .38, .05, 68, WHITE)
        m.block(x+sign*65, y, z, 18, 9, 89, RED, 3, pi/2)
        m.block(x, y, z+sign*49, 114, 11+sign*3, 18, RED, 3)
        for side in (-1, 1):
            p, q = x+sign*68, z+side*52
            m.rod((p, y, q), (p, y+34, q), .65, LEAD)
            m.block(p, y+34, q, 8, 4, 1.4, CHALK, angle=-sign*side*.72)
            m.dot(p, y+36, q, WHITE, size=4)
    m.block(x, y, z, .34, .05, 68, WHITE)
    for a in np.arange(32)*pi/16:
        m.block(x+9*cos(a), y, z+9*sin(a), .36, .06, 1.85, WHITE, angle=a)
    # The coal wharf runs out from the works, leaving a wet dock between two fingers.
    s.reserve(2190, 5158, 245, 132)
    for i in range(3):
        ground_building(s, 2114+i*53, 5150, 77, 38, 10, ASH, 5, pi/2, LEAD)
    for i, x in enumerate((1810, 1893)):
        z = 5064
        s.reserve(x, z, 77, 75)
        y = m.floor(x, z)
        m.tower(x, z, [(y-6, 29), (y+13+10*i, 29), (y+14+10*i, .1)], (95, 109, 99), 20)
        for j in range(16):
            a, b = j*pi/8, (j+1)*pi/8
            def post(t, h):
                return x+32*cos(t), y+h, z+32*sin(t)
            m.rod(post(a, -5), post(a, 35), .64, DARK)
            for h in (11, 22, 33):
                m.rod(post(a, h), post(b, h), .45, DARK)
                m.rod(post(a, h-11), post(b, h), .24, DARK)
    stack(m, 1970, 5078, 87)
    s.reserve(1970, 5078, 22, 22)
    m.block(2320, SEA-5, 5200, 220, 13, 88, ASH)
    for j, z in enumerate((5166, 5260)):
        m.block(2460, SEA-4, z, 324, 11.8, 33, ASH)
        for i in range(3):
            x = 2380+91*i
            sign = 1 if j == 0 else -1
            for dx in (-6, 6):
                for dz in (-5, 5):
                    m.rod((x+dx, 1, z+dz), (x, 17, z), 1.12, LEAD)
            m.block(x, 16, z, 8, 8, 10, TILE)
            m.rod((x, 21, z), (x, 50, z-5*sign), 1.4, TILE)
            tip = (x+8, 41+i*3, z+32*sign)
            m.rod((x, 20, z), tip, .88, TILE)
            m.block(x+2.5, 19, z+sign*4, 4, 4, 4.5, SAND)
            m.block(x+2.5, 20.6, z+sign*4, 4.1, 1.75, 4.6, DARK)
            prev = None
            for l in range(11):
                u = l/10
                p = x+8*u, 20+(tip[1]-20)*u, z+32*u*sign
                q = p[0], p[1]+2.65, p[2]
                r = q if l % 2 else p
                if prev is not None:
                    m.rod(prev, r, .24, TILE)
                prev = r
            m.rod((x, 22.65, z), q, .48, TILE)
            m.rod((x, 50, z-5*sign), tip, .4, DARK)
            m.rod(tip, (tip[0], 14, tip[2]), .22, DARK)
            m.dot(x, 51, z, F.GOLD, size=3)
        for k in range(10):
            # Two runs of freight leave the ends of the apron clear.
            for h in range(1+(k*3+j) % 4):
                m.block(2350+k*24, 1.85+h*2.52, z-sign*11, 12, 2.46, 2.5, (RED, GLASS, LEAD, CREAM)[(h+k+j) % 4])
    wall(m, [(2130, 3595), (2430, 3690), (2660, 3785), (2940, 3872), (3220, 3980), (3440, 3980)], 10, .8)
    light(m, 3440, 3980, .8, 13)
    wall(m, [(2070, 5340), (2380, 5380), (2770, 5330), (2890, 5230)], 11, .4)
    light(m, 2890, 5230, .4, 9)
    s.reserve(1860, 4600, 164, 158)
    s.park(1860, 4600, 95, 107)
    # Goal frames and club colours along the stands.
    x, z = 2620, 4600
    y = max(heights(m, rect(x, z, 154, 120)))+.4
    for sign in (-1, 1):
        m.block(x+sign*55, y, z, 4, 2.5, 7.4, CHALK)
        m.block(x+sign*54.9, y, z, 4.3, 2.22, 7., DARK)
        for k in range(14):
            m.block(x-52+8*k, y+10+sign*3, z+sign*39.9, 8, 1.3, .42, WHITE if k%2 else RED)


def wall(m, path, width, top):
    for (x, z), (u, v) in zip(path, path[1:]):
        angle = atan2(v-z, u-x)
        length = hypot(u-x, v-z)
        m.block((x+u)/2, SEA-5, (z+v)/2, length+1, top-SEA+5, width, ASH, angle=angle)
        m.block((x+u)/2, top, (z+v)/2, length+1, .45, width+.4, F.STONE_GREY, angle=angle)


def stack(m, x, z, h):
    y = m.floor(x, z)+h
    m.tower(x, z, [(y-h-4, 5), (y-h+9, 5), (y-h+10, 3.8), (y-4, 2.25),
                   (y-3, 2.76), (y, 2.76), (y+.3, 2.1, DARK)], RED, 12)
    m.dot(x, y+.3, z, (255, 60, 31), F.RED, 2)


def staithe(s):
    m = s.m
    church(s, 1996, 2832, .84)
    s.reserve(1670, 3105, 69, 44, -.42)
    top = ground_building(s, 1670, 3105, 43, 15, 13, CHALK, 5, -.42)
    for i in (-1, 1):
        x, z = 1670+i*17, 3105-i*7.5
        m.tower(x, z, [(top-12, 4), (top+3, 4)], WHITE, 8)
        m.tower(x, z, [(top+3, 4.4), (top+10, .1)], SLATE, 8)
    wall(m, [(1740, 3085), (1792, 3116), (1880, 3118), (1910, 3101)], 7, -.9)
    wall(m, [(1874, 2977), (1932, 3047), (1935, 3084)], 8, -.55)
    wall(m, [(1740, 3085), (1815, 3027), (1874, 2977)], 9, -.6)
    light(m, 1935, 3084, -.2, 5)
    for i in range(15):
        x, z = 1810+27*(i % 4)+s.rng.uniform(-6, 6), 3098-19*(i//4)+s.rng.uniform(-6, 6)
        if x < C.R.coast(z)+12:
            continue
        a = -.84+s.rng.random()*1.9
        def at(u, v, h):
            return (x+u*cos(a)-v*sin(a), SEA+h, z+u*sin(a)+v*cos(a))
        outline = [(-5, -1.6), (2, -2), (6, 0), (2, 2), (-5, 1.6)]
        col = (RED, (51, 97, 125), WHITE, (51, 89, 80))[i % 4]
        rings = [[m.vertex(at(u*r, v*r, h), col) for u, v in outline] for r, h in ((.7, -.8), (1, 1.4))]
        m.join(*rings)
        m.face([at(u, v, 1.4) for u, v in outline], SAND)
        m.block(*at(-1.8, 0, 1.4), 3, 1.8, 2.6, WHITE, angle=a)
        m.block(*at(-1.8, 0, 2.5), 3.1, .5, 2.7, DARK, angle=a)
        m.rod(at(1, 0, 1), at(1, 0, 7+i % 4), .13, ASH)
        m.rod(at(1, 0, 6), at(-3, 0, 4), .12, DARK)
        m.rod(at(1, 0, 6), at(5, 0, 1.4), .05, ASH)
        m.block(*at(-1.8, 0, 3.2), 3.4, .2, 2.9, col, angle=a)
        if i % 3 == 0:
            m.face([at(1, 0, 7), at(-.9, 0, 6.5), at(1, 0, 6.1)], TILE)
        for j in range(3):
            m.block(*at(2, j*.62-.65, 1.4), 1, .58, .61, CLAY, angle=a)
    # The beck winds out under the last houses. Stone steps pick up a lane at each bend.
    s.reserve(1819, 3036, 49, 17, -.65)
    # Bollards and dressed stone courses facing into the basin.
    for path in ([(1740, 3085), (1792, 3116), (1880, 3118), (1910, 3101)],
                 [(1874, 2977), (1932, 3047), (1935, 3084)]):
        line = g.LineString(path)
        for j in np.arange(7, line.length, 10):
            p = line.interpolate(j)
            m.tower(p.x, p.y, [(-1, .34), (.61, .34), (.66, .54), (.9, .54)], DARK, 6)
        for a, b in zip(path, path[1:]):
            for side in (-1, 1):
                dx, dz = np.subtract(b, a)
                n = np.array([-dz, dx])*side*3.5/hypot(dx, dz)
                m.rod(xyz(a+n, -.28), xyz(b+n, -.28), .32, SAND)
    for j in range(17):
        m.block(1795+j*1.65, .8-j*.3, 3038+j*1.5, 2.5, .42, 4, ASH, angle=.74)


def alderton(s):
    m = s.m
    church(s, -6100, 1940, 2.14, True)
    for j, (x, z) in enumerate(((-6160, 1762), (-5960, 1772), (-5430, 1784), (-5200, 1205))):
        s.reserve(x, z, 136, 103)
        y = ground_building(s, x, z-20, 96, 22, 16+4*(j % 2), (127, 83, 63), 2, slate=LEAD)
        m.block(x-43, y-7, z-21, 11, 14, 13, RED)
        foot = heights(m, rect(x, z+16, 94, 48))
        for k in range(6):
            s.buildings.append(g.Polygon(rect(x, z-4+8*k, 94, 8)))
            body(m, rect(x, z-4+8*k, 94, 8), foot.min()-.4, foot.max()+6, RED, 4, LEAD, BLOCK, .9)
            m.face([(x+dx, foot.max()+up, z-4+8*k+dz) for dx, dz, up in
                    ((-47, 3.24, 10), (47, 3.24, 10), (47, 4.04, 6), (-47, 4.04, 6))], GLASS)
        for i in (-1, 1):
            stack(m, x+i*57, z+19*i, 46+(j*11+i*5) % 34)
    s.reserve(-5605, 1984, 24, 24)
    stack(m, -5605, 1984, 71)
    x, z = -5350, 2345
    y = m.floor(x, z)
    s.reserve(x, z, 40, 40)
    for j in range(3):
        m.block(x, y-5+4*j, z, 18-j*4, 4, 18-j*4, ASH)
    m.tower(x, z, [(y+7, 5), (y+32, 3), (y+42, .05)], SAND, 4)
    # Fourteen clear spans over the tidal river.
    x, z = -5510, 1480
    s.reserve(x, z, 16, 365)
    for j in range(15):
        q = z-175+j*25
        m.block(x, SEA-6, q, 10, 31-SEA, 4, RED)
        if j == 14:
            break
        for i in range(10):
            def arch(k):
                return q+12.5-10.5*cos(k*pi/10), 14+10.5*sin(k*pi/10)
            (a, b), (c, d) = arch(i), arch(i+1)
            for dx in (-5, 5):
                m.face([(x+dx, b, a), (x+dx, d, c), (x+dx, 26, c), (x+dx, 26, a)], BRICK)
            m.face([(x-5, b, a), (x-5, d, c), (x+5, d, c), (x+5, b, a)], DARK)
    m.block(x, 25, z, 11, 2, 350, ASH)
    for i in (-1, 1):
        m.block(x+i*5, 27, z, 1, 1, 350, BRICK)


def lanes(s):
    s.clear = g.STRtree(s.sites+s.kept)
    s.town = 'Staithe'
    s.way([(1450, 2775), (1560, 2840), (1600, 2910), (1685, 2965), (1765, 3002), (1811, 3031)], 5, 'bay')
    s.way([(1610, 3165), (1608, 3098), (1635, 3080), (1700, 3030), (1765, 3002), (1860, 2940), (2010, 2840), (2160, 2641)], 5)
    for corners in ([(1665, 2960), (1807, 3028), (1857, 2966), (1725, 2890)],
                    [(1663, 2964), (1807, 3034), (1735, 3080), (1603, 3029)]):
        s.district('bay', corners, 25, 8)
    s.way([(1603, 3029), (1565, 2992), (1548, 2950), (1486, 2936)], 4, 'bay')
    s.way([(1725, 2890), (1808, 2886), (1900, 2925), (1960, 2865)], 4, 'bay')
    s.town = 'Island'
    s.district('coast', [(2984, 175), (3120, 219), (3095, 297), (2974, 274)], 33, 9, .91)
    s.way([(2997, 271), (3020, 350), (3060, 495)], 4, 'coast', .42)
    s.way([(3118, 212), (3186, 50), (3218, -132), (3325, -333)], 4)
    s.town = 'Alderton'
    for corners, pitch in (([(-6470, 1685), (-6020, 1800), (-6040, 2040), (-6350, 1910)], 40),
                           ([(-6020, 1800), (-5715, 1850), (-5680, 2250), (-5940, 2140)], 40),
                           ([(-5715, 1850), (-5220, 1770), (-5230, 2070), (-5670, 2150)], 39),
                           ([(-6320, 1190), (-5910, 1150), (-5920, 1350), (-6390, 1320)], 40),
                           ([(-5910, 1150), (-5220, 1090), (-5240, 1290), (-5910, 1280)], 40)):
        s.district('mill', corners, pitch, 12, .96, (.33, .67))
    s.way([(-6410, 1660), (-6040, 1790), (-5705, 1855), (-5300, 1860), (-5060, 1930)])
    s.town = 'Haven'
    # Dock Road and a promenade linked back to the market at either end.
    s.way([(1570, 5160), (1800, 5112), (2040, 5110), (2090, 5025), (2180, 4890)], 10)
    s.way([(2100, 4820), (2110, 4950), (2010, 5040), (2040, 5110), (2090, 5260)], 9)
    s.way([(2180, 4890), (2420, 4970), (2570, 4990)], 9, 'row')
    s.way([(2050, 3610), (2250, 3680), (2370, 3745), (2570, 3822), (2810, 3900),
           (3070, 4015), (3230, 4070), (3350, 4160)], 9, 'old')
    for path in (
            [(1360, 3240), (1560, 3570), (1880, 3790), (2165, 3905), (2370, 3900), (2705, 3985), (3080, 4120), (3470, 4310)],
            [(1420, 4080), (1760, 4000), (2040, 4020), (2170, 4070), (2460, 4150), (2740, 4140), (3070, 4120)],
            [(1510, 4700), (1755, 4370), (2035, 4260), (2180, 4090), (2300, 3920), (2370, 3745)],
            [(1570, 5160), (1910, 4925), (2100, 4820), (2170, 4460), (2180, 4090)],
            [(1610, 4190), (2040, 4260), (2330, 4320), (2670, 4330), (3070, 4520), (3390, 4560)],
            [(2160, 5120), (2100, 4820), (2440, 4650), (2670, 4330), (2730, 4150), (2705, 3985)],
            [(1470, 3760), (1760, 4000), (1915, 4180), (2040, 4260), (2220, 4600), (2480, 4830), (2690, 4940)]):
        s.way(path, 11, 'row')
    for corners in ([(2170, 3900), (2370, 3900), (2460, 4150), (2170, 4070)],
                    [(2370, 3900), (2705, 3985), (2740, 4140), (2460, 4150)],
                    [(2250, 3680), (2530, 3790), (2900, 4050), (2370, 3900)],
                    [(2705, 3985), (3070, 4120), (2980, 4280), (2740, 4140)]):
        s.district('old', corners, 36, 11, .99, (.5,))
    for corners in ([(1480, 3780), (1880, 3790), (1760, 4000), (1420, 4080)],
                    [(1880, 3790), (2165, 3905), (2170, 4070), (1760, 4000)],
                    [(1420, 4080), (1760, 4000), (1915, 4180), (1480, 4260)],
                    [(1760, 4000), (2170, 4070), (2040, 4260), (1915, 4180)],
                    [(1480, 4260), (1915, 4180), (2040, 4460), (1540, 4490)],
                    [(1915, 4180), (2170, 4070), (2170, 4460), (2040, 4460)],
                    [(1560, 4490), (2040, 4460), (2110, 4760), (1570, 4860)],
                    [(2170, 4070), (2460, 4150), (2490, 4480), (2170, 4460)],
                    [(2460, 4150), (2740, 4140), (2670, 4330), (2480, 4480)],
                    [(2170, 4460), (2490, 4480), (2440, 4650), (2100, 4820)],
                    [(2100, 4820), (2440, 4650), (2690, 4940), (2200, 5010)],
                    [(2740, 4140), (3140, 4240), (3070, 4520), (2670, 4330)],
                    [(2670, 4330), (3070, 4520), (2880, 4780), (2440, 4650)]):
        s.district('row', corners, 36, -14, .98, (.34, .67))
    for corners in ([(1240, 3770), (1480, 3780), (1540, 4490), (1200, 4310)],
                    [(1200, 4310), (1540, 4490), (1570, 4860), (1110, 4720)],
                    [(1350, 4840), (1910, 4790), (1870, 4990), (1430, 5100)],
                    [(1410, 3520), (1780, 3570), (1880, 3790), (1240, 3770)],
                    [(1780, 3570), (2290, 3700), (2180, 3910), (1880, 3790)],
                    [(2480, 4480), (2880, 4780), (2680, 4930), (2440, 4650)],
                    [(2880, 4780), (3070, 4520), (3370, 4570), (3060, 4760)],
                    [(3070, 4120), (3360, 4160), (3390, 4560), (3070, 4520)],
                    [(3360, 4160), (3550, 4270), (3470, 4510), (3390, 4560)]):
        s.district('semi', corners, 54, 39, .91, (.5,))
    for path in ([(1300, 4190), (1060, 4160), (925, 4270), (842, 4629)],
                 [(1330, 3915), (1180, 3800), (1010, 3460), (1170, 3120)],
                 [(1400, 4760), (1390, 4950), (1320, 5120), (1190, 5250)]):
        for j, (a, b) in enumerate(zip(path, path[1:])):
            s.way([a, b], 7, 'semi', .83-.27*j)


def make(m, plan, stand, where, audit=None):
    s = Streets(m, plan, stand, where)
    haven(s)
    staithe(s)
    alderton(s)
    island(s)
    uplands(s)
    routes(s)
    lanes(s)
    s.settle()
    paving(s)
    s.gardens()
    import west_bank  # JOY west
    west_bank.build(s)
    levels = s.levels
    levels.always = len(m.v)-levels.begin
    nv = levels.always+len(levels.near.v)+len(levels.far.v)
    print('places vertices', nv, 'fixed', levels.always, 'triangles near/far', len(levels.near.t), len(levels.far.t))
    if audit:
        audit(s)
    if nv > 600000 or len(levels.far.t)*3 > len(levels.near.t):
        raise ValueError('places too large')
    return levels


def traffic(m, p, a, b, distance, sort, density):
    """Little endian payload. Every quad stays at the start until the painter moves it."""
    dx, dz, dy = b-a
    length = hypot(dx, dz)
    heading = round(atan2(dx, dz)*256/tau) % 256
    climb = 128+round(508*dy/length)
    word = round(distance*2)+(round(length/2) << 16)
    # A 60 m bridge bay may measure one floating point step over 60.
    for k in range(ceil(round(length, 6)/60)+1):
        i = len(m.v)
        for corner in range(4):
            m.v.append((p, (word & 255, word >> 8 & 255, word >> 16), k,
                        (heading, climb, density*16+sort*4+corner), FLOW))
        m.t.extend([(i, i+1, i+2), (i, i+2, i+3)])


def deck(m, path, w, col, train=False, cars=False):
    """Graded formation with retaining faces, piers in the deeper valleys. x,z,height."""
    p = np.asarray(path, float)
    normal = np.gradient(p[:, :2], axis=0)
    normal = normal[:, ::-1]*[-1, 1]/np.linalg.norm(normal, axis=1)[:, None]
    y = heights(m, p[:, :2])
    distance = 0.
    for j, (a, b) in enumerate(zip(p, p[1:])):
        length = hypot(*(b-a)[:2])
        if length < .25:
            continue
        def at(i, offset, lift=0):
            x, z, h = p[j+i]
            u, v = normal[j+i]
            return x+u*offset, h+lift, z+v*offset
        def strip(lo, hi, up, paint):
            m.face([at(0, lo, up), at(0, hi, up), at(1, hi, up), at(1, lo, up)], paint)
        strip(-w, w, 0, col)
        bridge = abs(a[0]+1170*F.M) < 1 and abs(a[1]-C.R.river(-1170*F.M)) < 630
        arch = train and abs(a[0]+5510) < 1 and 1305 < a[1] <= 1655
        if not bridge and not arch:
            tall = a[2]-y[j] > 11 or (length < 50 and not cars and not train and a[2]-y[j] > 6)
            for sign in (-1, 1):
                d = sign*w
                if tall:
                    m.face([at(0, d), at(1, d), at(1, d, -2), at(0, d, -2)], ASH)
                else:
                    foot = d+sign*(2 if train else 5)
                    m.face([at(0, d), at(1, d), at(1, foot, -16), at(0, foot, -16)], (99, 108, 72))
            if tall and length > 10:
                m.block(a[0], y[j]-4, a[1], w, a[2]-y[j]+3.9, 3.7, ASH, angle=atan2(normal[j, 1], normal[j, 0]))
        if train:
            for d in (-2.9, -1.4, 1.4, 2.9):
                strip(d-.12, d+.12, .14, DARK)
            traffic(m, at(0, 0, .4), a, b, distance, 2, 15)
        elif cars:
            strip(-1., 1., .08, ASH)
            for sign in (-1, 1):
                strip(sign*(w-1), sign*(w-.74), .07, CREAM)
                strip(sign*5, sign*5.18, .07, ASH)
            for sort in range(2):
                traffic(m, at(0, 0, .25), a, b, distance, sort, 14 if distance < 3700 else 9)
            if distance < 2900 and j % 2 == 0 and min(abs(a[0]-x) for x in (824, -1181)) > 17:
                m.rod(at(0, 0), at(0, 0, 11), .17, ASH)
                m.rod(at(0, -3, 11), at(0, 3, 11), .2, ASH)
                for sign in (-1, 1):
                    m.dot(*at(0, sign*3, 11), F.GOLD, size=3)
        distance += length


def curve(points, step=33):
    q = np.array(points, float)
    for _ in range(3):
        mid = .75*q[:-1]+.25*q[1:], .25*q[:-1]+.75*q[1:]
        q = np.vstack([q[0], np.stack(mid, axis=1).reshape(-1, 3), q[-1]])
    d = np.r_[0., np.cumsum(np.linalg.norm(np.diff(q[:, :2], axis=0), axis=1))]
    r = np.linspace(0, d[-1], ceil(d[-1]/step)+1)
    return np.column_stack([np.interp(r, d, a) for a in q.T])


def junction(s, path, x):
    # A dumbbell junction with an overbridge and a slip to each side of the roundabouts.
    m = s.m
    j = abs(path[:, 0]-x).argmin()
    centre = path[j]
    u = path[j+1, :2]-path[j-1, :2]
    u = u/np.linalg.norm(u)
    v = np.array([-u[1], u[0]])
    def point(d, h):
        return (*centre[:2]+d*v, centre[2]+h)
    def ramp(pts, w):
        deck(m, pts, w, SLATE)
        s.roads.append(g.LineString(np.array(pts)[:, :2]).buffer(w+.5))
    ramp([point(i, 8) for i in (-44, -20, 20, 44)], 4.8)
    links = ((787, 3944), (1110, 3439)) if x > 0 else ((-1002, 2718), (-1410, 2092))
    for sign in (-1, 1):
        p = np.array(point(59*sign, 8))
        end = links[int(sign > 0)]
        tie = curve([point(74*sign, 8), point(170*sign, 4), (*end, m.floor(*end)+.4)], 25)
        tie[:, 2] = np.maximum(tie[:, 2], heights(m, tie[:, :2])+.35)
        ramp(tie, 4.8)
        ramp([p+[17*cos(t), 17*sin(t), .05] for t in np.linspace(0, tau, 17)], 3.9)
        m.tower(p[0], p[1], [(m.floor(*p[:2])-2, 28, ASH), (p[2]-1.3, 18), (p[2]+.5, 14, (82, 103, 52))], ASH, 16)
        m.tower(p[0], p[1], [(p[2], 12), (p[2]+2, 6)], (82, 103, 52), 16)
        for direction in (-1, 1):
            a, b = path[j+direction*6], path[j+direction*3]
            ramp(curve([a+[*v*8*sign, .1], b+[*v*23*sign, 4], p+[*u*33*direction, 0],
                        p+[*u*17*direction, 0]], 15), 3)


def routes(s):
    x, z = -1170*F.M, float(C.R.river(-1170*F.M))
    road = np.vstack([curve([(1590, 3940, 9), (1250, 3920, 17), (980, 3650, 9), (400, 3110, 10),
                             (-50, 2900, 6), (-440, 2510, 26), (-960, 2360, 29), (-1590, 2390, 17),
                             (-2050, 2570, 45), (-2520, 2430, 36), (x, z+790, 36), (x, z+630, 36.2)]),
                      [(x, q, 36.2) for q in np.linspace(z+630, z-630, 22)[1:-1]],
                      curve([(x, z-630, 36.2), (-2620, 840, 37), (-2690, 590, 40), (-2950, 247, 53), (-3150, 80, 75),
                             (-3160, -270, 88), (-3240, -620, 100), (-3530, -853, 109),
                             (-3870, -1030, 105), (-3970, -1540, 116), (-4200, -1770, 127),
                             (-4670, -1590, 147), (-4910, -1650, 150), (-5250, -2250, 175)])])
    rail = np.vstack([curve([(1430, 2220, 6), (1490, 2490, 13), (1470, 2850, 8), (1480, 3170, 17),
                             (1600, 3450, 11), (1860, 3780, 15), (2120, 4020, 14), (2130, 4290, 15),
                             (2050, 4490, 22), (1820, 4780, 36), (1320, 4730, 17), (1100, 4280, 13), (740, 3980, 19),
                             (0, 3760, 17), (-760, 3300, 15), (-1420, 2940, 36), (-1920, 2620, 44),
                             (-2370, 2370, 27), (-2910, 1990, 12), (-3370, 1990, 27), (-3610, 2130, 34),
                             (-3930, 2270, 19), (-4390, 2380, 18), (-4730, 2130, 30), (-5070, 1890, 35),
                             (-5310, 1702, 27.2), (-5510, 1695, 27.2), (-5510, 1655, 27.2)]),
                      [(-5510, q, 27.2) for q in range(1620, 1305, -35)],
                      curve([(-5510, 1305, 27.2), (-5510, 1250, 27.2), (-5570, 1210, 28),
                             (-6000, 1260, 36), (-6530, 1210, 41)])])
    for path, w, train in ((road, 10, False), (rail, 4.5, True)):
        # Lift short cuttings to clear the mesh. Spread each crest over the approaches.
        # The last south-west reach enters a tunnel under the moor.
        n = len(path) if train else np.flatnonzero(path[:, 0] < -4920)[0]
        q = path[:n, :2]
        along = np.gradient(q, axis=0)
        offset = along[:, ::-1]*[-w, w]/np.linalg.norm(along, axis=1)[:, None]
        level = np.max(heights(s.m, np.stack([q-offset, q, q+offset])), axis=0)+.95
        station = np.r_[0., np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        grade = .038 if train else .065
        path[:n, 2] = np.maximum(path[:n, 2], (level-grade*abs(station-station[:, None])).max(1))
        deck(s.m, path, w, (106, 95, 85) if train else SLATE, train, not train)
        s.roads.append(g.LineString(path[:, :2]).buffer(w+1))
    # Twin dark mouths and concrete wings where the carriageways disappear into the high ground.
    k = np.flatnonzero(road[:, 2] < heights(s.m, road[:, :2]))[0]-1
    a, b = road[k:k+2]
    angle = atan2(b[1]-a[1], b[0]-a[0])
    for j in (-1, 1):
        p, q = a[0]-5.2*j*sin(angle), a[1]+5.2*j*cos(angle)
        s.m.block(p, a[2]-.45, q, 2, 7.5, 12, ASH, angle=angle)
        s.m.block(p-1.1*cos(angle), a[2], q-1.1*sin(angle), .3, 6, 9, (26, 25, 24), angle=angle)
    for x in (815, -1180):
        junction(s, road, x)
    # Platforms, a narrow glazed canopy along each, the longer pair at the city station.
    for x, z, n in ((1480, 2920, 2), (2100, 4140, 4), (-5760, 1240, 3)):
        j = np.argmin(np.linalg.norm(rail[:, :2]-[x, z], axis=1))
        for sign in (-1, 1):
            for a, b in zip(rail[j-n:j+n], rail[j-n+1:j+n+1]):
                angle = atan2(b[1]-a[1], b[0]-a[0])
                p, q, y = .5*(a+b)
                p, q = p-sign*7*sin(angle), q+sign*7*cos(angle)
                s.reserve(p, q, 34, 7, angle)
                s.m.block(p, y-2, q, 33, 3, 5, ASH, angle=angle)
                s.m.block(p, y+5, q, 33, .5, 6, GLASS, angle=angle)
                s.m.rod((p, y, q), (p, y+5, q), .34, DARK)
                s.m.dot(p, y+4, q, WHITE, size=2)


def island(s):
    m = s.m
    x, z = 3220, 102
    s.reserve(x, z, 92, 46)
    s.park(x, z, 48, 22)
    # A shell without a roof. Through lancets in the east wall, broken arcade facing the sea.
    for j in range(2):
        for i in range(9):
            a, b = x-32+i*8, z+(-8 if j else 8)
            y = m.floor(a, b)
            h = (13 if j else 9) if i not in (2, 3, 4) or j else 2
            m.block(a, y-3, b, 2, h+3, 2.5, SAND)
            if i and (j or i in (1, 6, 7, 8)):
                top = y+h+3
                for sign in (-1, 1):
                    m.rod((a-4+sign*3.4, top-6, b), (a-4, top, b), .95, SAND)
                m.block(a-4, top, b, 8.1, 1+i % 3, 1.8, ASH)
    y = m.floor(x+32, z)
    for j in range(5):
        m.block(x+32, y-4, z-8+j*4, 2.4, 22+min(j, 4-j)*2, 1.5, SAND)
        if j:
            for sign in (-1, 1):
                m.rod((x+32, y+13, z-10+4*j+sign*2), (x+32, y+18, z-10+4*j), .8, ASH)
    for a, b in ((-30, -8), (-20, -8), (-30, 2)):
        m.block(x+a, y-6, z+b, 3.5, 33, 3.5, SAND)
    for j in range(5):
        m.block(x-30+2*j, y+20, z-8, 2.1, 4+j % 3, 2.3, ASH)
    light(m, 3325, -352, m.floor(3325, -352)-2, 19)
    s.reserve(3325, -352, 16, 16)
    # A tidal path to the little eastern stack, broken kerbs of large uncut stones.
    for j in range(52):
        a = 3220+3.55*j
        b = 377-24*sin(j/23)
        y = m.floor(a, b)
        m.block(a, SEA-3, b, 3.9, max(4., y-SEA+3.3), 4.6, ASH, angle=-.12)
        m.block(a, max(SEA+1, y), b+2.25*(-1)**j, 2, .6+(j % 3)*.2, 1, SAND)
    for a, b in (((2910, 395), (3225, 442)), ((2950, 514), (3170, 554)), ((3080, -64), (3370, 14)),
                 ((3100, -176), (3340, -130)), ((3170, -275), (3355, -214)), ((3050, 10), (3210, -280)),
                 ((3165, 437), (3180, 178)), ((2970, 333), (3165, 390))):
        line = np.linspace(a, b, 35)
        high = heights(m, line)
        for p, q, low, up in zip(line, line[1:], high, high[1:]):
            if min(low, up) > 20:
                m.rod(xyz(p, low+.5), xyz(q, up+.5), .57, ASH)


def uplands(s):
    m = s.m
    for j in range(11):
        z = 2600+90*j
        x = -4790-70*sin(j*.73)
        y = m.floor(x, z)
        m.tower(x, z, [(y-4, 2.4), (y+40, .97)], WHITE, 7)
        m.block(x, y+38.6, z, 5.5, 2.8, 2.8, CHALK)
        m.kind = SAIL
        for blade in range(3):
            a = tau*(blade/3+((37*j) % 11)/11)
            # Offset and phase, decoded by the painter. All points start at the hub.
            i = len(m.v)
            for u, v in ((0, -.41), (4, -1.), (20, -.04), (20, .41), (4, 1.), (0, .41)):
                m.vertex((x+2.9, y+40, z), WHITE, ((u*cos(a)-v*sin(a))/22, (u*sin(a)+v*cos(a))/22, j/10))
            m.t.extend((i, i+k, i+k+1) for k in range(1, 5))
        m.kind = F.STONE
    # Water backs into the V of a real valley. Its banks are the intersection with the hills.
    x, z, level = -3936, 3480, 165
    m.kind = F.LAKE
    m.face([(x+dx, level, z+dz) for dx, dz in ((-183, 0), (-183, 197), (178, 197), (178, 0))], LEAD)
    m.kind = F.STONE
    m.block(x, 99, z, 366, 68, 14, ASH)
    for i in range(-9, 10):
        a = x+20*i
        m.rod((a, 105, z-24), (a, 166, z-6), 2.6, F.STONE_GREY)
    m.block(x, 166, z, 366, 2, 16, SAND)
    m.tower(x+40, z+47, [(108, 6), (171, 6), (177, .3)], ASH)
    m.rod((x+40, 168, z), (x+40, 168, z+47), 1.5, DARK)
    s.reserve(x, z+94, 370, 218)
    for x, z, w, d, y in PITS:
        s.reserve(x, z, 2*w, 2*d)
        # Stepped cuts, open to the valley. Follow the natural lip all the way
        # round, including the low side where the benches die away into spoil.
        angles = np.arange(37)*tau/36
        rough = .048*np.sin(angles*6+2)+.05*np.cos(angles*3)
        def ring(r):
            return np.stack([x+w*(r+rough)*np.cos(angles), z+d*(r+rough)*np.sin(angles)], axis=1)
        lip = heights(m, ring(1.16))
        base = ring(.37)
        for a, b in zip(base, base[1:]):
            m.face([xyz(a, y), xyz(b, y), (x, y, z)], SAND)
        low = np.full(len(angles), float(y))
        for j in range(4):
            high = y+np.minimum(13*(j+1), (lip-y)*(.21+.22*j))
            high += 1.4*np.cos(angles*8+j)
            for r, up, paint in ((.425+j*.145, high, ASH), (.515+j*.145, high, SAND)):
                edge = ring(r)
                for i in range(len(angles)-1):
                    m.face([xyz(base[i], low[i]), xyz(base[i+1], low[i+1]),
                            xyz(edge[i+1], up[i+1]), xyz(edge[i], up[i])], tilt(paint, (i*13+j*5) % 25-12))
                base, low = edge, up
        edge = ring(1.16)
        for i in range(len(angles)-1):
            m.face([xyz(base[i], low[i]), xyz(base[i+1], low[i+1]),
                    xyz(edge[i+1], lip[i+1]-4), xyz(edge[i], lip[i]-4)], (137, 126, 99))
        for i in (-1, 1):
            m.tower(x+27*i, z-5, [(y-.2, 10), (y+9, .8)], ASH)
        for j in range(4):
            m.rod((x, y+2, z+4*j), (x+28, y+14, z+4*j), .7, LEAD)
        m.block(x, y, z+8, 10, 5, 21, LEAD)
        m.block(x, y+5, z+8, 11, 2, 22, TILE)
    # The bailey follows the crest, broken curtain, two half towers and a high corner of the keep.
    x, z = -1780, 2820
    s.reserve(x, z, 110, 94)
    s.park(x, z, 67, 33)
    outline = [(-42, 10), (-23, -34), (27, -28), (43, 8), (9, 33), (-29, 29), (-42, 10)]
    for j, (a, b) in enumerate(zip(outline, outline[1:])):
        p = np.linspace(a, b, 14)+[x, z]
        base = heights(m, p)
        for i, (q, r) in enumerate(zip(p, p[1:])):
            if j == 2 and 4 < i < 8:
                continue
            h = max(2, 9+3*cos(i*.8+j)-j*.68)
            m.block(*xyz((q+r)/2, base[i]-2), hypot(*(r-q))+.16, h+2, 2.8, ASH, angle=atan2(*(r-q)[::-1]))
        if j != 4:
            u, v = p[0]
            m.tower(u, v, [(base[0]-4, 6), (base[0]+14-j, 5.4), (base[0]+15-j, 6)], F.STONE_GREY, 10)
    for j in range(4):
        for i in range(10):
            a = j*pi/2
            p, q = x+10*cos(a)+(i-4.5)*2*sin(a), z+10*sin(a)-(i-4.5)*2*cos(a)
            h = (26, 11, 7, 21)[j]+(i*7 % 5)
            low = m.floor(p, q)-2
            m.block(p, low, q, 2.6, h, 2.01, SAND, angle=a)
            if i % 3 == 1:
                for up in range(5, h-3, 7):
                    m.block(p+1.31*cos(a), low+up, q+1.31*sin(a), .12, 2.6, .59, DARK, angle=a)
    # Four wooden sweeps still on the cap.
    x, z = -1650, 2870
    y = m.floor(x, z)
    s.reserve(x, z, 34, 34)
    m.tower(x, z, [(y-3, 5.8), (y+15, 3.3), (y+16, 4, DARK), (y+21, .3)], WHITE)
    for j in range(4):
        a = .53+j*pi/2
        def sweep(u, v):
            return x+4.8, y+15+u*cos(a)-v*sin(a), z+u*sin(a)+v*cos(a)
        m.rod(sweep(0, 0), sweep(13, 0), .26, ASH)
        m.face([sweep(u, v) for u, v in ((4, 0), (13, 0), (13, 2.4), (4, 1.6))], WHITE)
    x, z = -2360, -704
    y = m.floor(x, z)
    for j in range(12):
        for k in range(3):
            def leg(i, h):
                return x+2*cos(i*tau/3), y+h*10, z+2*sin(i*tau/3)
            col = WHITE if j % 2 else RED
            m.rod(leg(k, j), leg(k, j+1), .26, col)
            m.rod(leg(k, j), leg(k+1, j+1), .18, col)
        if j % 4 == 3:
            m.dot(x, y+(j+1)*10, z, (255, 30, 12), F.RED, 3)


def crown(levels, x, y, z, h, rng):
    a = rng.uniform(0, tau)
    tag = rng.randint(42, 240)
    tone = rng.choice(((71, 94, 46), (58, 82, 41), (80, 100, 59), (65, 86, 50)))
    for mesh, n in ((levels.near, 6), (levels.far, 3)):
        mesh.mark(x, z)
        mesh.kind = F.LEAF
        top = mesh.vertex((x+.06*h, y+h, z), tone, (0, 1, 0), tag)
        if n == 6:
            base = mesh.vertex((x, y+.14*h, z), tilt(tone, -23), (0, -.95, 0), tag)
        ring = []
        for i in range(n):
            u, v = cos(a+i*tau/n), sin(a+i*tau/n)
            r = h*(rng.uniform(.32, .45) if n == 6 else .46)
            ring.append(mesh.vertex((x+r*u, y+h*rng.uniform(.47, .65), z+r*v), tone, (u, .12, v), tag))
        for i in range(n):
            mesh.t.append((top, ring[i-1], ring[i]))
            if n == 6:
                mesh.t.append((base, ring[i], ring[i-1]))
        if n == 3:
            mesh.t.append(tuple(ring))
        mesh.kind = F.STONE


def lancet(m, x, z, y, angle, off, w, h):
    c, t = cos(angle), sin(angle)
    def at(u, v, inset):
        return x+c*inset-t*(off+u*w), y+h*v, z+t*inset+c*(off+u*w)
    for width, paint, inset in ((.58, ASH, .03), (.48, DARK, .09)):
        m.face([at(i, j, inset) for i, j in ((-width, 0), (width, 0), (width, .72),
                                             (.34, .88), (0, 1), (-.34, .88), (-width, .72))], paint)
    for u in (-.16, .16):
        m.rod(at(u, 0, .15), at(u, .91, .15), w*.041, SAND)
        m.rod(at(u, .77, .15), at(0, .94, .15), w*.041, SAND)
    m.rod(at(-.49, .65, .15), at(.49, .65, .15), w*.056, ASH)


def paving(s):
    """Cut the carriageways at every ground seam, so a narrow street stays legible in the telescope."""
    m = s.m
    ways = [g.LineString(path).buffer(width*.41, quad_segs=1, cap_style='flat', join_style='bevel')
            for path, width in s.avenues]
    p = m.p
    x, z = p[:, :, ::2].mean(1).T
    take = (((x > 600) & (z > 2400) & (z < 5600)) | ((x < -4900) & (z > 700) & (z < 2500))
            | ((x > 2700) & (x < 3600) & (abs(z) < 700)))
    p = p[take]
    faces = g.polygons(p[:, :, ::2])
    i, j = g.STRtree(faces).query(ways, predicate='intersects')
    parts, ids = g.get_parts(g.intersection(np.asarray(ways)[i], faces[j]), return_index=True)
    for piece, idx in zip(parts, ids):
        if piece.area < .02:
            continue
        # Bent strips need a split where the inside kerb is concave.
        polys = [piece] if piece.convex_hull.area-piece.area < .01 else g.get_parts(g.constrained_delaunay_triangles(piece))
        a, b, c = p[j[idx]]
        n = np.cross(b-a, c-a)
        for poly in polys:
            m.face([(u, a[1]+.13-((u-a[0])*n[0]+(v-a[2])*n[2])/n[1], v)
                    for u, v in list(poly.exterior.coords)[:-1]], (96, 94, 90))
