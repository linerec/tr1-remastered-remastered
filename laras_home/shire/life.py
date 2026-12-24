"""What lives, smokes and shines in the country, written behind the heights of GYM.LND (src/country_life.h reads it):
herds and their fields, rooks, gulls, chimneys, cat's eyes, the lighthouse, the tractor's work, footpaths and who walks
them, the pictures of the seasons, and the models and movements of the animals."""
import json
import struct
from pathlib import Path

import numpy as np
from shapely.geometry import LineString, Point, Polygon

import beasts
import paint
import plan

HERD, ROOKS, GULLS, SMOKE, EYE, BEAM, HALO, TRACTOR, WALK, SITS = range(10)
PLACE = np.dtype([('kind', '<u2'), ('flags', '<u2'), ('seed', '<u4'), ('x', '<f4'), ('up', '<f4'), ('z', '<f4'), ('yaw', '<f4'), ('a', '<f4'), ('b', '<f4'), ('c', '<f4'), ('d', '<f4'),
                  ('line', '<i4'), ('n', '<i4')])
DAY = lambda m, d: [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334][m-1]+d-1

# Where a picture changes its looks: {picture: [(from this day of the year, file)]}; the files are made by paint.py.
SEASONS, PAINTED = paint.seasons()

# What the tractor does, the year round: field, from, to, metres a second, what hangs behind it (1 plough, 2 trailer), how it goes round.
WORK = [('combe', (1, 1), (2, 28), 1.6, 2), ('flint field', (3, 1), (4, 5), 1.9, 1), ('north dip', (4, 6), (6, 9), 2.2, 0), ('coast hay', (6, 10), (7, 5), 2.4, 0),
        ('long meadow', (7, 6), (8, 9), 2.4, 0), ('inner bend', (8, 10), (9, 6), 1.7, 2), ('flint field', (9, 7), (10, 18), 1.8, 1), ('north dip', (10, 19), (11, 30), 1.8, 1),
        ('combe', (12, 1), (12, 31), 1.6, 2)]


def rounds(poly, first=3.0, gap=2.1, tight=5.):
    """Round and round a field towards its middle and out again between its own tracks, one closed line without a corner."""
    def ring(k):
        q = poly.buffer(-(first+gap*k), join_style=1)
        if q.is_empty:
            return None
        q = max(getattr(q, 'geoms', [q]), key=lambda g: g.area).buffer(-tight*.5).buffer(tight*.5)               # no corner sharper than it can turn
        if q.is_empty or q.geom_type != 'Polygon' or q.exterior.length < 34:
            return None
        e = q.exterior
        n = int(e.length)
        c = np.array([e.interpolate(j*e.length/n).coords[0] for j in range(n)])
        return c if e.is_ccw else c[::-1]
    deep = 0
    while deep < 14 and ring(deep+1) is not None:
        deep += 1
    path = []
    for k in [*range(deep+1), *np.arange(deep-.5, 0, -1)]:
        c = ring(k)
        if path:                                                                 # on to the next one a few steps ahead
            c = np.roll(c, -int(np.argmin(np.hypot(*(c-path[-1]).T)))-5, axis=0)
        path += list(c[:-4])
    from scipy.ndimage import gaussian_filter1d
    path = gaussian_filter1d(np.array(path), 2.2, axis=0, mode='wrap')
    return np.concatenate([path, path[:1]])


