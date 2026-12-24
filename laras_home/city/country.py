"""Lanes for the country between Kingsmere's edge and the manor's gate: the A37 and what leaves it.

    python -B -I run.py country CITY.trc OUT.trc [GYM.LND PICTURE.png]     lays them into a finished city file
    python -B -I run.py country CITY.trc OUT.trc off                       takes them out again

traffic.py's sections get longer: the new lanes, turns, stops and bays stand behind the city's own, the four lanes of
Kingsway that left the map now lead on. Places and walks stay as they are, so the people's diaries stay good. Section
TCTY remembers what the file was like, so this can be done again at any time; TTIM holds the timetables.

The lines come from laras_home/shire/plan.py, which lays the ground. City blocks here: level x + 180, z - 488.
British: on the left. Two lanes everywhere but in the yards, where one goes round with the clock.
"""
import heapq
import importlib.util
import math
import os
import struct
import sys

import numpy as np

import lanes as LN
import traffic as T
from lanes import FREE, GIVE, RING, ROAD, TURN

S, M = 1024., 434.
KX, KZ = -180, 488
OFF = np.array([-KX, -KZ], float)
COUNTRY, YARD = 64, 128                         # flags of a lane, beside those of traffic.py
STAND = 2                                       # a bay where one stands as long as one likes: a yard, a lay-by
NOWHERE = 65535                                 # a stop without a place on the walks
HALF = 1.02                                     # from the A37's middle to a lane's
FAST = 21.                                      # metres a second where nothing bends
CITY_END = 474.                                 # level z where Kingsway's two lanes a side have become one
# name: (lane, its speed, the clearing's middle, the radius one turns with, how many may stand beside the lane, how far before its end)
YARDS = {
    'sands': ('coast', 11., (164.6, 163.4), 2.45, 4, 7.),
    'farm': ('farm', 7.5, (19.4, 184.2), 2.6, 2, 5.5),
    'light': ('light', 7.5, (146.2, 320.4), 1.95, 2, 7.),
}
STATION = np.array([253.6, 380.])               # Station Parade before the station, city blocks
FITS = (254.4, 389.3), (249.9, 392.), (199.9, 376.2), (196.1, 370.)     # and the way round behind it, where a bus fits by a hand's breadth
KINDS = {'gate': 1, 'sands': 2, 'farm': 3, 'barn': 4, 'light': 5, 'layby': 6}
TAGS = ('TLAN', 'TPNT', 'TLNK', 'TCNF', 'TJCT', 'TBUS', 'TRTE', 'TSTP', 'TBAY')
# lane, first point, name for the driver's goal, how it fills by the hour is city_traffic.cpp's business
END = np.dtype([('lane', '<u2'), ('kind', '<u2')])
TIMES = np.dtype([('route', '<u2'), ('leg', '<u2'), ('first', '<f4'), ('every', '<f4'), ('count', '<u2'), ('buses', '<u2'), ('runs', '<f4'), ('pad', '<u4')])
# The country bus: printed times are minutes of the town's day; three real seconds are one of them.
NINE = dict(number=9, name='Station Parade - A37 - Croft Manor', every=120., first=(300., 480.), count=(8, 8), runs=(165., 146.), buses=3)


def shire():
    p = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'shire', 'plan.py')
    spec = importlib.util.spec_from_file_location('shire_plan', p)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


class Pen:
    """Draws a way: straight on, or round with a radius. Heading 0 north, a quarter turn east; + turns right."""
    def __init__(self, at, heading):
        self.p, self.h = [np.array(at, float)], heading

    def go(self, d, step=.2):
        n = max(1, int(math.ceil(d/step)))
        a, v = self.p[-1], np.array([math.sin(self.h), math.cos(self.h)])
        self.p += [a+v*d*(i+1)/n for i in range(n)]
        return self

    def arc(self, turn, r, step=.2):
        n = max(3, int(math.ceil(abs(turn)*r/step)))
        a = turn/n
        for _ in range(n):
            self.h += a/2
            self.p.append(self.p[-1]+np.array([math.sin(self.h), math.cos(self.h)])*2*r*math.sin(abs(a)/2))
            self.h += a/2
        return self


def bulb(at, heading, wide, r):
    """From a lane's end round with the clock into the lane that comes back, `wide` to the right of it."""
    a = math.acos(min(1., (wide/2+r)/(2*r)))
    return Pen(at, heading).arc(-a, r).arc(math.pi+2*a, r).arc(-a, r).p, 2*r*math.sin(a)


def smooth(p, n=6):
    p = p.copy()
    for _ in range(n):
        p[1:-1] += .25*(p[:-2]+p[2:]-2*p[1:-1])
    return p


def beside(line, o):
    """The line moved to its left by o."""
    d = np.gradient(line, axis=0)
    d /= np.linalg.norm(d, axis=1)[:, None]
    return line+np.stack([-d[:, 1], d[:, 0]], 1)*np.asarray(o)[..., None]


