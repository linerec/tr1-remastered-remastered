"""Where people walk: down the middle of every pavement, over the crossings, across squares and through the park, and the
places they go to.

A walk is a line with the room there is on either side of it at every point, props already taken off. Whoever keeps to
the line and within that room touches no wall, no lamp post and no water, so the game never has to ask.
"""
import heapq
import math
import struct
from collections import defaultdict
from dataclasses import dataclass, field

import networkx as nx
import numpy as np
import shapely
import shapely.affinity as af
from scipy.spatial import Delaunay, cKDTree
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

import bodies
import cars
import facade
import landmarks  # noqa: F401  its things come before the vehicles in the table of the file
import medial
import pack
from growth import SIZE, ZONES, polygons
from lanes import LIGHTS, PLAIN, arc, resample
from pack import FACADE, MESH, THING
from mesh import VERTEX

S = 1024.
BODY = .13                          # half a person with elbows
PAVE, CROSS, SQUARE, PATH, DOORWAY = range(5)
PLACES = ['home', 'shop', 'office', 'pub', 'cafe', 'works', 'school', 'church', 'station', 'hall', 'bench', 'stop', 'stall', 'quay', 'monument',
          'phone', 'post', 'news', 'edge', 'grass']
KIND = {n: i for i, n in enumerate(PLACES)}
ZONE = {n: i for i, n in enumerate(ZONES)}


@dataclass
class Way:
    a: int
    b: int
    p: np.ndarray
    kind: int = PAVE
    crossing: int = -1
    left: np.ndarray = None
    right: np.ndarray = None
    zone: int = 0
    ident: int = -1


@dataclass
class Place:
    kind: int
    at: np.ndarray
    face: float                     # yaw a guest has there
    room: int                       # how many
    way: int = -1
    s: float = 0.
    d: float = 0.
    zone: int = 0
    link: int = -1                  # the bus stop, the stall


def sections(path):
    raw = open(path, 'rb').read()
    out = {}
    for i in range(struct.unpack_from('<I', raw, 8)[0]):
        t, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        out[t] = raw[at:at+size]
    out['head'] = struct.unpack_from('<6I', raw, 8)
    return out


def solids(sec, lie):
    """The houses' footprints at street level, as the game's walls have them."""
    rows = np.frombuffer(sec[b'PRSM'], np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')]))
    ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)/S
    out = []
    for q in rows:
        g = Polygon(ring[q['first']:q['first']+q['count']]).buffer(0)
        o = g.representative_point()
        if q['low'] < float(lie(o.x, o.y))+900:
            out.append(g)
    return unary_union(out)


def obstacles(sec):
    """[(name, footprint, middle)] of whatever stands in the way below a man's height."""
    th = np.frombuffer(sec[b'THNG'], THING)
    first = sec['head'][3]
    mesh, vert, index = np.frombuffer(sec[b'MESH'], MESH), np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4')
    names = list(pack.THINGS)
    # The file holds no names. A vehicle's mesh tells whether the table here is in the order it had there.
    for n, (l, w) in sizes().items():
        m = mesh[first+names.index(n)]
        i = np.unique(index[m['first'][0]:m['first'][0]+m['count'][0]])+m['base']
        z = vert['p'][i, 2].astype(float)*m['scale']/S
        if abs(z.max()-z.min()-l) > .12:
            raise ValueError(f'{n} is not where the table of things says: {z.max()-z.min():.2f} blocks long, not {l:.2f}')
    foot = {n: (-w/2, -l/2, w/2, l/2) for n, (l, w) in sizes().items()}
    for k, n in enumerate(names):
        if first+k >= len(mesh) or n in foot:
            continue
        m = mesh[first+k]
        i = np.unique(index[m['first'][0]:m['first'][0]+m['count'][0]])+m['base']
        v = vert['p'][i].astype(float)*m['scale']
        v = v[v[:, 1] < 850.]
        body = pack.THINGS[n][2]
        if n in ('hedge', 'fence_park', 'bed', 'railing') or body:
            if n.startswith(('tree', 'lamp')) or body and body[0] == 'fixed' and 0 < body[1] < 130:
                foot[n] = body[1]/S if body else .12
            elif len(v):
                foot[n] = (v[:, 0].min()/S, v[:, 2].min()/S, v[:, 0].max()/S, v[:, 2].max()/S)
    # What was made up while the city grew has its name and its body in the file only.
    body = np.frombuffer(sec[b'BODY'], bodies.BODY)
    for k, n in enumerate(sec[b'PNAM'].decode().split('\0')):
        if n.startswith(('nod_', 'plot_')) and k < len(body) and body[k]['kind']:
            while len(names) <= k:
                names.append('')
            names[k] = n
            (hx, hy, hz), (mx, my, mz) = body[k]['half'], body[k]['mid']
            if my-hy < 850.:
                foot[n] = ((mx-hx)/S, (mz-hz)/S, (mx+hx)/S, (mz+hz)/S)
    out = []
    for t in th:
        k = int(t['mesh'])-first
        n = names[k] if k < len(names) else ''              # what landmarks.py made up on the way stands in PRSM
        if n not in foot or t['p'][1] < -20000:             # the spare ones lie deep under the town
            continue
        k, a = t['scale']/4096., int(t['yaw'])*math.tau/65536
        x, z = t['p'][0]/S, t['p'][2]/S
        if not isinstance(foot[n], tuple):
            g = Point(x, z).buffer(foot[n]*k, quad_segs=3)
        else:
            c, s = math.cos(a), math.sin(a)                 # local x runs along the wall, local z out of it
            g = af.affine_transform(box(*foot[n]), [c*k, s*k, s*k, -c*k, x, z])
        out.append((n, g, np.array([x, z]), a))
    return out


