"""run.py fit_loose OLD_FOLDER NEW_FOLDER. No city generator and no changes to the other banks.

THNG still draws the individual sleeping objects. LOOS gives their meshes to
city_loose.cpp instead of BODY. Thus the normal viewer sees exactly the same street.
"""
import json
import math
from collections import Counter
from pathlib import Path
from random import Random
import sys

import numpy as np

import addcar
import bodies
import loose_things
from kit import M
from pack import THING, CHNK, MESH, VERTEX

# mesh and alternate are prop numbers, not THNG indices. yaw and scale live on THNG.
ROW = np.dtype([('mesh', '<u4'), ('kind', '<u4'), ('radius', '<f4'), ('half', '<f4'), ('mass', '<f4'), ('alternate', '<i4')])
KINDS = 'bag carton crate bottle can cone bin bucket pot bundle football chair board milkcrate fruit paper table'.split()
PRICE = dict(bag=3.2, carton=1.2, crate=11, bottle=.38, can=.081, cone=2.7, bin=9, bucket=1.6, pot=2.2,
             bundle=2.4, football=.43, chair=4.8, board=6.8, milkcrate=2.5, fruit=.16, paper=.04, table=15)

# The loose furniture. A football stadium, a railing, a hanging paint tin or a
# planter filled with a hundredweight of earth must not match by substring.
SINGLE = {
    'crate': 'crate', 'grip_crate_0': 'crate', 'wheelie': 'bin', 'cone': 'cone',
    'nod_tin_box': 'can', 'nod_ball_print': 'football', 'nod_exercise_book': 'bundle',
    'grip_football_0': 'football', 'grip_watering_can_0': 'bucket', 'grip_deckchair_0': 'chair',
    'grip_violin_case_0': 'crate', 'plot_chair': 'chair',
    **{'high_'+n: v for n, v in dict(football='football', chair='chair', chalk='board', cone='cone',
        crate='crate', bucket='bucket', paint='bucket', scuttle='bucket', wicker='bucket',
        bouquet='pot', roses='pot', dustbin='bin', paper='paper', wrapper='paper', cup='can',
        flat_box='carton', parcel='carton', bowl='pot', table='table').items()}
}
GROUP = {'bags', 'high_bags', 'high_stack', 'grip_bins_0', 'high_carton', 'nod_plain_box', 'nod_oranges',
         'nod_bottle_row', 'nod_tins', 'high_milk', 'high_empties', 'grip_paint_tins_0', 'cafe',
         'nod_twelve_chairs', 'nod_rail_chairs', 'nod_plant_lawn'}
EXTRA = {'tin': 'can', 'bottle': 'bottle', 'milk': 'bottle', 'milkcrate': 'milkcrate', 'bundle': 'bundle',
         'paint': 'bucket', 'paper': 'paper', 'carton': 'carton', 'pot': 'pot', 'fruit': 'fruit',
         'bin0': 'bin', 'bin1': 'bin', 'chair': 'chair', 'bent': 'chair', 'table': 'table',
         'planted': None, 'drinks': 'carton', 'carrier': 'paper'}


def append_models(head, sec):
    keys = [p+str(style)+str(s) for p in ('sack', 'torn') for style in range(4) for s in (0, 1)] + list(EXTRA)
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    new = np.zeros(len(keys), MESH)
    last = head[4]
    vertices, triangles = [sec[b'VERT']], [sec[b'INDX']]
    nv, ni = len(vertices[0])//16, len(triangles[0])//4
    for name, m in zip(keys, new):
        m['base'] = base = nv
        m['scale'] = 1/16
        if name.startswith(('sack', 'torn')):
            m['flags'] = 0x40000000       # press and neck lag in the moving pass of city_shaders.h
        m['near'] = (6600, 34000, 0)
        for lod in (0, 1):
            v, t, _ = loose_things.model(name, lod == 0).finish(1/16)
            m['first'][lod], m['count'][lod] = ni, len(t)
            if not lod:
                p = v['p'].astype(float)/16
                m['c'], m['r'] = (p.min(0)+p.max(0))/2, np.linalg.norm(np.ptp(p, axis=0))/2
            vertices.append(v.tobytes())
            triangles.append((t+np.uint32(nv-base)).tobytes())
            nv, ni = nv+len(v), ni+len(t)
        m['first'][2], m['count'][2] = m['first'][1], m['count'][1]
    sec[b'VERT'], sec[b'INDX'] = b''.join(vertices), b''.join(triangles)
    sec[b'MESH'] = np.concatenate((mesh[:last], new, mesh[last:])).tobytes()
    sec[b'BODY'] += bytes(len(keys)*bodies.BODY.itemsize)
    sec[b'PNAM'] += b''.join(('street_loose_'+n+'\0').encode() for n in keys)
    head[4] += len(keys)
    return {k: last+i for i, k in enumerate(keys)}


