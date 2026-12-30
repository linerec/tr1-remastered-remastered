"""Plots become buildings: a style, a height, fronts of modules, a roof that fits the ground it stands on.

Works on any ring of points. Marks tell what an edge looks at: 's' street, 'y' yard, 'p' a neighbour (bare wall above
the neighbour's roof). Heights are settled for a whole block first, so party walls know what covers them.
"""
import math
from dataclasses import dataclass, field
from random import Random

import mapbox_earcut as earcut
import numpy as np
from shapely.geometry import Polygon

from buildings import GLASS, NEUTRAL, PAINTS, PANELS, STONES, STUCCO, STYLES, WHITE, Style, rgb
from facade import MODULES, NAMES

S = 1024.
PLAIN = 0xFFFF
INDEX = {n: i for i, n in enumerate(NAMES)}
LIME = [rgb(246, 238, 220), rgb(240, 226, 196), rgb(236, 214, 178), rgb(244, 232, 226), rgb(226, 220, 200), rgb(232, 200, 160)]
OAK = [rgb(172, 144, 116), rgb(145, 120, 96), rgb(197, 175, 146)]

STYLES = dict(STYLES)
STYLES['timber'] = Style([('stucco', c) for c in LIME], [('wood', c) for c in OAK], PAINTS+[rgb(110, 30, 26), rgb(40, 60, 46)], 1152, 1408, 1100,
                         [('timber_door', 1), ('timber_ground', 1.2), ('timber_shop', 1.5)], [('timber_ground', 1), ('timber_blank', 1)],
                         [['timber_window', 'timber_blank'], ['timber_window'], ['timber_oriel', 'timber_window']], [['timber_window', 'timber_blank']],
                         'timber_eaves', 'gable_front', 1400, frame=[OAK[1], WHITE])
STYLES['cottage'] = Style([('rustic', NEUTRAL), ('stucco', LIME[0]), ('brick_red', NEUTRAL), ('stucco', LIME[3])], [('sandstone', STONES[1]), ('wood', rgb(70, 52, 38))],
                          PAINTS, 1152, 1280, 1280, [('house_door', 1), ('house_ground', 1.3)], [('house_ground', 1)], [['sash_1'], ['sash_1', 'house_blank']],
                          [['sash_1', 'house_blank']], 'gutter', 'pitched', 1500)
STYLES['stone_old'] = Style([('sandstone', STONES[1]), ('limestone', NEUTRAL), ('rustic', NEUTRAL)], [('sandstone', STONES[0]), ('limestone', NEUTRAL)], PAINTS,
                            1408, 1664, 1200, [('shop_wood', 1.5), ('house_door', 1), ('house_ground_arch', 1)], [('service', 1)],
                            [['sash_arch', 'sash_1'], ['sash_6'], ['stone_plain']], [['sash_1', 'house_pipe']], 'gutter', 'pitched', 1500)
STYLES['semi'] = Style([('brick_red', NEUTRAL), ('stucco', STUCCO[0]), ('brick_stock', NEUTRAL)], [('stucco', WHITE), ('tiles', NEUTRAL)], PAINTS, 1216, 1344, 1500,
                       [('house_door', 1), ('bay', 1)], [('house_ground', 1)], [['bay', 'sash_1'], ['sash_2', 'sash_1']], [['sash_2', 'sash_1']], 'gutter', 'hip', 1536)


@dataclass
class House:
    ring: list
    marks: str
    style: str
    floors: int
    base: float
    seed: int
    look: dict = None
    lots: int = 0
    roof: str = ''
    beside: dict = field(default_factory=dict)       # edge -> what the neighbour covers, in absolute height
    corner: bool = False
    shops: bool = False
    jetty: float = 0.
    ground: bool = True
    name: str = ''
    crown: float = 0.
    top: float = 0.
    stand: float = 0.


