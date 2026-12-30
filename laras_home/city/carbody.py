"""What the vehicles of cars.py have in common: wheels, seats, plates, mouldings, and Car, two shells with all that is drawn on
them. Drawings are in millimetres: from the side (z ahead, y up), from ahead or behind (x, y), from above (x, z).
"""
import math

import mapbox_earcut as earcut
import numpy as np
import shapely
import shapely.affinity
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

from bodywork import (BLACK, CHROME, DARK, GAP, GLASS, GREY, INSIDE, LINING, MM, PAINT, RUBBER, SEAT, Line, Sheet,
                      bar, both, circle, cube, dye, merge, polygons, prism, put, rect, shape, stroke, tub, turned, warp)
from mesh import Mesh

HOLE = dye(8, 8, 9, .9)
DENTS = []                       # (z, y, radius, depth) for the next car: see cars.WORN
TYRE = dye(30, 30, 31, .85)
STEEL = dye(118, 120, 124, .42)
COVER = dye(132, 135, 140, .34)
ALLOY = dye(150, 153, 158, .25, True)


# ------------------------------------------------------------------------------------------------ wheels
def disc(m, mat, x, q, a, s, k):
    """A flat round facing +x: s its radius, its middle q from the axle at the angle a."""
    put(m, mat, [(x, q*math.cos(a)+s*math.cos(t), q*math.sin(a)+s*math.sin(t)) for t in (2*math.pi*i/k for i in range(k))])


def wheel(kind, R, T, lod=0, rim=.655):
    """Centre at the origin, axle along x, outside at +x. R: tyre radius, T: width."""
    m = Mesh()
    n = (32, 8, 6)[lod]
    h, r = T/2, R*rim
    look = {'steel': STEEL, 'cab': STEEL, 'trim': COVER, 'alloy': ALLOY, 'truck': STEEL, 'white': dye(200, 198, 190, .3), 'red': dye(120, 22, 20, .3)}[kind]
    if lod == 2:
        turned(m, [(R, h), (r, h)], n, RUBBER)
        return turned(m, [(r, h), (0, h)], n, look)
    if lod:
        turned(m, [(R, -h+4), (R, h), (r, h)], n, TYRE, sharp=60)
        disc(m, look, h, 0, 0, r, n)
        return m

    # Two water channels, the shoulder, two ridges moulded into the wall and a bead under the flange.
    farm = R > 450 and kind != 'truck'
    truck, cover, cast = kind == 'truck', kind == 'trim', kind == 'alloy'
    d = R-r
    tread = [(R-12, -h), (R, -.26*h), (R-5, -.18*h), (R, .32*h), (R-5, .40*h), (R-3, .80*h)]
    rubber = dye(39, 38, 38, .78)
    wall = [(R-.15*d, h-6), (R-.23*d, h), (R-.29*d, h-3), (r+.16*d, h), (r, h-9)]
    if farm:                                             # bars across the tread instead
        tread = [tread[0], (R, -.70*h), tread[-1]]
        bands = [TYRE, TYRE]
    else:
        bands = [TYRE, RUBBER, TYRE, RUBBER, TYRE]
    turned(m, tread+wall, n, bands+[TYRE, rubber, TYRE, rubber, BLACK], sharp=45)
    f = h-(T*.32 if truck else 10 if cover or cast else 31)
    turned(m, [(r, h-9), (r*.957, h-2), (r*.87, f)], n, [look, look if cover else GREY], sharp=42)
    brake = dye(56, 52, 48, .48)
    if farm or cast:
        disc(m, brake, f-48, 0, 0, r*.94, 20)
    else:                                                # close the view past the brake at a grazing angle
        turned(m, [(r*.89, f), (r*.92, f-40), (0, f-40)], 16, [HOLE, brake], ao=.72)

    def point(x, rad, a):
        return x, r*rad*math.cos(a), r*rad*math.sin(a)

    hub = f+(14 if cover else 6 if cast else 19)
    if cast:
        turned(m, [(r*.87, f), (r*.84, f-54)], n, GREY, ao=.6)
        turned(m, [(r*.37, hub), (r*.38, f-38)], 16, look, ao=.7)
        for k in range(7):
            a = math.tau*k/7
            # A crowned spoke, rounded over into the two sides of the casting.
            for s in (1, -1):
                q = [(point(x, .32, a+s*b), point(y, .89, a+s*c)) for x, y, b, c in
                     [(hub+3, f+4, 0, 0), (hub+2, f+2, .19, .066), (hub-4, f-4, .26, .102), (hub-30, f-33, .27, .11)]]
                for i, ((u, v), (w, z)) in enumerate(zip(q, q[1:])):
                    put(m, look, [u, v, z, w][::s], [1., .86, .52][i])
        disc(m, look, hub, 0, 0, r*.37, 16)
    else:
        # The web between flange and boss. Each sector has a pierced opening with a turned-in edge.
        for k in range(8):
            a = math.tau*(k+.5)/8
            b = math.pi/8
            outer = [point(f, .87, a+b*i/2) for i in range(-2, 3)]
            inner = [point(hub, .40, a+b*i) for i in (1, 0, -1)]
            edge = outer+inner
            slots = [(.74, -.68), (.825, -.50), (.825, .50), (.74, .68), (.565, .48), (.565, -.48)]
            holes = [(.68, -.43), (.795, -.21), (.795, .21), (.68, .43), (.565, .21), (.565, -.21)]
            x = f+(4 if cover else -3)
            mouth = [point(x, rad, a+b*t) for rad, t in (slots if cover else holes)]
            back = [point(x-15, .68+(rad-.68)*.82, a+b*t*.82) for rad, t in (slots if cover else holes)]
            for i, j in enumerate([0, 1, 3, 4, 5, 7]):
                end = [1, 3, 4, 5, 7, 8][i]
                u = (i+1) % 6
                web = np.array((edge+edge[:1])[j:end+1]+[mouth[u], mouth[i]])
                norm = web.copy()
                norm[:, 0] = r
                norm[:, 1:] *= .15 if cover else .52
                norm[-2:, 1:] += (np.mean(mouth, 0)[1:]-web[-2:, 1:])*1.8
                put(m, look, web, [1.]*(end-j+1)+[.82, .82], norm/np.linalg.norm(norm, axis=1)[:, None])
                put(m, look, [mouth[i], mouth[u], back[u], back[i]], [.75, .75, .22, .22])
        disc(m, look, hub, 0, 0, r*.40, 16)

    if kind == 'cab':
        turned(m, [(.394*r, hub), (.37*r, hub+7), (.29*r, hub+14), (0, hub+18)], 20, [BLACK, CHROME, CHROME], sharp=68)
    else:
        cap = CHROME if kind in ('white', 'red') else look
        turned(m, [(r*.215, hub), (r*.177, hub+(38 if truck else 7)), (0, hub+(39 if truck else 8))], 12, [GREY, cap])
    for k in range(6 if truck else 4):
        a = math.tau*(k+.5)/(6 if truck else 4)
        turned(m, [(r*.082, 0), (r*.054, 6), (0, 6)], 4 if truck or farm else 6, [GREY if cover else BLACK, STEEL], point(hub, .297, a), sharp=20)
    bar(m, RUBBER, [point(f-6, .87, .79), point(h-1, .82, .79)], [5., 3.5], 4)
    return m


