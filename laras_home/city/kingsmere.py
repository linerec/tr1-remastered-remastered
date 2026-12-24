"""Kingsmere, put together: python -B -I run.py kingsmere OUT.trc   (with the city environment, see README.md)

growth.py lays out streets and land, lots.py divides it, this file decides who builds what where, houses.py raises it,
surface.py paves the rest, and pack.py writes the file src/city_gl.cpp draws.
"""
import math
import sys
import time
from random import Random

import allotment
import numpy as np
import shapely
import shapely.affinity as af
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

import bodies
import cars_work
import growth
import landmarks
import lots
import nods
import parking
import soundmap
from buildings import NEUTRAL, PAINTS, STONES, WHITE, rgb
from growth import SIZE, polygons
from houses import S, Builder, House, dress, inset, unit
from pack import City
from surface import Roads, dense, ground, lines

GREEN = [rgb(255, 255, 255), rgb(235, 245, 215), rgb(255, 238, 205), rgb(220, 235, 225)]
# zone: fronts from, to; depth; floors; styles with weights
SPEC = {
    'old': (2.3, 3.9, 6.2, (2, 4), [('timber', 5), ('stone_old', 2.2), ('highstreet', 1.4), ('georgian', .6)]),
    'village': (2.8, 4.6, 6.2, (2, 3), [('cottage', 4), ('timber', 1.6), ('highstreet', 1.6), ('stone_old', 1)]),
    'georgian': (3., 3.8, 7.6, (4, 4), [('georgian', 1)]),
    'terrace': (2.7, 3.2, 6.6, (2, 3), [('terrace', 1)]),
    'borough': (3.2, 6.8, 8., (3, 5), [('highstreet', 4), ('mansion', 2), ('mill', 1), ('deco', .4), ('stone_old', .8)]),
    'city': (5., 10., 9.5, (4, 7), [('office', 4), ('mansion', 2.2), ('deco', 1.3), ('highstreet', 1), ('ribbon', .5)]),
    'station': (6., 11., 10., (5, 7), [('mansion', 3), ('ribbon', 1.2), ('office', 1), ('highstreet', 1)]),
    'wharf': (6., 11., 10., (4, 6), [('mill', 5), ('highstreet', .5)]),
}
MAIN = ('High Street', 'Cheap Street', 'Kingsway', 'Victoria Street', 'Station Parade', 'Dock Road', 'North Road', 'Mercer Road', 'St Agnes Road', 'Alder Road',
        'Abbey Road', 'Wharf Road', 'The Walls')


def pick(r, table):
    return r.choices([a for a, _ in table], [b for _, b in table])[0]