def sizes():
    """{vehicle: (length, width)} in blocks."""
    return {n: tuple(v*434/S for v in cars.size(n)[:2]) for n in cars.CARS}


def standing(sec):
    """[(footprint, middle)] of the vehicles parking.py left about the town."""
    return [(g, at) for n, g, at, _ in obstacles(sec) if n in cars.CARS and n != 'bicycle']


def doors(sec):
    """[(module, middle of the door, outward)] of every front that has the street's floor."""
    f, grid = np.frombuffer(sec[b'FACD'], FACADE), np.frombuffer(sec[b'GRID'], '<u2')
    want = {n: i for i, n in enumerate(facade.NAMES)}
    ground = {want[n]: n for n in ('timber_door', 'house_door', 'mill_door', 'timber_shop', 'shop_wood', 'shop_door', 'shop_awning', 'shop_plate', 'shop_plate_door',
                                   'grand_door', 'garage', 'lobby_door', 'lobby', 'arcade') if n in want}
    out = []
    for q in f:
        if q['rows'] != 1:
            continue
        cells = grid[q['grid']:q['grid']+q['cols']]
        along = q['along']
        n = np.array([along[1], -along[0]])
        for i, c in enumerate(cells):
            name = ground.get(int(c))
            if name:
                t = (i+.5+(.36 if name in ('shop_door', 'shop_plate_door') else 0.))*q['cell'][0]/S
                out.append((name, np.array([q['o'][0]/S, q['o'][2]/S])+along*t, n, int(q['seed']), len(cells)))
    return out


