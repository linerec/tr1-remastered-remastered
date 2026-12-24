"""Kingsmere: the plan of the city north of the ridge. One unit is a block (1024 level units, about 2.4 m).

The city has its own coordinates: u runs east from level x -180, v runs north from level z 488. Streets are lines of
whole blocks, because Lara climbs and grabs along the level's grid. Everything else (kerbs, quays, lamps, trees) is
free. plan() is a pure function of the seed: the ground, the buildings, the traffic and the map all read it.
"""
from dataclasses import dataclass, field
from random import Random

import numpy as np

SIZE = 512
U0, V0 = -180, 488                    # level blocks of the city's corner
ROAD, WALK, LOT, WATER, GRASS, PLAZA, QUAY, RAIL = 1, 2, 3, 4, 5, 6, 7, 8
KINDS = {ROAD: 'road', WALK: 'pavement', LOT: 'lot', WATER: 'water', GRASS: 'grass', PLAZA: 'plaza', QUAY: 'quay',
         RAIL: 'rail'}


@dataclass
class Road:
    name: str
    axis: int            # 0: runs north (constant u), 1: runs east (constant v)
    at: int              # first block of the corridor
    a: int               # from
    b: int               # to
    lanes: int           # driving lanes in all
    walk: int = 2        # pavement blocks on either side

    @property
    def deck(self):
        return {2: 4, 4: 6, 6: 8, 1: 3}[self.lanes]

    @property
    def width(self):
        return self.deck+2*self.walk

    @property
    def mid(self):
        return self.at+self.width/2


@dataclass
class Block:
    u0: int
    v0: int
    u1: int
    v1: int
    district: str
    use: str = 'built'
    name: str = ''


@dataclass
class Plan:
    roads: list = field(default_factory=list)
    blocks: list = field(default_factory=list)
    kind: np.ndarray = None      # [u, v]
    bridges: list = field(default_factory=list)


# name, first block, from, to, lanes
NORTH = [
    ('West Ring', 18, 26, 494, 4), ('Tanner Street', 62, 26, 494, 2), ('Alder Street', 104, 26, 494, 2),
    ('Foundry Road', 148, 26, 494, 4), ('Kingsway', 199, 0, 494, 6), ('Priory Street', 250, 26, 494, 2),
    ('Mercer Street', 290, 26, 494, 2), ('Harbour Road', 330, 26, 494, 4), ('Quayside', 374, 300, 494, 2),
    ('Commercial Road', 414, 300, 494, 4), ('Dock Street', 458, 300, 494, 2),
]
EAST = [
    ('South Circular', 26, 18, 340, 4), ('Chapel Street', 70, 18, 340, 2), ('Union Street', 110, 18, 340, 2),
    ('Wharf Lane', 150, 18, 340, 2), ('South Embankment', 186, 18, 340, 4), ('North Embankment', 244, 18, 340, 4),
    ('Exchange Street', 288, 18, 466, 2), ('Theatre Street', 328, 18, 466, 2), ('High Street', 366, 18, 466, 4),
    ('Station Road', 410, 18, 466, 2), ('Mill Street', 450, 18, 466, 2), ('North Circular', 484, 18, 466, 4),
]
BRIDGES = ('Foundry Road', 'Kingsway', 'Mercer Street', 'Harbour Road', 'West Ring', 'Alder Street')
RIVER = 220                          # the middle of the Mere, before it bends


def river(u):
    """South and north bank at a distance from the west edge."""
    mid = RIVER+5.*np.sin(np.asarray(u, float)/47.)
    half = 13.+2.5*np.sin(np.asarray(u, float)/31.+1.3)
    return mid-half, mid+half


def shore(v):
    """The first block of open sea, by v. South: the old cliffs' line. Then the harbour basin and the docks."""
    v = np.asarray(v, float)
    south = 338.+7.*np.sin(v/23.)
    basin = 352.
    docks = 486.
    s = np.where(v < 176, south, np.where(v < 296, basin, docks))
    return s


def district(u, v):
    """Which hand drew this corner of the map."""
    if v < 186:
        if u < 104:
            return 'estate'          # council towers and maisonettes
        if u >= 250:
            return 'wharf'           # brick warehouses down to the sea front
        return 'terrace'             # Victorian streets
    if v < 244:
        return 'river'
    if v >= 450:
        return 'works' if u < 199 else 'yard'
    if u >= 330:
        return 'docklands' if u < 414 else 'port'
    if u < 104:
        return 'georgian' if v < 366 else 'works'
    if v >= 410:
        return 'station' if u < 250 else 'mansions'
    if u >= 199 and v < 328:
        return 'city'                # banks and offices round the exchange
    if v < 328:
        return 'mansions'
    return 'theatre' if u >= 199 else 'mansions'


