"""run.py fit_j_stairs OLD NEW. The bridge from platform to platform at Kingsmere Central, the liner's two gangways, and
three flights that were laid as single slabs.

Until now the station's bridge had three flights of thirty steps without a landing, each of them shut at its head by the
bridge's own girder; a lamp hung in the middle of every flight, a bench stood in one, and nothing along the bridge
stopped a body. Now it is the lattice bridge that a Victorian company put up at its better stations, with the stairs of
the railway inspectors' book: at most sixteen steps in a flight, rise 159 mm, going 300 mm, a landing two metres long,
two metres clear between the handrails, those 880 mm over the nosings, nothing across the way.
The gangways get a flap to the quay (they began with a kerb 29 cm high), cleats, and rails that hold.

As in fit_j_bridge.py everything that is seen and everything that is walked on comes from the same numbers. The station's
metres are those of station.py: x east, z south, y from the forecourt.
"""
from math import ceil, cos, sin, radians
from pathlib import Path
import struct
import sys

import numpy as np
import bodies
import holds as h
from kit import Kit, M, Ready, lighten, rgb
from mesh import MAT
from pack import MESH, THING, VERTEX, CHNK
from fit_j_bridge import Bridge, FACE, PLAT, TREAD, paint, stone, steel, zinc, X, Y, Z
from fit_j_line2 import Works
import station as st

YB, FLOOR = st.PLAT+5.1, st.PLAT        # the deck, the platforms
WEST, EAST = 19.5, 22.5                 # the two girders
SOUTH, NORTH = 9.35, -22.2              # the ends of the deck
FLIGHTS = (8., -6., -20.8)
# First and last slab centres (east block, metres up, north block), number of treads.
SLABS = (((332.592, .378, 74.377), (331.831, 1.321, 74.430), 7),
         ((349.281, .170, 151.212), (350.403, 1.700, 151.212), 10))
N, G, REST = 16, .30, 2.0               # risers in a flight, going, the landing between
RISE = (YB-FLOOR)/(2*N)
HALF, CLEAR = 1.10, 1.01                # to the lattice, to the handrail
TOP, WAIST = 1.25, .30
OPEN = HALF+.07
iron, dark, cream, ox = paint(58, 92, 84), paint(44, 66, 62), paint(222, 212, 184), paint(120, 38, 34)
edge = paint(226, 222, 206, 'paintline')
glow = paint(255, 226, 170, 'lamp')
SIGNS = (['PLATFORM 1', 'WAY OUT'], ['PLATFORMS', '2 AND 3'], ['PLATFORM 4'])


class Town(Works):
    def __init__(self, old):
        super().__init__(old)
        self.plats, self.treads, self.lights, self.moved, self.slides = [], [], [], {}, {}
        self.names = self.sec[b'PNAM'].decode().split('\0')[:-1]
        self.things = self.things.copy()

    def named(self, name):
        return np.nonzero(self.things['mesh'] == self.names.index(name)+self.head[3])[0]


class Iron(Bridge):
    """Lattice ironwork in a frame of its own; level 0 near, 1, 2 far."""
    def __init__(self, town, base, angle, level):
        Kit.__init__(self, fine=level == 0, seed=7)
        c, s = cos(radians(angle)), sin(radians(angle))
        self.town, self.level, self.touch, self.key = town, level, level == 0, ''
        self.base, self.axes = np.asarray(base, float), np.array([[c, 0, s], [0, 1, 0], [s, 0, -c]])
        self.R, self.hand = self.axes*[1, 1, -1], np.sign(np.linalg.det(self.axes))
        self.spec = dict(post=iron, bar=cream, hand=ox)

    def trellis(self, P, low, high, cell, w, mat):
        """Flat bars crossing each other between two lines over the path P."""
        P = np.asarray(P, float)
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
        H, L = high-low, s[-1]
        n = max(1, round(L/cell))
        a = np.arange(-ceil(H/L*n), n)*L/n
        for up in (True, False):
            u = np.stack([a, a+H], 1)
            v = np.array([0, H] if up else [H, 0], float)[None].repeat(len(a), 0)
            t = np.clip((np.array([0, L])[None]-a[:, None])/H, 0, 1)
            t = np.stack([t[:, 0], t[:, 1]], 1)
            keep = t[:, 1]-t[:, 0] > .02
            t = t[keep]
            uu = u[keep, :1]+(u[keep, 1:]-u[keep, :1])*t
            vv = v[keep, :1]+(v[keep, 1:]-v[keep, :1])*t
            q = np.stack([np.interp(uu, s, P[:, i]) for i in range(3)], -1)
            q[..., 1] += low+vv
            self.bars(q[:, 0], q[:, 1], w, mat, .009 if up else .013)

    def parapet(self, P, into, posts=2.3, brace=True, hand=.88):
        """The lattice, its chords, its posts with the curved stays outside, the handrail inside."""
        P = np.asarray(P, float)
        into = np.asarray(into, float)
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
        at = lambda t: np.stack([np.interp(t, s, P[:, i]) for i in range(3)], -1)
        if self.level == 2:
            self.line(P+(TOP-.04)*Y, .08, iron, .07)
            self.line(P+.08*Y, .06, iron, .06)
            a, b = P+.1*Y, P+(TOP-.06)*Y
            self.quads(np.stack([a[:-1], a[1:], b[1:], b[:-1]], 1), ('net', cream[1]), two=True)
            return
        self.trellis(P, .11, TOP-.085, .21 if self.level == 0 else .42, .034 if self.level == 0 else .055, cream)
        self.line(P+.085*Y, .075, iron, .05)
        self.line(P+(TOP-.075)*Y, .085, iron, .03)
        self.tube(P+(TOP-.034)*Y, .034, iron, 8 if self.fine else 5)
        n = max(1, round(s[-1]/posts))
        t = np.linspace(0, s[-1], n+1)
        q = at(t)
        self.bars(q-.12*Y, q+(TOP-.05)*Y, .062, iron, .062)
        if self.level == 0:
            r = q+(TOP-.07)*Y
            self.boxes(np.c_[r-[.05, .025, .05], r+[.05, .02, .05]], iron)
            if brace:
                for p in q[1:-1] if n > 1 else []:
                    k = np.array([(-.30, .30), (-.10, .345), (.13, .30), (.36, .19), (.60, .09), (.86, .045)])
                    self.tube([p-e*into+y*Y for y, e in k], .015, iron, 6)
        # A rail for the hand, on brackets.
        g = P-0*Y+(CLEAR and (HALF-CLEAR))*into+hand*Y
        self.tube(g, .024, ox, 7 if self.fine else 4)
        if self.level == 0:
            m = at(np.linspace(.25, s[-1]-.25, max(2, round(s[-1]/1.4))))+hand*Y
            self.bars(m-.02*Y, m+(HALF-CLEAR)*into-.02*Y, .016, iron, .022)

    def newel(self, x, z, y, high=1.42, wide=.15):
        """A square cast post with a ball on its cap."""
        self.box(x-wide/2, y-.32, z-wide/2, x+wide/2, y+high, z+wide/2, iron)
        if self.level < 2:
            w = wide/2+.022
            for a, b in ((-.02, .10), (high-.17, high-.13), (high, high+.045)):
                self.box(x-w, y+a, z-w, x+w, y+b, z+w, iron)
            self.lathe([(.03, 0), (.035, .03), (.03, .045), (.068, .10), (.074, .125), (.066, .16), (.035, .19), (0, .20)] if self.fine else [(.05, 0), (.07, .1), (0, .2)],
                       12 if self.fine else 6, ox, (x, y+high+.045, z), cap=False)
        if self.touch:
            self.wall((x-.06, z), (x+.06, z), .075, y-.3, y+high+.2)

    def lantern(self, x, z, y, high=2.5, rows=()):
        """A gas lantern of the old kind on a stem over a newel; its flame has been a bulb for a long time."""
        self.tube([(x, y+1.4, z), (x, y+high-.02, z)], [.042, .027], iron, 8 if self.fine else 5, cap=False)
        if self.level < 2:
            self.lathe([(.027, 0), (.055, .03), (.027, .07)], 8, iron, (x, y+1.98, z), cap=False)
            self.bars([(x-.2, y+high-.17, z)], [(x+.2, y+high-.17, z)], .02, iron, .02, caps=True)
        a = np.radians(45)
        self.lathe([(.075, 0), (.155, .37)], 4, glow, (x, y+high, z), cap=False, a0=a)
        self.lathe([(.175, .37), (.18, .40), (.115, .50), (.08, .52), (.085, .58), (.035, .63), (0, .70)], 4, iron, (x, y+high, z), cap=False, a0=a)
        if self.fine:
            for i in range(4):
                d = np.array([cos(a+i*np.pi/2), 0, sin(a+i*np.pi/2)])
                c = np.array([x, y+high, z])
                self.bars([c+.075*d], [c+.157*d+.375*Y], .018, iron, .018)
            self.lathe([(.05, -.05), (.085, -.02), (.085, .012)], 8, iron, (x, y+high, z), cap=False)
        if self.touch:
            p = self.world((x, y+high+.17, z))
            for row in rows:
                self.town.moved[row] = p