class Walks:
    def __init__(self, lanes, path, say=print):
        self.lanes, self.net, self.c, self.roads, self.say = lanes, lanes.net, lanes.c, lanes.net.roads, say
        self.sec = sections(path)
        self.pos, self.ways, self.places = [], [], []
        self.things = obstacles(self.sec)
        self.region()
        self.pavements()
        self.squares()
        self.parks()
        self.crossings()
        self.make_room()
        self.whole()
        self.goals()
        self.settle()

    # ------------------------------------------------------------------------------------------ ground
    def region(self):
        r, c = self.roads, self.c
        shut = [r.drive.buffer(.02), self.net.all.buffer(.02), r.islands, r.green, r.wild, self.net.built]
        # Between the outermost gardens and the end of the world nobody walks, except along the roads out.
        out = unary_union([s.line.buffer(s.width/2+.4, cap_style=3) for s in c.streets if s.deck])
        shut.append(box(0, 0, SIZE, SIZE).difference(box(5.3, 5.3, SIZE-5.3, SIZE-5.3)).difference(out).difference(r.wet.buffer(5.)))
        for s in c.streets:
            if s.kind == 'bridge' or s.name == 'Ringway':
                over = s.line.intersection(r.wet.buffer(2.))
                if not over.is_empty:                       # parapets
                    a, b = over.buffer(s.width/2-.36, cap_style=2), over.buffer(s.width/2+.2, cap_style=2)
                    shut.append(b.difference(a))
        # The coping and the railing along the water.
        shut.append(r.wet.difference(r.bridges).buffer(.36))
        self.free = r.open.difference(unary_union(shut)).intersection(box(.3, .3, SIZE-.3, SIZE-.3)).buffer(-.12).buffer(.12)
        self.field = medial.Field(self.free)
        big = [g for n, g, _, _ in self.things if n not in ('railing', 'fence_park', 'hedge', 'bed')]
        self.fences = [g for n, g, _, _ in self.things if n in ('fence_park', 'hedge', 'bed')]
        self.props = unary_union(big)
        self.clear = medial.Field(self.free.difference(self.props))
        self.solid = [b.shape for b in c.blocks]
        self.zones = shapely.STRtree(self.solid)

    def zone(self, p):
        i = self.zones.query_nearest(Point(p))
        return ZONE[self.c.blocks[int(i[0])].zone]

    def node(self, p):
        self.pos.append(np.array(p, float))
        return len(self.pos)-1

    def way(self, a, b, p, kind=PAVE, crossing=-1):
        w = Way(a, b, np.asarray(p, float), kind, crossing, ident=len(self.ways))
        w.box = np.r_[w.p.min(0), -w.p.max(0)]
        self.ways.append(w)
        return w

    # ------------------------------------------------------------------------------------------ pavements
    def pavements(self):
        g = medial.skeleton(self.free, .4, 2.6)
        for comp in [q for q in nx.connected_components(g) if len(q) < 12]:
            g.remove_nodes_from(comp)
        medial.prune(g, lambda q: min(q) < 2.5 or max(q) > SIZE-2.5, 1.5, .5)
        # What is too tight for one person with a bag.
        g.remove_nodes_from([k for k in list(g) if g.nodes[k]['r'] < BODY+.07])
        for comp in [q for q in nx.connected_components(g) if len(q) < 20]:
            g.remove_nodes_from(comp)
        medial.prune(g, lambda q: min(q) < 2.5 or max(q) > SIZE-2.5, 1.5, .5)
        pos = {k: g.nodes[k]['pos'] for k in g}
        forks = [k for k in g if g.degree(k) != 2]
        group = nx.Graph()
        group.add_nodes_from(forks)
        paths = medial.chains(g)
        for a, b, path in paths:
            if a in group and b in group and medial.length(g, path) < .9:
                group.add_edge(a, b)
        joint = {}
        for comp in nx.connected_components(group):
            k = self.node(np.mean([pos[q] for q in comp], 0))
            joint.update({q: k for q in comp})
        for a, b, path in paths:
            if a not in joint:
                joint[a] = joint[b] = self.node(pos[a])
            i, j = joint[a], joint[b]
            p = np.array([pos[k] for k in path])
            if i == j and arc(p)[-1] < 4:
                continue
            p = np.concatenate([[self.pos[i]], p[1:-1], [self.pos[j]]])
            p = medial.fair(medial.simplified(p, .5), 16)
            self.way(i, j, p)

    # ------------------------------------------------------------------------------------------ open ground
    def squares(self):
        """Over a square people walk as they please: a net of short straight walks between the stalls and the fountains."""
        rng = np.random.default_rng(5)
        for g, kind, name in self.c.places:
            free = g.buffer(.2).intersection(self.free).difference(self.props.buffer(.32))
            shapely.prepare(free)
            inner = g.buffer(-1.)
            # the skeleton's own lines give way
            keep, stubs = [], []
            for w in self.ways:
                inside = shapely.contains_xy(inner, w.p[:, 0], w.p[:, 1])
                if inside.mean() > .5:
                    stubs += [w.a, w.b]
                else:
                    keep.append(w)
            self.ways = keep
            for i, w in enumerate(self.ways):
                w.ident = i
            x0, y0, x1, y1 = g.bounds
            pts = []
            for _ in range(9000):
                p = np.array([rng.uniform(x0, x1), rng.uniform(y0, y1)])
                if (not pts or np.min(np.linalg.norm(np.array(pts)-p, axis=1)) > 2.7) and free.contains(Point(p)) and self.clear(p) > .4:
                    pts.append(p)
            if len(pts) < 4:
                continue
            mine = [self.node(p) for p in pts]
            used = {w.a for w in self.ways} | {w.b for w in self.ways}
            rim = [k for k in used if g.buffer(4.).contains(Point(self.pos[k])) and k not in mine]
            every = mine+rim
            q = np.array([self.pos[k] for k in every])
            t = Delaunay(q)
            seen = set()
            for tri in t.simplices:
                for a, b in ((0, 1), (1, 2), (2, 0)):
                    e = (min(tri[a], tri[b]), max(tri[a], tri[b]))
                    if e in seen or (e[0] >= len(mine) and e[1] >= len(mine)):
                        continue
                    seen.add(e)
                    l = LineString([q[e[0]], q[e[1]]])
                    if l.length < 7.5 and self.sees(q[e[0]], q[e[1]], .3):
                        self.way(every[e[0]], every[e[1]], medial.simplified(np.array(l.coords), .5), SQUARE)

    def sees(self, a, b, much, where=None):
        n = max(2, int(np.linalg.norm(np.subtract(b, a))/.2)+1)
        return float((where or self.clear)(np.linspace(a, b, n)).min()) > much

    def parks(self):
        """Paths from the gates to the middle and round about; over an unfenced green, from corner to corner."""
        out = unary_union([self.free]+[g for g, *_ in self.c.greens])
        solid = unary_union([self.props.buffer(0), self.net.built, self.roads.drive]+self.fences)
        for g, kind, name in self.c.greens:
            room = g.intersection(self.roads.green)
            if room.is_empty or room.area < 40:
                continue
            room = max(polygons(room), key=lambda q: q.area)
            ground = medial.Field(unary_union([room, self.free.intersection(g.buffer(6.))]).buffer(.15).buffer(-.05).difference(solid))
            gates = []
            e = room.buffer(-.25).exterior if room.buffer(-.25).geom_type == 'Polygon' else room.exterior
            if kind in ('park', 'garden'):
                k = 0
                while 41*k+1.5 < e.length:                  # kingsmere.py leaves these out of the fence
                    gates.append(np.array(e.interpolate(41*k+1.5).coords[0]))
                    k += 1
            else:
                n = max(3, int(e.length/22))
                gates = [np.array(e.interpolate(e.length*(k+.5)/n).coords[0]) for k in range(n)]
            o = np.array(room.representative_point().coords[0]) if kind in ('park', 'garden') else np.array(room.centroid.coords[0])
            hub = 4.4 if kind in ('park', 'garden') else 2.2
            ring = []
            used = sorted({w.a for w in self.ways} | {w.b for w in self.ways})
            tree = cKDTree(np.array([self.pos[k] for k in used]))
            for p in gates:
                near = [used[k] for k in tree.query_ball_point(p, 9.)]
                near.sort(key=lambda k: np.linalg.norm(self.pos[k]-p))
                got = 0
                for k in near:
                    l = LineString([p, self.pos[k]])
                    if self.sees(p, self.pos[k], .14, ground) and got < 2:
                        if not got:
                            at = self.node(p)
                        self.way(at, k, medial.simplified(np.array(l.coords), .5), PATH)
                        got += 1
                if not got:
                    # the nearest point of a pavement, where a new node goes
                    w, i = self.nearest(p, 7., ground)
                    if w is None:
                        continue
                    at = self.node(p)
                    k = self.split(w, i)
                    self.way(at, k, medial.simplified(np.array([p, self.pos[k]]), .5), PATH)
                d = (p-o)/max(np.linalg.norm(p-o), 1e-6)
                ring.append((math.atan2(d[1], d[0]), at, p))
            if not ring:
                continue
            ring.sort()
            inner = []
            for a, at, p in ring:
                q = o+hub*np.array([math.cos(a), math.sin(a)])
                k = self.node(medial.off_the_edge(ground, q[None], .4)[0])
                inner.append((a, k))
                m = (p+self.pos[k])/2+np.array([-(p-o)[1], (p-o)[0]])*.12
                line = medial.off_the_edge(ground, medial.simplified(_curve([p, m, self.pos[k]]), .5), .55, 30)
                line[0], line[-1] = p, self.pos[k]
                line = self.round(ground, line)
                if line is not None:
                    self.way(at, k, line, PATH)
            for (a, i), (b, j) in zip(inner, inner[1:]+inner[:1]):
                if i == j:
                    continue
                span = (b-a) % math.tau
                t = np.linspace(a, a+span, 12)
                line = medial.off_the_edge(ground, o+hub*np.stack([np.cos(t), np.sin(t)], 1), .4, 30)
                line[0], line[-1] = self.pos[i], self.pos[j]
                line = self.round(ground, medial.simplified(line, .5))
                if line is not None:
                    self.way(i, j, line, PATH)
            if room.area > 900:                             # a walk all round, under the trees
                for (a, i, p), (b, j, q) in zip(ring, ring[1:]+ring[:1]):
                    if i == j or len(ring) < 3:
                        continue
                    t = np.linspace(a, a+(b-a) % math.tau, 14)
                    path = [p]
                    for x in t[1:-1]:
                        ray = LineString([o, o+200*np.array([math.cos(x), math.sin(x)])]).intersection(room)
                        path.append(np.array(ray.coords[-1] if ray.geom_type == 'LineString' else ray.geoms[0].coords[-1])*.76+o*.24)
                    line = medial.off_the_edge(ground, medial.simplified(medial.fair(np.array(path+[q]), 4), .5), .5, 30)
                    line[0], line[-1] = p, q
                    line = self.round(ground, line)
                    if line is not None:
                        self.way(i, j, line, PATH)
            for w in self.ways:
                if w.kind == PATH and not hasattr(w, 'ground'):
                    w.ground = ground

    def round(self, ground, line):
        """The same way, but round whatever solid stands in it; None if there is no way round."""
        if float(ground(resample(line, .2)).min()) > .15:
            return line
        a, b, e = line[0], line[-1], .4
        lo, hi = np.minimum(a, b)-14, np.maximum(a, b)+14
        n = np.ceil((hi-lo)/e).astype(int)+1
        x = np.stack(np.meshgrid(np.arange(n[0]), np.arange(n[1]), indexing='ij'), -1)*e+lo
        room = ground(x.reshape(-1, 2)).reshape(n)
        open_ = (room > .3) | (np.linalg.norm(x-a, axis=2) < 1.) & (room > .02) | (np.linalg.norm(x-b, axis=2) < 1.) & (room > .02)
        s, t = (tuple(np.rint((q-lo)/e).astype(int)) for q in (a, b))
        best, came, heap = {s: 0.}, {}, [(0., s)]
        while heap:
            c, k = heapq.heappop(heap)
            if k == t:
                break
            if c > best[k]:
                continue
            for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                m = (k[0]+i, k[1]+j)
                if not (0 <= m[0] < n[0] and 0 <= m[1] < n[1]) or not open_[m]:
                    continue
                d = c+math.hypot(i, j)*(1+.5*max(0., .9-float(room[m])))
                if d < best.get(m, 1e9):
                    best[m], came[m] = d, k
                    heapq.heappush(heap, (d, m))
        if t not in came:
            return None
        out = [t]
        while out[-1] in came:
            out.append(came[out[-1]])
        p = np.array([x[k] for k in out[::-1]])
        p[0], p[-1] = a, b
        p = medial.simplified(medial.fair(p, 3), .5)
        return p if float(ground(resample(p, .2))[2:-2].min(initial=1.)) > .1 else None

    def nearest(self, p, reach, ground=None, much=.12, kinds=(PAVE, SQUARE), more=1):
        """The nearest point of a way that can be reached from p in a straight line: (way, index)."""
        best = []
        boxes = np.array([w.box for w in self.ways])
        for k in np.flatnonzero((boxes < np.r_[p, -np.asarray(p)]+reach).all(1)):
            w = self.ways[k]
            if w.kind in kinds:
                d = np.linalg.norm(w.p-p, axis=1)
                i = int(d.argmin())
                if d[i] < reach:
                    best.append((d[i], w, i))
        best.sort(key=lambda q: q[0])
        for d, w, i in best[:12]:
            for k in (0, 2, -2, 4, -4, 7, -7):
                j = i+k
                if 0 <= j < len(w.p) and self.sees(p, w.p[j], much, ground):
                    return w, j
        return None, 0

    def split(self, w, i):
        """A node at point i of a way."""
        if i <= 1:
            return w.a
        if i >= len(w.p)-2:
            return w.b
        k = self.node(w.p[i])
        new = self.way(k, w.b, w.p[i:], w.kind, w.crossing)
        if hasattr(w, 'ground'):
            new.ground = w.ground
        w.b, w.p = k, w.p[:i+1]
        return k

    # ------------------------------------------------------------------------------------------ over the road
    def crossings(self):
        self.lost = []
        for x in self.lanes.crossings:
            n = np.array([-x.along[1], x.along[0]])
            ends = []
            for side, r in ((1, x.left), (-1, x.right)):
                ok = None
                for more in (.45, .6, .8, .3, 1.1):
                    for slide in (0, .5, -.5, 1., -1.):
                        p = x.at+n*side*(r+more)+x.along*slide
                        if self.clear(p) > .13:
                            w, i = self.nearest(p, 5., much=.05)
                            if w is not None:
                                ok = (p, w, i)
                                break
                    if ok:
                        break
                ends.append(ok)
            if None in ends:
                self.lost.append(x)
                x.ways = None
                continue
            k = []
            for p, w, i in ends:
                w, i = self.nearest(p, 5., much=.05)
                j = self.split(w, i)
                e = self.node(p)
                self.way(e, j, medial.simplified(np.array([p, self.pos[j]]), .4), PAVE)
                k.append(e)
            w = self.way(k[0], k[1], medial.simplified(np.array([ends[0][0], ends[1][0]]), .5), CROSS, x.ident)
            x.ways = w

    # ------------------------------------------------------------------------------------------ room
    def make_room(self):
        """Lead every way round whatever stands in it, and measure what is left on both sides."""
        kept = []
        self.blocked = []
        for w in self.ways:
            f = getattr(w, 'ground', self.clear)
            p = w.p if len(w.p) > 2 else medial.simplified(w.p, arc(w.p)[-1]/2-1e-6)
            if w.kind == CROSS:
                w.p = p
                w.left = w.right = np.full(len(p), .5 if self.lanes.crossings[w.crossing].kind != LIGHTS else .85)
                kept.append(w)
                continue
            _, n = medial.normals(p)
            offs = np.arange(-2., 2.01, .125)
            room = f(p[:, None]+n[:, None]*offs[None, :, None])
            bad = np.where(room < BODY+.03, 1e3, 0.)+3*np.maximum(0, .42-room)+.12*np.abs(offs)
            bad[0] = np.where(offs == 0, 0, 1e6)
            bad[-1] = np.where(offs == 0, 0, 1e6)
            step = 6*(offs[:, None]-offs[None])**2+np.where(np.abs(offs[:, None]-offs[None]) > .55, 50., 0)
            cost, back = bad[0].copy(), []
            for i in range(1, len(p)):
                t = cost[:, None]+step
                k = t.argmin(0)
                back.append(k)
                cost = t[k, np.arange(len(offs))]+bad[i]
            k = int(cost.argmin())
            total = cost[k]
            pick = [k]
            for b in back[::-1]:
                pick.append(int(b[pick[-1]]))
            o = offs[np.array(pick[::-1])]
            if total > 900:
                self.blocked.append(w)
                continue
            p = p+n*o[:, None]
            q = p.copy()
            for _ in range(4):
                q[1:-1] += .5*(.5*(q[:-2]+q[2:])-q[1:-1])
                low = f(q) < BODY+.05
                q[low] = p[low]
            w.p = q
            _, n = medial.normals(q)
            wide = []
            for s in (1, -1):
                a = medial.room(f, q, n*s, 4.5)
                a = np.array([a[max(0, i-1):i+2].min() for i in range(len(a))])
                wide.append(np.clip(a-BODY-.05, 0., .3 if arc(q)[-1] < .3 else 4. if len(q) > 5 else 1.3))
            w.left, w.right = wide
            kept.append(w)
        self.ways = kept
        for i, w in enumerate(kept):
            w.ident = i

    def whole(self):
        """One piece: whatever cannot be reached on foot is not part of it."""
        g = nx.MultiGraph()
        for w in self.ways:
            g.add_edge(w.a, w.b, way=w)
        good = max(nx.connected_components(g), key=lambda q: sum(arc(e[2]['way'].p)[-1] for e in g.subgraph(q).edges(data=True)))
        lost = [w for w in self.ways if w.a not in good]
        self.cut_off = (len(lost), sum(arc(w.p)[-1] for w in lost))
        self.ways = [w for w in self.ways if w.a in good]
        used = sorted(good)
        new = {k: i for i, k in enumerate(used)}
        self.pos = [self.pos[k] for k in used]
        for i, w in enumerate(self.ways):
            w.a, w.b, w.ident = new[w.a], new[w.b], i
            w.zone = self.zone(w.p[len(w.p)//2])
        for x in self.lanes.crossings:
            if x.ways is not None and x.ways.ident >= len(self.ways) or x.ways is not None and self.ways[x.ways.ident] is not x.ways:
                x.ways = None
        # an index of points for whoever looks for the nearest way
        self.refresh()

    # ------------------------------------------------------------------------------------------ places
    def put(self, kind, at, face, room, reach=3.5, much=0., ground=None, link=-1, kinds=(PAVE, SQUARE, PATH)):
        """A place beside the nearest way from which it can be reached."""
        for d, i in zip(*self.tree.query(at, 24)):
            if d > reach:
                break
            w, k = self.ways[self.owner[i][0]], int(self.owner[i][1])
            if w.kind not in kinds:
                continue
            f = ground or getattr(w, 'ground', self.clear)
            q = w.p[k]
            v = np.asarray(at)-q
            far = np.linalg.norm(v)
            if far > .3 and float(f(q+v*np.linspace(0, max(.05, 1-.28/far), max(3, int(far/.15)))[:, None]).min()) <= much:
                continue
            t, n = medial.normals(w.p)
            p = Place(KIND[kind], np.asarray(at, float), face, room, w.ident, float(arc(w.p)[k]), float(v@n[k]), w.zone, link)
            self.places.append(p)
            return p
        return None

    def goals(self):
        c = self.c
        look = lambda n: math.atan2(n[0], n[1])             # yaw of a direction: 0 north, a quarter east
        got = doors(self.sec)
        front = defaultdict(list)
        for name, at, n, seed, cells in got:
            front[seed, tuple(np.round(n, 2))].append((name, at, n, cells))
        market = np.array([g.centroid.coords[0] for g, k, _ in c.places if k == 'market'][0])
        self.missed = []
        far = []
        built = self.net.built
        shops = 0
        for (seed, _), cells in sorted(front.items(), key=lambda q: (q[0][0], q[0][1])):
            names = [q[0] for q in cells]
            doorway = [q for q in cells if 'door' in q[0]] or [q for q in cells if q[0].startswith(('shop', 'timber_shop', 'lobby'))][:1] or cells[:1]
            for name, at, n, _ in doorway[:4]:
                if name in ('garage', 'mill_door'):
                    kind, room = 'works', 12
                elif name.startswith(('shop', 'timber_shop', 'arcade')):
                    kind, room = 'shop', 10
                    if seed % 11 == 0 or seed % 7 == 0 and np.linalg.norm(at-market) < 70:
                        kind, room = 'pub', 24
                    elif seed % 9 == 0:
                        kind, room = 'cafe', 10
                    shops += 1
                elif name in ('grand_door', 'lobby_door', 'lobby'):
                    kind, room = 'office', 60
                else:
                    kind, room = 'home', 5
                spot = at+n*.42
                if self.put(kind, spot, look(-n), room) is None:
                    far.append((kind, spot, n, room))
        # Doors behind a lawn or a yard get a path to them.
        yards = medial.Field(box(0, 0, SIZE, SIZE).difference(built).difference(self.roads.drive.buffer(.1)).difference(self.roads.wet.difference(self.roads.bridges).buffer(.3)).difference(
            unary_union([self.props]+self.fences)))
        seen = []
        for kind, spot, n, room in far:
            if any(np.linalg.norm(spot-q) < 5 for q in seen):
                continue
            found = None
            for d, i in zip(*self.tree.query(spot+n*1.5, 160)):
                if d > 34:
                    break
                w = self.ways[self.owner[i][0]]
                if w.kind != CROSS and self.sees(spot, w.p[self.owner[i][1]], .17, yards):
                    found = (w, int(self.owner[i][1]))
                    break
            if found is None:
                self.missed.append((kind, spot))
                continue
            seen.append(spot)
            w, i = found
            i = min(max(i, 0), len(w.p)-1)
            far_end = self.node(spot)
            k = w.a if i == 0 else w.b if i == len(w.p)-1 else self.cut(w, i)
            line = medial.simplified(np.array([self.pos[k], spot]), .5)
            if len(line) < 3:
                line = medial.simplified(np.array([self.pos[k], spot]), .2)
            x = self.way(k, far_end, line, DOORWAY)
            _, m = medial.normals(line)
            x.left, x.right = (np.clip(medial.room(yards, line, m*s, 2.)-BODY, 0, .6) for s in (1, -1))
            x.zone = w.zone
            self.places.append(Place(KIND[kind], spot, look(-n), room if kind != 'home' else 40, x.ident, float(arc(line)[-1]), 0., w.zone))
        self.refresh()
        for g, what, name in c.sites:
            if what in ('station', 'cityhall'):
                self.big(g, 'station' if what == 'station' else 'hall', 400 if what == 'station' else 80)
        for g, kind, name in c.places:
            if kind == 'close':
                self.big(g.buffer(-3), 'church', 120)
        # Three schools: big doors in quarters where children live.
        for z in ('terrace', 'suburb', 'georgian', 'estate'):
            mine = [p for p in self.places if p.zone == ZONE[z] and p.kind in (KIND['office'], KIND['home'], KIND['works'], KIND['shop'])]
            if mine:
                p = max(mine, key=lambda p: (p.kind == KIND['office'], p.kind == KIND['works'], math.sin(p.at[0]*12.9+p.at[1]*78.2)))
                p.kind, p.room = KIND['school'], 200
        for n, g, at, a in self.things:
            out = np.array([math.sin(a), -math.cos(a)])
            along = np.array([math.cos(a), math.sin(a)])
            if n in ('bench', 'bench_stone'):
                for t in (-.3, .3):
                    self.put('bench', at+along*t, look(out), 1, much=-.6)
            elif n == 'phone_box':
                self.put('phone', at+out*.55, look(-out), 1)
            elif n == 'post_box':
                self.put('post', at+out*.4, look(-out), 1)
            elif n == 'newsstand':
                self.put('news', at+out*.9, look(-out), 3)
            elif n == 'stall':
                for t in (-.6, .6):
                    self.put('stall', at+out*1.15+along*t, look(-out), 2)
            elif n == 'cafe':
                for s in (-1, 1):
                    self.put('cafe', at+along*.55*s, look(-along*s), 1, much=-.7)
            elif n in ('cross', 'column', 'fountain'):
                r = {'cross': 1.6, 'column': 2.2, 'fountain': 2.2}[n]
                for k in range(5):
                    b = math.tau*k/5+.3
                    v = np.array([math.cos(b), math.sin(b)])
                    self.put('monument', at+v*r, look(-v), 2, reach=5.)
        self.quays()
        for i, p in enumerate(self.pos):
            if min(p) < 3 or max(p) > SIZE-3:
                if sum(1 for w in self.ways if i in (w.a, w.b)) == 1:
                    w = next(w for w in self.ways if i in (w.a, w.b))
                    q = w.p[0] if w.a == i else w.p[-1]
                    self.places.append(Place(KIND['edge'], q, look(q-np.array([256., 256.])), 200, w.ident, 0. if w.a == i else float(arc(w.p)[-1]), 0., w.zone))
        for g, kind, _ in c.greens:                         # somewhere to lie in the sun
            for w in self.ways:
                if w.kind == PATH:
                    for i in range(5, len(w.p)-3, 7):
                        _, n = medial.normals(w.p)
                        for s in (1, -1):
                            q = w.p[i]+n[i]*s*1.6
                            if g.contains(Point(q)) and float(w.ground(q)) > .5:
                                self.places.append(Place(KIND['grass'], q, look(-n[i]*s), 2, w.ident, float(arc(w.p)[i]), 1.6*s, w.zone))
        self.refresh()

    def settle(self):
        """The last word on the room, with the points as the file will have them."""
        walls = medial.Field(box(-9, -9, SIZE+9, SIZE+9).difference(self.net.built))
        for w in self.ways:
            w.p = np.rint(w.p*S/8)*8/S
            if w.kind == DOORWAY:
                continue
            f = walls if w.kind == CROSS else getattr(w, 'ground', self.clear)
            _, n = medial.normals(w.p)
            for side in (w.left, w.right):
                s = 1 if side is w.left else -1
                if w.kind == PATH:                          # not across the grass, where a wall may stand between two points
                    np.minimum(side, 1.1, out=side)
                for _ in range(12):
                    bad = f(w.p+n*(s*side)[:, None]) < .06
                    if not bad.any():
                        break
                    side[bad] *= .75

    def cut(self, w, i):
        """split() for ways that already know their room and may carry places."""
        k = self.node(w.p[i])
        new = self.way(k, w.b, w.p[i:], w.kind, w.crossing)
        new.left, new.right, new.zone = w.left[i:], w.right[i:], w.zone
        if hasattr(w, 'ground'):
            new.ground = w.ground
        s = float(arc(w.p)[i])
        for p in self.places:
            if p.way == w.ident and p.s > s:
                p.way, p.s = new.ident, p.s-s
        w.b, w.p, w.left, w.right = k, w.p[:i+1], w.left[:i+1], w.right[:i+1]
        self.refresh()
        return k

    def refresh(self):
        self.allp = np.concatenate([w.p for w in self.ways])
        n = np.array([len(w.p) for w in self.ways])
        self.owner = np.stack([np.repeat([w.ident for w in self.ways], n), np.arange(n.sum())-np.repeat(np.cumsum(n)-n, n)], 1)
        self.tree = cKDTree(self.allp)

    def big(self, g, kind, room):
        """A building people go to from all sides: the points of the pavement nearest to it."""
        got = []
        d = shapely.distance(g, shapely.points(self.allp))
        for i in np.argsort(d):
            if d[i] > 3.5 or len(got) == 3:
                break
            w = self.ways[self.owner[i][0]]
            p = self.allp[i]
            if w.kind in (CROSS, DOORWAY) or any(np.linalg.norm(p-q) < 14 for q in got):
                continue
            q = np.array(g.exterior.interpolate(g.exterior.project(Point(p))).coords[0]) if not g.contains(Point(p)) else p
            v = (q-p)/max(np.linalg.norm(q-p), 1e-6)
            got.append(p)
            k = int(self.owner[i][1])
            _, n = medial.normals(w.p)
            side = float(v@n[k])
            far = (w.left if side > 0 else w.right)[k]
            self.places.append(Place(KIND[kind], p+n[k]*far*np.sign(side), math.atan2(v[0], v[1]), room, w.ident, float(arc(w.p)[k]), float(far*np.sign(side)), w.zone))

    def quays(self):
        """Along the railings."""
        wet = self.roads.wet.difference(self.roads.bridges)
        for poly in polygons(wet):
            for ring in [poly.exterior]+list(poly.interiors):
                t = 0.
                while t < ring.length:
                    p, q = ring.interpolate(t), ring.interpolate(min(t+.3, ring.length))
                    t += 2.3
                    d = np.array([q.x-p.x, q.y-p.y])
                    l = np.linalg.norm(d)
                    if l < .1:
                        continue
                    n = np.array([-d[1], d[0]])/l
                    at = np.array([p.x, p.y])
                    if wet.contains(Point(at+n*.2)):
                        n = -n
                    if float(self.clear(at+n*.55)) > .1:
                        self.put('quay', at+n*.5, math.atan2(-n[0], -n[1]), 1)


def _curve(pts):
    from growth import smooth
    return smooth(pts, .5)
