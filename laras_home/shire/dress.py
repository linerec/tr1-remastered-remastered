"""What the country wears: fields and hedges, the road and its furniture, the brook and its bridge. sights.py has the woods,
the cliffs and the houses."""
from math import cos, pi, sin
from random import Random

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon

import boundaries
import paint
import plan
from meshes import S, Y
from parts import COPING, IRON, OAK, PARSLEY, PLAIN, STONE, WHITE, Kit, orient
from sights import Sights

LANE, MENDED, SOLID, RAGGED, TRACK, CHALK, BARLEY, PLOUGH, HAY, SHINGLE, SIGNS, OTHER, POOR = range(6600, 6613)
SOLID2, DOWN, GRASS, CORN, BARE, INNER = 6620, 1212, 3041, 6622, 6623, 6624

# ------------------------------------------------------------------------------------------------ fields
FIELDS = {
    # name: (what grows, rows east or north, outline)
    'long meadow': ('hay', 0, [(34, 92.5), (62, 91.6), (79.6, 93.2), (83.4, 97.4), (86.4, 102.6), (88.1, 110), (87.8, 121), (84.2, 135), (80, 143), (60, 141), (40, 143),
                               (27, 146), (24, 128), (27, 108)]),
    'mill lea': ('pasture', 0, [(-14, 104), (22, 102), (20, 128), (22, 147), (6, 150), (-12, 144), (-18, 124)]),
    'bridge field': ('barley', 1, [(30, 163), (52, 156), (70, 157.6), (75.6, 162), (67, 176.6), (54.6, 188.4), (42, 200.6), (33, 190), (27, 178)]),
    'cowleaze': ('pasture', 0, [(-14, 208), (4, 207), (30, 205), (35, 212), (25.6, 230), (22.8, 246), (13, 259), (0, 262), (-16, 256), (-19, 232)]),
    'flint field': ('plough', 1, [(-16, 264), (4, 268), (7.6, 276), (0, 292), (-8, 303), (-18, 300), (-22, 282)]),
    'coast hay': ('hay', 1, [(92, 176), (106, 178), (122, 177), (131.6, 178), (133, 196), (131, 214), (112, 222), (98, 210), (84, 196), (80, 186), (84, 178)]),
    'sands field': ('barley', 0, [(138, 178), (150, 177), (156.4, 178), (155, 192), (157, 208), (154, 224), (150, 236), (136, 238), (134.6, 216), (137, 196)]),
    'inner bend': ('barley', 0, [(44, 300), (66, 304), (84, 312), (98, 326), (104.6, 341), (101, 358), (90, 372), (74, 382), (62, 386), (58, 366), (50, 348), (44, 326)]),
    'combe': ('pasture', 0, [(8, 334), (26, 326), (39, 322), (46, 350), (54, 368), (56, 388), (40, 400), (24, 410), (8, 396), (2, 364)]),
    'light field': ('pasture', 0, [(116.6, 314), (130, 306), (141, 306), (141.4, 322), (133, 328.6), (117, 337.6)]),
    'point field': ('hay', 1, [(116, 349), (130, 341), (139.6, 337), (138, 352), (136.4, 374), (128, 390), (108, 392), (96, 388), (104, 376), (113, 362)]),
    'north dip': ('plough', 0, [(38, 440), (60, 443), (88, 446), (104, 452), (103, 463), (84, 462), (62, 459.4), (38, 457.6)]),
    'raven dip': ('hay', 0, [(-40, 446), (-14, 442), (8, 444), (15, 456), (14, 476), (-8, 482), (-40, 480)]),
}
FIELD = {k: Polygon(p) for k, (_, _, p) in FIELDS.items()}
GATES = {'long meadow': [(85.4, 100.8)], 'mill lea': [(22, 140)], 'bridge field': [(60, 183.4)], 'cowleaze': [(34, 211)], 'flint field': [(6, 272)],
         'coast hay': [(110, 177.8), (90, 203)], 'sands field': [(144, 177.4)], 'inner bend': [(74, 308), (68, 384)], 'combe': [(40, 330), (5, 380)],
         'light field': [(124, 333.4)], 'point field': [(120, 346.6)], 'north dip': [(60, 459.2)], 'raven dip': [(14.6, 466)]}


def smooth(pts, sigma=1.2, step=.8):
    """A closed outline as somebody with a billhook would round it."""
    from scipy.ndimage import gaussian_filter1d
    p = LineString(list(pts)+[pts[0]])
    q = np.array([p.interpolate(k*step).coords[0] for k in range(int(p.length/step))])
    return gaussian_filter1d(q, sigma*2/step, axis=0, mode='wrap')


