"""The city's vehicles as something to drive: their parts for the renderer, their numbers for the game's vehicle runtime.

    python -B -I run.py drive OUT/kingsmere.vehicle

PARTS goes into the city file beside PROPS and CARS (pack.py): 'hatch80.body', 'hatch80.wheel_0_left', 'hatch80.door_front_left'.
rows(number) is the section CARP: which parts a kind has, where they sit and how far they open (src/city_cars.cpp).
two_rows(number) is the section TWOS: the motorcycle, the moped and the bicycle in their parts, and where their rider holds on (src/city_twos.cpp).
The .vehicle file has one [vehicle km_<kind>] each on top of the mod's own saloon, van or bus (docs/VEHICLES.md).
"""
import os
import re
import math
import sys
from random import Random

import numpy as np

import cars
from bodywork import dye
from mesh import Mesh

WORN = {'hatch80_worn': 'hatch80', 'saloon_dented': 'saloon'}
# kind: name, base definition, class of handling, engine, share of top speed and pull, kerb
KINDS = {
    'hatch80': ('Merrow 1.1', 'wendover', 'fwd', 'inline4', .84, .80), 'hatch90': ('Merrow Tempo', 'wendover', 'fwd', 'inline4', .95, .95),
    'city': ('Pipit', 'wendover', 'fwd', 'inline4', .74, .70), 'saloon': ('Ashdown 1.6', 'wendover', 'fwd', 'inline4', .96, .92),
    'executive': ('Ashdown Regent', 'wendover', 'rwd', 'turbo6', 1.12, 1.10), 'estate': ('Ashdown Estate', 'wendover', 'fwd', 'inline4', .93, .85),
    'people': ('Outing', 'wendover', 'fwd', 'inline4', .90, .80), 'coupe': ('Vesper', 'wendover', 'fwd', 'inline4', 1.12, 1.18),
    'van_small': ('Dray 500', 'wendover', 'fwd', 'diesel4x4', .78, .70), 'taxi': ('Kingsmere Cab', 'wendover', 'rwd', 'diesel4x4', .82, .74),
    'police': ('Ashdown Patrol', 'wendover', 'rwd', 'turbo6', 1.14, 1.15), 'van_large': ('Dray 2000', 'moorland90', 'rwd', 'diesel4x4', .78, .66),
    'ambulance': ('Ambulance', 'moorland90', 'rwd', 'diesel4x4', .92, .78), 'milk_float': ('Milk float', 'moorland90', 'rwd', 'pedal_silent', .16, .30),
    'lorry_box': ('Haymaker 7.5', 'moorland90', 'rwd', 'bus_diesel', .66, .46), 'lorry_tipper': ('Haymaker Tipper', 'moorland90', 'rwd', 'bus_diesel', .62, .42),
    'lorry_skip': ('Haymaker Skip', 'moorland90', 'rwd', 'bus_diesel', .62, .42), 'fire_engine': ('Fire engine', 'moorland90', 'rwd', 'bus_diesel', .84, .62),
    'motorcoach': ('Kingsmere Coachways', 'moorland90', 'rwd', 'bus_diesel', .72, .44), 'minibus': ('Community minibus', 'moorland90', 'rwd', 'diesel4x4', .78, .62),
    'ice_van': ("Tumble's Ices", 'moorland90', 'rwd', 'diesel4x4', .56, .46), 'breakdown': ('Breakdown lorry', 'moorland90', 'rwd', 'bus_diesel', .66, .50),
    'tractor': ('Tractor', 'moorland90', 'rwd', 'bus_diesel', .16, .40),
    'tourer': ('Eldermere Six', 'wendover', 'rwd', 'old_six', 1.155, 1.18),
    'bus_single': ('Kingsmere bus', 'moorland90', 'rwd', 'bus_diesel', .64, .42), 'bus_double': ('Double-decker', 'moorland90', 'rwd', 'bus_diesel', .58, .38),
}
# what differs from the class of its base; the tourer is Lara's own, and there is one
OWN = {'tourer': {
    'vehicle': dict(rarity='one_off'), 'body': dict(mass_kg=1180),
    'handling': dict(top_speed=254, reverse_speed=44, accel=5.2, brake=7.4, handbrake=5.6, steer_deg=30, steer_speed_drop=.58, grip=.90, offroad_grip=0, handbrake_grip=.26, drift_assist=.66,
                     abs='no', susp_travel=96, susp_stiff=.21, susp_damp=.27, roll_deg=7.2, pitch_deg=5.0, kerb_climb=170),
    'engine': dict(gears=4, idle_rpm=600, redline_rpm=4200, turbo=0, backfire=0, horn='bulb')}}
