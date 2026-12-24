"""Volumes become buildings: which modules stand in which cell, what the roof is, what Lara can stand on.

Every volume is a rectangle of whole blocks from a base to a top. All volumes go into a height raster first; a side is
then dressed only where its neighbour is lower, so party walls, set-backs and corners need no special cases.
"""
from dataclasses import dataclass, field
from random import Random

import numpy as np

import plan as P
from facade import MODULES, NAMES
from mesh import MAT

S = 1024.
PLAIN = 0xFFFF
INDEX = {n: i for i, n in enumerate(NAMES)}


def rgb(*c):
    return c[0] | c[1] << 8 | c[2] << 16 | 255 << 24


WHITE = rgb(236, 232, 222)
STONES = [rgb(255, 250, 238), rgb(244, 236, 218), rgb(232, 226, 214), rgb(250, 240, 224)]
PAINTS = [rgb(24, 44, 36), rgb(96, 20, 24), rgb(20, 32, 62), rgb(18, 18, 20), rgb(58, 74, 52), rgb(120, 84, 30), rgb(70, 26, 58),
          rgb(32, 74, 84), rgb(150, 142, 120), rgb(108, 46, 24)]
STUCCO = [rgb(244, 238, 222), rgb(238, 226, 200), rgb(222, 226, 226), rgb(240, 214, 190), rgb(214, 224, 210), rgb(236, 206, 206)]
PANELS = [rgb(70, 110, 130), rgb(150, 110, 60), rgb(90, 120, 84), rgb(160, 70, 54), rgb(200, 190, 160), rgb(70, 76, 96)]
GLASS = [rgb(40, 62, 74), rgb(34, 48, 66), rgb(70, 74, 72), rgb(28, 40, 42), rgb(88, 74, 52)]
NEUTRAL = rgb(255, 255, 255)


@dataclass
class Style:
    walls: list                      # (material, tint)
    trims: list
    paints: list
    floor: float
    ground: float
    cell: float
    street: list                     # modules of the street floor (name, weight)
    yard: list
    mid: list                        # patterns of upper windows: each a list of names repeated along the front
    back: list
    top: str
    roof: str
    shop: float = 2048.
    frame: list = field(default_factory=lambda: [WHITE])
    side: str = 'house_blank'