class Country(LN.Lanes):
    """The new lanes as lanes.py's own, numbered from `base`."""
    def __init__(self, base, say=print):                        # not Lanes.__init__: there is no plan of streets here
        self.base, self.say, self.lanes, self.crossings = base, say, [], []
        self.field = lambda q: np.full(np.asarray(q).shape[:-1], 9.)
        self.joints, self.ends_, self.stops, self.bays = [], [], [], []
        self.plan = shire()
        c = self.plan.curve('a37', .25)
        up = np.stack([np.full(80, c[-1, 0]), c[-1, 1]+np.arange(1, 81)*.25], 1)
        self.road = LN.resample(np.concatenate([c, up]), .25)
        self.s = LN.arc(self.road)
        self.main()

    def lane(self, p, kind, speed, **k):
        rank = k.pop('rank', 3)
        kerb, over = k.pop('kerb', 1.), k.pop('over', 1.)
        q = self.add(LN.Lane(np.asarray(p)+OFF, kind, speed, **k))
        q.rank, q.kerb, q.over, q.flags, q.facing = rank, kerb, over, COUNTRY, None
        return q

    def joint(self, at, r, kind=0):
        self.joints.append((np.asarray(at, float)+OFF, r, kind))
        return len(self.joints)-1

    def where(self, x, z):
        return self.s[np.linalg.norm(self.road-(x, z), axis=1).argmin()]

    def piece(self, a, b, o):
        """The road from a to b along it, moved to the left by o; against its direction if a > b."""
        k = (self.s >= min(a, b)) & (self.s <= max(a, b))
        p = self.road[k]
        return beside(p if a < b else p[::-1], o)

    def pair(self, a, b):
        a.facing, b.facing = b, a

    # ------------------------------------------------------------------------------------------ the A37
    def main(self):
        plan, cut = self.plan, 2.9
        side = {}
        for name in ('coast', 'farm', 'light'):
            line = plan.curve(name, .25)
            side[name] = (self.where(*line[0]), line, plan.LANES[name][0])
        order = sorted(side, key=lambda n: side[n][0])
        end = self.where(22.6, CITY_END)
        # The turning place at the gate: jobs\\onecity\\w2\\turning.txt, laid by shire/plan.py.
        pen = Pen((90.86, 90.), math.radians(181)).go(4.9).arc(math.pi, 3.5).go(4.4).arc(math.radians(60), 3.7).go(2.).arc(math.radians(-56.5), 4.)
        gate = smooth(LN.resample(np.array(pen.p), .3))
        s_in, s_out = self.where(*gate[0]), self.where(*gate[-1])
        self.south, self.north = [], []
        marks = [None]+[side[n][0] for n in order]+[end]
        for i in range(len(marks)-1):
            a = marks[i]+cut if marks[i] is not None else None
            b = marks[i+1]-(cut if i+1 < len(marks)-1 else 0)
            n = self.piece(a if a is not None else s_out+.4, b, HALF)
            d = self.piece(b, a if a is not None else s_in+.4, HALF)
            if a is None:                                       # from and into the turning place without a kink
                n, d = np.concatenate([gate[-1:], n]), np.concatenate([d, gate[:1]])
            k = dict(kerb=1.03, over=3.07)
            up, down = self.lane(smooth(LN.resample(n, 1.)), ROAD, FAST, **k), self.lane(smooth(LN.resample(d, 1.)), ROAD, FAST, **k)
            self.pair(up, down)
            self.north.append(up)
            self.south.append(down)
        j = self.joint((86., 87.), 6., 2)
        loop = self.lane(gate, ROAD, 5., kerb=.62, over=.95, joint=j)
        loop.flags |= YARD | T.ONEWAY
        self.south[0].joint = j
        self.join(self.south[0], loop)
        self.join(loop, self.north[0])
        self.ends_.append((loop, 'gate'))
        self.loop = loop
        for i, name in enumerate(order):
            self.fork(i, name, *side[name], cut)
        self.city = self.joint((22.9, 481.), 8.)
        self.north[-1].joint = self.city
        self.layby()
        self.poles()

    def fork(self, i, name, s0, line, half, cut):
        """A lane leaves the road: both ways on, into it and out of it, and its yard at the far end."""
        yard = next(k for k, v in YARDS.items() if v[0] == name)
        _, speed, clearing, r, stand, first_ = YARDS[yard]
        at = self.road[np.abs(self.s-s0).argmin()]
        j = self.joint(at, 4.)
        o = half/2
        arc = LN.arc(line)
        # Up to where the last bend towards the middle of the yard begins.
        a = math.acos((o+r)/(2*r))
        deep = 2*r*math.sin(a)
        middle = np.array(clearing)
        d = np.linalg.norm(line-middle, axis=1)
        last = int(np.argmax(d < deep+3.2))
        head = (middle-line[last])/np.linalg.norm(middle-line[last])
        mouth = middle-head*deep
        t = line[last]-line[last-2]
        t /= np.linalg.norm(t)
        bend = self.curve(line[last], t, mouth, head, 2.)
        first = int(np.argmax(np.linalg.norm(line-at, axis=1) > 2.05+1.5))
        way = LN.resample(np.concatenate([line[first:last], bend]), .5)
        way = smooth(way, 10)
        k = dict(kerb=o, over=half+o, rank=1, joint=j)
        there = self.lane(beside(way, o), ROAD, speed, **k)
        back = self.lane(beside(way[::-1], o), ROAD, speed, **k)
        self.pair(there, back)
        e = there.ends()[1]
        p, _ = bulb(there.p[-1]-OFF, math.atan2(e[0], e[1]), half, r)
        p = np.array(p)
        p[-1] = back.p[0]-OFF
        ring = self.lane(smooth(LN.resample(p, .3), 3), ROAD, 3.6, kerb=1.4, over=2.1, rank=0, joint=self.joint(clearing, r+1.4, 2))
        there.joint = ring.joint
        ring.flags |= YARD | T.ONEWAY
        ring.bus = there.bus = back.bus = False
        self.join(there, ring)
        self.join(ring, back)
        self.ends_.append((there, yard))
        for q in range(stand):                                  # on the grass beside the last of the lane, clear of it
            self.bays.append((there, there.length-first_-q*7.6, o+.46, 2.6))
        # The turns. North is up the road, to the city; the lane leaves to one side of it.
        n0, n1, s1, s0_ = self.north[i], self.north[i+1], self.south[i+1], self.south[i]
        h = way[1]-way[0]
        u = self.road[min(len(self.road)-1, int(np.abs(self.s-s0).argmin())+4)]-at
        left = u[0]*h[1]-u[1]*h[0] > 0                          # it leaves to the left of those who go north
        v = min(speed, 7.)
        n0.joint = s1.joint = j
        on = (self.turn(n0, n1, j, FAST, 0, FREE, 3.), self.turn(s1, s0_, j, FAST, 0, FREE, 3.),
              self.turn(n0, there, j, v, 1 if left else -1, FREE, 3. if left else 2.), self.turn(s1, there, j, v, -1 if left else 1, FREE, 2. if left else 3.),
              self.turn(back, n1, j, v, -1 if left else 1, GIVE, 1. if left else 1.2), self.turn(back, s0_, j, v, 1 if left else -1, GIVE, 1.2 if left else 1.))
        for a_ in range(len(on)):
            for b_ in range(a_):
                self.conflict(on[a_], on[b_])

    def turn(self, a, b, j, speed, way, control, level):
        if way:
            p = self.curve(a.p[-1], a.ends()[1], b.p[0], b.ends()[0], 1.9)
        else:
            p = LN.resample(np.stack([a.p[-1], b.p[0]]), .5)
            p = self.curve(a.p[-1], a.ends()[1], b.p[0], b.ends()[0], 9.)
        q = self.lane(p-OFF, TURN, speed, joint=j, turn=way, control=control, level=level, rank=a.rank)
        q.bus = a.bus and b.bus and not way
        self.join(a, q)
        self.join(q, b)
        return q

    # ------------------------------------------------------------------------------------------ where one stops
    def on(self, lane, x, z):
        """How far along a lane the point nearest to a place lies."""
        p = LN.resample(lane.p, .1)
        return float(LN.arc(p)[np.linalg.norm(p-OFF-(x, z), axis=1).argmin()])

    def layby(self):
        a, b = (np.array(q) for q in self.plan.LAYBY)
        lane = self.south[-1]
        for t in (.36, .62):
            q = a+(b-a)*t
            self.bays.append((lane, self.on(lane, *q), 1.75, 4.2))
        self.ends_.append((lane, 'layby'))

    def poles(self):
        """Stops of the country bus: (lane, along, towards the kerb, pole)."""
        P = lambda lane, s: LN.resample(lane.p, .1)[int(np.abs(LN.arc(LN.resample(lane.p, .1))-s).argmin())]
        s = self.on(self.loop, 83.5, 87.9)
        self.stops.append((self.loop, s, 0., np.array([82.05, 88.6])+OFF, 'gate'))
        for name, x, z in (('church', 92.4, 107.), ('coast', 74.4, 175.6), ('farm', 36.4, 218.6), ('light', 108.7, 356.4), ('ridge', 25.6, 448.)):
            for group in (self.south, self.north):
                lane = min(group, key=lambda l: np.linalg.norm(l.p-OFF-(x, z), axis=1).min())
                k = self.on(lane, x, z)+(0 if group is self.south else 5.)          # not opposite each other
                k = min(max(k, 5.5), lane.length-6.)
                e = P(lane, k+.3)-P(lane, k-.3)
                e /= np.linalg.norm(e)
                pole = P(lane, k+.6)+np.array([-e[1], e[0]])*(1.03+.62)
                self.stops.append((lane, k, .34, pole, name))


