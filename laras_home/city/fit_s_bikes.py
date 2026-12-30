"""run.py fit_s_bikes OLD NEW. Refit only the TWOS fleet and its parking in a finished town."""
import json
import math
from pathlib import Path
from random import Random
import struct
import sys
from collections import Counter

import numpy as np
from scipy.spatial import cKDTree
from shapely import STRtree
from shapely.geometry import LineString, Polygon, Point

import addcar
import bodies
import cars
import cars_two
import drive
from fit_loose import ground
from pack import THING, CHNK, MESH, VERTEX
from mesh import Mesh

STYLES = ('bicycle', 'shopper', 'trail', 'club', 'post', 'junior')
POWER = ('motorcycle', 'moped')
DRESS = ('high_bicycle', 'high_stripped')
TURN = dict(bicycle=9, shopper=-13, trail=11, club=-8, post=7, junior=-12, motorcycle=8, moped=-9)


def models(h, s, names):
    first, end = h[3:5]
    old = np.frombuffer(s[b'MESH'], MESH).copy()
    body = np.frombuffer(s[b'BODY'], bodies.BODY)
    rows = list(np.frombuffer(s[b'TWOS'], drive.TWOS).copy())
    more, extra = [], []
    vv, ii = [s[b'VERT']], [s[b'INDX']]
    nv, ni = len(vv[0])//VERTEX.itemsize, len(ii[0])//4

    def put(name, pair, source):
        nonlocal nv, ni
        m = old[first+names.index(source)].copy()
        scale = 1/16
        m['base'], m['scale'] = nv, scale
        for j, model in enumerate(pair):
            v, i = model.finish(scale)[:2]
            m['first'][j], m['count'][j] = ni, len(i)
            if not j:
                p = v['p'].astype(float)*scale
                m['c'], m['r'] = (p.max(0)+p.min(0))/2, np.linalg.norm(np.ptp(p, axis=0))/2
            vv.append(v.tobytes())
            ii.append((i+np.uint32(nv-m['base'])).tobytes())
            nv, ni = nv+len(v), ni+len(i)
        m['first'][2], m['count'][2] = m['first'][1], m['count'][1]
        if name in names:
            old[first+names.index(name)] = m
        else:
            names.append(name)
            more.append(m)
            extra.append(body[names.index(source)])
        return names.index(name)

    for n in POWER+STYLES:
        src = n if n in POWER else 'bicycle'
        style = {'bicycle':'roadster', 'junior':'trail'}.get(n, n)
        pair = [cars_two.TWO[n](i) if n in POWER else cars_two.bicycle(i, style) for i in (0, 1)]
        k = put(n, [cars_two.parked(c, TURN[n]) for c in pair], src)
        if n == 'junior':       # static, scaled with its body, not for an adult to ride
            continue
        row = next(q for q in rows if names[q['kind']] == src)
        if src != n:
            row = row.copy()
            rows.append(row)
        row['kind'] = k
        for key, socket in [('grip','grip_left'), ('foot','foot')]:
            row[key] = np.array(pair[0].sockets[socket])*cars_two.MM
        for i, piece in enumerate(drive.PIECES):
            if piece != 'body' and piece not in pair[0].loose:
                continue
            def part(c):
                if piece == 'body':
                    return c.frame()
                m, at = c.loose[piece]
                return Mesh().add(m, -at*cars_two.MM)
            row['mesh'][i] = put(n+'.'+piece, list(map(part, pair)), src+'.'+piece)
    put('cycle_lid', [cars_two.helmet(i) for i in (0, 1)], 'motorcycle.body')
    put('cycle_box', [cars_two.hot_box(i) for i in (0, 1)], 'moped.body')
    import street_things as street

    class Hoop(street.StreetKit):
        # Separate the hoop from the pedal envelope and lengthen the lock to match.
        def rod(self, m, r, *points):
            if m == street.IRON and r == .029 or m == street.GOLD:
                points = [(x, y, z-.066 if z < -.1 else z) for x,y,z in points]
            super().rod(m, r, *points)

    for i, n in enumerate(names):
        if n.split('.')[0] in DRESS:
            pair = [Hoop(j, i) for j in (0, 1)]
            for model in pair:
                street.wheels(model, n.split('.')[0][5:])
            put(n, pair, n)
            old[first+i]['flags'] |= 4     # use the same ground basis as the other parked ones
    h[4] += len(more)
    ch = np.frombuffer(s[b'CHNK'], CHNK).copy()
    ch['mesh'] += len(more)
    s[b'CHNK'] = ch.tobytes()
    s[b'MESH'] = np.concatenate([old[:end], np.array(more, MESH), old[end:]]).tobytes()
    s[b'BODY'] += np.array(extra, bodies.BODY).tobytes()
    s[b'PNAM'] = b''.join(n.encode()+b'\0' for n in names)
    s[b'TWOS'] = np.array(rows, drive.TWOS).tobytes()
    s[b'VERT'], s[b'INDX'] = b''.join(vv), b''.join(ii)


