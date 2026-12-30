"""Read the fitted file back. python -B -I run.py street_check OLD.trc NEW.trc [TABLE.md]"""
from collections import defaultdict
from pathlib import Path
import math
import sys

import numpy as np
from shapely.geometry import Point, LineString

import addcar
import bodies
from dress import PREFIX, LOOSE
from kit import M
from mesh import VERTEX
from pack import CHNK, MESH, THING
from street_dress import EDGE, Street, local, frame, patch


def verify(old, new):
    a, order, s = addcar.load(old)
    b, order2, t = addcar.load(new)
    assert order == order2 and a[:4] == b[:4] and a[5:] == b[5:]
    for tag, _ in order:
        if tag in (b'CHNK', b'THNG', b'ROOM', b'MESH'):
            continue
        if tag in (b'VERT', b'INDX', b'PNAM', b'BODY', b'PART'):
            assert t[tag].startswith(s[tag]), tag
        else:
            assert t[tag] == s[tag], tag
    meshes = np.frombuffer(t[b'MESH'], MESH)
    assert np.r_[meshes[:a[4]], meshes[b[4]:]].tobytes() == s[b'MESH']
    things = np.frombuffer(t[b'THNG'], THING)
    assert things[things['mesh'] < a[4]].tobytes() == s[b'THNG']
    orig = np.frombuffer(s[b'THNG'], THING)
    if b'ROOM' in t:
        r, q = (np.frombuffer(data[b'ROOM'], '<i4').reshape(-1, 21) for data in (s, t))
        assert np.array_equal(r[:, :20], q[:, :20])
        assert np.array_equal(r[:, 20] < 0, q[:, 20] < 0)
        assert orig[r[:, 20][r[:, 20] >= 0]].tobytes() == things[q[:, 20][q[:, 20] >= 0]].tobytes()
    c = np.frombuffer(t[b'CHNK'], CHNK).copy()
    chunks = np.frombuffer(s[b'CHNK'], CHNK)
    assert np.array_equal(c['mesh'], chunks['mesh']+(b[4]-a[4]))
    start = 0
    for i, (p, n) in enumerate(c['things']):
        assert p == start
        start += int(n)
        points = np.clip((things[p:p+n]['p'][:, [0, 2]]/32768).astype(int), 0, 15)
        assert (points@np.array([16, 1]) == i).all()
    assert len(things)-start == len(orig)-chunks['things'][:, 1].sum()
    c['mesh'], c['things'] = chunks['mesh'], chunks['things']
    assert c.tobytes() == chunks.tobytes()
    print('All', len(order), 'sections accounted for. Room plugs, chunk spans and original rows agree.')
    return b, t, a[4]


def hours(q):
    if not q['flags']&8192:
        return 'all'
    seed = int(q['seed'])
    a, b, m = seed&31, seed >> 5&31, seed >> 10&15
    when = [] if a == b else ['%02d:%02d–%02d:%02d'%(a, 30*(seed >> 22&1), b, 30*(seed >> 23&1))]
    if m:
        when.append('December' if m == 12 else 'month '+str(m))
    if seed&1 << 19:
        when.append('wet')
    if seed&1 << 21:
        when.append('dry')
    return ' '.join(when)


