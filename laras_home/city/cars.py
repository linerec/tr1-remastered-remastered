"""Vehicles of a British port in 1997, own designs of the usual classes; nobody's badge, nobody's grille, nobody's plate.

CARS is a table like props.PROPS: name -> (maker(fine), last distance in blocks, body). maker(True) is the fine mesh, False the
middle one; pair() makes tables of other levels: 0 fine, 1 middle, 2 far. Local axes: y up, z ahead, x the driver's left; level units.

    parts(name)     the same vehicle taken apart: body, wheels, doors, bonnet, boot, each about its own hinge
    sockets(name)   seats, doors, lamps, exhaust, tow bar, plates, axles: numbers for the game
    colour(r, name) a tint out of a car park of 1997
    lean(slopes)    the upper half of a thing's seed: how the road lies under it

    python -B -I run.py cars [name ...]      triangles and sizes
    python -B -I run.py cars table OUT.json  sockets of all of them

How it is made: bodywork.py (surfaces from drawings), carbody.py (a car), cars_light.py, cars_heavy.py, cars_two.py, cars_work.py (the drawings).
Tints: 0xPPBBGGRR. The top byte is the state of the paint: low half how clean (15 clean, 0 filthy), high half 15 plain, less is metallic.
Flags of a thing: 1 lights, 2 brakes, 4 and 8 indicators left and right, 16 reversing, 32 blue lights, 64 light inside.
"""
import math
from functools import lru_cache

import numpy as np

import carbody
from bodywork import MM, dye
from carbody import far, wheel
from cars_heavy import HEAVY
from cars_light import LIGHT
from cars_two import TWO
from cars_work import WORK as WORKING, bare
from mesh import Mesh
from tourer import Tourer

FLAGS = 4 | 8                    # mesh flags for the renderer: leans with the road, has windows one sees through
MODELS = {**LIGHT, **HEAVY, **TWO, **WORKING, 'tourer': Tourer}
PRIMER = dye(104, 82, 74, .7)
# the same vehicles after a hard life: dents (z, y, radius, depth), a wing in primer, standing on bricks
WORN = {
    'hatch80_worn': ('hatch80', dict(dents=[(-1560, 640, 150, 52), (180, 420, 190, 26), (-600, 700, 120, 22)], wing=(552, 1802))),
    'saloon_dented': ('saloon', dict(dents=[(1830, 600, 190, 84), (-640, 640, 210, 40), (-1950, 640, 160, 60)])),
    'city_bricks': ('city', dict(dents=[(-900, 640, 160, 22)], bricks=True)),
}
MASS = dict(city=700, hatch80=880, hatch90=1020, saloon=1100, executive=1500, estate=1150, people=1550, coupe=1180, van_small=1050, taxi=1650, police=1250,
            van_large=1900, ambulance=2900, milk_float=2400, bus_double=9800, bus_single=9000, lorry_box=5200, lorry_tipper=9500, lorry_skip=9000,
            fire_engine=10500, caravan=900, trailer=350, motorcycle=230, moped=80, bicycle=15,
            motorcoach=11500, minibus=2600, ice_van=2700, breakdown=7200, tractor=3400, farm_trailer=3200, tourer=1180)
REACH = dict(bus_double=300, bus_single=260, lorry_box=240, lorry_tipper=220, lorry_skip=220, fire_engine=240, van_large=200, ambulance=220, motorcycle=80, moped=70,
             bicycle=60, trailer=110, motorcoach=300, minibus=210, ice_van=230, breakdown=240, tractor=230, farm_trailer=230, tourer=230)
LEAN = dict(motorcycle=.10, bicycle=.13)      # to the left, on their stands; the moped stands upright on two legs


def lean(k):
    """Slope ahead and to the driver's left for a thing's seed (the upper 16 bits)."""
    a, b = (int(np.clip(round(v*256), -127, 127)) & 255 for v in k)
    return a | b << 8


# ------------------------------------------------------------------------------------------------ colours
def rgb(r, g, b, clean=15, plain=15):
    return r | g << 8 | b << 16 | clean << 24 | plain << 28


