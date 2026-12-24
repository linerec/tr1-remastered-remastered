"""Traffic and walkers' ground of the city, as sections of the city file.

    python -B -I run.py traffic add CITY.trc OUT.trc [PICTURE.png] [EDGE.npy]    lays both networks and appends them
    python -B -I run.py traffic check CITY.trc                                   proves what the game relies on
    python -B -I run.py traffic picture CITY.trc OUT.png [x0 z0 x1 z1 scale]     draws what is in the file

roadnet.py finds the streets, lanes.py the lanes, walks.py the pavements and places, buses.py routes, stops and bays.
They need the city file itself, for doors, props and walls. src/city_net.h reads the records below. All lengths are
city units (1024 a block, 434 a metre), seconds and radians; yaw 0 looks north (+z), a quarter turn looks east (+x).

    TLAN  lanes: road, turn, piece of a roundabout, turn in the road at a dead end
    TPNT  their points: x z yaw. The yaw of a turn in the road is the car's, which reverses for part of it
    TLNK  u16 lanes a lane leads into
    TCNF  conflicts: the other lane, who yields (0 first come, 1 this lane, 2 the other), how (4 same start, 8 same
          end), and the stretch of either that cannot be shared
    TJCT  junctions: kind (0 plain, 1 roundabout, 2 dead end, 3 edge of the map, 4 lights), green seconds a stage,
          then the walkers' green and the time to clear
    TXNG  crossings: middle, direction of the road, kerbs to the left and right of it, kind (0 plain: walkers wait for
          a gap, 1 zebra, 2 lights), the walk that uses it
    TXLN  what stretch of which lane a crossing covers, and where across it that lane runs
    TBUS  bus routes, TRTE u16 their chains of lanes and lists of stops, TSTP stops, TBAY parking and delivery bays
    WNOD  nodes of the walking network, WLNK u16 ways at a node, WWAY ways, WPNT their points: x and z in steps of 8,
          and the room to the left and right for the middle of a person
    WPLC  places: where, which way one faces there, for how many, and from what point of which way one gets there
"""
import math
import struct
import sys
import time

import networkx as nx
import numpy as np
import shapely
from shapely.ops import unary_union

import buses
import growth
import landmarks
import lanes as LN
import medial
import roadnet
import walks as WK
from growth import SIZE, polygons
from surface import Roads

S = 1024.
M = 434.
LANE = np.dtype([('first', '<u4'), ('next', '<u4'), ('conf', '<u4'), ('cross', '<u4'), ('length', '<f4'), ('speed', '<f4'), ('hold', '<f4'), ('kerb', '<f4'),
                 ('over', '<f4'), ('count', '<u2'), ('link', '<u2'), ('joint', '<i2'), ('left', '<i2'), ('right', '<i2'), ('facing', '<i2'), ('nnext', 'u1'),
                 ('nconf', 'u1'), ('ncross', 'u1'), ('kind', 'u1'), ('control', 'u1'), ('turn', 'i1'), ('stage', 'u1'), ('flags', 'u1'), ('level', 'u1'), ('rank', 'u1'),
                 ('zone', 'u1'), ('index', 'u1'), ('pad', '<u4')])
POINT = np.dtype([('x', '<f4'), ('z', '<f4'), ('yaw', '<f4')])
CONFLICT = np.dtype([('other', '<u2'), ('yields', 'u1'), ('how', 'u1'), ('a0', '<f4'), ('a1', '<f4'), ('b0', '<f4'), ('b1', '<f4')])
JOINT = np.dtype([('x', '<f4'), ('z', '<f4'), ('r', '<f4'), ('kind', 'u1'), ('stages', 'u1'), ('pad', '<u2'), ('green', '<f4', 5), ('walk', '<f4'), ('clear', '<f4'),
                  ('shift', '<f4')])
CROSSING = np.dtype([('x', '<f4'), ('z', '<f4'), ('dx', '<f4'), ('dz', '<f4'), ('left', '<f4'), ('right', '<f4'), ('first', '<u4'), ('joint', '<i2'), ('way', '<i2'),
                     ('kind', 'u1'), ('count', 'u1'), ('painted', 'u1'), ('pad', 'u1')])
