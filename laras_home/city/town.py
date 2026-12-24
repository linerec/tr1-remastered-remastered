"""Kingsmere, put together: python -B -I run.py town OUT.trc

plan.py draws the streets, blocks() below fills them with volumes, buildings.py dresses those, ground() lays roads,
kerbs and quays, street() puts out the furniture, and pack.py writes the file the renderer loads.
"""
import math
import sys
import time
from random import Random

import numpy as np

import plan as P
from buildings import NEUTRAL, PAINTS, STYLES, Dresser, Volume, rgb
from pack import CHUNK, S, City

ROAD_Y = -48.                    # the carriageway lies a kerb below the pavement
WATER_Y = -700.
GREEN = [rgb(255, 255, 255), rgb(235, 245, 215), rgb(255, 238, 205), rgb(220, 235, 225)]


# -------------------------------------------------------------------------------------------------- volumes
def split(r, n, lo, hi):
    """n blocks into lots between lo and hi wide."""
    out = []
    while n > 0:
        if n <= hi and n >= lo:
            w = n if n < 2*lo or r.random() < .4 else r.randint(lo, n-lo)
        elif n < 2*lo:
            w = n
        else:
            w = r.randint(lo, min(hi, n-lo))
        out.append(w)
        n -= w
    return out


def ring(d, b, r, style, deep, lots, floors, corner=None, gap=.1):
    """Houses all round a block, a yard inside."""
    u0, v0, u1, v1 = b.u0, b.v0, b.u1, b.v1
    w, h = u1-u0, v1-v0
    deep = min(deep, (h-4)//2, (w-4)//2)
    pick = style if callable(style) else lambda side: style

    def put(a, c, e, f, side, k):
        s = pick(side)
        n = r.randint(*floors) if not isinstance(floors, dict) else r.randint(*floors[s])
        if corner and k:
            n += corner
        if r.random() < gap and not k:
            return
        d.add(Volume(a, c, e, f, s, n, seed=r.getrandbits(20), lots=3 if s in ('terrace', 'georgian') else 0))
    for side in 'sn':
        x = u0
        parts = split(r, w, *lots)
        for i, n in enumerate(parts):
            a = (x, v0, x+n, v0+deep) if side == 's' else (x, v1-deep, x+n, v1)
            put(*a, side, i in (0, len(parts)-1))
            x += n
    if h-2*deep >= 4:
        for side in 'we':
            z = v0+deep
            for n in split(r, h-2*deep, *lots):
                a = (u0, z, u0+deep, z+n) if side == 'w' else (u1-deep, z, u1, z+n)
                put(*a, side, False)
                z += n


def rows(d, b, r, style, floors, depth=8, garden=5):
    """Terraces back to back with gardens between them, along the longer side."""
    long_u = (b.u1-b.u0) >= (b.v1-b.v0)
    a0, a1, c0, c1 = (b.u0, b.u1, b.v0, b.v1) if long_u else (b.v0, b.v1, b.u0, b.u1)
    n = max(1, int((c1-c0+garden)//(depth+garden)))
    if n % 2:
        n = max(2, n-1)
    step = (c1-c0-depth)/(n-1)
    for i in range(n):
        c = int(round(c0+step*i))
        x = a0
        for w in split(r, a1-a0, 9, 18):
            box = (x, c, x+w, c+depth) if long_u else (c, x, c+depth, x+w)
            d.add(Volume(*box, style, r.randint(*floors), seed=r.getrandbits(20), lots=3))
            x += w


def slab(d, u0, v0, u1, v1, style, n, r, **k):
    return d.add(Volume(u0, v0, u1, v1, style, n, seed=r.getrandbits(20), **k))


def tower(d, u, v, w, h, n, r, style='tower', podium=0):
    """An office tower, stepping in as it climbs."""
    if podium:
        p = slab(d, u-podium, v-podium, u+w+podium, v+h+podium, 'ribbon' if style != 'tower' else 'tower', r.randint(2, 4), r)
        base = p.slab
    else:
        base = 0.
    look = ('alu', NEUTRAL)
    left, a = n, (u, v, u+w, v+h)
    first = True
    while left > 0:
        k = left if left < 12 or r.random() < .35 else int(left*r.uniform(.45, .7))
        t = d.add(Volume(*a, style, k, base=base, seed=r.getrandbits(20), ground=first and not podium, wall=look if style == 'tower' else None))
        base, left, first = t.slab, left-k, False
        s = r.choice((1, 1, 2))
        a = (a[0]+s, a[1]+s, a[2]-s, a[3]-s)
        if a[2]-a[0] < 5 or a[3]-a[1] < 5:
            break


def fill(d, city, b, r):
    w, h = b.u1-b.u0, b.v1-b.v0
    use, z = b.use, b.district
    mid = ((b.u0+b.u1)//2, (b.v0+b.v1)//2)
    if use in ('park', 'green', 'garden', 'square', 'fair'):
        return
    if use == 'towers':
        for i, (fu, fv) in enumerate(((.12, .14), (.62, .16), (.36, .6))):
            u, v = b.u0+int(w*fu), b.v0+int(h*fv)
            slab(d, u, v, u+8, v+8, 'slab', r.randint(15, 22), r)
        return
    if use == 'terminus':
        slab(d, b.u0, b.v0, b.u1, b.v0+9, 'office', 5, r, name=b.name)
        slab(d, b.u0, b.v0+9, b.u0+5, b.v1, 'mansion', 3, r)
        slab(d, b.u1-5, b.v0+9, b.u1, b.v1, 'mansion', 3, r)
        return
    if use == 'townhall':
        slab(d, b.u0+3, b.v0+6, b.u1-3, b.v1-3, 'office', 4, r, name=b.name)
        m = slab(d, mid[0]-4, b.v0+4, mid[0]+4, b.v0+12, 'office', 11, r)
        slab(d, mid[0]-2, b.v0+6, mid[0]+2, b.v0+10, 'office', 3, r, base=m.slab, ground=False)
        return
    if use == 'cathedral':
        slab(d, b.u0+4, mid[1]-5, b.u1-4, mid[1]+5, 'office', 5, r, wall=('sandstone', NEUTRAL), roof='pitched', name=b.name)
        slab(d, mid[0]-4, b.v0+4, mid[0]+4, b.v1-4, 'office', 5, r, wall=('sandstone', NEUTRAL), roof='pitched')
        slab(d, mid[0]-4, mid[1]-4, mid[0]+4, mid[1]+4, 'office', 14, r, wall=('sandstone', NEUTRAL))
        return
    if use == 'cinema':
        slab(d, b.u0, b.v0, b.u0+18, b.v1, 'deco', 5, r, name=b.name)
        slab(d, b.u0+2, b.v0+2, b.u0+7, b.v0+8, 'deco', 9, r)
        ring(d, P.Block(b.u0+18, b.v0, b.u1, b.v1, z), r, 'highstreet', 8, (4, 7), (3, 5))
        return
    if use == 'market':
        slab(d, b.u0+3, b.v0+3, b.u1-3, b.v1-3, 'mill', 2, r, roof='saw', wall=('brick_red', NEUTRAL), name=b.name)
        return
    if use == 'power':
        slab(d, b.u0+2, b.v0+4, b.u1-2, b.v1-4, 'mill', 6, r, wall=('brick_stock', NEUTRAL), name=b.name)
        return
    if use == 'gas':
        slab(d, b.u1-9, b.v0+2, b.u1-1, b.v1-2, 'shed', 2, r)
        return

    if z == 'terrace':
        main = b.u1 > 190 and b.u0 < 212
        if main:                                    # shops along Kingsway, houses behind
            ring(d, b, r, 'highstreet', 8, (4, 7), (3, 4), gap=.0)
        elif r.random() < .72:
            rows(d, b, r, 'terrace', (2, 3))
        else:
            ring(d, b, r, 'terrace', 8, (9, 15), (2, 3), gap=.06)
    elif z == 'estate':
        k = r.random()
        if k < .55:
            for i in range(2):
                v = b.v0+3+i*(h-10)
                slab(d, b.u0+2, v, b.u1-2, v+5, 'slab', r.randint(5, 8), r)
            slab(d, b.u0+2, mid[1]-3, b.u0+7, mid[1]+4, 'slab', r.randint(9, 12), r)
        else:
            rows(d, b, r, 'terrace', (2, 3), 7, 6)
    elif z == 'wharf':
        ring(d, b, r, 'mill', 11, (7, 12), (4, 6), gap=.08)
    elif z == 'georgian':
        ring(d, b, r, 'georgian', 8, (9, 15), (4, 4), gap=0)
    elif z == 'mansions':
        main = b.v1 >= 360 or b.v0 >= 370
        ring(d, b, r, lambda s: 'mansion' if r.random() < .72 else ('highstreet' if main else 'georgian'), 9, (6, 11),
             {'mansion': (5, 6), 'highstreet': (4, 5), 'georgian': (4, 5)}, corner=1, gap=0)
    elif z == 'city':
        ring(d, b, r, lambda s: 'office' if r.random() < .8 else 'deco', 11, (8, 14), {'office': (6, 8), 'deco': (7, 9)}, corner=1, gap=0)
        if w > 30 and r.random() < .8:
            tower(d, mid[0]-5, mid[1]-5, 10, 9, r.randint(14, 24), r, r.choice(('tower', 'ribbon')))
    elif z == 'theatre':
        ring(d, b, r, lambda s: r.choices(['deco', 'highstreet', 'mansion', 'office'], [3, 3, 2, 1])[0], 9, (5, 10),
             {'deco': (5, 7), 'highstreet': (4, 5), 'mansion': (5, 6), 'office': (5, 6)}, corner=1, gap=0)
    elif z == 'station':
        ring(d, b, r, lambda s: r.choices(['mansion', 'ribbon', 'highstreet'], [3, 2, 1])[0], 10, (8, 13),
             {'mansion': (5, 7), 'ribbon': (7, 11), 'highstreet': (4, 5)}, corner=1, gap=.05)
    elif z == 'docklands':
        big = w > 60
        n = 5 if big else r.choice((1, 2, 2))
        for i in range(n):
            tw, th = r.randint(12, 16), r.randint(11, 15)
            u = b.u0+4+int((w-tw-8)*((i+.5)/n if big else (i*.95+.02 if n > 1 else .5)))
            v = b.v0+4+int((h-th-8)*(r.random() if n == 1 else (.05+.9*(i % 2))))
            tower(d, u, v, tw, th, r.randint(16, 40), r, 'tower' if r.random() < .82 else 'ribbon', podium=2 if r.random() < .5 else 0)
    elif z == 'port':
        for v in range(b.v0+2, b.v1-8, 13):
            slab(d, b.u0+2, v, b.u1-2, v+9, 'shed', 2, r)
    else:                                           # works, yard
        if r.random() < .5:
            slab(d, b.u0+2, b.v0+2, b.u1-3, mid[1], 'shed', r.randint(2, 3), r)
            slab(d, b.u0+2, mid[1]+5, b.u0+w//2, b.v1-2, 'mill', r.randint(2, 4), r)
        else:
            ring(d, b, r, 'mill', 9, (8, 14), (2, 4), gap=.2)


# -------------------------------------------------------------------------------------------------- ground
CODES = {2: 1, 4: 2, 6: 3}


def rects(mask):
    """Cover the true cells with few rectangles."""
    m = mask.copy()
    out = []
    for u in range(m.shape[0]):
        v = 0
        while v < m.shape[1]:
            if not m[u, v]:
                v += 1
                continue
            e = v
            while e < m.shape[1] and m[u, e]:
                e += 1
            f = u+1
            while f < m.shape[0] and m[f, v:e].all():
                f += 1
            m[u:f, v:e] = False
            out.append((u, v, f, e))
            v = e
    return out


def ground(city, p, built, shade):
    k = p.kind
    yard = {'terrace': 'paving', 'georgian': 'paving', 'estate': 'grass', 'docklands': 'granite', 'city': 'setts', 'mansions': 'setts',
            'theatre': 'setts', 'station': 'asphalt_old', 'wharf': 'cobbles', 'port': 'concrete', 'works': 'asphalt_old', 'yard': 'gravel'}
    cover = np.zeros(k.shape, np.uint8)
    names = ['', 'paving', 'grass', 'setts', 'granite', 'asphalt_old', 'cobbles', 'concrete', 'gravel']
    cover[k == P.WALK] = 1
    cover[k == P.GRASS] = 2
    cover[k == P.PLAZA] = 4
    cover[k == P.QUAY] = 3
    for b in p.blocks:
        if b.use in ('park', 'green', 'garden', 'square'):
            continue
        a = cover[b.u0:b.u1, b.v0:b.v1]
        a[k[b.u0:b.u1, b.v0:b.v1] == P.LOT] = names.index(yard.get(b.district, 'paving') if b.use not in ('towers', 'fair') else
                                                          {'towers': 'grass', 'fair': 'paving'}[b.use])
    cover[built] = 0

    def corner(u, v):
        return shade[np.clip(u, 0, P.SIZE), np.clip(v, 0, P.SIZE)]

    for cu in range(0, P.SIZE, CHUNK):
        for cv in range(0, P.SIZE, CHUNK):
            part = cover[cu:cu+CHUNK, cv:cv+CHUNK]
            m = city.solid(cu, cv)
            for c in np.unique(part):
                if not c:
                    continue
                for a, b, e, f in rects(part == c):
                    a, b, e, f = a+cu, b+cv, e+cu, f+cv
                    m.level(a*S, b*S, e*S, f*S, 0., names[c], [corner(a, b), corner(e, b), corner(e, f), corner(a, f)])
            for a, b, e, f in rects(k[cu:cu+CHUNK, cv:cv+CHUNK] == P.WATER):
                m.level((a+cu)*S, (b+cv)*S, (e+cu)*S, (f+cv)*S, WATER_Y, 'water')

    # Carriageways: straight pieces between crossings carry their markings in uv.
    road = k == P.ROAD
    cross = np.zeros(k.shape, bool)
    count = np.zeros(k.shape, np.uint8)
    for r in p.roads:
        i, j = r.at+r.walk, r.at+r.walk+r.deck
        s = (slice(i, j), slice(r.a, r.b)) if r.axis == 0 else (slice(r.a, r.b), slice(i, j))
        count[s] += 1
    cross = road & (count > 1)
    for r in p.roads:
        i, j = r.at+r.walk, r.at+r.walk+r.deck
        line = np.arange(r.a, r.b)
        strip = (cross[i:j, r.a:r.b].any(0), road[i:j, r.a:r.b].all(0)) if r.axis == 0 else (cross[r.a:r.b, i:j].any(1), road[r.a:r.b, i:j].all(1))
        t = 0
        while t < len(line):
            if strip[0][t] or not strip[1][t]:
                t += 1
                continue
            e = t
            while e < len(line) and not strip[0][e] and strip[1][e]:
                e += 1
            a, b = line[t], line[t]+(e-t)
            ends = (t > 0 and strip[0][t-1], e < len(line) and strip[0][e])
            piece(city, r, i, j, a, b, ends, corner)
            t = e
    for cu in range(0, P.SIZE, CHUNK):
        for cv in range(0, P.SIZE, CHUNK):
            m = city.solid(cu, cv)
            for a, b, e, f in rects(cross[cu:cu+CHUNK, cv:cv+CHUNK]):
                m.level((a+cu)*S, (b+cv)*S, (e+cu)*S, (f+cv)*S, ROAD_Y, 'asphalt', uv=[(0, 0)]*4)
    kerbs(city, k)
    quays(city, k, p)


def piece(city, r, i, j, a, b, ends, corner):
    half = (j-i)/2
    code = CODES.get(r.lanes, 1)
    cuts = [a]
    zebra = []
    if ends[0] and b-a > 9:
        zebra.append((a, a+2))
        cuts += [a+2, a+3]
    if ends[1] and b-a > 9:
        zebra.append((b-2, b))
        cuts += [b-3, b-2]
    cuts += [x for x in range((a//CHUNK+1)*CHUNK, b, CHUNK)]+[b]
    cuts = sorted(set(cuts))
    for lo, hi in zip(cuts[:-1], cuts[1:]):
        kind = code
        if any(z0 <= lo and hi <= z1 for z0, z1 in zebra):
            kind = 5                                 # studs and stripes of a crossing
        elif hi-lo == 1 and zebra and (lo == a+2 or hi == b-2):
            kind = 6 if lo == a+2 else 7             # the stop line on the side that faces the crossing
        if r.axis == 1:
            kind = -kind
        for x0 in range(i, j):
            pass
        for s0, s1 in chunks(i, j):
            for q0, q1 in ((s0, s1),):
                l0, l1 = q0-i-half, q1-i-half
                if r.axis == 0:
                    box, uv = (q0, lo, q1, hi), [(l0, kind), (l1, kind), (l1, kind), (l0, kind)]
                else:
                    box, uv = (lo, q0, hi, q1), [(l0, kind), (l0, kind), (l1, kind), (l1, kind)]
                m = city.solid((box[0]+box[2])/2, (box[1]+box[3])/2)
                c = [corner(box[0], box[1]), corner(box[2], box[1]), corner(box[2], box[3]), corner(box[0], box[3])]
                m.level(box[0]*S, box[1]*S, box[2]*S, box[3]*S, ROAD_Y, 'asphalt', c, uv)


def chunks(i, j):
    out = []
    while i < j:
        e = min(j, (i//CHUNK+1)*CHUNK)
        out.append((i, e))
        i = e
    return out


def edges(inside, outside):
    """Runs along the grid where a cell of one kind meets one of another: (axis, line, from, to, side)."""
    out = []
    for axis in (0, 1):
        a, b = (inside, outside) if axis == 0 else (inside.T, outside.T)
        for side in (1, -1):
            hit = np.zeros(a.shape, bool)
            if side == 1:
                hit[:-1] = a[:-1] & b[1:]
            else:
                hit[1:] = a[1:] & b[:-1]
            for u in range(a.shape[0]):
                row = hit[u]
                if not row.any():
                    continue
                d = np.flatnonzero(np.diff(np.r_[0, row.astype(np.int8), 0]))
                for s, e in d.reshape(-1, 2):
                    for lo, hi in chunks(int(s), int(e)):
                        out.append((axis, u+(side == 1), lo, hi, side))
    return out


def strip(m, axis, x0, x1, y0, y1, lo, hi, n, mat, ao=1.):
    """A face along a run: from (x0, y0) to (x1, y1) across it."""
    q = [(x0, y0, lo), (x1, y1, lo), (x1, y1, hi), (x0, y0, hi)]
    if axis == 1:
        q = [(z, y, x) for x, y, z in q]
        n = (n[2], n[1], n[0])
    m.face(q, n, mat, ao=ao)


def kerbs(city, k):
    road = k == P.ROAD
    land = np.isin(k, (P.WALK, P.LOT, P.GRASS, P.PLAZA, P.QUAY))
    for axis, line, lo, hi, side in edges(land, road):
        x, w = line*S, 130.*side
        mid = (lo+hi)/2
        m = city.solid(*((line-.5*side, mid) if axis == 0 else (mid, line-.5*side)))
        lo, hi = lo*S, hi*S
        strip(m, axis, x-w, x-14*side, 5, 5, lo, hi, (0, 1, 0), 'kerb')
        strip(m, axis, x-14*side, x, 5, -10, lo, hi, (side, 1, 0), 'kerb')
        strip(m, axis, x, x, -10, ROAD_Y, lo, hi, (side, 0, 0), 'kerb', .7)
        # the gutter's double line is paint, the drain channel is not
        strip(m, axis, x, x+26*side, ROAD_Y+3, ROAD_Y+3, lo, hi, (0, 1, 0), 'setts', .8)


def quays(city, k, p):
    water = k == P.WATER
    land = ~water
    for axis, line, lo, hi, side in edges(land, water):
        x = line*S
        mid = (lo+hi)/2
        at = (line-.5*side, mid) if axis == 0 else (mid, line-.5*side)
        m = city.solid(*at)
        a, b = lo*S, hi*S
        natural = at[1] < 30 or at[0] > 478
        strip(m, axis, x, x, 0, WATER_Y-60, a, b, (side, 0, 0), 'rustic' if not natural else 'gravel', [1, .5, .5, 1])
        if natural:
            continue
        strip(m, axis, x-330*side, x+30*side, 26, 26, a, b, (0, 1, 0), 'granite')
        strip(m, axis, x+30*side, x+30*side, 26, -60, a, b, (side, 0, 0), 'granite')
        strip(m, axis, x+30*side, x, -60, -60, a, b, (0, -1, 0), 'granite', .5)
        strip(m, axis, x-330*side, x-330*side, 26, 0, a, b, (-side, 0, 0), 'granite')
        on_bridge = k[int(at[0]), int(at[1])] in (P.WALK, P.ROAD)
        for t in range(lo, hi):
            u, v = ((line*1.-.16*side, t+.5) if axis == 0 else (t+.5, line*1.-.16*side))
            if at[1] < 300 or not on_bridge:
                city.thing('railing', u*S, 26, v*S, 90 if axis == 0 else 0)
        if not on_bridge and (hi-lo) >= 6:
            for t in range(lo+3, hi, 9):
                u, v = ((line-1.1*side, t+.5) if axis == 0 else (t+.5, line-1.1*side))
                city.thing('lamp_quay', u*S, 0, v*S, 0 if axis == 0 else 90, tint=rgb(30, 60, 50))
                city.lamps.append((u*S, 1700, v*S, 7500, 1., .78, .46, 1.1))


# -------------------------------------------------------------------------------------------------- the street
def street(city, p, d, r):
    k = p.kind

    def free(u, v):
        return 0 <= u < P.SIZE and 0 <= v < P.SIZE and k[int(u), int(v)] == P.WALK
    for road in p.roads:
        main = road.lanes >= 4
        old = road.name in ('Exchange Street', 'Priory Street', 'Alder Street', 'Tanner Street', 'Chapel Street', 'Union Street')
        for side in (0, 1):
            line = road.at+road.walk-.42 if side == 0 else road.at+road.walk+road.deck+.42
            face = 90 if road.axis == 0 else 0
            yaw = (face+180*side+(180 if road.axis == 0 else 0)) % 360
            t = road.a+3.+(4 if side else 0)
            n = 0
            while t < road.b-2:
                u, v = (line, t) if road.axis == 0 else (t, line)
                if free(u, v):
                    n += 1
                    if n % 2:
                        lamp = 'lamp_old' if old else ('lamp_double' if road.lanes == 6 else 'lamp_tall')
                        city.thing(lamp, u*S, 0, v*S, yaw, tint=rgb(28, 34, 32) if old else rgb(120, 126, 126))
                        reach = 0 if old else 1.3
                        lu, lv = (u+(reach if side == 0 else -reach), v) if road.axis == 0 else (u, v+(reach if side == 0 else -reach))
                        city.lamps.append((lu*S, 1950 if old else 3800, lv*S, 6500 if old else 11000, 1., .74 if old else .66, .42 if old else .3, 1. if old else 1.5))
                    elif main or r.random() < .55:
                        city.thing(r.choice(('tree_a', 'tree_b', 'tree_a')) if main else 'tree_c', u*S, 0, v*S, r.random()*360, r.uniform(.85, 1.15),
                                   tint=r.choice(GREEN))
                t += 5.5 if main else 6.5
            # smaller things stand against the kerb line or the wall
            t = road.a+2.
            while t < road.b-2:
                t += r.uniform(3., 9.)
                back = r.random() < .5
                off = 1.55 if back else .55
                lu = road.at+road.walk-off if side == 0 else road.at+road.walk+road.deck+off
                u, v = (lu, t) if road.axis == 0 else (t, lu)
                if not free(u, v):
                    continue
                what = r.choices(['bin_street', 'bench', 'post_box', 'phone_box', 'bollard', 'wheelie', 'bags', 'planter', 'crate', 'signpost', 'newsstand', None],
                                 [9, 7, 2, 2.4, 6, 4, 4, 4, 2, 1.2, .7, 6])[0]
                if what is None or (what in ('planter', 'bench') and not main and r.random() < .5):
                    continue
                tint = {'post_box': rgb(150, 26, 24), 'phone_box': rgb(20, 66, 48), 'bin_street': rgb(26, 44, 38), 'newsstand': r.choice(PAINTS),
                        'signpost': rgb(24, 40, 36), 'wheelie': r.choice((rgb(36, 60, 42), rgb(40, 42, 46), rgb(30, 50, 90)))}.get(what, 0xFFFFFFFF)
                city.thing(what, u*S, 0, v*S, yaw+180*(what in ('bench', 'newsstand') and False), 1., tint)
    # Signals where two bigger roads cross.
    ns = [q for q in p.roads if q.axis == 0]
    ew = [q for q in p.roads if q.axis == 1]
    for a in ns:
        for b in ew:
            if a.lanes+b.lanes < 6 or not (a.a <= b.at < a.b and b.a <= a.at < b.b):
                continue
            u0, u1, v0, v1 = a.at+a.walk, a.at+a.walk+a.deck, b.at+b.walk, b.at+b.walk+b.deck
            for u, v, yaw, phase in ((u0-.4, v0-.4, 180, 1), (u1+.4, v1+.4, 0, 1), (u1+.4, v0-.4, 90, 2), (u0-.4, v1+.4, 270, 2)):
                if free(u, v):
                    city.thing('traffic_light', u*S, 0, v*S, yaw, flags=phase)
    greens(city, p, r)


def greens(city, p, r):
    k = p.kind
    for b in p.blocks:
        w, h = b.u1-b.u0, b.v1-b.v0
        cu, cv = (b.u0+b.u1)/2, (b.v0+b.v1)/2
        if b.use == 'square':
            city.thing('column', cu*S, 0, cv*S, 0)
            for sx in (-1, 1):
                city.thing('fountain', (cu+sx*w*.3)*S, 0, cv*S, 0)
            for i in range(-3, 4):
                for s in (-1, 1):
                    city.thing('bench_stone', (cu+i*5)*S, 0, (cv+s*(h/2-3))*S, 0 if s > 0 else 180)
                    if i % 2:
                        city.thing('tree_c', (cu+i*5+2.5)*S, 0, (cv+s*(h/2-1.6))*S, r.random()*360, 1.05)
            continue
        if b.use not in ('park', 'green', 'garden', 'towers', 'fair') and b.district != 'estate':
            continue
        fence = b.use in ('park', 'garden')
        if fence:
            for i in range(w):
                if abs(i-w/2) < 2:
                    continue
                for v in (b.v0+.25, b.v1-.25):
                    city.thing('fence_park', (b.u0+i+.5)*S, 0, v*S, 0)
            for i in range(h):
                if abs(i-h/2) < 2:
                    continue
                for u in (b.u0+.25, b.u1-.25):
                    city.thing('fence_park', u*S, 0, (b.v0+i+.5)*S, 90)
        n = int(w*h*({'park': .035, 'green': .02, 'garden': .03, 'towers': .012, 'fair': .008}.get(b.use, .012)))
        for _ in range(n):
            u, v = b.u0+1.5+(w-3)*r.random(), b.v0+1.5+(h-3)*r.random()
            if k[int(u), int(v)] in (P.GRASS, P.LOT) and city.built[int(u), int(v)] == 0 and \
                    not city.built[max(int(u)-1, 0):int(u)+2, max(int(v)-1, 0):int(v)+2].any():
                city.thing(r.choice(('tree_a', 'tree_b', 'tree_b', 'tree_c')), u*S, 0, v*S, r.random()*360, r.uniform(.9, 1.5), r.choice(GREEN))
        if b.use in ('park', 'garden', 'green'):
            for i in range(4):
                a = math.pi/4+math.pi/2*i
                city.thing('bed', (cu+7*math.cos(a))*S, 0, (cv+7*math.sin(a))*S, r.random()*360)
                city.thing('bench', (cu+4.4*math.cos(a+.8))*S, 0, (cv+4.4*math.sin(a+.8))*S, 90-math.degrees(a+.8)+180)
            if b.use != 'green':
                city.thing('fountain', cu*S, 0, cv*S, 0, .8)


def yards(city, p, d, r):
    """The backs: bins, crates, pallets, now and then a skip. The port gets its containers."""
    for b in p.blocks:
        if b.use in ('park', 'green', 'garden', 'square', 'fair'):
            continue
        w, h = b.u1-b.u0, b.v1-b.v0
        many = {'wharf': 26, 'works': 30, 'yard': 34, 'port': 12, 'theatre': 14, 'mansions': 12}.get(b.district, 8)
        for _ in range(many):
            u, v = r.uniform(b.u0+.6, b.u1-.6), r.uniform(b.v0+.6, b.v1-.6)
            if city.built[int(u), int(v)]:
                continue
            what = r.choices(['crate', 'pallet', 'barrel', 'wheelie', 'bags', 'skip'], [5, 4, 4, 4, 4, .8])[0]
            for j in range(r.randint(1, 4) if what in ('crate', 'barrel') else 1):
                a = r.random()*6.28
                q = .36*(j > 0)
                city.thing(what, (u+q*math.cos(a))*S, 0, (v+q*math.sin(a))*S, r.random()*360, 1., r.choice(PAINTS))
        if b.district in ('port', 'yard'):
            colours = [rgb(150, 60, 40), rgb(50, 90, 130), rgb(60, 110, 80), rgb(190, 150, 60), rgb(130, 130, 130), rgb(110, 40, 40)]
            for _ in range(26):
                u, v = r.uniform(b.u0+3, b.u1-3), r.uniform(b.v0+2, b.v1-2)
                if city.built[int(u)-2:int(u)+3, int(v)-1:int(v)+2].any():
                    continue
                for j in range(r.randint(1, 3)):
                    city.thing('container', u*S, 1131*j, v*S, r.choice((0, 0, 180))+r.uniform(-1, 1), 1., r.choice(colours))


# -------------------------------------------------------------------------------------------------- light
def openness(height, y_levels, cells=2):
    """How much sky a point sees, 0..1, on a grid of 2 x 2 blocks at several heights."""
    n = P.SIZE//cells
    h = height.reshape(n, cells, n, cells).max((1, 3))
    out = np.zeros((len(y_levels), n, n), np.float32)
    dirs = [(math.cos(a), math.sin(a)) for a in np.linspace(0, 2*math.pi, 17)[:-1]]
    steps = [1, 2, 3, 4, 6, 8, 11, 15, 20, 27]
    i, j = np.meshgrid(np.arange(n), np.arange(n), indexing='ij')
    for q, y in enumerate(y_levels):
        total = np.zeros((n, n), np.float32)
        for dx, dz in dirs:
            t = np.zeros((n, n), np.float32)
            for s in steps:
                a = np.clip(np.rint(i+dx*s).astype(int), 0, n-1)
                b = np.clip(np.rint(j+dz*s).astype(int), 0, n-1)
                t = np.maximum(t, (h[a, b]-y)/(s*cells*S))
            total += 1-t/np.sqrt(1+t*t)              # the share of the slice above the horizon, cosine weighted
        out[q] = total/len(dirs)
    return out


def main(path):
    t0 = time.time()
    p = P.build()
    r = Random(1996)
    city = City()
    d = Dresser(p.kind, city)
    for b in p.blocks:
        fill(d, city, b, Random(b.u0*1000+b.v0))
    city.built = d.head > 0
    d.dress()
    levels = [0, 512, 1536, 3072, 6144, 10240, 16384, 26624]
    sky = openness(np.where(d.head > 0, d.head, 0), levels)
    n = sky.shape[1]
    fine = np.ones((P.SIZE+1, P.SIZE+1), np.float32)
    up = np.repeat(np.repeat(sky[1], 2, 0), 2, 1)
    blur = np.pad(up, 1, mode='edge')
    fine[:, :] = (blur[:-1, :-1]+blur[1:, :-1]+blur[:-1, 1:]+blur[1:, 1:])/4
    ground(city, p, city.built, np.ones_like(fine))
    street(city, p, d, r)
    yards(city, p, d, r)
    vol = np.rint(np.clip(sky, 0, 1)*255).astype('u1').transpose(0, 2, 1)     # [level, v, u]
    kind = p.kind.copy()
    stand = np.where(d.stand > 0, np.rint(d.stand/256), 0).astype('<i2')
    info = city.write(path, vol.reshape(-1), [(b'KIND', kind.reshape(-1)), (b'ROOF', stand.reshape(-1))])
    print(f'{time.time()-t0:.0f} s', len(d.volumes), 'buildings', info)
    print('highest', d.head.max()/434, 'm; sky at street level', float(sky[1][~(d.head[::2, ::2] > 0)].mean()), 'grid', n)
    return p, d, city


if __name__ == '__main__':
    main(sys.argv[1])
