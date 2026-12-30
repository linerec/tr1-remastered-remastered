"""The 1988 extension. Distances on the plan measured uphill from the park.
Re-survey each time the HILL field or the paved road changes."""
import math
import numpy as np
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree

import beacon_line as hill
import rope_line as line
from fit_climb import FACE

M, B = hill.M, hill.B
PARK, DECK = (293.5, 401.), 1.54
SUMMIT = hill.place(*hill.CABLE)
O, D, LENGTH = line.leg(PARK, SUMMIT)
R = line.right(D)
LANDING = (313.75, 408.25)
HEAD = hill.place(*hill.ZIP)
A, F, RUN = line.leg(HEAD, LANDING)
# Unloaded wire, metres. The same ten floats go to zip::Wire.
WIRE = np.array([*A, *F, RUN, hill.TOP+7., 8.1, 4., 14., .085], '<f4')
G = line.GAUGE/2


def sample(field, p):
    return map_coordinates(field, (p/B*2).reshape(-1, 2).T, order=1, mode='nearest', output=float).reshape(p.shape[:-1])/M


class Land:
    def __init__(self, sec):
        self.old = np.frombuffer(sec[b'HGHT'], '<i2').reshape(2049, 2049)
        u, v, w, h = np.frombuffer(sec[b'HILL'], '<i4', 4)
        self.corner = np.array([u, v])*B/2
        self.field = np.frombuffer(sec[b'HILL'], '<f4', offset=32).reshape(w, h)
        # The new road is made of short paving faces. Keep clear of all
        # of them, including steps, lay-bys and the foot road.
        faces = np.frombuffer(sec[b'STEP'], FACE)['p']
        a = faces[faces[:, 0, 2] >= 512*1024][:, :, ::2].reshape(-1, 2)/M
        self.road = cKDTree(a)

    def ground(self, p):
        p = np.asarray(p)
        return np.where(p[..., 1] >= 512*B, sample(self.field, p-self.corner), sample(self.old, p))

    def marks(self):
        # The first span crosses an overhead relay, then a viaduct. Long
        # reach over the terraces to the green verge beyond the ring road.
        points = [(0., DECK+4.57), (10., DECK+4.57), (39.25, 31.4), (161., 47.), (246., 35.)]
        # Pick clear ground between road crossings. Penalise steep footings.
        picks = []
        for target in range(59, 559, 67):
            t = np.arange(target-26, target+26, .5)
            q = O+D*(LENGTH-t[:, None])
            distance = self.road.query(q)[0]
            slope = np.ptp([self.ground(q+i*R+j*D) for i in (-1, 1) for j in (-1, 1)], axis=0)
            cost = abs(t-target)+14*slope
            cost[distance<7.] = np.inf
            assert np.isfinite(cost.min()), ('no pylon site near', target)
            picks.append(t[cost.argmin()])
        # On a sharp shoulder allow the next span to rise above the
        # straight slope, with enough headroom for a crown on either lane.
        ranges = np.array([13., 29., *picks, LENGTH-246.])
        heights = [hill.CABLE_DECK+4.57, hill.TOP+10.]
        heights.extend(float(self.ground(O+D*(LENGTH-s)))+23 for s in picks)
        # Lift the first two woodland spans above the long southern crowns.
        heights[-2] += 5.
        heights[-1] += 5.
        heights.append(points[-1][1])
        for i in range(1, len(ranges)-1):
            t = np.linspace(*ranges[i:i+2], 160)
            q = O+(LENGTH-t[:, None])*D
            y = np.max([self.ground(q+r*R) for r in (-5., -2., 0., 2., 5.)], 0)
            margin = np.interp(t, ranges, heights)-y
            need = max(0., 13.-margin.min())
            heights[i] += need
            if i+2 < len(ranges):
                heights[i+1] += need
        # Over the brow the rope must not break too sharply for the wheels of the last tower: the one below it stands taller.
        def turn():
            a = math.atan2(heights[1]-heights[0], ranges[1]-ranges[0])
            return math.degrees(a+math.atan2(heights[1]-heights[2], ranges[2]-ranges[1]))
        while turn() > 48.:
            heights[2] += .25
        points.extend((LENGTH-s, h) for s, h in list(zip(ranges, heights))[-2::-1])
        points.append((LENGTH, heights[0]))
        assert np.min(np.diff(np.array(points)[:, 0])) > 6
        line.LEVEL[id(points)] = (0., 10., LENGTH-13., LENGTH)
        return points