def append(s, th, added, old, new):
    # fit_loose's stable merge. References in the city and in the finds book follow the same permutation.
    chunks = np.frombuffer(s[b'CHNK'], CHNK).copy()
    extra = np.array(added, THING)
    ids = np.repeat(np.arange(len(chunks)), chunks['things'][:, 1])
    cell = np.clip((extra['p'][:, [0, 2]]/32768).astype(int), 0, 15)
    ids = np.r_[ids, np.full(len(th)-len(ids), len(chunks)), cell[:, 0]*16+cell[:, 1]]
    perm = np.argsort(ids, kind='stable')
    remap = np.argsort(perm)[:len(th)]
    edges = np.searchsorted(ids[perm], np.arange(len(chunks)+1))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    table = np.concatenate((th, extra))[perm]
    assert np.array_equal(table[remap], th)
    s[b'THNG'], s[b'CHNK'] = table.tobytes(), chunks.tobytes()
    for tag, stride, col in ((b'ROOM', 21, -1), (b'HOLD', 12, 10)):
        if tag in s:
            data = np.frombuffer(s[tag], '<u4').copy().reshape(-1, stride)
            refs = data[:, col]
            bit = 1 << 31 if tag == b'HOLD' else 0
            active = (refs >= bit) & (refs != 0xffffffff)
            refs[active] = remap[refs[active]-bit]+bit
            s[tag] = data.tobytes()
    if (old/'finds.json').exists():
        records = json.loads((old/'finds.json').read_text(encoding='utf8'))
        for f in records:
            f['thing'] = int(remap[f['thing']])
        (new/'finds.json').write_text(json.dumps(records, indent=2)+'\n', encoding='utf8', newline='\n')


def basis(t):
    a = int(t['yaw'])*math.tau/65536
    return np.array([math.cos(a), math.sin(a)]), np.array([math.sin(a), -math.cos(a)])


def footprint(p, l, d, width, length):
    a, b = l*width, d*length
    return Polygon([p+a+b, p+a-b, p-a-b, p-a+b])


def obstacles(s, th, first, names, floor):
    geom, tags = [], []
    def add(g, label):
        geom.append(g)
        tags.append(label)
    ring = np.frombuffer(s[b'RING'], '<f4').reshape(-1, 2)
    for i, n, lo, hi in struct.iter_unpack('<IIff', s[b'PRSM']):
        x, z = ring[i]
        if 0 < x < 524288 and 0 < z < 524288 and lo < floor(float(x), float(z))+660 < hi+660:
            add(Polygon(ring[i:i+n]), 'wall')
    for a in np.frombuffer(s[b'PLAT'], '<f4').reshape(-1, 12):
        x, y, z = map(float, a[:3])
        if 0 < x < 524288 and 0 < z < 524288 and 6 < y-floor(x,z) < 620:
            add(LineString([a[[0,2]], a[[3,5]]]).buffer(float(a[6]), cap_style=3), 'step')
    for a in np.frombuffer(s[b'WALL'], bodies.WALL):
        add(LineString([a['a'], a['b']]).buffer(float(a['half'])), 'rail')
    for x, z, _, _, _, _, _, _, k, _, _ in struct.iter_unpack('<4f3HhBBH', s[b'WPLC']):
        if k <= 9:
            add(Point(x,z).buffer(445), 'door')
    body = np.frombuffer(s[b'BODY'], bodies.BODY)
    mesh = np.frombuffer(s[b'MESH'], MESH)
    for t in th:
        i = int(t['mesh'])-first
        n = names[i].split('.')[0]
        if t['far'] <= 0 or n in STYLES+POWER+DRESS:
            continue
        b = body[i]
        if not b['kind'] and not n.startswith(('lamp','tree','high_', 'bollard')):
            continue
        l, d = basis(t)
        scale = float(t['scale'])/4096
        x, y, z = map(float,t['p'])
        if not (0 < x < 524288 and 0 < z < 524288 and -1200 < y-floor(x,z) < 550):
            continue
        mx, my, mz = b['mid']
        w, h, r = b['half']
        if my-h > 580:
            continue
        if w <= 0 or r <= 0:
            w = r = min(170, mesh[first+i]['r'])
        if n.startswith(('tree','lamp')):
            w = r = 115
        add(footprint(np.array([x,z])+scale*(l*mx+d*mz), l, d, w*scale, r*scale), n)
    wp = np.frombuffer(s[b'WPNT'], '<u2').reshape(-1,4)[:, :2].astype(float)*8
    walks = []
    for _, _, i, _, n, _, k, _, _ in struct.iter_unpack('<HHIfHhBBH',s[b'WWAY']):
        if n >= 2:
            path = LineString(wp[i:i+n])
            add(path.buffer(167 if k != 4 else 314, quad_segs=2), 'path' if k != 4 else 'door')
            if k in (0,2):
                for p, q in zip(wp[i:i+n-1], wp[i+1:i+n]):
                    if np.linalg.norm(p-q)>12:
                        walks.append((*p, math.atan2((q-p)[0], (p-q)[1])))
    return STRtree(geom), tags, np.array(walks)

