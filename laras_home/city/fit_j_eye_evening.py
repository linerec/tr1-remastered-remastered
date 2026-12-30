"""run.py fit_j_eye_evening OLD NEW. Local pools at night work stations."""
import sys
from pathlib import Path

import numpy as np
import addcar
from mesh import MAT, VERTEX
from pack import MESH, THING
from fit_s_night import world_of


M = 434
S = 1024
# Use only fittings on the fixed side of a machine. The travelling gear can be away.
# Name, kind, u v height check, lamp offset in east/up/north metres from the
# first point, reach in metres, colour and power, sample floor (u, v, metres).
WARM = (1., .74, .42)
WHITE = (1., .89, .69)
WORK = (.78, .90, 1.)
PLACES = [
    # Bell frame over the scaffold. Leave the riverside rail in silhouette.
    ('old_sally', 10, (163.617, 268.122, 29.00), (.45, 1.40, -.20),
     6., WARM, .57, (163.68, 267.86, 27.70)),
    # Stationary guide above the painter's cradle, on the street side.
    ('sea_scaffold', 2, (324.794, 84.938, .29), (.19, 10.36, 1.02),
     4.8, WHITE, .38, (325.37, 84.70, 9.67)),
    # The lit watch box, inside the open front above the shelf.
    ('sea_scaffold', 2, (324.794, 84.938, .29), (5.85, 11.35, -3.50),
     4.6, WARM, .49, (327.407, 84.554, 9.67)),
    # Chain house. Keep the outer turn unlit.
    ('sea_chain', 10, (327.662, 98.737, 18.14), (-.21, .91, -.32),
     6.4, WHITE, .64, (326.914, 98.237, 17.41)),
    # Flood clamped to the south scaffold standard at the twelfth floor.
    ('st_twelve', 0, (373.629, 360.261, 43.30), (1.01, 1.95, -1.50),
     7.8, WORK, .96, (373.649, 360.053, 43.25)),
    # Quayside pickup, under the stay where the block comes to rest.
    ('dq_hook', 3, (465.378, 182.854, 5.95), (.43, -.16, .06),
     10.8, WORK, 1.22, (465.45, 182.85, 0.)),
    # Under the existing green winding beam. Keep the vent in shadow.
    ('weir_shift', 2, (52.115, 268.237, .21), (-.65, 22.50, -.10),
     7.2, WHITE, .73, (51.53, 268.15, 20.32)),
]


def road(head, sec, rows):
    """Every tall road lantern of the town: its light belongs into its glass, not 1.4 m beside it."""
    names = sec[b'PNAM'].decode().split('\0')
    if 'lamp_double' not in names:
        return 0
    kind = head[3] + names.index('lamp_double')
    poles = np.frombuffer(sec[b'THNG'], THING)
    poles = poles[(poles['mesh'] == kind) & (poles['far'] > 0)]
    mesh = np.frombuffer(sec[b'MESH'], MESH)[kind]
    a, n = int(mesh['first'][0]), int(mesh['count'][0])
    used = np.unique(np.frombuffer(sec[b'INDX'], '<u4')[a:a+n])
    vertices = np.frombuffer(sec[b'VERT'], VERTEX)[used + int(mesh['base'])]
    glass = vertices['p'][vertices['m'] == MAT['lamp']].astype(float)*mesh['scale']
    if not len(glass) or np.min(glass[:, 2]) < 0:
        print('Skip changed road lantern')
        return 0
    centre = (glass.min(axis=0)+glass.max(axis=0))/2
    print('Road lantern local centre', centre.round(2))
    changed = 0
    for pole in poles:
        u, v = pole['p'][::2]/S
        if pole['scale'] != 4096:
            continue
        # Original sodium pool from kingsmere.py. Leave any later refit alone.
        old = world_of(pole, (0, 3800, 1.3*S))
        match = ((np.linalg.norm(rows[:, :3]-old, axis=1) < .08*M) &
                 (rows[:, 7] > 0) & np.isclose(rows[:, 3], 11000) &
                 np.isclose(rows[:, 4:7], (1., .50, .09)).all(axis=1))
        if np.count_nonzero(match) != 1:
            continue
        lantern = world_of(pole, centre)
        distance = np.linalg.norm(rows[match, :3]-lantern)/M
        if crowded(rows, np.flatnonzero(match)[0], lantern):
            print('Pole %.3f %.3f left where it is, its square is full' % (u, v))
            continue
        rows[match, :3] = lantern
        changed += 1
    return changed