# ---------------------------------------------------------------------------------------------- into the file
def read(path):
    f = T.File(path)
    out = {t: np.array(getattr(f, t)) for t in TAGS}
    return f, out


def strip(sec, raw):
    """The file as it was before."""
    if raw is None or len(raw) < 4:
        return sec
    n = struct.unpack_from('<9I', raw, 0)
    sec = {t: sec[t][:k].copy() for t, k in zip(TAGS, n)}
    pos = 36
    while pos < len(raw):
        i, k, size = struct.unpack_from('<3I', raw, pos)
        pos += 12
        t = TAGS[i]
        sec[t][k:k+1] = np.frombuffer(raw[pos:pos+size], sec[t].dtype)
        pos += size
    return sec


def edge(sec):
    """Kingsway's lanes at the southern edge: (in, out), the ones by the middle first."""
    l, p = sec['TLAN'], sec['TPNT']
    into, out = [], []
    for i in np.flatnonzero(l['flags'] & (T.ENTER | T.LEAVE)):
        k = l[i]['first'] if l[i]['flags'] & T.ENTER else l[i]['first']+l[i]['count']-1
        x, z = p[k]['x']/S, p[k]['z']/S
        if z < 4 and 190 < x < 216:
            (into if l[i]['flags'] & T.ENTER else out).append((abs(x-202.4), int(i)))
    return [i for _, i in sorted(into)], [i for _, i in sorted(out)]


