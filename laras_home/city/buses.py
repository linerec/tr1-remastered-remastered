"""Bus routes with their stops, and room at the kerb: rows of parked cars, bays for deliveries.

A route is a chain of lanes there and one back again. A bus only takes a turn it fits: front axle on the line, rear axle
behind it, every wheel on the carriageway.
"""
import heapq
import math
from dataclasses import dataclass, field

import numpy as np

from shapely.geometry import Polygon

import medial
from lanes import BUS, GIVE, LOCK, ROAD, SIGNAL, TURN, UTURN, arc, curvature, resample, steered
from walks import KIND, PLACES

# number, name, points it passes: the ends lie outside the map
ROUTES = [
    (4, 'Kingsway - Station Parade - North Road', [(204, 2), (245, 236), (200, 351), (205, 505)]),
    (11, 'Abbey Road - The Walls - Dock Road - Mercer Road', [(5, 307), (117, 292), (229, 332), (300, 286), (322, 366), (471, 505)]),
    (27, 'Alder Road - Ringway - Wharf Road', [(40, 500), (58, 251), (178, 55), (318, 95), (320, 5)]),
    (36, 'St Agnes - Victoria Street - Wharf Road', [(5, 148), (110, 65), (209, 118), (229, 185), (290, 187), (320, 5)]),
]
PITCH = 2.85                        # blocks from one parked car to the next


@dataclass
class Route:
    number: int
    name: str
    legs: list = field(default_factory=list)        # two chains of lanes, there and back
    stops: list = field(default_factory=list)       # for each leg [stop, ...] in order


@dataclass
class Stop:
    lane: int
    s: float                        # the front axle when the doors are at the pole
    off: float                      # how far towards the kerb
    at: np.ndarray = None           # the pole on the pavement
    place: int = -1
    routes: list = field(default_factory=list)


@dataclass
class Bay:
    lane: int
    s: float                        # the rear axle
    off: float                      # to the left of the lane's line
    kind: int = 0                   # 0 parking, 1 deliveries
    length: float = PITCH