# ------------------------------------------------------------------------------------ the bridge at Kingsmere Central
def line(d):
    """The height of the nosings' line d metres from the head of a flight, and where it bends."""
    a = (N-1)*G
    q = np.array([(0, YB), (N*G, YB-N*RISE), (a+REST, YB-N*RISE), (a+REST+N*G, FLOOR), (99, FLOOR)])
    return np.interp(d, *q.T)


RUN = 2*(N-1)*G+REST
BENDS = np.array([0, N*G, (N-1)*G+REST, RUN+.10])


def flight(b, zf, sign, lamp):
    f = lambda d, y, z=0.: np.stack([WEST-np.asarray(d, float), np.broadcast_to(y, np.shape(d)), np.broadcast_to(zf+z, np.shape(d))], -1)
    mid = YB-N*RISE
    a = (N-1)*G
    # Strings: two channels that follow the nosings.
    prof = [(.035, -.27), (.035, .055), (-.035, .055), (-.035, -.27)]
    d = np.array([-.02, N*G-.15, a+REST-.05, RUN+.02])
    for j in (-1, 1):
        O = f(d, line(d), j*HALF)
        b.loft(O, np.tile(j*Z, (len(O), 1)), prof, iron, seed=3, ends=True)
        if b.level == 0:
            for y in (.045, -.262):
                b.line(O+y*Y+.0*Z, .105, iron, .016)
    steps = [(i*G, (i+1)*G, YB-(i+1)*RISE) for i in range(N-1)]+[(a+REST+i*G, a+REST+(i+1)*G, mid-(i+1)*RISE) for i in range(N-1)]
    w = HALF-.035
    if b.level < 2:
        s = np.array(steps)
        b.boxes(np.c_[WEST-s[:, 1]-.0, s[:, 2]-.045, np.full(len(s), zf-w), WEST-s[:, 0]+.0, s[:, 2], np.full(len(s), zf+w)], 'planks', ao=.92)
        b.boxes(np.c_[WEST-s[:, 1]-.018, s[:, 2]-.05, np.full(len(s), zf-w), WEST-s[:, 1]+.042, s[:, 2]+.004, np.full(len(s), zf+w)], edge)
        # Risers: a lattice again, so that light comes through and the snow falls out.
        for u, y in [(q[0], q[2]) for q in steps]+[(a, mid), (RUN, FLOOR)]:
            y0, y1 = y+.002, y+RISE-.046
            if b.level == 0:
                zz = np.linspace(-w, w, 15)
                p = np.array([[(WEST-u, y0, zf+zz[i]), (WEST-u, y1, zf+zz[i+1])] for i in range(14)]+[[(WEST-u, y1, zf+zz[i]), (WEST-u, y0, zf+zz[i+1])] for i in range(14)])
                k = np.array([0, .011, 0])
                b.quads(np.stack([p[:, 0]-k, p[:, 1]-k, p[:, 1]+k, p[:, 0]+k], 1), dark, two=True)
            else:
                b.quads([[(WEST-u, y0, zf-w), (WEST-u, y0, zf+w), (WEST-u, y1, zf+w), (WEST-u, y1, zf-w)]], dark, two=True)
    else:
        for u, v, ya, yb in ((0, a, YB, YB-(N-1)*RISE), (a+REST, RUN, mid, FLOOR+RISE)):
            q = np.array([f(u, ya-.1, -w), f(u, ya-.1, w), f(v, yb-.1, w), f(v, yb-.1, -w)])
            b.quads([q, q[::-1]], paint(120, 112, 98))
    for u, v, y in steps:
        q = np.stack([f(u, y, -w), f(u, y, w), f(v, y, w), f(v, y, -w)])
        b.tread(q)
    # The landing: planks on two cross girders, two columns below.
    x0, x1 = WEST-a-REST, WEST-a
    b.box(x0, mid-.05, zf-w, x1, mid, zf+w, 'planks', ao=.95)
    b.box(x0+.02, mid-.056, zf-w, x1, mid-.05, zf+w, dark)
    if b.level < 2:
        b.box(x0-.018, mid-.05, zf-w, x0+.042, mid+.004, zf+w, edge)
    for x in (x0+.35, x1-.35):
        b.bars([(x, mid-.17, zf-HALF)], [(x, mid-.17, zf+HALF)], .09, iron, .22, caps=True)
    b.floor_(f(a-.02, mid), f(a+REST+.01, mid), HALF, .24)
    for j in (-1, 1):
        x, z = (x0+x1)/2, zf+j*(HALF-.06)
        b.column(x, z, FLOOR, mid-.27, .085, iron, square=False)
        b.bars([(x0+.35, mid-.24, z)], [(x1-.35, mid-.24, z)], .12, iron, .07, caps=True)
        b.wall((x-.09, z), (x+.09, z), .10, FLOOR-.2, mid-.2, 8)
    # Floors under the treads (from inner corner to inner corner) and the stone at the foot.
    for u, y in ((0., YB), (a+REST, mid)):
        k = .03/G*RISE
        b.floor_(f(u-.03, y-RISE+k), f(u+a+.03, y-N*RISE-k), HALF, .22)
    # Both sides: lattice, handrail, what a body meets, and the way down on the top of it.
    for j in (-1, 1):
        P = f(BENDS, line(BENDS), j*HALF)
        b.parapet(P, -j*Z)
        b.guard(P, -j*Z, .25, out=.06)
        b.newel(P[-1][0]-.02, P[-1][2], FLOOR)
        if b.level < 2:                               # the handrail goes on past the last step and turns down
            e = f(np.array([RUN+.10, RUN+.36, RUN+.40]), np.array([FLOOR+.88, FLOOR+.86, FLOOR+.74]), j*CLEAR)
            b.tube(e, .024, ox, 7 if b.fine else 4)
        if b.touch:
            t = np.r_[.16, BENDS[1:3], RUN+.02]
            b.town.slides[zf, j] = b.world(f(t, line(t)+TOP+.012, j*HALF))
        x, z = WEST, zf+j*OPEN
        b.newel(x, z, YB, 1.36)
        if j > 0:
            b.lantern(x, z, YB, rows=lamp)
    # No dead corner below the lower flight: the lamp room, boarded in.
    d = np.r_[np.arange(a+REST-.05, RUN-.25, .6 if b.fine else 1.8), RUN-.2]
    top = line(d)-WAIST+.05
    for j in (-1, 1):
        for lo, hi, mat in ((0., .95, ('boards', rgb(72, 98, 88))), (.95, 9., ('boards', rgb(206, 196, 168)))):
            y0, y1 = np.minimum(FLOOR+lo, top), np.minimum(FLOOR+hi, top)
            p, q = f(d, y0, j*(HALF-.07)), f(d, y1, j*(HALF-.07))
            k = np.stack([p[:-1], p[1:], q[1:], q[:-1]], 1)
            ok = np.linalg.norm(np.cross(k[:, 2]-k[:, 0], k[:, 3]-k[:, 1]), axis=1) > 1e-4
            k = k[ok]
            n = np.cross(k[:, 2]-k[:, 0], k[:, 3]-k[:, 1])
            b.quads(k if n[0]@(j*Z) > 0 else k[:, ::-1], mat, ao=.95)
    x, y = WEST-d[0], top[0]
    for lo, hi, mat in ((FLOOR, FLOOR+.95, ('boards', rgb(72, 98, 88))), (FLOOR+.95, y, ('boards', rgb(206, 196, 168)))):
        q = np.array([(x, lo, zf-HALF+.07), (x, lo, zf+HALF-.07), (x, hi, zf+HALF-.07), (x, hi, zf-HALF+.07)])
        b.quads([q if np.cross(q[2]-q[0], q[3]-q[1])[0] > 0 else q[::-1]], mat)
    if b.level < 2:
        with b.facing((x, FLOOR, zf), X):
            b.box(-.47, 0, 0, .47, 2.0, .03, iron)
            b.box(-.41, .02, .03, .41, 1.94, .05, ('boards', rgb(86, 40, 36)))
            b.box(.28, .95, .05, .34, 1.08, .085, zinc)
            b.letters('LAMPS', 0, 1.52, .05, .11, edge, w=.018, deep=.003, lift=.003)
    for u, v in zip(d, d[1:]):
        b.wall(f(u, 0)[::2], f(v, 0)[::2], HALF-.05, FLOOR-.2, min(line(u), line(v))-WAIST, 10)
    if b.level < 2:
        for j in (-1, 1):
            b.plate((WEST-RUN+1.05, line(RUN-1.05)+.62, zf+j*(HALF+.045)), j*Z, 1.05, .40, ['CROSS THE LINE BY', 'THE FOOTBRIDGE ONLY'])
        b.plate((EAST-.075, YB+.68, zf), -X, 1.5, .5, sign)


