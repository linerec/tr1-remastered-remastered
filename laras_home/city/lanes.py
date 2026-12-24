"""Lanes on the links of roadnet.py: left-hand traffic, turns, roundabouts, who gives way to whom, lights.

Everything a wheel may run on is a Lane: a stretch between two stop lines, a turn, a piece of a roundabout, or the
three-point turn at a dead end. A lane that needs somebody's leave carries its conflicts: the other lane, and the part
of each that both would like to have.
"""
import math
from collections import defaultdict
from dataclasses import dataclass, field

import networkx as nx
import numpy as np
import shapely
from scipy.spatial.distance import cdist
from shapely.geometry import LineString, Point, Polygon
from shapely.ops import unary_union

import medial
from growth import SIZE
from roadnet import STEP
from surface import lines

ROAD, TURN, RING, UTURN = range(4)
PLAIN, ZEBRA, LIGHTS = range(3)
FREE, GIVE, SIGNAL = range(3)
M = 1024/434.                                   # metres in a block
SPEED = {'dual': 17.9, 'avenue': 13.4, 'bridge': 13.4, 'road': 13.4, 'quay': 11., 'estate': 10.5, 'old': 8.}
BUS = dict(half=2.44/2/M, base=5.1/M, front=2.2/M, rear=2.1/M)
LOCK = 42.                                  # degrees; with this wheelbase a circle of 17 m between kerbs
NEAR = 1.1                                      # two centre lines closer than this cannot both be used


@dataclass
class Lane:
    p: np.ndarray
    kind: int
    speed: float                    # m/s
    ident: int = -1
    link: object = None
    side: int = 0                   # 1 a to b, -1 b to a
    index: int = 0                  # 0 next to the middle
    joint: int = -1                 # the junction a turn belongs to; the one a road lane arrives at
    yaw: np.ndarray = None          # only where the car does not look where it goes
    into: list = field(default_factory=list)
    out_of: list = field(default_factory=list)
    left: int = -1
    right: int = -1
    control: int = FREE
    level: float = 3.
    turn: int = 0                   # -1 right, 0 ahead, 1 left, 2 about
    bus: bool = True
    stage: int = -1                 # the light's stage that lets it go
    hold: float = 0.                # where it may wait inside the junction
    conflicts: list = field(default_factory=list)   # (other, a0, a1, b0, b1, yields, how)
    enter: bool = False             # begins or ends at the edge of the map
    leave: bool = False
    arm: tuple = None

    @property
    def length(self):
        return float(np.linalg.norm(np.diff(self.p, axis=0), axis=1).sum())

    def ends(self):
        a, b = self.p[1]-self.p[0], self.p[-1]-self.p[-2]
        return a/np.linalg.norm(a), b/np.linalg.norm(b)


@dataclass
class Crossing:
    at: np.ndarray
    along: np.ndarray               # the road's direction, away from the junction
    left: float                     # kerbs, seen that way
    right: float
    kind: int
    joint: int
    link: object
    end: int
    painted: bool = False
    lanes: list = field(default_factory=list)       # (lane, s0, s1, across0, across1)
    ident: int = -1


def arc(p):
    return np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]


def resample(p, step):
    s = arc(p)
    n = max(1, int(math.ceil(s[-1]/step)))
    t = np.linspace(0, s[-1], n+1)
    return np.stack([np.interp(t, s, p[:, k]) for k in (0, 1)], 1)


def curvature(p):
    d = np.diff(p, axis=0)
    l = np.maximum(np.linalg.norm(d, axis=1), 1e-9)
    a = np.unwrap(np.arctan2(d[:, 1], d[:, 0]))
    k = np.diff(a)/((l[:-1]+l[1:])/2)
    return np.r_[k[:1], k, k[-1:]] if len(k) else np.zeros(len(p))


def bend(a, b):
    return math.degrees(math.acos(np.clip(a@b, -1, 1)))