class Town:
    def __init__(self, seed=1190, edge=None):
        self.r = Random(seed+6)
        self.c = growth.build(seed, edge)
        landmarks.claim(self.c)
        nods.claim(self.c)
        self.lie = self.c.ground
        self.out = City()
        self.b = Builder(self.out, self.lie)
        self.yards = []
        self.trees = []
        main = [s for s in self.c.streets if s.name in MAIN]
        self.main = unary_union([s.line.buffer(s.width/2+1.6) for s in main])
        shapely.prepare(self.main)
        # Plots on what a sight has left of a block may reach out of it; here nobody builds.
        self.shut = unary_union([s.line.buffer(s.deck/2) for s in self.c.streets if s.deck]+[g for g, *_ in self.c.claimed])
        self.solid = []                      # footprints, for whatever must keep clear of them

    # ------------------------------------------------------------------------------------------ blocks
    def fill(self):
        for b in self.c.blocks:
            r = Random(b.ident*977+13)
            z = b.zone
            if z in SPEC:
                self.terraced(b, r)
            else:
                getattr(self, z)(b, r)

    def height(self, p):
        """The street's level at a front."""
        s = [np.add(a, b)/2 for a, b, t in zip(p.ring, p.ring[1:]+p.ring[:1], p.marks) if t == 's'] or [np.mean(p.ring, 0)]
        return float(np.mean([self.lie(*q) for q in s]))

    def terraced(self, b, r):
        lo, hi, deep, floors, styles = SPEC[b.zone]
        got, yard = lots.plots(b.shape, r, lo, hi, deep, corner={'terrace': 5.5, 'old': 4.2, 'georgian': 5.}.get(b.zone))
        if not got:
            return self.yards.append((b.shape, 'grass'))
        # One hand built a terrace; the old town was built by everybody.
        same = b.zone in ('terrace', 'georgian')
        row_look = {}
        houses = []
        gone = r.random() < .16 and b.zone not in ('georgian',)
        gap = r.randrange(len(got)) if gone else -1
        for i, p in enumerate(got):
            if p.shape.intersection(self.shut).area > 2:
                self.yards.append((p.shape.intersection(b.shape), 'gravel'))
                houses.append(None)
                continue
            busy = any(t == 's' and self.main.intersects(Point(np.add(a, c)/2)) for a, c, t in zip(p.ring, p.ring[1:]+p.ring[:1], p.marks))
            style = pick(r, styles)
            n = r.randint(*floors)
            if b.zone == 'terrace':
                key = p.side
                style, n = row_look.setdefault(('n', key), ('terrace', r.choice((2, 2, 3))))
                if busy or (p.corner and r.random() < .5):
                    style, n = 'highstreet', max(3, n)
            elif b.zone == 'georgian':
                n = 4
                if busy and r.random() < .5:
                    style = 'highstreet'
            elif b.zone == 'old':
                if p.front < 5 and r.random() < .15:
                    n = 2
                if busy:
                    n = max(n, 3)
                if style == 'timber':
                    n = min(n, 4)
            elif p.corner and b.zone in ('city', 'station', 'borough'):
                n += 1
            if p.shape.area < 11 and style in ('office', 'mansion', 'deco', 'mill', 'ribbon'):
                style = 'highstreet'
            if i == gap and not p.corner:            # a bomb fell here: a yard with weeds, or a block from 1962
                if r.random() < .5:
                    self.yards.append((p.shape, 'gravel'))
                    self.rubble(p.shape, r)
                    houses.append(None)
                    continue
                style, n = 'ribbon', n+1
            h = House(p.ring, p.marks, style, max(1, n), self.height(p), r.getrandbits(20), corner=p.corner, shops=busy or (b.zone in ('city', 'station', 'borough') and r.random() < .55))
            if same and not busy:
                look = row_look.setdefault((p.side if b.zone == 'terrace' else 0, style), dress(Random(b.ident*31+p.side), style))
                h.look = dict(look, paint=r.choice(PAINTS))
                if b.zone == 'terrace' and r.random() < .13:          # someone always paints his
                    h.look['wall'] = ('stucco', r.choice((rgb(236, 206, 196), rgb(206, 220, 226), rgb(244, 232, 200), rgb(214, 226, 206))))
            if style == 'timber' and r.random() < .72:
                h.jetty = r.uniform(.14, .3)
            houses.append(self.b.plan(h))
            self.solid.append(p.shape)
        for i, (p, h) in enumerate(zip(got, houses)):
            if h is None:
                continue
            party = [k for k, t in enumerate(p.marks) if t == 'p']
            for k in party:
                a, c = np.asarray(p.ring[k]), np.asarray(p.ring[(k+1) % len(p.ring)])
                mid = Point((a+c)/2)
                for j in (p.left, p.right):
                    if j >= 0 and houses[j] is not None and got[j].shape.distance(mid) < .12:
                        h.beside[k] = houses[j].crown
        if yard is not None and not yard.is_empty:
            mat = {'old': 'cobbles', 'village': 'grass', 'georgian': 'paving', 'terrace': 'grass', 'borough': 'setts', 'city': 'setts', 'station': 'asphalt_old',
                   'wharf': 'cobbles'}[b.zone]
            self.yards.append((yard, mat))
            self.behind(b, got, houses, yard, r)

    def behind(self, b, got, houses, yard, r):
        """Gardens with walls between them, wash-houses, or a working yard."""
        if b.zone in ('terrace', 'georgian', 'village'):
            inner = yard.buffer(-.15)
            for p, h in zip(got, houses):
                if h is None or p.corner or len(p.ring) != 4:
                    continue
                f0, f1, b1, b0 = (np.asarray(q) for q in p.ring)
                d, w = unit(f0, f1)
                n = unit((f0+f1)/2, (b0+b1)/2)[0]
                if r.random() < .55 and w > 2.2:      # the back extension
                    e = r.uniform(2., 3.2)
                    a = b0+(b1-b0)*(0. if r.random() < .5 else .48)
                    q = [a, a+(b1-b0)*.5, a+(b1-b0)*.5+n*e, a+n*e]
                    g = Polygon(q)
                    if g.is_valid and inner.buffer(.4).contains(g) and all(g.intersection(o).area < .15 for o in self.solid[-60:]):
                        ring = lots.ccw(q)
                        # the edge against the house is a party wall
                        marks = ''.join('p' if p.shape.distance(Point((ring[k]+ring[(k+1) % 4])/2)) < .05 else 'y' for k in range(4))
                        if marks.count('p') == 1:
                            k = marks.index('p')
                            ring = np.roll(ring, -(k+2), axis=0)
                            ext = House([tuple(x) for x in ring], 'yyyp'[0:1]+'y'+'p'+'y', h.style, max(1, h.floors-1), h.base, h.seed+1, look=h.look, roof='pitched')
                            ext.marks = 'syp'+'y'
                            ext.beside = {2: 1e9}
                            ext.marks = 'yypy'
                            self.b.plan(ext)
                            self.solid.append(g)
                long = 6. if b.zone == 'terrace' else 8.
                line = LineString([b1, b1+n*long]).intersection(inner)
                for e in lines(line)[:1]:
                    if e.length > 1:
                        c0 = np.asarray(e.coords)
                        self.garden_wall(c0[0], c0[-1], h)
            for q in self.scatter(yard.buffer(-1.6), r, .012 if b.zone != 'village' else .02):
                self.trees.append((q, r.choice(('tree_a', 'tree_c')), r.uniform(.55, .95)))
        else:
            many = {'wharf': .03, 'borough': .02, 'old': .025}.get(b.zone, .016)
            for q in self.scatter(yard.buffer(-.8), r, many):
                what = r.choices(['crate', 'pallet', 'barrel', 'wheelie', 'bags', 'skip'], [5, 4, 4, 5, 4, .5])[0]
                self.out.thing(what, q[0]*S, float(self.lie(*q)), q[1]*S, r.random()*360, 1., r.choice(PAINTS))

    def garden_wall(self, a, b, h):
        d, n = unit(a, b)
        y = min(float(self.lie(*a)), float(self.lie(*b)))
        self.b.kit.bar(np.add(a, b)/2, d, n/2, .055, y-60, y+720, h.look['wall'] if h.look['wall'][0].startswith('brick') else ('brick_stock', NEUTRAL))
        self.b.kit.bar(np.add(a, b)/2, d, n/2+.02, .085, y+720, y+760, ('sandstone', NEUTRAL))
        self.out.walls += bodies.along((a, b), 0, .065, y-60, y+760, 'brick')

    def scatter(self, g, r, much):
        out = []
        if g.is_empty:
            return out
        shapely.prepare(g)
        a, b, c, d = g.bounds
        for _ in range(int(g.area*much+r.random())):
            for _ in range(12):
                q = (r.uniform(a, c), r.uniform(b, d))
                if g.contains(Point(q)):
                    out.append(q)
                    break
        return out

    def rubble(self, g, r):
        for q in self.scatter(g.buffer(-.6), r, .09):
            self.out.thing(r.choice(('crate', 'pallet', 'bags', 'barrel', 'barrier')), q[0]*S, float(self.lie(*q)), q[1]*S, r.random()*360, 1., r.choice(PAINTS))

    # ------------------------------------------------------------------------------------------ open quarters
    def axis(self, g):
        rect = np.array(g.minimum_rotated_rectangle.exterior.coords)[:4]
        e = [rect[1]-rect[0], rect[2]-rect[1]]
        k = 0 if np.linalg.norm(e[0]) >= np.linalg.norm(e[1]) else 1
        return math.degrees(math.atan2(e[k][1], e[k][0])), rect.mean(0), np.linalg.norm(e[k]), np.linalg.norm(e[1-k])

    def stand(self, g, style, floors, r, **k):
        """A building on its own, windows all round."""
        ring = lots.ccw(g.exterior.coords)
        base = float(np.mean([self.lie(*q) for q in ring]))
        h = House([tuple(q) for q in ring], 's'*len(ring), style, floors, k.pop('base', base), r.getrandbits(20), **k)
        self.solid.append(g)
        return self.b.plan(h)

    def place(self, room, w, d, angle, r, tries=60, apart=2.):
        """A free spot for a rectangle inside a field."""
        if room.is_empty:
            return None
        a, b, c, e = room.bounds
        for _ in range(tries):
            q = af.translate(af.rotate(box(-w/2, -d/2, w/2, d/2), angle, origin=(0, 0)), r.uniform(a, c), r.uniform(b, e))
            if room.contains(q) and all(q.distance(o) > apart for o in self.taken):
                self.taken.append(q)
                return q
        return None

    def estate(self, b, r):
        """Council flats of the sixties: towers and slabs on a lawn, turned from the street on principle."""
        self.taken = []
        room = b.shape.buffer(-3.)
        a, *_ = self.axis(b.shape)
        a += r.choice((0, 0, 24, -31, 45))
        for _ in range(max(1, int(b.shape.area/1500))):
            t = r.random()
            if t < .36:
                q = self.place(room, 8.5, 8.5, a, r, apart=9.)
                if q:
                    self.stand(q, 'slab', r.randint(13, 21), r)
            elif t < .8:
                q = self.place(room, r.uniform(20, 32), 5.2, a+r.choice((0, 90)), r, apart=7.) or self.place(room, 14, 5.2, a, r, apart=6.)
                if q:
                    self.stand(q, 'slab', r.randint(4, 9), r)
            else:
                q = self.place(room, 16, 5.5, a+90, r, apart=6.)
                if q:
                    self.stand(q, 'terrace', 3, r)
        rest = b.shape.difference(unary_union(self.taken)) if self.taken else b.shape
        self.yards.append((rest, 'grass'))
        for q in self.scatter(rest.buffer(-1.2), r, .010):
            self.trees.append((q, r.choice(('tree_a', 'tree_b', 'tree_c')), r.uniform(.8, 1.35)))

    def docklands(self, b, r):
        self.taken = []
        room = b.shape.buffer(-2.2)
        a, _, long, short = self.axis(b.shape)
        for _ in range(max(1, int(b.shape.area/520))):
            w, d = r.uniform(11, 16), r.uniform(10, 14)
            q = self.place(room, w, d, a+r.choice((0, 0, 0, 45)), r, apart=5.) or self.place(room, 9, 9, a, r, apart=4.)
            if q is None:
                continue
            n = int(r.triangular(9, 40, 18))
            self.tower(q, n, r)
        rest = b.shape.difference(unary_union(self.taken)) if self.taken else b.shape
        self.yards.append((rest, 'granite'))
        for q in self.scatter(rest.buffer(-1.2), r, .012):
            self.trees.append((q, 'tree_c', r.uniform(.7, .95)))
        for q in self.scatter(rest.buffer(-1.), r, .008):
            self.out.thing(r.choice(('bench_stone', 'planter', 'bench')), q[0]*S, float(self.lie(*q)), q[1]*S, a+90*r.randrange(4))

    def tower(self, g, n, r):
        """Glass, stepping in or cut at the corners as it climbs."""
        style = 'tower' if r.random() < .82 else 'ribbon'
        ring = lots.ccw(g.exterior.coords)
        if r.random() < .3:                         # eight sides
            k = 2.2
            out = []
            for i in range(len(ring)):
                p, q, s = ring[i], ring[i-1], ring[(i+1) % len(ring)]
                out += [p+unit(p, q)[0]*k, p+unit(p, s)[0]*k]
            ring = np.array(out)
        look = dress(r, style)
        base, left, first = None, n, True
        while left > 0:
            k = left if left < 11 or r.random() < .3 else int(left*r.uniform(.4, .7))
            h = self.stand(Polygon(ring), style, k, r, look=look, **({} if first else dict(base=base, ground=False)))
            h.floors = k
            base = h.crown+30
            left -= k
            first = False
            q = inset(ring, r.choice((.8, 1.2, 1.8)))
            if q is None or Polygon(q).area < 26:
                break
            ring = q

    def works(self, b, r):
        self.taken = []
        room = b.shape.buffer(-1.6)
        a, _, long, short = self.axis(b.shape)
        for _ in range(max(1, int(b.shape.area/420))):
            w, d = r.uniform(12, 26), r.uniform(9, 14)
            q = self.place(room, w, d, a+r.choice((0, 0, 90)), r, apart=3.) or self.place(room, 9, 8, a, r, apart=2.5)
            if q is None:
                continue
            t = r.random()
            if t < .5:
                self.stand(q, 'shed', r.choice((2, 2, 3)), r)
            else:
                self.stand(q, 'mill', r.randint(2, 4), r)
        rest = b.shape.difference(unary_union(self.taken)) if self.taken else b.shape
        self.yards.append((rest, 'asphalt_old'))
        for q in self.scatter(rest.buffer(-1.), r, .03):
            what = r.choices(['crate', 'pallet', 'barrel', 'skip', 'container', 'wheelie'], [5, 6, 6, .8, .7, 2])[0]
            self.out.thing(what, q[0]*S, float(self.lie(*q)), q[1]*S, r.choice((a, a+90)) if what == 'container' else r.random()*360, 1., r.choice(PAINTS))

    def port(self, b, r):
        self.works(b, r)
        colours = [rgb(150, 60, 40), rgb(50, 90, 130), rgb(60, 110, 80), rgb(190, 150, 60), rgb(130, 130, 130), rgb(110, 40, 40)]
        a, o, long, short = self.axis(b.shape)
        room = b.shape.buffer(-2.).difference(unary_union(self.taken).buffer(1.5) if self.taken else Polygon())
        for q in self.scatter(room, r, .02):
            g = af.translate(af.rotate(box(-1.4, -.6, 1.4, .6), a, origin=(0, 0)), *q)
            if not room.contains(g):
                continue
            for j in range(r.randint(1, 3)):
                self.out.thing('container', q[0]*S, float(self.lie(*q))+1131*j, q[1]*S, a+r.uniform(-1, 1), 1., r.choice(colours))

    def suburb(self, b, r):
        """Pairs of houses behind hedges."""
        inner = [g for g in polygons(b.shape.buffer(-2.6, join_style=2), 60)]
        self.yards.append((b.shape, 'grass'))
        for g in inner:
            got, _ = lots.plots(g.simplify(.3), r, 6.4, 8.6, 5.2, corner=6.)
            for p in got:
                ring = np.asarray(p.ring)
                if len(ring) != 4 or p.shape.area < 16:
                    if p.shape.area < 16:
                        continue
                    q = inset(ring, .3)
                    if q is None:
                        continue
                    ring = q
                    marks = 's'*len(ring)
                else:
                    f0, f1, b1, b0 = ring
                    t = .75/max(np.linalg.norm(f1-f0), 1)
                    ring = np.array([f0+(f1-f0)*t, f1-(f1-f0)*t, b1-(b1-b0)*t, b0+(b1-b0)*t])
                    marks = 'syyy'
                h = House([tuple(x) for x in ring], marks, 'semi', 2, self.height(p), r.getrandbits(20), roof='hip')
                self.b.plan(h)
                self.solid.append(Polygon(ring))
        e = b.shape.buffer(-.35).exterior if b.shape.buffer(-.35).geom_type == 'Polygon' else None
        if e is not None:
            t = 0.
            while t < e.length-1:
                p, q = e.interpolate(t+.5), e.interpolate(t+.8)
                if int(t) % 7:
                    self.out.thing('hedge', p.x*S, float(self.lie(p.x, p.y)), p.y*S, math.degrees(math.atan2(q.y-p.y, q.x-p.x)), .9)
                t += .95
        for q in self.scatter(b.shape.buffer(-1.5), r, .006):
            if all(o.distance(Point(q)) > 1.2 for o in self.solid[-40:]):
                self.trees.append((q, r.choice(('tree_a', 'tree_c')), r.uniform(.6, 1.1)))

    # ------------------------------------------------------------------------------------------ landmarks
    def landmarks(self):
        r = Random(5)
        for g, what, name in (s for s in self.c.sites if s[1] not in landmarks.DONE):
            a, o, long, short = self.axis(g)

            def rect(x0, y0, x1, y1):
                return af.translate(af.rotate(box(x0, y0, x1, y1), a, origin=(0, 0)), *o)
            if what == 'cityhall':
                stone = dict(look=dress(Random(2), 'office', ('limestone', NEUTRAL)))
                self.stand(rect(-long/2+1, -short/2+3, long/2-1, short/2-1), 'office', 4, r, name=name, **stone)
                t = self.stand(rect(-3.2, -short/2+1, 3.2, -short/2+7.4), 'office', 9, r, **stone)
                self.stand(rect(-2.2, -short/2+2, 2.2, -short/2+6.4), 'office', 3, r, base=t.crown+30, ground=False, roof='hip', **stone)
                self.yards.append((g, 'granite'))
            elif what == 'station':
                self.stand(rect(-long/2, -short/2, -long/2+8, short/2), 'mansion', 5, r, name=name, look=dress(Random(9), 'mansion', ('brick_red', NEUTRAL)))
                t = self.stand(rect(-long/2-.5, -3, -long/2+6, 3), 'mansion', 9, r, look=dress(Random(9), 'mansion', ('brick_red', NEUTRAL)))
                del t
                self.yards.append((g, 'granite'))
            elif what == 'power':
                self.stand(rect(-long/2+1, -short/2+1, long/2-6, short/2-1), 'mill', 6, r, name=name, look=dress(Random(3), 'mill', ('brick_stock', NEUTRAL)))
                for x in (-long/2+6, long/2-11):
                    for s in (-1, 1):
                        c = af.translate(af.rotate(Point(x, s*short*.3), a, origin=(0, 0)), *o)
                        self.out.thing('chimney', c.x*S, 9000., c.y*S, 0)
                self.yards.append((g, 'asphalt_old'))
        for g, kind, name in self.c.places:
            c = g.centroid
            if kind == 'square':
                self.out.thing('column', c.x*S, float(self.lie(c.x, c.y)), c.y*S, 20)
                a, o, long, short = self.axis(g)
                for s in (-1, 1):
                    q = af.translate(af.rotate(Point(s*long*.32, 0), a, origin=(0, 0)), *o)
                    self.out.thing('fountain', q.x*S, float(self.lie(q.x, q.y)), q.y*S, 0)
            elif kind == 'market':
                self.market(g, r)

    def market(self, g, r):
        c = g.centroid
        self.out.thing('cross', c.x*S, float(self.lie(c.x, c.y)), c.y*S, 0)
        a, *_ = self.axis(g)
        room = g.buffer(-1.5)
        for i in range(-4, 5):
            for j in range(-3, 4):
                q = af.translate(af.rotate(Point(i*2.6, j*2.7), a, origin=(0, 0)), c.x, c.y)
                if room.contains(q) and q.distance(c) > 3.4 and r.random() < .82:
                    self.out.thing('stall', q.x*S, float(self.lie(q.x, q.y)), q.y*S, a+90*(j % 2)*2, 1., r.choice((rgb(180, 40, 36), rgb(40, 90, 60), rgb(40, 60, 130), rgb(200, 160, 60))))
                    self.out.lamps.append((q.x*S, float(self.lie(q.x, q.y))+2.02*434, q.y*S, 1900., 1., .80, .50, 0.))      # its bulbs: city_market.cpp gives them power

    # ------------------------------------------------------------------------------------------ the street
    def street(self, roads):
        c, r = self.c, self.r
        walk = unary_union([roads.walk, roads.lanes, roads.bridges])
        shapely.prepare(walk)
        clear = unary_union([g.buffer(.35) for g in self.solid])
        shapely.prepare(clear)
        drive = roads.drive.buffer(.22)
        shapely.prepare(drive)

        def free(p):
            q = Point(p)
            return walk.contains(q) and not drive.contains(q) and not clear.contains(q) and 2 < p[0] < SIZE-2 and 2 < p[1] < SIZE-2
        used = []
        for s in c.streets:
            if s.line.length < 6:
                continue
            old = s.kind in ('old', 'lane', 'mews', 'estate') or s.name in ('The Walls', 'Embankment', 'Bankside')
            half = s.deck/2+.42 if s.deck else max(.6, s.width/2-.45)
            step = 7.5 if s.kind in ('lane', 'mews') else (5.2 if s.kind in ('avenue', 'dual') else 5.8)
            t, n = r.uniform(1, 3), 0
            while t < s.line.length-1:
                p, q = s.line.interpolate(t), s.line.interpolate(min(t+.4, s.line.length))
                d = unit((p.x, p.y), (q.x, q.y))[0]
                nrm = np.array([-d[1], d[0]])
                for side in ((1, -1) if s.kind in ('avenue', 'dual') else ((1,) if n % 2 else (-1,))):
                    at = np.array([p.x, p.y])+nrm*half*side
                    if not free(at) or any(math.dist(at, u) < 2.4 for u in used[-60:]):
                        continue
                    y = float(self.lie(*at))
                    face = self.out.turn(d)+(180 if side < 0 else 0)
                    if n % 3 == 1 and s.width > 9 and s.kind != 'dual' or (s.name == 'The Walls' and n % 3):
                        self.out.thing(r.choice(('tree_a', 'tree_b', 'tree_a')), at[0]*S, y, at[1]*S, r.random()*360, r.uniform(.8, 1.15), r.choice(GREEN))
                    else:
                        lamp = 'lamp_old' if old else ('lamp_double' if s.kind == 'dual' else 'lamp_tall')
                        self.out.thing(lamp, at[0]*S, y, at[1]*S, face, 1., rgb(28, 34, 32) if old else rgb(120, 126, 126))
                        k = 0. if old else 1.3
                        lx, lz = at-nrm*side*k
                        self.out.lamps.append((lx*S, y+(1950 if old else 3800), lz*S, 6500 if old else 11000, 1., .74 if old else .50, .42 if old else .09, 1. if old else 1.7))   # 1997: sodium on the main roads
                    used.append(tuple(at))
                n += 1
                t += step
            # what people leave on a pavement
            t = r.uniform(0, 4)
            while t < s.line.length-1:
                t += r.uniform(2.6, 8.)
                p, q = s.line.interpolate(t), s.line.interpolate(min(t+.4, s.line.length))
                d = unit((p.x, p.y), (q.x, q.y))[0]
                nrm = np.array([-d[1], d[0]])
                side = r.choice((-1, 1))
                back = r.random() < .5
                off = (s.width/2-.45) if back else half+.12
                at = np.array([p.x, p.y])+nrm*off*side
                if not free(at) or any(math.dist(at, u) < 1.1 for u in used[-90:]):
                    continue
                what = r.choices(['bin_street', 'bench', 'post_box', 'phone_box', 'bollard', 'wheelie', 'bags', 'planter', 'crate', 'signpost', 'newsstand', 'cafe', None],
                                 [9, 6, 2, 2.2, 6, 4, 4, 4, 2, 1.3, .7, 3, 5])[0]
                if what is None or (s.width < 6 and what in ('newsstand', 'bench', 'phone_box', 'planter')):
                    continue
                tint = {'post_box': rgb(150, 26, 24), 'phone_box': rgb(20, 66, 48), 'bin_street': rgb(26, 44, 38), 'newsstand': r.choice(PAINTS), 'signpost': rgb(24, 40, 36),
                        'wheelie': r.choice((rgb(36, 60, 42), rgb(40, 42, 46), rgb(30, 50, 90)))}.get(what, 0xFFFFFFFF)
                self.out.thing(what, at[0]*S, float(self.lie(*at)), at[1]*S, self.out.turn(d)+(180 if side < 0 else 0)+(180 if not back and what == 'bench' else 0), 1., tint)
                if what == 'cafe' and r.random() < .6:
                    self.out.thing('parasol', at[0]*S, float(self.lie(*at)), at[1]*S, r.random()*90, 1., r.choice(PAINTS))
                used.append(tuple(at))
        for g, kind, name in c.greens:
            room = g.intersection(roads.green)
            for q in self.scatter(room.buffer(-1.4), r, {'park': .024, 'garden': .03, 'castle': .012}.get(kind, .02)):
                self.trees.append((q, r.choice(('tree_a', 'tree_b', 'tree_b', 'tree_c')), r.uniform(.95, 1.55)))
            if kind in ('park', 'garden') and room.geom_type == 'Polygon':
                e = room.buffer(-.25).exterior if room.buffer(-.25).geom_type == 'Polygon' else None
                t = 0.
                while e is not None and t < e.length-1:
                    p, q = e.interpolate(t+.5), e.interpolate(t+.8)
                    if int(t) % 41 > 2:
                        self.out.thing('fence_park', p.x*S, float(self.lie(p.x, p.y)), p.y*S, math.degrees(math.atan2(q.y-p.y, q.x-p.x)))
                    t += 1.
                o = room.representative_point()
                self.out.thing('fountain', o.x*S, float(self.lie(o.x, o.y)), o.y*S, 0, .8)
                for i in range(6):
                    b = math.tau*i/6
                    self.out.thing('bed' if i % 2 else 'bench', (o.x+6*math.cos(b))*S, float(self.lie(o.x+6*math.cos(b), o.y+6*math.sin(b))), (o.y+6*math.sin(b))*S, 90-math.degrees(b)+180)
        for q, what, k in self.trees:
            self.out.thing(what, q[0]*S, float(self.lie(*q))-20, q[1]*S, r.random()*360, k, r.choice(GREEN))

    # ------------------------------------------------------------------------------------------ light
    def openness(self, levels, cells=2):
        """How much sky a point sees, on a grid of 2 x 2 blocks at several heights over the quays."""
        from PIL import Image, ImageDraw
        k = 4                                       # quarter blocks
        tops = np.zeros((SIZE*k, SIZE*k), np.float32)
        pic = Image.new('F', (SIZE*k, SIZE*k), 0.)
        d = ImageDraw.Draw(pic)
        for h in sorted((h for h in self.b.houses if getattr(h, 'shade', True)), key=lambda h: h.top):
            d.polygon([(x*k, y*k) for x, y in h.ring], fill=float(h.top))
        tops = np.asarray(pic).T                    # [u, v]
        self.tops = tops
        n = SIZE//cells
        q = k*cells
        g = np.arange(n)*cells+cells/2
        land = self.lie(*np.meshgrid(g, g, indexing='ij'))
        h = np.maximum(tops.reshape(n, q, n, q).mean((1, 3)), land)
        out = np.zeros((len(levels), n, n), np.float32)
        i, j = np.meshgrid(np.arange(n), np.arange(n), indexing='ij')
        dirs = [(math.cos(a), math.sin(a)) for a in np.linspace(0, math.tau, 17)[:-1]]
        for m, y in enumerate(levels):
            at = np.maximum(y, land+400)
            total = np.zeros((n, n), np.float32)
            for dx, dz in dirs:
                t = np.zeros((n, n), np.float32)
                for s in (1, 2, 3, 4, 6, 8, 11, 15, 20, 27):
                    a, b = np.clip(np.rint(i+dx*s).astype(int), 0, n-1), np.clip(np.rint(j+dz*s).astype(int), 0, n-1)
                    t = np.maximum(t, (h[a, b]-at)/(s*cells*S))
                total += 1-t/np.sqrt(1+t*t)
            out[m] = total/len(dirs)
        return out