def search(sec, start, goals, ban=()):
    """The cheapest chain of lanes a bus can take from one of start into one of goals."""
    l, link = sec['TLAN'], sec['TLNK']
    best, came, heap = {k: 0. for k in start}, {}, [(0., k) for k in start]
    while heap:
        c, k = heapq.heappop(heap)
        if c > best[k]:
            continue
        if k in goals:
            out = [k]
            while out[-1] in came:
                out.append(came[out[-1]])
            return out[::-1], c
        q = l[k]
        near = [int(m) for m in link[q['next']:q['next']+q['nnext']]]+[int(m) for m in (q['left'], q['right']) if m >= 0]
        for m in near:
            r = l[m]
            if not r['flags'] & T.BUSES or m in ban:
                continue
            swap = m in (q['left'], q['right'])
            d = c+(7. if swap else r['length']/r['speed']*(1. if r['kind'] != ROAD else {5: .9, 4: .9, 3: 1.}.get(int(r['rank']), 1.6)))+(5. if r['kind'] == TURN and r['turn'] else 0)
            if d < best.get(m, 1e9):
                best[m], came[m] = d, k
                heapq.heappush(heap, (d, m))
    return None, 1e9


def extend(sec, surf, raw=None, say=print):
    """{tag: array} of a city file -> the same with the country, and TCTY, TEND, TTIM."""
    sec = strip(sec, raw)
    size = [len(sec[t]) for t in TAGS]
    patch = b''

    def change(tag, k):
        nonlocal patch
        b = sec[tag][k:k+1].tobytes()
        patch += struct.pack('<3I', TAGS.index(tag), k, len(b))+b
    base, joint0 = size[0], size[4]
    c = Country(base, say)
    into, out = edge(sec)
    assert len(into) == 2 and len(out) == 2, (into, out)
    lane, pts, link, conf = np.zeros(len(c.lanes), T.LANE), [], [], []
    n, first_link, first_conf = size[1], size[2], size[3]
    point = lambda i, last: (lambda q, k: (np.array([k['x'], k['z']])/S, np.array([math.sin(k['yaw']), math.cos(k['yaw'])])))(
        sec['TLAN'][i], sec['TPNT'][sec['TLAN'][i]['first']+(sec['TLAN'][i]['count']-1 if last else 0)])
    # Two lanes of Kingsway become one, and one becomes two.
    k = c.city
    extra = []                                                  # (from, lane, to): links between old numbers and new
    south, north = c.south[-1], c.north[-1]
    merge = []
    for m, i in enumerate(out):
        p, d = point(i, True)
        q = c.lane(c.curve(p, d, south.p[0], south.ends()[0], 9.)-OFF, TURN, 13., joint=k, level=3., control=FREE)
        c.join(q, south)
        extra.append((i, q))
        merge.append(q)
    for m, i in enumerate(into):
        p, d = point(i, False)
        q = c.lane(c.curve(north.p[-1], north.ends()[1], p, d, 9.)-OFF, TURN, 13., joint=k, level=3., control=FREE)
        c.join(north, q)
        extra.append((q, i))
        merge.append(q)
    for a in range(4):
        for b in range(a):
            if a//2 == b//2:
                c.conflict(merge[a], merge[b])
    lane = np.zeros(len(c.lanes), T.LANE)
    for i, q in enumerate(c.lanes):
        r = lane[i]
        p = T.thin(q.p, .012, 3. if q.kind == ROAD else 1.2)
        d = np.gradient(p, axis=0)
        d[0], d[-1] = q.ends()
        if i in [m.ident for m in merge]:                       # in the direction the old lane has there
            j = [m.ident for m in merge].index(i)
            e = point(out[j], True)[1] if j < 2 else point(into[j-2], False)[1]
            d[0 if j < 2 else -1] = e
        yaw = np.unwrap(np.arctan2(d[:, 0], d[:, 1]))
        o = np.zeros(len(p), T.POINT)
        o['x'], o['z'], o['yaw'] = p[:, 0]*S, p[:, 1]*S, yaw
        pts.append(o)
        r['first'], r['count'] = n, len(o)
        n += len(o)
        r['length'] = LN.arc(p)[-1]*S
        scale = r['length']/S/max(q.length, 1e-6)
        r['speed'], r['hold'] = q.speed*M, 0
        right = [v for v in q.conflicts if v[5] == 1]
        if q.kind == TURN and q.turn == -1 and q.level == 2. and right:         # waits by the middle for those who come
            wait = min(v[1] for v in right)-.45
            if wait > 2.2 and min(v[1] for v in q.conflicts if not v[6] & 4) > wait-2.4:
                r['hold'] = wait*S*scale
        go = [m+base for m in q.into]+[m for a, m in extra if a is q]
        r['next'], r['nnext'] = first_link+len(link), len(go)
        link += go
        r['conf'], r['nconf'] = first_conf+len(conf), len(q.conflicts)
        conf += [(v[0]+base, v[5], v[6], v[1]*S, v[2]*S, v[3]*S, v[4]*S) for v in sorted(q.conflicts, key=lambda v: v[1])]
        r['cross'], r['ncross'] = 0, 0
        r['joint'] = joint0+q.joint if q.joint >= 0 else joint0
        r['left'] = r['right'] = -1
        r['facing'] = q.facing.ident+base if q.facing is not None else -1
        r['kind'], r['control'], r['turn'], r['stage'], r['level'] = q.kind, q.control, q.turn, 255, int(q.level*10)
        r['flags'] = q.flags | (T.BUSES if q.bus else 0)
        r['link'], r['rank'], r['zone'], r['index'] = 65535, q.rank, 12, 0
        r['kerb'], r['over'] = (q.kerb*S, q.over*S) if q.kind == ROAD else (.6*S, .6*S)
    joint = np.zeros(len(c.joints), T.JOINT)
    for q, (at, r, kind) in zip(joint, c.joints):
        q['x'], q['z'], q['r'], q['kind'] = at[0]*S, at[1]*S, r*S, kind
    old = sec['TLAN']
    for i in out:
        change('TLAN', i)
        go = [q.ident+base for a, q in extra if a == i]
        old[i]['next'], old[i]['nnext'] = first_link+len(link), len(go)
        old[i]['flags'] &= ~T.LEAVE & 255
        old[i]['joint'] = joint0+k
        link += go
    for i in into:
        change('TLAN', i)
        old[i]['flags'] &= ~T.ENTER & 255
    sec['TLAN'] = np.concatenate([old, lane])
    sec['TPNT'] = np.concatenate([sec['TPNT']]+pts)
    sec['TLNK'] = np.concatenate([sec['TLNK'], np.array(link, '<u2')])
    sec['TCNF'] = np.concatenate([sec['TCNF'], np.array(conf, T.CONFLICT)])
    sec['TJCT'] = np.concatenate([sec['TJCT'], joint])
    bay = [(s*S, o*S, w*S, q.ident+base, STAND, 12) for q, s, o, w in c.bays]
    sec['TBAY'] = np.concatenate([sec['TBAY'], np.array(bay, T.BAY)])
    stop0 = size[7]
    stop = [(p[0]*S, p[1]*S, s*S, o*S, q.ident+base, NOWHERE) for q, s, o, p, _ in c.stops]
    sec['TSTP'] = np.concatenate([sec['TSTP'], np.array(stop, T.STOP)])
    times = routes(sec, change, c, base, stop0, surf, say)
    ends = np.array([(q.ident+base, KINDS[name]) for q, name in c.ends_], END)
    say(f"country: {len(lane)} lanes, {lane['length'].sum()/M/1000:.2f} km, {len(joint)} junctions and yards, {len(stop)} stops, {len(bay)} places to stand")
    more = dict(sec)
    more['TCTY'] = np.frombuffer(struct.pack('<9I', *size)+patch, 'u1')
    more['TEND'], more['TTIM'] = ends, times
    return more, c