def ground(sec):
    h = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
    road = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)
    def at(x, z):
        i, j = (int(min(1023, max(0, a//512))) for a in (x, z))
        u, v = x/512-i, z/512-j
        deck = ((1-u)*h[i, j]+u*h[i+1, j])*(1-v)+((1-u)*h[i, j+1]+u*h[i+1, j+1])*v
        return deck-(48 if road[int(x/256), int(z/256)] & 8 else 0)
    return at


def unbolt(sec, at):
    # The paired bins and the climbing crates each had a tread, not a BODY.
    # Require matching footprint, height AND location before releasing one.
    plat = np.frombuffer(sec[b'PLAT'], '<f4').reshape(-1, 12)
    keep = np.ones(len(plat), bool)
    centre = (plat[:, :3]+plat[:, 3:6])*.5
    removed = Counter()
    for x, y, z, box in at:
        group = 'crate' if box else 'bin'
        nearby = (np.abs(centre[:, 0]-x) < 202) & (np.abs(centre[:, 2]-z) < 202)
        shape = (plat[:, 6] == (156 if box else 125)) & (np.abs(centre[:, 1]-plat[:, 7]-y) < 2)
        thick = [300] if box else [.86*M, 1.05*M]
        gone = nearby & shape & np.isin(plat[:, 7], np.array(thick, 'f4'))
        removed[group] += int((keep & gone).sum())
        keep[gone] = False
    sec[b'PLAT'] = plat[keep].tobytes()
    print('Removed treads', dict(removed))


def refit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('two distinct folders required')
    head, order, sec = addcar.load(old/'city.trc')
    new.mkdir(exist_ok=True, parents=True)
    dst = str(new/'city.trc')
    finds = old/'finds.json'
    if b'LOOS' in sec:
        addcar.save(dst, head, order, sec)
        if finds.exists():
            (new/'finds.json').write_bytes(finds.read_bytes())
        print('Already fitted', len(sec[b'LOOS'])//ROW.itemsize, 'models')
        return
    names = sec[b'PNAM'].decode().split('\0')[:-1]
    first = head[3]
    assert len(names) == head[4]-first
    models = append_models(head, sec)
    th = np.frombuffer(sec[b'THNG'], THING).copy()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(models)
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    verts = np.frombuffer(sec[b'VERT'], VERTEX)
    index = np.frombuffer(sec[b'INDX'], '<u4')
    body = np.frombuffer(sec[b'BODY'], bodies.BODY).copy()
    at = ground(sec)
    added, treads, roles = [], [], {}
    found, result, kept = Counter(), Counter(), Counter()
    for key, number in models.items():
        roles[number] = EXTRA.get(key, 'bag')
    for t in th:
        mi = int(t['mesh'])
        n = names[mi-first].split('.')[0]
        if t['far'] <= 0:
            continue
        if n in ('bench', 'bin_street', 'high_bin'):
            body[mi-first]['kind'] = bodies.FIXED
            kept[n] += 1
        if n not in GROUP and n not in SINGLE and n != 'newsstand':
            continue
        found[n] += 1
        a = int(t['yaw'])*math.tau/65536
        scale = float(t['scale'])/4096
        x, y, z = map(float, t['p'])
        if n in ('grip_crate_0', 'grip_bins_0'):
            treads.append((x, y, z, n == 'grip_crate_0'))
        pieces = []
        def put(tag, dx=0., dz=0., dy=0., yaw=0., size=1., pavement=False):
            q = t.copy()
            number = models[tag] if isinstance(tag, str) else tag
            q['mesh'] = number
            q['yaw'] = (int(t['yaw'])+round(yaw*65536/360)) & 65535
            q['scale'] = round(4096*scale*size)
            u = x+M*scale*(math.cos(a)*dx+math.sin(a)*dz)
            v = z+M*scale*(math.sin(a)*dx-math.cos(a)*dz)
            base = at(u, v) if pavement and abs(y-at(x, z)) < 110 else y
            q['p'] = (u, base+dy*M*scale, v)
            if isinstance(tag, str):
                q['tint'] = 0xffffffff
                q['far'] = min(t['far'], 34000)
            if q['flags'] & 8192:
                q['seed'] = int(q['seed']) | (1 << 24)
            pieces.append(q)
            if roles[number]:
                result[roles[number]] += 1
            return (float(q['p'][1])-y)/(M*scale)
        if n in SINGLE:
            roles[mi] = SINGLE[n]
            put(mi, pavement=n in ('grip_crate_0', 'crate', 'wheelie'))
        elif n == 'newsstand':
            put('bundle', .87, 1.49, yaw=-7, pavement=True)
            added.extend(pieces)
            continue
        elif n in ('bags', 'high_bags'):
            rng = Random(int(t['seed']))
            if n == 'high_bags':
                put('sack00', -.224, -.048, yaw=33, size=.89, pavement=True)
                put('sack11', .21, .05, yaw=171, size=.89, pavement=True)
            else:
                # Three touching bases, a smaller fourth lying in the hollow.
                bottom = []
                for j, (dx, dz) in enumerate(((-.252, .124), (.22, .152), (.017, -.254))):
                    style = (0, 3, 1 if rng.random() < .7 else 0)[j]
                    slack = int(j == 1 or (j == 2 and rng.random() < .45))
                    bottom.append(put(f'sack{style}{slack}', dx, dz, yaw=rng.uniform(-180, 180), pavement=True))
                put('sack21' if rng.random() < .52 else 'sack01', .014, -.016, max(bottom)+.331, rng.uniform(-180, 180), .9)
                if math.hypot(x/1024-188.693, z/1024-97.598) < .1:
                    print('112149-446', [(list(map(int, q['p'])), int(q['mesh'])) for q in pieces])
        elif n in ('high_carton', 'nod_plain_box'):
            put('carton')
        elif n == 'grip_bins_0':
            put('bin0', -.41, pavement=True)
            put('bin1', .38, pavement=True)
        elif n == 'grip_paint_tins_0':
            for dx in (0., -.28, .28):
                put('paint', dx)
        elif n == 'nod_oranges':
            put('carrier')
            r = Random(2)
            for i in range(11):
                az, d = r.uniform(-.9, 1.), .2+1.6*(i/11)**1.4
                put('fruit', d*math.sin(az), d*math.cos(az), size=.95+.09*r.random(), pavement=True)
        elif n == 'nod_plant_lawn':
            put('planted')
            put('pot', .42, .08, yaw=30, pavement=True)
            put('drinks', -.36, .12, yaw=18, pavement=True)
        elif n == 'nod_bottle_row':
            for i in range(12):
                put('bottle', -.95+.175*(i//2), .1*(i%2), size=.82, yaw=i*73, pavement=True)
        elif n == 'nod_tins':
            for j in range(4):
                for i in range(8-j):
                    put('tin', -.36+.09*i+.045*j, .006*math.sin(i), .111*j, i*123)
            for dx, dz in ((.42, .12), (.52, -.02), (-.46, .14), (.36, .22)):
                put('tin', dx, dz, yaw=dx*391)
        elif n in ('high_milk', 'high_empties'):
            put('milkcrate')
            for i in range(12):
                put('milk' if n == 'high_milk' else 'bottle', (i%4-1.5)*.115, (i//4-1)*.111, .024, i*27)
        elif n == 'cafe':
            put('table')
            for b in (20, 200):
                put('bent', -.667*math.sin(math.radians(b)), -.667*math.cos(math.radians(b)), yaw=b, pavement=True)
        elif n == 'high_stack':
            k = next(i+first for i, key in enumerate(names) if key.startswith('high_chair.'))
            roles[k] = 'chair'
            for j in range(4):
                put(k, dz=-j*.03, dy=j*.089)
        elif n == 'nod_twelve_chairs':
            for i in range(11):
                put('chair', -1.2+.62*(i%5)+(.3 if i>9 else 0), -.55-.62*(i//5), yaw=8*math.sin(i), pavement=True)
            put('chair', .15, 1.35, yaw=177, pavement=True)
        elif n == 'nod_rail_chairs':
            for i in range(5):
                put('bent', -1.4+.7*i, .6, yaw=176+i*37%9, pavement=True)
            for dx, dz, b in ((-1.4, -.4, 150), (-.6, -.5, 230), (.2, -.15, 172), (.9, -.45, 100), (1.6, .0, 160)):
                put('bent', dx, dz, yaw=b, pavement=True)
        th_row = pieces[0]
        for field in THING.names:
            t[field] = th_row[field]
        added.extend(pieces[1:])

    unbolt(sec, treads)
    # Retain the old order within each chunk and keep the unchunked vehicle pool last.
    extra = np.array(added, THING)
    cell = np.clip((extra['p'][:, [0, 2]]/32768).astype(int), 0, 15)
    ids = np.repeat(np.arange(256), chunks['things'][:, 1])
    ids = np.r_[ids, np.full(len(th)-len(ids), 256), cell[:, 0]*16+cell[:, 1]]
    perm = np.argsort(ids, kind='stable')
    remap = np.argsort(perm)[:len(th)]
    edges = np.searchsorted(ids[perm], np.arange(257))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    table = np.concatenate((th, extra))[perm]
    assert np.array_equal(table[remap], th)
    sec[b'THNG'], sec[b'CHNK'] = table.tobytes(), chunks.tobytes()
    for tag, stride, col in ((b'ROOM', 21, -1), (b'HOLD', 12, 10)):
        if tag not in sec:
            continue
        data = np.frombuffer(sec[tag], '<u4').copy().reshape(-1, stride)
        refs = data[:, col]
        bit = 1 << 31 if tag == b'HOLD' else 0
        active = (refs >= bit) & (refs != 0xffffffff)
        refs[active] = remap[refs[active]-bit]+bit
        sec[tag] = data.tobytes()
    if finds.exists():
        records = json.loads(finds.read_text(encoding='utf8'))
        for f in records:
            f['thing'] = int(remap[f['thing']])
        (new/'finds.json').write_text(json.dumps(records, indent=2)+'\n', encoding='utf8', newline='\n')

    del roles[models['planted']]
    rows = []
    for number, kind in sorted(roles.items()):
        m = mesh[number]
        idx = index[int(m['first'][0]):int(m['first'][0])+int(m['count'][0])]
        p = verts[idx+m['base']]['p'].astype(float)*m['scale']
        w, h, d = np.ptp(p, axis=0)/2
        radius = max(8, .5*(w+d))
        mass = PRICE[kind]
        alt = -1
        if kind == 'bag':
            key = next(n for n, j in models.items() if j == number)
            slack = int(key[-1])
            radius = (105, 105, 86, 106)[int(key[-2])]*(.92 if slack else 1.)
            h = 0
            mass *= .6 if slack else 1
            if key.startswith('sack'):
                alt = models['torn'+key[4:]]-first
        elif kind in ('football', 'fruit'):
            radius, h = h, 0
        elif kind == 'cone':
            radius = 69
        elif kind == 'board':
            radius = min(radius, 130)
        elif kind == 'paper':
            h = max(3, h)
        rows.append((number-first, KINDS.index(kind), radius, h, mass, alt))
        body[number-first] = np.zeros((), bodies.BODY)
    sec[b'BODY'] = body.tobytes()
    sec[b'LOOS'] = np.array(rows, ROW).tobytes()
    order.append((b'LOOS', ROW.itemsize))
    print('Found', dict(sorted(found.items())))
    print('Fixed', dict(kept))
    print('Single bodies', sum(result.values()), dict(sorted(result.items())))
    assert sum(result.values()) == int(np.isin(table['mesh'], list(roles)).sum())
    addcar.save(dst, head, order, sec)


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))