def station_lamps(lamps, local):
    """The broad pool and the small bulb at each original flight, in station metres."""
    centres = local(lamps[:, :3])
    pairs = []
    for z in (8., -6., -20.):
        pair = []
        for x, y, reach in ((12., 10.62, 20.74), (17.62, 10.76, 1.)):
            close = np.linalg.norm(centres-[x, y, z], axis=1) < .05
            hit, = np.nonzero(close & (np.abs(lamps[:, 3]/M-reach) < .01))
            if len(hit) != 1:
                raise ValueError(f'expected one station lamp at {x}, {y}, {z}, found {len(hit)}')
            pair.append(int(hit[0]))
        pairs.append(pair)
    return pairs


def platform_bridge(b):
    lamps = b.town.station_lamps
    # Two plate girders under the lattice, cross girders, the planks.
    zz = np.array([NORTH, SOUTH])
    for x, o in ((WEST, -1), (EAST, 1)):
        O = np.array([(x, YB, z) for z in zz])
        b.loft(O, np.tile(o*X, (2, 1)), [(.03, -.46), (.03, -.02), (-.03, -.02), (-.03, -.46)], iron, seed=5, ends=True)
        for y, w in ((-.455, .2), (-.03, .16)):
            b.line(O+y*Y, w, iron, .022)
        if b.level == 0:                               # stiffeners and their rivets
            t = np.arange(NORTH+.4, SOUTH, 1.15)
            b.boxes(np.c_[np.full(len(t), x+o*.03-.03), np.full(len(t), YB-.44), t-.012, np.full(len(t), x+o*.03+.03), np.full(len(t), YB-.045), t+.012], iron)
    t = np.linspace(NORTH+.2, SOUTH-.2, 15)
    b.bars(np.c_[np.full(15, WEST), np.full(15, YB-.24), t], np.c_[np.full(15, EAST), np.full(15, YB-.24), t], .10, iron, .26)
    if b.level == 0:
        e = np.linspace(NORTH, SOUTH, 159)
        r = np.random.default_rng(4)
        shade = r.uniform(.80, 1., len(e))
        for i in range(4):                             # planks laid across, not all from the same year
            s = slice(i, len(e)-1, 4)
            n = len(e[:-1][s])
            b.boxes(np.c_[np.full(n, WEST+.03), np.full(n, YB-.05), e[:-1][s]+.006, np.full(n, EAST-.03), YB-r.uniform(0, .004, n), e[1:][s]-.006], 'planks', ao=float(shade[i]))
        b.box(WEST+.03, YB-.075, NORTH, EAST-.03, YB-.052, SOUTH, dark)
    else:
        b.box(WEST+.03, YB-.07, NORTH, EAST-.03, YB, SOUTH, 'planks')
    mid = (WEST+EAST)/2
    b.floor_((mid, YB, NORTH), (mid, YB, SOUTH), (EAST-WEST)/2, .3)
    # Parapets: whole on the east side, broken by the stairs on the west.
    cuts = [SOUTH]+[q for zf in FLIGHTS for q in (zf+OPEN, zf-OPEN)]+[NORTH]
    runs = [((WEST, z0), (WEST, z1), X) for z0, z1 in zip(cuts[::2], cuts[1::2])]
    runs += [((EAST, NORTH), (EAST, SOUTH), -X), ((WEST, SOUTH), (EAST, SOUTH), -Z), ((WEST, NORTH), (EAST, NORTH), Z)]
    for p, q, into in runs:
        P = np.array([(p[0], YB, p[1]), (q[0], YB, q[1])])
        long = np.linalg.norm(P[1]-P[0])
        if long > .5:
            b.parapet(P, into, brace=abs(into[0]) > 0)
        elif b.level < 2:
            b.box(min(p[0], q[0])-.02, YB+.05, min(p[1], q[1]), max(p[0], q[0])+.02, YB+TOP, max(p[1], q[1]), iron)
        b.guard(P, into, .45, out=.06)
        if abs(into[0]) and long > 1:
            u, v = P+.0*Y+(TOP)*Y
            b.hold(u+(v-u)*.12/long, v-(v-u)*.12/long, h.BEAM, .06)
    for x in (WEST, EAST):
        for z in (SOUTH, NORTH):
            b.newel(x, z, YB, 1.36)
    # Under each head four columns on one stone, with spandrels between them.
    for zf, sign, lamp in zip(FLIGHTS, SIGNS, lamps):
        c = np.array([mid, 0, zf])
        b.prism(c, (EAST-WEST+.62, 2*HALF+.72), FLOOR-.05, FLOOR+.17, stone(170, 164, 152), cut=.05, seed=9)
        b.wall((WEST-.2, zf), (EAST+.2, zf), HALF+.3, FLOOR-.05, FLOOR+.165, 8)
        for x in (WEST+.12, EAST-.12):
            for j in (-1, 1):
                z = zf+j*HALF
                b.column(x, z, FLOOR+.17, YB-.47, .125, iron, square=True)
                b.wall((x-.12, z), (x+.12, z), .13, FLOOR, YB-.46, 8)
            if b.level < 2:
                for j in (-1, 1):
                    t = np.linspace(0, np.pi/2, 7 if b.fine else 4)
                    r = HALF*.86
                    p = np.c_[np.full(len(t), x), YB-.47-r+r*np.sin(t), zf+j*(HALF-r+r*np.cos(t))]
                    b.tube(p, .022, iron, 6 if b.fine else 4)
                    if b.fine:
                        b.tube([(x, YB-.62-.18*cos(q), zf+j*(HALF-.27)+.18*sin(q)) for q in np.linspace(0, 2*np.pi, 13)][:-1], .012, iron, 5, closed=True)
        flight(b, zf, sign, lamp)