def routes(sec, change, c, base, stop0, surf, say):
    """Route 4 turns round in the town, for its way out of the map is gone; the 9 is new. A route is closed at an end
    where the chain back begins with the lane the chain there ended with."""
    l, chain = sec['TLAN'], list(sec['TRTE'])
    bus = sec['TBUS']
    legs = lambda b: [[int(x) for x in chain[b['lanes'][k]:b['lanes'][k]+b['nlanes'][k]]] for k in (0, 1)]
    stops = lambda b: [[int(x) for x in chain[b['stops'][k]:b['stops'][k]+b['nstops'][k]]] for k in (0, 1)]
    into, out = edge_now(sec)
    beyond = set(range(base, len(l))) | set(out)

    def write(b, leg, st):
        for k in (0, 1):
            b['lanes'][k], b['nlanes'][k] = len(chain), len(leg[k])
            chain.extend(leg[k])
            b['stops'][k], b['nstops'][k] = len(chain), len(st[k])
            chain.extend(st[k])
    for i, b in enumerate(bus):
        leg = legs(b)
        for k in (0, 1):
            if leg[k][-1] in out:
                there, back = leg[1-k], leg[k]                  # `back` comes to the edge, `there` begins at it
                best = None
                for m in range(len(back)-1, max(0, len(back)-40), -1):
                    if l[back[m]]['kind'] != ROAD or back[m] in out:
                        continue
                    for o, q in enumerate(there[:40]):
                        if l[q]['kind'] != ROAD or q in back:
                            continue
                        way, cost = search(sec, [back[m]], {q}, beyond)
                        if way:
                            if best is None or cost+3*(len(back)-m)+2*o < best[0]:
                                best = (cost+3*(len(back)-m)+2*o, m, o, way)
                            break
                assert best, 'route has nowhere to turn'
                _, m, o, way = best
                new = [None, None]
                new[k], new[1-k] = back[:m]+way, there[o:]
                keep = [set(new[0]), set(new[1])]
                old = stops(b)
                st = [[q for q in old[j] if int(sec['TSTP'][q]['lane']) in keep[j]] for j in (0, 1)]
                change('TBUS', i)
                write(b, new, st)
                say(f"bus {b['number']}: turns round in the town, {len(way)} lanes, back on lane {way[-1]} at {(sec['TPNT'][l[way[-1]]['first']]['x']/S):.0f} {(sec['TPNT'][l[way[-1]]['first']]['z']/S):.0f}, "
                    f"stops {[len(q) for q in st]}")
                break
    # The 9: Station Parade and back.
    a, b, c_, d = (np.array(q) for q in FITS)
    first = lambda k: np.array([sec['TPNT'][l[k]['first']][q] for q in ('x', 'z')])/S
    last = lambda k: np.array([sec['TPNT'][l[k]['first']+l[k]['count']-1][q] for q in ('x', 'z')])/S
    for p, q in ((a, b), (b, c_), (c_, d)):
        k = min(range(base), key=lambda k: np.linalg.norm(first(k)-p)+np.linalg.norm(last(k)-q))
        assert np.linalg.norm(first(k)-p)+np.linalg.norm(last(k)-q) < 3, (p, q)
        change('TLAN', k)
        l[k]['flags'] |= T.BUSES
    gate = c.loop.ident+base
    done = None
    for at in np.flatnonzero((l['kind'] == ROAD) & (l['flags'] & T.BUSES).astype(bool) & (l['length'] > 45*M) & (l['left'] < 0)):
        q = np.stack([sec['TPNT'][k][l[at]['first']:l[at]['first']+l[at]['count']] for k in ('x', 'z')], 1)/S
        q = LN.resample(q.astype(float), .5)
        d = np.linalg.norm(q-STATION, axis=1)
        k = int(np.clip(d.argmin(), 14, len(q)-14))
        if d[k] > 16:
            continue
        a, x = search(sec, [gate], {int(at)})
        b_, y = search(sec, [int(at)], {gate})
        if a and b_ and (done is None or x+y+3*d[k] < done[0]):
            done = (x+y+3*d[k], int(at), a, b_, q, k)
    assert done, 'the 9 finds no way to the station'
    _, at, up, down, q, k = done
    e = (q[k+1]-q[k-1])/np.linalg.norm(q[k+1]-q[k-1])
    n = np.array([-e[1], e[0]])
    side = int(round(math.sqrt(len(surf))))
    paved = lambda p: not surf[int(p[0]*4)*side+int(p[1]*4)] & 8
    room = next((o for o in np.arange(.4, 7., .05) if paved(q[k]+n*o)), 2.)
    pole = q[k]+n*(room+.4)
    term = len(sec['TSTP'])
    sec['TSTP'] = np.concatenate([sec['TSTP'], np.array([(pole[0]*S, pole[1]*S, LN.arc(q)[k]*S, max(0., min(room-.53-.12, 1.3))*S, at, NOWHERE)], T.STOP)])
    every = list(range(len(sec['TSTP'])))

    def along(way, last):
        """The stops on a way, a sensible distance apart, the last one among them."""
        got, since = [], 0.
        for k, q in enumerate(way):
            here = sorted((float(sec['TSTP'][i]['s']), i) for i in every if int(sec['TSTP'][i]['lane']) == q)
            for s, i in here:
                if i in (term, stop0):
                    continue
                if since+s > 150*M or i > stop0 and since+s > 60*M:
                    got.append(i)
                    since = -s
            since += float(l[q]['length'])
        # Not one just before the end.
        return got+[last]
    b = np.zeros(1, T.BUS)[0:1]
    b[0]['number'], b[0]['name'] = NINE['number'], NINE['name'].encode()
    write(b[0], [down, up], [along(down, stop0), along(up, term)])
    sec['TBUS'] = np.concatenate([bus, b])
    sec['TRTE'] = np.array(chain, '<u2')
    q = sec['TSTP'][term]
    dist = [sum(float(l[k]['length']) for k in w)/M for w in (down, up)]
    say(f"bus 9: {dist[0]:.0f} m out, {dist[1]:.0f} m back, stops {b[0]['nstops'].tolist()}, terminus stop {term} at {q['x']/S:.0f} {q['z']/S:.0f}")
    r = len(bus)
    return np.array([(r, k, NINE['first'][k], NINE['every'], NINE['count'][k], NINE['buses'], NINE['runs'][k], 0) for k in (0, 1)], TIMES)


