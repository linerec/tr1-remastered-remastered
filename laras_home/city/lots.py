"""Building land into plots: walk round a block, give every house its front, and let the backs meet in a yard.

A plot is a ring of points with a mark on every edge: 's' faces a street, 'y' a yard, 'p' the neighbour's wall. Fronts
follow the street, so a bent street gets a bent row of houses. Where two streets meet, one building turns the corner.
"""
import math
from dataclasses import dataclass, field
from random import Random

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon


@dataclass
class Plot:
    ring: list                       # points, counterclockwise
    marks: str                       # one letter an edge
    side: int = 0
    corner: bool = False
    left: int = -1                   # neighbours in the row
    right: int = -1
    front: float = 0.                # length facing the street

    @property
    def shape(self):
        return Polygon(self.ring)


def ccw(p):
    p = np.asarray(p, float)
    if np.allclose(p[0], p[-1]):
        p = p[:-1]
    a = np.sum(p[:, 0]*np.roll(p[:, 1], -1)-np.roll(p[:, 0], -1)*p[:, 1])
    return p if a > 0 else p[::-1]


def corners(ring, sharp=28.):
    """Indices of the points where the street really turns."""
    d = np.roll(ring, -1, axis=0)-ring
    d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
    b = np.roll(d, 1, axis=0)
    turn = np.degrees(np.arctan2(b[:, 0]*d[:, 1]-b[:, 1]*d[:, 0], (b*d).sum(1)))
    # A rounded corner is several small turns: gather those within a short stretch.
    n, out, used = len(ring), [], np.zeros(len(ring), bool)
    length = np.linalg.norm(np.roll(ring, -1, axis=0)-ring, axis=1)
    for i in np.argsort(-np.abs(turn)):
        if used[i]:
            continue
        total, near, reach = turn[i], [i], 0.
        for way in (1, -1):
            j, reach = i, 0.
            while True:
                reach += length[j] if way == 1 else length[(j-1) % n]
                j = (j+way) % n
                if reach > 2.6 or j == i or used[j]:
                    break
                total += turn[j]
                near.append(j)
        if abs(total) > sharp:
            out.append((i, total))
            for j in near:
                used[j] = True
    return sorted(out)