COVER = np.dtype([('lane', '<u2'), ('pad', '<u2'), ('s0', '<f4'), ('s1', '<f4'), ('c0', '<f4'), ('c1', '<f4')])
BUS = np.dtype([('number', '<u2'), ('pad', '<u2'), ('lanes', '<u4', 2), ('nlanes', '<u2', 2), ('stops', '<u4', 2), ('nstops', '<u2', 2), ('name', 'S48')])
STOP = np.dtype([('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('off', '<f4'), ('lane', '<u2'), ('place', '<u2')])
BAY = np.dtype([('s', '<f4'), ('off', '<f4'), ('length', '<f4'), ('lane', '<u2'), ('kind', 'u1'), ('zone', 'u1')])
NODE = np.dtype([('x', '<f4'), ('z', '<f4'), ('first', '<u4'), ('count', '<u2'), ('pad', '<u2')])
WAY = np.dtype([('a', '<u2'), ('b', '<u2'), ('first', '<u4'), ('length', '<f4'), ('count', '<u2'), ('crossing', '<i2'), ('kind', 'u1'), ('zone', 'u1'), ('pad', '<u2')])
STEP = np.dtype([('x', '<u2'), ('z', '<u2'), ('left', '<u2'), ('right', '<u2')])
PLACE = np.dtype([('x', '<f4'), ('z', '<f4'), ('s', '<f4'), ('d', '<f4'), ('yaw', '<u2'), ('room', '<u2'), ('way', '<u2'), ('link', '<i2'), ('kind', 'u1'), ('zone', 'u1'),
                  ('pad', '<u2')])
assert [d.itemsize for d in (LANE, POINT, CONFLICT, JOINT, CROSSING, COVER, BUS, STOP, BAY, NODE, WAY, STEP, PLACE)] == \
    [64, 12, 20, 48, 36, 20, 76, 20, 16, 16, 20, 8, 28]
BUSES, ENTER, LEAVE, PARKED, BROAD, ONEWAY = 1, 2, 4, 8, 16, 32
JOINTS = {'plain': 0, 'ring': 1, 'end': 2, 'edge': 3, 'signal': 4}


def lay(c, roads, path, say=print):
    """Both networks for a city: (lanes, walks, kerbs)."""
    t = time.time()
    sec = WK.sections(path)
    net = roadnet.Net(c, roads, WK.solids(sec, c.ground), WK.standing(sec))
    lanes = LN.Lanes(net, say)
    say(f'{time.time()-t:.1f} s', len(net.links), 'links', len(lanes.lanes), 'lanes', len(lanes.crossings), 'crossings', len(lanes.lit), 'sets of lights')
    walks = WK.Walks(lanes, path, say)
    say(f'{time.time()-t:.1f} s', len(walks.ways), 'walks', len(walks.places), 'places')
    kerbs = buses.Kerbs(lanes, walks, say)
    say(f'{time.time()-t:.1f} s', [(r.number, [len(q) for q in r.stops]) for r in kerbs.routes], 'bus stops,', len(kerbs.bays), 'bays')
    return lanes, walks, kerbs


def sections(L, W, K):
    """[(tag, array)] for pack.City.write or append()."""
    lane = np.zeros(len(L.lanes), LANE)
    pts, link, conf, cover = [], [], [], []
    cross = [[] for _ in L.lanes]
    crossing = np.zeros(len(L.crossings), CROSSING)
    n = 0
    for i, x in enumerate(L.crossings):
        way = x.ways.ident if x.ways is not None else -1
        crossing[i] = (x.at[0]*S, x.at[1]*S, x.along[0], x.along[1], x.left*S, x.right*S, len(cover), x.joint, way, x.kind, len(x.lanes), x.painted, 0)
        for k, s0, s1, c0, c1 in x.lanes:
            cross[k].append(i)
            cover.append((k, 0, s0*S, s1*S, c0*S, c1*S))
    n = 0
    order = []
    for i, l in enumerate(L.lanes):
        r = lane[i]
        p = l.p
        if l.yaw is None:
            p = thin(p, .012, 3. if l.kind == LN.ROAD else 1.2)
            d = np.gradient(p, axis=0)
            a, b = l.ends()
            d[0], d[-1] = a, b
            yaw = np.unwrap(np.arctan2(d[:, 0], d[:, 1]))
        else:
            yaw = np.unwrap(l.yaw)
        q = np.zeros(len(p), POINT)
        q['x'], q['z'], q['yaw'] = p[:, 0]*S, p[:, 1]*S, yaw
        pts.append(q)
        r['first'], r['count'] = n, len(q)
        n += len(q)
        r['length'] = LN.arc(p)[-1]*S
        scale = r['length']/S/max(l.length, 1e-6)
        r['speed'], r['hold'] = l.speed*M, l.hold*S*scale
        r['next'], r['nnext'] = len(link), len(l.into)
        link += l.into
        r['conf'], r['nconf'] = len(conf), len(l.conflicts)
        conf += [(o, y, h, a0*S, a1*S, b0*S, b1*S) for o, a0, a1, b0, b1, y, h in sorted(l.conflicts, key=lambda c: c[1])]
        r['cross'], r['ncross'] = len(order), len(cross[i])
        for x in cross[i]:
            order.append(crossing[x]['first']+next(k for k, c in enumerate(L.crossings[x].lanes) if c[0] == i))
        r['joint'], r['left'], r['right'], r['facing'] = l.joint, l.left, l.right, -1
        r['kind'], r['control'], r['turn'], r['stage'] = l.kind, l.control, l.turn, l.stage if l.stage >= 0 else 255
        r['level'] = int(round(l.level*10))
        flags = BUSES*bool(l.bus)+ENTER*l.enter+LEAVE*l.leave
        if l.kind == LN.ROAD:
            r['link'], r['index'], r['rank'] = l.link.ident, l.index, int(l.link.rank)
            r['zone'] = W.zone(l.p[len(l.p)//2])
            flags += PARKED*(l.side in l.link.park)+BROAD*(l.link.each == 2)+ONEWAY*bool(l.link.way)
            _, m = medial.normals(l.p)
            inner = slice(1, -1) if len(l.p) > 4 else slice(None)
            r['kerb'], r['over'] = medial.room(L.field, l.p, m)[inner].min()*S, medial.room(L.field, l.p, -m)[inner].min()*S
            back = l.link.lanes.get(-l.side, [])
            if back and l.index == 0:
                r['facing'] = back[0].ident
        else:
            r['link'], r['rank'] = 65535, 3
            r['zone'] = W.zone(l.p[len(l.p)//2])
            r['kerb'] = r['over'] = .6*S
        r['flags'] = flags
    joint = np.zeros(len(L.net.joints), JOINT)
    for i, j in enumerate(L.net.joints):
        q = joint[i]
        q['x'], q['z'], q['r'], q['kind'] = j.pos[0]*S, j.pos[1]*S, j.r*S, JOINTS[j.kind]
        if i in L.signals:
            s = L.signals[i]
            q['stages'] = len(s['green'])
            q['green'][:len(s['green'])] = s['green']
            q['walk'], q['clear'], q['shift'] = s['walk'], s['clear'], (i*37) % 60
    bus, chain = np.zeros(len(K.routes), BUS), []
    for q, r in zip(bus, K.routes):
        q['number'], q['name'] = r.number, r.name.encode()
        for k in (0, 1):
            q['lanes'][k], q['nlanes'][k] = len(chain), len(r.legs[k])
            chain += r.legs[k]
            q['stops'][k], q['nstops'][k] = len(chain), len(r.stops[k])
            chain += r.stops[k]
    stop = np.array([(q.at[0]*S, q.at[1]*S, q.s*S, q.off*S, q.lane, q.place) for q in K.stops], STOP)
    bay = np.array([(q.s*S, q.off*S, q.length*S, q.lane, q.kind, lane[q.lane]['zone']) for q in K.bays], BAY)
    at = [[] for _ in W.pos]
    way, step = np.zeros(len(W.ways), WAY), []
    number = {id(x.ways): i for i, x in enumerate(L.crossings) if x.ways is not None}
    n = 0
    for i, w in enumerate(W.ways):
        at[w.a].append(i)
        if w.b != w.a:
            at[w.b].append(i)
        q = np.zeros(len(w.p), STEP)
        q['x'], q['z'] = np.rint(w.p[:, 0]*S/8), np.rint(w.p[:, 1]*S/8)
        q['left'], q['right'] = np.floor(w.left*S), np.floor(w.right*S)
        step.append(q)
        r = way[i]
        r['a'], r['b'], r['first'], r['count'], r['length'] = w.a, w.b, n, len(q), LN.arc(w.p)[-1]*S
        r['crossing'], r['kind'], r['zone'] = number.get(id(w), -1), w.kind, w.zone
        n += len(q)
    node, wlink = np.zeros(len(W.pos), NODE), []
    for i, p in enumerate(W.pos):
        node[i] = (p[0]*S, p[1]*S, len(wlink), len(at[i]), 0)
        wlink += at[i]
    place = np.array([(p.at[0]*S, p.at[1]*S, p.s*S, p.d*S, int(round(p.face/math.tau*65536)) & 65535, min(p.room, 65535), p.way, p.link, p.kind, p.zone, 0) for p in W.places],
                     PLACE)
    return [(b'TLAN', lane), (b'TPNT', np.concatenate(pts)), (b'TLNK', np.array(link, '<u2')), (b'TCNF', np.array(conf, CONFLICT)), (b'TJCT', joint),
            (b'TXNG', crossing), (b'TXLN', np.array(cover, COVER)), (b'TXOF', np.array(order, '<u2')), (b'TBUS', bus), (b'TRTE', np.array(chain, '<u2')), (b'TSTP', stop),
            (b'TBAY', bay), (b'WNOD', node), (b'WLNK', np.array(wlink, '<u2')), (b'WWAY', way), (b'WPNT', np.concatenate(step)), (b'WPLC', place)]


def thin(p, much, most):
    """Leave out points a straight line does not need."""
    keep, i = [0], 0
    s = LN.arc(p)
    while i < len(p)-1:
        j = i+1
        while j+1 < len(p) and s[j+1]-s[i] <= most:
            a, b = p[i], p[j+1]
            d = (b-a)/max(np.linalg.norm(b-a), 1e-9)
            q = p[i+1:j+1]-a
            if np.abs(q[:, 0]*d[1]-q[:, 1]*d[0]).max() > much:
                break
            j += 1
        keep.append(j)
        i = j
    return p[keep]


def append(path, out, more):
    """Rewrite a city file with some sections added or replaced."""
    raw = open(path, 'rb').read()
    count, *rest = struct.unpack_from('<6I', raw, 8)
    tags = {t for t, _ in more}
    rows = []
    for i in range(count):
        t, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        if t not in tags:
            rows.append((t, stride, raw[at:at+size]))
    rows += [(t, a.dtype.itemsize, a.tobytes()) for t, a in more]
    pos, table, body = 32+24*len(rows), b'', []
    for t, stride, b in rows:
        pos = (pos+15) & ~15
        table += struct.pack('<4sIQQ', t, stride, pos, len(b))
        body.append((pos, b))
        pos += len(b)
    with open(out, 'wb') as f:
        f.write(raw[:8]+struct.pack('<6I', len(rows), *rest)+table)
        for p, b in body:
            f.write(b'\0'*(p-f.tell()))
            f.write(b)
    return sum(a.nbytes for _, a in more)


def city(edge=None):
    c = growth.build(edge=np.load(edge) if edge else None)
    landmarks.claim(c)
    return c, Roads(c)


# ------------------------------------------------------------------------------------------------ proof
class File:
    """The sections as the game reads them, in blocks."""
    TYPES = dict(TLAN=LANE, TPNT=POINT, TLNK='<u2', TCNF=CONFLICT, TJCT=JOINT, TXNG=CROSSING, TXLN=COVER, TXOF='<u2', TBUS=BUS, TRTE='<u2', TSTP=STOP, TBAY=BAY, WNOD=NODE,
                 WLNK='<u2', WWAY=WAY, WPNT=STEP, WPLC=PLACE)

    def __init__(self, path):
        self.sec = WK.sections(path)
        for t, d in self.TYPES.items():
            setattr(self, t, np.frombuffer(self.sec[t.encode()], d))

    def lane(self, i):
        q = self.TPNT[self.TLAN[i]['first']:][:self.TLAN[i]['count']]
        return np.stack([q['x'], q['z']], 1).astype(float)/S

    def into(self, i):
        return self.TLNK[self.TLAN[i]['next']:][:self.TLAN[i]['nnext']]

    def way(self, i):
        q = self.WPNT[self.WWAY[i]['first']:][:self.WWAY[i]['count']]
        return np.stack([q['x'], q['z']], 1)*8./S, q['left']/S, q['right']/S


def check(path, edge=None, say=print):
    f = File(path)
    c, roads = city(edge)
    built = WK.solids(f.sec, c.ground)
    drive = medial.Field(roads.drive.union(roadnet.carriageway(c, roads, built)[0]))
    clear = medial.Field(growth.box(-9, -9, SIZE+9, SIZE+9).difference(built))
    fails = []

    def must(ok, text):
        say(('  ok   ' if ok else '  FAIL ')+text)
        if not ok:
            fails.append(text)
    # 1. One network.
    g = nx.DiGraph()
    n = len(f.TLAN)
    for i, l in enumerate(f.TLAN):
        g.add_node(i)
        g.add_edges_from((i, int(k)) for k in f.into(i))
        g.add_edges_from((i, int(k)) for k in (l['left'], l['right']) if k >= 0)
        if l['flags'] & LEAVE:
            g.add_edge(i, 'out')
        if l['flags'] & ENTER:
            g.add_edge('out', i)
    parts = list(nx.strongly_connected_components(g))
    must(len(parts) == 1, f'lanes: {n}, every one can be reached from every other ({len(parts)} part)')
    gone = nx.DiGraph(g)
    gone.remove_node('out')
    inner = max(nx.strongly_connected_components(gone), key=len)
    must(len(inner) > .85*n, f'lanes: {len(inner)} of {n} without leaving the map')
    # 2. Joined end to end.
    worst, bends = 0., 0.
    for i in range(n):
        p = f.lane(i)
        for k in f.into(i):
            q = f.lane(k)
            worst = max(worst, np.linalg.norm(p[-1]-q[0]))
            if f.TLAN[i]['kind'] != LN.UTURN and f.TLAN[k]['kind'] != LN.UTURN:
                a, b = f.TPNT[f.TLAN[i]['first']+f.TLAN[i]['count']-1]['yaw'], f.TPNT[f.TLAN[k]['first']]['yaw']
                bends = max(bends, abs((a-b+math.pi) % math.tau-math.pi))
    must(worst < .02 and bends < math.radians(12), f'lanes: joined end to end, gap {worst*2.36:.3f} m, kink {math.degrees(bends):.1f} degrees')
    # 3. On the carriageway: the wheels of a car with 2.55 m between its axles, following every lane into every next.
    low, off, wall = 9., [], 9.
    cars = medial.Field(growth.box(-9, -9, SIZE+9, SIZE+9).difference(shapely.union_all([g for g, _ in WK.standing(f.sec)])))
    scrape, by = [], 9.
    tight = 9.
    for i in range(n):
        l = f.TLAN[i]
        p = f.lane(i)
        if l['kind'] == LN.UTURN:
            yaw = f.TPNT[l['first']:][:l['count']]['yaw']
            d = np.stack([np.sin(yaw), np.cos(yaw)], 1)
            m = np.stack([-d[:, 1], d[:, 0]], 1)
            b = p-d*2.55*M/S
            w = np.concatenate([p+m*.33, p-m*.33, b+m*.33, b-m*.33])
            wall = min(wall, clear(np.concatenate([w, p+d*.36+m*.4, p+d*.36-m*.4])).min())
        else:
            before = [f.lane(k)[-9:-1] for k in np.flatnonzero([i in f.into(k) for k in range(n)][:0])]
            path = LN.resample(p, .3)
            wheels, body = LN.swept(path, 2.55*M/S, .4, .8*M/S, .8*M/S)
            w = wheels.reshape(-1, 2)
            wall = min(wall, clear(body.reshape(-1, 2)).min())
            v = cars(np.concatenate([body.reshape(-1, 2), (body[:, 0]+body[:, 2])/2, (body[:, 1]+body[:, 3])/2])).min()
            by = min(by, float(v))
            if v < 0:
                scrape.append((round(float(v)*2.36, 2), i, p[len(p)//2].round().tolist()))
            if l['kind'] != LN.ROAD:
                tight = min(tight, 1/max(1e-3, np.abs(LN.curvature(LN.resample(p, .5))).max()))
            del before
        inside = ((w > 1) & (w < SIZE-1)).all(1)
        if inside.any():
            v = drive(w[inside])
            low = min(low, v.min())
            if v.min() < -.03:
                off.append((i, round(float(v.min()), 2), p[len(p)//2].round().tolist()))
    must(not off, f'lanes: every wheel of a car stays on the carriageway, the nearest {low*2.36:.2f} m from its edge {off[:6]}')
    must(wall > 0, f'lanes: no car touches a house, the nearest {wall*2.36:.2f} m')
    must(not scrape, f'lanes: nobody scrapes a parked car, the nearest {by*2.36:.2f} m {sorted(scrape)[:8]}')
    say(f'       the tightest turn has a radius of {tight*2.36:.1f} m')
    # 4. Buses.
    for b in f.TBUS:
        for k in (0, 1):
            chain = f.TRTE[b['lanes'][k]:][:b['nlanes'][k]]
            stops = f.TRTE[b['stops'][k]:][:b['nstops'][k]]
            joined = all(int(y) in f.into(x) or y in (f.TLAN[x]['left'], f.TLAN[x]['right']) for x, y in zip(chain, chain[1:]))
            pts = [f.lane(chain[0])]
            for x, y in zip(chain, chain[1:]):
                q = f.lane(y)
                if y in f.into(x):
                    pts.append(q[1:])
                else:                                       # changes lanes halfway along
                    p = LN.resample(np.concatenate(pts), .5)
                    m = max(2, len(LN.resample(f.lane(x), .5)))
                    rest = LN.resample(q, .5)
                    cut = max(1, m//2)
                    pts = [p[:-cut], rest[-max(1, cut-14):]]
            path = LN.resample(np.concatenate(pts), .4)
            for _ in range(4):
                path[1:-1] += .25*(path[:-2]+path[2:]-2*path[1:-1])
            wheels, body = LN.swept(path, buses.BUS['base'], buses.BUS['half'], buses.BUS['front'], buses.BUS['rear'])
            inside = ((path > 2) & (path < SIZE-2)).all(1)
            a, o = drive(wheels[inside]).min(), drive(body[inside]).min()
            r = 1/max(1e-3, np.abs(LN.curvature(LN.resample(path, 1.))).max())
            lock = LN.steered(path, buses.BUS['base'])[6:].max()
            must(joined and a > -.05 and o > -.45 and len(stops) >= 3 and lock < LN.LOCK+1,
                 f"bus {b['number']} {'back' if k else 'there'}: {LN.arc(path)[-1]*2.36:.0f} m, {len(stops)} stops, steers {lock:.0f} of {LN.LOCK:.0f} degrees (line radius {r*2.36:.1f} m), wheels {a*2.36:+.2f} m, "
                 f'overhang {max(0, -o)*2.36:.2f} m')
    must(len(f.TBUS) >= 3, f'buses: {len(f.TBUS)} routes, {len(f.TSTP)} stops')
    # 5. Give way.
    bad = 0
    for i in range(n):
        l = f.TLAN[i]
        for q in f.TCNF[l['conf']:][:l['nconf']]:
            o = f.TLAN[q['other']]
            back = [r for r in f.TCNF[o['conf']:][:o['nconf']] if r['other'] == i]
            bad += len(back) != 1 or back[0]['yields'] != (0, 2, 1)[q['yields']] or q['a1'] > l['length']+60 or l['joint'] != o['joint']
    must(bad == 0, f'junctions: {len(f.TCNF)//2} conflicts, each known to both sides and one of them yields')
    lit = [i for i, j in enumerate(f.TJCT) if j['kind'] == 4]
    ok = all({int(l['stage']) for l in f.TLAN if l['joint'] == i and l['kind'] == LN.TURN} == set(range(f.TJCT[i]['stages'])) for i in lit)
    must(ok and len(lit) >= 6, f"junctions: {len(lit)} with lights, {sum(f.TJCT['kind'] == 1)} roundabouts, {sum(f.TJCT['kind'] == 2)} dead ends to turn in")
    ring = [f.lane(i) for i in range(n) if f.TLAN[i]['kind'] == LN.RING]
    turn = [np.sum(np.cross(np.pad(np.diff(p, axis=0)[:-1], ((0, 0), (0, 1))), np.pad(np.diff(p, axis=0)[1:], ((0, 0), (0, 1))))[:, 2]) for p in ring if len(p) > 2]
    must(max(turn) < 0, f'roundabouts: all {len(ring)} pieces run with the clock')
    # British: whoever comes the other way passes on the right.
    wrong = 0
    for l in f.TLAN:
        if l['facing'] >= 0:
            p, q = f.lane(int(np.flatnonzero(f.TLAN['first'] == l['first'])[0])), f.lane(l['facing'])
            d = p[len(p)//2+0]-p[max(0, len(p)//2-1)]
            v = q[np.linalg.norm(q-p[len(p)//2], axis=1).argmin()]-p[len(p)//2]
            wrong += d[0]*v[1]-d[1]*v[0] > 0
    must(wrong == 0, 'lanes: the other direction is always on the right')
    # 6. Walks.
    wet = medial.Field(roads.wet.difference(roads.bridges))
    road = medial.Field(roads.drive)
    house = medial.Field(built)
    into = dict(house=0, river=0, road=0)
    deep = dict(house=0., river=0., road=0.)
    total = 0
    for i, w in enumerate(f.WWAY):
        p, a, b = f.way(i)
        _, m = medial.normals(p)
        q = np.concatenate([p, p+m*a[:, None], p-m*b[:, None], LN.resample(p, .2)])
        total += len(q)
        for name, field in (('house', house), ('river', wet)) + ((('road', road),) if w['kind'] not in (WK.CROSS, WK.DOORWAY) else ()):
            v = field(q)
            into[name] += int((v > .1).sum())               # the fields are rasters of an eighth of a block
            deep[name] = max(deep[name], float(v.max()))
    must(not any(into.values()), f'walks: {total} points of the middle and both sides, none in a house, the river or the road {into} deepest '
         + str({k: round(v*2.36, 2) for k, v in deep.items()}))
    g = nx.MultiGraph()
    for i, w in enumerate(f.WWAY):
        g.add_edge(int(w['a']), int(w['b']), key=i)
    must(nx.is_connected(g) and len(g) == len(f.WNOD), f"walks: {len(f.WWAY)}, {f.WWAY['length'].sum()/M/1000:.1f} km in one piece, {sum(f.WWAY['kind'] == WK.CROSS)} of them over a road")
    count = {n: int((f.WPLC['kind'] == i).sum()) for i, n in enumerate(WK.PLACES)}
    miss = 0.
    for p in f.WPLC:
        q, a, b = f.way(p['way'])
        s = LN.arc(q)
        t, m = medial.normals(q)
        at = np.array([np.interp(p['s']/S, s, q[:, k]) for k in (0, 1)])
        miss = max(miss, float(np.linalg.norm(at-np.array([p['x'], p['z']])/S)) if p['kind'] not in (WK.KIND['church'], WK.KIND['station'], WK.KIND['hall']) else 0)
    must(miss < 6, f'places: {count}, none further than {miss*2.36:.1f} m from its walk')
    on = sum(f.TXNG['way'] >= 0)
    must(on > .95*len(f.TXNG), f'crossings: {on} of {len(f.TXNG)} are walked')
    say('PASS' if not fails else f'FAILED {len(fails)}')
    return not fails


# ------------------------------------------------------------------------------------------------ picture
def picture(path, out, x0=0, z0=0, x1=SIZE, z1=SIZE, k=4):
    from PIL import Image, ImageDraw
    f = File(path)
    x0, z0, x1, z1, k = float(x0), float(z0), float(x1), float(z1), int(k)
    w, h = int((x1-x0)*k), int((z1-z0)*k)
    face = np.frombuffer(f.sec[b'SURF'], 'u1').reshape(4*SIZE, 4*SIZE)
    u = np.clip(((np.arange(w)+.5)/k+x0)*4, 0, 4*SIZE-1).astype(int)
    v = np.clip(((h-np.arange(h)-.5)/k+z0)*4, 0, 4*SIZE-1).astype(int)
    a = face[u][:, v].T
    pic = np.full((h, w, 3), (222, 216, 202), np.uint8)
    pic[(a & 7) == 3] = (168, 190, 140)
    pic[(a & 7) == 6] = (120, 156, 184)
    pic[(a & 8) > 0] = (92, 92, 98)
    pic[(a & 16) > 0] = (188, 154, 136)
    im = Image.fromarray(pic)
    d = ImageDraw.Draw(im)
    T = lambda q: ((q[0]-x0)*k, h-(q[1]-z0)*k)
    seen = lambda p: p[:, 0].max() > x0 and p[:, 0].min() < x1 and p[:, 1].max() > z0 and p[:, 1].min() < z1
    for i, q in enumerate(f.WWAY):
        p = f.way(i)[0]
        if seen(p):
            d.line([T(x) for x in p], fill=((60, 90, 200), (230, 140, 0), (140, 70, 190), (20, 130, 60), (190, 60, 110))[q['kind']], width=max(1, k//8))
    for g, at in WK.standing(f.sec):
        if x0 < at[0] < x1 and z0 < at[1] < z1:
            d.polygon([T(q) for q in g.exterior.coords], fill=(60, 74, 96))
    for x in f.TXNG:
        at, t = np.array([x['x'], x['z']])/S, np.array([x['dx'], x['dz']])
        m = np.array([-t[1], t[0]])
        if x0 < at[0] < x1 and z0 < at[1] < z1:
            d.line([T(at+m*x['left']/S), T(at-m*x['right']/S)], fill=((150, 150, 156), (255, 255, 255), (120, 220, 255))[x['kind']], width=max(1, int(k*.8)))
    for i, l in enumerate(f.TLAN):
        p = f.lane(i)
        if not seen(p):
            continue
        col = ((255, 224, 110), (255, 255, 255), (255, 120, 255), (120, 210, 255))[l['kind']]
        if l['kind'] == 1:
            col = {1: (130, 240, 150), -1: (255, 150, 130), 0: (240, 240, 240)}[int(l['turn'])]
        d.line([T(x) for x in p], fill=col, width=max(1, k//10))
        if l['kind'] == 0 and k >= 4 and len(p) > 1:
            m = len(p)//2
            e = p[m]-p[m-1]
            e /= np.linalg.norm(e)
            n = np.array([-e[1], e[0]])
            d.polygon([T(p[m]+e*.8), T(p[m]-e*.5+n*.45), T(p[m]-e*.5-n*.45)], fill=col)
    route = ((255, 60, 60), (0, 200, 120), (60, 120, 255), (255, 170, 0), (200, 80, 255))
    for i, b in enumerate(f.TBUS):
        for leg in (0, 1):
            for q in f.TRTE[b['lanes'][leg]:][:b['nlanes'][leg]]:
                p = f.lane(q)
                if seen(p):
                    d.line([T(x+(.25*i-.3)) for x in p], fill=route[i % 5], width=max(1, k//5))
    for b in f.TBAY:
        p = f.lane(b['lane'])
        s = LN.arc(p)
        at = np.array([np.interp(b['s']/S+.55, s, p[:, j]) for j in (0, 1)])
        e = np.array([np.interp(b['s']/S+.9, s, p[:, j]) for j in (0, 1)])-at
        e /= max(np.linalg.norm(e), 1e-6)
        n = np.array([-e[1], e[0]])
        at = at+n*b['off']/S
        L = b['length']/S/2-.3
        d.polygon([T(at+e*L+n*.42), T(at+e*L-n*.42), T(at-e*L-n*.42), T(at-e*L+n*.42)], outline=(255, 255, 255) if b['kind'] == 0 else (255, 200, 0))
    dot = {'home': (150, 90, 60), 'shop': (220, 30, 30), 'pub': (240, 150, 0), 'office': (30, 30, 30), 'bench': (0, 110, 0), 'quay': (0, 70, 200), 'stall': (230, 0, 230),
           'edge': (255, 255, 0), 'stop': (255, 0, 0)}
    for p in f.WPLC:
        x, y = T((p['x']/S, p['z']/S))
        r = max(1, k/8)*(2.4 if WK.PLACES[p['kind']] == 'stop' else 1)
        d.ellipse([x-r, y-r, x+r, y+r], fill=dot.get(WK.PLACES[p['kind']], (0, 170, 170)))
    im.save(out)


def main(what, path, *more):
    if what == 'add':
        c, roads = city(more[2] if len(more) > 2 else None)
        gone = [(t, np.zeros(0, 'u1')) for t in (b'TCTY', b'TEND', b'TTIM')]    # what country.py laid belongs to another net
        size = append(path, more[0], sections(*lay(c, roads, path))+gone)
        print(size, 'bytes added')
        import country                                      # and on, out of the town: the A37 (country.py)
        country.lay(more[0], more[0])
        if len(more) > 1:
            picture(more[0], more[1])
    elif what == 'check':
        sys.exit(0 if check(path) else 1)
    else:
        picture(path, *more)


if __name__ == '__main__':
    main(*sys.argv[1:])