def check(old, new, table=None):
    h, s, first = verify(old, new)
    street = Street(h, s)
    kinds = s[b'PNAM'].decode().split('\0')[:-1]
    models = np.frombuffer(s[b'MESH'], MESH)
    rows = np.frombuffer(s[b'THNG'], THING)
    body = np.frombuffer(s[b'BODY'], bodies.BODY)
    parts = np.frombuffer(s[b'PART'], bodies.PART)
    verts = np.frombuffer(s[b'VERT'], VERTEX)
    ix = np.frombuffer(s[b'INDX'], '<u4')
    assert len(kinds) == h[4]-h[3] == len(body)
    names = defaultdict(list)
    count = defaultdict(list)
    triangles = 0
    for i in range(first, h[4]):
        mesh = models[i]
        name = kinds[i-h[3]]
        assert name.startswith(PREFIX)
        name = name[len(PREFIX):].split('.')[0]
        assert min(mesh['count']) > 0 and len(set(mesh['first'])) == 3
        triangles += int(mesh['count'].sum())//3
        names[name].append(mesh['count']//3)
        q = body[i-h[3]]
        if name in LOOSE:
            assert q['kind'] == bodies.LOOSE
        if q['kind']:
            j = parts[q['first']:][:q['parts']]
            assert len(j) and (j['half'] > 0).all() and abs(j['share'].sum()-1) < .0001
    ground = []
    clearance = 100.
    kerb = depth = 0.
    low = 0
    # Check surface objects down to paper and chalk marks. Test low wall and sill
    # fittings against the same keep-outs, allowing for the ground below each.
    wall = set('downpipe bell post_slot alarm plaque cable hydrant letterbox dish street_plate lamp meter_box clock '
               'flag crank football washing net wreath window_box basket vent cup key note pretzel scissors fish wire pennants headline'.split())
    furniture = set('phone tree bin notice pillar grit finger trolley bicycle stripped fountain meter seat stand planter trough bollard news'.split())
    fronts = [LineString([p+frame(a)[0]*u for u in (-w/2, w/2)]) for p, a, w, *_ in street.shops]
    failures = []
    for row in rows[rows['mesh'] >= first]:
        i = row['mesh']
        name = kinds[i-h[3]][len(PREFIX):].split('.')[0]
        count[name].append(hours(row))
        mesh = models[i]
        assert row['far'] > 0
        p = local(row['p'][[0, 2]].astype(float)/1024)
        assert EDGE.covers(Point(p))
        ind = ix[mesh['first'][0]:][:mesh['count'][0]]
        xyz = verts[mesh['base']+ind]['p'].astype(float)*float(mesh['scale'])/M
        if name in ('tree', 'finger'):
            xyz = xyz[xyz[:, 1] < 2.2]
        x, z = xyz[:, [0, 2]].min(0)
        r, t = xyz[:, [0, 2]].max(0)
        area = patch(p, row['yaw']*(math.tau/65536), (x, z, r, t))
        if name in wall:
            if row['p'][1]/M+xyz[:, 1].min() < street.ground(p)[0]+2.2:
                low += 1
                for key, shape in street.limits.items():
                    if shape.intersects(area):
                        failures.append((name, key))
            continue
        if not street.paving.covers(area):
            failures.append((name, 'paving'))
        clearance = min(clearance, area.distance(street.lines))
        for key, shape in street.limits.items():
            if shape.intersects(area):
                failures.append((name, key))
        for q, other, period in ground:
            if area.intersects(q) and {period, hours(row)} != {'08:30–17:30', '17:30–05:00'}:
                failures.append((name, other, 'overlap'))
        if name in furniture|{'cone'} and not (name == 'trolley' and (int(row['seed'])&31) == 17):
            kerb = max(kerb, area.distance(street.paving.boundary))
            if kerb > .4:
                failures.append((name, 'kerb'))
        elif name in LOOSE:
            depth = max(depth, min(max(line.distance(Point(v)) for v in area.exterior.coords) for line in fronts))
            if depth > .9:
                failures.append((name, 'front'))
        ground.append((area, name, hours(row)))
    total = sum(map(len, count.values()))
    print(total, 'things,', len(ground), 'ground footprints, minimum walk offset %.3f m'%clearance)
    print(low, 'low fittings checked, maximum kerb gap %.3f m, shop depth %.3f m'%(kerb, depth))
    print(len(names), 'kinds,', h[4]-first, 'meshes,', triangles, 'triangles')
    assert set(count) == set(names) and 70 <= len(names) <= total <= 900 and triangles <= 2500000
    assert not failures, failures
    lines = ['| Kind | Near | Middle | Far | Placed | When |', '|---|---:|---:|---:|---:|---|']
    for n in sorted(names):
        line = [n.replace('_', ' ')]
        for vals in zip(*names[n]):
            line.append(str(min(vals)) if min(vals) == max(vals) else f'{min(vals)}–{max(vals)}')
        when = ', '.join(sorted(set(count[n]))) if n != 'headline' else '12:00–20:00, one edition per month'
        lines.append('| '+' | '.join(line+[str(len(count[n])), when])+' |')
    if table:
        Path(table).write_text('\n'.join(lines)+'\n', encoding='utf8', newline='\n')
    print('Clear of walks, roads, doors, cast, mission, stalls, lamp baskets and annual boards.')


if __name__ == '__main__':
    check(*sys.argv[1:])