def park(h, s, names, th):
    first = h[3]
    floor = ground(s)
    surf = np.frombuffer(s[b'SURF'], 'u1').reshape(2048, 2048)
    tree, tags, ways = obstacles(s, th, first, names, floor)
    near = cKDTree(ways[:, :2])
    rng = Random(1997)
    def kind(t):
        return names[int(t['mesh'])-first].split('.')[0]
    fleet = [t for t in th if t['far'] > 0 and kind(t) in POWER+STYLES+DRESS]
    template = next(t.copy() for t in fleet if kind(t)=='bicycle')
    print('Before', Counter(map(kind, fleet)))
    parked = []

    def check(t, fit=False):
        n, size = kind(t), float(t['scale'])/4096
        x, y, z = map(float, t['p'])
        if min(x,z)<1024 or max(x,z)>523250:
            return None, ['edge']
        p = np.array([x,z])
        l, d = basis(t)
        if n in DRESS:
            l, d = d, l
        bike = n not in POWER
        width, length, rear, front, foot, lean = {
            'motorcycle':(235, 491, -312, 330, (96, 65), .1),
            'moped':(172, 414, -256, 256, (65, -74), 0.)
        }.get(n, (193, 396, -221, 226, (73, -130), .13))
        if n in DRESS:
            width, rear, front, lean = 115, -234, 234, 0.
            foot = (83, 0)
        l, d = l*size, d*size
        g = footprint(p, l, d, width, length)
        points = [p+d*rear, p+d*front, p+l*foot[0]+d*foot[1], p-l*foot[0]+d*foot[1]]
        road = [int(surf[int(a//256),int(b//256)]) for a,b in [p]+points+[p+d*i for i in (-length,length)]]
        # The turned tyre has width, the metal toe has a pad, and a raster
        # kerb can run diagonally between hub and contact patch.
        if not bike:
            for q, spread in zip(points, (92, 104, 24, 24)):
                for dx in (-spread, 0, spread):
                    for dz in (-spread, 0, spread):
                        road.append(int(surf[int((q[0]+dx)//256), int((q[1]+dz)//256)]))
        faults = []
        if bike and any(v&24 or v&7 not in (0,1,2) for v in road):
            faults.append('edge')
        elif not bike and any((v&8)!=(road[0]&8) for v in road):
            faults.append('kerb')
        if fit and faults:
            return g, faults
        heights = [floor(*q) for q in points]
        rise = (heights[1]-heights[0])/((front-rear)*size)
        cross = (heights[2]-heights[3])/(2*foot[0]*size)
        if fit:
            a = (cross, rise) if n in DRESS else (rise, cross-lean)
            t['seed'] = int(t['seed']) & 65535 | cars.lean(a) << 16
            y = heights[0]-rear*size*rise
            t['p'][1] = y
        f, b = [a/256 for a in struct.unpack('bb',struct.pack('<H',int(t['seed'])>>16))]
        if n in DRESS:
            f, b = b, f
        for k, distance in enumerate((rear,front)):
            gap = y+f*distance*size-heights[k]
            if abs(gap)>3:
                faults.append(('front' if k else 'rear')+('%+.1f'%gap))
        for k in range(2 if n in DRESS or n=='moped' else 1):
            gap = y+size*(f*foot[1]+(1-2*k)*foot[0]*(b+lean))-heights[2+k]
            if abs(gap)>4:
                faults.append('stand%+.1f'%gap)
        faults.extend(sorted(set(tags[i] for i in tree.query(g, predicate='intersects'))))
        if any(q is not None and g.intersects(q) for q in parked):
            faults.append('two')
        return g, faults

    def audit(rows):
        parked.clear()
        errors = Counter()
        for t in rows:
            g, bad = check(t)
            if bad:
                print('FAULT', kind(t), *np.round(t['p'][[0,2]]/1024,3), round(float(t['p'][1])/434,2), *bad)
                errors.update(a.split('+')[0].split('-')[0] for a in bad)
            parked.append(g)
        print('Fault counts', errors)
        parked.clear()

    def along(p, distance):
        ids = near.query_ball_point(p, distance)
        for j in sorted(ids, key=lambda i: (np.linalg.norm(ways[i,:2]-p),i)):
            x, z, a = ways[j]
            for dist in (423, 552, 690, 830, 1010):
                for side in (1,-1):
                    yield np.array([x,z])+side*dist*np.array([math.cos(a), math.sin(a)]), a if side < 0 else a+math.pi

    def local(t):
        l, d = basis(t)
        p = t['p'][[0,2]]
        yaw = int(t['yaw'])*math.tau/65536
        yield p, yaw
        for distance in (90, 175, 270, 405, 550, 740, 950, 1240, 1590, 2060):
            for v in (d, -d, l, -l, .8*d+.5*l, -.8*d+.5*l, .8*d-.5*l, -.8*d-.5*l):
                yield p+distance*v, yaw
                if kind(t) in POWER:
                    yield p+distance*v, yaw+.64
                    yield p+distance*v, yaw-.64
        yield from along(p, 9500)

    def put(t, candidates, stay=False):
        q = t.copy()
        for p, a in candidates:
            if stay and np.any(p//32768 != t['p'][[0,2]]//32768):
                continue
            q['p'][0], q['p'][2] = p
            q['yaw'] = round(a*65536/math.tau)&65535
            g, bad = check(q, True)
            if not bad:
                parked.append(g)
                for k in THING.names:
                    t[k] = q[k]
                return True
        return False

    def verge(origin):
        # Look along the side of the pavement, leaving the centre and a
        # shoulder's width either side of every walk route clear. A rank on
        # either side of the same route can otherwise fence people in.
        for j in sorted(near.query_ball_point(origin, 16000),
                        key=lambda i: (np.linalg.norm(ways[i,:2]-origin), i)):
            x, z, a = ways[j]
            across = np.array([math.cos(a), math.sin(a)])
            ahead = np.array([across[1], -across[0]])
            for side in (1,-1):
                normal = side*across
                for dist in range(510, 1900, 90):
                    p = np.array([x,z])+normal*dist
                    if min(p)<1024 or max(p)>523250:
                        break
                    if surf[int(p[0]//256),int(p[1]//256)]&24:
                        break
                    # Both ends must be beside the same edge of the path.
                    outer = p+normal*407
                    def margin(q):
                        return (surf[int(q[0]//256),int(q[1]//256)]&24 or
                                any(tags[i] in ('wall','rail') for i in tree.query(Point(*q),predicate='dwithin',distance=105)))
                    if not all(margin(outer+ahead*d) for d in (-215,215)):
                        continue
                    if any(tags[i] in ('path','door') for i in tree.query(footprint(p, across, ahead, 318, 454),predicate='intersects')):
                        continue
                    yield p, a if side<0 else a+math.pi

    audit(fleet)
    for t in fleet:
        if kind(t)=='bicycle':
            t['mesh'] = first+names.index(rng.choice(STYLES[:4]))
        if not put(t, local(t), True):
            raise ValueError('no place for '+str(t))
    added = []
    destinations = [('station',330,300,12), ('school',190.5,352.23,6), ('school',93.63,347.16,4),
                    ('school',96.31,28.73,3), ('school',239.34,42.18,3), ('library',275.3,314.7,6),
                    ('market',200,300,8), ('quay',239,247,5), ('quay',195,256,4), ('quay',331,235,4),
                    ('pub',173,345,3), ('pub',204,303,3), ('pub',225,216,3), ('pub',254,255,3),
                    ('station',253,408,6), ('station',243,422,5), ('seafront',330,76,4)]
    for tag, u, v, count in destinations:
        candidates = verge(np.array([u,v])*1024)
        for j in range(count):
            t = template.copy()
            n = 'junior' if tag=='school' and j%3==0 else 'post' if tag=='market' and not j else rng.choice(STYLES[:4])
            t['mesh'], t['seed'] = first+names.index(n), rng.getrandbits(16)
            t['scale'] = 2920 if n=='junior' else 4096
            t['tint'] = cars.colour(rng, 'bicycle')
            if not put(t, candidates):
                break
            added.append(t)
            print('NEW', tag, n, *np.round(t['p'][[0,2]]/1024,4), round(float(t['p'][1])/434,2), int(t['yaw']))
    print('After', Counter(map(kind, fleet+added)))
    audit(fleet+added)
    return added


def refit(old, new):
    if old.resolve()==new.resolve():
        raise ValueError('different folders required')
    h, order, s = addcar.load(old/'city.trc')
    names = s[b'PNAM'].decode().split('\0')[:-1]
    new.mkdir(exist_ok=True, parents=True)
    if 'shopper.crank' not in names:
        th = np.frombuffer(s[b'THNG'], THING).copy()
        models(h, s, names)
        added = park(h, s, names, th)
        append(s, th, added, old, new)
    elif (old/'finds.json').exists():
        (new/'finds.json').write_bytes((old/'finds.json').read_bytes())
    addcar.save(str(new/'city.trc'), h, order, s)


if __name__ == '__main__':
    refit(*map(Path,sys.argv[1:]))
