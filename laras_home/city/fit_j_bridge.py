"""run.py fit_j_bridge OLD NEW. The three footbridges over the Ringway, built anew.

Until now: a slab on three posts with one flight of thirty steps, no landing, holes at both heads and no
collision at the rails. Now the kind that was put up round British towns about 1970, to the measures of the
highway standard for footbridges: two metres clear between rails, flights of at most fourteen steps of six inches
with landings between them, rails 1.15 m high with bars a hand apart and a second rail for the hand, five metres
of air over the road, piers behind the kerbs and a plinth in the middle that takes a lorry.
The north one has no room for stairs on the works' side: there a ramp of one in ten winds down into the yard.

What is seen and what is walked on come from the same numbers: path() gives the line of the feet, and mesh,
floors, walls, grips, slides and the people's way (WALT) all follow it. A bridge's own metres: x across the road,
y up from the old foot, z along the road.
"""
from contextlib import contextmanager
from math import sin, cos, pi, ceil, floor
from pathlib import Path
import os
import struct
import sys

import numpy as np
import addcar
import bodies
import holds as h
import traffic as tr
from kit import Kit, M, Ready, lighten, rgb
from mesh import MAT
from pack import MESH, THING, VERTEX, CHNK
from fit_j_line2 import Works, WORDS
from fit_j_lantern import occupancy
import toykit as tk

X, Y, Z = np.eye(3)
PLAT = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)])
FACE = np.dtype([('p', '<f4', (3, 3)), ('layer', '<u4')])
WALT = np.dtype([('way', '<u4'), ('step', '<u4'), ('y', '<f4'), ('half', '<f4')])
PRMV = np.dtype([('row', '<u4'), ('place', tr.PLACE)])
TREAD = 2
G = .30                         # going of a step
IN, OUT = 12.53, 14.77          # the stairs and their landing, behind the kerb at 12.05
MID = (IN+OUT)/2
EDGE = 1.30                     # half the deck
RAIL = 1.155                    # middle of the parapet
TOP = 1.25                      # its top over the feet: nobody who runs against it goes over by himself
LAND = 1.60
WAIST = .34


def paint(r, g, b, kind='gloss'):
    return kind, rgb(r, g, b)


def stone(r, g, b):
    return paint(r, g, b, 'concrete')


zinc = paint(150, 155, 154, 'metal')
steel = paint(96, 101, 102, 'metal')
white = paint(236, 234, 224)
road = 'asphalt_old'
glow = paint(255, 214, 150, 'lamp')
blue = paint(24, 66, 138)

BRIDGES = {
    'football': dict(site=(54.1325, 185.4471), stone=stone(178, 172, 160), post=paint(112, 38, 46), bar=paint(222, 208, 172), hand=paint(122, 176, 205),
                     high=(5.92, 5.92), turn=(1, 1), flights=([13, 13, 13], [13, 13, 13]), sign='RR 11'),
    'south': dict(site=(176.6311, 54.6279), stone=stone(164, 161, 150), post=paint(44, 84, 66), bar=paint(62, 104, 84), hand=paint(226, 214, 176),
                  high=(6.86, 5.91), turn=(-1, -1), flights=([12, 12, 13], [14, 14, 14]), sign='RR 4',
                  node=(1, (15.3, -16.1))),      # not towards the bus stop: its queue stands on the other side, and the way ends at another corner
    'north': dict(site=(279.1048, 457.3854), stone=stone(188, 182, 168), post=paint(214, 206, 184), bar=paint(214, 206, 184), hand=paint(206, 96, 34),
                  high=(5.92, 5.92), turn=(None, 1), flights=(None, [13, 13, 12]), sign='RR 23')}
# The winding ramp: its middle, the radius of its middle line, its turns.
HUB, R, TURNS = np.array([-23.9, 0, -5.2]), 5.2, 1.75

# Original kind and block coordinates, then the new x, z in bridge metres.
MOVES = {
    'football': [
        ('lamp_double', 48.6229, 185.8867, 13.01, -2.7),
        ('lamp_double', 59.8515, 185.8557, -13.0, -2.7),
        ('lamp_double', 48.7810, 191.2448, 12.72, 18.7),
        ('lamp_double', 59.6183, 191.0038, -12.85, 18.7),
        ('bin_street', 48.4589, 187.0997, 13.4, -5.4),
        ('greens_verge_post', 59.7323, 185.4068, -13.1, -4.7),
        ('greens_speed_40', 59.7323, 185.4068, -13.1, -4.7),
        ('greens_verge_post', 59.8172, 191.2129, -12.6, 20.7),
        ('greens_verge_post', 48.6202, 191.4716, 12.6, 20.7),
        ('print2_cable_cab', 60.1020, 187.9241, -13.9, -7.0),
        ('yard97_park_seat_0', 47.9789, 188.3213, 14.4, -4.2),
        ('yard97_litter_1', 47.9908, 189.0689, 14.4, -2.6),
        ('yard97_grit_1', 48.3025, 192.8683, 13.0, 21.8)],
    'south': [
        ('lamp_double', 176.9885, 49.1528, -12.9, 2.9),
        ('lamp_double', 171.6746, 48.4758, -12.6, -17.9),
        ('lamp_double', 175.4664, 59.8854, 12.68, 2.9),
        ('lamp_double', 170.4645, 59.2481, 12.9, -19.9),
        ('greens_verge_post', 175.7947, 60.1651, 13.1, 4.4)],
    'north': [
        ('lamp_double', 278.8646, 451.5455, 13.28, -2.8),
        ('lamp_double', 273.7291, 450.4919, 12.9, 19.6),
        ('greens_verge_post', 277.8138, 462.8346, -13.2, -3.2),
        ('yard97_basket_bin_1', 278.7332, 450.2801, 17.1, 4.72),
        ('bin_street', 277.7484, 449.8055, 17.1, 7.24)]}
# A guard rail and a post in the new southern stairs.
GONE = {'south': [
    ('fill_end', 173.9412, 47.4764),
    ('fill_guard', 174.8410, 47.5888),
    ('greens_verge_post', 170.6499, 59.5239)]}


def noise(s, seed, step=1.):
    r = np.random.default_rng(seed).random(512)
    q = np.asarray(s, float)/step
    i = np.floor(q).astype(int)
    f = q-i
    f = f*f*(3-2*f)
    return r[i % 512]*(1-f)+r[(i+1) % 512]*f