def old_ironwork(k):
    """What station.py drew there: the bridge, the lamps that hung in its stairs, the bench in one of them. (Its own lines.)"""
    fine, ir = k.fine, (st.P, st.IRON)
    x, w, yb = 21., 1.5, YB
    for d in (-w, w):
        k.lattice((x+d, yb-.2, -22.), (x+d, yb-.2, 9.), (x+d, yb+1.25, -22.), (x+d, yb+1.25, 9.), 20 if fine else 7, .12, ir, cross=fine)
    k.box(x-w, yb-.2, -22., x+w, yb, 9., 'planks')
    for zc in (8., -6., -20.8):
        for d in (-w, w):
            for e in (-1., 1.):
                k.column(x+d, zc+e, FLOOR, yb-.2, .13, ir, square=False)
        with k.at(x-w-.1, 0, zc, -90):
            nst = 30
            i = np.arange(nst if fine else 8)
            hh, run = (yb-FLOOR)/len(i), 9.4/len(i)
            k.boxes(np.stack([0*i-1.1, FLOOR+(len(i)-1-i)*hh, i*run, 0*i+1.1, FLOOR+(len(i)-i)*hh, (i+1)*run+.03], 1), ir, 'b')
            for s in (-1.1, 1.1):
                k.bars([(s, yb-.25, 0)], [(s, FLOOR-.05, 9.4)], .1, ir, .4)
                k.rail([(s, yb, 0), (s, FLOOR, 9.4)], 1.05, ir, 1.2, 2)
    zc = 8.
    for s in (-.32, .32):
        k.box(12.-1.1, FLOOR+.42, zc+min(0, s)*1.6, 12.+1.1, FLOOR+.48, zc+max(0, s)*1.6, 'planks')
    k.box(12.-1.1, FLOOR+.48, zc-.04, 12.+1.1, FLOOR+1., zc+.04, 'planks')
    for d in (-.9, .9):
        k.box(12.+d-.05, FLOOR, zc-.45, 12.+d+.05, FLOOR+.42, zc+.45, ir)
    for zc in (8., -6., -20.):
        z, y = st.curve(40, -1.2)
        yr = np.interp(-zc, -z, y)
        k.bars([(18., yr, zc)], [(18., FLOOR+4.6, zc)], .04, ir)
        k.lathe([(.42, FLOOR+4.1), (.36, FLOOR+4.35), (.08, FLOOR+4.6)], 10 if fine else 5, ir, (18., 0, zc), cap=False)
        k.lathe([(0.01, FLOOR+4.06), (.38, FLOOR+4.14)], 10 if fine else 5, ('lamp', rgb(255, 226, 170)), (18., 0, zc), cap=False)


