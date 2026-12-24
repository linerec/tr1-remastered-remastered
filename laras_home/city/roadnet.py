"""Streets as drivers see them: links between junctions, lanes on the left, and a smooth way through every junction.

The links follow the middle of the carriageway surface.py laid (medial.py), not the plan's lines: decks meet at odd
angles, squares swallow a road's end, houses pinch a quay. A link knows how wide it really is all along, so what is
too narrow for two is one way, and what is too narrow for a car is not a road.
"""
import math
from collections import Counter, defaultdict
from dataclasses import dataclass, field

import networkx as nx
import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import substring

import medial
from growth import SIZE, polygons

STEP = .5                          # blocks between the points of a link while it is being worked on
SHY = 1.2                          # narrower than this and it is not a road
RANK = {'dual': 5, 'avenue': 4, 'bridge': 4, 'road': 3, 'quay': 2, 'old': 1, 'estate': 1, 'mews': 0, 'lane': 0}


@dataclass
class Link:
    a: int                          # junctions
    b: int
    p: np.ndarray                   # points, STEP apart, from junction to junction
    left: np.ndarray = None         # room on either side
    right: np.ndarray = None
    street: object = None
    cut: list = None                # where the junction at either end begins, in points
    stop: list = None               # painted stop lines, distance along or None
    ident: int = 0
    forks: tuple = None
    way: int = 0                    # 0 both, 1 a to b, -1 b to a
    park: tuple = ()                # sides where cars stand
    kerb: tuple = None              # left and right to the kerb, the cars forgotten
    lanes: dict = field(default_factory=dict)      # +1, -1: lanes from the middle outwards

    @property
    def rank(self):
        s = self.street
        return RANK[s.kind]+(s.deck-5)*.1

    @property
    def length(self):
        return (len(self.p)-1)*self.step

    @property
    def step(self):
        return float(np.linalg.norm(np.diff(self.p, axis=0), axis=1).mean())

    def clear(self):
        """The part between the junctions."""
        return slice(self.cut[0], len(self.p)-self.cut[1])


@dataclass
class Junction:
    pos: np.ndarray
    kind: str = 'plain'              # plain, ring, end (dead), edge (of the map), signal
    r: float = 0.
    arms: list = field(default_factory=list)       # (link, end)
    centre: tuple = None


def carriageway(c, roads, built):
    """Everything that is driven on, with the roads that leave the map drawn on beyond its edge."""
    more, doors = [], []
    for s in c.streets:
        if not s.deck:
            continue
        p = np.array(s.line.coords)
        for a, b in ((p[0], p[1]), (p[-1], p[-2])):
            d = (a-b)/np.linalg.norm(a-b)
            away = [a[0] < 6 and d[0] < -.3, a[1] < 6 and d[1] < -.3, a[0] > SIZE-6 and d[0] > .3, a[1] > SIZE-6 and d[1] > .3]
            if any(away):
                more.append(LineString([a-d*3.5, a+d*14]).buffer(s.deck/2, cap_style=2))
    frame = shapely.box(-10, -10, SIZE+10, SIZE+10)
    g = shapely.union_all([roads.drive]+more).buffer(.02).intersection(frame).difference(built.buffer(.16))     # some houses stand in the road
    return max(polygons(g), key=lambda q: q.area), g