class Bridge(Kit):
    """One of them, in its own metres; level 0 near, 1, 2 far. Only level 0 puts down what can be touched."""
    def __init__(self, town, key, level):
        super().__init__(fine=level == 0, seed=7)
        self.town, self.key, self.level = town, key, level
        self.spec = BRIDGES[key]
        self.base = town.origin[key]
        self.axes = town.axes[key]
        self.R = self.axes*[1, 1, -1]
        self.hand = np.sign(np.linalg.det(self.axes))
        self.touch = level == 0
        self.c = self.spec['stone']

    # -------------------------------------------------------------------------------- places
    def world(self, p):
        return self.base+M*(np.asarray(p, float)@self.axes)

    def ground(self, x, z):
        p = self.world((x, 0, z))
        return (self.town.ground(p[0], p[2])-self.base[1])/M

    def deck(self, x):
        a, b = self.spec['high']
        t = np.clip((np.asarray(x, float)+IN)/(2*IN), 0, 1)
        return a+(b-a)*t+.10*np.clip(1-(np.asarray(x, float)/IN)**2, 0, 1)

    @contextmanager
    def facing(self, c, f):
        """x to the right of who looks at it, y up, z out along f."""
        keep = self.R, self.o
        f = np.asarray(f, float)
        self.o = np.asarray(c, float)@self.R+self.o
        self.R = np.stack([self.hand*np.cross(f, Y), Y, f])@self.R
        yield self
        self.R, self.o = keep

    # -------------------------------------------------------------------------------- collision
    def floor_(self, a, b, half, thick):
        if self.touch:
            self.town.plats.append((self.world(a), self.world(b), half*M, thick*M, 1, (0, 0, 0)))

    def wall(self, a, b, half, low, high, matter=11):
        """a, b: x z; low, high in the bridge's metres."""
        if self.touch:
            p, q = self.world((a[0], low, a[1])), self.world((b[0], high, b[1]))
            self.town.collision.append((p[::2], q[::2], half*M, p[1], q[1], matter))

    def tread(self, q):
        if self.touch:
            q = self.world(q)
            self.town.treads.extend([q[[0, 1, 2]], q[[0, 2, 3]]])

    def hold(self, a, b, kind, width=0., out=X*0):
        if self.touch:
            self.town.grip(self.world(a), self.world(b), kind, width, np.asarray(out, float)@self.axes)

    # -------------------------------------------------------------------------------- shapes
    def loft(self, O, N, prof, mat, weight=None, seed=1, ends=False):
        """A section (out, up) drawn along O; its corners run anticlockwise with out to the right. weight: how much a corner gathers streaks."""
        O, N = np.asarray(O, float), np.asarray(N, float)
        q = np.asarray(prof, float)
        k = len(q)
        g = O[:, None]+N[:, None]*q[None, :, :1]+Y*q[None, :, 1:]
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(O, axis=0), axis=1))]
        w = np.zeros(k) if weight is None else np.asarray(weight, float)
        ao = 1-w[None]*(.25+.75*noise(s, seed, .55)*noise(s, seed+9, 2.3)*1.6)[:, None]
        for j in range(k):
            e = (j+1) % k
            f = np.stack([g[:-1, j], g[1:, j], g[1:, e], g[:-1, e]], 1)
            a = np.stack([ao[:-1, j], ao[1:, j], ao[1:, e], ao[:-1, e]], 1)
            d = q[e]-q[j]
            want = N[:-1]*d[1]-Y*d[0]
            n = np.cross(f[:, 2]-f[:, 0], f[:, 3]-f[:, 1])
            bad = (n*want).sum(1) < 0
            f[bad], a[bad] = f[bad][:, ::-1], a[bad][:, ::-1]
            keep = np.linalg.norm(n, axis=1) > 1e-9
            self.quads(f[keep], mat[j] if isinstance(mat, list) else mat, ao=a[keep].ravel())
        if ends:
            for i, sg in ((0, -1), (-1, 1)):
                along = (O[1]-O[0] if i == 0 else O[-1]-O[-2])*sg
                r = g[i]
                n = np.cross(r[1]-r[0], r[2]-r[0])
                self.poly(r if n@along > 0 else r[::-1], mat[1] if isinstance(mat, list) else mat, n=along/np.linalg.norm(along))
        return self

    def prism(self, c, size, y0, y1, mat, top=None, cut=.07, seed=3, axis=X):
        """An upright pier with taken-off corners, wider at the head if asked; size, top: along axis, across it."""
        u, v = np.asarray(axis, float), np.cross(axis, Y)
        def ring(s, y):
            a, b = s[0]/2, s[1]/2
            r = [(a, -b+cut), (a, b-cut), (a-cut, b), (-a+cut, b), (-a, b-cut), (-a, -b+cut), (-a+cut, -b), (a-cut, -b)]
            return np.array([np.asarray(c)+p*u+q*v+y*Y for p, q in r])
        top = top or size
        ys = [y0, y0+(y1-y0)*.55, y0+(y1-y0)*.86, y1] if self.fine else [y0, y0+(y1-y0)*.6, y1]
        t = [0, .12, .55, 1] if self.fine else [0, .15, 1]
        rings = [ring([size[i]+(top[i]-size[i])*w for i in (0, 1)], y) for y, w in zip(ys, t)]
        for a, b, ya in zip(rings, rings[1:], t[1:]):
            q = np.stack([a, np.roll(a, -1, 0), np.roll(b, -1, 0), b], 1)
            mid = q.mean(1)-np.asarray(c)
            mid[:, 1] = 0
            n = np.cross(q[:, 2]-q[:, 0], q[:, 3]-q[:, 1])
            bad = (n*mid).sum(1) < 0
            q[bad] = q[bad][:, ::-1]
            k = 1-.42*noise(np.arange(len(q)*4)*1.3+ya*7, seed)
            self.quads(q, mat, ao=k)
        r = rings[-1]
        n = np.cross(r[1]-r[0], r[2]-r[0])
        self.poly(r if n[1] > 0 else r[::-1], mat, .8)

    def fence(self, P, inward, high=TOP, hand=True, base=.13, post=None, bar=None, gap=.11):
        """Posts, bars a hand apart, a top rail, a rail for the hand on the side of the feet. P: the line of the feet under it."""
        P = np.asarray(P, float)
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
        at = lambda t: np.stack([np.interp(t, s, P[:, i]) for i in range(3)], -1)
        post, bar = post or self.spec['post'], bar or self.spec['bar']
        inward = np.broadcast_to(np.asarray(inward, float), P.shape)
        into = lambda t: np.stack([np.interp(t, s, inward[:, i]) for i in range(3)], -1)
        # Posts at every bend and at most a metre and a half apart; on a curve not at every chord.
        d = np.diff(P, axis=0)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
        bend = [0]+[i+1 for i in range(len(d)-1) if d[i]@d[i+1] < .985]+[len(P)-1]
        t = np.unique(np.concatenate([np.linspace(s[a], s[b], max(1, ceil((s[b]-s[a])/(1.5 if self.level < 2 else 3)))+1) for a, b in zip(bend, bend[1:])]).round(4))
        q = at(t)
        self.bars(q+.0*Y, q+(high-.01)*Y, .062 if self.level < 2 else .08, post, .062)
        self.line(P+(high-.022)*Y, .078, post, .044)
        if self.level == 2:
            a, b = P+base*Y, P+(high-.04)*Y
            self.quads(np.stack([a[:-1], a[1:], b[1:], b[:-1]], 1), ('net', bar[1]), two=True)
            return
        self.line(P+base*Y, .046, post, .03)
        n = max(2, int(round(s[-1]/(gap if self.level == 0 else gap*2))))
        r = at((np.arange(n)+.5)/n*s[-1])
        w = .019 if self.level == 0 else .03
        self.bars(r+base*Y, r+(high-.04)*Y, w, bar, w)
        if hand:
            v = P+.105*inward+.93*Y
            if self.level == 0:
                self.tube(v, .0235, self.spec['hand'], 7)
                e = at(t)+.93*Y
                self.bars(e, e+.1*into(t)-.02*Y, .018, steel, .03)
                f = q+.004*Y
                self.boxes(np.c_[f-[.07, .02, .07], f+[.07, .014, .07]], steel)
            else:
                self.line(v, .045, self.spec['hand'], .045)

    def guard(self, P, inward, low, half=.126, out=.0, step=.31):
        """The wall that stops a body along the same line: its inner face where the kerb begins."""
        P = np.asarray(P, float)
        inward = np.broadcast_to(np.asarray(inward, float), P.shape)
        for a, b, i in zip(P, P[1:], inward):
            n = max(1, ceil(np.linalg.norm(b-a)/(2.6 if abs(b[1]-a[1]) < .12*np.linalg.norm(b-a) else step)))
            for j in range(n):
                p, q = a+(b-a)*j/n, a+(b-a)*(j+1)/n
                c = -out*i
                ya, yb = min(p[1], q[1]), max(p[1], q[1])
                self.wall((p+c)[::2], (q+c)[::2], half, ya-low, yb+TOP-.05)

    def lamp(self, foot, into, high=2.9, reach=9.5, power=.85, row=None, colour=(1., .70, .34)):
        """A lantern on a post at the kerb of the deck."""
        foot, into = np.asarray(foot, float), np.asarray(into, float)
        self.tube([foot, foot+(high-.35)*Y, foot+(high-.08)*Y+.12*into, foot+high*Y+.46*into], .038, self.spec['post'], 8 if self.fine else 5, cap=False)
        if self.fine:
            self.prism(foot, (.13, .13), 0., .34, self.spec['post'], cut=.02)
        c = foot+(high-.02)*Y+.62*into
        side = np.cross(into, Y)
        self.bars(c-.24*into, c+.24*into, .19, zinc, .09, caps=True)
        self.bars(c-.2*into-.06*Y, c+.2*into-.06*Y, .15, glow, .05, caps=True)
        if self.touch:
            p = self.world(c-.18*Y)
            r = [*p, int(reach*M)+.0, *colour, power]
            if row is None:
                self.town.lights.append(r)
            else:
                self.town.moved[row] = r
            self.wall((foot-.05*into)[::2], (foot+.05*into)[::2], .05, foot[1], foot[1]+high)

    def plate(self, c, f, w, high, rows, back=blue, ink=white):
        with self.facing(c, f):
            self.box(-w/2-.02, -high/2-.02, -.015, w/2+.02, high/2+.02, .0, ink)
            self.box(-w/2, -high/2, 0., w/2, high/2, .006, back)
            if self.level < 2:
                n = len(rows)
                for i, t in enumerate(rows):
                    size = high/(n+.75)*.72
                    self.letters(t, 0, high/2-(i+1.02)*high/(n+.35), .003, size, ink, w=size*.17, deep=.004, wide=w*.9, lift=.004)

    def scrawl(self, c, f, text, high, mat, tilt=.06):
        if self.level < 2:
            with self.facing(c, f):
                with self.at(roll=tilt):
                    self.letters(text, 0, 0, 0, high, mat, w=high*.11, deep=.002, lift=.003)


# ------------------------------------------------------------------------------------ the stairs
def flight_path(b, e):
    """The line of the nosings from the head landing down: distances d along the road and heights, the step edges, the landings, the foot."""
    side = -1 if e == 0 else 1
    turn, flights = b.spec['turn'][e], b.spec['flights'][e]
    top = float(b.deck(side*IN))
    run = sum((n-1)*G for n in flights)+(len(flights)-1)*LAND
    foot = b.ground(side*MID, turn*(EDGE+run+.2))
    rise = (top-foot)/sum(flights)
    d, y, line, steps, rests = 0., top, [(0., top)], [], []
    for i, n in enumerate(flights):
        steps += [(d+(k-1)*G, d+k*G, y-k*rise) for k in range(1, n)]
        line.append((d+n*G, y-n*rise))
        d, y = d+(n-1)*G, y-n*rise
        if i < len(flights)-1:
            rests.append((d, d+LAND, y))
            d += LAND
            line.append((d, y))
    return dict(side=side, turn=turn, line=np.array(line), steps=steps, rests=rests, run=d, foot=foot, rise=rise, top=top)