# colour, share of the cars of 1997 in per cent, metallic (15 not at all)
MIX = [((150, 16, 20), 11, 15), ((116, 12, 18), 5, 8), ((178, 30, 24), 5, 15), ((22, 34, 84), 9, 6), ((30, 58, 128), 6, 5), ((14, 20, 44), 5, 7), ((84, 128, 178), 2.5, 4),
       ((226, 226, 220), 13, 15), ((166, 170, 174), 9, 1), ((96, 100, 106), 6, 2), ((14, 50, 38), 7, 5), ((34, 92, 74), 2, 4), ((12, 12, 14), 5, 13), ((78, 14, 28), 5, 5),
       ((170, 156, 124), 3, 4), ((222, 206, 168), 2, 15), ((92, 66, 46), 1.5, 5), ((206, 164, 30), .9, 15), ((40, 116, 128), 1.6, 4), ((74, 54, 104), .7, 4)]
OLD = [((176, 34, 26), 14, 15), ((222, 206, 168), 9, 15), ((92, 66, 46), 6, 15), ((196, 180, 60), 2, 15), ((60, 96, 60), 5, 15), ((140, 170, 196), 8, 15), ((226, 226, 220), 14, 15),
       ((24, 40, 100), 10, 15), ((120, 20, 24), 8, 15), ((170, 156, 124), 9, 6), ((160, 164, 168), 8, 3), ((196, 96, 30), 2, 15)]
WORK = [((228, 228, 222), 62, 15), ((24, 44, 104), 10, 15), ((150, 20, 22), 8, 15), ((206, 164, 30), 5, 15), ((20, 60, 44), 5, 15), ((160, 164, 168), 5, 4), ((74, 78, 84), 5, 15)]
TRUCK = [((228, 228, 222), 30, 15), ((22, 46, 116), 20, 15), ((150, 20, 22), 17, 15), ((206, 158, 26), 11, 15), ((18, 66, 46), 10, 15), ((190, 78, 24), 6, 15), ((70, 74, 80), 6, 15)]
FIXED = {'police': [((228, 228, 224), 1, 15)], 'ambulance': [((230, 230, 226), 1, 15)], 'fire_engine': [((158, 12, 14), 1, 15)],
         'bus_double': [((122, 14, 24), 1, 15)], 'bus_single': [((122, 14, 24), 1, 15)],                     # the Corporation's maroon and cream
         'taxi': [((9, 9, 10), 86, 15), ((14, 20, 44), 7, 12), ((70, 12, 24), 7, 12)], 'milk_float': [((30, 74, 140), 1, 15), ((226, 226, 220), .6, 15)],
         'motorcoach': [((14, 58, 48), 1, 14)], 'minibus': [((30, 62, 120), 1, 15), ((228, 228, 222), 1, 15)], 'ice_van': [((238, 232, 214), 1, 15)], 'breakdown': [((214, 160, 22), 1, 15)],
         'tractor': [((30, 74, 140), 3, 15), ((158, 34, 24), 2, 15)], 'farm_trailer': [((120, 90, 60), 1, 15)],
         'tourer': [((12, 44, 28), 1, 15)],
         'caravan': [((228, 224, 210), 1, 15), ((214, 206, 184), .6, 15)], 'trailer': [((30, 66, 120), 1, 15), ((40, 70, 50), 1, 15)],
         'motorcycle': [((150, 14, 18), 3, 14), ((12, 12, 14), 3, 12), ((24, 44, 112), 3, 8), ((14, 50, 38), 1, 6)], 'lorry_skip': [((206, 158, 26), 1, 15), ((228, 228, 222), 1, 15)],
         'van_small': WORK, 'van_large': WORK, 'lorry_box': TRUCK, 'lorry_tipper': TRUCK, 'hatch80_worn': OLD, 'city_bricks': OLD, 'saloon_dented': OLD}


def colour(r, name=''):
    """A tint: the paint of its age, faded a little, more or less clean."""
    table = FIXED.get(name) or (OLD+MIX if name in ('hatch80', 'city', 'estate') else MIX)
    (a, b, c), _, plain = r.choices(table, [w for _, w, _ in table])[0]
    k, f = r.uniform(.90, 1.06), r.uniform(0, .10)
    grey = (a+b+c)/3
    a, b, c = (int(min(255, max(0, (v*(1-f)+grey*f)*k))) for v in (a, b, c))
    hard = name in WORN or name.startswith(('lorry', 'van', 'break', 'farm', 'tractor'))
    clean = r.choices((15, 13, 11, 8, 5, 2), (1, 3, 5, 6, 5, 3) if hard else (4, 7, 6, 4, 2, .7))[0]
    return rgb(a, b, c, clean, plain)