class Loop:
    def __init__(self, land):
        self.marks = land.marks()
        self.height = line.height(self.marks)
        # Both runs use precisely the same samples over each sheave.
        s = np.unique(np.concatenate([np.linspace(a, b, math.ceil((b-a)/1.4)+1)
                                      for (a, _), (b, _) in zip(self.marks, self.marks[1:])] +
                                     [np.arange(a-3., a+3.01, .25) for a, _ in self.marks[1:-1]]))
        s = s[np.r_[True, np.diff(s)>.035]]
        y = np.array([self.height(t) for t in s])
        slow = (s < line.STAND) | (s > LENGTH-line.STAND)
        self.cuts, rows, flags = [], [], []
        for sign in (1, -1):
            idx = np.arange(len(s))[::sign]
            p = O+s[idx, None]*D+sign*G*R
            q = np.column_stack([p[:, 0], y[idx], p[:, 1]])
            self.cuts.extend(sum(map(len, rows))+int(abs(s[idx]-a).argmin()) for a, _ in self.marks)
            rows.append(q[:-1])
            flags.append(slow[idx][:-1])
            theta = np.arange(48)*math.pi/48
            w = O+(LENGTH if sign>0 else 0)*D+sign*G*(np.cos(theta[:, None])*R+np.sin(theta[:, None])*D)
            rows.append(np.column_stack([w[:, 0], np.full(len(w), y[idx[-1]]), w[:, 1]]))
            flags.append(np.ones(len(w), bool))
        self.path = np.vstack(rows)
        self.table, self.lap = line.table(path=(self.path, np.concatenate(flags)))
        self.count = math.ceil(self.lap/15.5)
        self.cuts.sort()
        self.towers = []
        for a, _ in self.marks[2:-2]:
            u, v = (O+D*a)/B
            h = self.height
            m, n = a-line.ROUND, a+line.ROUND
            # The ladder is on the downhill side. Measure its doorstep and
            # the four corners of the foundation separately on a steep bank.
            def patch(lo, hi):
                return land.ground(np.array([O+D*(a+j)+R*i for i in (-.77, 0., .77)
                                             for j in (lo, (lo+hi)*.5, hi)]))
            base, pad = patch(-.77, .77), patch(-1.98, -.77)
            levels = (base.min()-.17, base.max()+.28, pad.min()-.19, pad.max()+.09)
            self.towers.append(dict(number=len(self.towers)+1, u=u, v=v, way=D, rope=h(a), path=self.path, levels=levels,
                                    slopes=(h(m)-h(m-1), h(n+1)-h(n))))
        self.check(land)

    def check(self, land):
        p = self.path
        dist = (p[:, ::2]-O)@D
        exposed = (dist>=15.) & (dist<=LENGTH-18.)
        low = np.max([land.ground(p[:, ::2]+r*R) for r in np.linspace(-2.25, 2.25, 13)], 0)
        drop = p[:, 1]-low
        clear = drop[exposed].min()-math.hypot(line.UNDER, line.WIDE)
        print('hill clearance over ground', clear, 'highest', drop.max(), 'lap', self.lap, 'cabins', self.count)
        assert clear >= 2.5 and drop.max() < 60, p[exposed][drop[exposed].argmin()]
        assert self.lap/self.count <= 16 and np.all(np.diff(self.table[:, 3])>0)

    def spans(self):
        path = self.path
        axis = np.roll(path, -1, 0)-np.roll(path, 1, 0)
        axis /= np.linalg.norm(axis, axis=1, keepdims=True)
        side = np.cross([0, 1, 0], axis)
        side /= np.linalg.norm(side, axis=1, keepdims=True)
        up = np.cross(axis, side)
        for a, b in zip(self.cuts, self.cuts[1:]+[len(path)]):
            i = np.arange(a, b+1)%len(path)
            yield path[i], side[i], up[i]