def spot(p, d, y, x=MID):
    d, y = np.broadcast_arrays(np.asarray(d, float), np.asarray(y, float))
    return np.stack([np.full(d.shape, p['side']*x), y, p['turn']*(EDGE+d)], -1)


def stairs(b, e):
    p = flight_path(b, e)
    side, turn, line = p['side'], p['turn'], p['line']
    along, across = turn*Z, side*X
    if b.touch:
        b.town.report.append(f"{b.key} {'+' if side > 0 else '-'}x: {sum(b.spec['flights'][e])} steps of {p['rise']*1000:.0f} mm, foot {p['foot']:.2f}, "
                             f"head {p['top']:.2f}, along {p['run']+EDGE:.1f} m")
    # The slab with its two kerbs, one piece from the head to the ground.
    d = np.unique(np.concatenate([np.linspace(u, v, max(2, ceil((v-u)/(.6 if b.fine else 2.4))+1)) for u, v in zip(line[:, 0], line[1:, 0])]).round(4))
    d = d[d <= p['run']+G*1.0]
    O = spot(p, d, np.interp(d, *line.T))
    prof = [(1.12, -WAIST), (1.12, .11), (.98, .11), (.98, -.12), (-.98, -.12), (-.98, .11), (-1.12, .11), (-1.12, -WAIST)]
    b.loft(O, np.tile(across*side, (len(O), 1)), prof, b.c, [.55, .35, .1, .2, 0, .2, .1, .35], seed=11+e, ends=True)
    dark = (b.c[0], rgb(*[int(((b.c[1] >> k) & 255)*.86) for k in (0, 8, 16)]))
    for i, (u, v, y) in enumerate(p['steps']):
        a, c = spot(p, u, y), spot(p, v, y)
        q = np.stack([a-.98*X, a+.98*X, c+.98*X, c-.98*X])
        if b.level < 2 or i % 2 == 0:
            worn = [.8, .8, 1., 1.]
            up = q if np.cross(q[2]-q[0], q[3]-q[1])[1] > 0 else q[::-1]
            b.quads([up], b.c, ao=np.array(worn if up is q else worn[::-1]))
            r = np.stack([a-.98*X, a+.98*X, a+.98*X+p['rise']*Y, a-.98*X+p['rise']*Y])
            b.quads([r if np.cross(r[2]-r[0], r[3]-r[1])@along > 0 else r[::-1]], dark, ao=.86)
        if b.level < 2:
            n = c-.031*along+.002*Y
            b.boxes([np.r_[np.minimum(n-.97*X-.027*Z, n+.97*X+.027*Z), np.maximum(n-.97*X-.027*Z, n+.97*X+.027*Z)+.006*Y]], paint(214, 196, 120, 'paintline'))
        b.tread(q)
    # The last riser, down to the pavement.
    u = p['steps'][-1][1]
    a = spot(p, u, p['foot']-.25)
    r = np.stack([a-.98*X, a+.98*X, a+.98*X+(p['rise']+.25)*Y, a-.98*X+(p['rise']+.25)*Y])
    b.quads([r if np.cross(r[2]-r[0], r[3]-r[1])@along > 0 else r[::-1]], dark, ao=.8)
    for u, v, y in p['rests']:
        a, c = spot(p, u-.02, y), spot(p, v, y)
        q = np.stack([a-.98*X, a+.98*X, c+.98*X, c-.98*X])
        b.quads([q if np.cross(q[2]-q[0], q[3]-q[1])[1] > 0 else q[::-1]], road)
        b.floor_(spot(p, u-.03, y), spot(p, v+.01, y), 1.12, WAIST)
        n = spot(p, v-.031, y+.002)
        if b.level < 2:
            b.boxes([np.r_[np.minimum(n-.97*X-.027*Z, n+.97*X+.027*Z), np.maximum(n-.97*X-.027*Z, n+.97*X+.027*Z)+.006*Y]], paint(214, 196, 120, 'paintline'))
        # Two round posts and their cross head.
        m = spot(p, (u+v)/2, y-WAIST)
        g = b.ground(m[0], m[2])
        b.bars(m-1.06*X-.13*Y, m+1.06*X-.13*Y, .34, b.c, .26, caps=True)
        for j in (-1, 1):
            f = m+j*.72*X
            b.tube([f*[1, 0, 1]+(g-.3)*Y, f-.2*Y], .15, b.c, 12 if b.fine else 6, ao=.9)
            b.wall((f-.12*X)[::2], (f+.12*X)[::2], .14, g-.3, f[1], 8)
    # Floors under the treads: from corner to corner, the treads themselves lie on them (STEP).
    d0, y = 0., p['top']
    for i, n in enumerate(b.spec['flights'][e]):
        r = p['rise']
        u, v, ya, yb = d0-.0, d0+(n-1)*G, y-r, y-n*r
        k = .03/G*r
        b.floor_(spot(p, u-.03, ya+k), spot(p, v+.03, yb-k), 1.12, WAIST-.1)
        d0, y = v+LAND, y-n*r
    # Both rails follow the nosings.
    end = p['run']+.02
    rail = np.array([q for q in line if q[0] < end]+[(end, np.interp(end, *line.T))])
    for j in (-1, 1):
        P = spot(p, rail[:, 0], rail[:, 1])+j*1.05*X
        b.fence(P, -j*X)
        b.guard(P, -j*X, WAIST, out=.06)
        # Down to the ground at the last step.
        q = P[-1]
        b.bars(q*[1, 0, 1]+(p['foot']-.1)*Y, q+TOP*Y, .075, b.spec['post'], .075)
        s = spot(p, np.r_[.12, rail[1:-1, 0], rail[-1, 0]-.02], np.interp(np.r_[.12, rail[1:-1, 0], rail[-1, 0]-.02], *line.T)+TOP+.012)+j*1.05*X
        if b.touch:
            b.town.slides.setdefault(b.key, []).append(b.world(s))
    # Where nobody could walk upright below it, the space is closed with brick: no dead corner under the stairs.
    under = lambda d: np.interp(d, *line.T)-WAIST
    dd = np.arange(0, p['run'], .1)
    gg = np.array([b.ground(*spot(p, q, 0)[::2]) for q in dd])
    first = dd[np.nonzero(under(dd)-gg < 2.15)[0][0]]
    for u, v, y in p['rests']:                       # not halfway across a landing
        if u-.1 < first < v:
            first = v+.05
    d = np.r_[np.arange(first, p['run'], .62 if b.fine else 1.6), p['run']]
    a = spot(p, d, [b.ground(*spot(p, q, 0)[::2])-.3 for q in d])
    c = spot(p, d, under(d)+.03)
    brick = 'brick_blue'
    for j in (-1, 1):
        q = np.stack([a[:-1], a[1:], c[1:], c[:-1]], 1)+j*.93*X
        n = np.cross(q[:, 2]-q[:, 0], q[:, 3]-q[:, 1])
        b.quads(q if n[0]@(j*X) > 0 else q[:, ::-1], brick, ao=np.tile([.62, .62, .95, .95] if n[0]@(j*X) > 0 else [.95, .95, .62, .62], len(q)))
    q = np.stack([a[0]-.93*X, a[0]+.93*X, c[0]+.93*X, c[0]-.93*X])
    b.quads([q if np.cross(q[2]-q[0], q[3]-q[1])@-along > 0 else q[::-1]], brick)
    if b.level < 2:                                  # the cleaner's store
        with b.facing((a[0]*[1, 0, 1])+b.ground(a[0][0], a[0][2])*Y, -along):
            b.box(-.46, 0, 0, .46, 1.93, .035, steel)
            b.box(-.41, .03, .035, .41, 1.88, .052, b.spec['post'])
            b.box(.26, .92, .05, .34, 1.06, .085, zinc)
            for y in (.28, .36, .44):
                b.box(-.24, y, .05, .24, y+.035, .064, steel)
    for u, v, p0, p1 in zip(d, d[1:], a, a[1:]):
        b.wall(p0[::2], p1[::2], .95, min(p0[1], p1[1]), min(under(u), under(v)), 9)
    if b.level < 2:
        w = spot(p, first+1.5, b.ground(*spot(p, first+1.5, 0)[::2])+.95)
        text, col = {('football', 0): ('RINGWAY BOYS', white), ('football', 1): ('UP THE ATH', white), ('south', 0): ('SHAZ 4 KEV', paint(178, 60, 92)),
                     ('south', 1): ('SAVE THE TREES', paint(206, 200, 90)), ('north', 1): ('DOCKERS OUT ON FRI', white)}[b.key, e]
        b.scrawl(w+side*.93*X, side*X, text, .27, col)
        b.plate(spot(p, p['run']-.32, p['foot']+p['rise']+.66)+side*1.098*X, side*X, .62, .36, ['CYCLISTS', 'DISMOUNT'])
        b.plate(spot(p, p['run']-.32, p['foot']+p['rise']+.66)-side*1.098*X, -side*X, .62, .36, ['CYCLISTS', 'DISMOUNT'])
    # A guard rail at the kerb, so that nobody runs from the last step into the road.
    k = side*(12.32)
    zz = np.array([p['run']-.9, p['run']+1.25, p['run']+3.4])
    P = np.stack([np.full(3, k), [b.ground(k, turn*(EDGE+q)) for q in zz], turn*(EDGE+zz)], 1)
    b.fence(P, side*X, high=1.05, hand=False, base=.16, post=zinc, bar=zinc)
    for u, v in zip(P, P[1:]):
        b.wall(u[::2], v[::2], .05, min(u[1], v[1])-.2, min(u[1], v[1])+1.04)
        b.hold(u+1.05*Y, v+1.05*Y, h.BEAM, .06)
    return p