def cut_out(k, vert, index, meshes):
    """The old ironwork's triangles become points in the station's meshes; nothing else changes its place."""
    from scipy.spatial import cKDTree
    want = {}
    for fine in (True, False):
        o = Kit(fine)
        old_ironwork(o)
        p, _, _, _, _, tri = o.arrays()
        want[fine] = cKDTree(p[tri].mean(1)), len(tri)
    found = {True: 0, False: 0}
    seen = {q: np.zeros(w[1], bool) for q, w in want.items()}
    for name in [n for n in k.names if n.startswith('station.')]:
        m = meshes[k.names.index(name)+k.head[3]]
        off = (k.things['p'][k.named(name)[0]]-k.site)@k.frame.T
        done = set()
        for level in range(3):
            a, n = int(m['first'][level]), int(m['count'][level])
            if not n or a in done:
                continue
            done.add(a)
            i = index[a:a+n].reshape(-1, 3)
            p = vert['p'][int(m['base'])+i.astype(np.int64)].astype(float)*float(m['scale'])+off
            d, near = want[level == 0][0].query(p.mean(1))
            hit = d < 3*float(m['scale'])
            i[hit] = i[hit][:, :1]
            found[level == 0] += int(hit.sum())
            seen[level == 0][near[hit]] = True
    print('old ironwork taken out', found, 'seen', {q: round(float(s.mean()), 4) for q, s in seen.items()})
    assert all(s.mean() > .97 for s in seen.values())
    # The iron steps and seats that led over the girder at the three heads.
    m = meshes[k.names.index('joy_st_central')+k.head[3]]
    a, n = int(m['first'][0]), int(m['count'][0])
    i = index[a:a+n].reshape(-1, 3)
    p = vert['p'][int(m['base'])+i.astype(np.int64)].astype(float)*float(m['scale'])*[1, 1, -1]+k.site
    q = (p-k.site)@k.frame.T/M
    hit = np.zeros(len(q), bool)
    for zf in FLIGHTS:
        hit |= ((q[..., 0] > 19.2) & (q[..., 0] < 20.5) & (q[..., 1] > 11.68) & (q[..., 1] < 13.06) & (np.abs(q[..., 2]-zf) < 1.25)).all(1)
    i[hit] = i[hit][:, :1]
    print('service steps taken out', int(hit.sum()))
    assert hit.sum() > 60


# ------------------------------------------------------------------------------------ the gangways
WIDE = 1.7