def edge_now(sec):
    """The same four lanes once their flags are gone: by where they lie."""
    l, p = sec['TLAN'], sec['TPNT']
    into, out = [], []
    for i in np.flatnonzero((l['kind'] == ROAD) & ~(l['flags'] & COUNTRY).astype(bool)):
        for k, to in ((l[i]['first'], into), (l[i]['first']+l[i]['count']-1, out)):
            if p[k]['z']/S < 4 and 190 < p[k]['x']/S < 216:
                to.append(int(i))
    return into, out


def lay(path, out, off=False, say=print):
    f, sec = read(path)
    raw = f.sec.get(b'TCTY')
    if off:
        sec, more = strip(sec, raw), None
        rows = [(t.encode(), a) for t, a in sec.items()]+[(t, np.zeros(0, 'u1')) for t in (b'TCTY', b'TEND', b'TTIM')]
    else:
        more, c = extend(sec, np.frombuffer(f.sec[b'SURF'], 'u1'), raw, say)
        rows = [(t.encode(), a) for t, a in more.items()]
    T.append(path, out, rows)
    return None if off else c


# ---------------------------------------------------------------------------------------------- proof and picture
class Land:
    """GYM.LND."""
    def __init__(self, path):
        b = open(path, 'rb').read()
        _, self.x0, self.z0, self.nx, self.nz, self.sub, _ = struct.unpack_from('<4s5iI', b)
        n = self.nx*self.nz
        self.h = np.frombuffer(b, '<i2', n, 60).reshape(self.nx, self.nz)
        self.kind = np.frombuffer(b, 'u1', n, 60+2*n).reshape(self.nx, self.nz)

    def cell(self, p):
        u, v = (p[..., 0]-self.x0)*self.sub, (p[..., 1]-self.z0)*self.sub
        return u, v, np.clip(u.astype(int), 0, self.nx-2), np.clip(v.astype(int), 0, self.nz-2)

    def __call__(self, p):
        """(height, is it the field's own, kind) at level blocks."""
        u, v, i, j = self.cell(p)
        a, b = u-i, v-j
        q = [self.h[i, j], self.h[i, j+1], self.h[i+1, j], self.h[i+1, j+1]]
        own = np.any([k == -32768 for k in q], 0)
        h = (q[0]*(1-a)+q[2]*a)*(1-b)+(q[1]*(1-a)+q[3]*a)*b
        return h, ~own, self.kind[np.rint(u).astype(int).clip(0, self.nx-1), np.rint(v).astype(int).clip(0, self.nz-1)]