BRICK = [('brick_red', NEUTRAL), ('brick_stock', NEUTRAL), ('brick_dark', NEUTRAL)]
STYLES = {
    'terrace': Style([('brick_stock', NEUTRAL), ('brick_red', NEUTRAL), ('brick_dark', NEUTRAL)], [('stucco', WHITE), ('sandstone', STONES[1])],
                     PAINTS, 1280, 1536, 1536, [('house_door', 1), ('house_ground', 1.4)], [('house_ground', 2), ('house_door', .6)],
                     [['sash_2', 'sash_1'], ['sash_6'], ['sash_arch', 'sash_1']], [['sash_1', 'house_pipe']], 'gutter', 'pitched', 1536),
    'georgian': Style([('stucco', STUCCO[0]), ('brick_stock', NEUTRAL), ('stucco', STUCCO[1])], [('stucco', WHITE)], PAINTS, 1408, 1664, 1280,
                      [('house_door', 1), ('house_ground_arch', 2)], [('house_ground', 1)],
                      [['sash_6'], ['sash_6', 'sash_6', 'sash_arch']], [['sash_1', 'house_pipe']], 'cornice', 'mansard', 1280),
    'highstreet': Style(BRICK+[('stucco', c) for c in STUCCO], [('stucco', WHITE), ('sandstone', STONES[0]), ('limestone', NEUTRAL)], PAINTS,
                        1408, 1792, 1280, [('shop_wood', 2), ('shop_door', 2), ('shop_awning', 1.3), ('shop_plate_door', 1)],
                        [('service', 2), ('garage', 1)], [['sash_2'], ['sash_arch'], ['sash_6'], ['sash_2', 'bay', 'sash_2']],
                        [['sash_1', 'house_pipe', 'sash_1']], 'gutter', 'pitched'),
    'mansion': Style([('brick_red', NEUTRAL), ('brick_red', NEUTRAL), ('brick_dark', NEUTRAL)], [('sandstone', STONES[1]), ('limestone', NEUTRAL)],
                     PAINTS, 1536, 1792, 1024, [('shop_wood', 1.6), ('shop_door', 1.6), ('shop_awning', 1), ('grand_door', .35)],
                     [('service', 2), ('garage', .7)],
                     [['brick_wedge', 'brick_wedge', 'stone_hood'], ['stone_hood'], ['brick_pair', 'brick_wedge'], ['stone_arch', 'brick_wedge', 'brick_wedge']],
                     [['brick_wedge', 'stone_blank']], 'cornice', 'mansard'),
    'office': Style([('limestone', NEUTRAL), ('limestone', STONES[1]), ('sandstone', STONES[0]), ('granite', rgb(200, 200, 205))],
                    [('limestone', NEUTRAL)], PAINTS, 1536, 2304, 1024, [('arcade', 1.2), ('lobby', 1), ('grand_door', .5)],
                    [('service', 2), ('garage', 1)],
                    [['stone_pediment', 'stone_plain', 'stone_plain'], ['stone_hood', 'stone_plain'], ['stone_arch'], ['stone_plain']],
                    [['stone_plain', 'stone_blank']], 'balustrade', 'flat', frame=[rgb(60, 62, 58), WHITE]),
    'deco': Style([('faience', NEUTRAL), ('faience', rgb(238, 226, 196)), ('stucco', STUCCO[0]), ('faience', rgb(190, 214, 206))],
                  [('faience', NEUTRAL), ('metal', rgb(190, 160, 90))], PAINTS, 1536, 2048, 1024,
                  [('shop_plate_door', 1.5), ('shop_plate', 1.5), ('lobby_door', .4)], [('service', 1), ('garage', 1)],
                  [['deco'], ['deco', 'deco', 'deco_strip'], ['deco_strip']], [['deco_strip', 'stone_blank']], 'deco_top', 'flat'),
    'mill': Style([('brick_dark', NEUTRAL), ('brick_red', NEUTRAL), ('brick_stock', NEUTRAL)], [('brick_blue', NEUTRAL), ('sandstone', STONES[2])],
                  PAINTS[:4], 1536, 1792, 1280, [('garage', 1.4), ('mill_door', 1), ('shop_plate_door', .3)], [('garage', 1), ('service', 2)],
                  [['mill'], ['mill', 'mill', 'mill_door']], [['mill', 'mill_blank']], 'coping', 'flat', frame=[rgb(50, 58, 56)]),
    'slab': Style([('concrete', NEUTRAL), ('panel', NEUTRAL), ('panel', rgb(226, 218, 204))], [('concrete', NEUTRAL)], PANELS, 1280, 1536, 1536,
                  [('service', 1), ('lobby_door', .5), ('garage', .8)], [('garage', 1), ('service', 1)],
                  [['panel', 'panel_balcony'], ['panel'], ['panel_balcony', 'panel_small']], [['panel', 'panel_small']], 'coping', 'plant'),
    'ribbon': Style([('concrete', NEUTRAL), ('sandstone', STONES[2]), ('brick_red', NEUTRAL)], [('concrete', NEUTRAL)], PANELS, 1536, 2304, 1536,
                    [('lobby', 1.5), ('lobby_door', .6), ('shop_plate', 1)], [('garage', 1), ('service', 1)], [['ribbon']], [['ribbon']], 'capping', 'plant'),
    'tower': Style([('alu', NEUTRAL)], [('granite', rgb(120, 122, 128)), ('granite', rgb(200, 196, 188))], GLASS, 1536, 2304, 1024,
                   [('lobby', 2), ('lobby_door', 1)], [('lobby', 1), ('garage', .6)], [['glass_a'], ['glass_b'], ['glass_fin'], ['glass_dark']],
                   [], 'capping', 'plant'),
    'shed': Style([('corrugated', rgb(170, 180, 180)), ('corrugated', rgb(110, 140, 160)), ('corrugated', rgb(170, 120, 90)), ('brick_dark', NEUTRAL)],
                  [('concrete', NEUTRAL)], PANELS, 1536, 2304, 2048, [('garage', 1.5), ('service', 1.5)], [('service', 1), ('garage', .5)],
                  [['mill_blank']], [['mill_blank']], 'coping', 'saw'),
}