class Net:
    def __init__(self, c, roads, built, standing=(), say=print):
        self.c, self.roads, self.built, self.say = c, roads, built, say
        self.region, self.all = carriageway(c, roads, built)
        self.field = medial.Field(self.region)
        self.paved = medial.Field(roads.drive)
        self.skeleton()
        self.tight = set()
        while True:
            self.links, self.joints = [], []
            self.topology()
            # A link too short to hold a car is part of the crossroads.
            short = {l.forks for l in self.links if (len(l.p)-1-sum(l.cut))*STEP < 3.6 and self.joints[l.a].kind == self.joints[l.b].kind == 'plain'}
            if not short-self.tight:
                break
            self.tight |= short
        self.stand(standing)

    def stand(self, standing):
        """Rows of parked cars take their part of the road: the middle moves over, and the room is what they leave."""
        self.kerbs = self.field                             # kerb to kerb, for those on foot
        self.rows = {}                                      # (street, side): [(from, to, how near the middle)]
        self.standing = shapely.STRtree([g for g, _ in standing])
        decks = [s for s in self.c.streets if s.deck]
        tree = shapely.STRtree([s.line for s in decks])
        for g, at in standing:
            if self.field(at) < .1:
                continue                                    # in a yard
            s = min((decks[k] for k in tree.query(Point(at).buffer(5.))), key=lambda s: s.line.distance(Point(at)), default=None)
            if s is None:
                continue
            q = np.array(g.exterior.coords)[:4]
            t = [s.line.project(Point(p)) for p in q]
            m = s.line.project(Point(at))
            a, b = (np.array(s.line.interpolate(np.clip(m+e, 0, s.line.length)).coords[0]) for e in (-.2, .2))
            d = (b-a)/np.linalg.norm(b-a)
            off = (q-(a+b)/2)@np.array([-d[1], d[0]])
            side = 1 if off.mean() > 0 else -1
            self.rows.setdefault((s.ident, side), []).append((min(t), max(t), float((off*side).min())))
        strips = [g.buffer(.1) for g, at in standing if self.field(at) > -.1]
        by = {s.ident: s for s in decks}
        for (i, side), row in self.rows.items():
            row.sort()
            s, packs = by[i], []
            for a, b, inner in row:
                if packs and a-packs[-1][1] < 6.:           # nobody weaves in and out of a gap for two
                    packs[-1] = [packs[-1][0], max(b, packs[-1][1]), min(inner, packs[-1][2])]
                else:
                    packs.append([a, b, inner])
            for a, b, inner in packs:
                p = substring(s.line, max(0, a-.2), min(s.line.length, b+.2))
                g = p.buffer(side*(s.deck/2+1.), cap_style=2, single_sided=True)
                strips.append(g.difference(p.buffer(max(inner-.12, .05), cap_style=2)))
        self.strips = shapely.union_all(strips) if strips else Polygon()
        self.field = medial.Field(max(polygons(self.region.difference(self.strips)), key=lambda q: q.area))
        for l in self.links:
            l.kerb = (l.left, l.right)
            s = l.clear()
            _, n = medial.normals(l.p)
            l.park = tuple(k for k in (1, -1) if s.stop-s.start > 2 and LineString(l.p[s]).buffer(k*3.4, cap_style=2, single_sided=True).intersection(self.strips).area > 1.5)
            if not l.park:
                continue
            q = l.p.copy()
            for _ in range(3):                              # a row at one side: over to the other
                a, b = medial.room(self.field, q, n), medial.room(self.field, q, -n)
                c = np.where((np.arange(len(q)) >= s.start) & (np.arange(len(q)) < s.stop), (a-b)/2, 0.)
                w = np.hanning(17)[1:-1]
                q = q+n*np.convolve(np.pad(np.clip(c, -1.2, 1.2), 7, 'edge'), w/w.sum(), 'valid')[:, None]
            l.p = medial.fair(q, 6)
            _, n = medial.normals(l.p)
            a, b = medial.room(self.field, l.p, n), medial.room(self.field, l.p, -n)
            l.left = np.where((np.arange(len(q)) >= s.start) & (np.arange(len(q)) < s.stop), a, l.left)
            l.right = np.where((np.arange(len(q)) >= s.start) & (np.arange(len(q)) < s.stop), b, l.right)

    # ------------------------------------------------------------------------------------------ links and junctions
    def off(self, q):
        return min(q) < -3 or max(q) > SIZE+3

    def skeleton(self):
        g = medial.skeleton(self.region)
        big = max(nx.connected_components(g), key=len)
        g.remove_nodes_from([k for k in list(g) if k not in big])
        off = self.off
        medial.prune(g, off)
        # Too tight for a car: cut there. A stub too short to turn in is a yard gate.
        for a, b, path in medial.chains(g):
            r = np.array([g.nodes[k]['r'] for k in path])
            g.remove_nodes_from([k for k, q in zip(path, r) if 2*q < SHY and k in g and g.degree(k) <= 2])
        big = max(nx.connected_components(g), key=len)
        g.remove_nodes_from([k for k in list(g) if k not in big])
        self.tips(g, off)
        medial.prune(g, off, least=7.)
        # A dead end two cars cannot pass in is somebody's yard.
        for a, b, path in medial.chains(g):
            for q in (path, path[::-1]):
                if g.degree(q[0]) == 1 and not off(g.nodes[q[0]]['pos']) and g.degree(q[-1]) > 2:
                    p, r = np.array([g.nodes[k]['pos'] for k in q]), np.array([g.nodes[k]['r'] for k in q])
                    inner = np.linalg.norm(p-p[-1], axis=1) > r[-1]+1.
                    if inner.any() and 2*r[inner][3:].min(initial=9) < 2.6:
                        g.remove_nodes_from(q[:-1])
        self.g = g

    def topology(self):
        g, off = self.g, self.off
        forks = [k for k in g if g.degree(k) > 2]
        pos = {k: g.nodes[k]['pos'] for k in g}
        # Forks that share their ground are one junction; a roundabout is all the forks round its island.
        group = nx.Graph()
        group.add_nodes_from(forks)
        rings = {}
        for n, (x, y, q) in enumerate(self.c.circuses):
            near = [k for k in forks if math.dist(pos[k], (x, y)) < q+1.]
            for a, b in zip(near, near[1:]):
                group.add_edge(a, b)
            if near:
                rings[near[0]] = (x, y, q)
        ring_nodes = {k for a in rings for k in nx.node_connected_component(group, a)}
        chains = medial.chains(g)
        for a, b, path in chains:
            if a in group and b in group and a != b:
                l = medial.length(g, path)
                ra, rb = g.nodes[a]['r'], g.nodes[b]['r']
                if (a in ring_nodes) != (b in ring_nodes):
                    continue
                if l < .75*(ra+rb)+2.6 or (a, b) in self.tight or (b, a) in self.tight:
                    group.add_edge(a, b)
        joint = {}
        for comp in nx.connected_components(group):
            p = np.array([pos[k] for k in comp])
            j = Junction(p.mean(0), r=max(g.nodes[k]['r'] for k in comp))
            for a, spec in rings.items():
                if a in comp:
                    j.kind, j.centre, j.r = 'ring', spec, spec[2]
                    j.pos = np.array(spec[:2])
            for k in comp:
                joint[k] = len(self.joints)
            self.joints.append(j)
        for k in g:
            if g.degree(k) == 1:
                joint[k] = len(self.joints)
                self.joints.append(Junction(pos[k], 'edge' if off(pos[k]) else 'end', g.nodes[k]['r']))
        for a, b, path in chains:
            i, j = joint[a], joint[b]
            l = medial.length(g, path)
            if i == j and (self.joints[i].kind == 'ring' or l < 14):
                continue
            p = medial.simplified(np.array([pos[k] for k in path]), STEP)
            p = medial.fair(p, 40)
            q = medial.centred(self.field, p, 4)
            # Near a junction the middle is no guide: keep the skeleton there and ease into the middle.
            self.links.append(Link(i, j, medial.fair(medial.simplified(q, STEP), 12), ident=len(self.links), forks=(a, b)))
        for l in self.links:
            _, n = medial.normals(l.p)
            l.left, l.right = medial.room(self.field, l.p, n), medial.room(self.field, l.p, -n)
            m = len(l.p)
            votes = Counter()
            decks = [s for s in self.c.streets if s.deck]
            for k in range(m//4, max(m//4+1, 3*m//4), max(1, m//24)):
                near = min(decks, key=lambda s: (s.line.distance(Point(l.p[k]))+(.0 if s.deck > 5 else .15)))
                votes[near.ident] += 1
            l.street = next(s for s in decks if s.ident == votes.most_common(1)[0][0])
            self.joints[l.a].arms.append((l, 0))
            self.joints[l.b].arms.append((l, 1))
        self.cuts()

    def tips(self, g, off):
        """The middle runs into a corner at a dead end: stop where the road still has its width."""
        for a, b, path in medial.chains(g):
            for q in (path, path[::-1]):
                if g.degree(q[0]) != 1:
                    continue
                r = np.array([g.nodes[k]['r'] for k in q])
                full = .92*np.median(r[len(r)//4:3*len(r)//4+1])
                n = int(np.argmax(r > full))
                g.remove_nodes_from([k for k in q[:n] if g.degree(k) <= 2])

    def cuts(self):
        """How far a junction reaches into each of its arms: to where the kerbs run straight again."""
        for l in self.links:
            half = l.street.deck/2
            wide = np.maximum(l.left, l.right)
            m = len(l.p)
            l.cut, least = [], []
            for end in (0, 1):
                w = wide if end == 0 else wide[::-1]
                p = l.p if end == 0 else l.p[::-1]
                j = self.joints[l.a if end == 0 else l.b]
                if j.kind == 'edge':
                    inside = (p > .6).all(1) & (p < SIZE-.6).all(1) & (self.paved(p) > .2)
                    k = int(np.argmax(inside))
                    l.cut.append(k)
                    least.append(k)
                elif j.kind == 'end':
                    l.cut.append(0)
                    least.append(0)
                elif j.kind == 'ring':
                    d = np.linalg.norm(p-np.array(j.centre[:2]), axis=1)
                    l.cut.append(int(np.argmax(d > j.centre[2]+2.2)))
                    least.append(int(np.argmax(d > j.centre[2]+1.)))
                else:
                    k = min(max(2, int(round(j.r/STEP))//2), m-1)
                    while k < m-1 and k*STEP < 14 and w[k] > half+.35:
                        k += 1
                    l.cut.append(k)
                    others = [o.street.deck/2 for o, _ in j.arms if o is not l] or [half]
                    d = np.linalg.norm(p-p[0], axis=1)
                    least.append(min(k, int(np.argmax(d > max(others)+.8))))
            # A short link keeps room for one car at least.
            over = 5.-(m-1-sum(l.cut))*STEP
            if over > 0:
                give = [a-b for a, b in zip(l.cut, least)]
                f = min(1., over/STEP/max(sum(give), 1))
                l.cut = [int(a-math.floor(f*g+.5)) for a, g in zip(l.cut, give)]
            l.stop = [None, None]


if __name__ == '__main__':
    pass