def check(path, land, say=print):
    """Every wheel on ground that is there and smooth; everything joined; nobody in a hedge, a wall or the brook."""
    f, g = T.File(path), Land(land)
    l = f.TLAN
    fails = 0
    new = np.flatnonzero(l['flags'] & COUNTRY)

    def must(ok, text):
        nonlocal fails
        say(('  ok   ' if ok else '  FAIL ')+text)
        fails += not ok
    gap = kink = 0.
    for i in range(len(l)):
        p = f.lane(i)
        for k in f.into(i):
            if i not in new and k not in new:
                continue
            q = f.lane(k)
            gap = max(gap, float(np.linalg.norm(p[-1]-q[0])))
            a, b = f.TPNT[l[i]['first']+l[i]['count']-1]['yaw'], f.TPNT[l[k]['first']]['yaw']
            kink = max(kink, abs((a-b+math.pi) % math.tau-math.pi))
    must(gap < .03 and kink < math.radians(10), f'joined end to end: gap {gap*2.36:.3f} m, kink {math.degrees(kink):.1f} degrees')
    bad, steep, rough, tight = [], 0., 0., 9.
    for i in new:
        p = LN.resample(f.lane(i), .25)
        if len(p) < 4:
            continue
        w, b = LN.swept(p, 2.55*M/S, .4, .8*M/S, .8*M/S)
        q = w.reshape(-1, 2)-OFF
        q = q[q[:, 1] < 487.]
        if not len(q):
            continue
        h, there, kind = g(q)
        off = ~there | np.isin(kind, (4, 8, 12))
        if off.any():
            bad.append((int(i), int(off.sum()), q[off][0].round(1).tolist(), sorted(set(kind[off].tolist()))))
        m = p-OFF
        m = m[m[:, 1] < 487.]
        if len(m) > 3:
            y, there, _ = g(m)
            y, m = y[there]/S, m[there]
            d = np.diff(y)/np.maximum(np.linalg.norm(np.diff(m, axis=0), axis=1), 1e-6)
            steep = max(steep, float(np.abs(d).max()))
            rough = max(rough, float(np.abs(np.diff(d)).max()))
        tight = min(tight, 1/max(1e-3, float(np.abs(LN.curvature(LN.resample(f.lane(i), .5))).max())))
    must(not bad, f'every wheel on open ground {bad[:6]}')
    must(steep < .22 and rough < .12, f'steepest {steep*100:.0f} %, roughest change of slope {rough*100:.0f} % in .6 m, tightest bend {tight*2.36:.1f} m')
    for b in f.TBAY[f.TBAY['kind'] == STAND]:
        p, a = LN.resample(f.lane(b['lane']), .1), LN.arc(LN.resample(f.lane(b['lane']), .1))
        at = [p[int(np.abs(a-b['s']/S-u).argmin())] for u in (0., 1.08)]
        e = (at[1]-at[0])/np.linalg.norm(at[1]-at[0])
        n = np.array([-e[1], e[0]])
        w = np.array([q+n*(b['off']/S+o) for q in at for o in (.33, -.33)])-OFF
        y, there, kind = g(w)
        y = y/M
        lean = max(abs(y[0]-y[1]), abs(y[2]-y[3]))
        must(bool(there.all()) and not np.isin(kind, (4, 8, 12)).any() and lean < .28, f'a place to stand at {w.mean(0).round(1).tolist()}: {lean:.2f} m aslant, kinds {kind.tolist()}')
    after = [[int(m) for m in f.into(k)]+[int(m) for m in (l[k]['left'], l[k]['right']) if m >= 0] for k in range(len(l))]
    before = [[] for _ in after]
    for k, q in enumerate(after):
        for m in q:
            before[m].append(k)
    for name, way in (('from the country one gets to', after), ('and into it from', before)):
        reach, todo = set(), [int(new[0])]
        while todo:
            k = todo.pop()
            if k not in reach:
                reach.add(k)
                todo += way[k]
        must(len(reach) > .85*len(l) and all(int(k) in reach for k in new), f'{name} {len(reach)} of {len(l)} lanes, all {len(new)} new ones among them')
    for q in f.TSTP[f.TSTP['place'] == NOWHERE]:
        p = np.array([q['x'], q['z']])/S-OFF
        if p[1] < 487:
            _, there, kind = g(p)
            must(bool(there) and int(kind) in (0, 3), f'the pole at {p.round(1).tolist()} stands on grass, kind {int(kind)}')
    for r in f.TBUS:
        for k in (0, 1):
            ch = f.TRTE[r['lanes'][k]:][:r['nlanes'][k]]
            ok = all(int(b) in f.into(a) or b in (l[a]['left'], l[a]['right']) for a, b in zip(ch, ch[1:]))
            on = [int(f.TSTP[s]['lane']) in ch for s in f.TRTE[r['stops'][k]:][:r['nstops'][k]]]
            if not ok or not all(on):
                must(False, f"bus {r['number']} leg {k}: chain {ok}, stops {on}")
    say('PASS' if not fails else f'FAILED {fails}')
    return not fails