class Kerbs:
    def __init__(self, lanes, walks, say=print):
        self.L, self.W, self.say = lanes, walks, say
        self.lanes, self.field = lanes.lanes, lanes.field
        self.fits()
        self.routes, self.stops, self.bays = [], [], []
        for number, name, points in ROUTES:
            self.route(number, name, points)
        self.put_stops()
        self.put_bays()

    # ------------------------------------------------------------------------------------------ where a bus goes
    def fits(self):
        for l in self.lanes:
            if l.kind == ROAD:
                l.bus = float(self.field(l.p).min()) > BUS['half']+.02 and l.link.wide > (1.4 if l.link.way else 2.6)
                l.need = l.swing = 0.
                back = l.link.lanes.get(-l.side, [])
                if l.bus and back and l.index == 0 and len(l.p) > 14:        # in a bend its tail comes over the middle
                    _, body = _swept(resample(l.p, .4))
                    o = resample(back[0].p, .4)
                    d = np.sqrt(((body[14:].reshape(-1, 1, 2)-o[None])**2).sum(-1)).min()
                    l.swing = max(0., .42-float(d))
        for l in self.lanes:
            if l.kind == UTURN:
                l.bus = False
            elif l.kind == TURN:
                a = self.lanes[l.out_of[0]]
                b = self.lanes[l.into[0]]
                pa = a.p[-9:-1]
                pb = b.p[1:9]
                if a.kind != ROAD and len(pa) < 9:          # on the ring
                    pa = np.concatenate([self.lanes[a.out_of[0]].p[-9:-1], a.p[:-1]])[-9:]
                if b.kind != ROAD and len(pb) < 8:
                    pb = np.concatenate([b.p[1:], self.lanes[b.into[0]].p[1:9]])[:8]
                path = resample(np.concatenate([pa, l.p, pb]), .4)
                wheels, body = _swept(path)
                w, c = float(self.field(wheels).min()), float(self.field(body).min())
                l.need = max(0., .05-w)
                l.bus = a.bus and b.bus and w > -.02 and c > -.42 and steered(path, BUS['base'])[4:].max() < LOCK

    def search(self, start, goals):
        """Cheapest chain of lanes from one of start past every goal: buses like broad roads and easy turns."""
        best = {(0, k): 0. for k in start}
        came, heap = {}, [(0., (0, k)) for k in start]
        far = 0
        while heap:
            c, at = heapq.heappop(heap)
            if c > best[at]:
                continue
            stage, k = at
            far = max(far, stage)
            if k in goals[stage]:
                if stage == len(goals)-1:
                    out = [at]
                    while out[-1] in came:
                        out.append(came[out[-1]])
                    return [k for _, k in out[::-1]]
                stage += 1
            l = self.lanes[k]
            for m in l.into+[q for q in (l.left, l.right) if q >= 0]:
                q = self.lanes[m]
                if not q.bus:
                    continue
                side = m in (l.left, l.right)
                d = c+(6. if side else q.length/q.speed*(1. if q.kind != ROAD else {5: .9, 4: .9, 3: 1.}.get(int(q.link.rank), 1.5)))+(4 if q.kind == TURN and q.turn else 0)+(600*q.swing if q.kind == ROAD else 0)
                if d < best.get((stage, m), 1e9):
                    best[stage, m] = d
                    came[stage, m] = at
                    heapq.heappush(heap, (d, (stage, m)))
        self.say(f'no way on from point {far} to point {far+1}')
        return None

    def around(self, p, reach=7.):
        out = []
        for l in self.lanes:
            if l.kind == ROAD and l.bus and np.linalg.norm(l.p-p, axis=1).min() < reach:
                out.append(l.ident)
        return out

    def route(self, number, name, points):
        r = Route(number, name)
        for pts in (points, points[::-1]):
            goals = [set(self.around(p)) for p in pts[1:]]
            goals[-1] = {k for k in goals[-1] if self.lanes[k].leave}
            start = [k for k in self.around(pts[0]) if self.lanes[k].enter]
            chain = self.search(start, goals)
            if chain is None:
                self.say(f'bus {number}: gives up', len(start), [len(q) for q in goals])
                return
            r.legs.append(chain)
        self.routes.append(r)

    # ------------------------------------------------------------------------------------------ stops
    def kerb(self, l, s):
        """Point, direction, left normal and the room to the kerb at s."""
        a = arc(l.p)
        p = np.array([np.interp(s, a, l.p[:, k]) for k in (0, 1)])
        q = np.array([np.interp(min(s+.3, a[-1]), a, l.p[:, k]) for k in (0, 1)])-np.array([np.interp(max(s-.3, 0), a, l.p[:, k]) for k in (0, 1)])
        d = q/np.linalg.norm(q)
        n = np.array([-d[1], d[0]])
        return p, d, n, float(medial.room(self.field, p[None], n[None], 6.)[0])

    def put_stops(self):
        for r in self.routes:
            for leg in r.legs:
                mine, since = [], 30.
                for n, k in enumerate(leg):
                    l = self.lanes[k]
                    if l.kind != ROAD or n+1 < len(leg) and self.lanes[leg[n+1]].kind == ROAD:
                        since += l.length if l.kind != ROAD else 0
                        continue
                    old = next((i for i, q in enumerate(self.stops) if q.lane == k or q.lane in (l.left, l.right)), None)
                    if old is not None and since > 25 and self.stops[old].lane == k:
                        mine.append(old)
                        self.stops[old].routes.append(r.number)
                        since = l.length-self.stops[old].s
                        continue
                    if since+l.length < 62 or l.length < 17 or l.left >= 0 or l.enter and l.length < 40:
                        since += l.length
                        continue
                    best = None
                    for s in np.arange(6.5, l.length-6.5, 1.):
                        p, d, m, room = self.kerb(l, s)
                        pole = p+m*(room+.55)
                        if room > 2.8 or float(self.W.clear(pole)) < .12:
                            continue
                        if min((np.linalg.norm(pole-q.at) for q in self.stops), default=99) < 9:
                            continue
                        v = abs(since+s-78)/40+.5*(s > l.length-9)+.3*(room < .9)
                        if best is None or v < best[0]:
                            best = (v, s, room, pole, m)
                    if best is None:
                        since += l.length
                        continue
                    _, s, room, pole, m = best
                    place = self.W.put('stop', pole, math.atan2(-m[0], -m[1]), 14, link=len(self.stops))
                    if place is None:
                        since += l.length
                        continue
                    mine.append(len(self.stops))
                    self.stops.append(Stop(k, float(s), float(max(0., min(room-BUS['half']-.12, 1.3))), pole, len(self.W.places)-1, [r.number]))
                    since = l.length-s
                r.stops.append(mine)

    # ------------------------------------------------------------------------------------------ kerbs
    def put_bays(self):
        cross = {}
        for x in self.L.crossings:
            for k, a, b, *_ in x.lanes:
                cross.setdefault(k, []).append((a, b))
        shops = np.array([p.at for p in self.W.places if PLACES[p.kind] in ('shop', 'pub', 'cafe', 'works', 'office')])
        used = [q.at for q in self.stops]
        for l in self.lanes:
            if l.kind != ROAD or l.left >= 0:
                continue
            total = l.length
            if l.side in l.link.park:
                # Where the parked cars leave a gap for one more.
                s = 4.4
                while s+5.1 < total:
                    p, d, m, _ = self.kerb(l, s+.55)
                    room = float(medial.room(self.L.net.kerbs, p[None], m[None], 6.)[0])
                    off, k = room-.5, curvature(l.p)[min(len(l.p)-1, int(s))]
                    mid = p+m*off
                    box = Polygon([mid+d*a*(PITCH/2+.12)+m*b*.52 for a, b in ((1, 1), (-1, 1), (-1, -1), (1, -1))])
                    # Reversing in, his nose swings out: not into those who come the other way.
                    ok = 1.0 < off < 1.75 and abs(k) < .06 and (l.link.way or l.link.wide > 3) and all(not a-3.2 < s+.5 < b+3.2 for a, b in cross.get(l.ident, []))
                    if ok and not len(self.L.net.standing.query(box, 'intersects')):
                        self.bays.append(Bay(l.ident, s, off))
                        s += PITCH
                    else:
                        s += .3
            elif l.link.rank < 4.3 and not l.link.way and len(shops):
                s = 9.
                while s+8 < total:
                    p, d, m, room = self.kerb(l, s)
                    off = room-.55
                    near = (np.linalg.norm(shops-(p+m*(room+1.5)), axis=1) < 5).sum()
                    if near >= 2 and 1.0 < off < 1.8 and abs(curvature(l.p)[min(len(l.p)-1, int(s))]) < .05 and \
                            all(np.linalg.norm(q-p) > 9 for q in used) and all(not a-4 < s < b+4 for a, b in cross.get(l.ident, [])):
                        self.bays.append(Bay(l.ident, s, off, 1, 4.6))
                        used.append(p)
                        s += 26
                    else:
                        s += 2.


def _swept(path):
    from lanes import swept
    return swept(path, BUS['base'], BUS['half'], BUS['front'], BUS['rear'])