def gangway(b, run, rise, word):
    """From the quay (z = 0) up to the door in the shell (z = -run, y = rise)."""
    white, teak, rope = paint(230, 228, 220), 'teak', paint(196, 184, 152, 'cloth')
    canvas = paint(212, 210, 200, 'cloth')
    slope = np.hypot(run, rise-.12)
    a, c = np.array([0, .12, 0.]), np.array([0, rise, -run])
    f = lambda t, x=0., y=0.: a+(c-a)*np.asarray(t, float)[..., None]+x*X+y*Y
    half = WIDE/2
    # Boards on two bearers, a cleat across every step.
    n = max(3, int(slope/.95))
    b.sheet([[tuple(f(t, x)) for t in np.linspace(0, 1, 2)] for x in (-half, half)], teak, flip=True, smooth=False)
    b.sheet([[tuple(f(t, x, -.10)) for t in np.linspace(0, 1, 2)] for x in (-half, half)], white, smooth=False)
    for s in (-1, 1):
        O = f(np.array([0., 1.]), s*(half+.03))
        b.loft(O, np.tile(s*X, (2, 1)), [(.035, -.24), (.035, .05), (-.035, .05), (-.035, -.24)], white, ends=True)
    along = (c-a)/np.linalg.norm(c-a)
    up = np.cross(along, X)
    up = up if up[1] > 0 else -up
    if b.level < 2:
        t = np.arange(.42, slope-.1, .42)/slope
        b.bars(f(t, -half+.1)+.012*up, f(t, half-.1)+.012*up, .05, paint(150, 116, 78, 'wood'), .024)
        t = np.arange(.6, slope, 1.2)/slope
        b.bars(f(t, -half, -.16), f(t, half, -.16), .06, white, .1)
    # The flap: a chequered plate on hinges, whose lip lies on the quay.
    e = np.array([(0, .012, 1.0), (0, .125, -.02)])
    q = np.array([e[0]-.8*X, e[0]+.8*X, e[1]+.8*X, e[1]-.8*X])
    b.quads([q if np.cross(q[2]-q[0], q[3]-q[1])[1] > 0 else q[::-1]], zinc)
    g = q-[0, .012, 0]
    b.quads([g[::-1] if np.cross(q[2]-q[0], q[3]-q[1])[1] > 0 else g], steel)
    if b.level == 0:
        for z in np.linspace(.1, .92, 9):
            y = .012+.113*(1-z)/1.02
            b.bars([(-.74, y+.005, z)], [(.74, y+.005, z)], .012, steel, .008)
        for x in (-.6, 0, .6):
            b.tube([(x-.12, .13, -.01), (x+.12, .13, -.01)], .018, steel, 7)
        for s in (-1, 1):
            b.quads([[(s*.8-.03, .013+.003, .98), (s*.8+.03, .016, .98), (s*.8+.03, .13, 0), (s*.8-.03, .13, 0)]], paint(214, 176, 44, 'paintline'), two=True)
    b.floor_((0, .015, 1.0), (0, .125, 0.), half-.03, .14)
    b.floor_((0, .12, .02), (0, rise, -run), half, .3)
    # Surfaces for the feet too: the quay below has some, and the lower of two floors would win there.
    b.tread([(-half+.03, .015, 1.0), (half-.03, .015, 1.0), (half-.03, .125, 0), (-half+.03, .125, 0)])
    for u, v in zip(np.linspace(0, 1, n+1), np.linspace(0, 1, n+1)[1:]):
        b.tread([f(u, -half), f(u, half), f(v, half), f(v, -half)])
    # Rollers under the foot, so that she may rise with the tide.
    for s in (-1, 1):
        with b.at(s*(half-.18), .06, -.32, 0, 0, 90):
            b.lathe([(0, -.09), (.055, -.09), (.055, .09), (0, .09)], 12 if b.fine else 6, 'rubber')
    # Stanchions, rails, canvas laced between them.
    for s in (-1, 1):
        t = np.linspace(.02, 1, n+1)
        P = f(t, s*half)
        b.bars(P-.1*Y, P+1.06*Y, .045 if b.level < 2 else .06, white, .045)
        b.line(P[[0, -1]]+1.08*Y, .085, teak, .05)
        if b.level < 2:
            b.line(P[[0, -1]]+.10*Y, .03, white, .03)
            if b.level == 0:
                lace = np.linspace(.02, 1, n*8+1)
                L = f(lace, s*half)
                z = np.where(np.arange(len(lace)) % 2, 1.055, .985)
                b.tube(L+z[:, None]*Y+s*.004*X, .0055, rope, 4)
                z = np.where(np.arange(len(lace)) % 2, .105, .185)
                b.tube(L+z[:, None]*Y+s*.004*X, .0055, rope, 4)
        m = np.linspace(.02, 1, (n*3 if b.fine else 1)+1)
        belly = s*.028*np.abs(np.sin(np.linspace(0, n*np.pi, len(m))))
        lo, hi = f(m, s*half)+.17*Y, f(m, s*half)+1.0*Y
        mi = (lo+hi)/2+belly[:, None]*X
        b.sheet([[tuple(v) for v in (lo[i], mi[i], hi[i])] for i in range(len(m))], canvas, two=True, smooth=b.fine)
        b.guard(f(np.array([.01, 1.]), s*half), -s*X, .28, out=.05)
    # Trestle.
    p = f(.45)
    for s in (-1, 1):
        x = s*WIDE*.7
        b.bars([(x, .3, p[2]-.8), (x, .3, p[2]+.8)], [(s*half, p[1]-.1, p[2]-.1), (s*half, p[1]-.1, p[2]+.1)], .11, white)
        b.bars([(x, .33, p[2]-.85)], [(x, .33, p[2]+.85)], .1, white, .1, caps=True)
        for q in (-.8, .8):
            with b.at(x, .28, p[2]+q, 0, 0, 90):
                b.lathe([(0, -.07), (.28, -.07), (.28, .07), (0, .07)], 14 if b.fine else 6, 'rubber')
                b.lathe([(0, -.075), (.13, -.075), (.13, .075), (0, .075)], 10 if b.fine else 5, zinc)
        b.wall((x, p[2]-.9), (x, p[2]+.9), .10, 0, .6)
    b.bars([(-WIDE*.7, .33, p[2])], [(WIDE*.7, .33, p[2])], .08, white, .08)
    # The board over the foot.
    navy, ink = paint(26, 38, 66), paint(236, 226, 196)
    b.box(-half-.1, 2.35, -.32, half+.1, 2.90, -.24, navy)
    b.box(-half-.13, 2.90, -.34, half+.13, 2.94, -.22, white)
    b.bars([(-half-.05, .0, -.28), (half+.05, .0, -.28)], [(-half-.05, 2.4, -.28), (half+.05, 2.4, -.28)], .08, white)
    if b.level < 2:
        b.letters(word, 0, 2.50, -.24, .24, ink, wide=WIDE-.1, deep=.01)
        with b.facing((0, 2.5, -.32), -Z):
            b.letters('QUAY', 0, 0, 0, .24, ink, wide=WIDE-.1, deep=.01)
    for s in (-1, 1):
        b.wall((s*(half+.05), -.32), (s*(half+.05), -.24), .05, 0, 2.4)


# ------------------------------------------------------------------------------------ the town
def slab_rows(plats, foot, head, count):
    # The wheel and mole flights have even spacing. A new slab can split a run in the file.
    mid = (plats['a']+plats['b'])/[2048, 2*M, 2048]
    rows = []
    for centre in np.linspace(foot, head, count):
        hit, = np.nonzero(np.linalg.norm(mid-centre, axis=1) < .012)
        if len(hit) != 1:
            raise ValueError(f'expected one tread at {centre}, found {len(hit)}')
        rows.append(int(hit[0]))
    return rows