def painted(c, roads):
    """Where surface.paint() lays its stripes: (middle, direction away from the junction, half width, street)."""
    drive = roads.new_drive.buffer(-.5)
    out = []
    for s in c.streets:
        if not s.deck or s.kind not in ('road', 'avenue', 'dual', 'bridge', 'quay'):
            continue
        near = [o.line.buffer(o.deck/2+1.3, cap_style=2) for o in c.streets if o is not s and o.deck and o.line.distance(s.line) < 12]
        near += [Point(a, b).buffer(q+1.5) for a, b, q in c.circuses]
        clear = s.line.intersection(drive).difference(unary_union(near))
        for e in lines(clear):
            if e.length < 11:
                continue
            for t, way in ((1.3, 1), (e.length-1.3, -1)):
                p, q = e.interpolate(t), e.interpolate(t+way*.5)
                if min(p.x, p.y) < 6 or max(p.x, p.y) > SIZE-6 or roads.bridges.distance(p) < 1:
                    continue
                if min((Point(a, b).distance(p) for a, b, _ in c.circuses), default=99) < 14:
                    continue
                out.append((np.array([p.x, p.y]), 2*np.array([q.x-p.x, q.y-p.y]), s.deck/2-.25, s))
    return out


def trail(path, base):
    """The rear axle behind a front axle that follows the path."""
    d = path[1]-path[0]
    r = path[0]-d/np.linalg.norm(d)*base
    out = [r]
    for q in path[1:]:
        v = q-r
        r = q-v/np.linalg.norm(v)*base
        out.append(r)
    return np.array(out)


def steered(path, base):
    """How far the front wheels are turned on this path, in degrees."""
    d, t = (path-trail(path, base))/base, np.gradient(path, axis=0)
    t /= np.linalg.norm(t, axis=1)[:, None]
    return np.degrees(np.arcsin(np.clip(np.abs(d[:, 0]*t[:, 1]-d[:, 1]*t[:, 0]), 0, 1)))


def swept(path, base, half, front, rear):
    """Wheels and corners of a body on this path: (wheels, corners), each [points, 4, 2]."""
    b = trail(path, base)
    d = (path-b)/base
    n = np.stack([-d[:, 1], d[:, 0]], 1)
    w = half-.06
    wheels = np.stack([path+n*w, path-n*w, b+n*w, b-n*w], 1)
    f, r = path+d*front, b-d*rear
    return wheels, np.stack([f+n*half, f-n*half, r+n*half, r-n*half], 1)