SURFACE = {'asphalt': 0, 'cobbles': 1, 'gravel': 2, 'grass': 3, 'water': 6}
SUNK, BUILT, HOLLOW = 8, 16, 32         # 32: a bridge, water under it


def tables(t, roads):
    """What the game asks the ground: heights every half block, and what lies on every quarter."""
    from PIL import Image, ImageDraw
    g = np.arange(0, SIZE+.25, .5)
    high = np.rint(t.lie(*np.meshgrid(g, g, indexing='ij'))).astype('<i2')
    k = 4
    pic = Image.new('L', (SIZE*k, SIZE*k), SURFACE['cobbles'])
    d = ImageDraw.Draw(pic)

    def draw(shape, v):
        for p in polygons(shape):
            d.polygon([(x*k-.5, y*k-.5) for x, y in p.exterior.coords], fill=v)
            for i in p.interiors:
                keep.append(([(x*k-.5, y*k-.5) for x, y in i.coords], i))
    keep = []
    for shape, v in ((roads.wild, 3), (roads.green, 3), (roads.islands, 3)):
        draw(shape, v)
    for shape, mat in t.yards:
        draw(shape, {'grass': 3, 'gravel': 2, 'asphalt_old': 0}.get(mat, 1))
    # Holes matter for the carriageway and the water only: cell by cell.
    a = np.asarray(pic).T.copy()
    c = (np.arange(SIZE*k)+.5)/k
    u, v = np.meshgrid(c, c, indexing='ij')
    pts = shapely.points(u, v)
    for shape, code in ((roads.new_drive, SUNK), (roads.old_drive, SUNK | 1), (roads.wet.difference(roads.bridges), 6)):
        shapely.prepare(shape)
        a[shapely.contains(shape, pts)] = code
    shapely.prepare(roads.bridges)
    a[shapely.contains(roads.bridges.intersection(roads.wet), pts)] |= HOLLOW
    solid = Image.new('L', (SIZE*k, SIZE*k), 0)
    d = ImageDraw.Draw(solid)
    for h in (h for h in t.b.houses if getattr(h, 'solid', True)):
        d.polygon([(x*k-.5, y*k-.5) for x, y in h.ring], fill=1)
    a |= np.asarray(solid).T*BUILT
    return high, a.astype('u1')