@dataclass
class Volume:
    u0: int
    v0: int
    u1: int
    v1: int
    style: str
    floors: int
    base: float = 0.                 # where it stands, in units above the street
    seed: int = 0
    lots: float = 0.                 # a front this wide is one house (0: the volume is one)
    roof: str = ''
    ground: bool = True
    wall: tuple = None
    top: float = 0.                  # filled in: wall head
    slab: float = 0.                 # filled in: what one stands on
    name: str = ''


def measure(v):
    s = STYLES[v.style]
    h = (s.ground if v.ground else 0)+s.floor*(v.floors-(1 if v.ground else 0))
    v.top = v.base+h+MODULES[s.top][1]
    roof = v.roof or s.roof
    v.slab = np.floor((v.base+h+(60 if roof == 'flat' else 0))/256)*256
    return v


class Dresser:
    """Turns measured volumes into fronts, roofs and things on them."""

    def __init__(self, kind, out):
        self.kind, self.out = kind, out
        self.head = np.zeros((P.SIZE, P.SIZE), np.float32)       # wall heads for party walls
        self.stand = np.zeros((P.SIZE, P.SIZE), np.float32)      # what one stands on
        self.volumes = []

    def add(self, v):
        measure(v)
        self.volumes.append(v)
        s = (slice(v.u0, v.u1), slice(v.v0, v.v1))
        self.head[s] = np.maximum(self.head[s], v.top)
        self.stand[s] = np.maximum(self.stand[s], v.slab)
        return v

    def dress(self):
        for v in self.volumes:
            self._volume(v)

    def _street(self, u, v):
        if not (0 <= u < P.SIZE and 0 <= v < P.SIZE):
            return False
        return self.kind[u, v] in (P.WALK, P.ROAD, P.PLAZA, P.QUAY)

    def _volume(self, v):
        r = Random(v.seed*7919+v.u0*31+v.v0)
        s = STYLES[v.style]
        wall = v.wall or r.choice(s.walls)
        look = dict(wall=wall, trim=r.choice(s.trims), paint=r.choice(s.paints), frame=r.choice(s.frame), mid=r.choice(s.mid),
                    back=r.choice(s.back) if s.back else None, seed=r.getrandbits(24))
        # Outward normal, first block of the side, direction of growth, the row of cells it looks onto.
        w, d = v.u1-v.u0, v.v1-v.v0
        sides = [('s', (v.u0, v.v0), (1, 0), w, lambda i: (v.u0+i, v.v0-1)),
                 ('n', (v.u1, v.v1), (-1, 0), w, lambda i: (v.u1-1-i, v.v1)),
                 ('e', (v.u1, v.v0), (0, 1), d, lambda i: (v.u1, v.v0+i)),
                 ('w', (v.u0, v.v1), (0, -1), d, lambda i: (v.u0-1, v.v1-1-i))]
        for name, start, along, n, beyond in sides:
            low = []
            for i in range(n):
                a, b = beyond(i)
                out = not (0 <= a < P.SIZE and 0 <= b < P.SIZE)
                low.append((0. if out else float(self.head[a, b]), not out and self._street(a, b)))
            i = 0
            while i < n:
                j = i
                while j < n and low[j] == low[i]:
                    j += 1
                h, street = low[i]
                if h < v.top-1:
                    o = (start[0]+along[0]*i, start[1]+along[1]*i)
                    self._side(v, s, look, o, along, j-i, max(h, v.base) if h > v.base+1 else v.base, h > v.base+1, street, r)
                i = j
        self._roof(v, s, look, r)

    def _front(self, o, along, y, length, height, cols, rows, names, look, flat=False):
        grid = []
        for row in range(rows):
            for col in range(cols):
                n = names(row, col)
                grid.append(PLAIN if n is None else INDEX[n])
        self.out.facade(o, along, y, length*S/cols, height/rows, cols, rows, grid, look)

    def _side(self, v, s, look, o, along, n, low, party, street, r):
        top_h = MODULES[s.top][1]
        crown = v.top-top_h
        if party:                                    # above a neighbour's roof: bare wall, coping
            if crown > low:
                self._front(o, along, low, n, crown-low, max(1, n//2), max(1, round((crown-low)/s.floor)), lambda a, b: None, look)
            y = max(crown, low)
            self._front(o, along, y, n, v.top-y, n, 1, lambda a, b: s.top if y == crown else None, look)
            return
        y = v.base
        length = n*S
        if v.ground:
            cw = s.shop if street or s.ground < 1600 else 2048.
            c = max(1, round(length/cw))
            pool = s.street if street else s.yard
            names, weights = [a for a, _ in pool], [b for _, b in pool]
            row = [r.choices(names, weights)[0] for _ in range(c)]
            if street and v.style in ('terrace', 'georgian'):    # one door a house
                k = max(1, round(v.lots*S/cw)) if v.lots else c
                hand = r.randrange(k)
                row = ['house_door' if i % k == hand else (pool[1][0] if v.style == 'georgian' else 'house_ground') for i in range(c)]
            elif street and v.style in ('office', 'tower', 'ribbon', 'mansion') and c >= 3:
                gate = {'office': 'grand_door', 'mansion': 'grand_door', 'tower': 'lobby_door', 'ribbon': 'lobby_door'}[v.style]
                fill = r.choice([a for a in names if a != gate]) if v.style in ('office', 'tower') else None
                row = [gate if i == c//2 else (fill or (a if a != gate else names[0])) for i, a in enumerate(row)]
            self._front(o, along, y, n, s.ground, c, 1, lambda a, b: row[b], look)
            y += s.ground
        rows = v.floors-(1 if v.ground else 0)
        if rows:
            pattern = look['mid'] if street or not look['back'] else look['back']
            wide = MODULES[pattern[0]][0]
            c = max(1, round(length/(sum(MODULES[a][0] for a in pattern)/len(pattern) if len(pattern) > 1 else max(wide, s.cell*.8))))
            half = (c-1)/2

            def name(row, col):
                k = int(abs(col-half)) if len(pattern) > 2 else col
                a = pattern[k % len(pattern)]
                if a == 'bay' and row == rows-1:
                    a = pattern[0]
                return None if a in ('house_blank', 'panel_blank') else a
            self._front(o, along, y, n, s.floor*rows, c, rows, name, look)
            y += s.floor*rows
        self._front(o, along, y, n, top_h, max(1, round(length/MODULES[s.top][0])), 1, lambda a, b: s.top, look)

    # ------------------------------------------------------------------------------------------------ roofs
    def _roof(self, v, s, look, r):
        if self.head[v.u0:v.u1, v.v0:v.v1].min() > v.top+1:
            return
        kind = v.roof or s.roof
        out, m = self.out, self.out.solid((v.u0+v.u1)/2, (v.v0+v.v1)/2)
        x0, z0, x1, z1 = v.u0*S, v.v0*S, v.u1*S, v.v1*S
        crown = v.top-MODULES[s.top][1]
        wall = look['wall']
        if kind in ('flat', 'plant', 'saw'):
            t, y = 100., v.slab+(4 if kind != 'saw' else 0)
            m.level(x0+t, z0+t, x1-t, z1-t, y, 'felt' if kind != 'saw' else 'corrugated')
            if kind != 'saw':
                m.inside(x0+t, z0+t, x1-t, z1-t, y, v.top-6, wall)
        if kind == 'plant':
            self._plant(v, m, r)
        elif kind == 'flat':
            self._clutter(v, r)
        elif kind == 'saw':
            long = (v.u1-v.u0) >= (v.v1-v.v0)
            n = max(1, round(((v.u1-v.u0) if long else (v.v1-v.v0))/5))
            for i in range(n):
                a, b = (x0+(x1-x0)*i/n, x0+(x1-x0)*(i+1)/n) if long else (z0+(z1-z0)*i/n, z0+(z1-z0)*(i+1)/n)
                m.tooth(a, b, (z0, z1) if long else (x0, x1), long, crown+40, 900., 'slate', 'glass', wall)
        elif kind == 'pitched':
            along_u = self._ridge_runs_u(v)
            m.gable(x0, z0, x1, z1, crown+80, along_u, .62 if v.style == 'terrace' else .7, 'slate' if r.random() < .75 else 'tiles', wall, 150.)
            self._stacks(v, m, r, along_u, crown, wall)
        elif kind == 'mansard':
            t = 170.
            m.level(x0+t, z0+t, x1-t, z1-t, v.top-40, 'copper')
            m.mansard(x0+t, z0+t, x1-t, z1-t, v.top-60, 1250., 420., 'slate', 'copper')
            self._dormers(v, r, v.top-60, t)
            self._stacks(v, m, r, (v.u1-v.u0) >= (v.v1-v.v0), v.top+900, wall)

    def _ridge_runs_u(self, v):
        """The ridge follows the street the house looks at."""
        us = sum(self._street(u, v.v0-1)+self._street(u, v.v1) for u in range(v.u0, v.u1))/(v.u1-v.u0)
        vs = sum(self._street(v.u0-1, w)+self._street(v.u1, w) for w in range(v.v0, v.v1))/(v.v1-v.v0)
        return us >= vs

    def _stacks(self, v, m, r, along_u, crown, wall):
        """Chimneys on the party walls, a row of pots on each."""
        w, d = (v.u1-v.u0)*S, (v.v1-v.v0)*S
        run, deep = (w, d) if along_u else (d, w)
        step = (v.lots or max(3., run/S/2))*S
        n = int(run/step+.01)
        for i in range(n+1):
            a = min(max(i*step, 130.), run-130.)
            if n and i and r.random() < .12:
                continue
            for q in ((.32, .68) if deep > 9*S else (.42,)):
                h = 760.+r.random()*220
                x, z = (v.u0*S+a, v.v0*S+deep*q) if along_u else (v.u0*S+deep*q, v.v0*S+a)
                hx, hz = (130., 330.) if along_u else (330., 130.)
                rise = deep*min(q, 1-q)*.62*(1 if not v.style == 'mansion' else 0)
                y = crown+rise
                m.block(x-hx, y-300, z-hz, x+hx, y+h, z+hz, wall)
                m.block(x-hx-26, y+h, z-hz-26, x+hx+26, y+h+60, z+hz+26, ('brick_blue', NEUTRAL))
                for j in range(4):
                    t = -240+160*j
                    self.out.thing('chimney_pot', x+(0 if along_u else t), y+h+60, z+(t if along_u else 0), r.random()*360, .9+.3*r.random())

    def _dormers(self, v, r, y, inset):
        for name, start, along, n in (('s', (v.u0, v.v0), (1, 0), v.u1-v.u0), ('n', (v.u1, v.v1), (-1, 0), v.u1-v.u0),
                                      ('e', (v.u1, v.v0), (0, 1), v.v1-v.v0), ('w', (v.u0, v.v1), (0, -1), v.v1-v.v0)):
            normal = (along[1], -along[0])
            step = 2 if v.style == 'mansion' else 1.5
            for i in range(int(n/step)):
                t = (i+.5)*step
                a, b = start[0]+along[0]*t, start[1]+along[1]*t
                pu, pv = int(a+normal[0]*.6), int(b+normal[1]*.6)
                if 0 <= pu < P.SIZE and 0 <= pv < P.SIZE and self.head[pu, pv] > y-600:
                    continue
                self.out.thing('dormer', a*S-normal[0]*inset, y, b*S-normal[1]*inset, self.out.turn(along), 1.)

    def _plant(self, v, m, r):
        w, d = v.u1-v.u0, v.v1-v.v0
        if w >= 5 and d >= 5:                        # the lift house
            u, z = v.u0+w*(.3+.2*r.random()), v.v0+d*(.35+.2*r.random())
            a, b = min(w*.22, 3.), min(d*.2, 2.4)
            m.block((u-a)*S, v.slab, (z-b)*S, (u+a)*S, v.slab+1100, (z+b)*S, ('panel', NEUTRAL))
            m.block((u-a)*S-40, v.slab+1100, (z-b)*S-40, (u+a)*S+40, v.slab+1180, (z+b)*S+40, ('felt', NEUTRAL))
            if v.floors > 14:
                self.out.thing('mast', u*S, v.slab+1180, z*S, 0, 1.+.6*r.random())
        self._clutter(v, r)

    def _clutter(self, v, r):
        w, d = v.u1-v.u0, v.v1-v.v0
        for _ in range(int(w*d/22)):
            u, z = v.u0+.9+(w-1.8)*r.random(), v.v0+.9+(d-1.8)*r.random()
            name = r.choices(['ac_unit', 'vent', 'skylight', 'water_tank', 'aerial', 'duct'], [5, 4, 2, .7, 3, 1.4])[0]
            self.out.thing(name, u*S, v.slab+4, z*S, 90*r.randrange(4), 1.)