def head(b, e, p):
    """The landing over the pier behind the kerb, where the deck turns into the stairs."""
    side, turn, y = p['side'], p['turn'], p['top']
    x0, x1 = sorted((side*IN, side*OUT))
    b.box(x0, y-WAIST, -EDGE, x1, y-.03, EDGE, b.c, bevel=.02)
    b.poly([(x0, y, -EDGE+.24), (x0, y, EDGE), (x1, y, EDGE), (x1, y, -EDGE+.24)] if turn > 0 else
           [(x0, y, -EDGE), (x0, y, EDGE-.24), (x1, y, EDGE-.24), (x1, y, -EDGE)], road, n=Y)
    # Kerbs on the two closed sides.
    o = side*OUT
    b.box(*sorted((o, o-side*.14))[:1], y-.05, -EDGE, sorted((o, o-side*.14))[1], y+.07, EDGE, b.c)
    z0, z1 = sorted((-turn*EDGE, -turn*(EDGE-.25)))
    b.box(x0, y-.05, z0, x1, y+.07, z1, b.c)
    b.floor_((side*(IN-.05), y, 0), (side*OUT, y, 0), EDGE, WAIST)
    # The line of the rail: from the deck round the outer corner to the head of the stairs.
    P = np.array([(side*IN, y, -turn*RAIL), (side*(OUT-.07), y, -turn*RAIL), (side*(OUT-.07), y, turn*EDGE)])
    b.fence(P, [turn*Z, turn*Z*.7-side*X*.7, -side*X])
    b.guard(P[:2], turn*Z, WAIST)
    b.guard(P[1:], -side*X, WAIST, out=.06)
    b.hold(P[0]+TOP*Y, P[1]+TOP*Y, h.BEAM, .08)
    b.hold(P[1]+TOP*Y, P[2]+TOP*Y, h.BEAM, .08)
    # The pier, and the rain pipe on its narrow end: up it one comes to the edge of the landing.
    g = b.ground(side*MID, 0)
    b.prism((side*MID, 0, 0), (.42, 1.7), g-.4, y-WAIST+.01, b.c, top=(.62, 2.3), seed=20+e)
    b.wall((side*MID, -.85), (side*MID, .85), .21, g-.4, y-WAIST, 8)
    f = -turn*Z
    a = np.array([side*(MID+.02), 0, 0])
    b.tube([a+1.22*f+(y-WAIST+.05)*Y, a+1.22*f+(y-WAIST-.14)*Y, a+.98*f+(y-WAIST-.62)*Y, a+.95*f+(g+.18)*Y, a+1.08*f+(g+.04)*Y], .05, steel, 9 if b.fine else 5)
    for q in np.arange(.6, y-g-1.1, 1.35):
        b.boxes([np.r_[a+.95*f+(g+q)*Y-[.09, .03, .075], a+.95*f+(g+q)*Y+[.09, .03, .075]]], steel)
    b.hold(a+.98*f+(g+.1)*Y, a+1.2*f+(y-WAIST-.1)*Y, h.PIPE, out=f)
    b.hold((side*(IN+.1), y+.06, -turn*EDGE), (side*(OUT-.1), y+.06, -turn*EDGE), h.LEDGE, out=f)
    b.lamp((side*(OUT-.34), y+.05, -turn*(EDGE-.05)), turn*Z)
    if b.level < 2:
        b.plate((side*MID+.0, g+2.35, turn*.94), turn*Z, .5, .2, [b.spec['sign']], back=paint(226, 220, 200), ink=paint(30, 32, 34))


# ------------------------------------------------------------------------------------ the deck
SPINE = [(.56, -.62), (.64, -.36), (1.16, -.22), (EDGE, -.17), (EDGE, .07), (1.045, .07), (1.03, 0), (-1.03, 0), (-1.045, .07), (-EDGE, .07), (-EDGE, -.17),
         (-1.16, -.22), (-.64, -.36), (-.56, -.62)]
STREAK = [.5, .45, .5, .5, .1, .1, 0, 0, .1, .1, .5, .5, .45, .5]


def span(b, x0, x1):
    n = max(2, ceil((x1-x0)/(.6, 1.7, 3.4)[b.level]))
    x = np.linspace(x0, x1, n+1)
    O = np.stack([x, b.deck(x), x*0], 1)
    # Out is z, along is x: the section then runs the right way round for either end.
    mats = [b.c]*6+[road]+[b.c]*7
    b.loft(O, np.tile(Z, (len(O), 1)), SPINE, mats, STREAK, seed=5, ends=True)
    c = np.linspace(x0, x1, max(4, ceil((x1-x0)/2.6))+1)
    for u, v in zip(c, c[1:]):
        t = .012
        b.floor_((u-t, float(b.deck(u)), 0), (v+t, float(b.deck(v)), 0), EDGE, .45)
    P = np.stack([c, b.deck(c), c*0], 1)
    for j in (-1, 1):
        b.fence(P+j*RAIL*Z, -j*Z)
        b.guard(P+j*RAIL*Z, -j*Z, .2)
        for i in range(0, len(P)-1, 2):
            k = min(i+2, len(P)-1)
            b.hold(P[i]+j*RAIL*Z+TOP*Y, P[k]+j*RAIL*Z+TOP*Y, h.BEAM, .08)
            if not (b.key == 'football' and j < 0):          # there the fitters' walk hangs
                b.hold(P[i]+j*EDGE*Z+.06*Y, P[k]+j*EDGE*Z+.06*Y, h.LEDGE, out=j*Z)
    # Expansion joints with their cover plates, and the outlets that have stained the edge below them.
    for x in (-IN, IN):
        if x0-.01 <= x <= x1+.01:
            y = float(b.deck(x))
            b.box(x-.16, y, -1.02, x+.16, y+.009, 1.02, steel)
    if b.fine:
        for x in np.arange(-10.5, 10.6, 3.5):
            for j in (-1, 1):
                y = float(b.deck(x))
                b.tube([(x, y-.19, j*1.08), (x, y-.40, j*1.08)], .032, steel, 7)
                b.box(x-.075, y+.0005, j*.95-.055, x+.075, y+.005, j*.95+.055, steel)


def middle(b):
    """The pier between the carriageways, on a plinth that would stop a lorry."""
    g, y = b.ground(0, 0), float(b.deck(0))
    b.prism((0, 0, 0), (.95, 2.5), g-.4, g+.98, b.c, top=(.8, 2.3), cut=.16, seed=31)
    b.prism((0, 0, 0), (.44, 1.15), g+.9, y-.6, b.c, top=(.6, 1.35), seed=33)
    b.wall((0, -1.25), (0, 1.25), .47, g-.4, g+.98, 8)
    b.wall((0, -.58), (0, .58), .22, g+.9, y-.62, 8)
    if b.level < 2:
        for j in (-1, 1):                            # black and white on the ends the traffic sees
            for i in range(4):
                q = np.array([(-.3, g+.12+i*.2, j*1.262), (.3, g+.12+i*.2, j*1.262), (.3, g+.22+i*.2, j*1.258), (-.3, g+.22+i*.2, j*1.258)])
                b.quads([q if j > 0 else q[::-1]], white if i % 2 else paint(30, 31, 32), two=False)
    b.lamp((0, y+.05, EDGE-.05), -Z, reach=24, power=1.1, row=b.town.lamp_row[b.key], colour=(1., .72, .30))


# ------------------------------------------------------------------------------------ the winding ramp
def winding(b, turns):
    """turns from the top: places on its middle line, the way out from the hub."""
    a = 2*pi*np.asarray(turns, float)
    n = np.stack([-np.sin(a), a*0, np.cos(a)], -1)
    top = float(b.deck(HUB[0]))
    foot = b.ground(HUB[0]+R, HUB[2])+.015
    y = top+(foot-top)*np.asarray(turns, float)/TURNS
    return HUB*[1, 0, 1]+R*n+y[..., None]*Y, n