def inner_twin(R, T):
    """Only the tread and the back of the inner tyre of a pair can be seen."""
    return turned(Mesh(), [(0, -T*.4), (R, -T*.48), (R, T*.5)], 32, TYRE, ao=.55)


# ------------------------------------------------------------------------------------------------ fittings
def plate(m, y, z, front, age=2, square=False, x=0., tilt=0.):
    """age 0: 1983 to 87, 1: to 92, 2: to 97. tilt: how far its top leans in."""
    w, h = (285, 203) if square else (520, 111)
    s = 1 if front else -1
    code = 0 if front else (2 if square else 1)
    p = [(x-s*w/2, y, z), (x+s*w/2, y, z), (x+s*w/2, y+h, z-s*tilt), (x-s*w/2, y+h, z-s*tilt)]
    m.poly(np.array(p, float)*MM, 'plate', 1., [(age*2+u, code-4+v) for u, v in ((0, .01), (1, .01), (1, .99), (0, .99))])
    return m


POLICE, TAXI, AMBULANCE, FIRE, BLIND, HIRE, BAND = 4, 5, 6, 7, 8, 9, 10      # BAND: POLICE on the yellow


def words(m, code, p, ao=1.):
    """Four corners from the lower left, as one reads."""
    m.poly(np.array(p, float)*MM, 'plate', ao, [(u, code-4+v) for u, v in ((0, .01), (1, .01), (1, .99), (0, .99))])
    return m


def seat(m, x, z, y, w, h=560, mat=SEAT, head=True, rake=.22):
    """A chair: cushion and back in one piece, a rest for the head."""
    d = rake*h
    prism(m, mat, [(z+250, y), (z+258, y+130), (z-170, y+135), (z-170-d, y+h), (z-215-d, y+h+20), (z-262-d*.9, y+h-20), (z-300, y+60)], x-w/2, x+w/2, .8)
    if head:
        cube(m, mat, x-w*.24, y+h+38, z-262-d, x+w*.24, y+h+165, z-190-d, '', ao=.9)
        for s in (-1, 1):
            bar(m, CHROME, [(x+s*w*.12, y+h-10, z-226-d), (x+s*w*.12, y+h+42, z-226-d)], 6, 3, False)
    return m


def steering(m, x, y, z, r=185, tilt=62.):
    a = math.radians(tilt)
    c, s = math.cos(a), math.sin(a)
    bar(m, RUBBER, [(x+r*math.cos(t), y+r*math.sin(t)*s, z+r*math.sin(t)*c) for t in np.linspace(0, 2*math.pi, 13)], 13, 3, cap=False)
    cube(m, INSIDE, x-r*.9, y-16, z-12, x+r*.9, y+16, z+10, 'lr')
    bar(m, INSIDE, [(x, y, z), (x, y-60, z+260)], 26, 3, cap=False)
    return m


def mirror(m, x, y, z, mat=BLACK, w=150, h=100):
    """A curved shell on a short black foot. The glass looks back and slightly inwards."""
    path = [(-1., -.48), (-.68, -.94), (.67, -.98), (.97, -.60), (1., .48), (.73, .91), (-.56, 1.), (-.90, .67)]
    rings = []
    for scale, depth in ((.84, -23), (1., -26), (.99, 7), (.80, 39), (.38, 51)):
        rings.append(np.array([(x+8+w/2+(w/2-8)*u*scale, y+h*.5*v*scale, z+depth-u*scale*10) for u, v in path]))
    for k, (a, b) in enumerate(zip(rings, rings[1:])):
        for i in range(len(path)):
            j = i-1
            q = np.array([a[j], a[i], b[i], b[j]])
            n = q-(x+8+w/2, y, z-8)
            n[:, 0] *= .52
            put(m, RUBBER if k == 0 else mat, q, n=None if not k else n/np.linalg.norm(n, axis=1)[:, None])
    put(m, mat, rings[-1])
    put(m, CHROME, rings[0][::-1])
    prism(m, BLACK, [(z-14, y-h*.54), (z-9, y-6), (z+25, y+4), (z+54, y-h*.58)], x-42, x+38)


def tailpipe(m, mat, path, r, n):
    """A rolled end and a sooty bore."""
    bar(m, mat, path, r, n, False)
    x, y, z = path[-1]
    t = np.arange(10)*math.tau/10
    a = [(x+r*math.cos(v), y+r*math.sin(v), z) for v in t]
    b = [(x+(r-3)*math.cos(v), y+(r-3)*math.sin(v), z+2) for v in t]
    for i in range(len(a)):
        put(m, STEEL, [a[i], a[i-1], b[i-1], b[i]])
    put(m, HOLE, b[::-1], .25)


class Moulding:
    """A profile [(out, y), ...] from below upwards, run along a shell's outline: bumpers, strips, gutters."""

    def __init__(self, shell, y0, profile, fine, r=8.):
        self.shell, self.y0, self.fine = shell, y0, fine
        q = np.asarray(profile, float)
        t = np.r_[0, np.cumsum(np.maximum(np.linalg.norm(np.diff(q, axis=0), axis=1), 1.))]
        self.q, self.t = q, t
        k = r if fine else 0
        self.d, self.y = Line(*[(a, b, k) for a, b in zip(t, q[:, 0])]), Line(*[(a, b, k) for a, b in zip(t, q[:, 1])])
        self.knots = merge(self.d.knots, 1.5) if fine else t

    def F(self, u, b):
        u, b = np.broadcast_arrays(np.asarray(u, float), np.asarray(b, float))
        s = self.shell
        p = s.P(u, self.y0)
        d = s.P(np.minimum(u+3, s.u1), self.y0)-s.P(np.maximum(u-3, s.u0), self.y0)
        k = np.maximum(np.hypot(d[..., 0], d[..., 2]), 1e-9)
        o = self.d(b)
        x = p[..., 0]+d[..., 2]/k*o
        return np.stack([np.where((u >= s.u1) | (u <= s.u0), 0., x), self.y(b), p[..., 2]-d[..., 0]/k*o], -1)

    def sheet(self, u0, u1, ul):
        s = Sheet(self.F, box(u0, 0, u1, self.t[-1]), ul, self.knots)
        s.tol, s.bend = (3., .4) if self.fine else (14., 1.5)
        return s

    def cap(self, m, u, ahead, mat):
        """Closes the end at u; ahead: it looks forward."""
        p = self.F(np.full(len(self.q), u), self.t)
        put(m, mat, p[::-1] if ahead else p, .7)