def picture(path, land, out, box=None, k=8):
    from PIL import Image, ImageDraw
    f, g = T.File(path), Land(land)
    x0, z0, x1, z1 = box or (-60, 60, 200, 500)
    colour = np.array([(120, 158, 84), (74, 74, 80), (166, 146, 116), (190, 170, 130), (80, 118, 174), (224, 206, 156), (130, 130, 130), (50, 92, 44), (26, 66, 26), (126, 92, 56),
                       (200, 180, 96), (164, 182, 90), (184, 96, 66)]+[(120, 158, 84)]*243, np.uint8)
    u, v = np.meshgrid(x0+(np.arange((x1-x0)*k)+.5)/k, z1-(np.arange((z1-z0)*k)+.5)/k, indexing='ij')
    _, there, kind = g(np.stack([u, v], -1))
    a = colour[kind]
    a[~there] = (20, 20, 20)
    im = Image.fromarray(a.transpose(1, 0, 2))
    d = ImageDraw.Draw(im)
    at = lambda q: ((q[0]-OFF[0]-x0)*k, (z1-q[1]+OFF[1])*k)
    for i in range(len(f.TLAN)):
        p = f.lane(i)
        if p[:, 1].min()-OFF[1] > z1 or p[:, 0].max()-OFF[0] < x0 or p[:, 0].min()-OFF[0] > x1:
            continue
        q = f.TLAN[i]
        d.line([at(x) for x in p], fill={0: (255, 236, 130), 1: (255, 255, 255)}.get(int(q['kind']), (255, 120, 255)), width=max(1, k//8))
        if q['kind'] == 0:
            m = len(p)//2
            e = p[m]-p[m-1]
            e = e/np.linalg.norm(e)
            n = np.array([-e[1], e[0]])
            d.polygon([at(p[m]+e*.6), at(p[m]-e*.4+n*.35), at(p[m]-e*.4-n*.35)], fill=(255, 90, 90))
    for b in f.TBAY[f.TBAY['kind'] == STAND]:
        p = f.lane(b['lane'])
        s = LN.arc(p)
        P = lambda t: np.array([np.interp(t, s, p[:, j]) for j in (0, 1)])
        c, e = P(b['s']/S+.6), P(b['s']/S+.9)-P(b['s']/S+.3)
        e /= np.linalg.norm(e)
        n = np.array([-e[1], e[0]])
        c = c+n*b['off']/S
        d.polygon([at(c+e*.9+n*.38), at(c+e*.9-n*.38), at(c-e*.9-n*.38), at(c-e*.9+n*.38)], fill=(90, 130, 230))
    for q in f.TSTP[f.TSTP['place'] == NOWHERE]:
        x, y = at((q['x']/S, q['z']/S))
        d.ellipse([x-k/3, y-k/3, x+k/3, y+k/3], fill=(230, 40, 40))
    im.save(out)


def main(path, out, *more):
    if more and more[0] == 'off':
        lay(path, out, True)
        return
    lay(path, out)
    if more:
        ok = check(out, more[0])
        if len(more) > 1:
            picture(out, more[0], more[1])
        sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main(*sys.argv[1:])