def crowded(rows, k, where):
    """Would the light reach into an eight-block square that already has its 23 lamps?"""
    cell, reach = 8*S, float(rows[k, 3])
    new = rows.copy()
    new[k, :3] = where
    for i in range(int((where[0]-reach)/cell), int((where[0]+reach)/cell)+1):
        for j in range(int((where[2]-reach)/cell), int((where[2]+reach)/cell)+1):
            n = []
            for lamps in (rows, new):
                d = np.maximum(0, np.abs(lamps[:, [0, 2]]-cell*np.array([i+.5, j+.5]))-cell/2)
                n.append(np.count_nonzero(np.sum(d*d, axis=1) <= lamps[:, 3]**2))
            if n[1] > 23 and n[1] > n[0]:
                return True
    return False


def pool(rows, sample):
    """Estimate direct incident light on an upward face at full night.
    Same positive-lamp cone as city_harbour_night. No shading or reflections.
    """
    u, v, h = sample
    d = rows[:, :3].astype(float) - [u*S, h*M, v*S]
    r2 = np.sum(d*d, axis=1)
    k = np.maximum(0., 1 - r2/np.maximum(1., rows[:, 3]**2))
    up = d[:, 1]/np.sqrt(r2+1)
    t = np.clip((up+.2)/.62, 0, 1)
    strength = (k**3*t*t*(3-2*t)*np.maximum(0., rows[:, 7])*1.35 /
                (1+r2/1180**2))
    return 2.75*np.sum(strength*np.maximum(0., up)*(rows[:, 4:7] @ [.213, .715, .072]))


def main(src, dst):
    if src.resolve() == dst.resolve():
        raise ValueError('Use a separate output directory')
    head, order, sec = addcar.load(src/'city.trc')
    lamps = np.frombuffer(sec[b'LAMP'], '<f4').reshape(-1, 8)
    points = np.frombuffer(sec[b'TPTS'], '<f4').reshape(-1, 4)
    toys = np.frombuffer(sec[b'TOYS'], np.dtype(dict(
        names=['name', 'kind', 'first'], formats=['S20', '<u2', '<u4'],
        offsets=[0, 20, 24], itemsize=96)))
    result = lamps.copy()
    shifted = road(head, sec, result)
    for name, kind, where, offset, reach, rgb, power, sample in PLACES:
        matches = toys[(toys['name'] == name.encode()) & (toys['kind'] == kind)]
        u, v, h = where
        centre = np.array([u*S, h*M, v*S])
        here = points[matches['first'], :3]
        here = here[np.linalg.norm(here-centre, axis=1) < .08*M]
        if len(here) != 1:
            print('Skip missing or moved fixture', name, where)
            continue
        p = here[0] + np.array(offset)*M
        if np.any(np.linalg.norm(result[:, :3]-p, axis=1) < .35*M):
            print('Already lit', name, offset)
            continue
        # Keep the 23 lamp slots in each affected eight-block square.
        x, _, z = p
        cell = 8*S
        row = np.array([[*p, reach*M, *rgb, power]], dtype='<f4')
        new = np.concatenate([result, row])
        for i in range(int((x-reach*M)/cell), int((x+reach*M)/cell)+1):
            for j in range(int((z-reach*M)/cell), int((z+reach*M)/cell)+1):
                d = np.maximum(0, np.abs(new[:, [0, 2]]-cell*np.array([i+.5, j+.5]))-cell/2)
                inside = np.sum(d*d, axis=1) <= new[:, 3]**2
                if inside[-1] and np.count_nonzero(inside) > 23:
                    raise ValueError(f'Crowded light cell at {name} {i} {j}')
        result = new
        print(name, 'lamp', *(p / [S, M, S]).round(3), 'floor', sample)
    print('Moved', shifted, 'added', len(result)-len(lamps))
    if not shifted and len(result) == len(lamps):
        print('No changes')
        return
    for name, *_, sample in PLACES:
        print('%-16s %s %.3f -> %.3f' % (name, sample, pool(lamps, sample), pool(result, sample)))
    print('LAMP', len(lamps), '->', len(result))
    sec[b'LAMP'] = result.tobytes()
    dst.mkdir(exist_ok=True, parents=True)
    addcar.save(str(dst/'city.trc'), head, order, sec)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