# ------------------------------------------------------------------------------------------------ meshes
@lru_cache(maxsize=None)
def built(name, lod):
    """lod 0 fine, 1 middle, 2 far."""
    if name not in WORN:
        c = MODELS[name](lod)
        if hasattr(c, 'apart'):                                # draws its own far away
            return c.finish()
        return far(c, 14000. if name in TWO else 150000. if name in HEAVY else 60000.) if lod == 2 else c.finish()
    kind, how = WORN[name]
    carbody.DENTS[:] = how.get('dents', []) if lod < 2 else []
    try:
        c = MODELS[kind](lod)
    finally:
        carbody.DENTS[:] = []
    if 'wing' in how and lod < 2:                              # another car's wing, never painted
        z0, z1 = how['wing']
        c.side(carbody.box(z0, 247, z1, 950).difference(carbody.box(0, 505, 9999, 545)), PRIMER, 0., side=1)
        c.edge.add(carbody.box(z0, 0, z1, 60), PRIMER, 0., side=1)
    if lod == 2:
        return far(c)
    if not how.get('bricks'):
        return c.finish()
    m = c.finish(wheels=False)                                # somebody needed two of its wheels
    c.rolling(m, 9., skip=((0, 1), (1, 1)))
    brick = dye(128, 58, 40, .9)
    for z in (c.axles[0][0]-430, c.axles[1][0]+430):
        for i in range(3 if lod == 0 else 1):
            h = 64 if lod == 0 else 192
            a, b = (110, 54) if i % 2 else (54, 110)
            carbody.cube(m, brick, 620-a, i*66, z-b, 620+a, i*66+h, z+b, 'd')
    return m


@lru_cache(maxsize=None)
def size(name):
    """Length, width, height in metres, mirrors folded."""
    p = built(name, 1).arrays()[0]
    d = (p.max(0)-p.min(0))/434
    wide = .6 if name in TWO else MODELS[WORN[name][0] if name in WORN else name](2).wide*2/1000+.04
    return float(d[2]), float(wide), float(p.max(0)[1]/434)


def _maker(name, levels=(0, 1)):
    return lambda fine: built(name, levels[0 if fine else 1])


def pair(names=None, levels=(0, 1)):
    """A table for pack.py. levels: the meshes near and further on; (1, 2) for crowds and small cards."""
    out = {}
    for n in names or [*MODELS, *WORN]:
        kind = WORN[n][0] if n in WORN else n
        out[n] = (_maker(n, levels), REACH.get(kind, 170), ('loose', 'box', MASS[kind], 'steel'))
    return out


CARS = pair()


# ------------------------------------------------------------------------------------------------ taken apart
SPLIT = ('hatch80', 'hatch90', 'city', 'saloon', 'executive', 'police')          # these open


@lru_cache(maxsize=None)
def parts(name, lod=0):
    """{part: (Mesh about its hinge or axle, where that is, axis, degrees when open)}, level units. The body stands where it stood."""
    c = MODELS[name](lod) if name != 'ambulance' else MODELS[name](lod, True)
    out = {}
    if name in SPLIT or hasattr(c, 'apart'):
        body, loose = c.split() if name in SPLIT else c.apart()
        out['body'] = (body, (0., 0., 0.), None, 0.)
        for k, (m, at, axis, turn) in loose.items():
            out[k] = (m, tuple(float(v)*MM for v in at), axis, turn)
    else:
        out['body'] = (c.finish(wheels=False), (0., 0., 0.), None, 0.)
    if name == 'ambulance':
        for k, (m, at, axis, turn) in c.loose.items():
            out[k] = (m, tuple(float(v)*MM for v in at), axis, turn)
    if name == 'trailer':
        return out                                            # its wheels belong to the frame
    if name in TWO:
        out['body'] = (c.frame(), (0., 0., 0.), None, 0.)
        for k, (m, at) in c.loose.items():
            out[k] = (Mesh().add(m, -at*MM), tuple(at*MM), None, 0.)
        return out
    for i, (z, twin) in enumerate(c.axles):
        R, T, wide = c.sizes[i] if getattr(c, 'sizes', None) else (c.R, c.T, c.wide)
        w = c.wheel() if hasattr(c, 'wheel') else (wheel if hasattr(c, 'body') else bare)(c.wheels, R, T, lod, c.rim)
        for s, side in ((1, 'left'), (-1, 'right')):
            q = Mesh().add(w, turn=0 if s > 0 else 180)
            if twin > 1:
                q.add(carbody.inner_twin(R, T) if lod == 0 else w, (-s*T*1.1*MM, 0, 0), 0 if s > 0 else 180)
            out[f'wheel_{i}_{side}'] = (q, (s*(wide-T/2)*MM, R*MM, z*MM), (1, 0, 0), 0.)
    return out