def dress(r, style, wall=None):
    s = STYLES[style]
    return dict(wall=wall or r.choice(s.walls), trim=r.choice(s.trims), paint=r.choice(s.paints), frame=r.choice(s.frame), mid=r.choice(s.mid),
                back=r.choice(s.back) if s.back else None, seed=r.getrandbits(24))


def inset(ring, d):
    """The ring drawn in by d, point for point. None where it folds over."""
    p = np.asarray(ring, float)
    e = np.roll(p, -1, 0)-p
    l = np.linalg.norm(e, axis=1, keepdims=True)
    if (l < 1e-6).any():
        return None
    e = e/l
    n = np.stack([-e[:, 1], e[:, 0]], 1)
    m = n+np.roll(n, 1, 0)
    c = (m*m).sum(1)/2
    if (c < .12).any():
        return None
    q = p+m*(np.broadcast_to(d, (len(p),)).reshape(-1, 1)/c[:, None])
    f = np.roll(q, -1, 0)-q
    if ((f*e).sum(1) < .02).any():
        return None
    g = Polygon(q)
    return q if g.is_valid and g.exterior.is_ccw and g.area > .5 else None


class Yard:
    """Everything houses add to a chunk: faces with their own directions."""

    def __init__(self, out):
        self.out = out

    def at(self, p):
        return self.out.solid(p[0], p[1])

    def flat(self, ring, y, mat, up=1, ao=1.):
        p = np.asarray(ring, float)
        m = self.at(p.mean(0))
        tri = earcut.triangulate_float64(p, np.array([len(p)], np.uint32)).reshape(-1, 3)
        mat, tint = m._m(mat)
        for t in tri:
            m.face([(p[i][0]*S, y, p[i][1]*S) for i in t], (0, up, 0), mat, tint, ao)

    def wall(self, a, b, y0, y1, mat, ao=1., inward=False):
        """Upright, facing outwards when a to b runs counterclockwise."""
        d = np.subtract(b, a)
        n = np.array([d[1], -d[0]])*(-1 if inward else 1)
        m = self.at(np.add(a, b)/2)
        mat, tint = m._m(mat)
        m.face([(a[0]*S, y0, a[1]*S), (b[0]*S, y0, b[1]*S), (b[0]*S, y1, b[1]*S), (a[0]*S, y1, a[1]*S)], (n[0], 0, n[1]), mat, tint, ao)

    def slope(self, pts, mat, ao=1.):
        """A roof plane through points (u, y, v); looks up."""
        p = [np.array([u*S, y, v*S]) for u, y, v in pts]
        n = np.cross(p[1]-p[0], p[2]-p[0])
        if np.abs(n).max() < 1e-3 and len(p) > 3:
            n = np.cross(p[2]-p[0], p[3]-p[0])
        if np.abs(n).max() < 1e-3:
            return
        if n[1] < 0:
            n = -n
        c = np.mean(p, 0)/S
        m = self.at((c[0], c[2]))
        mat, tint = m._m(mat)
        m.face(p, n, mat, tint, ao)

    def side(self, pts, n, mat, ao=1.):
        p = [(u*S, y, v*S) for u, y, v in pts]
        m = self.at((pts[0][0], pts[0][2]))
        mat, tint = m._m(mat)
        m.face(p, (n[0], 0, n[1]), mat, tint, ao)

    def prism(self, ring, y0, y1, mat, top=True):
        ring = [tuple(q) for q in ring]
        for a, b in zip(ring, ring[1:]+ring[:1]):
            self.wall(a, b, y0, y1, mat)
        if top:
            self.flat(ring, y1, mat)

    def bar(self, c, along, half, deep, y0, y1, mat, top=True):
        a = np.array(along, float)
        n = np.array([a[1], -a[0]])
        c = np.asarray(c, float)
        self.prism([c-a*half+n*deep, c+a*half+n*deep, c+a*half-n*deep, c-a*half-n*deep], y0, y1, mat, top)