def ramp(b):
    n = int(TURNS*(72, 48, 24)[b.level])
    O, N = winding(b, np.linspace(0, TURNS, n+1))
    slab = [(1.12, -.27), (EDGE, -.19), (EDGE, .07), (1.045, .07), (1.03, 0), (-1.03, 0), (-1.045, .07), (-EDGE, .07), (-EDGE, -.19), (-1.12, -.27)]
    mats = [b.c]*4+[road]+[b.c]*5
    b.loft(O, N, slab, mats, [.5, .55, .15, .1, 0, 0, .1, .15, .55, .5], seed=41, ends=True)
    top, foot = O[0, 1], O[-1, 1]
    turn = np.linspace(0, TURNS, int(TURNS*36)+1)
    P, V = winding(b, turn)
    g = np.array([b.ground(p[0], p[2]) for p in P])
    low = np.nonzero(P[:, 1]-.27-g < 2.15)[0][0]         # from here on nobody can go below it
    for i in range(len(P)-1):
        d = P[i+1]-P[i]
        t = .13/np.linalg.norm(d[::2])
        b.floor_(P[i]-t*d, P[i+1]+t*d, 1.18, .27)
        for j in (-1, 1):
            u, v = P[i]+j*1.175*V[i], P[i+1]+j*1.175*V[i+1]
            b.wall(u[::2], v[::2], .13, min(g[i], g[i+1])-.3 if i >= low else min(u[1], v[1])-.27, max(u[1], v[1])+TOP-.05)
    fine = np.linspace(0, TURNS, int(TURNS*(72, 36, 24)[b.level])+1)
    F, W = winding(b, fine)
    for j in (-1, 1):
        b.fence(F+j*RAIL*W, -j*W)
    # A post at the foot of each rail.
    for j in (-1, 1):
        q = F[-1]+j*RAIL*W[-1]
        b.bars(q-.15*Y, q+TOP*Y, .08, b.spec['post'], .08)
    # Brick below the last of it.
    s = np.linspace(turn[low], TURNS-.01, (26, 14, 8)[b.level])
    Q, U = winding(b, s)
    gg = np.array([b.ground(p[0], p[2]) for p in Q])
    for j in (-1, 1):
        a = Q*[1, 0, 1]+j*1.1*U+(gg-.3)[:, None]*Y
        c = Q+j*1.1*U-.25*Y
        q = np.stack([a[:-1], a[1:], c[1:], c[:-1]], 1)
        m = np.cross(q[:, 2]-q[:, 0], q[:, 3]-q[:, 1])
        bad = (m*U[:-1]*j).sum(1) < 0
        ao = np.tile([.6, .6, .95, .95], (len(q), 1))
        q[bad], ao[bad] = q[bad][:, ::-1], ao[bad][:, ::-1]
        b.quads(q, 'brick_blue', ao=ao.ravel())
    a, c = Q[0]*[1, 0, 1]+(gg[0]-.3)*Y, Q[0]-.25*Y
    q = np.stack([a-1.1*U[0], a+1.1*U[0], c+1.1*U[0], c-1.1*U[0]])
    b.wall((Q[0]-1.1*U[0]+.1*(Q[1]-Q[0]))[::2], (Q[0]+1.1*U[0]+.1*(Q[1]-Q[0]))[::2], .05, gg[0]-.3, Q[0][1]-.27, 9)
    d = Q[0]-Q[1]
    b.quads([q if np.cross(q[2]-q[0], q[3]-q[1])@d > 0 else q[::-1]], 'brick_blue')
    # Eight columns inside the ring, an arm from each under every turn above it.
    for k in range(8):
        v = k/8+.03
        n = winding(b, np.array(v))[1]
        c = HUB*[1, 0, 1]+(R-1.62)*n
        y = winding(b, np.array(v))[0][1]-.3
        g0 = b.ground(c[0], c[2])
        b.tube([c+(g0-.3)*Y, c+(y+.02)*Y], .17, b.c, 12 if b.fine else 6, ao=.9)
        b.wall((c-.13*n)[::2], (c+.13*n)[::2], .15, g0-.3, y, 8)
        for t in (v, v+1):
            if t < TURNS and winding(b, np.array(t))[0][1]-.5-g0 > 1.6:
                u = winding(b, np.array(t))[0]-.27*Y
                w = np.cross(n, Y)
                s0, s1 = u-1.62*n, u+1.0*n
                q = lambda z, t0, t1: np.array([s0+z*w, s1+z*w, s1+z*w-t1*Y, s0+z*w-t0*Y])
                l, r = q(-.14, .34, .11), q(.14, .34, .11)
                for f in ([*l], [*r[::-1]], [l[3], l[2], r[2], r[3]], [l[2], l[1], r[1], r[2]]):
                    f = np.array(f)
                    m = np.cross(f[2]-f[0], f[3]-f[1])
                    b.quads([f if m@(f.mean(0)-(u-.3*n-.1*Y)) > 0 else f[::-1]], b.c, ao=.8)
    # In the well: rough grass in a kerb, a mast with two lanterns for ramp and yard.
    c = HUB*[1, 0, 1]+b.ground(HUB[0], HUB[2])*Y
    b.lathe([(1.5, -.1), (1.5, .17), (1.36, .17), (1.36, .1)], 24 if b.fine else 10, b.c, c, cap=False)
    b.lathe([(1.36, .1), (.9, .2), (.1, .26)], 24 if b.fine else 10, 'grass', c)
    if b.level < 2:
        r = np.random.default_rng(4)
        for i in range(26 if b.fine else 10):
            a, d = r.random()*2*pi, .35+.85*r.random()
            q = c+d*(cos(a)*X+sin(a)*Z)+(.2+.1*r.random())*Y
            b.lathe([(.02, 0), (.2+.14*r.random(), .1+.1*r.random()), (.16, .34+.2*r.random()), (.02, .46+.2*r.random())], 7, 'hedge', q)
    mast = top-c[1]+3.1
    b.tube([c, c+.9*mast*Y, c+mast*Y], np.array([.13, .085, .075]), zinc, 10 if b.fine else 6)
    b.wall((c-.1*X)[::2], (c+.1*X)[::2], .1, c[1]-.1, c[1]+mast)
    for j in range(-5, 5):                             # the kerbed bed: a low round block
        z = (j+.5)*.3
        w = (1.5**2-z*z)**.5
        b.wall((c-w*X+z*Z)[::2], (c+w*X+z*Z)[::2], .15, c[1]-.2, c[1]+.17, 8)
    for j in (-1, 1):
        arm = j*(X+Z)*.7071
        q = c+mast*Y+1.05*arm
        b.bars(c+(mast-.03)*Y, q-.02*Y, .06, zinc)
        b.bars(q-.28*arm, q+.28*arm, .23, zinc, .1, caps=True)
        b.bars(q-.24*arm-.065*Y, q+.24*arm-.065*Y, .19, glow, .05, caps=True)
        if b.touch:
            b.town.lights.append([*b.world(q-.2*Y), int(13*M)+.0, 1., .70, .34, .95])
    if b.touch:
        b.town.report.append(f"{b.key} ramp: {top-foot:.2f} m down in {2*pi*R*TURNS:.1f} m = 1 in {2*pi*R*TURNS/(top-foot):.1f}, over the head between turns "
                             f"{(top-foot)/TURNS-.27:.2f} m, closed below from turn {turn[low]:.2f}")
        # The long slide down the outer rail, and the climbers' way along the inner one.
        s, w = winding(b, np.linspace(.004, TURNS-.012, 64))
        b.town.slides.setdefault(b.key+' ramp', []).append(b.world(s+RAIL*w+(TOP+.012)*Y))
        for i in range(0, len(P)-2, 2):
            b.hold(P[i]-RAIL*V[i]+TOP*Y, P[i+2]-RAIL*V[i+2]+TOP*Y, h.BEAM, .08)
            if i < low:
                b.hold(P[i]+EDGE*V[i]+.06*Y, P[i+2]+EDGE*V[i+2]+.06*Y, h.LEDGE, out=V[i+1])
    if b.level < 2:
        q, u = winding(b, np.array(TURNS-.006))
        b.plate(q+1.21*u+.62*Y, u, .62, .36, ['CYCLISTS', 'DISMOUNT'])
        w, u = winding(b, np.array(1.2))
        b.scrawl(w*[1, 0, 1]+(b.ground(w[0], w[2])+.75)*Y+1.115*u, u, 'NICKO', .42, paint(66, 120, 176))


def quay_pier(b, x):
    """Holds the deck over the pavement before the ramp begins."""
    g, y = b.ground(x, 0), float(b.deck(x))
    b.prism((x, 0, 0), (.4, 1.3), g-.4, y-.6, b.c, top=(.56, 1.5), seed=36)
    b.wall((x, -.65), (x, .65), .2, g-.4, y-.62, 8)


def build(b):
    x0 = HUB[0] if b.key == 'north' else -IN
    span(b, x0, IN)
    middle(b)
    ways = []
    for e in (0, 1):
        if b.spec['turn'][e] is None:
            quay_pier(b, -MID)
            quay_pier(b, -18.4)
            ramp(b)
            continue
        p = stairs(b, e)
        head(b, e, p)
        ways.append((e, p))
    return ways


# ------------------------------------------------------------------------------------ the town
def slide_rows(names):
    rows = []
    for name in ('west_return161', 'west_return162', 'west_return163', 'west_return164'):
        if names.count(name) != 1:
            raise ValueError('expected one slide '+name)
        rows.append(names.index(name))
    return rows