@lru_cache(maxsize=None)
def opened(name, lod=0, share=1., shut=()):
    """All of it put together again with everything open, for pictures and for a look at the seams (share 0)."""
    out = Mesh()
    for k, (m, at, axis, turn) in parts(name, lod).items():
        if k.startswith('haze'):
            continue
        a = math.radians(turn*share*(k not in shut))
        if axis == (1, 0, 0) and a:
            c, s = math.cos(a), math.sin(a)
            r = np.array([[1, 0, 0], [0, c, s], [0, -s, c]])
            m = Mesh()
            m.f = [(p @ r, n @ r, mm, ao, uv) for p, n, mm, ao, uv in parts(name, lod)[k][0].f]
            a = 0.
        out.add(m, at, -math.degrees(a) if axis == (0, 1, 0) else 0.)
    return out


def pieces(names=SPLIT, levels=(0, 1)):
    """A table for pack.py: 'hatch80.door_front_left' and so on, for vehicles the game drives itself."""
    out = {}
    for n in names:
        for k in parts(n, 1):
            out[f'{n}.{k}'] = ((lambda fine, n=n, k=k: parts(n, levels[0 if fine else 1])[k][0]), CARS[n][1], None)
    return out


@lru_cache(maxsize=None)
def sockets(name):
    """Points in level units; axles as (z, tyre radius, tyre width, half the track to the tyres' outside, steers, wheels a side)."""
    kind = WORN[name][0] if name in WORN else name
    c = MODELS[kind](1)
    out = {k: [round(float(v)*MM, 1) for v in p] for k, p in c.sockets.items() if any(p)}
    sizes = getattr(c, 'sizes', None) or [(c.R, c.T, c.wide)]*len(c.axles)
    out['axles'] = [[round(z*MM, 1), *(round(v*MM, 1) for v in sizes[i]), i == 0 and len(c.axles) > 1, n] for i, (z, n) in enumerate(c.axles)]
    # lamps and doors where they were drawn
    skin = getattr(c, 'skin', None)
    if skin is not None:
        for g, mat, _, _, _, side in skin.layers:
            if mat == 'lens' or isinstance(mat, tuple) and mat[0] == 'lens':
                p = skin.frame(*(np.array([v]) for v in g.centroid.coords[0]))[0][0]
                code = [l[4] for l in skin.layers if l[0] is g][0]
                u = int(round(float(np.mean(code(np.array([p, p]), None)[0])))) if code else 0
                end = 'front' if p[2] > 0 else 'rear'
                k = {0: 'headlamp', 1: 'taillamp', 2: 'indicator', 3: 'reversing', 4: 'beacon'}[u]
                key = f'{k}_{end}' if k == 'indicator' else k
                for s, w in ((1, 'left'), (-1, 'right')):
                    out.setdefault(f'{key}_{w}', [round(float(v)*MM, 1) for v in p*(s, 1, 1)])
        for k, (_, at, axis, turn, middle) in c.regions().items():
            out[k if middle else k+'_left'] = [round(float(v)*MM, 1) for v in at]
            if not middle:
                out[k+'_right'] = [round(float(v)*MM, 1) for v in np.array(at)*(-1, 1, 1)]
        for k, front in (('bumper_front', True), ('bumper_rear', False)):
            out[k] = [0., round(c.R*1.4*MM, 1), round(c.face(front, 420, 500)*MM, 1)]
        out.setdefault('tow', [0., round(400*MM, 1), out['bumper_rear'][2]])
    L, W, H = size(kind)
    out['size'], out['mass'] = [round(L*434), round(W*434), round(H*434)], MASS[kind]
    return out


if __name__ == '__main__':
    import json
    import sys
    import time
    if sys.argv[1:2] == ['table']:
        with open(sys.argv[2], 'w', newline='\n') as f:
            json.dump({n: sockets(n) for n in CARS}, f, indent=1)
        sys.exit()
    for n in sys.argv[1:] or CARS:
        t = time.time()
        a, b, c = (built(n, k).finish() for k in (0, 1, 2))
        print(f'{n:14s} {len(a[1])//3:5d} {len(b[1])//3:5d} {len(c[1])//3:4d} tris  scale {a[2]:.3f}  {time.time()-t:.1f} s  ', '%.2f x %.2f x %.2f m' % size(n), flush=True)