class Lanes:
    def __init__(self, net, say=print):
        self.net, self.c, self.field, self.say = net, net.c, net.field, say
        self.lanes, self.crossings, self.unused, self.lost = [], [], [], []
        self.signals = {}
        self.zebras()
        self.directions()
        self.roads()
        self.squeeze()
        self.rings()
        self.turns()
        self.ends()
        self.prune()
        self.choose_lights()
        self.priorities()
        self.lights()
        self.cross()

    def add(self, lane):
        lane.ident = len(self.lanes)
        self.lanes.append(lane)
        return lane

    # ------------------------------------------------------------------------------------------ crossings
    def zebras(self):
        """A crossing on every arm: the painted one where there is one that makes sense, and the stop line behind it."""
        net = self.net
        best = {}
        for z in painted(self.c, net.roads):
            at, away, _, _ = z
            found = None
            for l in net.links:
                d = np.linalg.norm(l.p-at, axis=1)
                k = int(d.argmin())
                if d[k] > 1.1 or not 0 < k < len(l.p)-1:
                    continue
                t = l.p[k+1]-l.p[k-1]
                t /= np.linalg.norm(t)
                if abs(t@away) < .8:
                    continue
                end = 0 if t@away > 0 else 1
                if found is None or d[k] < found[0]:
                    found = (d[k], l, end, k if end == 0 else len(l.p)-1-k)
            if found is None:
                self.unused.append(z)
                continue
            _, l, end, back = found
            j = net.joints[l.a if end == 0 else l.b]
            others = [o.street.deck/2 for o, _ in j.arms if o is not l] or [2.]
            if j.kind != 'plain' or back*STEP < max(others)*.8+.6 or back > l.cut[end]+7 or len(l.p)-1-back-3-l.cut[1-end] < 8:
                self.unused.append(z)
                continue
            key = (l.ident, end)
            if key in best:
                old = best[key]
                if abs(old[0]-l.cut[end]) <= abs(back-l.cut[end]):
                    self.unused.append(z)
                    continue
                self.unused.append(old[1])
            best[key] = (back, z)
        for l in net.links:
            total = len(l.p)-1
            for end in (0, 1):
                j = net.joints[l.a if end == 0 else l.b]
                if j.kind in ('end', 'edge'):
                    continue
                mark = best.get((l.ident, end))
                k = mark[0] if mark else l.cut[end]
                if mark is None and total-k-2-l.cut[1-end] < 8:
                    continue                                # a link as short as this has one at its other end
                i = k if end == 0 else total-k
                t = l.p[min(i+1, total)]-l.p[max(i-1, 0)]
                t = t/np.linalg.norm(t)*(1 if end == 0 else -1)
                n = np.array([-t[1], t[0]])
                a, b = (float(medial.room(net.kerbs, l.p[i][None], q[None])[0]) for q in (n, -n))
                half = l.street.deck/2+.6
                x = Crossing(l.p[i].copy(), t, min(a, half), min(b, half), ZEBRA if mark else PLAIN, l.a if end == 0 else l.b, l, end, bool(mark))
                x.ident = len(self.crossings)
                self.crossings.append(x)
                l.cut[end] = k+(3 if mark else 2)
            # On a long stretch people cross where they please; here is where it pleases most of them.
            clear = total-sum(l.cut)
            n = int(clear*STEP/31)
            for i in range(n if l.street.kind != 'dual' else 0):
                k = l.cut[0]+int(clear*(i+1)/(n+1))
                for e in sorted(range(-20, 21), key=abs):   # between two parked cars
                    if not l.cut[0]+4 < k+e < total-l.cut[1]-4:
                        continue
                    t = l.p[k+e+1]-l.p[k+e-1]
                    t /= np.linalg.norm(t)
                    m = np.array([-t[1], t[0]])
                    a, b = (float(medial.room(net.kerbs, l.p[k+e][None], q[None])[0]) for q in (m, -m))
                    if not len(net.standing.query(LineString([l.p[k+e]+m*a, l.p[k+e]-m*b]).buffer(.42), 'intersects')):
                        k += e
                        break
                else:
                    continue
                half = l.street.deck/2+.6
                self.crossings.append(Crossing(l.p[k].copy(), t, min(a, half), min(b, half), PLAIN, -1, l, 0, ident=len(self.crossings)))

    # ------------------------------------------------------------------------------------------ which way
    def directions(self):
        """Two lanes each way on the broad roads, one on the others, and one way where two cars cannot pass."""
        self.narrow = []
        for l in self.net.links:
            s = l.clear()
            w = (l.left+l.right)[s] if s.stop-s.start > 1 else (l.left+l.right)
            l.wide = float(w.min())
            l.each = 2 if l.street.deck >= 7.5 and l.wide > 6.6 else 1
            if l.wide < 2.3:                                # with the clock round the town
                a, b = l.p[0]-(198., 294.), l.p[-1]-(198., 294.)
                l.way = 1 if a[0]*b[1]-a[1]*b[0] < 0 else -1
                self.narrow.append(l)

    # ------------------------------------------------------------------------------------------ road lanes
    def roads(self):
        for l in self.net.links:
            s = l.clear()
            if s.stop-s.start < 3:
                m = (s.start+s.stop)//2
                s = slice(max(0, m-2), m+2)
            line = medial.fair(l.p, 30)[s]
            l.line = line
            half = l.street.deck/2
            _, n = medial.normals(line)
            for side in (1, -1):
                if l.way == -side:
                    continue
                room = np.minimum((l.left if side == 1 else l.right)[s], half)
                k = min(6, max(1, len(room)//4))
                low = np.array([room[max(0, i-k):i+k+1].min() for i in range(len(room))])
                kernel = np.hanning(2*k+3)[1:-1]
                low = np.convolve(np.pad(low, k, 'edge'), kernel/kernel.sum(), 'valid')
                got = []
                for i in range(1 if l.way else l.each):
                    if l.way:
                        o = np.zeros(len(line))
                    elif l.each == 2:
                        o = low*(.25+.5*i)
                    else:
                        o = np.minimum(low/2, 1.25)
                    p = line+n*(o*side)[:, None]
                    if side == -1:
                        p = p[::-1]
                    p = medial.off_the_edge(self.field, medial.fair(resample(p, .6), 12), .8 if l.rank >= 2.9 and l.each == 1 and l.wide > 3 else .66)
                    if l.rank >= 2.9 and l.each == 1 and not l.way and l.wide > 3 and len(p) > 24:
                        # Where it meets a junction the kerb goes away in a corner: keep off that.
                        q = medial.off_the_edge(self.field, p, min(1.05, l.wide/2-.55))
                        t = np.minimum(np.arange(len(p)), np.arange(len(p))[::-1])
                        p = p+(q-p)*np.clip(1-(t-5)/7, 0, 1)[:, None]
                    j = l.b if side == 1 else l.a
                    lane = self.add(Lane(resample(p, 1.), ROAD, SPEED[l.street.kind], link=l, side=side, index=i, joint=j))
                    lane.enter = self.net.joints[l.a if side == 1 else l.b].kind == 'edge'
                    lane.leave = self.net.joints[j].kind == 'edge'
                    got.append(lane)
                l.lanes[side] = got
                if len(got) == 2:                           # index 1 lies to the left of index 0
                    got[0].left, got[1].right = got[1].ident, got[0].ident

    def squeeze(self):
        """Where two that meet in a bend would touch, the street is one way; a dead end stops short of it."""
        again = False
        for l in self.net.links:
            a, b = l.lanes.get(1), l.lanes.get(-1)
            if l.way or not a or not b or len(a[0].p) < 6:
                continue
            bodies = []
            for x in (a[0], b[0]):
                p = resample(x.p, .5)
                _, c = swept(p, 2.65*434/1024, .37, .36, .42)
                bodies.append([Polygon(q[[0, 1, 3, 2]]) for q in c])
            other = shapely.union_all(bodies[1])
            hit = [i for i, q in enumerate(bodies[0]) if q.intersection(other).area > .02]
            if not hit:
                continue
            ends = [self.net.joints[k].kind == 'end' for k in (l.a, l.b)]
            if any(ends):
                at = a[0].p[0]+0 if ends[0] else None
                cum = arc(a[0].p)[-1]
                near = (max(hit) if ends[0] else min(hit))*.5
                keep = cum-near if ends[0] else near
                if keep > 12:
                    n = int((keep-3)/STEP)                  # so many points are left of the link
                    if ends[0]:
                        first = max(0, len(l.p)-l.cut[1]-n)
                        l.p, l.left, l.right = l.p[first:], l.left[first:], l.right[first:]
                    else:
                        last = l.cut[0]+n
                        l.p, l.left, l.right = l.p[:last], l.left[:last], l.right[:last]
                    again = True
                del at
            else:
                p, q = l.p[0]-(198., 294.), l.p[-1]-(198., 294.)
                l.way = 1 if p[0]*q[1]-p[1]*q[0] < 0 else -1
                self.narrow.append(l)
                again = True
        if again:
            self.lanes = []
            for l in self.net.links:
                l.lanes = {}
            self.roads()

    def at(self, joint):
        """[(link, end, lanes in, lanes out, direction outwards)] of a junction."""
        out = []
        for l, end in self.net.joints[joint].arms:
            come, go = l.lanes.get(1 if end == 1 else -1, []), l.lanes.get(-1 if end == 1 else 1, [])
            q = l.line if end == 0 else l.line[::-1]
            t = q[min(3, len(q)-1)]-q[0]
            out.append((l, end, come, go, t/np.linalg.norm(t)))
        return out

    # ------------------------------------------------------------------------------------------ curves
    def curve(self, p0, d0, p1, d1, tight=2.2, clear=.6, big=False, others=None):
        """The smoothest way from one lane's end to another's beginning that stays on the road."""
        gap = np.linalg.norm(p1-p0)
        h = np.array([.12, .2, .28, .34, .4, .47, .55, .64, .74, .86, 1.])*gap
        a, b = [x.ravel() for x in np.meshgrid(h, h, indexing='ij')]
        t = np.linspace(0, 1, 41)[None, :, None]
        q0, q1, q2, q3 = p0[None, None], (p0+d0*a[:, None])[:, None], (p1-d1*b[:, None])[:, None], p1[None, None]
        q = (1-t)**3*q0+3*(1-t)**2*t*q1+3*(1-t)*t*t*q2+t**3*q3
        e1 = np.gradient(q, axis=1)
        e2 = np.gradient(e1, axis=1)
        v = np.maximum(np.linalg.norm(e1, axis=2), 1e-6)
        k = (np.abs(e1[..., 0]*e2[..., 1]-e1[..., 1]*e2[..., 0])/v**3)[:, 1:-1]
        room = self.field(q).min(1)
        cost = (k**2*v[:, 1:-1]).sum(1)+90*np.maximum(0, k.max(1)-1/tight)+60*np.maximum(0, clear-room)+.04*v.sum(1)
        if others is not None and len(others):              # cars that wait at the other lines
            d = np.sqrt(((q[:, ::2, None]-others[None, None])**2).sum(-1)).min((1, 2))
            cost += 30*np.maximum(0, 1.05-d)
        order = np.argsort(cost)
        best = order[0]
        if bend(d0, d1) > 6:                               # let the long vehicles have their say
            score = []
            for i in order[:70 if big else 10]:
                path = np.concatenate([p0-d0*np.arange(6, 0, -.5)[:, None], resample(q[i], .4), p1+d1*np.arange(.5, 7, .5)[:, None]])
                car, _ = swept(path, 2.55/M, .4, .8/M, .8/M)
                bus, _ = swept(path, BUS['base'], BUS['half'], BUS['front'], BUS['rear'])
                w0, w1 = float(self.field(car).min()), float(self.field(bus).min())
                score.append(cost[i]+80*max(0, .08-w0)+(50 if big else 2)*max(0, .09-w1))
            best = order[int(np.argmin(score))]
        return resample(q[best], .5)

    def fits(self, chain):
        """The least room a bus's wheels and its corners have on a chain of lanes."""
        parts = [chain[0].p]+[l.p[1:] for l in chain[1:]]
        path = resample(np.concatenate(parts), .4)
        wheels, body = swept(path, BUS['base'], BUS['half'], BUS['front'], BUS['rear'])
        a, b = self.field(wheels).min(1), self.field(body).min(1)
        return a, b, path

    # ------------------------------------------------------------------------------------------ roundabouts
    def rings(self):
        for i, j in enumerate(self.net.joints):
            if j.kind != 'ring':
                continue
            o, r = np.array(j.centre[:2]), 6.35
            arms = self.at(i)
            ang = [math.atan2(*((a[0].line[0] if a[1] == 0 else a[0].line[-1])-o)[::-1]) for a in arms]
            order = np.argsort(ang)[::-1]                   # with the clock
            arms, ang = [arms[k] for k in order], [ang[k] for k in order]
            m = len(arms)
            nodes = []                                      # (angle, what, arm)
            # Arms that meet the ring side by side share one way off and one way on.
            sets = [[0]]
            for k in range(1, m):
                if (ang[k-1]-ang[k]) % math.tau < math.radians(48):
                    sets[-1].append(k)
                else:
                    sets.append([k])
            if len(sets) > 1 and (ang[-1]-ang[0]) % math.tau < math.radians(48):
                sets[0] = sets.pop()+sets[0]
            for k, group in enumerate(sets):
                back = (ang[sets[k-1][-1]]-ang[group[0]]) % math.tau or math.tau
                on = (ang[group[-1]]-ang[sets[(k+1) % len(sets)][0]]) % math.tau or math.tau
                nodes.append((ang[group[0]]+min(math.radians(38), back*.46), 'out', group))
                nodes.append((ang[group[-1]]-min(math.radians(38), on*.46), 'in', group))
            j.angles = [round(math.degrees(x)) for x in ang]
            pieces = []
            for k in range(len(nodes)):
                a, b = nodes[k][0], nodes[(k+1) % len(nodes)][0]
                span = (a-b) % math.tau
                t = a-np.linspace(0, span, max(3, int(span*r/.7)+1))
                pieces.append(self.add(Lane(o+r*np.stack([np.cos(t), np.sin(t)], 1), RING, 7.5, joint=i, level=4.)))
            for k in range(len(nodes)):
                self.join(pieces[k-1], pieces[k])
            for k, a, what, arm in ((k, a, what, arm) for k, (a, what, group) in enumerate(nodes) for arm in group):
                p = o+r*np.array([math.cos(a), math.sin(a)])
                d = np.array([math.sin(a), -math.cos(a)])
                l, end, come, go, t = arms[arm]
                for x in (come if what == 'in' else go):
                    if what == 'in':
                        lane = self.add(Lane(self.curve(x.p[-1], x.ends()[1], p, d, 3.4), TURN, 7.5, joint=i, level=1., turn=1, control=GIVE))
                        self.join(x, lane)
                        self.join(lane, pieces[k])
                    else:
                        lane = self.add(Lane(self.curve(p, d, x.p[0], x.ends()[0], 3.4), TURN, 7.5, joint=i, level=4., turn=1))
                        self.join(pieces[k-1], lane)
                        self.join(lane, x)
                    lane.arm = (l.ident, end)

    def join(self, a, b):
        a.into.append(b.ident)
        b.out_of.append(a.ident)

    # ------------------------------------------------------------------------------------------ turns
    def turns(self):
        for i, j in enumerate(self.net.joints):
            if j.kind != 'plain':
                continue
            arms = self.at(i)
            wait = [(x, resample(x.p, .4)[-7:]) for _, _, come, _, _ in arms for x in come]+[(x, resample(x.p, .4)[:7]) for _, _, _, go, _ in arms for x in go]
            for l, end, come, go, out in arms:
                exits = []
                for m, e2, _, go2, out2 in arms:
                    if go2 and not (m is l and e2 == end):
                        a = math.degrees(math.atan2(-out[0]*out2[1]+out[1]*out2[0], -out@out2))
                        exits.append((a, go2))
                if not exits:
                    continue
                ahead = min(range(len(exits)), key=lambda k: abs(exits[k][0]))
                kinds = [0 if abs(a) < 32 or (k == ahead and abs(a) < 50) else (1 if a > 0 else -1) for k, (a, _) in enumerate(exits)]
                for x in come:
                    for kind, (a, go2) in zip(kinds, exits):
                        y = go2[-1] if kind == 1 else go2[0] if kind == -1 else go2[-1]
                        if len(come) == 2:
                            right = x.index == 0            # the lane by the middle
                            if kind == 1 and right and (0 in kinds or -1 in kinds) or kind == -1 and not right and (0 in kinds or 1 in kinds):
                                continue
                            if kind == 0:
                                if right and -1 in kinds and len(go2) < 2:
                                    continue
                                y = go2[min(x.index, len(go2)-1)]
                        p = self.curve(x.p[-1], x.ends()[1], y.p[0], y.ends()[0], big=l.rank >= 2.9 and y.link.rank >= 2.9,
                                       others=np.concatenate([q for k, q in wait if k is not x and k is not y and k.link is not None and
                                                              not (k.link is x.link and k.side == x.side) and not (k.link is y.link and k.side == y.side)] or [np.zeros((0, 2))]))
                        lane = self.add(Lane(p, TURN, min(x.speed, y.speed), joint=i, turn=kind, arm=(l.ident, end)))
                        self.join(x, lane)
                        self.join(lane, y)

    # ------------------------------------------------------------------------------------------ dead ends
    def ends(self):
        for i, j in enumerate(self.net.joints):
            if j.kind != 'end':
                continue
            (l, end, come, go, out), = self.at(i)
            if come and go:
                lane = self.about(come[-1], go[-1], l, end)
                lane.joint = i
                self.add(lane)
                self.join(come[-1], lane)
                self.join(lane, go[-1])

    def about(self, x, y, l, end):
        """A turn in the road, by forward and reverse gears. The lanes are cut back to where it begins."""
        base, lock = 2.55/M, 1.62                           # wheelbase; the rear axle's radius on full lock
        o = l.line[0] if end == 0 else l.line[-1]
        d = -self.at(l.a if end == 0 else l.b)[0][4]
        n = np.array([-d[1], d[0]])
        k = 0 if end == 0 else -1
        room = min(l.left[k], l.right[k], l.street.deck/2)
        x0, x1 = -float((x.p[-1]-o)@n), -float((y.p[0]-o)@n)    # across, to the right

        def run(first, back, start):
            X, Y, h = x0, -start, 0.
            s = [(X, Y, h)]
            for turn, way in ((first, 1), (back, -1), (math.pi-first-back, 1)):
                m = max(2, int(abs(turn)*lock/.18))
                for _ in range(m):
                    dh = turn/m
                    X += math.sin(h+dh/2)*way*lock*dh
                    Y += math.cos(h+dh/2)*way*lock*dh
                    h += dh
                    s.append((X, Y, h))
            return np.array(s)
        best = None
        for first in np.radians(np.arange(40, 141, 5)):
            for back in np.radians(np.arange(5, 131, 5)):
                if first+back >= math.pi-.05:
                    continue
                s = run(first, back, 0.)
                f = s[:, :2]+np.stack([np.sin(s[:, 2]), np.cos(s[:, 2])], 1)*base
                miss = abs(s[-1, 0]-x1)
                wheels = np.maximum(np.abs(f[:, 0]), np.abs(s[:, 0])).max()+.1
                cost = 8*miss+10*max(0, wheels-room)+.2*abs(first-1.5)
                if best is None or cost < best[0]:
                    best = (cost, s, f, wheels, miss)
        _, s, f, wheels, miss = best
        low = f[:, 1].max()                                 # the front axle goes no further than the lanes went
        s[:, 1] -= low+.15
        f[:, 1] -= low+.15
        keep = np.r_[True, np.linalg.norm(np.diff(f, axis=0), axis=1) > 1e-4]
        s, f = s[keep], f[keep]
        path = o-n*f[:, :1]+d*f[:, 1:]                      # across is to the right, which is -n
        look = d*np.cos(s[:, 2:3])-n*np.sin(s[:, 2:3])
        for q, at, last in ((x, path[0], True), (y, path[-1], False)):
            p = q.p if last else q.p[::-1]
            a = arc(p)
            gone = max(0., float((p[-1]-at)@d))
            m = max(3, int(a[-1]-gone))
            t = np.linspace(0, a[-1]-gone-.6, m)
            p = np.stack([np.interp(t, a, p[:, k]) for k in (0, 1)], 1)
            p = np.concatenate([p, [at]])
            q.p = p if last else p[::-1]
        return Lane(path, UTURN, 2.2, turn=2, bus=False, yaw=np.arctan2(look[:, 0], look[:, 1]), arm=(wheels, room, miss))

    # ------------------------------------------------------------------------------------------ what is left
    def prune(self):
        """Everything must be reachable from everywhere, the outside world being one place."""
        while True:
            g = nx.DiGraph()
            for l in self.lanes:
                g.add_node(l.ident)
                g.add_edges_from((l.ident, k) for k in l.into)
                g.add_edges_from((l.ident, k) for k in (l.left, l.right) if k >= 0)
                if l.leave:
                    g.add_edge(l.ident, 'out')
                if l.enter:
                    g.add_edge('out', l.ident)
            good = max(nx.strongly_connected_components(g), key=len)
            lost = [l for l in self.lanes if l.ident not in good]
            self.lost += [(l.kind, l.link.ident if l.link else None, l.link.street.name if l.link else '', tuple(l.p[0].round(1).tolist())) for l in lost]
            if not lost:
                return
            keep = [l for l in self.lanes if l.ident in good]
            new = {l.ident: i for i, l in enumerate(keep)}
            for l in keep:
                l.into, l.out_of = [new[k] for k in l.into if k in new], [new[k] for k in l.out_of if k in new]
                l.left, l.right = new.get(l.left, -1), new.get(l.right, -1)
            for i, l in enumerate(keep):
                l.ident = i
            self.lanes = keep
            for l in self.net.links:
                for s in l.lanes:
                    l.lanes[s] = [q for q in l.lanes[s] if any(q is k for k in keep)]

    # ------------------------------------------------------------------------------------------ lights and priorities
    def choose_lights(self):
        """The bigger crossings, some way apart."""
        score = []
        for i, j in enumerate(self.net.joints):
            if j.kind != 'plain' or len(j.arms) < 3:
                continue
            decks = sorted((l.street.deck for l, _ in j.arms), reverse=True)
            if sorted((l.rank for l, _ in j.arms), reverse=True)[2] < (2.9 if decks[0] < 8 else 1.9):
                continue
            centre = math.exp(-(math.dist(j.pos, (215, 265))/150)**2)
            score.append((decks[0]+decks[1]+1.6*decks[2]+(1.5*decks[3] if len(decks) > 3 else 0)+7*centre, i))
        self.lit = []
        for v, i in sorted(score, reverse=True):
            p = self.net.joints[i].pos
            if any(math.dist(p, self.net.joints[k].pos) < 26 for k in self.lit) or any(math.dist(p, q[:2]) < 24 for q in self.c.circuses):
                continue
            self.lit.append(i)
            if len(self.lit) == 17:
                break

    def priorities(self):
        by = defaultdict(list)
        for l in self.lanes:
            if l.kind != ROAD:
                by[l.joint].append(l)
        for i, j in enumerate(self.net.joints):
            mine = by.get(i, [])
            if j.kind in ('plain', 'signal'):
                arms = self.at(i)
                best = None
                for a in range(len(arms)):
                    for b in range(a):
                        v = arms[a][0].rank+arms[b][0].rank-bend(-arms[a][4], arms[b][4])/60
                        if best is None or v > best[0]:
                            best = (v, {(arms[a][0].ident, arms[a][1]), (arms[b][0].ident, arms[b][1])})
                j.main = best[1] if best else set()
                for x in mine:
                    main = x.arm in j.main
                    if i in self.lit:
                        x.control, x.level = SIGNAL, 3. if x.turn >= 0 else 2.
                    elif main:
                        x.level = 3. if x.turn >= 0 else 2.
                    else:
                        x.control, x.level = GIVE, {1: 1.2, 0: 1.1, -1: 1.}[x.turn]
            for a in range(len(mine)):
                for b in range(a):
                    self.conflict(mine[a], mine[b])
            for x in mine:
                stop = [c[1] for c in x.conflicts if c[5] == 1]
                if x.turn == -1 and x.level == 2. and stop:
                    wait = min(stop)-.45                    # for the front bumper
                    if wait > 2.6 and min(c[1] for c in x.conflicts if not c[6] & 4) > wait-2.4:
                        x.hold = wait
                if j.kind == 'ring' and x.control == GIVE and stop:
                    # Past the people first, then a look at the roundabout.
                    wait = min(c[1] for c in x.conflicts if not c[6] & 4)-.45
                    if wait > 3.6:
                        x.hold = wait

    def follows(self, x, y, steps=3):
        """y comes after x, a short piece of a roundabout or two later: that is one way, not two that meet."""
        return any(k == y.ident or steps > 1 and self.lanes[k].kind == RING and self.lanes[k].length < 3.5 and self.follows(self.lanes[k], y, steps-1) for k in x.into)

    def conflict(self, x, y):
        if x.kind == RING and y.kind == RING or self.follows(x, y) or self.follows(y, x):
            return
        p, q = resample(x.p, .2), resample(y.p, .2)
        d = cdist(p, q)
        a, b = np.flatnonzero(d.min(1) < NEAR), np.flatnonzero(d.min(0) < NEAR)
        if not len(a):
            return
        s, t = arc(p), arc(q)
        how = 4*bool(set(x.out_of) & set(y.out_of))+8*bool(set(x.into) & set(y.into))
        # 1: this one waits for the other, 2: the other way round, 0: first come
        yx = 0 if how & 4 or x.level == y.level else (1 if x.level < y.level else 2)
        x.conflicts.append((y.ident, s[a[0]], s[a[-1]], t[b[0]], t[b[-1]], yx, how))
        y.conflicts.append((x.ident, t[b[0]], t[b[-1]], s[a[0]], s[a[-1]], (0, 2, 1)[yx], how))

    def lights(self):
        """Stages: arms that face each other go together; everybody waits while people cross."""
        for i in self.lit:
            arms = sorted((a for a in self.at(i) if a[2]), key=lambda a: -a[0].rank)
            stages = []
            while arms:
                a = arms.pop(0)
                pair = min(arms, key=lambda b: bend(-a[4], b[4]), default=None)
                if pair is not None and bend(-a[4], pair[4]) < 50:
                    arms = [b for b in arms if b is not pair]
                    stages.append([a, pair])
                else:
                    stages.append([a])
            green = []
            for n, got in enumerate(stages):
                keys = {(a[0].ident, a[1]) for a in got}
                for x in self.lanes:
                    if x.kind == TURN and x.joint == i and x.arm in keys:
                        x.stage = n
                green.append(12.+4.*max(0, max(a[0].rank for a in got)-2)+(6. if len(got) == 2 else 0))
            for x in self.crossings:
                if x.joint == i:
                    x.kind = LIGHTS
            self.signals[i] = dict(green=green, walk=9., clear=6., arms=stages)
            self.net.joints[i].kind = 'signal'

    def cross(self):
        """Where every lane meets every crossing."""
        by = defaultdict(list)
        for l in self.lanes:
            by[('l', l.link.ident) if l.kind == ROAD else ('j', l.joint)].append(l)
        for x in self.crossings:
            t = x.along
            n = np.array([-t[1], t[0]])
            for l in by['l', x.link.ident]+by['j', x.joint]:
                p = resample(l.p, .1)
                q = p-x.at
                k = np.flatnonzero((np.abs(q@t) < .62) & (q@n < x.left+.2) & (q@n > -x.right-.2))
                if len(k):
                    s = arc(p)
                    x.lanes.append((l.ident, s[k[0]], s[k[-1]], float((q@n)[k].min()), float((q@n)[k].max())))