class Town(Works):
    def prop_at(self, kind, u, v):
        rows, = np.nonzero(self.things['mesh'] == self.head[3]+self.names.index(kind))
        p = self.things['p'][rows]
        hit = rows[np.hypot(p[:, 0]/1024-u, p[:, 2]/1024-v) < .01]
        if len(hit) != 1:
            raise ValueError(f'expected one {kind} at {u}, {v}, found {len(hit)}')
        return int(hit[0])

    def locate(self):
        self.bridges = {key: self.prop_at('greens_footbridge', *s['site']) for key, s in BRIDGES.items()}
        self.moves = {key: [(self.prop_at(kind, u, v), x, z) for kind, u, v, x, z in rows]
                      for key, rows in MOVES.items()}
        self.gone = {key: [self.prop_at(*site) for site in rows] for key, rows in GONE.items()}

    def __init__(self, old):
        super().__init__(old)
        self.plats, self.treads, self.lights, self.report = [], [], [], []
        self.moved, self.slides, self.lamp_row = {}, {}, {}
        self.origin, self.axes = {}, {}
        self.mesh_rows = np.frombuffer(self.sec[b'MESH'], MESH)
        plats = np.frombuffer(self.sec[b'PLAT'], PLAT)
        self.old_plats = []
        lamps = np.frombuffer(self.sec[b'LAMP'], '<f4').reshape(-1, 8)
        self.locate()
        for key, row in self.bridges.items():
            o = self.things['p'][row].astype(float)
            mid = (plats['a']+plats['b'])/2.
            k, = np.nonzero((np.abs(mid-o)[:, [0, 2]].max(1) < 200) & (np.linalg.norm(plats['b']-plats['a'], axis=1) > 20*M))
            assert len(k) == 1
            a, c = plats['a'][k[0]].astype(float), plats['b'][k[0]].astype(float)
            ex = (c-a)/np.linalg.norm(c-a)
            ez = np.array([ex[2], 0, -ex[0]])
            # The two old flights meet opposite ends of the deck, 1.2 m back.
            flights = []
            for end, point in (('b', a), ('a', c)):
                hit, = np.nonzero(np.linalg.norm(plats[end]-point-1.2*M*ez, axis=1) < .02*M)
                if len(hit) != 1:
                    raise ValueError(f'{key}: expected one flight at {end}, found {len(hit)}')
                flights.append(int(hit[0]))
            self.origin[key], self.axes[key] = o, np.stack([ex, Y, ez])
            self.old_plats += [int(k[0]), *flights]
            near, = np.nonzero(np.hypot(lamps[:, 0]-o[0], lamps[:, 2]-o[2]) < 1*M)
            assert len(near) == 1
            self.lamp_row[key] = int(near[0])

    def local(self, key, p):
        return (np.asarray(p, float)-self.origin[key])@self.axes[key].T/M