USES = {  # (first block of the west road's corridor, of the south road's corridor): use, name
    (199, 288): ('square', 'Exchange Square'), (104, 328): ('park', "Queen's Park"), (62, 328): ('park', "Queen's Park"),
    (148, 410): ('terminus', 'Kingsmere Central'), (290, 328): ('cinema', 'The Regal'), (62, 288): ('garden', 'Bedford Gardens'),
    (250, 244): ('townhall', 'City Hall'), (104, 288): ('cathedral', "St Aldhelm's"), (148, 70): ('green', 'Union Green'),
    (62, 110): ('towers', 'Alder Estate'), (18, 70): ('towers', 'Ring Estate'), (290, 110): ('market', 'Wharf Market'),
    (18, 450): ('power', 'Mill Street Power Station'), (62, 450): ('gas', 'Gasworks'), (290, 26): ('fair', 'Pleasure Gardens'),
}


def build(seed=7):
    p = Plan()
    k = np.zeros((SIZE, SIZE), np.uint8)
    uu, vv = np.meshgrid(np.arange(SIZE), np.arange(SIZE), indexing='ij')
    lo, hi = river(uu)
    sea = uu >= shore(vv)
    water = sea | ((vv >= lo) & (vv < hi) & (uu >= 0))
    k[water] = WATER
    p.roads = [Road(n, 0, at, a, b, l) for n, at, a, b, l in NORTH]+[Road(n, 1, at, a, b, l) for n, at, a, b, l in EAST]

    def span(r, x, y):
        return (slice(x, y), slice(r.a, r.b)) if r.axis == 0 else (slice(r.a, r.b), slice(x, y))
    for what in (WALK, ROAD):        # crossings: the road deck wins
        for r in p.roads:
            i, j = (r.at, r.at+r.width) if what == WALK else (r.at+r.walk, r.at+r.walk+r.deck)
            s = span(r, i, j)
            part, over = k[s], water[s]
            if r.name in BRIDGES and r.axis == 0:
                part[...] = what
                if what == ROAD:
                    at = np.flatnonzero(over.any(0))
                    p.bridges.append((r, int(at[0])+r.a, int(at[-1])+1+r.a))
            else:
                part[~over] = what

    # Land beside the river between the embankment roads: walks with trees.
    bank = (vv >= 186) & (vv < 254) & (k == 0) & (uu < 352)
    k[bank] = QUAY
    # City blocks: the cells between neighbouring roads.
    norths = sorted((r for r in p.roads if r.axis == 0), key=lambda r: r.at)
    easts = sorted((r for r in p.roads if r.axis == 1), key=lambda r: r.at)
    for i, west in enumerate(norths):
        for j, south in enumerate(easts):
            u0, v0 = west.at+west.width, south.at+south.width
            if not (west.a <= v0 < west.b and south.a <= u0 < south.b):
                continue
            east = next((r for r in norths[i+1:] if r.a <= v0 < r.b), None)
            north = next((r for r in easts[j+1:] if r.a <= u0 < r.b), None)
            u1 = east.at if east else int(min(shore(v0), shore(v0+30), 478))-6
            v1 = north.at if north else SIZE-8
            if south.name == 'South Embankment' or u1-u0 < 12 or v1-v0 < 10:
                continue
            use, name = USES.get((west.at, south.at), ('built', ''))
            b = Block(u0, v0, u1, v1, district((u0+u1)/2, (v0+v1)/2), use, name)
            part = k[u0:u1, v0:v1]
            free = part != WATER
            part[free] = {'park': GRASS, 'green': GRASS, 'garden': GRASS, 'square': PLAZA}.get(use, LOT)
            p.blocks.append(b)
    # Rough land up to the edges, a promenade along the water.
    k[k == 0] = GRASS
    near = np.zeros_like(water)
    for d in range(1, 5):
        near[:-d] |= water[d:]
        near[d:] |= water[:-d]
        near[:, :-d] |= water[:, d:]
        near[:, d:] |= water[:, :-d]
    k[near & (k == GRASS) & (vv > 30) & (uu > 300)] = QUAY
    p.kind = k
    return p


COLOURS = {ROAD: (70, 70, 76), WALK: (150, 146, 138), LOT: (190, 120, 90), WATER: (60, 100, 140), GRASS: (96, 140, 70),
           PLAZA: (205, 195, 170), QUAY: (170, 160, 120), RAIL: (90, 70, 60)}
if __name__ == '__main__':
    import sys
    from PIL import Image, ImageDraw
    q = build()
    im = np.zeros((SIZE, SIZE, 3), np.uint8)
    for a, c in COLOURS.items():
        im[q.kind.T == a] = c
    pic = Image.fromarray(im[::-1]).resize((1536, 1536), 0)
    d = ImageDraw.Draw(pic)
    for b in q.blocks:
        d.text((3*b.u0+6, 1536-3*b.v1+6), b.name or b.district, fill=(0, 0, 0))
    pic.save(sys.argv[1])
    print(len(q.blocks), 'blocks', len(q.bridges), 'bridges', {KINDS[a]: int((q.kind == a).sum()) for a in COLOURS})