def ramp_under(k, plats, rows):
    """Treads that were laid as single slabs: the second of them stood in her way like a kerb. One slope under them, the treads on it."""
    r = plats[rows]
    a, b = r['a'].astype(float), r['b'].astype(float)
    mid = (a+b)/2
    n = len(r)
    g = (mid[-1]-mid[0])/(n-1)
    flat = g*[1, 0, 1]
    long = (b-a)[0]
    if abs(long@flat)/np.linalg.norm(long)/np.linalg.norm(flat) > .7:              # rows that run up the stair
        across = np.cross(flat, Y)
        across *= float(r['half'][0])/np.linalg.norm(across)
        wide = float(r['half'][0])
    else:
        across, wide = long/2, np.linalg.norm(long)/2
    p, q = mid[0]-g/2, mid[-1]+g/2
    p[1], q[1] = mid[0][1]-g[1], mid[-1][1]
    for c in mid:
        u, v = c-flat/2, c+flat/2
        w = np.stack([u-across, u+across, v+across, v-across])
        k.treads.extend([w[[0, 1, 2]], w[[0, 2, 3]]])
    s = plats[rows[0]]
    s['a'], s['b'], s['half'], s['thick'] = p, q, wide, min(float(r['thick'].max()), .3*M)
    for i in rows[1:]:   # keep the other rows below ground
        plats['a'][i][1] = p[1]-1.2*M
        plats['b'][i][1] = p[1]-1.2*M
        plats['thick'][i] = .05*M
    print('flight of', n, 'at', (mid[0][[0, 2]]/1024).round(2), 'wide', round(2*wide/M, 2), 'from', round(p[1]/M, 2), 'to', round(q[1]/M, 2))