def square_up(shape):
    """The block with its rounded corners brought back to points: houses are built to the corner."""
    ring = ccw(shape.exterior.coords)
    turn = corners(ring)
    if len(turn) < 3:
        return ring, [0, len(ring)//3, 2*len(ring)//3]
    return ring, [i for i, _ in turn]


def walk(ring, i, j):
    """The points from corner i to corner j."""
    out = [ring[i]]
    k = i
    while k != j:
        k = (k+1) % len(ring)
        out.append(ring[k])
    return np.array(out)


def along(p, s):
    """Points at distances s along a line, and the outward normals there."""
    d = np.diff(p, axis=0)
    l = np.linalg.norm(d, axis=1)
    c = np.r_[0, np.cumsum(l)]
    out = np.stack([np.interp(s, c, p[:, k]) for k in (0, 1)], 1)
    return out, c[-1]


def widths(r, total, lo, hi, first, last):
    """Fronts that add up: two at the ends for the corner houses, the rest between lo and hi."""
    if total < first+last+lo*.8:
        return [total/2, total/2] if total > 2 else [total]
    rest = total-first-last
    out = []
    while rest > 0:
        w = r.uniform(lo, hi)
        if rest-w < lo*.75:
            w = rest if rest < hi*1.15 else rest/2
        w = min(w, rest)
        out.append(w)
        rest -= w
    return [first]+out+[last]


def trim(plot, left, others):
    """Fit a plot to what is left of it. False if too little of its front survives."""
    old = plot.ring+plot.ring[:1]
    front = [LineString((a, b)) for a, b, t in zip(old[:-1], old[1:], plot.marks) if t == 's']
    ring = [tuple(q) for q in ccw(left.exterior.coords)]
    marks, length = '', 0.
    for a, b in zip(ring, ring[1:]+ring[:1]):
        mid = Point((a[0]+b[0])/2, (a[1]+b[1])/2)
        if any(f.distance(mid) < .06 and f.distance(Point(a)) < .2 and f.distance(Point(b)) < .2 for f in front):
            marks += 's'
            length += math.dist(a, b)
        else:
            marks += 'p' if any(o.distance(mid) < .08 for o in others) else 'y'
    if length < .55*sum(f.length for f in front) or length < 1.4:
        return False
    plot.ring, plot.marks = ring, marks
    return True


def plots(shape, r, lo, hi, deep, corner=None):
    """-> (plots, the yard they leave)."""
    try:
        fat = shapely.maximum_inscribed_circle(shape).length
    except Exception:
        fat = deep
    deep = min(deep, fat*.94)
    ring, marks = square_up(shape)
    n = len(marks)
    sides = [walk(ring, marks[k], marks[(k+1) % n]) for k in range(n)]
    wide = corner or max(deep*.95, lo)
    out = []
    chains = []
    for k, line in enumerate(sides):
        total = np.linalg.norm(np.diff(line, axis=0), axis=1).sum()
        if total < 1.6:
            chains.append(None)
            continue
        w = widths(r, total, lo, hi, min(wide, total*.5), min(wide, total*.5))
        s = np.r_[0, np.cumsum(w)]
        s[-1] = total
        pts, _ = along(line, s)
        chains.append(pts)
    good = [k for k in range(n) if chains[k] is not None]
    if len(good) < 2:
        return [Plot([tuple(p) for p in ring], 's'*len(ring), corner=True)], None
    # Inward normals of the chords; at a corner the two rows share the bisector.
    rows = []
    for q, k in enumerate(good):
        p = chains[k]
        d = np.diff(p, axis=0)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
        rows.append((p, np.stack([-d[:, 1], d[:, 0]], 1), k))
    for q, (p, normal, k) in enumerate(rows):
        before, after = rows[q-1], rows[(q+1) % len(rows)]
        back = []
        for i in range(len(p)):
            a = normal[i-1] if i else before[1][-1]
            b = normal[i] if i < len(normal) else after[1][0]
            m = a+b
            c = np.linalg.norm(m)
            if c < .5:
                m, c = b, 1.
            m = m/c
            stretch = 1/max(a@m, .42)
            back.append(p[i]+m*deep*stretch)
        for i in range(len(p)-1):
            quad = [tuple(p[i]), tuple(p[i+1]), tuple(back[i+1]), tuple(back[i])]
            out.append([quad, 'spyp', q, i, len(p)-1, k])
    # The first and the last house of neighbouring rows become one that turns the corner.
    done, res, index = set(), [], {}
    m = len(rows)
    byrow = {(o[2], o[3]): o for o in out}
    for q in range(m):
        last = byrow[(q, len(rows[q][0])-2)]
        first = byrow[((q+1) % m, 0)]
        if last is first or id(last) in done or id(first) in done:
            continue
        a, b = last[0], first[0]
        gap = math.dist(a[1], b[0])
        d0, d1 = np.subtract(a[1], a[0]), np.subtract(b[1], b[0])
        bend = math.degrees(math.atan2(d0[0]*d1[1]-d0[1]*d1[0], d0@d1))
        if gap > 3.2 or bend < 24 or bend > 152:
            continue
        ring2 = [a[0], a[1], b[1], b[2], a[3]] if gap < .9 else [a[0], a[1], b[0], b[1], b[2], a[3]]
        text = 'sspyp' if gap < .9 else 'ssspyp'
        # back corner of the pair, if it adds a corner to the yard
        mid = a[2]
        ring2.insert(-1, mid)
        text = text[:-2]+'yyp'
        poly = Polygon(ring2)
        if poly.is_valid and poly.area > 6:
            done.update((id(last), id(first)))
            res.append(Plot([tuple(x) for x in ring2], text, q, True))
            index[id(last)] = index[id(first)] = len(res)-1
    for o in out:
        if id(o) in done:
            continue
        poly = Polygon(o[0])
        if not poly.is_valid or poly.exterior.is_ccw is False or poly.area < 5:
            continue
        res.append(Plot([tuple(x) for x in o[0]], o[1], o[2]))
        index[id(o)] = len(res)-1
    # Neighbours, for party walls and gables.
    order = [byrow[(q, i)] for q in range(m) for i in range(len(rows[q][0])-1)]
    for a, b in zip(order, order[1:]+order[:1]):
        i, j = index.get(id(a)), index.get(id(b))
        if i is not None and j is not None and i != j:
            res[i].right, res[j].left = j, i
    # Rows that run into each other at the back: the later one gives up what it cannot have.
    keep, taken = [], []
    tree = [p.shape for p in res]
    drop = set()
    for i in sorted(range(len(res)), key=lambda k: (not res[k].corner, k)):
        a = tree[i]
        over = [q for q in taken if q.intersects(a) and q.intersection(a).area > .02]
        if over:
            left = a.difference(shapely.union_all(over).buffer(.02, join_style=2))
            left = max(left.geoms, key=lambda g: g.area) if hasattr(left, 'geoms') else left
            left = left.simplify(.12) if left.geom_type == 'Polygon' else left
            if left.geom_type != 'Polygon' or left.area < max(7., .4*a.area) or not trim(res[i], left, over):
                drop.add(i)
                continue
            tree[i] = res[i].shape
        taken.append(tree[i])
    taken = []
    remap = {}
    for i, p in enumerate(res):
        if i not in drop:
            remap[i] = len(keep)
            keep.append(p)
            taken.append(tree[i])
    for p in keep:
        p.left, p.right = remap.get(p.left, -1), remap.get(p.right, -1)
        ring3 = p.ring+p.ring[:1]
        p.front = sum(math.dist(a, b) for a, b, t in zip(ring3[:-1], ring3[1:], p.marks) if t == 's')
    yard = shape.difference(shapely.union_all(taken).buffer(.03)) if taken else shape
    return keep, yard


if __name__ == '__main__':
    import sys
    from PIL import Image, ImageDraw
    import growth
    c = growth.build()
    r = Random(4)
    k = 4
    im = Image.new('RGB', (512*k, 512*k), (226, 218, 200))
    d = ImageDraw.Draw(im)
    count = lost = 0
    SPEC = {'old': (2.4, 4.4, 6.5), 'village': (2.6, 4.6, 6.5), 'terrace': (2.6, 3.4, 7.), 'georgian': (3., 4., 8.), 'city': (5, 11, 10), 'borough': (3, 7, 8.5)}
    for b in c.blocks:
        got, yard = plots(b.shape, r, *SPEC.get(b.zone, (6, 12, 10)))
        for p in got:
            count += 1
            d.polygon([(x*k, 512*k-y*k) for x, y in p.ring], fill=growth.ZONES[b.zone] if not p.corner else (240, 190, 120), outline=(70, 50, 40))
    im.save(sys.argv[1])
    print(count, 'plots', lost)