class Country(Sights):
    FIELD = FIELD

    def __init__(self, land):
        self.land, self.kit = land, Kit(land)
        self.r = Random(1997)
        self.reflectors, self.lanterns = [], []                                  # for the headlamps, and what is lit at night: life.py

    # ---------------------------------------------------------------------------------------- before the ground is made
    def before(self):
        """What the ground itself must know: crops, bare places, where it is cut away."""
        land = self.land
        X, Z = plan.grid()
        cx, cz = X[:-1, :-1]+.25, Z[:-1, :-1]+.25
        pts = shapely.points(cx.ravel(), cz.ravel())
        land.tex = np.full(cx.shape, GRASS)
        land.turn = np.zeros(cx.shape, bool)
        land.crop = np.zeros(cx.shape, 'u1')
        for k, (what, turn, outline) in FIELDS.items():
            poly = FIELD[k] = Polygon(smooth(outline))
            inside = shapely.contains(poly, pts).reshape(cx.shape)
            if what != 'pasture':
                area = inside if what == 'hay' else shapely.contains(poly.buffer(-1.4), pts).reshape(cx.shape)
                land.tex[area] = dict(hay=HAY, barley=CORN).get(what, PLOUGH)
                land.turn[area] = bool(turn)
            land.crop[inside] = dict(hay=11, pasture=13, barley=10, plough=9)[what]
        # Thin dry turf on the tops, where nobody has ever ploughed.
        dry = plan.noise(cx/9, cz/9, 41)*900+plan.noise(cx/2.6, cz/2.6, 42)*500+land.h(cx, cz)
        land.tex[(dry > 5000) & (land.tex == GRASS) & (land.crop == 0)] = DOWN
        # At the bridge and under floors there is no turf.
        dc, rc = (plan.along(n, cx, cz)[0].reshape(cx.shape) for n in ('brook', 'a37'))
        land.cut = (rc < plan.ROAD+.55) & (dc < 2.3) & (abs(cz-plan.BRIDGE[1]) < 8)
        for x0, z0, x1, z1 in ((-26, 153, -20, 159), (-7, 314, -3, 320), (147, 320, 152, 329), (112, 475, 122, 481), (105, 477, 112, 479)):
            land.cut |= (cx > x0) & (cx < x1) & (cz > z0) & (cz < z1)
        land.tex[(land.f.wet[:-1, :-1] < .25) & (cz > 0)] = SHINGLE
        land.tex[(land.f.h[:-1, :-1] < -1750) & (cz > 120)] = SHINGLE
        dune = (cx > 170.4+1.5*plan.noise(cx/3.1, cz/3.1, 81)+1.0*plan.noise(cx/1.2, cz/1.2, 82)) & (cz > 155.4) & (cz < 244)
        rock = (cz > 196) & (cz < 210) | (cz > 239.6)
        land.tex[dune & ~rock] = 1188
        land.tex[dune & rock] = 1189

    # ---------------------------------------------------------------------------------------- the road
    def road(self):
        land, r = self.land, Random(37)
        c = plan.curve('a37', .5)
        n = len(c)
        d1 = np.gradient(c, axis=0)
        d2 = np.gradient(d1, axis=0)
        bend = (d1[:, 0]*d2[:, 1]-d1[:, 1]*d2[:, 0])/np.hypot(*d1.T)**3
        bend = np.convolve(bend, np.ones(25)/25, 'same')
        grows = float((n-1)//2-27)
        crest = [(16, 56), (144, 232), (340, 488)]                                # nobody overtakes in the tight bends or over the ridge (blocks of way)

        def pick(seed):
            q, memo, last = Random(seed), {}, [0]

            def f(k):
                if k not in memo:
                    if any(a <= k*4 < b for a, b in crest):
                        memo[k] = q.choice((SOLID, SOLID, SOLID2))
                    else:
                        a = q.choice((LANE, LANE, LANE, OTHER, OTHER, OTHER, OTHER, LANE, OTHER, MENDED, POOR, POOR))
                        memo[k] = LANE if a == last[0] and a in (MENDED, POOR) else a
                    last[0] = memo[k]
                return memo[k]
            return f
        for side in (-1, 1):
            o, u = ((0, plan.ROAD), (0, 1)) if side > 0 else ((-plan.ROAD, 0), (1, 0))
            land.ribbon('a37', *o, LANE, 4, 10, (.98, .98, .98), u, pick=pick(37+side), s1=grows)
            # The last rise: the road grows as wide as Kingsway, its line runs out along the edge and ends at the first kerb.
            land.ribbon('a37', *o, INNER, 4, 10, (.98, .98, .98), u, s0=grows)
            f, v = ((plan.ROAD, plan.ROAD+1), (0, 1)) if side > 0 else ((-plan.ROAD-1, -plan.ROAD), (1, 0))
            land.ribbon('a37', *f, BARE, 4, 10, (.98, .98, .98), v, s0=grows, wide='fill')
            f = sorted((side*(plan.ROAD-.161), side*(plan.ROAD-.229)))
            land.ribbon('a37', *f, LANE, 4, 14, (.98, .98, .98), (.8885, .9215) if side > 0 else (.9215, .8885), s0=grows, s1=(n-1)*.5-1.5, wide='edge', across=1)
            a, b = side*(plan.ROAD-.13), side*(plan.ROAD+.78)
            for s0, s1 in (((0, 4.5), (7.5, 16.5), (24, (n-1)*.5-5)) if side < 0 else ((0, 422), (440, (n-1)*.5-5))):       # none across the mouths of the turning place and the lay-by
                land.ribbon('a37', min(a, b), max(a, b), RAGGED, 1, 19, (.98, 1, .92), u, across=2, leaf=True, s0=s0, s1=s1, wide='edge')
        self.lanes()
        t = d1/np.hypot(*d1.T)[:, None]
        side = np.stack([t[:, 1], -t[:, 0]], 1)
        yaw = np.degrees(np.arctan2(*t.T))
        self.c, self.t, self.side, self.bend, self.yaw = c, t, side, bend, yaw
        box, h = self.kit.box, lambda p: float(land.h(*p))
        self.half = plan.road_half(np.arange(n), .5)
        for k in range(n-13, n-1, 2):                                             # Kingsmere's kerbs begin: laid flat first, then higher stone by stone
            for o in (-1, 1):
                p = (c[k]+c[k+1])/2+side[k]*o*(self.half[k]+.055)
                up = plan.KERB*float(plan.ease((p[1]-479)/8.5))
                g = h((c[k]+c[k+1])/2)
                box('road furniture', *p, .14, .99, g-60, g+up+4, WHITE, (.70, .69, .65), yaw[k], plain=True)
        for k in range(6, n-6, 8):                                                # cat's eyes, one to a gap in the middle line
            box('road furniture', *c[k], .11, .085, h(c[k])+6, h(c[k])+26, WHITE, (1.3, 1.3, 1.24), yaw[k], plain=True)
        for k in range(12, n-20, 9):                                              # white posts where the road turns away from one
            p = c[k]+side[k]*np.sign(bend[k])*(plan.ROAD+1.15)
            if abs(bend[k]) < 1/75 or self.busy(p, 1.6):
                continue
            box('road furniture', *p, .10, .06, h(p)-40, h(p)+400, WHITE, (1.42, 1.4, 1.34), yaw[k], plain=True)
            box('road furniture', *p, .104, .064, h(p)+285, h(p)+345, WHITE, (1.4, .10, .08), yaw[k], plain=True)
            self.reflectors.append((*p, h(p)+315))
        for ds in (-9, -8, 7, 8):                                                 # gullies at the foot of the bridge
            k = int(np.argmin(np.hypot(*(c-plan.BRIDGE).T)))+ds*2
            for o in (-1, 1):
                p = c[k]+side[k]*o*(plan.ROAD-.085)                                # an iron grate between the white line and the edge
                box('road furniture', *p, .14, .19, h(p)-20, h(p)+5, IRON, (.50, .50, .49), yaw[k], plain=True)
                along_ = np.array([-side[k][1], side[k][0]])
                for m in range(4):
                    box('road furniture', *(p+along_*(m-1.5)*.038), .10, .016, h(p)-20, h(p)+6, IRON, (.16, .16, .16), yaw[k], plain=True)

    def lanes(self):
        land = self.land
        for n, (w, what, _) in plan.LANES.items():
            if what == 'lane':
                land.ribbon(n, -w, 0, OTHER, 4, 9, (.97, .97, .95), (.86, .10), pick=lambda k: (OTHER, POOR, OTHER)[k*7 % 3], s0=1.5)
                land.ribbon(n, 0, w, OTHER, 4, 9, (.97, .97, .95), (.10, .86), pick=lambda k: (OTHER, OTHER, LANE, MENDED)[k*5 % 4], s0=1.5)
            elif what == 'track':
                land.ribbon(n, -w, w, TRACK, 2, 9, (.98, .97, .92), across=6, s0=1.5)
            else:
                land.ribbon(n, -w*.62, w*.62, 1103, 1, 8, (.92, .88, .78), across=2)
            if what != 'track':
                u0 = .25 if what == 'path' else 0
                for side in (-1, 1):
                    a, b = side*(w-(w*.45 if what == 'path' else .13)), side*(w+.55)
                    land.ribbon(n, min(a, b), max(a, b), RAGGED, 1, 18, (1, .98, .86), (u0, 1) if side > 0 else (1, u0), across=2, leaf=True, s0=1.5)

    def busy(self, p, r):
        """Is this place on a lane, in the water or in a yard?"""
        x, z = p
        if any(plan.along(n, x, z)[0][0] < w+r for n, (w, _, _) in plan.LANES.items()):
            return True
        q = Point(x, z)
        return plan.along('brook', x, z)[0][0] < 2.2+r or any(a.buffer(r).contains(q) for a, _ in plan.PADS.values()) or z < 101 and plan.TURN.convex_hull.buffer(r+.3).contains(q)

    # ---------------------------------------------------------------------------------------- the brook and its bridge
    def brook(self):
        land, kit = self.land, self.kit
        c = plan.curve('brook', .5)
        t = np.gradient(c, axis=0); t /= np.hypot(*t.T)[:, None]
        side = np.stack([t[:, 1], -t[:, 0]], 1)
        half = np.interp(c[:, 0], [-112, -20, 90, 150, 166], [1., 1.5, 2., 2.6, 4.5])+.5
        level = plan.bed(c[:, 0])
        keep = (c[:, 0] > plan.LAND[0]) & (level > plan.SEA+30)
        # The moving layers of the old river, laid along the bends: they follow the stream.
        by = {}
        for k in np.nonzero(keep[:-1] & keep[1:])[0]:
            m = (c[k]+c[k+1])/2
            r = land.owner_at(*(m+half[k]))
            r = land.owner_at(*m) if r is None else r
            if r is not None:
                by.setdefault(r, []).append(k)
        for tex, params, col in ((1183, (0., .10, 6e-05, 100.), (47, 76, 66)), (1184, (0., .13, 6e-05, 100.), (40, 66, 58)), (1185, (0., .05, 6e-05, 100.), (40, 42, 38))):
            for r, ks in by.items():
                P, U, tri = [], [], []
                for k in ks:
                    b = len(P)
                    for e in (0, 1):
                        for o in (-1, 0, 1):
                            q = c[k+e]+side[k+e]*o*half[k+e]
                            P.append((q[0]*S, Y-level[k+e], q[1]*S)); U.append((o*.5+.5, ((k % 4)+e)/4))
                    for a in (0, 1):
                        tri += [b+a, b+a+1, b+a+4, b+a, b+a+4, b+a+3]
                P, tri = np.array(P), np.array(tri).reshape(-1, 3)
                f = np.cross(P[tri[:, 1]]-P[tri[:, 0]], P[tri[:, 2]]-P[tri[:, 0]])[:, 1] < 0
                tri[f] = tri[f][:, ::-1]
                land.mesh(r).water(P, U, tri, tex, params, col)
        r = Random(150)                                                           # sedge and stones along it
        for k in range(0, len(c)-1, 2):
            for sg in (-1, 1):
                p = c[k]+side[k]*sg*(half[k]+r.uniform(-.1, .5))
                if not keep[k] or plan.along('a37', *p)[0][0] < 3.4 or land.owner_at(*p) is None:
                    continue
                if r.random() < .55:
                    self.tuft(p, r.uniform(.8, 1.35), (.70, .76, .60))
                if r.random() < .16:
                    kit.box('stones', *p, r.uniform(.2, .5), r.uniform(.2, .45), level[k]-120, level[k]+r.uniform(40, 130), 1209, (.95, .97, .95), r.uniform(0, 90), tile=1)
        for x, sg in ((-38, 1), (-30, -1), (-6, -1), (2, 1), (12, -1), (21, 1), (33, -1), (39, 1), (50, 1), (56, -1), (65, 1), (104, -1), (110, 1), (118, -1), (127, 1),
                      (141, -1), (146, 1)):
            k = int(np.argmin(abs(c[:, 0]-x)))
            p = c[k]+side[k]*sg*(half[k]+r.uniform(1.2, 2.2))
            if plan.along('a37', *p)[0][0] > 6 and plan.along('church', *p)[0][0] > 2.4 and not plan.MILL.buffer(1).contains(Point(*p)):
                kit.tree(*p, r.uniform(.72, 1.02), 3, r.choice(('ash', 'oak', 'ash')), 50)
        self.bridge()
        self.footbridge()

    def bridge(self):
        """Purbeck stone from 1790: one arch, a hump the road hardly notices, parapets to lean on."""
        land, kit, c, side = self.land, self.kit, self.c, self.side
        k0 = int(np.argmin(np.hypot(*(c-plan.BRIDGE).T)))
        ks = np.arange(k0-14, k0+15)
        s = (ks-k0)*.5
        mid = float(s[np.argmin(plan.along('brook', *c[ks].T)[0])])
        deck = land.h(*c[ks].T)
        spring, crown, span = float(plan.bed(plan.BRIDGE[0]))-60, float(land.h(*plan.BRIDGE))-150, 1.75
        fine = np.linspace(s[0], s[-1], 113)
        px, pz, dy, ox, oz = (np.interp(fine, s, a) for a in (c[ks, 0], c[ks, 1], deck, side[ks, 0], side[ks, 1]))
        rel = abs(fine-mid)/span
        arch = np.where(rel < 1, spring+(crown-spring)*np.sqrt(np.clip(1-rel**2.3, 0, 1)), -1e5)
        out = plan.ROAD+.46

        def at(k, o):
            return px[k]+ox[k]*o, pz[k]+oz[k]*o
        for sg in (-1, 1):
            Q, UV, OUT = [], [], []
            for k in range(len(fine)-1):
                for inner, o in ((0, out+.36), (1, out)):                       # the outer face down to the bed, the inner down to the road
                    a, b = at(k, sg*o), at(k+1, sg*o)
                    top = dy[k]+395, dy[k+1]+395
                    if inner:
                        low = dy[k]-30, dy[k+1]-30
                    elif (arch[k] < -9e4) != (arch[k+1] < -9e4):
                        low = spring, spring
                    else:
                        low = [max(arch[i], min(float(land.h(*q))-260, dy[i]-300)) for i, q in ((k, a), (k+1, b))]
                    rows = 1 if inner else 3
                    for j in range(rows):
                        y = [(tp+(lo-tp)*j/rows, tp+(lo-tp)*(j+1)/rows) for tp, lo in zip(top, low)]
                        v, u = min(1, (y[0][0]-y[0][1])/S), (k % 8)/8
                        Q.append([(a[0], y[0][0], a[1]), (b[0], y[1][0], b[1]), (b[0], y[1][1], b[1]), (a[0], y[0][1], a[1])])
                        UV.append(((u, 0), (u+.125, 0), (u+.125, v), (u, v)))
                        OUT.append((ox[k]*sg*(-1 if inner else 1), 0, oz[k]*sg*(-1 if inner else 1)))
            Q, UV = np.array(Q, float), np.array(UV, float)
            orient(Q, OUT, UV)
            kit.spread('bridge', Q, STONE, UV, 1., (.96, .93, .86))
            K = []                                                              # the coping, and the ring of the arch standing proud
            for k in range(0, len(fine)-1, 4):
                a = [(*at(i, sg*o), dy[i]+y) for i in (k, k+4) for o, y in ((out-.06, 395), (out-.06, 470), (out+.42, 470), (out+.42, 395))]
                a = [(x, y, z) for x, z, y in a]
                K += [[a[1], a[5], a[6], a[2]], [a[0], a[4], a[5], a[1]], [a[2], a[6], a[7], a[3]]]
            kit.spread('bridge', np.array(K, float), COPING, ((0, .1), (1, .1), (1, .5), (0, .5)), 1., (.98, .95, .88), both=True)
            R = []
            for k in np.nonzero(rel < 1)[0][:-1]:
                a, b = at(k, sg*(out+.40)), at(k+1, sg*(out+.40))
                R.append([(a[0], arch[k]+150, a[1]), (b[0], arch[k+1]+150, b[1]), (b[0], arch[k+1]-4, b[1]), (a[0], arch[k]-4, a[1])])
            kit.spread('bridge', np.array(R, float), COPING, ((0, .1), (.3, .1), (.3, .6), (0, .6)), 1., (1.02, .98, .9), both=True)
        V = []                                                                  # the barrel of the arch
        for k in np.nonzero(rel < 1.02)[0][:-1]:
            a = [(at(i, o)[0], max(arch[i], spring-40), at(i, o)[1]) for i in (k, k+1) for o in (-out-.36, out+.36)]
            V.append([a[0], a[1], a[3], a[2]])
        kit.spread('bridge', np.array(V, float), STONE, ((0, 0), (1, 0), (1, .2), (0, .2)), .62, (.8, .79, .74), both=True)
        for a, b in ((-out, -plan.ROAD+.06), (plan.ROAD-.06, out)):              # a flagged edge between the tar and the parapets
            m = int(np.argmin(np.hypot(*(plan.curve('a37', .5)-plan.BRIDGE).T)))*.5
            land.ribbon('a37', a, b, 6101, 1, 13, (.74, .72, .66), across=1, s0=m-7, s1=m+7)
        for k in range(0, len(fine)-1, 4):
            for sg in (-1, 1):
                o = sg*(out+.18)
                heights = dy[[k, k+4]]
                boundaries.span(land, at(k, o), at(k+4, o), .18, heights-30, heights+470)

    def footbridge(self):
        """Sleepers and a rail for the churchgoers."""
        land, kit = self.land, self.kit
        c = plan.curve('church', .25)
        k = int(np.argmin(plan.along('brook', *c.T)[0]))
        a, b, m = c[max(0, k-14)], c[min(len(c)-1, k+14)], c[k]
        y = max(float(land.h(*a))+40, float(land.h(*b))+40, float(plan.bed(m[0]))+260)
        d = (b-a)/np.hypot(*(b-a))
        n, yaw = np.array([d[1], -d[0]]), np.degrees(np.arctan2(*d))
        for j in range(20):
            kit.box('bridge', *(m+d*(j-9.5)*.34), 1.5, .30, y-45, y, OAK, (.72, .69, .64), yaw)
        for sg in (-1, 1):
            q = m+n*sg*.6
            for j in (-3.45, -1.15, 1.15):
                boundaries.span(land, q+d*j, q+d*(j+2.3), .05, [y-45]*2, [y+490]*2)
            kit.box('bridge', *q, .13, 6.9, y-150, y-45, OAK, (.55, .52, .48), yaw)
            for f in (-3, -1, 1, 3):
                p = q+d*f
                kit.box('bridge', *p, .12, .12, min(y-150, float(land.h(*p))-40) if abs(f) == 3 else y-100, y+470, OAK, (.7, .67, .62), yaw)
            kit.box('bridge', *q, .10, 6.9, y+430, y+490, OAK, (.76, .73, .67), yaw)
            kit.box('bridge', *q, .06, 6.9, y+230, y+275, OAK, (.76, .73, .67), yaw)
        for j in range(-4, 5):                                                   # the floor over the water
            for o in (-.5, 0, .5):
                p = m+d*j*.8+n*o
                land.floors[int(np.floor(p[0])), int(np.floor(p[1]))] = y

    def tuft(self, p, size, tint, tex=PARSLEY, what='verges'):
        r = np.random.default_rng(int(abs(p[0]*997+p[1]*61)*100) & 0x7fffffff)
        g, a = float(self.land.h(*p)), r.uniform(0, pi)
        for k in range(2):
            e = np.array([cos(a+k*pi/2), 0, sin(a+k*pi/2)])*400*size
            self.kit.cards(what, [(p[0]*S, g+270*size-20, p[1]*S)], [e], [(0, 280*size, 0)], tex, [(0, 1, 0)], np.array([tint])*r.uniform(.85, 1.1), .92,
                           sway=np.array([9000, 9000, 0, 0]))

    # ---------------------------------------------------------------------------------------- hedges, gates, fields
    def fields(self):
        kit = self.kit
        for i, (k, (what, turn, _)) in enumerate(FIELDS.items()):
            ring = np.array(FIELD[k].exterior.coords)
            gaps = [(x, z, 1.55) for x, z in GATES.get(k, ())]
            if k == 'mill lea':                       # the north opening used by strip::gate
                gaps.append((3.5, 103, 4.6))
            # A hedge that would cross a road, a lane or the brook opens there.
            for n, w, g in [(n, w+.7, 1.1) for n, (w, _, _) in plan.LANES.items()]+[('a37', plan.ROAD+1.1, 1.2), ('brook', 2.4, 1.)]:
                gaps += [(*ring[j], g) for j in np.nonzero(plan.along(n, *ring.T)[0] < w)[0]]
            gaps += [(*(self.c[int(q*2)]+self.side[int(q*2)]*o), 2.) for q, o in ((9.5, -5), (58, -5.4), (96, 5), (136, -5), (151.5, -5), (199, -5), (222, 5), (300, -5), (376, 5), (447, -6))]
            stone = k in ('light field', 'north dip', 'point field')
            if stone:                                                            # near the sea and on the ridge walls stand better than hedges
                kit.wall(ring, 500, .30, gaps=[(x, z, w*.9) for x, z, w in gaps], foot=60)
            else:
                kit.hedge(ring, 760 if what != 'pasture' else 700, .42, gaps, seed=i)
            for x, z in GATES.get(k, ()):
                j = int(np.argmin(np.hypot(*(ring-(x, z)).T)))
                q = ring[(j+2) % len(ring)]-ring[j-2]
                kit.gate(*ring[j], np.degrees(np.arctan2(-q[1], q[0])), 2.9, ajar=0 if i % 3 else 62)
            r = Random(k)                                                        # trees the hedgers left standing
            j = r.randrange(6, 16)
            while j < len(ring)-3 and not stone:
                x, z = ring[j]
                if min([np.hypot(x-a, z-b)-w for a, b, w in gaps] or [9.]) > 1.6 and plan.along('a37', x, z)[0][0] > 4.4:
                    kit.tree(x, z, r.uniform(.78, 1.12), 1, r.choice(('oak', 'ash', 'oak', 'thorn')), 54)
                j += r.randrange(16, 34)
            if what == 'barley':
                self.crop(k)

    def crop(self, k):
        """The standing barley: a sheet of ears at the height of a hip, its edges closed."""
        land, poly, turn, tall = self.land, FIELD[k].buffer(-1.6), FIELDS[k][1], 330
        X, Z = plan.grid()
        x0, z0, x1, z1 = poly.bounds
        i, j = np.meshgrid(np.arange(int((x0-plan.X0)*2), int((x1-plan.X0)*2)+1), np.arange(int((z0-plan.Z0)*2), int((z1-plan.Z0)*2)+1), indexing='ij')
        on = shapely.contains(poly, shapely.points(i.ravel()/2+plan.X0+.25, j.ravel()/2+plan.Z0+.25))
        cells = set(zip(i.ravel()[on].tolist(), j.ravel()[on].tolist()))
        by = {}
        for i, j in sorted(cells):
            by.setdefault(land.owner_at(X[i, 0]+.25, Z[0, j]+.25), []).append((i, j))
        for r, cc in by.items():
            if r is None:
                continue
            P, U, tri, Q = [], [], [], []
            for i, j in cc:
                b = len(P)
                for a, e in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    P.append((X[i+a, 0], land.f.h[i+a, j+e]+tall, Z[0, j+e]))
                    u, v = (i % 2+a)/2, (j % 2+e)/2
                    U.append((v, u) if turn else (u, v))
                tri += [b, b+2, b+1, b, b+3, b+2]
                for di, dj, a, e in ((1, 0, (1, 1), (1, 0)), (-1, 0, (0, 0), (0, 1)), (0, 1, (0, 1), (1, 1)), (0, -1, (1, 0), (0, 0))):
                    if (i+di, j+dj) not in cells:
                        (xa, za), (xe, ze) = (X[i+a[0], 0], Z[0, j+a[1]]), (X[i+e[0], 0], Z[0, j+e[1]])
                        ha, he = land.f.h[i+a[0], j+a[1]], land.f.h[i+e[0], j+e[1]]
                        Q.append([(xa, ha+tall, za), (xe, he+tall, ze), (xe, he-20, ze), (xa, ha-20, za)])
            P = np.array(P)
            P[:, 1] += 40*plan.noise(P[:, 0]/3, P[:, 2]/3, 61)
            tone = .92+.12*plan.noise(P[:, 0]/7, P[:, 2]/7, 62)
            m = land.mesh(r)
            m.tris(P*[S, -1, S]+[0, Y, 0], land.normal(P[:, 0], P[:, 2]), np.array(U), np.array(tri), BARLEY, np.array([.86, .84, .72])[None]*tone[:, None], sway=np.full(len(P), 5200.))      # the wind goes over it; in winter its picture is empty
            self.kit.tally('barley', len(tri)//3)
            if Q:
                Q = np.array(Q, float)
                p = Q.reshape(-1, 3)*[S, -1, S]+[0, Y, 0]
                e = Q[:, 1]-Q[:, 0]
                n = np.repeat(np.stack([e[:, 2], 0*e[:, 0]-.4, -e[:, 0]], 1), 4, 0)
                k = np.arange(len(p)).reshape(-1, 4)
                m.tris(p, n, np.tile([(0, 0), (.5, 0), (.5, .3), (0, .3)], (len(Q), 1)), np.concatenate([k[:, [0, 1, 2, 0, 2, 3]].ravel(), k[:, [2, 1, 0, 3, 2, 0]].ravel()]), BARLEY, np.array((.74, .70, .55)), 1., .8,
                       sway=np.tile([5200., 5200., 0, 0], len(Q)))
                self.kit.tally('barley', 4*len(Q))

    # ---------------------------------------------------------------------------------------- the roadside
    def roadside(self):
        """Hedge banks beside the A37 where there is something to hide or to frame; open verges where there is a view."""
        kit, c, side = self.kit, self.c, self.side
        r = Random(87)
        # Stretches with a hedge: (from, to, side: -1 left going north, 1 right).
        for i, (a, b, sg) in enumerate(((12, 66, 1), (27, 40, -1), (84, 140, 1),  (242, 262, 1), (300, 322, 1), (372, 396, -1), (446, 505, -1), (452, 505, 1))):
            k = np.arange(int(a*2), int(b*2)+1, 2)
            line = c[k]+side[k]*sg*(self.half[k][:, None]+2.35)
            gaps = [(*q, 1.4) for q in line if any(plan.along(n, *q)[0][0] < w+1.3 for n, (w, _, _) in plan.LANES.items())]
            gaps += [(*q, .9) for q in line if min(0 if p.contains(Point(*q)) else p.exterior.distance(Point(*q)) for p in FIELD.values()) < 1.6]
            gaps += [(*(c[int(q*2)]+side[int(q*2)]*o), 1.7) for q, o in ((9.5, -4), (58, -4), (96, 4), (136, -4), (151.5, -4), (222, 4), (454, 4))]
            if len(gaps) < len(line)-5:
                kit.hedge(line, 720, .40, gaps, seed=40+i)
        for k in range(4, len(c)-4, 2):
            for sg in (-1, 1):
                p = c[k]+side[k]*sg*(self.half[k]+r.uniform(1.0, 2.0))
                if not self.busy(p, .35) and r.random() < .62 and not (sg > 0 and 418 < k/2 < 444):
                    self.tuft(p, r.uniform(.5, .95), (.74, .76, .62))
        # Trees that belong to the road: oaks set back, none where a bend has its view.
        for a, sg, o, kind, size in ((27.5, -1, 7.4, 'oak', 1.15), (33, -1, 5.6, 'oak', .95), (52, -1, 5.4, 'ash', 1.05), (101, 1, 6.2, 'oak', 1.2), (116, -1, 5.4, 'ash', 1.),
                                     (133, 1, 5.8, 'oak', 1.1), 
                                     (262, -1, 6, 'oak', 1.), (292, -1, 6.6, 'ash', 1.1), (350, -1, 5.8, 'thorn', 1.1), (362, 1, 5.4, 'thorn', 1.2), (386, -1, 6, 'thorn', 1.1),
                                     (404, -1, 7, 'thorn', 1.2), (457, 1, 6.2, 'ash', 1.), (465, -1, 6.6, 'oak', 1.05), (487, -1, 7.4, 'oak', 1.1), (491, 1, 6.8, 'ash', 1.05)):
            k = int(a*2)
            p = c[k]+side[k]*sg*(o+self.half[k]-plan.ROAD)
            if not self.busy(p, .6):
                kit.tree(*p, size, 2, kind, 72)

    def signs(self):
        """What stands on posts. The plates are one picture (paint.py)."""
        kit, land, c, side = self.kit, self.land, self.c, self.side
        W = plan.ROAD

        def plate(p, yaw, w, h, y, name, flip=False):
            """Read by whoever comes along with this yaw; its back is grey."""
            u0, v0, u1, v1 = (q/512 for q in paint.PLATES[name])
            u0, u1 = (u1, u0) if flip else (u0, u1)
            a = np.radians(yaw)
            r, d = np.array([cos(a), -sin(a)])*w/2, np.array([sin(a), cos(a)])*.035
            g = float(land.h(*p))
            q = [(p[0]-r[0], g+y+h, p[1]-r[1]), (p[0]+r[0], g+y+h, p[1]+r[1]), (p[0]+r[0], g+y, p[1]+r[1]), (p[0]-r[0], g+y, p[1]-r[1])]
            kit.quads('signs', [q], SIGNS, (1.02, 1.02, 1.), ((u0, v0), (u1, v0), (u1, v1), (u0, v1)))
            kit.quads('signs', [[(e[0]+d[0], e[1], e[2]+d[1]) for e in (q[1], q[0], q[3], q[2])]], WHITE, (.45, .46, .46), PLAIN)
            return np.array(p)+d*1.6, r*.7

        def cut(q, name, flip=False, tint=(1.02, 1.02, 1.)):
            """A plate or a word that is cut out of its picture: corners from the upper left round, seen from both sides."""
            u0, v0, u1, v1 = (e/512 for e in paint.ROUND[name])
            u0, u1 = (u1, u0) if flip else (u0, u1)
            q = np.array(q, float)*[S, -1, S]+[0, Y, 0]
            n = np.cross(q[1]-q[0], q[3]-q[0])
            n = n if n[1] < 1e-3*np.abs(n).max() and abs(n[1]) < abs(n).max()*.5 else np.array([0., -1., 0.])
            at = q[:, [0, 2]].mean(0)/S
            land.mesh(land.owner_at(*at)).tris(q, np.tile(n, (4, 1)), np.array([(u0, v0), (u1, v0), (u1, v1), (u0, v1)]), np.array([0, 1, 2, 0, 2, 3, 2, 1, 0, 3, 2, 0]), 6625, np.array(tint), sway=np.zeros(4))

        def disc(p, yaw, w, y, name, back=None):
            """One of them on a post, read along yaw; back: what its other side says."""
            _, v0, _, v1 = paint.ROUND[name]
            u = paint.ROUND[name]
            a, g = np.radians(yaw), float(land.h(*p))
            h = w*S*(v1-v0)/(u[2]-u[0])
            if not back:
                r = np.array([cos(a), -sin(a)])*w/2
                kit.quads('signs', [[(p[0]+r[0], g+y+h, p[1]+r[1]), (p[0]-r[0], g+y+h, p[1]-r[1]), (p[0]-r[0], g+y, p[1]-r[1]), (p[0]+r[0], g+y, p[1]+r[1])]], WHITE, (.45, .46, .46), PLAIN)
            for name_, sg in ((name, 1), (back, -1)):
                if name_:
                    r, f = np.array([cos(a), -sin(a)])*w/2*sg, np.array([sin(a), cos(a)])*-.03*sg
                    cut([(p[0]-r[0]+f[0], g+y+h, p[1]-r[1]+f[1]), (p[0]+r[0]+f[0], g+y+h, p[1]+r[1]+f[1]), (p[0]+r[0]+f[0], g+y, p[1]+r[1]+f[1]), (p[0]-r[0]+f[0], g+y, p[1]-r[1]+f[1])], name_)
            return h

        def post(p, y, r=26, tint=(.62, .63, .63)):
            g = float(land.h(*p))
            kit.tube('signs', [(p[0], g-60, p[1]), (p[0], g+y, p[1])], [r, r], WHITE, tint, 6, cap=True, plain=True)

        def finger(p, arms):
            post(p, 1010, 42, (1.3, 1.3, 1.24))
            g = float(land.h(*p))
            kit.box('signs', *p, .13, .13, g+1010, g+1060, WHITE, (.12, .12, .12), plain=True)
            for j, (name, yaw) in enumerate(arms):
                e = np.array([sin(np.radians(yaw)), cos(np.radians(yaw))])
                n = np.array([e[1], -e[0]])*.02
                u0, v0, u1, v1 = (q/512 for q in paint.PLATES[name])
                y = g+860-j*112
                for sg in (1, -1):                                               # both sides say the same
                    l, m = np.array(p)+e*(.62-.56*sg)+n*sg, np.array(p)+e*(.62+.56*sg)+n*sg
                    q = np.array([[(l[0], y+100, l[1]), (m[0], y+100, m[1]), (m[0], y, m[1]), (l[0], y, l[1])]])
                    p3 = q[0]*[S, -1, S]
                    f = np.cross(p3[2]-p3[0], p3[1]-p3[0])
                    if (f[0]*n[0]+f[2]*n[1])*sg < 0:
                        q = q[:, [1, 0, 3, 2]]
                    kit.quads('signs', q, SIGNS, (1, 1, 1), ((u0, v0), (u1, v0), (u1, v1), (u0, v1)))

        def at(s, o):
            return c[int(s*2)]+side[int(s*2)]*(o+np.sign(o)*(self.half[int(s*2)]-W))

        def way(s):
            return float(self.yaw[int(s*2)])
        finger(at(25.4, -W-1.5), (('kingsmere', way(27)), ('church', 92)))
        finger(at(96, W+1.7), (('kingsmere', way(92)), ('sands', 70), ('church', way(80)+180)))
        finger(at(151.5, -W-1.6), (('farm', 225), ('mill', 232)))
        finger(at(199, -W-1.7), (('fold', 318), ('kingsmere', way(204))))
        finger(at(323, W+1.8), (('light', 92), ('kingsmere', way(330))))
        finger(at(474.5, W+2.6), (('post', 84), ('kingsmere', 0)))
        for s, o, name, w, h, y, turn in ((58, -W-1.4, 'a37', 1.5, 700, 420, 0), (497.5, -W-1.25, 'town', 1.7, 770, 400, 0), 
                                          (414, W+1.2, 'park', .6, 600, 520, 0), (446, W+1.2, 'park', .6, 600, 520, 180)):
            p, r = plate(at(s, o), way(s)+turn, w, h, y, name)
            for q in ((p-r, p+r) if w > 1 else (p,)):
                post(q, y+h*.9)
                if name == 'town':                                                # the parish pays for two lamps: nobody shall say he had not seen it
                    self.lantern(q[0], float(land.h(*q))+y+h+20, q[1], way(s)+turn+180)
                    post(q, y+h+260)
        S_ = lambda z: float(np.argmin(abs(c[:, 1]-z)))*.5
        # The three long bends that want forty: a triangle and its plate, SLOW on the tar, chevrons all along the outside.
        # And the ridge, where one does not see over the top.
        for z, sg, turn, what in ((101, -1, 0, 'bend'), (137, 1, 180, 'bend'), (196, -1, 0, 'bend'), (297, 1, 180, 'bend'), (291, -1, 0, 'bend'), (395, 1, 180, 'bend'), (152.5, -1, 0, 'bend'),
                                  (391, -1, 0, 'summit'), (449, 1, 180, 'summit')):
            s = S_(z)
            p, yaw = at(s, sg*(W+1.3)), way(s)+turn
            if what == 'bend':
                q, _ = plate(p, yaw, .72, 640, 560, 'bend')
                disc(p, yaw, .52, 240, 'most')
                post(q, 1150)
            else:
                y = disc(p, yaw, 1.05, 760, 'summit')
                disc(p, yaw, .52, 235, 'most')
                post(np.array(p)+np.array([sin(np.radians(yaw)), cos(np.radians(yaw))])*.045, 760+y*.9)
            s -= 3.5*(1 if turn == 0 else -1)                                       # the word lies just before the board
            o = -1.03 if turn == 0 else 1.03
            i, j = int(s*2), int(s*2)+(5 if turn == 0 else -5)
            near, far, m, n = c[i]+side[i]*o, c[j]+side[j]*o, side[i]*.70*(1 if turn == 0 else -1), side[j]*.70*(1 if turn == 0 else -1)
            cut([(e[0], float(land.h(*e))+14, e[1]) for e in (far-n, far+n, near+m, near-m)], 'slow')
        for z0, z1, sg in ((107, 130, 1), (208, 284, -1), (302, 384, 1), (452, 466, -1)):
            for k, s in enumerate(np.arange(S_(z0), S_(z1), 4.5)):
                north = k % 2 == 0
                p = at(s, sg*(W+1.45))
                if self.busy(p, 1.) or min(plan.along(n, *p)[0][0] for n in plan.LANES) < 3:
                    continue
                q, _ = plate(p, way(s)+(0 if north else 180)-sg*(34 if north else -34), 1.5, 300, 330, 'chevron', flip=(sg > 0) == north)
                post(q, 600, 24)
        # Where the footways begin the verge has grown over their first stones.
        r = np.random.default_rng(488)
        for sg in (-1, 1):
            for o in np.arange(.25, 3.1, .34):
                q = np.array([c[-1, 0]+sg*(self.half[-1]+o), 487.62+r.uniform(-.18, .12)])
                self.tuft(q, r.uniform(.40, .72), (.74, .76, .62))
        # The town's limit begins where its kerbs do.
        s = S_(484.5)
        for sg in (-1, 1):
            p = at(s, sg*(W+.75))
            disc(p, way(s), .42, 900, 'thirty', 'free')
            post(p, 1310, 24)
        for p, yaw, w, h, y, name in (((163.4, 170.9), 60, 1.3, 330, 520, 'beach'), ((92.9, 80.6), 180, 1.25, 330, 470, 'manor'), ((92.9, 80.6), 180, 1.05, 230, 225, 'butler'),
                                      ((91.6, 156.6), 330, .95, 250, 360, 'eggs'), ((145.25, 311), 60, 1., 260, 420, 'cliff'), ((143.2, 346), 70, 1., 260, 420, 'cliff'),
                                      ((148.65, 424), 80, 1., 260, 420, 'cliff'), ((150.5, 268), 60, 1., 260, 420, 'cliff')):
            q, _ = plate(p, yaw, w, h, y, name)
            post(q, y+h*.9, 24)

    def turning(self):
        """Where the bus turns: worn tar round a green island, hedge behind it."""
        land, kit = self.land, self.kit
        P, tri = [], []
        a, b, c, d = plan.TURN.bounds
        for x in range(int(a)-1, int(c)+1):
            for z in range(int(b)-1, int(d)+1):
                cell = plan.TURN.buffer(.06).intersection(shapely.box(x, z, x+1, z+1))
                for t in shapely.constrained_delaunay_triangles(cell).geoms if not cell.is_empty else ():
                    q = np.array(t.exterior.coords)[:3]
                    if t.area > 1e-5:
                        P.append((q, x, z))
        by = {}
        for q, x, z in P:
            by.setdefault(land.owner_at(x+.5, z+.5), []).append((q, x, z))
        for r, part in by.items():
            p = np.concatenate([q for q, _, _ in part])
            u = np.concatenate([np.stack([.16+.62*(q[:, 0]-x if x % 2 else x+1-q[:, 0]), (z % 4+q[:, 1]-z)/4], 1) for q, x, z in part])
            tri = np.arange(len(p)).reshape(-1, 3)
            w = land.points(p[:, 0], p[:, 1], 7)
            f = np.cross(w[tri[:, 1]]-w[tri[:, 0]], w[tri[:, 2]]-w[tri[:, 0]])[:, 1] < 0
            tri[f] = tri[f][:, ::-1]
            land.mesh(r).tris(w, land.normal(p[:, 0], p[:, 1]), u, tri, OTHER, np.array((.95, .95, .93)))
            kit.tally('turning place', len(tri))
        edge = [np.array(g.coords) for g in (plan.TURN.exterior, *plan.TURN.interiors)]
        for ring in edge:                                                        # its frayed edge, but for where it meets the road
            line = LineString(ring)
            n = int(line.length/.5)
            c = np.array([line.interpolate(k*line.length/n).coords[0] for k in range(n+1)])
            t = np.gradient(c, axis=0); t[0] = t[-1] = c[1]-c[-2]
            t /= np.hypot(*t.T)[:, None]
            out = np.stack([t[:, 1], -t[:, 0]], 1)
            if plan.TURN.contains(Point(*(c[n//2]+out[n//2]*.2))):
                out = -out
            far = plan.along('a37', *c.T)[0] > plan.ROAD+.35
            for k in range(n):
                if not (far[k] and far[k+1]):
                    continue
                q = np.array([c[k]-out[k]*.13, c[k+1]-out[k+1]*.13, c[k+1]+out[k+1]*.72, c[k]+out[k]*.72])
                w = land.points(q[:, 0], q[:, 1], 14)
                tri = np.array([[0, 1, 2], [0, 2, 3]])
                if np.cross(w[1]-w[0], w[2]-w[0])[1] < 0:
                    tri = tri[:, ::-1]
                land.mesh(land.owner_at(*q.mean(0))).tris(w, land.normal(q[:, 0], q[:, 1]), np.array([(0, k % 4/4), (0, (k % 4+1)/4), (1, (k % 4+1)/4), (1, k % 4/4)]), tri, RAGGED, np.array((.98, 1, .92)), sway=np.zeros(4))
        kit.hedge([(82.6, 78.9), (80.2, 80.6), (79.4, 84.6), (79.3, 88.2), (79.6, 91.6), (80.4, 93.3)], 740, .42, [(79.35, 89.3, 1.3)], seed=77)
        land.pave.append(plan.TURN)
        land.tar.append(plan.TURN)

    def layby(self):
        """A bay on the ridge: tar, a low wall, two benches that look at Kingsmere."""
        land, kit, c, side = self.land, self.kit, self.c, self.side
        a, b = 422, 440
        k = np.arange(a*2, b*2+1)
        u = np.linspace(0, 1, len(k))
        w = plan.ROAD+2.7*np.minimum(1, np.minimum(u/.25, (1-u)/.25))
        near, far = c[k]+side[k]*(plan.ROAD-.02), c[k]+side[k]*w[:, None]
        Q, UV = [], []
        for i in range(len(k)-1):
            for j in range(4):
                f = [(e, q) for e, q in ((i, j/4), (i+1, j/4), (i+1, (j+1)/4), (i, (j+1)/4))]
                p = [near[e]+(far[e]-near[e])*q for e, q in f]
                Q.append([(x, float(land.h(x, z))+11, z) for x, z in p])
                UV.append([(.12+.70*q*(w[e]-plan.ROAD)/2.7, (i % 8+e-i)/8) for e, q in f])
        Q, UV = np.array(Q), np.array(UV)
        orient(Q, np.tile((0, 1, 0), (len(Q), 1)), UV)
        kit.spread('lay-by', Q, OTHER, UV, 1., (.96, .96, .94))
        kit.wall(c[k][5:-5:2]+side[k][5:-5:2]*(w[5:-5:2, None]+.55), 330, .34, what='lay-by')
        for s, o in ((427, 6.2), (434, 6.2)):
            i = int(s*2)
            p, yaw = c[i]+side[i]*o, float(np.degrees(np.arctan2(*side[i])))
            g = float(land.h(*p))
            f, n = side[i], np.array([side[i][1], -side[i][0]])
            kit.box('lay-by', *p, 1.5, .36, g+165, g+190, OAK, (.72, .66, .58), yaw)
            kit.box('lay-by', *(p-f*.17), 1.5, .05, g+230, g+400, OAK, (.72, .66, .58), yaw)
            for e in (-.6, .6):
                kit.box('lay-by', *(p+n*e), .08, .34, g-40, g+165, IRON, (.3, .32, .32), yaw, plain=True)
        land.pave.append(Polygon([tuple(q) for q in near]+[tuple(q) for q in far[::-1]]))
        land.tar.append(land.pave[-1])

    def marram(self):
        """Dune grass where the turf gives way to the sand."""
        tex, r = self.land.tex, Random(171)
        for j in range(int((153-plan.Z0)*2), int((247-plan.Z0)*2)):
            row = np.nonzero(np.isin(tex[int((164-plan.X0)*2):int((174-plan.X0)*2), j], (1188, 1189)))[0]
            if len(row):
                x, z = 164+row[0]/2, plan.Z0+j/2+.25
                for _ in range(2):
                    p = x+r.uniform(-.5, .45), z+r.uniform(-.25, .25)
                    if plan.along('slip', *p)[0][0] > 1.3:
                        self.tuft(p, r.uniform(.62, 1.05), (.82, .82, .68))

    def finish(self):
        for k, v in sorted(self.kit.count.items()):
            print(f'      {k:16s} {v:7d} triangles')


def before(land):
    land.country = Country(land)
    land.country.before()


def dress(land):
    c = land.country
    for part in (c.road, c.turning, c.brook, c.fields, c.roadside, c.layby, c.signs, c.woods, c.cliffs, c.hare, c.houses, c.manor, c.coach_house, c.lamps, c.seams, c.rim, c.marram, c.finish):
        part()