ROLES = {'body': 0, 'door_front_left': 1, 'door_front_right': 2, 'door_rear_left': 3, 'door_rear_right': 4, 'bonnet': 5, 'boot': 6, 'steer': 7, 'haze_left': 8, 'haze_right': 9}      # steer: the wheel she holds; its row says how
# far it leans back. haze: a road wheel whose spokes have run together, for when it is fast; it stands nowhere by itself
TWO = ('motorcycle', 'moped', 'bicycle')


def crumbs(fine):
    """What tempered glass leaves on the road: a patch of crumbs, thinner towards its rim."""
    r, m = Random(5), Mesh()
    for _ in range(260 if fine else 80):
        a, d = r.uniform(0, 2*math.pi), 330*r.random()**.8
        s, h, t = r.uniform(5, 14)*(1 if fine else 1.8), r.uniform(1, 6), r.uniform(0, 2*math.pi)
        x, z = d*math.cos(a), d*math.sin(a)*.8
        q = [(x+s*math.cos(t+k*2.09), h+r.uniform(-1, 3), z-s*math.sin(t+k*2.09)) for k in range(3)]
        name, uv = CRUMB
        m.poly(q, name, 1., [uv]*3)
    return m


CRUMB = dye(196, 214, 206, .15)
PARTS = {**cars.pieces((*KINDS, *TWO)), 'debris.glass': (crumbs, 40, None)}
ROW = np.dtype([('kind', '<u4'), ('mesh', '<u4'), ('role', '<u4'), ('at', '<f4', 3), ('open', '<f4'), ('pad', '<u4')])


PIECES = ('body', 'fork', 'wheel_front', 'wheel_rear', 'stand', 'crank', 'pedal_left', 'pedal_right', 'shade')
NONE = 0xFFFFFFFF
TWOS = np.dtype([('kind', '<u4'), ('mesh', '<u4', 9), ('at', '<f4', (9, 3)), ('rake', '<f4'), ('lean', '<f4'), ('radius', '<f4'), ('mass', '<f4'),
                 ('seat', '<f4', 3), ('grip', '<f4', 3), ('peg', '<f4', 3), ('foot', '<f4', 3)])


def two_rows(number):
    """Level units about the ground between the wheels: x to the left, y up, z ahead. grip, peg and foot are the left ones."""
    out = np.zeros(len(TWO), TWOS)
    for r, kind in zip(out, TWO):
        p, s = cars.parts(kind, 1), cars.sockets(kind)
        r['kind'], r['mesh'] = number[kind], [number[f'{kind}.{k}'] if k in p else NONE for k in PIECES]
        r['at'] = [p[k][1] if k in p else (0, 0, 0) for k in PIECES]
        r['rake'], r['lean'], r['radius'], r['mass'] = np.radians(cars.MODELS[kind](1).rake), cars.LEAN.get(kind, 0.), s['axles'][0][1], cars.MASS[kind]
        r['seat'], r['grip'], r['peg'], r['foot'] = s['seat_driver'], s['grip_left'], s['peg_left'], s['foot']
    return out


def rows(number, kinds=None):
    """number: name -> place in pack.py's table of things."""
    out = []
    for kind in kinds or (*KINDS, *WORN):
        base = WORN.get(kind, kind)
        for k, (_, at, axis, turn) in cars.parts(base, 1).items():
            if k in ROLES:
                role = ROLES[k]
            else:
                _, i, side = k.split('_')
                role = 10+2*int(i)+(side == 'right')
            if role == 7:
                turn = math.degrees(math.asin(axis[1]))
            elif role in (1, 2, 3, 4):                         # below nought: hung at its rear edge
                turn = -turn if k.endswith('right') else turn
            out.append((number[kind], number[f'{base}.{k}'], role, at, turn if role in (1, 2, 3, 4) else abs(turn), 0))
    return np.array(out, ROW)


def seat(s):
    """The cushion under the driver, metres of the drawing turned to the game's: x to the right, y down."""
    x, y, z = s['seat_driver']
    return -x, -y, z