def fit(old, new):
    if Path(old).resolve() == Path(new).resolve():
        raise ValueError('use separate folders')
    import numba
    numba.set_num_threads(min(4, numba.get_num_threads()))
    k = Town(old)
    sec = k.sec
    c, s = cos(radians(4)), sin(radians(4))
    row, = k.named('station.0.0')
    k.site, k.frame = k.things['p'][row].astype(float), np.array([[c, 0, s], [0, 1, 0], [s, 0, -c]])
    local = lambda p: (np.asarray(p, float)-k.site)@k.frame.T/M
    holds = np.frombuffer(sec[b'HOLD'], h.HOLD).copy()
    lamps = np.frombuffer(sec[b'LAMP'], '<f4').reshape(-1, 8).copy()
    k.station_lamps = station_lamps(lamps, local)
    tpts = np.frombuffer(sec[b'TPTS'], '<f4').reshape(-1, 4).copy()
    walls = np.frombuffer(sec[b'WALL'], bodies.WALL).copy()
    faces = np.frombuffer(sec[b'STEP'], FACE)
    plats = np.frombuffer(sec[b'PLAT'], PLAT).copy()
    meshes = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert, index = np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4').copy()
    # ---- the old bridge goes
    cut_out(k, vert, index, meshes)
    gone = []
    for name in ('fill_elbow', 'mend_shoe_st_banister0', 'mend_shoe_st_banister1'):
        for i in k.named(name):
            p = local(k.things['p'][i])
            if abs(p[0]-19.45) < .2 and abs(p[1]-12.9) < .3 and abs(p[2]-8) < 1.3:
                gone.append(int(i))
    assert len(gone) == 4, gone
    carrier = [i for i in gone if k.names[int(k.things['mesh'][i])-k.head[3]] == 'fill_elbow'][0]
    a, b = local(np.c_[walls['a'][:, 0], walls['low'], walls['a'][:, 1]]), local(np.c_[walls['b'][:, 0], walls['high'], walls['b'][:, 1]])
    mid = (a+b)/2
    sunk = (mid[:, 0] > 19.2) & (mid[:, 0] < 20.5) & (a[:, 1] > 11.6) & (b[:, 1] < 13.1) & np.isin(np.round(mid[:, 2], 1), np.round(FLIGHTS, 1))
    assert sunk.sum() == 9, sunk.sum()
    a, b = local(holds['a']), local(holds['b'])
    dead = (holds['kind'] == h.BEAM) & (np.abs(a[:, 1]-12.97) < .03) & (np.abs(b[:, 1]-12.97) < .03) & (a[:, 2] > -22.2) & (a[:, 2] < 9.2) & \
        ((np.abs(a[:, 0]-WEST) < .03) | (np.abs(a[:, 0]-EAST) < .03))
    assert dead.sum() == 8, dead.sum()
    a, b = local(plats['a']), local(plats['b'])
    flat = (np.abs(a[:, 0]-21) < .02) & (np.abs(b[:, 0]-21) < .02) & (np.abs(a[:, 1]-YB) < .02)
    deck, = np.nonzero(flat)
    stairs, = np.nonzero((np.abs(a[:, 0]-19.4) < .02) & (np.abs(a[:, 1]-YB) < .02) & (np.abs(b[:, 0]-10) < .02) & (np.abs(b[:, 1]-FLOOR) < .02))
    assert len(deck) == 1 and len(stairs) == 3, (deck, stairs)
    reuse = [int(deck[0]), *map(int, stairs)]
    p = local(faces['p'].reshape(-1, 3)).reshape(-1, 3, 3)
    # What feet found on the old ironwork: the slopes on the thirty steps, girders, treads, the bench. Not the platforms.
    high = p[..., 1].max(1) > FLOOR+.05
    box = lambda x0, x1, y1, z0, z1: ((p[..., 0] > x0) & (p[..., 0] < x1) & (p[..., 1] > FLOOR-.1) & (p[..., 1] < y1) & (p[..., 2] > z0) & (p[..., 2] < z1)).all(1)
    bare = box(19.2, 22.8, 13.2, -22.4, 9.4)
    for zf in FLIGHTS:
        bare |= box(9.9, 19.7, 13.2, zf-1.35, zf+1.35)
    bare &= high
    print('old surfaces under foot', int(bare.sum()))
    assert 400 < bare.sum() < 480, bare.sum()
    # ---- the gangways' old floors
    jobs = [('station', k.site, 4., platform_bridge, ())]
    for name, run, word in (('gangway_first', 9.5, '1ST CLASS'), ('gangway_after', 15.5, '3RD CLASS')):
        i, = k.named(name)
        o = k.things['p'][i].astype(float)
        q = (plats['a']-o)/M
        j, = np.nonzero((np.abs(q[:, 0]) < .02) & (np.abs(q[:, 2]) < .02) & (np.abs(q[:, 1]-.12) < .02))
        assert len(j) == 1 and k.things['yaw'][i] == 16384
        d = (plats['b'][j[0]]-plats['a'][j[0]])/M
        assert abs(d[0]+run) < .02
        reuse.append(int(j[0]))
        jobs.append((name, o, 90., gangway, (run, float(d[1])+.12, word)))
    # ---- single slabs under the big wheel and on the mole
    for foot, head, n in SLABS:
        ramp_under(k, plats, slab_rows(plats, foot, head, n))
    # ---- the new models, near, middle, far
    rows, vs, ix = [], [sec[b'VERT']], [index.tobytes()]
    nv, ni = len(vert), len(index)
    for name, base, angle, build, args in jobs:
        m = np.zeros((), MESH)
        m['base'] = nv
        for level in range(3):
            o = Iron(k, base, angle, level)
            build(o, *args)
            p, n, mat, ao, uv, tri = o.arrays()
            see = np.isin(mat, [MAT['net']])
            if level < 2:
                ao = lighten(p/M, n, tri, ao, ground=True, reach=2.2, rays=16 if level == 0 else 8, floor=.4, skip=see)
            if level == 0:
                size = max(.0625, np.abs(p).max()/31100)
                m['scale'], m['c'], m['r'] = size, (p.min(0)+p.max(0))*.5, np.linalg.norm(np.ptp(p, axis=0))*.5+2
                m['near'] = (26*M+m['r']*.5, 130*M, 0)
            v, t, _ = Ready((p, n, mat, ao, uv, tri)).finish(size)
            used, back = np.unique(t, return_inverse=True)
            m['first'][level], m['count'][level] = ni, len(t)
            vs.append(v[used].tobytes())
            ix.append((back.ravel()+nv-int(m['base'])).astype('<u4').tobytes())
            nv, ni = nv+len(used), ni+len(t)
        print(name, 'triangles', (m['count']//3).tolist(), flush=True)
        rows.append(m)
    # ---- slides on the new rails
    toys = bytearray(sec[b'TOYS'])
    at, more = len(tpts), []
    for i in range(0, len(toys), 96):
        name = toys[i:i+20].split(b'\0')[0].decode()
        if name.startswith('st_banister'):
            j, n = struct.unpack_from('<II', toys, i+24)
            p = local(tpts[j+n-1, :3])
            zf = min(FLIGHTS, key=lambda z: abs(z-p[2]))
            q = k.slides.pop((zf, 1 if p[2] > zf else -1))
            struct.pack_into('<II', toys, i+24, at+sum(map(len, more)), len(q))
            more.append(np.c_[q, np.full(len(q), tpts[j, 3])].astype('<f4'))
    assert not k.slides and len(more) == 6
    sec[b'TOYS'], sec[b'TPTS'] = bytes(toys), np.concatenate([tpts, *more]).tobytes()
    # ---- floors: six rows are used again, the rest goes in before the liner's, which are counted from the end
    fresh = np.array(k.plats, PLAT)
    plats[reuse] = fresh[:len(reuse)]
    end = len(plats)-int(np.frombuffer(sec[b'SHIP'], '<u4')[0])
    sec[b'PLAT'] = np.concatenate([plats[:end], fresh[len(reuse):], plats[end:]]).tobytes()
    tread = np.zeros(len(k.treads), FACE)
    tread['p'], tread['layer'] = np.array(k.treads), TREAD
    sec[b'STEP'] = np.concatenate([faces[~bare], tread]).tobytes()
    walls['high'][sunk] = walls['low'][sunk]+1
    walls['low'][sunk] -= 9000
    walls['high'][sunk] -= 9000
    sec[b'WALL'], sec[b'HOLD'] = walls.tobytes(), holds[~dead].tobytes()
    for i, p in k.moved.items():
        assert np.linalg.norm(lamps[i, :3]-p) < 9*M, i
        lamps[i, :3] = p
    sec[b'LAMP'] = lamps.astype('<f4').tobytes()
    print('floors', len(fresh), 'treads', len(tread), 'walls', len(k.collision), 'grips', len(k.grips), 'lamps moved', len(k.moved))
    # ---- models: the bridge before those of the ground, the gangways in the places of the old ones
    cut = k.head[4]
    for m, (name, *_) in zip(rows[1:], jobs[1:]):
        meshes[k.names.index(name)+k.head[3]] = m
        t = k.things[k.named(name)[0]]
        t['yaw'] = 0
    sec[b'VERT'], sec[b'INDX'] = b''.join(vs), b''.join(ix)
    sec[b'MESH'] = np.concatenate([meshes[:cut], np.array(rows[:1], MESH), meshes[cut:]]).tobytes()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += 1
    k.head[4] += 1
    sec[b'PNAM'] += b'station_footbridge\0'
    sec[b'BODY'] += bytes(bodies.BODY.itemsize)
    for i in gone:
        if i != carrier:
            k.things['far'][i] = 0
    t = k.things[carrier]
    q = t['p']/1024
    j = int(q[0])//32*16+int(q[2])//32
    t['p'], t['mesh'], t['yaw'], t['scale'], t['far'] = k.site, cut, 0, 4096, 1200*M
    far = k.site+(rows[0]['c']*[1, 1, -1])
    chunks['r'][j] = max(chunks['r'][j], np.linalg.norm(far-chunks['c'][j])+rows[0]['r'])
    chunks['high'][j] = max(chunks['high'][j], far[1]+rows[0]['r'])
    sec[b'CHNK'] = chunks.tobytes()
    sec[b'CFIT'] = np.union1d(np.frombuffer(sec[b'CFIT'], '<u4'), gone).astype('<u4').tobytes()
    k.save(new)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