class Car:
    """Body and cabin (which may be missing), wheels, and everything drawn on them. lod 0 fine, 1 middle, 2 far."""

    def __init__(self, lod, body, cabin, wb, R, T, wide, low=190., gap=(42, 38), wheels='steel', axles=None, open_top=True, rim=.655, tol=None, arched=9):
        self.lod, self.body, self.cabin, self.R, self.T, self.low, self.wheels, self.rim = lod, body, cabin, R, T, low, wheels, rim
        self.fine = f = lod == 0
        self.detail = f and cabin is not None and R <= 326     # passenger cars and the small van
        tol = tol or (4.3 if self.detail else 5., 34., 60.)[lod]
        rolls = 3 if self.detail else 2 if f else 1
        for z, y, r, d in DENTS:
            body.flares.append(lambda a, b, z=z, y=y, r=r, d=d: -d*np.exp(-(((a-z)/r)**2+((b-y)/(r*.7))**2)**1.5))
        self.axles = axles or [(wb/2, 1), (-wb/2, 1)]       # z, wheels a side
        self.sizes = None                                   # radius, width, half track of each axle, if they differ
        self.behind = {}                                    # doors at the back: region of the skin, hinge
        self.wide = wide                                    # of the wheels, outside to outside, halved
        self.arch = [(z, R+gap[i > 0]) for i, (z, _) in enumerate(self.axles[:arched]) if gap]
        ends = [z+s*r for z, r in self.arch for s in (-1, 1)]
        self.skin, self.edge, self.lid = body.sheets(tol, low, ends if f else (), body.half.sharp if f else (), rolls)
        self.sheets = [self.skin, self.edge, self.lid]
        self.half, self.one = Mesh(), Mesh()                # the driver's left, mirrored at the end; what stands in the middle or on one side
        self.k = 16 if f else 8                             # corners of a round hole
        self.doors, self.fits, self.flaps, self.signs = {}, {}, {}, {}      # signs: words on a door, by its name and side
        self.lifts = Mesh()                                 # what goes up with the boot
        self.parts, self.sockets, self.shown, self.glazed = {}, {}, {}, False
        if cabin:
            def foot(u):
                y = np.full(np.shape(u), float(body.top(0)))
                for _ in range(30):
                    p = cabin.P(u, y)
                    y = body.lid(p[..., 0], p[..., 2])-14
                return y
            self.wall, self.gutter, self.roof = cabin.sheets(tol, foot, (), cabin.half.sharp if f else (), rolls)
            self.sheets += [self.wall, self.gutter, self.roof]
            u = self.wall.al
            p = cabin.P(u, foot(u)+14)
            if open_top:
                self.lid.cut(Polygon([(-60, p[0, 2])]+[(a, c) for a, _, c in p]+[(-60, p[-1, 2])]).buffer(-9))        # past the middle, or a strip stays there
        for s in self.sheets:
            s.folded = self.detail
            s.add(s.domain, PAINT)
        self.joints = set()
        self.arches = []
        for z, r in self.arch:
            if lod == 2:
                continue
            c = unary_union([circle(z, R, r, 48 if self.detail else 22 if f else 10, 0), box(z-r*.985, low-90, z+r*.985, R)])
            self.arches.append(c)
            self.skin.cut(self.on(c))
        if self.detail and len(self.arch) == 2:
            z, r = self.arch[1]
            y = min(float(body.top(z))-142, R+r+118)
            flap = rect(z-160, y-65, z-6, y+65, 22, 2)
            self.gap(list(flap.exterior.coords), 4.5, cabin=False, side=-1)
        self.holes = unary_union(self.arches) if self.arches else Polygon()

    # ---------------------------------------------------------------- drawings
    def on(self, g, cabin=False):
        return warp(g, (self.cabin if cabin else self.body).on_side)

    def on_front(self, g, cabin=False):
        return warp(g, (self.cabin if cabin else self.body).on_end(True), 50.)

    def on_rear(self, g, cabin=False):
        return warp(g, (self.cabin if cabin else self.body).on_end(False), 50.)

    def round(self, x, z, y0, y1, front=True):
        """From x on the face round the corner to z on the side: lamps, bumpers."""
        a = (self.on_front if front else self.on_rear)(box(x, y0, 3000, y1))
        return a.intersection(self.on(box(z, y0, 19000, y1) if front else box(-19000, y0, z, y1)))

    def draw(self, g, mat, off=0., **k):
        """A piece of the body's own surface, as round() and on() give it."""
        self.skin.add(g if self.fine else g.simplify(14.), mat, off if self.fine else 0, **k)

    def on_side_box(self, z0, y0, z1, y1):
        return self.on(box(z0, y0, z1, y1))

    def side(self, g, mat, off=0., **k):
        self.draw(self.on(g), mat, off, **k)

    def front(self, g, mat, off=0., **k):
        self.draw(self.on_front(g), mat, off, **k)

    def rear(self, g, mat, off=0., **k):
        self.draw(self.on_rear(g), mat, off, **k)

    def lamp(self, g, mat, off=-2., seal=4., look='x'):
        """A glass on the body with a dark joint. look: the axis it is seen along, for the reflector in it."""
        if self.fine and seal:
            self.skin.add(g.buffer(seal, join_style=2), RUBBER, -5.)
        name, (code, _) = mat
        visible = g.intersection(self.skin.domain) if self.detail else g
        q = [p for r in polygons(visible) for p in r.exterior.coords]
        if not q:
            return
        p = self.body.P(*np.array(q).T)
        i = 0 if look == 'x' else 2
        lo, hi = p.min(0), p.max(0)

        def uv(w, _):
            u = 2*(w[:, i]-lo[i])/max(hi[i]-lo[i], 1)-1
            v = (w[:, 1]-lo[1])/max(hi[1]-lo[1], 1)
            if self.detail:
                return code+.4*np.clip(u, -1, 1), np.clip(v, 0, 1)
            return code+.4*u, v
        self.skin.add(g, name, off if self.fine else 0, 1., uv)
        if self.detail and code == 0 and hi[1]-lo[1] > 68:
            # Small silver cup and bulb, under the glass. Keep its emitting face in the headlamp group.
            x, y = (lo[:2]+hi[:2])*.5
            y -= 5
            t = np.arange(8)*math.pi/4
            u, v = self.body.on_end(True)(x+12*np.cos(t), y+12*np.sin(t))
            points, normals = self.skin.frame(u, v)
            face = points+normals*(off-2)
            seat = points+normals*(off-15)
            for j in range(8):
                put(self.half, CHROME, [face[j-1], seat[j-1], seat[j], face[j]])
            put(self.half, ('lens', (.08, .5)), face)

    def window(self, g, where='side', seal=15., mat=RUBBER, off=-5., rim=None, body=False, side=0, rimmat=CHROME):
        """A pane with its rubber, in the cabin or, for buses and lorries, in the body."""
        to, sheet = {'side': self.on, 'front': self.on_front, 'rear': self.on_rear}[where], self.skin if body else self.wall
        if self.fine:
            if rim:
                sheet.add(to(g.buffer(seal+rim, join_style=2), not body), rimmat, 1.5, side=side)
            sheet.add(to(g.buffer(seal, join_style=2), not body), mat, 1., side=side)
        self.glazed |= body
        if not self.fine:
            g = g.simplify(45.)
        sheet.add(to(g, not body), GLASS if self.fine else DARK, off if self.fine else 0, side=side)

    def gap(self, line, w=6.5, where='side', cabin=True, body=True, side=0):
        """A shut line, over body, edge and cabin."""
        if not self.fine:
            return
        if self.detail:
            w += 1.5
        depth = -3.2 if self.detail else -5.
        g = stroke(line, w)
        to = {'side': self.on, 'front': self.on_front, 'rear': self.on_rear}[where]
        if body:
            self.skin.add(to(g), GAP, depth, side=side)
        if cabin and self.cabin:
            self.wall.add(to(g, True), GAP, depth, side=side)
        if where == 'side' and body:
            y = float(self.body.top(0))-20
            for a, b in zip(line[:-1], line[1:]):
                lo, hi = sorted((a, b), key=lambda p: p[1])
                if lo[1] < y <= hi[1]:
                    z = lo[0]+(hi[0]-lo[0])*(y-lo[1])/(hi[1]-lo[1])
                    self.edge.add(rect(z-w/2, 0, z+w/2, 60), GAP, -4., side=side)

    def joint(self, draw, *args, **kwargs):
        """On the moving car the part itself is cut out here."""
        starts = [len(s.layers) for s in self.sheets]
        draw(*args, **kwargs)
        for s, start in zip(self.sheets, starts):
            self.joints.update(id(layer) for layer in s.layers[start:])

    def door(self, name, line, hinge):
        """A shut line that is a door: its outline from the side, z of its hinges."""
        self.joint(self.gap, list(line)+[line[0]])
        g, z = Polygon(line).buffer(0), [p[0] for p in line if abs(p[1]-self.body.top(0)) < 200]
        self.doors[name] = dict(g=g, z=(min(z), max(z)), hinge=hinge)

    def fit(self, z, y=800.):
        """Where a mirror or a handle at z belongs: to the door there, or to the body."""
        for k, d in self.doors.items():
            if d['g'].buffer(12).contains(Point(z, y)):
                return self.fits.setdefault(k, Mesh())
        return self.half

    def lid_gap(self, line, w=6.5):
        if self.fine:
            self.lid.add(stroke(line, w+1.5 if self.detail else w), GAP, -3.2 if self.detail else -5.)

    def bonnet(self, line):
        """Its outline from above, from the middle ahead round to the middle behind; hinged behind."""
        self.joint(self.lid_gap, line)
        z = line[-1][1]
        self.flaps['bonnet'] = (dict(lid=Polygon([(-50, line[0][1])]+list(line)+[(-50, z)])), (0., float(self.body.top(z))-12, z), -50.)

    def _tail(self, face, y):
        """The rolled edge over a face drawn from behind."""
        x = max(p[0] for p in face)
        return box(self.body.u0-9, -9, float(self.body.on_end(False)(np.array([x]), np.array([y]))[0][0]), 99)

    def tailgate(self, face, glass, top):
        """A hatch: its half outline from behind on the body, then on the cabin; hinged at the roof."""
        self.joint(self.gap, face, 6., 'rear', False)
        self.joint(self.gap, glass, 6., 'rear', body=False)
        up = Polygon([(-50, face[0][1])]+list(face)+[(face[-1][0], 1200), (-50, 1200)])
        x = glass[0][0]
        self.flaps['boot'] = (dict(skin=self.on_rear(up.intersection(box(-60, 0, 9999, 9999))), edge=self._tail(face, face[-1][1]-60), lid=box(-50, -9999, x, self.cabin.rear(self.cabin.at)+90),
                                   wall=self.on_rear(Polygon([(-50, 600), (glass[0][0], 600)]+list(glass)+[(-50, top)]), True)),
                              (0., top-6., float(self.cabin.rear(top))+40), 78.)
        self.joint(self.edge.add, stroke([(self._tail(face, face[-1][1]-60).bounds[2], -9), (self._tail(face, face[-1][1]-60).bounds[2], 99)], 6.5) if self.fine else None, GAP, -4.)

    def bootlid(self, face, deck):
        """A boot: the half outline of its face from behind, of its deck from above; hinged ahead."""
        self.joint(self.gap, face, 6., 'rear', False)
        self.joint(self.lid_gap, deck)
        up = Polygon([(-50, face[0][1])]+list(face)+[(face[-1][0], 1300), (-50, 1300)])
        z = deck[-1][1]
        e = self._tail(face, face[-1][1]-40)
        self.flaps['boot'] = (dict(skin=self.on_rear(up), edge=e, lid=Polygon([(-50, -9999), (deck[0][0], -9999)]+list(deck)+[(-50, z)])),
                              (0., float(self.body.top(z))-12, z), 62.)
        self.joint(self.edge.add, stroke([(e.bounds[2], -9), (e.bounds[2], 99)], 6.5) if self.fine else None, GAP, -4.)

    def on_edge(self, z0, z1, mat, b0=0., b1=60., cabin=False):
        """A strip on the rolled edge: gutters, waist mouldings."""
        (self.gutter if cabin else self.edge).add(rect(z0, b0, z1, b1), mat, 1.5 if self.fine else 0)

    # ---------------------------------------------------------------- points on the surface
    def at(self, a, y, where='front', cabin=True, out=0.):
        s, sheet = (self.cabin, self.wall) if cabin else (self.body, self.skin)
        a, y = np.atleast_1d(np.asarray(a, float)), np.atleast_1d(np.asarray(y, float))
        a, y = np.broadcast_arrays(a, y)
        if where == 'side':
            u, v = s.on_side(a, y)
            x = np.ones(len(u))
        else:
            u, v = s.on_end(where == 'front')(np.abs(a), y)
            x = np.where(a < 0, -1, 1)
        p, n = sheet.frame(u, v)
        return (p+n*out)*np.stack([x, 0*x+1, 0*x+1], 1)

    def text(self, code, a0, y0, a1, y1, where='side', cabin=False, out=4., n=4, side=1, to=None):
        """Words that follow the surface. a0 to a1 as one reads them, from the side: z, else x."""
        a = np.linspace(a0, a1, n+1)
        lo, hi = self.at(a, y0, where, cabin, out), self.at(a, y1, where, cabin, out)
        if where == 'side':
            lo, hi = lo*(side, 1, 1), hi*(side, 1, 1)
        for i in range(n):
            (self.one if to is None else to).poly(np.array([lo[i], lo[i+1], hi[i+1], hi[i]])*MM, 'plate', 1., [(i/n, code-4+.01), ((i+1)/n, code-4+.01), ((i+1)/n, code-4+.99), (i/n, code-4+.99)])

    # ---------------------------------------------------------------- pieces
    def bumper(self, front, y0, profile, z_end, mat=BLACK, strip=None):
        """profile: (out, y) from below; it ends at z_end by the wheel."""
        b = Moulding(self.body, y0, profile, self.fine)
        self.shown[front] = b
        if self.lod == 2:
            return b
        u_end = float(self.body.on_side(np.array([z_end]), np.array([y0]))[0][0])
        u0, u1 = (u_end, self.body.u1) if front else (self.body.u0, u_end)
        s = b.sheet(u0, u1, self.skin.al)
        s.add(s.domain, mat)
        if strip and self.fine:
            i, smat = strip
            s.add(box(u0, b.t[i], u1, b.t[i+1]), smat)
        s.emit(self.half)
        b.cap(self.half, u_end, not front, mat)
        return b

    def face(self, front, y0, y1):
        """How far the car reaches at these heights, bumper and all."""
        s = 1 if front else -1
        z = [float(s*(self.body.front if front else self.body.rear)(y)) for y in np.linspace(y0, y1, 9)]
        if front in self.shown:
            b = self.shown[front]
            p = b.F(np.full(60, self.body.u1 if front else self.body.u0), np.linspace(0, b.t[-1], 60))
            on = (p[:, 1] > y0-5) & (p[:, 1] < y1+5)
            z += list(s*p[on, 2])
        return s*max(z)

    def number(self, front, y, age, square=False, x=0., tilt=0., out=7.):
        h = 203 if square else 111
        z = self.face(front, y, y+h)+(out if front else -out)*(1 if self.fine else 3)
        self.sockets['plate_front' if front else 'plate_rear'] = (x, y, z)
        m = self.lifts if not front and 'boot' in self.flaps else self.one
        if self.lod < 2:
            plate(m, y, z, front, age, square, x, tilt)
        if self.detail:
            s, w = (1 if front else -1), (142.5 if square else 260)
            def frame(d, depth):
                return [(x+s*a, y+b, z-s*(depth+b*tilt/h)) for a, b in
                        [(-w-d, -d), (w+d, -d), (w+d, h+d), (-w-d, h+d)]]
            rim = frame(7, 2)
            for i in range(4):
                j = i-1
                for a, b in ((frame(0, 0), rim), (rim, frame(7, 42))):
                    put(m, BLACK, [b[j], b[i], a[i], a[j]], [.62, .62, 1., 1.])
        elif self.fine:
            put(m, RUBBER, [(x-265, y+h+2, z-tilt), (x+265, y+h+2, z-tilt), (x+265, y+h+2, z-60), (x-265, y+h+2, z-60)] if front else
                [(x+265, y+h+2, z+tilt), (x-265, y+h+2, z+tilt), (x-265, y+h+2, z+60), (x+265, y+h+2, z+60)])

    def lip(self, mat=PAINT, deep=28.):
        """The turned-in edge of the arches and the dark wells behind."""
        if self.lod == 2:
            return
        W = self.wide-self.T-60
        for z, r in self.arch:
            if self.detail:
                # Same stations as the cut, right down to the ends of the sill.
                t = np.linspace(0, math.pi, 25)
                zz = np.r_[z+r*.985, z+r*np.cos(t), z-r*.985]
                yy = np.r_[self.low, self.R+r*np.sin(t), self.low]
                u, v = self.body.on_side(zz, yy)
                p, n = self.skin.frame(u, v)
                inward = np.stack([np.zeros(len(zz)), np.minimum(self.R-yy, 0), z-zz], 1)/r
                ridge = p+inward*11+n*4
                w = p+inward*15-n*2
                mid = (inward+n)*.707
                mud = 1.-.42*np.clip((self.R+150-yy)/220, 0, 1)*(zz < z)
                for a, b, na, nb, ao, end in ((p, ridge, n-inward*.38, n, 1., .97), (ridge, w, n, mid, .97, .65),
                                                (w, w-n*deep, mid, inward, .65, .3)):
                    for i in range(len(u)-1):
                        put(self.half, mat, [a[i], b[i], b[i+1], a[i+1]], mud[[i, i, i+1, i+1]]*[ao, end, end, ao],
                            [na[i], nb[i], nb[i+1], na[i+1]])
            elif self.fine:
                q = np.array([(z+r*math.cos(t), self.R+r*math.sin(t)) for t in np.linspace(-.35, math.pi+.35, 14)])
                u, v = self.body.on_side(*q[q[:, 1] > self.low].T)
                self.skin.edge(self.half, LineString(np.stack([u, v], 1)), deep, mat, .55, back=True, step=400)
            a0 = -math.asin(min(.9, (self.R-self.low+30)/r))
            arc = np.linspace(a0, math.pi-a0, (20 if self.detail else self.k//2)+1)
            for a, b in zip(arc[:-1], arc[1:]):
                y, zz = (np.array([self.R+(r+3)*math.sin(t) for t in (a, b)]), np.array([z+(r+3)*math.cos(t) for t in (a, b)]))
                x = self.body.P(self.body.on_side(zz, y)[0], y)[:, 0]-9
                p, q = [(x[i], y[i], zz[i]) for i in (0, 1)], [(W, y[i], zz[i]) for i in (0, 1)]
                put(self.half, RUBBER, [p[0], q[0], q[1], p[1]], .35)
            if self.fine:
                put(self.half, RUBBER, [(W, self.R+(r+3)*math.sin(t), z+(r+3)*math.cos(t)) for t in arc[::-1]], .3)

    def under(self, boot=True):
        """The floor from below, and dark walls that close the view through the seams."""
        z0, z1 = float(self.body.rear(self.low))+90, float(self.body.front(self.low))-90
        w, y = float(self.body.half(self.low))-10, self.low+12
        if self.detail:
            w = min(w, self.wide-self.T)                    # behind the brake discs
        q = [(-w*.7, y, z0), (w*.7, y, z0), (w, y, z0+300), (w, y, z1-300), (w*.7, y, z1), (-w*.7, y, z1), (-w, y, z1-300), (-w, y, z0+300)]
        put(self.one, RUBBER, q, .3, (0, -1, 0))
        if self.detail and len(self.arch) == 2:
            a, b = self.arch
            x = float(self.body.half(self.low+36))
            cube(self.half, CHROME if self.wheels == 'cab' else BLACK, x-26, self.low+8, b[0]+b[1], x+4, self.low+36, a[0]-a[1], 'ld')
        if self.fine:
            put(self.one, HOLE, q[::-1], .3)
            for z, s in ((z1-90, 1), (z0+90, -1))[:1+boot]:     # behind the face, short of its round corners
                h, b = float(self.body.top(z))-90 if self.cabin else self.low+.28*(float(self.body.top(z))-self.low), float(self.body.P(self.body.on_side(np.array([z]), np.array([500.]))[0], 500.)[0, 0])-130
                put(self.one, HOLE, [(-b, y, z), (b, y, z), (b, h, z), (-b, h, z)][::s], .3)

    def shadow(self, much=.66, spread=170., z0=None, z1=None):
        """The dark patch between the wheels; goes with the windows, being see-through."""
        z0 = float(self.body.rear(self.low+100))+70 if z0 is None else z0
        z1 = float(self.body.front(self.low+100))-70 if z1 is None else z1
        blot(self.one, self.wide-10, z0, z1, much, spread)

    def cabin_tub(self, z0, z1, y0, belt, w, mat=INSIDE, skip=''):
        tub(self.one, mat, w, y0, z0, belt, z1, skip)
        for s in (-1, 1):                                       # the sill under the side windows
            if self.detail:
                cube(self.one, SEAT, s*w-7, belt-253, z0+50, s*w+7, belt-78, z1-90, 'udfb', ao=.72)
                cube(self.one, INSIDE, s*w-49, belt-247, z0+340, s*w+49, belt-198, z1-340, 'd')
            q = [(s*w, belt, z0), (s*w, belt, z1), (s*(w+62), belt, z1), (s*(w+62), belt, z0)]
            put(self.one, mat, q if s > 0 else q[::-1], .8)

    def inside(self, z0, z1, y0, belt, w, front=(0, 330), rear=None, dash=None, mat=SEAT, h=640, wide=500):
        """Floor and doors from within, seats, dashboard, and where people sit."""
        zs, x = front
        self.sockets['seat_driver'], self.sockets['seat_front'] = (-x, y0+250, zs), (x, y0+250, zs)
        if rear is not None:
            self.sockets['seat_rear_left'], self.sockets['seat_rear_right'] = (x, y0+250, rear), (-x, y0+250, rear)
        if not self.fine:
            return
        m = self.one
        self.tub = (z0, z1, y0, belt, w)
        for s in (-1, 1):
            seat(m, s*x, zs, y0+110, wide, h, mat)
            if self.detail:
                for k in (-1, 1):
                    a = s*x+k*(wide/2-46)
                    prism(m, mat, [(zs-145, y0+240), (zs-84, y0+290), (zs-238, y0+h+56),
                                   (zs-316, y0+h+84)], a-39, a+39, .88)
        if rear is not None:
            prism(m, mat, [(rear+230, y0+90), (rear+240, y0+250), (rear-190, y0+230), (rear-330, y0+110+h), (rear-400, y0+110+h), (rear-330, y0+90)], -w+20, w-20, .8)
        if dash is not None:
            zd, yd = dash
            a, b = w-8, w*.66                                  # narrower ahead, where the windscreen turns
            put(m, INSIDE, [(-a, yd-260, zd-300), (-a, yd-50, zd-290), (a, yd-50, zd-290), (a, yd-260, zd-300)], .7)
            put(m, INSIDE, [(-a, yd-50, zd-290), (-a, yd, zd-220), (a, yd, zd-220), (a, yd-50, zd-290)], .9)
            put(m, INSIDE, [(-a, yd, zd-220), (-a, yd+6, zd+40), (-b, yd+16, zd+200), (b, yd+16, zd+200), (a, yd+6, zd+40), (a, yd, zd-220)], .9)
            cube(m, INSIDE, -x-150, yd-20, zd-250, -x+150, yd+50, zd-90, 'd', 26 if self.detail else 0)
            if self.detail:
                cube(m, BLACK, -x-130, yd-20, zd-258, -x+130, yd+29, zd-246, 'df')
                cube(m, INSIDE, -x-48, yd-28, zd-360, -x+48, yd+48, zd-318, 'f')
                if rear is not None and z0 > rear-600:
                    put(m, mat, [(-w, belt-62, z0-135), (-w, belt-62, rear-258),
                                 (w, belt-62, rear-258), (w, belt-62, z0-135)], .72)
            steering(m, -x, yd+15, zd-330)

    def handles(self, zs, y, kind='bar', x=None):
        """Door handles at the rear end of each door."""
        self.sockets.update({f'handle_{i}': (float(self.body.half(y)), y, z) for i, z in enumerate(zs)})
        if not self.fine:
            return
        for z in zs:
            if self.detail:
                self.side(rect(z-88, y-30, z+84, y+26, 17, 1), HOLE, -10.)
                q = np.array(rect(z-76, y-9, z+69, y+19, 10, 1).exterior.coords)[:-1]
                a = self.at(*q.T, 'side', False, -9.)
                b = self.at(*q.T, 'side', False, 9.)
                m = self.fit(z, y)
                mat = BLACK if kind == 'bar' else PAINT
                put(m, mat, b)
                for i in range(len(q)):
                    put(m, mat, [a[i-1], a[i], b[i], b[i-1]], [.48, .48, .9, .9])
            elif kind == 'bar':
                self.side(box(z-86, y-26, z+82, y+26), BLACK, -2.)
                p = self.at([z-78, z+74, z+74, z-78], [y-12, y-12, y+16, y+16], 'side', False, 14)
                o = self.at([z-78, z+74, z+74, z-78], [y-12, y-12, y+16, y+16], 'side', False, -3)
                m = self.fit(z)
                put(m, BLACK, p[::-1])
                for i, j in ((0, 1), (2, 3), (1, 2), (3, 0)):
                    put(m, BLACK, [o[i], p[i], p[j], o[j]])
            else:                                          # a flap of the car's colour over a hollow
                self.side(shape((z-84, y-24), (z+84, y-24), (z+84, y+22), (z-84, y+22), r=12, n=1), HOLE, -5.)
                self.side(box(z-74, y-2, z+62, y+20), PAINT, 3.)

    def wipers(self, *pairs, r=6.):
        """(x, y) of the pivot and the tip, on the windscreen."""
        if self.fine:
            for a, b in pairs:
                t = np.linspace(0, 1, 4)
                p = self.at(a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t, 'front', self.cabin is not None, 9.)
                bar(self.one, RUBBER, p, [r*1.4, r, r, r*.7], 3)
                if self.detail:
                    bar(self.one, BLACK, [p[0], p[1]+(0, 9, 7), p[2]], [5., 4., 3.], 4, False)
                    x, z = p[1, 0], p[1, 2]+110
                    y = self.body.lid(x, z)
                    cube(self.one, RUBBER, x-9, y-4, z-7, x+9, y+8, z+8, 'd')

    def lining(self, mat=LINING):
        """Roof and pillars from within, coarser than outside."""
        for s in self.sheets[3:] if self.cabin else self.sheets:
            s.emit(self.half, shift=-22., inside=mat, tol=14., bend=.6)
        if self.cabin and not self.detail:                      # behind the joints along the roof, which would let the sky in
            self.gutter.emit(self.half, shift=-13., inside=mat, tol=8., bend=.4)
            for s in self.sheets[:3]:                           # and behind the shut lines: one would see the far flank from behind
                s.emit(self.half, shift=-20., inside=HOLE, tol=40., bend=1.2)

    # ---------------------------------------------------------------- put together
    def coat(self, only=None, less=None):
        """Both sides of everything drawn. only, less: {sheet: region}."""
        m = Mesh()
        for s in self.sheets:
            uneven = any(l[5] for l in s.layers)
            for k in (1, -1):
                if k > 0 or uneven:
                    h = s.emit(Mesh(), only and only.get(id(s), Polygon()), less and less.get(id(s)), k)
                m.add(h, mirror=k < 0)
        return m

    def rolling(self, m, steer=0., skip=()):
        for i, (z, twin) in enumerate(self.axles):
            R, T, wide = self.sizes[i] if self.sizes else (self.R, self.T, self.wide)
            w = wheel(self.wheels, R, T, self.lod, self.rim)
            y = R-(7 if self.lod < 2 else 0)
            for s in (1, -1):
                if (i, s) in skip:
                    continue
                m.add(w, np.array([s*(wide-T/2), y, z])*MM, (0 if s > 0 else 180)+(steer if i == 0 else 0))
                if twin > 1 and self.fine:
                    m.add(inner_twin(R, T), np.array([s*(wide-T*1.6), y, z])*MM, 0 if s > 0 else 180)
        return m

    def finish(self, steer=0., wheels=True, line=True):
        if self.fine and (self.cabin or self.glazed) and line:
            self.lining()
        if self.fine and hasattr(self, 'tub'):
            self.cabin_tub(*self.tub)
        self.under()
        for q in self.fits.values():
            self.half.add(q)
        for q in (self.lifts, *self.signs.values()):
            self.one.add(q)
        m = both(self.coat(), self.half).add(self.one)
        return self.rolling(m, steer) if wheels else m

    # ---------------------------------------------------------------- taken apart
    def regions(self):
        """{part: ({sheet: region}, hinge point, axis, degrees, in the middle)}. Doors are the driver's left ones."""
        out, far_ = {}, 9999
        for k, d in self.doors.items():
            z0, z1 = d['z']
            out[k] = ({self.skin: self.on(d['g']), self.edge: box(z0, -9, z1, 99), self.lid: box(0, z0, far_, z1), self.wall: self.on(d['g'], True)},
                      (float(self.body.half(700))-25, 0., d['hinge']), (0, 1, 0), 68., False)
        for k, (r, at, turn) in self.flaps.items():
            out[k] = ({getattr(self, s): g for s, g in r.items()}, at, (1, 0, 0), turn, True)
        for k, (g, at, turn) in self.behind.items():
            out[k] = ({self.skin: g}, at, (0, 1, 0), turn, False)
        return out

    def split(self, wheels=False):
        """-> body Mesh, {part: (Mesh about its hinge, hinge, axis, degrees)}; a gap of 6.6 mm all round each part."""
        regs, out, less = self.regions(), {}, {}
        if self.detail:
            for s in self.sheets:
                s.layers = [l for l in s.layers if id(l) not in self.joints]
                s.tol = 6.
                s.bend = .38
        for r, *_ in regs.values():
            for s, g in r.items():
                less[s] = less[s].union(g) if s in less else g
        for k, (r, at, axis, turn, middle) in regs.items():
            for side in ((1,) if middle else (1, -1)):
                m = Mesh()
                for s, g in r.items():
                    join = 2 if self.detail else 1
                    p = g.intersection(s.domain).buffer(-3.3, join_style=join)
                    for h in s.holes:
                        p = p.difference(h)
                    if middle:                                  # it runs on across the car's middle
                        g = g.union(shapely.affinity.translate(g, -20.)) if s is not self.lid else g
                        p = g.buffer(-3.3, join_style=join).intersection(s.domain)
                    if p.is_empty:
                        continue
                    q = s.emit(Mesh(), only=p, side=side)
                    s.emit(q, only=p, inside=PAINT if middle else LINING if k in self.behind else INSIDE, shift=-34., tol=30., bend=1.)
                    for piece in polygons(p, 400.):             # its thickness, but not where it runs on over a sheet's border
                        ring = shapely.geometry.polygon.orient(piece).exterior
                        s.edge(q, ring.difference(shapely.boundary(s.domain).buffer(4.)), 34., PAINT, .8, step=220 if self.detail else 80)
                    m.add(q, mirror=side < 0)
                    if middle:
                        m.add(q, mirror=True)
                if k == 'boot':
                    m.add(self.lifts)
                if k in self.fits:
                    m.add(self.fits[k], mirror=side < 0)
                if (k, side) in self.signs:
                    m.add(self.signs[k, side])
                if k in self.doors and self.fine and hasattr(self, 'tub'):
                    m.add(self.card(self.doors[k]), mirror=side < 0)
                o = np.array(at)*(side, 1, 1)
                out[k+('' if middle else '_left' if side > 0 else '_right')] = (Mesh().add(m, -o*MM), tuple(o), axis, turn*(1 if middle else side))
        body = Mesh()
        for s in self.sheets:
            g = less.get(s)
            g = g.intersection(s.domain).buffer(3.3, join_style=2 if self.detail else 1) if g is not None else None
            for side in (1, -1):
                q = s.emit(Mesh(), less=g, side=side)
                if g is not None:
                    for piece in polygons(g, 400.):
                        ring = shapely.geometry.polygon.orient(piece).exterior
                        s.edge(q, ring.intersection(s.domain.buffer(-4.)), 60., PAINT, .6, back=True, step=220 if self.detail else 80)
                if self.fine and (s in self.sheets[3:] or self.glazed):
                    s.emit(q, less=g, inside=LINING, shift=-22., tol=14., bend=.6)
                    if self.cabin and s is self.gutter and not self.detail:
                        s.emit(q, less=g, inside=LINING, shift=-13., tol=8., bend=.4)
                elif self.fine and not self.detail:
                    s.emit(q, less=g, inside=HOLE, shift=-20., tol=40., bend=1.2)
                body.add(q, mirror=side < 0)
        self.under(boot='boot' not in self.flaps and not self.behind)
        self.bays(body)
        both(body, self.half).add(self.one)
        return (self.rolling(body) if wheels else body), out

    def card(self, d):
        """A door from within: lining, a panel of the seats' cloth, an arm rest, a winder, a pocket."""
        m, belt = Mesh(), self.tub[3]
        whole = d['g'].buffer(-34, join_style=2).intersection(box(-9999, self.low+75, 9999, belt-14))
        zr, _, zf, _ = whole.intersection(box(-9999, belt-300, 9999, belt-200)).bounds
        zb, _, zd, _ = whole.intersection(box(-9999, self.low+95, 9999, self.low+225)).bounds       # its foot, short of the wheel's arch

        def lay(g, mat, out, ao):
            for piece in polygons(g, 900.):
                q = np.array(Polygon(piece.exterior).simplify(9.).exterior.coords)[:-1]
                for t in earcut.triangulate_float64(q, np.array([len(q)], np.uint32)).reshape(-1, 3):
                    p = self.at(q[t][:, 0], q[t][:, 1], 'side', False, out)
                    put(m, mat, p if np.cross(p[1]-p[0], p[2]-p[0])[0] < 0 else p[::-1], ao)
        lay(whole, INSIDE, -48., .9)
        lay(whole.buffer(-55, join_style=2).intersection(box(-9999, belt-300, 9999, belt-70)), SEAT, -53., 1.)
        x = lambda z, y: float(self.at(z, y, 'side', False, -50.)[0, 0])
        y = belt-250
        a = x(zr+260, y)
        cube(m, INSIDE, a-66, y-24, zr+130, a+6, y+26, zr+420, 'r', 14)
        cube(m, CHROME, a-16, belt-128, zf-420, a+4, belt-104, zf-330, 'r')
        b = x(zf-300, y)
        bar(m, CHROME, [(b-14, y-20, zf-300), (b-20, y+70, zf-262)], 9, 4)
        cube(m, BLACK, b-52, y+58, zf-276, b-18, y+86, zf-248)
        lo = whole.bounds[1]
        c, za, zc = x((zb+zd)/2, lo+110), max(zb+60, zd-640), zd-110
        cube(m, INSIDE, c-40, lo+20, za, c+12, lo+150, zc, 'ru')
        put(m, HOLE, [(c-34, lo+138, za+6), (c+10, lo+138, za+6), (c+10, lo+138, zc-6), (c-34, lo+138, zc-6)][::-1], .4)
        return m

    def bays(self, m):
        """What open doors and lids show: sills, an engine, a boot."""
        if not hasattr(self, 'tub'):
            return
        z0, z1, y0, belt, w = self.tub
        tub(m, INSIDE, w, y0, z0, y0+80, z1, 'fb')
        last = min((d['z'][0] for d in self.doors.values()), default=z0)
        tub(m, INSIDE, w, y0, z0, belt, last, 'fd')
        put(m, INSIDE, [(-w, y0, z1), (-w, belt, z1), (w, belt, z1), (w, y0, z1)], .6)
        f = float(self.body.front(600))-170
        a, y = z1+90, float(self.body.top(f))-60
        if 'bonnet' in self.flaps:
            b = w*.92
            y0, ya, yf = self.low+40, float(self.body.lid(b, a))-6, float(self.body.lid(b, f))-6
            put(m, HOLE, [(-b, y0, a), (-b, y0, f), (b, y0, f), (b, y0, a)], .3)
            put(m, HOLE, [(b, y0, a), (b, ya+20, a), (-b, ya+20, a), (-b, y0, a)], .5)
            put(m, HOLE, [(-b, y0, f), (-b, yf, f), (b, yf, f), (b, y0, f)], .5)
            for s in (1, -1):
                put(m, PAINT, [(s*b, y0, f), (s*b, yf, f), (s*b, ya, a), (s*b, y0, a)][::s], .45)
            for s in (-1, 1):                                    # strut towers
                x0, x1 = sorted((s*b, s*(b-190)))
                cube(m, RUBBER, x0, self.low+40, self.axles[0][0]-150, x1, y-40, self.axles[0][0]+150, 'd')
            cube(m, GREY, -300, self.low+60, a+250, 260, y-90, a+620, 'd', 20)          # engine, its cover, air filter, battery
            cube(m, STEEL, -270, y-92, a+290, 230, y-50, a+470, 'd', 12)
            turned(m, [(0, 0), (120, 0), (120, 60), (0, 60)], 12, BLACK, (-60, y-120, a+600))
            cube(m, BLACK, b-320, y-260, f-330, b-60, y-70, f-130, 'd', 8)
            cube(m, HOLE, -b+40, self.low+60, f-90, b-40, y-60, f-20, 'd')
        if 'boot' in self.flaps:
            b = float(self.body.rear(700))+130
            y0, z1, x = self.low+190, min(z0, b+900) if z0 > b+500 else z0+300, w*.88
            tub(m, dye(52, 50, 54, .95), x, y0, b, belt-70, z1, '', .8)
            if self.fine:                                       # what every boot has: a blanket, a can of oil, a jack in its bag
                cube(m, dye(112, 26, 30, .95), -x+60, y0, b+70, -x+430, y0+90, b+400, 'd', 24)
                cube(m, dye(28, 46, 40, .95), -x+60, y0+34, b+68, -x+432, y0+56, b+402, 'd')
                cube(m, dye(150, 120, 30, .5), x-190, y0, b+90, x-90, y0+230, b+150, 'd', 10)
                cube(m, dye(30, 32, 36, .9), x-420, y0, b+330, x-80, y0+110, b+470, 'd', 20)


def blot(m, w, z0, z1, much=.66, spread=170.):
    inner = [(-w, z0), (w, z0), (w, z1), (-w, z1)]
    outer = [(-w-spread, z0-spread), (w+spread, z0-spread), (w+spread, z1+spread), (-w-spread, z1+spread)]
    m.poly([(x*MM, 3, z*MM) for x, z in inner[::-1]], 'carglass', 1., [(0, 4+much)]*4, (0, 1, 0))
    for i in range(4):
        j = (i+1) % 4
        q = [(*inner[i], much), (*inner[j], much), (*outer[j], 0), (*outer[i], 0)]
        m.poly([(x*MM, 3, z*MM) for x, z, _ in q], 'carglass', 1., [(0, 4+k) for *_, k in q], (0, 1, 0))


# ------------------------------------------------------------------------------------------------ far away
def far(c, least=60000.):
    """A few flat pieces for the end of the street, from a vehicle drawn with lod 2: its shells as boxes with cut corners,
    panes, bands and lamps laid on, wheels as discs."""
    h = Mesh()
    for shell, sheets in ((c.body, c.sheets[:3]), (c.cabin, c.sheets[3:])) if hasattr(c, 'sheets') else ():
        if shell is None:
            continue
        wall = sheets[0]
        (s1, t1), (s0, t0) = shell.tab
        us = np.array([shell.u0, shell.A-np.interp(.68, t0, s0), shell.A-np.interp(.34, t0, s0), shell.B+np.interp(.34, t1, s1), shell.B+np.interp(.68, t1, s1), shell.u1])
        top = shell.corner(us)[:, 1]
        low = np.array([wall.domain.intersection(box(np.clip(a, us[0]+2, us[-1]-2)-1, -99, np.clip(a, us[0]+2, us[-1]-2)+1, 9999)).bounds[1] for a in us])
        for i in range(5):
            p = shell.P(us[[i, i, i+1, i+1]], np.array([low[i], top[i], top[i+1], low[i+1]]))
            h.poly(p*MM, PAINT, np.clip(.58+p[:, 1]/1100, 0, 1))
        # the lid in strips across, from end to end
        p = shell.corner(us)
        zs = [(p[k, 2], p[k, 0]) for k in range(1, 5)]
        if shell is c.body and c.cabin is not None:
            for z in (float(c.cabin.rear(c.cabin.at))+60, float(c.cabin.front(c.cabin.at))-90):
                zs.append((z, float(np.interp(z, [q[0] for q in sorted(zs)], [q[1] for q in sorted(zs)]))))
        zs = [(p[0, 2], p[1, 0]*.9), *sorted(zs), (p[5, 2], p[4, 0]*.9)]
        if shell is c.cabin or c.cabin is None:
            zs = [zs[1], zs[2], zs[-3], zs[-2]]
        for (a, wa), (b, wb) in zip(zs[:-1], zs[1:]):
            if b-a > 20:
                put(h, PAINT, [(0, float(shell.lid(0, a)), a), (0, float(shell.lid(0, b)), b), (wb, float(shell.lid(wb, b)), b), (wa, float(shell.lid(wa, a)), a)])
        # what is laid on: panes joined over the pillars, bands, lamps
        kinds = {}
        for l in wall.layers[1:]:
            name, tex = l[1] if isinstance(l[1], tuple) else (l[1], None)
            if name != PAINT and l[1] not in (HOLE, RUBBER, GAP):
                kinds.setdefault((name, tex) if l[4] is None else (name, l[4]), []).append(l[0])
        for (name, tex), gs in kinds.items():
            g, pane = unary_union(gs), name == 'carglass'
            if pane:
                g = g.buffer(80, join_style=2).buffer(-80, join_style=2)
            for i in range(5):
                for q in polygons(g.intersection(wall.domain).intersection(box(us[i], -99, us[i+1], 9999)), 16000. if name == 'lens' else least*(1 if pane else 4)):
                    q = Polygon(q.exterior).simplify(170. if pane else 60.)
                    if q.is_empty or len(q.exterior.coords) > (12 if pane else 7):
                        q = q.minimum_rotated_rectangle
                    u = np.array(shapely_orient(q))
                    p, n = wall.frame(u[:, 0], u[:, 1])
                    uv = np.stack(tex(p, u), 1) if callable(tex) else np.tile(tex, (len(u), 1))
                    m = n.mean(0)/np.linalg.norm(n.mean(0))
                    for t in earcut.triangulate_float64(u, np.array([len(u)], np.uint32)).reshape(-1, 3):
                        w = u[t]
                        t = t if (w[1]-w[0])[0]*(w[2]-w[0])[1]-(w[1]-w[0])[1]*(w[2]-w[0])[0] < 0 else t[::-1]
                        h.poly((p[t]+m*16)*MM, name, 1., uv[t], m)
    m = both(Mesh(), h)
    big = lambda f: np.linalg.norm(sum(np.cross(f[0][i]-f[0][0], f[0][i+1]-f[0][0]) for i in range(1, len(f[0])-1)))/2/MM/MM > least
    for q in (c.one, both(Mesh(), c.half)):
        m.f += [f for f in q.f if big(f) or (f[4][:, 1] > 3.9).any()]
    for z, _ in c.axles if c.wide > 100 else ():
        for s in (1, -1):
            q = Mesh()
            disc(q, TYRE, c.wide+8, 0, 0, c.R, 8)
            disc(q, STEEL, c.wide+22, 0, 0, c.R*.6, 6)
            m.add(q, np.array([0, c.R-6, z])*MM, 0 if s > 0 else 180)
    return m


def shapely_orient(q):
    from shapely.geometry.polygon import orient
    return np.asarray(orient(q, -1.).exterior.coords)[:-1]