def plats(rows):
    """Floors the height field cannot tell: stairs, landings, jetties. From a to b, half as wide, so thick."""
    out = np.zeros(len(rows), np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)]))
    for p, (ax, ay, az, bx, by, bz, half, thick, surface) in zip(out, rows):
        p['a'], p['b'], p['half'], p['thick'], p['surface'] = (ax, ay, az), (bx, by, bz), half, thick, surface
    return out


def solids(t):
    """Walls for whoever runs into them: a ring of corners, the ground it stands on, its height."""
    pts, rows = [], []
    for h in (h for h in t.b.houses if getattr(h, 'solid', True)):
        ring = [q for q in h.ring]
        low = min(float(t.lie(*q)) for q in ring)-200
        rows.append((len(pts), len(ring), low if h.ground else h.base, h.stand))
        pts += ring
    prism = np.zeros(len(rows), np.dtype([('first', '<u4'), ('count', '<u4'), ('low', '<f4'), ('high', '<f4')]))
    for i, r in enumerate(rows):
        prism[i] = r
    return np.array(pts, '<f4')*S, prism


def main(path, edge=None, picture=None):
    t0 = time.time()
    t = Town(edge=np.load(edge) if edge else None)
    print(f'{time.time()-t0:.1f} s streets', flush=True)
    t.fill()
    t.landmarks()
    landmarks.place(t)
    t.b.build()
    landmarks.finish(t)
    print(f'{time.time()-t0:.1f} s', len(t.b.houses), 'buildings', flush=True)
    roads = Roads(t.c)
    kerbs = parking.plan(t.c)
    f = ground(t.out, t.c, roads, t.yards, parking.bays(kerbs))
    parking.paint(f, kerbs)
    landmarks.ground(t, f)
    print(f'{time.time()-t0:.1f} s ground', f.count, flush=True)
    t.street(roads)
    print(parking.park(t, roads, kerbs), flush=True)
    cars_work.on_duty(t.out)
    print(nods.place(t, roads, f), flush=True)
    print(allotment.lay(t), flush=True)
    sky = t.openness([0, 512, 1536, 3072, 6144, 10240, 16384, 26624])
    vol = np.rint(np.clip(sky, 0, 1)*255).astype('u1').transpose(0, 2, 1)
    high, face = tables(t, roads)
    corners, prisms = solids(t)
    t.out.spares()
    marks = landmarks.sections(t)
    floors = np.concatenate([plats(f.plats)]+[a.astype(plats(()).dtype) for k, a in marks if k == b'FLOR'])
    info = t.out.write(path, vol.reshape(-1), [(b'HGHT', high.reshape(-1)), (b'SURF', face.reshape(-1)), (b'RING', corners), (b'PRSM', prisms),
                                                (b'PLAT', floors), (b'LADR', np.array(f.ladders, '<f4'))]+marks)
    print(f'{time.time()-t0:.1f} s', info, flush=True)
    soundmap.add(path, t.c)
    if picture:
        growth.picture(t.c, picture)
    return t, roads


if __name__ == '__main__':
    main(*sys.argv[1:4])