def parts(land):
    """[(tag, bytes)] for build.py floor_file()."""
    c, FIELD = land.country, land.country.FIELD
    P, L = [], []
    up = lambda x, z: float(land.h(x, z))

    def line(pts):
        L.append(np.asarray(pts, '<f4'))
        return len(L)-1

    def place(kind, x, z, high=0., yaw=0., a=0., b=0., c=0., d=0., ln=-1, n=0, flags=0, seed=None):
        P.append((kind, flags, seed if seed is not None else 7919*(len(P)+1), x, high, z, yaw, a, b, c, d, ln, n))

    # The herds, each inside its hedge.
    hare = Polygon([(-43, 208), (-31, 214), (-23.6, 232), (-22.6, 262), (-28, 286), (-40, 296), (-44, 280), (-44.4, 226)])
    for name, cow, n, wide in (('mill lea', 1, 11, 10), ('cowleaze', 1, 13, 11), ('combe', 0, 17, 11), ('light field', 0, 13, 7), (hare, 0, 19, 12)):
        poly = (FIELD[name].buffer(-1.0) if isinstance(name, str) else name).simplify(.25)
        q = poly.representative_point() if not poly.contains(poly.centroid) else poly.centroid
        place(HERD, q.x, q.y, up(q.x, q.y), a=cow, b=wide, ln=line(np.array(poly.exterior.coords)[:-1]), n=n)
    # Rooks over the clump and the hanger, and on the ground where the earth is open; gulls where the land ends.
    for x, z, tall, wide, high, n in ((74, 246, 3600, 9, 5, 26), (-40, 330, 3000, 12, 6, 16), (-8, 420, 3000, 10, 5, 12)):
        place(ROOKS, x, z, up(x, z)+tall, a=wide, b=high, n=n)
    for f, n, wide in (('flint field', 15, 6), ('north dip', 13, 7), ('long meadow', 9, 9)):
        q = FIELD[f].centroid
        place(ROOKS, q.x, q.y, up(q.x, q.y), a=wide, n=n, flags=1)
    for x, z, wide, high, n in ((161, 326, 13, 5, 13), (163, 402, 12, 4, 9), (178, 168, 12, 4, 11)):
        place(GULLS, x, z, max(plan.SEA, up(min(x, 150), z))+900, a=wide, b=high, n=n)
    # Chimneys (the houses came from elsewhere: local places in them, dress.py).
    for (x0, z0), turn, pad in (((95.4, 159.8), 188, 'corner'), ((13.4, 196.6), 60, 'farm')):
        s, k = np.sin(np.radians(turn)), np.cos(np.radians(turn))
        for u, v, h, strong in ((.98, .20, 3827, 1.), (-3.09, .08, 3412, .7)):
            place(SMOKE, x0+u*k+v*s, z0-u*s+v*k, plan.PAD[pad]+h+30, a=strong)
    place(SMOKE, 151.49, 327.58, plan.PAD['light']+3290, a=.9)
    # Glass in the road and on the posts beside it.
    n = len(c.c)
    for k in range(6, n-6, 8):
        place(EYE, *c.c[k], up(*c.c[k])+22, np.radians(c.yaw[k]))
    for x, z, high in c.reflectors:
        place(EYE, x, z, high, flags=1)
    place(BEAM, 150.4, 322.5, plan.PAD['light']+7884)
    for x, high, z in c.lanterns:
        place(HALO, x, z, high, a=620)
    # The tractor: its yard, then its work.
    for name, a, b, pace, behind in WORK:
        place(TRACTOR, 20.6, 200.2, up(20.6, 200.2), np.radians(200), DAY(*a), DAY(*b), pace, 0, line(rounds(FIELD[name])), flags=behind)
    # Footpaths and who uses them: from .. to (hours), a dog.
    lane = lambda name, z0, z1: [p for p in plan.curve(name, .5) if z0 <= p[1] <= z1]
    for pts, a, b, who, dog in ((lane('cliff', 186, 258), 7.2, 11.5, 0, 1), (lane('cliff', 262, 420), 9.5, 17.5, 1, 1), (lane('church', 129, 170), 10, 16.5, 3, 0),
                                (lane('west', 47, 90)[8:], 14, 18.5, 2, 1), (lane('cliff', 330, 470), 13, 19, 4, 0), (lane('orchard', 256, 312), 8, 17, 0, 0)):
        place(WALK, *pts[0], up(*pts[0]), b=a, c=b, ln=line(pts), n=who, flags=dog)
    for s, o, act, a, b, warm in ((427, -.34, 25, 10.5, 17.5, 12), (427, .34, 18, 10.5, 17.5, 12), (434, .1, 24, 12, 16, 15)):      # two who talk, one who reads (city_people.h, Act)
        i = int(s*2)
        p, yaw = c.c[i]+c.side[i]*6.2, float(np.arctan2(*c.side[i]))
        q = p+np.array([c.side[i][1], -c.side[i][0]])*o
        place(SITS, *q, up(*p), yaw, 0, a, b, warm, n=act)

    models = beasts.every()
    G = json.loads((Path(__file__).resolve().parent/'gait.json').read_text())
    f4 = lambda a: np.asarray(a, '<f4').tobytes()
    body = b''.join(f4([*j['neck'], *j['neck_lie'], j['length'], *np.ravel(j['legs']), j['knee'], *j['graze'], *j['up'], j['stride']]) for j in (beasts.JOINTS['sheep'], beasts.JOINTS['cow']))
    season = sorted((p, d, f) for p, v in SEASONS.items() for d, f in v)
    print(f'life: {len(P)} places, {len(L)} lines, {len(models)} models with {sum(len(t) for _, t in models.values())} triangles, {len(season)} pictures of the seasons')
    return [(b'MESH', struct.pack('<I', len(models))+b''.join(struct.pack('<16sII', k.encode(), len(v), t.size)+v.tobytes()+t.astype('<u4').tobytes() for k, (v, t) in models.items())),
            (b'GAIT', struct.pack('<IIf', len(G['thigh']), len(G['look']), G['seconds'])+f4(G['thigh'])+f4(G['knee'])+f4(G['look'])+f4(G['nod'])),
            (b'BODY', body), (b'LINE', struct.pack('<I', len(L))+b''.join(struct.pack('<I', len(q))+q.tobytes() for q in L)),
            (b'PLCE', struct.pack('<I', len(P))+np.array(P, PLACE).tobytes()),
            (b'SEAS', struct.pack('<I', len(season))+b''.join(struct.pack('<HHHH', p, d, f, 0) for p, d, f in season))]
