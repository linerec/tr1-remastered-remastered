"""Vehicles on a flat car park, for cityview:  run.py gallery OUT.trc VIEWS.txt [name ...]

Every vehicle stands twice in a row (two colours, two sides) and gets its views: q quarter from ahead, s side, r quarter
from behind, n the same at night. Without names all of them, and a car park to compare with photographs.
"""
import math
import sys
from random import Random

import numpy as np

import cars
import facade
import pack
import props
from buildings import NEUTRAL, WHITE, rgb

S = 1024.
U, V = 258., 262.               # the first bay
COL, ROW = 11., 12.


def toward(dx, dz):
    """The turn that lets a thing's front look along (dx, dz)."""
    return math.degrees(math.atan2(dx, -dz))


def yard(c, u0, v0, u1, v1):
    for u in range(int(u0)//32*32, int(u1)+1, 32):
        for v in range(int(v0)//32*32, int(v1)+1, 32):
            m = c.solid(u, v)
            for a in range(0, 32, 8):
                for b in range(0, 32, 8):
                    m.level((u+a)*S, (v+b)*S, (u+a+8)*S, (v+b+8)*S, 0., 'asphalt')


def terrace(c, u, v, n, rows=3, seed=3):
    """Something to stand in front of."""
    r = Random(seed)
    for i in range(n):
        brick = r.choice(('brick_red', 'brick_stock', 'brick_dark'))
        look = dict(wall=(brick, NEUTRAL), trim=('stucco', WHITE), paint=r.choice((rgb(24, 44, 36), rgb(96, 20, 24), rgb(20, 32, 62))), frame=WHITE, seed=r.getrandbits(20))
        ix = facade.NAMES.index
        grid = [ix('house_door'), ix('house_ground'), ix('house_ground')]+[ix('sash_2')]*3*(rows-1)
        c.facade((u+i*4.5, v), (1., 0.), 0., 1.5*S, 1.45*S, 3, rows, grid, look)
        c.solid(u+i*4.5+2, v+1).level((u+i*4.5)*S, v*S, (u+i*4.5+4.5)*S, (v+6)*S, rows*1.45*S, 'felt')


def lamp(c, u, v, yaw=0.):
    c.thing('lamp_tall', u*S, 0., v*S, yaw, 1., rgb(120, 126, 126))
    c.lamps.append((u*S, 3800., v*S-600., 11000., 1., .66, .3, 1.5))


def main(path, views, *names):
    park = not names
    names = list(names) or list(cars.CARS)
    pack.THINGS = {**{k: props.PROPS[k] for k in ('lamp_tall', 'hedge', 'tree_a')}, **{k: cars.CARS[k] for k in cars.CARS if park or k in names}}
    if 'open' in names:                          # the five that come apart
        names = [*names, *(f'{n}_{k}' for n in cars.SPLIT for k in ('open', 'shut'))]
        names.remove('open')
        for n in cars.SPLIT:
            for k in (1, 0):
                cars.CARS[f'{n}_{("shut", "open")[k]}'] = pack.THINGS[f'{n}_{("shut", "open")[k]}'] = (lambda fine, n=n, k=k: cars.opened(n, 0 if fine else 1, k), 170, None)
    for n in [n for n in names if '@' in n]:     # name@1, name@2: the coarser meshes close by
        kind, k = n.split('@')
        cars.CARS[n] = pack.THINGS[n] = (lambda fine, kind=kind, k=int(k): cars.built(kind, k), 170, None)
    c = pack.City()
    yard(c, 240, 240, 390, 350)
    terrace(c, 246, 345, 18)
    terrace(c, PARK[0]-4, PARK[1]+28, 9, seed=8)
    out = []
    r = Random(4)
    for i, n in enumerate(names):
        u, v = U+(i % 6)*COL, V+(i//6)*ROW
        L, W, H = cars.size(n.replace('_open', '').replace('_shut', '').split('@')[0])
        for k in (0, 1):
            tint = cars.colour(r, n)
            c.thing(n, (u-k*(W*1.5+1.1))*S, 0, (v+k*2)*S, toward(0, -1) if k == 0 else toward(-.2, 1), 1., tint, 0, r.getrandbits(16))
        d = max(L, W*1.6, H*1.7)/2.36                  # blocks
        for tag, yaw, pitch, dist, hour in (('q', 32, -9, 1.28, 13), ('s', 90, -3, 1.42, 13), ('r', 212, -9, 1.28, 13), ('l', -32, -9, 1.28, 13), ('n', -28, -7, 1.3, 21.5)):
            a = math.radians(yaw)
            z = H*.46-math.tan(math.radians(pitch))*d*dist*2.36
            out.append(f'{n}_{tag} {u-math.sin(a)*d*dist:.3f} {v-math.cos(a)*d*dist:.3f} {z:.3f} {yaw} {pitch} {hour} 34')
    for i in range(6):
        lamp(c, 252+i*14, 258+(i % 2)*22)
    if park:
        out += cars_park(c)
    sky = np.full(256*256*8, 255, 'u1')
    print(c.write(path, sky))
    with open(views, 'w') as f:
        f.write('\n'.join(out)+'\n')


PARK = (340., 266.)             # the car park's corner


def cars_park(c):
    """A pay and display behind the station: four rows, a lorry's way round, three lamps, hedges."""
    r = Random(12)
    u0, v0 = PARK
    m = 1/2.36
    wide, deep, way = 2.45*m, 4.8*m, 6.2*m
    mix = ['hatch80', 'hatch90', 'city', 'saloon', 'executive', 'estate', 'people', 'coupe', 'van_small', 'hatch80', 'hatch90', 'saloon', 'saloon_dented', 'hatch80_worn']
    s = c.solid

    def line(a, b, x, y):
        s(min(a, x), min(b, y)).level(a*S, b*S, x*S, y*S, 2.5, 'paintline')
    v = v0
    for row in range(5):
        n = 24
        look = 1 if row % 2 else -1
        for i in range(n+1):
            u = u0+i*wide
            line(u-.022, v, u+.022, v+deep)
            if i == n or r.random() < .13 or (i, row) in ((3, 0), (12, 1)):
                continue
            name = 'police' if (row, i) == (2, 6) else 'taxi' if (row, i) == (0, 15) else 'van_large' if (row, i) in ((1, 20), (3, 2)) else r.choice(mix)
            way_in = look if r.random() < .68 else -look
            c.thing(name, (u+wide/2+r.gauss(0, .035))*S, 0, (v+deep/2+look*r.uniform(-.02, .12))*S, toward(math.sin(r.gauss(0, .022)), way_in), 1., cars.colour(r, name),
                    1 if (row, i) in ((1, 5), (3, 11)) else 0, r.getrandbits(16))
        if row in (0, 2):
            line(u0, v+deep-.022, u0+n*wide, v+deep+.022)
            v += deep
        else:
            v += deep+way
    for i in range(4):
        lamp(c, u0+3+i*7.4, v0+2*deep+way*.5 if i % 2 else v0-.8, 0)
    for i in range(27):
        c.thing('hedge', (u0+i*.95)*S, 0., (v0-1.6)*S, 0., .9)
        c.thing('hedge', (u0+i*.95)*S, 0., (v+1.)*S, 0., .9)
    for i in range(6):
        c.thing('tree_a', (u0+1+i*5)*S, 0., (v+2.6+.5*(i % 2))*S, r.random()*360, r.uniform(.9, 1.25))
    # on the road beside it
    x = u0-3.4
    for name, dv, look, flags in (('bus_double', 3, 1, 65), ('milk_float', 9.5, 1, 1), ('lorry_box', 15, 1, 1)):
        c.thing(name, x*S, 0., (v0+dv)*S, toward(0, look), 1., cars.colour(r, name), flags, r.getrandbits(16))
    out = []
    mid = v0+2*deep+way*.45
    for tag, hour in (('', 13), ('_dusk', 19.4), ('_night', 21.5)):
        out += [f'park_a{tag} {u0+1.5} {mid} 1.7 62 -4 {hour} 50', f'park_b{tag} {u0+n*wide-2} {mid+.3} 1.65 -68 -3 {hour} 46',
                f'park_c{tag} {u0+9} {mid-.2} 1.6 24 -7 {hour} 48', f'park_d{tag} {u0-1} {v0-4} 7.5 38 -17 {hour} 48', f'park_e{tag} {u0-6.6} {v0+18.5} 1.7 152 -1 {hour} 50',
                f'park_f{tag} {u0+16} {mid} 1.35 158 -5 {hour} 40']
    return out


if __name__ == '__main__':
    main(*sys.argv[1:])