def shift(k, key, holds, tpts, lamps, places):
    """Street furniture out of the way of the stairs, each with its grips, its swing, its light and the place beside it."""
    ex, _, ez = k.axes[key]
    done = []
    for row, x, z in k.moves[key]:
        t = k.things[row]
        p = t['p'].astype(float).copy()
        l = k.local(key, p)
        q = k.origin[key]+M*(x*ex+z*ez)
        d = q-p
        d[1] = k.ground(q[0], q[2])-k.ground(p[0], p[2])
        # It stays in the list of its old square: inside the sphere by which that square is drawn.
        assert np.hypot(*(q-(p//32768+.5)*32768)[[0, 2]]) < 22*1024, row
        t['p'] = p+d
        name = k.names[int(t['mesh'])-k.head[3]]
        some = {}
        if name == 'lamp_double':
            for tag, a, tall in (('hold', holds, None), ('swing', tpts, None), ('light', lamps, None)):
                c = (a['a']+a['b'])/2. if tag == 'hold' else a[:, :3].astype(float)
                v = k.local(key, c)
                i, = np.nonzero((np.abs(v[:, 2]-l[2]) < .32) & (np.abs(v[:, 0]-l[0]) < 2.6) & (np.abs(v[:, 1]-l[1]-6) < 6.5))
                if tag == 'hold':
                    i = i[np.isin(holds['kind'][i], (h.PIPE, h.BAR))]
                    a['a'][i] += d.astype('f4')
                    a['b'][i] += d.astype('f4')
                else:
                    a[i, :3] += d.astype('f4')
                some[tag] = len(i)
            assert some['hold'] in (0, 3) and some['light'] <= 1, (row, some)
        i, = np.nonzero(np.hypot(places['x']-p[0], places['z']-p[2]) < 1.2*M)
        assert not (name.startswith('yard97_park_seat') and len(i)), 'somebody sits there'
        done.append(f'{name} {some}' if some else name)
    for row in k.gone.get(key, ()):
        k.things['far'][row] = 0
        done.append('- '+k.names[int(k.things['mesh'][row])-k.head[3]])
    print(key, 'moved', '; '.join(done))


# Where the pavement's people walk beside each stair: across from the middle of the road.
BESIDE = {('football', -1): 16.05, ('football', 1): 15.8, ('south', -1): 16.3, ('south', 1): 15.95, ('north', 1): 15.7}


def resow(points, limit=1.8):
    """The people's net has its points about two metres apart; corners stay where they are."""
    out = [points[0]]
    for a, b in zip(points, points[1:]):
        n = max(1, ceil(np.linalg.norm((b-a)[[0, 2]])/limit/2.36))
        out += [a+(b-a)*(i+1)/n for i in range(n)]
    return np.array(out)


def routes(k, built, ways, nodes, steps, places):
    """The pavements' ways go round the new stairs; the ways over the bridges follow tread and ramp and know their heights."""
    band = {}
    for key, ends in built.items():
        for e, p in ends:
            band.setdefault(key, []).append((p['side'], *sorted((p['turn']*-1.6, p['turn']*(EDGE+p['run']+1.6)))))
    pos = np.stack([steps['x']*8., steps['x']*0., steps['z']*8.], 1)
    moved = {}
    bridge = {}
    for i, w in enumerate(ways):
        if w['kind'] == 3 and w['length'] > 40*M:
            v = pos[w['first']:w['first']+w['count']]
            for key in BRIDGES:
                if np.abs(k.local(key, v)[:, [0, 2]]).max(1).min() < 1.7:
                    bridge[key] = i
    assert len(bridge) == 3, bridge
    # Nodes and points of ordinary pavements first.
    clear, pulled, stood = {}, set(), {}
    for key, rows in band.items():
        ex, _, ez = k.axes[key]
        for side, z0, z1 in rows:
            want = BESIDE[key, side]
            def aside(p, room=1.6):
                l = k.local(key, p)
                if abs(l[2]-(z0+z1)/2) > (z1-z0)/2+room or not 11.8 < l[0]*side < want:
                    return None
                far = max(0., abs(l[2]-(z0+z1)/2)-(z1-z0)/2)/room
                x = l[0]*side+(want-l[0]*side)*(1-far*far*(3-2*far))
                return p+M*(x*side-l[0])*ex
            for i, n in enumerate(nodes):
                p = aside(np.array([n['x'], 0, n['z']], float))
                if p is not None:
                    n['x'], n['z'] = p[0], p[2]
                    pulled.add(i)
            for i, a in enumerate(places):                  # who waits where the stairs now stand
                l = k.local(key, (a['x'], 0, a['z']))
                if 12.3 < l[0]*side < 15 and z0+1 < l[2] < z1-1:
                    stood[i] = float(a['x']), float(a['z'])
                    q = np.array([a['x'], 0, a['z']], float)+M*(want-.1-l[0]*side)*side*ex
                    a['x'], a['z'] = q[0], q[2]
            for i, w in enumerate(ways):
                if i in bridge.values() or w['kind'] not in (0, 3, 4):
                    continue
                r = range(w['first'], w['first']+w['count'])
                l = k.local(key, pos[r.start:r.stop])
                if not ((np.abs(l[:, 0]*side-14.5) < 3.2) & (l[:, 2] > z0-2) & (l[:, 2] < z1+2)).any():
                    continue
                old = pos[r.start:r.stop].copy()
                for j in r:
                    p = aside(pos[j])
                    if p is not None:
                        pos[j] = p
                    q = k.local(key, pos[j])
                    if z0 < q[2] < z1 and 14 < q[0]*side < 17.5:
                        clear[j] = int(max(130, (want-14.77-.42)*M))
                moved[i] = old
    for i, w in enumerate(ways):                              # ends of ways sit on their nodes
        if i in bridge.values():
            continue
        for j, n in ((w['first'], w['a']), (w['first']+w['count']-1, w['b'])):
            if n in pulled:
                if i not in moved:
                    moved[i] = pos[w['first']:w['first']+w['count']].copy()
                pos[j] = nodes['x'][n], 0, nodes['z'][n]
    q = np.rint(pos/8).astype(int)
    for i in moved:
        r = slice(int(ways['first'][i]), int(ways['first'][i])+int(ways['count'][i]))
        steps['x'][r], steps['z'][r] = q[r, 0], q[r, 2]
        for j in range(r.start, r.stop):
            if j in clear:
                steps['left'][j] = min(int(steps['left'][j]), clear[j])
                steps['right'][j] = min(int(steps['right'][j]), clear[j])
        new = q[r]*8.
        long = np.hypot(*np.diff(new[:, [0, 2]], axis=0).T)
        ways['length'][i] = long.sum()
        # Places keep where they are; how far along the way they lie is measured again.
        for a in np.nonzero(places['way'] == i)[0]:
            t0 = locate(moved[i], *stood.get(a, (places['x'][a], places['z'][a])))
            t1 = locate(new, places['x'][a], places['z'][a])
            places['s'][a] = np.clip(places['s'][a]+t1[0]-t0[0], 0, ways['length'][i])
            places['d'][a] += t1[1]-t0[1]
    print('pavement ways moved aside', len(moved), 'points', len(clear), 'nodes', len(pulled), 'waiting places', [(i, int(places['kind'][i])) for i in stood])
    # The book of the people's days knows the places by where they are: it keeps them, their live copies move (PRMV).
    rows = np.frombuffer(k.sec[b'PRMV'], PRMV)
    assert not np.isin(list(stood), rows['row']).any()
    more = np.zeros(len(stood), PRMV)
    for r, (i, (x, z)) in zip(more, stood.items()):
        r['row'], r['place'] = i, places[i]
        places['x'][i], places['z'][i] = x, z
    k.sec[b'PRMV'] = np.concatenate([rows, more]).tobytes()
    # One of them comes down at another corner than before.
    for key, s in BRIDGES.items():
        if 'node' in s:
            side, at = s['node']
            l = k.local(key, np.stack([nodes['x'], nodes['x']*0, nodes['z']], 1))
            old = bridge[key]
            end = 'a' if (l[ways['a'][old], 0] > 0) == bool(side) else 'b'
            was, now = int(ways[end][old]), int(np.argmin(np.hypot(l[:, 0]-BESIDE[key, 1 if side else -1], l[:, 2]-at[1])))
            assert abs(l[now, 2]-at[1]) < .5 and was != now
            links = np.frombuffer(k.sec[b'WLNK'], '<u2')
            lists = [list(links[n['first']:n['first']+n['count']]) for n in nodes]
            lists[was].remove(old)
            lists[now].append(old)
            nodes['count'] = [len(x) for x in lists]
            nodes['first'] = np.r_[0, np.cumsum(nodes['count'])[:-1]]
            k.sec[b'WLNK'] = np.concatenate([np.array(x, '<u2') for x in lists]).tobytes()
            assert len(k.sec[b'WLNK']) == links.nbytes
            ways[end][old] = now
            print(key, 'way', old, 'ends at node', now, 'instead of', was)
    # The ways over the bridges.
    extra, heights = [], []
    for key, i in bridge.items():
        b = Bridge(k, key, 0)
        b.touch = False
        ends, foots = {}, []
        for e in (0, 1):
            side = -1 if e == 0 else 1
            if b.spec['turn'][e] is None:
                p, _ = winding(b, np.linspace(0, TURNS, int(TURNS*24)+1))
                foot = p[-1]
                line = [np.array([-MID, float(b.deck(-MID)), 0.]), np.array([-18.4, float(b.deck(-18.4)), 0]), *p, foot+[.1, 0, .9], foot+[1.35, 0, 2.7], foot+[2.6, 0, 4.9]]
            else:
                p = flight_path(b, e)
                line = [np.array([side*(MID-.32), p['top'], p['turn']*.0]), np.array([side*MID, p['top'], p['turn']*.35])]
                d0, y = 0., p['top']
                for n in b.spec['flights'][e]:
                    line += [spot(p, d0-G/2+.0, y), spot(p, d0+(n-1)*G+G/2, y-n*p['rise'])]
                    d0, y = d0+(n-1)*G+LAND, y-n*p['rise']
                foot = line[-1]
                line += [foot+p['turn']*Z*.9]
                line.append(foot+p['turn']*Z*1.9+side*X*1.3)
                n = k.local(key, (nodes['x'][ways[i]['a']], 0, nodes['z'][ways[i]['a']]))
                if n[0]*side < 0:
                    n = k.local(key, (nodes['x'][ways[i]['b']], 0, nodes['z'][ways[i]['b']]))
                if (line[-1][2]-n[2])*p['turn'] > 4:      # back along the pavement, clear of the flights
                    line += [np.array([side*BESIDE[key, side], 0, foot[2]+z]) for z in p['turn']*np.array([.7, -1.5])]
                    line += [np.array([side*BESIDE[key, side], 0, z]) for z in np.arange(line[-1][2], n[2], -p['turn']*3.)[1:]]
                    for q in line[-20:]:
                        if q[1] == 0:
                            q[1] = b.ground(q[0], q[2])+.02
            for q in line[-3:]:
                q[1] = min(q[1], b.ground(q[0], q[2])+.02)
            foots.append(foot[[0, 2]])
            ends[e] = line
        w = ways[i]
        a, c = k.local(key, (nodes['x'][w['a']], 0, nodes['z'][w['a']])), k.local(key, (nodes['x'][w['b']], 0, nodes['z'][w['b']]))
        first = 0 if a[0] < 0 else 1
        assert (a[0] < 0) != (c[0] < 0)
        deck = [np.array([x, float(b.deck(x)), 0.]) for x in ((-9, -4.5, 0, 4.5, 9) if first == 0 else (9, 4.5, 0, -4.5, -9))]
        full = [np.array([a[0], b.ground(a[0], a[2]), a[2]]), *ends[first][::-1], *deck, *ends[1-first], np.array([c[0], b.ground(c[0], c[2]), c[2]])]
        full = np.array(full)
        keep = np.r_[True, np.linalg.norm(np.diff(full[:, [0, 2]], axis=0), axis=1) > .05]
        full = full[keep]
        v = b.world(full)
        x, z = np.rint(v[:, 0]/8).astype(int), np.rint(v[:, 2]/8).astype(int)
        row = np.zeros(len(v), tr.STEP)
        row['x'], row['z'] = x, z
        row['left'] = row['right'] = int(.62*M)
        w['first'], w['count'] = len(steps)+sum(map(len, extra)), len(v)
        w['length'] = np.hypot(np.diff(x*8.), np.diff(z*8.)).sum()
        extra.append(row)
        tall = np.zeros(len(v), WALT)
        tall['way'], tall['step'], tall['y'], tall['half'] = i, np.arange(len(v)), v[:, 1], .95*M
        far = np.linalg.norm(full[:, None, [0, 2]]-np.array(foots), axis=2).min(1)      # on the pavement he may walk where he likes
        tall['half'][(full[:, 1]-[b.ground(q[0], q[2]) for q in full] < .1) & (far > .5)] = 2.4*M
        heights.append(tall)
        print(key, 'way', i, len(v), 'points', round(float(w['length'])/M, 1), 'm')
        k.tracks[key] = full
    return np.concatenate([steps, *extra]), np.concatenate(heights)


def locate(line, x, z):
    """(how far along, how far aside) of a place at a way."""
    a, b = line[:-1, [0, 2]], line[1:, [0, 2]]
    d = b-a
    l = np.maximum(np.hypot(*d.T), 1e-6)
    t = np.clip((((x, z)-a)*d).sum(1)/l**2, 0, 1)
    q = a+d*t[:, None]
    i = np.argmin(np.hypot(*(q-(x, z)).T))
    s = np.r_[0, np.cumsum(l)][i]+t[i]*l[i]
    return s, ((z-a[i, 1])*d[i, 0]-(x-a[i, 0])*d[i, 1])/l[i]


def fit(old, new):
    if Path(old).resolve() == Path(new).resolve():
        raise ValueError('use separate folders')
    import numba
    numba.set_num_threads(min(4, numba.get_num_threads()))
    k = Town(old)
    k.names = k.sec[b'PNAM'].decode().split('\0')[:-1]
    k.tracks = {}
    sec = k.sec
    k.things = k.things.copy()
    # ---- the old ones go: their floors, piers, treads, grips
    holds = np.frombuffer(sec[b'HOLD'], h.HOLD).copy()
    lamps = np.frombuffer(sec[b'LAMP'], '<f4').reshape(-1, 8).copy()
    tpts = np.frombuffer(sec[b'TPTS'], '<f4').reshape(-1, 4).copy()
    places = np.frombuffer(sec[b'WPLC'], tr.PLACE).copy()
    walls = np.frombuffer(sec[b'WALL'], bodies.WALL).copy()
    faces = np.frombuffer(sec[b'STEP'], FACE)
    dead, bare, sunk = np.zeros(len(holds), bool), np.zeros(len(faces), bool), np.zeros(len(walls), bool)
    for key in BRIDGES:
        shift(k, key, holds, tpts, lamps, places)
        a, c = k.local(key, holds['a']), k.local(key, holds['b'])
        beam = holds['kind'] == h.BEAM
        dead |= beam & (np.abs(np.abs(a[:, 2])-1.14) < .06) & (np.abs(a[:, 1]-7.04) < .06) & (np.abs(a[:, 0]) < 14) & (np.abs(c[:, 0]) < 14)
        cross, = np.nonzero(beam & (np.abs(a[:, 0]) < .6) & (np.abs(c[:, 0]) < .6) & (a[:, 1] < 1.6) & (np.minimum(a[:, 2], c[:, 2]) < -1.3) & (np.maximum(a[:, 2], c[:, 2]) > 1.3))
        for i in cross:                                    # the barrier in the middle ends at the plinth on either side
            r = holds[i].copy()
            t = [(z-a[i, 2])/(c[i, 2]-a[i, 2]) for z in ((-1.35, 1.35) if a[i, 2] < 0 else (1.35, -1.35))]
            p, q = r['a'].astype(float), r['b'].astype(float)
            holds['b'][i] = p+(q-p)*t[0]
            r['a'] = p+(q-p)*t[1]
            k.grips.append(tuple(r.tolist()))
        l = k.local(key, faces['p'].reshape(-1, 3).astype(float)).reshape(-1, 3, 3).mean(1) if key == 'north' else None
        if l is not None:
            bare |= (faces['layer'] == TREAD) & (np.abs(l[:, 0]) < 14.5) & (np.abs(l[:, 2]) < 10.6) & (l[:, 1] < 6.4)
        p, q = k.local(key, np.c_[walls['a'][:, 0], walls['low'], walls['a'][:, 1]]), k.local(key, np.c_[walls['b'][:, 0], walls['high'], walls['b'][:, 1]])
        mid = (p+q)/2
        sunk |= (np.abs(np.abs(mid[:, 0])-12.5) < .1) & (np.abs(mid[:, 2]-5.7) < .1) & (walls['matter'] == 8)
        if key == 'south':
            g = (np.abs(mid[:, 0]+15.8) < .35) & (mid[:, 2] > -9.2) & (mid[:, 2] < -5) & (mid[:, 1] < 3)
            sunk |= g
            a, c = k.local(key, holds['a']), k.local(key, holds['b'])
            dead |= beam & (np.abs(a[:, 0]+15.8) < .3) & (np.abs(a[:, 2]+6.7) < 2)
        print(key, 'holds off', int(dead.sum()), 'treads off', int(bare.sum()), 'walls off', int(sunk.sum()), 'barriers', len(cross))
    # ---- the new ones, near, middle, far
    built, rows, vs, ix = {}, [], [sec[b'VERT']], [sec[b'INDX']]
    nv, ni = len(vs[0])//VERTEX.itemsize, len(ix[0])//4
    for key, s in BRIDGES.items():
        row = np.zeros((), MESH)
        row['base'], row['flags'] = nv, 0
        for level in range(3):
            b = Bridge(k, key, level)
            ends = build(b)
            if level == 0:
                built[key] = ends
            p, n, mat, ao, uv, tri = b.arrays()
            see = np.isin(mat, [MAT[x] for x in ('net', 'hedge')])
            if level < 2:
                ao = lighten(p/M+[0, -float(b.ground(0, 0))*0, 0], n, tri, ao, ground=True, reach=2.2, rays=20 if level == 0 else 10, floor=.36, skip=see)
            if level == 0:
                size = max(.0625, np.abs(p).max()/31100)
                row['scale'], row['c'], row['r'] = size, (p.min(0)+p.max(0))*.5, np.linalg.norm(np.ptp(p, axis=0))*.5+2
                row['near'] = (30*M+row['r']*.55, 120*M, 0)
            v, t, _ = Ready((p, n, mat, ao, uv, tri)).finish(size)
            used, back = np.unique(t, return_inverse=True)
            row['first'][level], row['count'][level] = ni, len(t)
            vs.append(v[used].tobytes())
            ix.append((back.ravel()+nv-int(row['base'])).astype('<u4').tobytes())
            nv, ni = nv+len(used), ni+len(t)
        rows.append(row)
        print(key, 'triangles', (row['count']//3).tolist(), flush=True)
    for line in k.report:
        print(line)
    # ---- people
    ways, nodes = np.frombuffer(sec[b'WWAY'], tr.WAY).copy(), np.frombuffer(sec[b'WNOD'], tr.NODE).copy()
    steps = np.frombuffer(sec[b'WPNT'], tr.STEP).copy()
    steps, heights = routes(k, built, ways, nodes, steps, places)
    sec[b'WWAY'], sec[b'WNOD'], sec[b'WPNT'], sec[b'WPLC'] = ways.tobytes(), nodes.tobytes(), steps.tobytes(), places.tobytes()
    if b'WALT' not in sec:
        k.order.append((b'WALT', WALT.itemsize))
    sec[b'WALT'] = heights.tobytes()
    # ---- slides: the four that lay on the old rails of the football ground move over, the others are new
    toys = bytearray(sec[b'TOYS'])
    names = [toys[i:i+20].split(b'\0')[0].decode() for i in range(0, len(toys), 96)]
    old4 = slide_rows(names)
    assert len(k.slides['football']) == len(old4)
    first = len(tpts)
    more = []
    for i, line in zip(old4, k.slides['football']):
        struct.pack_into('<II', toys, 96*i+24, first+sum(map(len, more)), len(line))
        more.append(np.c_[line, np.full(len(line), .094*M)].astype('<f4'))
    sec[b'TOYS'] = bytes(toys)
    sec[b'TPTS'] = np.concatenate([tpts, *more]).tobytes()
    n = 0
    for key in ('south', 'north'):
        for line in k.slides[key]:
            k.chute([tuple(p) for p in line], .094, flags=tk.SOUND | tk.WET, use=[], name='ring_rail'+str(n))
            n += 1
    spiral, = k.slides['north ramp']
    k.chute([tuple(p) for p in spiral], .094, friction=.012, speed=8.5, flags=tk.SOUND | tk.WET, use=[], name='ring_corkscrew')
    at, rem = divmod(len(sec[b'GWRD']), WORDS.size)
    assert not rem
    marks = [tuple(p) for p in spiral[[3, 16, 32, 48, 61]]]
    k.gap('ring_corkscrew', 'The Corkscrew', '코르크 따개', marks, flags=1, radius=1.6, text=at)
    k.titles.append(WORDS.pack(2, 'The Corkscrew'.encode('utf-16le'), '코르크 따개'.encode('utf-16le')))
    # ---- floors: nine rows are used again, the rest goes in before the liner's, which are counted from the end
    plats = np.frombuffer(sec[b'PLAT'], PLAT).copy()
    fresh = np.array(k.plats, PLAT)
    plats[k.old_plats] = fresh[:len(k.old_plats)]
    end = len(plats)-int(np.frombuffer(sec[b'SHIP'], '<u4')[0])
    sec[b'PLAT'] = np.concatenate([plats[:end], fresh[len(k.old_plats):], plats[end:]]).tobytes()
    tread = np.zeros(len(k.treads), FACE)
    tread['p'], tread['layer'] = np.array(k.treads), TREAD
    sec[b'STEP'] = np.concatenate([faces[~bare], tread]).tobytes()
    gone = [i for rows_ in k.gone.values() for i in rows_]
    sec[b'CFIT'] = np.union1d(np.frombuffer(sec[b'CFIT'], '<u4'), gone).astype('<u4').tobytes()
    walls['high'][sunk] = walls['low'][sunk]+1         # rows keep their numbers; these are a finger high and below the ground
    walls['low'][sunk] -= 4000
    walls['high'][sunk] -= 4000
    sec[b'WALL'] = walls.tobytes()
    sec[b'HOLD'] = holds[~dead].tobytes()
    before = occupancy(lamps)
    for i, r in k.moved.items():
        lamps[i] = r
    lamps = np.concatenate([lamps, np.array(k.lights, '<f4')])
    after = occupancy(lamps)
    print('floors', len(fresh), 'treads', len(tread), 'walls', len(k.collision), 'grips', len(k.grips), 'lamps', len(k.lights), 'busiest square changed', after[after > before].max())
    sec[b'LAMP'] = lamps.astype('<f4').tobytes()
    assert len(sec[b'PLAT'])//48 < 60000
    # ---- the three models, before those of the ground
    cut = k.head[4]
    sec[b'VERT'], sec[b'INDX'] = b''.join(vs), b''.join(ix)
    off = cut*MESH.itemsize
    sec[b'MESH'] = sec[b'MESH'][:off]+np.array(rows, MESH).tobytes()+sec[b'MESH'][off:]
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    k.head[4] += len(rows)
    sec[b'PNAM'] += b''.join(f'ring_bridge_{key}'.encode()+b'\0' for key in BRIDGES)
    sec[b'BODY'] += bytes(len(rows)*bodies.BODY.itemsize)
    for i, row in enumerate(k.bridges.values()):
        t = k.things[row]
        t['mesh'], t['yaw'], t['scale'] = cut+i, 0, 4096
    if os.environ.get('BRIDGE_TRACKS'):
        np.save(os.environ['BRIDGE_TRACKS'], {key: k.origin[key]+M*(v@k.axes[key]) for key, v in k.tracks.items()}, allow_pickle=True)
    k.save(new)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