def unit(a, b):
    d = np.subtract(b, a).astype(float)
    n = np.linalg.norm(d)
    return d/max(n, 1e-9), n


class Builder:
    def __init__(self, out, lie):
        self.out, self.lie, self.kit = out, lie, Yard(out)
        self.houses = []

    def plan(self, h):
        """Heights before anything is drawn."""
        s = STYLES[h.style]
        n = (s.ground if h.ground else 0)+s.floor*(h.floors-(1 if h.ground else 0))
        h.crown = h.base+n
        h.top = h.crown+MODULES[s.top][1]
        h.stand = h.crown+60
        if h.look is None:
            h.look = dress(Random(h.seed), h.style)
        self.houses.append(h)
        return h

    def build(self):
        for h in self.houses:
            self.raise_(h)

    # ---------------------------------------------------------------------------------------------- walls
    def front(self, a, b, y, height, cols, rows, names, look, push=0.):
        d, n = unit(a, b)
        o = np.asarray(a, float)+np.array([d[1], -d[0]])*push
        grid = []
        for row in range(rows):
            for col in range(cols):
                m = names(row, col)
                grid.append(PLAIN if m is None else INDEX[m])
        self.out.facade(tuple(o), tuple(d), y, n*S/cols, height/rows, cols, rows, grid, look)

    def raise_(self, h):
        r = Random(h.seed)
        s, look = STYLES[h.style], h.look
        ring = [tuple(map(float, q)) for q in h.ring]
        n = len(ring)
        for i in range(n):
            a, b = ring[i], ring[(i+1) % n]
            d, length = unit(a, b)
            if length < .08:
                continue
            mark = h.marks[i]
            if h.ground:                            # down to the lowest ground, whatever the hill does
                low = min(float(self.lie(*a)), float(self.lie(*b)))-120
                if low < h.base-1:
                    self.front(a, b, low, h.base-low, max(1, round(length/2)), 1, lambda *_: None, look)
            if mark == 'p':
                low = max(h.beside.get(i, h.base), h.base)
                if low < h.crown-1:
                    self.front(a, b, low, h.crown-low, max(1, round(length/3)), 1, lambda *_: None, look)
                if low < h.top-1:
                    y = max(low, h.crown)
                    self.front(a, b, y, h.top-y, max(1, round(length/2)), 1, lambda *_: None, look)
                continue
            self.side(h, s, look, a, b, length, mark == 's', r)
        self.roof(h, s, look, ring, r)

    def side(self, h, s, look, a, b, length, street, r):
        units = length*S
        y = h.base
        push = 0.
        if h.ground:
            pool = s.street if street else s.yard
            if street and h.shops and s.shop < 2000:
                pool = [('shop_wood', 2), ('shop_door', 2), ('shop_awning', 1), ('shop_plate_door', .7)] if h.style != 'timber' else [('timber_shop', 1)]
            elif street and not h.shops:
                pool = [p for p in pool if not p[0].startswith(('shop', 'timber_shop'))] or pool
            names, weights = [p[0] for p in pool], [p[1] for p in pool]
            nominal = MODULES[names[0]][0]
            nominal = nominal if nominal < 1700 or units > 1500 else 1400
            c = max(1, round(units/nominal))
            row = [r.choices(names, weights)[0] for _ in range(c)]
            doors = {'terrace': 'house_door', 'georgian': 'house_door', 'cottage': 'house_door', 'semi': 'house_door', 'timber': 'timber_door',
                     'stone_old': 'house_door'}
            if street and h.style in doors and not h.shops:
                k = max(1, round(c/max(1, round(units/3072))))
                other = [m for m in names if m != doors[h.style]] or names
                hand, o = r.randrange(k), r.choice(other)
                row = [doors[h.style] if i % k == hand else o for i in range(c)]
            elif street and c >= 3 and h.style in ('office', 'tower', 'ribbon', 'mansion'):
                gate = {'office': 'grand_door', 'mansion': 'grand_door', 'tower': 'lobby_door', 'ribbon': 'lobby_door'}[h.style]
                rest = [m for m in names if m != gate] or names
                fill = r.choice(rest) if h.style in ('office', 'tower') else None
                row = [gate if i == c//2 else (fill or (m if m != gate else rest[0])) for i, m in enumerate(row)]
            elif not street and units < 1300:
                row = [None]*c
            self.front(a, b, y, s.ground, c, 1, lambda _, i: row[i], look)
            y += s.ground
            if street and h.jetty:
                push = h.jetty
                self.jetty(a, b, y, push, look)
        rows = h.floors-(1 if h.ground else 0)
        if rows:
            pattern = look['mid'] if street or not look['back'] else look['back']
            wide = sum(MODULES[m][0] for m in pattern)/len(pattern)
            c = max(1, round(units/wide))
            if units < 620:
                pattern = [None]
            half = (c-1)/2
            plain = ('house_blank', 'panel_blank')

            def name(row, col):
                k = int(abs(col-half)) if len(pattern) > 2 or c % 2 else col
                m = pattern[k % len(pattern)]
                if m in ('bay', 'timber_oriel') and row and row == rows-1:
                    m = pattern[(k+1) % len(pattern)] if len(pattern) > 1 else m
                return None if m in plain else m
            self.front(a, b, y, s.floor*rows, c, rows, name, look, push)
            y += s.floor*rows
        t = MODULES[s.top]
        self.front(a, b, y, t[1], max(1, round(units/t[0])), 1, lambda *_: s.top, look, push)

    def jetty(self, a, b, y, push, look):
        """The upper floors of old houses lean out over the street."""
        d, n = unit(a, b)
        o = np.array([d[1], -d[0]])*push
        A, B = np.add(a, o), np.add(b, o)
        self.kit.flat([a, b, B, A] if Polygon([a, b, B, A]).exterior.is_ccw else [A, B, b, a], y-2, look['trim'], up=-1, ao=.5)
        for p, q in ((a, A), (b, B)):
            self.kit.side([(p[0], y-10, p[1]), (q[0], y-10, q[1]), (q[0], y+200, q[1]), (p[0], y+200, p[1])], d*(1 if p is b else -1), look['wall'])
        k = max(1, int(n/.5))
        for i in range(k+1):                              # joists
            c = np.add(a, d*n*(i/k if k else 0))+o*.55
            self.kit.bar(c, d, .055, push*.5, y-86, y-3, look['trim'], top=False)

    # ---------------------------------------------------------------------------------------------- roofs
    def roof(self, h, s, look, ring, r):
        kind = h.roof or s.roof
        wall = look['wall']
        clean = [ring[0]]
        marks = [h.marks[0]]
        for q, t in zip(ring[1:], h.marks[1:]):
            if math.dist(q, clean[-1]) > .15:
                clean.append(q)
                marks.append(t)
        four = len(clean) == 4 and marks[0] in 'sy' and marks[2] in 'yp' and Polygon(clean).minimum_rotated_rectangle.area*.62 < Polygon(clean).area
        if kind == 'gable_front' and four:
            return self.gable_front(h, look, clean, r)
        if kind in ('pitched', 'gable_front', 'hip') and four and (kind != 'hip' or 'p' in marks):
            return self.gable(h, look, clean, r)
        if kind in ('pitched', 'gable_front', 'hip'):
            if self.hip(h, look, clean, r):
                return
            kind = 'flat'
        if kind == 'mansard':
            q = inset(clean, .17)
            t = inset(clean, .60)
            if q is not None and t is not None and Polygon(t).area > 4:
                y = h.top-60
                self.kit.flat(clean, h.top-44, 'copper')
                n = len(q)
                for i in range(n):
                    j = (i+1) % n
                    self.kit.slope([(q[i][0], y, q[i][1]), (q[j][0], y, q[j][1]), (t[j][0], y+1250, t[j][1]), (t[i][0], y+1250, t[i][1])], 'slate')
                self.kit.flat(t, y+1250, 'felt')
                for i in range(n):
                    a, b = t[i], t[(i+1) % n]
                    d, l = unit(a, b)
                    self.kit.bar(np.add(a, b)/2, d, l/2, .05, y+1180, y+1310, 'copper')
                h.stand = y+1250
                self.dormers(h, clean, marks, y, r)
                self.stacks(h, clean, marks, y+1000, wall, r)
                return
            kind = 'flat'
        # flat, plant, saw
        q = inset(clean, .1)
        q = q if q is not None else clean
        y = h.crown+30
        h.stand = y
        self.kit.flat(q, y, 'felt')
        q = [tuple(x) for x in q]
        for a, b in zip(q, q[1:]+q[:1]):
            self.kit.wall(a, b, y, h.top-4, wall, [.6, .6, 1, 1], inward=True)
        self.clutter(h, q, y, r, kind == 'plant')

    def tiles(self, h, r):
        if h.style in ('timber', 'cottage', 'semi'):
            return 'tiles' if r.random() < .8 else 'slate'
        return 'slate' if r.random() < .72 else 'tiles'

    def gable(self, h, look, ring, r):
        """The ridge follows the street: front and back slopes, a triangle of wall at either end."""
        f0, f1, b1, b0 = (np.asarray(q, float) for q in ring)
        y = h.top-70
        m0, m1 = (f0+b0)/2, (f1+b1)/2
        half = (np.linalg.norm(b0-f0)+np.linalg.norm(b1-f1))/4*S
        pitch = {'timber': 1.05, 'cottage': .95, 'georgian': .6}.get(h.style, .74)
        rise = half*pitch
        mat = self.tiles(h, r)
        over = .16
        for p, q, m, w in ((f0, f1, m1, m0), (b1, b0, m0, m1)):
            d, _ = unit(p, q)
            o = np.array([d[1], -d[0]])*over
            drop = over*S*pitch
            e0, e1 = p+o-d*.02, q+o+d*.02
            self.kit.slope([(e0[0], y-drop, e0[1]), (e1[0], y-drop, e1[1]), (m[0], y+rise, m[1]), (w[0], y+rise, w[1])], mat)
            self.kit.side([(e0[0], y-drop-30, e0[1]), (e1[0], y-drop-30, e1[1]), (e1[0], y-drop, e1[1]), (e0[0], y-drop, e0[1])], (d[1], -d[0]), 'metal')
        for p, q, m, s in ((f1, b1, m1, 1), (b0, f0, m0, 1)):
            d, _ = unit(p, q)
            self.kit.side([(p[0], y-90, p[1]), (q[0], y-90, q[1]), (q[0], y, q[1]), (m[0], y+rise, m[1]), (p[0], y, p[1])], (d[1], -d[0]), look['wall'])
        d, l = unit(m0, m1)
        self.kit.bar((m0+m1)/2, d, l/2, .05, y+rise-20, y+rise+34, 'tiles')
        h.stand = y+rise*.35
        # Chimneys stand on the walls between houses, one house in eight has lost its own.
        for m, w, t in ((m0, f0, h.seed), (m1, f1, h.seed >> 4)):
            if t % 8 == 0 or (m is m0 and h.marks[-1] == 'p' and h.beside.get(len(h.marks)-1, 0) > h.crown-600):
                continue
            c = m+(w-m)*(.16 if r.random() < .6 else 0)+d*(.17 if m is m0 else -.17)
            self.stack(c, np.array([-d[1], d[0]]), y+rise*.7, y+rise+380+r.random()*330, look['wall'] if look['wall'][0].startswith('brick') else ('brick_stock', NEUTRAL), r,
                       r.choice((2, 3, 4)))
        if r.random() < .3 and h.style != 'terrace':      # a dormer or two
            k = f0+(f1-f0)*r.choice((.3, .5, .7))
            back = (m0+m1)/2-(f0+f1)/2
            self.out.thing('dormer', *self.spot(k+back*.42, y+rise*.42-40), self.out.turn(unit(f0, f1)[0]), .62)
        elif r.random() < .35:
            k = f0+(f1-f0)*r.uniform(.25, .75)
            back = (m0+m1)/2-(f0+f1)/2
            self.out.thing('rooflight', *self.spot(k+back*.5, y+rise*.5+16), self.out.turn(unit(f0, f1)[0]), 1.)

    @staticmethod
    def spot(p, y):
        return p[0]*S, y, p[1]*S

    def gable_front(self, h, look, ring, r):
        """Older houses turn their gable to the street."""
        f0, f1, b1, b0 = (np.asarray(q, float) for q in ring)
        d, w = unit(f0, f1)
        n = np.array([d[1], -d[0]])
        if w > 5.2:
            return self.gable(h, look, ring, r)
        g0, g1 = f0+n*(h.jetty+.12), f1+n*(h.jetty+.12)
        y = h.top-60
        mf, mb = (g0+g1)/2, (b0+b1)/2
        rise = w/2*S*r.uniform(1.0, 1.35)
        mat = self.tiles(h, r)
        o = .1
        for p, q, s in ((g0, b0, -1), (g1, b1, 1)):
            e, k = p+d*s*o, q+d*s*o
            drop = o*S*rise/(w/2*S)
            self.kit.slope([(e[0], y-drop, e[1]), (k[0], y-drop, k[1]), (mb[0], y+rise, mb[1]), (mf[0], y+rise, mf[1])], mat)
        q0, q1, m = f0+n*h.jetty, f1+n*h.jetty, (f0+f1)/2+n*h.jetty
        self.kit.side([(q0[0], y-60, q0[1]), (q1[0], y-60, q1[1]), (m[0], y+rise-60, m[1])], n, look['wall'])
        self.kit.side([(b1[0], y-60, b1[1]), (b0[0], y-60, b0[1]), (mb[0], y+rise, mb[1])], -n, look['wall'])
        # Bargeboards, a post and a tie: the oak shows in the gable too.
        for a in (g0, g1):
            c0, c1 = np.array([a[0], y, a[1]]), np.array([mf[0], y+rise, mf[1]])
            lo = np.array([0, -120, 0])
            self.kit.side([tuple(c0+lo), tuple(c0), tuple(c1), tuple(c1+lo)], n, look['trim'])
        out = n*.03
        for t0, t1, y0, y1 in ((-.045, .045, 0, rise*.92), (-.33, -.25, 0, rise*.38), (.25, .33, 0, rise*.38)):
            p, q = m+d*w*t0+out, m+d*w*t1+out
            self.kit.side([(p[0], y-40+y0, p[1]), (q[0], y-40+y0, q[1]), (q[0], y-40+y1, q[1]), (p[0], y-40+y1, p[1])], n, look['trim'])
        for level in (.0, .42):
            k = 1-level
            p, q = m-d*w*.48*k+out, m+d*w*.48*k+out
            self.kit.side([(p[0], y-60+rise*level, p[1]), (q[0], y-60+rise*level, q[1]), (q[0], y+30+rise*level, q[1]), (p[0], y+30+rise*level, p[1])], n, look['trim'])
        h.stand = y+rise*.3
        if r.random() < .6:
            c = mb+(mf-mb)*r.uniform(.25, .6)+d*r.choice((-1, 1))*.18
            self.stack(c, d, y+rise*.55, y+rise+300+r.random()*380, ('brick_red', NEUTRAL), r, r.choice((1, 2)))

    def hip(self, h, look, ring, r):
        """Any shape: slopes from every edge up to a small flat."""
        p = Polygon(ring)
        fat = 0.
        best = None
        for d in np.arange(.3, 9, .3):
            q = inset(ring, d)
            if q is None:
                break
            best, fat = q, d
        if best is None:
            return False
        pitch = .95 if h.style in ('timber', 'cottage') else .72
        y = h.top-70
        mat = self.tiles(h, r)
        lo = inset(ring, -.14)
        lo = lo if lo is not None else np.asarray(ring)
        n = len(ring)
        rise = fat*S*pitch
        for i in range(n):
            j = (i+1) % n
            self.kit.slope([(lo[i][0], y-100, lo[i][1]), (lo[j][0], y-100, lo[j][1]), (best[j][0], y+rise, best[j][1]), (best[i][0], y+rise, best[i][1])], mat)
        self.kit.flat(best, y+rise, 'copper')
        h.stand = y+rise*.3
        if p.area > 14 and r.random() < .8:
            c = np.asarray(best).mean(0)
            d, _ = unit(ring[0], ring[1])
            self.stack(c, d, y+rise*.8, y+rise+420, ('brick_stock', NEUTRAL) if not look['wall'][0].startswith('brick') else look['wall'], r, 4)
        return True

    def stack(self, c, along, y0, y1, mat, r, pots):
        half = .11*pots+.05
        self.kit.bar(c, along, half, .15, y0, y1, mat)
        self.kit.bar(c, along, half+.03, .18, y1, y1+56, ('brick_blue', NEUTRAL))
        for i in range(pots):
            p = np.asarray(c)+np.asarray(along)*(i-(pots-1)/2)*.2
            self.out.thing('chimney_pot', *self.spot(p, y1+56), r.random()*360, .8+.4*r.random())

    def stacks(self, h, ring, marks, y, wall, r):
        mat = wall if wall[0].startswith('brick') else ('brick_stock', NEUTRAL)
        n = len(ring)
        for i in range(n):
            if marks[i] == 'p' and r.random() < .7:
                a, b = np.asarray(ring[i]), np.asarray(ring[(i+1) % n])
                d, l = unit(a, b)
                q = a+d*l*r.uniform(.35, .65)+np.array([-d[1], d[0]])*.3
                self.stack(q, d, y-900, y+500+r.random()*250, mat, r, 4)

    def dormers(self, h, ring, marks, y, r):
        n = len(ring)
        for i in range(n):
            if marks[i] == 'p':
                continue
            a, b = np.asarray(ring[i]), np.asarray(ring[(i+1) % n])
            d, l = unit(a, b)
            k = int((l-.7)/1.55)
            for j in range(k):
                q = a+d*l*(j+.5)/k+np.array([-d[1], d[0]])*.19
                self.out.thing('dormer', *self.spot(q, y), self.out.turn(d), 1.)

    def clutter(self, h, ring, y, r, plant):
        p = Polygon(ring).buffer(-.8)
        if p.is_empty or p.area < 2:
            return
        a, b, c, d = p.bounds
        turn = self.out.turn(unit(ring[0], ring[1])[0])
        k = 0
        from shapely.geometry import Point
        for _ in range(int(p.area/14)+1):
            for _ in range(8):
                q = (r.uniform(a, c), r.uniform(b, d))
                if p.contains(Point(q)):
                    name = r.choices(['ac_unit', 'vent', 'skylight', 'water_tank', 'aerial', 'duct'], [5, 4, 2, .7, 3, 1.4])[0]
                    self.out.thing(name, *self.spot(q, y+4), turn+90*r.randrange(4), 1.)
                    k += 1
                    break
        if plant and p.area > 18:
            q = np.array(p.centroid.coords[0])
            e, _ = unit(ring[0], ring[1])
            w = min(3., math.sqrt(p.area)*.24)
            self.kit.bar(q, e, w, w*.7, y, y+1150, ('panel', NEUTRAL))
            self.kit.bar(q, e, w+.06, w*.7+.06, y+1150, y+1230, ('felt', NEUTRAL))
            if h.floors > 14:
                self.out.thing('mast', *self.spot(q, y+1230), turn, 1.+.6*r.random())