def definition(kind):
    name, base, drive, timbre, fast, pull = KINDS[kind]
    s = cars.sockets(kind)
    long, wide, tall = s['size']
    front = s['plate_front'][2]+30 if 'plate_front' in s else long/2
    rear = long-front
    x, y, z = seat(s)
    heavy = base == 'moorland90'
    grip = .95 if not heavy else .80
    own = OWN.get(kind, {})
    lines = [f'[vehicle km_{kind}]', f'name = {name}', f'base_def = {base}', 'level = 0', f'object = {140 if heavy else 139}', 'archetype = car', 'rarity = common',
             'lock_chance = 0', 'inherit_spawns = no', '', '[body]', f'half_width = {wide/2:.0f}', f'front = {front:.0f}', f'rear = {rear:.0f}', f'height = {tall:.0f}',
             f'clearance = {tall+200:.0f}', f'mass_kg = {s["mass"]}', f'camera_dist = {min(5200, 1500+long*.75):.0f}', '', '[handling]', f'drive = {drive}',
             f'top_speed = {220*fast:.0f}', f'reverse_speed = {min(48, 220*fast*.4):.0f}', f'accel = {4.4*pull:.2f}', f'brake = {7.2 if not heavy else 5.4}',
             f'steer_deg = {33 if long < 2600 else 40}', f'grip = {grip}', f'offroad_grip = {0 if not heavy else .1}', f'roll_deg = {5.8 if not heavy else 4.4}',
             f'pitch_deg = {4.2 if not heavy else 2.6}', f'susp_travel = {90 if not heavy else 80}', f'susp_stiff = {.25 if not heavy else .2}',
             f'kerb_climb = {180 if not heavy else 220}', '', '[engine]', f'timbre = {timbre}', f'redline_rpm = {6200 if not heavy else 3600}', '']
    for section, keys in own.items():
        a = next(i for i, l in enumerate(lines) if l.startswith('['+section))
        b = lines.index('', a)
        there = {l.split(' = ')[0]: a+1+i for i, l in enumerate(lines[a+1:b])}
        for k, v in keys.items():
            if k in there:
                lines[there[k]] = f'{k} = {v}'
        lines[b:b] = [f'{k} = {v}' for k, v in keys.items() if k not in there]
    axles = s['axles']
    a, b = axles[0], axles[-1]
    for n, sx, q, steers, driven in (('fl', -1, a, 'yes', drive == 'fwd'), ('fr', 1, a, 'yes', drive == 'fwd'), ('rl', -1, b, 'no', drive == 'rwd'), ('rr', 1, b, 'no', drive == 'rwd')):
        lines += [f'[wheel {n}]', f'pos = {sx*(q[3]-q[2]/2):.0f} {-q[1]:.0f} {q[0]:.0f}', f'radius = {q[1]:.0f}', f'rim_radius = {q[1]*.62:.0f}', f'steers = {steers}',
                  f'driven = {"yes" if driven else "no"}', '']
    # Where its lamps glow at night, and which of them a blow puts out. The bone numbers stay those of the base.
    tail = (-s['size'][1]*.40, 330., -rear+20.)
    head = (-s['size'][1]*.36, s['plate_front'][1]+110 if 'plate_front' in s else 300., front-30.)
    for n, k, d, sx in (('fl', 'headlamp', head, 1), ('fr', 'headlamp', head, -1), ('rl', 'taillamp', tail, 1), ('rr', 'taillamp', tail, -1)):
        lx, ly, lz = s.get(k+'_left', (-d[0], d[1], d[2]))
        lines += [f'[light {n}]', f'pos = {-sx*abs(lx):.0f} {-ly:.0f} {lz:.0f}', f'kind = {"headlight" if k == "headlamp" else "taillight"}', 'hp = 40', '']
    lines += ['[seat driver]', 'rider_set = car_pdp', f'pos = {x:.0f} {y:.0f} {z:.0f}', 'door = door_fr', 'alt_door = door_fl', f'entry_x = {wide/2+430:.0f}', f'entry_z = {z:.0f}', '']
    return '\n'.join(lines)


def check(kind, text):
    """The driver sits in the car: ahead of the rear axle, above the floor, on the right or in the middle."""
    a = text.index('[seat driver]')
    x, y, z = (float(v) for v in text[text.index('pos = ', a)+6:].split('\n')[0].split())
    s = cars.sockets(kind)
    if not (x >= -1 and -900 < y < -120 and s['axles'][-1][0] < z < s['size'][0]/2):
        raise ValueError(f'{kind}: the driver would sit at {x} {y} {z}')
    return text


def known():
    """The definitions a kind may start from: laras_home/vehicles_def."""
    here = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'vehicles_def')
    return {m for f in os.listdir(here) if f.endswith('.vehicle') for m in re.findall(r'^\[vehicle (\w+)\]', open(os.path.join(here, f), encoding='utf-8').read(), re.M)}


def write(path):
    wrong = {k: v[1] for k, v in KINDS.items() if v[1] not in known()}
    assert not wrong, f'no such definition to start from (the game would leave them out): {wrong}'
    text = '; 1\\trr_vehicles\\kingsmere.vehicle\n; Kingsmere\'s own vehicles, written by laras_home/city/drive.py from the drawings in cars.py. Do not edit.\n\n'
    text += '\n'.join(check(k, definition(k)) for k in KINDS)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    print(len(KINDS), 'kinds,', len(PARTS), 'parts')


if __name__ == '__main__':
    write(sys.argv[1])
