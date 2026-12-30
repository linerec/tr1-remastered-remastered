"""Things that stand in the country: tubes, boxes, leaves, hedges, trees. Heights in units over y 2560, places in blocks."""
from math import cos, pi, sin, tau
from random import Random

import numpy as np

import boundaries
import plan
from meshes import S, Y

OAK, STONE, COPING, BRICK, IRON, TILE, SLATE, WHITE = 25, 1210, 3034, 6102, 592, 1153, 1203, 1200
BARK, CROWN, HAWTHORN, GORSE, PARSLEY = 6616, 6613, 6614, 6615, 6617
THICKET, APPLE = 6619, 6621
TREE_STATIC = 9
PLAIN = ((106/255, 142/255),)*4                                        # one point of picture 1200: a plain colour


def orient(q, out, uv=None, ao=None):
    """Turn faces (n, 4, 3: blocks, units up, blocks) so that they show towards `out` (n, 3; y up)."""
    p = np.stack([q[..., 0]*S, -q[..., 1], q[..., 2]*S], -1)
    n = np.cross(p[:, 2]-p[:, 0], p[:, 1]-p[:, 0])
    flat = np.linalg.norm(n, axis=1) < 1e-6
    n[flat] = np.cross(p[flat, 3]-p[flat, 0], p[flat, 2]-p[flat, 0])
    away = (n*np.asarray(out, float)*[1, -1, 1]).sum(1) < 0
    for a in (q, uv, ao):
        if a is not None:
            a[away] = a[away][:, [1, 0, 3, 2]]


class Kit:
    def __init__(self, land):
        self.land = land
        self.count = {}

    # ------------------------------------------------------------------------ where a thing goes
    def room(self, lo, hi):
        """The room that can hold a box (blocks): its high side may lean out of the room by one block only."""
        land = self.land
        for x, z in ((hi[0]-.01, hi[1]-.01), (hi[0]-1, hi[1]-1), (lo[0], hi[1]-.01), (hi[0]-.01, lo[1]), ((lo[0]+hi[0])/2, (lo[1]+hi[1])/2)):
            r = land.owner_at(x, z)
            if r is not None:
                q = land.level.rooms[r]
                if hi[0]*S-q.x <= 32766 and hi[1]*S-q.z <= 32766 and lo[0]*S-q.x >= -32767 and lo[1]*S-q.z >= -32767:
                    return land.mesh(r)
        raise ValueError(f'nobody owns {lo} {hi}')

    def tally(self, what, n):
        self.count[what] = self.count.get(what, 0)+n

    def quads(self, what, q, tex, tint=(1, 1, 1), uv=((0, 0), (1, 0), (1, 1), (0, 1)), both=False, sun=1., ao=1., room=None):
        """q (n, 4, 3) in blocks, units up, blocks; corners turn right as one looks at the visible side."""
        q = np.asarray(q, float).reshape(-1, 4, 3)
        if not len(q):
            return
        p = np.stack([q[..., 0]*S, Y-q[..., 1], q[..., 2]*S], -1)
        b = room or self.room((q[..., 0].min(), q[..., 2].min()), (q[..., 0].max(), q[..., 2].max()))
        b.quads(p, tex, tint, uv, sun, ao, both)
        self.tally(what, len(q)*2*(1+both))

    def box(self, what, x, z, w, d, lo, hi, tex, tint=(1, 1, 1), yaw=0., plain=False, tile=None, top=None, room=None):
        """A box w by d blocks between two heights, turned by yaw (degrees, 0 looks north)."""
        a, b = cos(np.radians(yaw)), sin(np.radians(yaw))

        def p(u, v, y):
            return (x+u*a+v*b, y, z-u*b+v*a)
        w, d = w/2, d/2
        c = [(-w, -d), (w, -d), (w, d), (-w, d)]
        q, uv = [], []
        tile = tile or max(1., 2*w, 2*d, abs(hi-lo)/S)
        for (u, v), (s, t) in zip(c, c[1:]+c[:1]):
            q.append([p(u, v, hi), p(s, t, hi), p(s, t, lo), p(u, v, lo)])
            l = np.hypot(s-u, t-v)
            k = (min(1, l/tile), min(1, (hi-lo)/S/tile))
            uv.append(((0, 0), (k[0], 0), k, (0, k[1])))
        self.quads(what, q, tex, tint, PLAIN if plain else np.array(uv), room=room)
        u, v = min(1, 2*w/tile), min(1, 2*d/tile)
        self.quads(what, [[p(-w, d, hi), p(w, d, hi), p(w, -d, hi), p(-w, -d, hi)]], top or tex, tint, PLAIN if plain else ((0, 0), (u, 0), (u, v), (0, v)), room=room)

    def tube(self, what, pts, radii, tex, tint=(1, 1, 1), sides=6, wrap=1., cap=False, plain=False, room=None):
        """A round bar through points (x, height, z) with a radius in units at each."""
        pts, radii = np.asarray(pts, float), np.asarray(radii, float)
        w = pts*[S, 1, S]
        d = np.gradient(w, axis=0)
        d /= np.maximum(np.linalg.norm(d, axis=1), 1e-9)[:, None]
        ref = np.where(abs(d[:, 1:2]) > .9, [[1., 0, 0]], [[0, 1., 0]])
        s = np.cross(d, ref); s /= np.linalg.norm(s, axis=1)[:, None]
        t = np.cross(s, d)
        ang = np.linspace(0, tau, sides+1)
        n = s[:, None]*np.cos(ang)[None, :, None]+t[:, None]*np.sin(ang)[None, :, None]
        p = w[:, None]+n*radii[:, None, None]
        l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(w, axis=0), axis=1))]/S
        P, N, U, tri = [], [], [], []
        for k in range(len(pts)-1):
            base = len(P)
            length = l[k+1]-l[k]
            width = pi*(radii[k]+radii[k+1])/S
            scale = max(1./wrap, width, length)
            for i, v in ((k, 0.), (k+1, length/scale)):
                for a in range(sides+1):
                    P.append(p[i, a]); N.append(n[i, a]); U.append((a/sides*width/scale, v))
            for a in range(sides):
                e = base+a
                tri += [e, e+1, e+sides+2, e, e+sides+2, e+sides+1]
        for end in ((0, -1) if cap == 'both' else (-1,) if cap else ()):
            base = len(P)
            r = min(.5, radii[end]*wrap/S)
            for a in range(sides):
                P.append(p[end, a]); N.append(d[end] if end else -d[end])
                U.append((.5+r*cos(ang[a]), .5+r*sin(ang[a])))
            for a in range(1, sides-1):
                tri += [base, base+a, base+a+1]
        P, N, U = np.array(P), np.array(N), np.array(U)
        if plain:
            U[:] = PLAIN[0]
        P[:, 1], N[:, 1] = Y-P[:, 1], -N[:, 1]
        tri = np.array(tri).reshape(-1, 3)
        c = np.cross(P[tri[:, 1]]-P[tri[:, 0]], P[tri[:, 2]]-P[tri[:, 0]])
        out = (c*N[tri].mean(1)).sum(1) > 0
        tri[out] = tri[out][:, ::-1]
        b = room or self.room(P[:, [0, 2]].min(0)/S, P[:, [0, 2]].max(0)/S)
        b.tris(P, N, U, tri, tex, np.array(tint))
        self.tally(what, len(tri))

    # ------------------------------------------------------------------------ leaves
    def cards(self, what, c, right, up, tex, normal, tint, ao, sway=0, room=None, uv=(0, 0, 1, 1)):
        """Pictures with holes, seen from both sides: centres (n, 3) in units, half axes (n, 3), normals of light (n, 3), y up."""
        c, right, up = (np.asarray(a, float) for a in (c, right, up))
        n = len(c)
        if not n:
            return
        p = np.stack([c-right+up, c+right+up, c+right-up, c-right-up], 1).reshape(-1, 3)
        m = np.repeat(np.asarray(normal, float), 4, 0) if len(normal) == n else np.asarray(normal, float)
        p[:, 1], m = Y-p[:, 1], m*[1, -1, 1]
        u0, v0, u1, v1 = uv
        t = np.tile([(u0, v0), (u1, v0), (u1, v1), (u0, v1)], (n, 1))
        k = np.arange(4*n).reshape(-1, 4)
        tri = np.concatenate([k[:, [0, 1, 2, 0, 2, 3]].ravel(), k[:, [2, 1, 0, 3, 2, 0]].ravel()])
        b = room or self.room(p[:, [0, 2]].min(0)/S, p[:, [0, 2]].max(0)/S)
        tint = np.asarray(tint, float)
        tint = np.repeat(tint, 4, 0) if tint.ndim == 2 and len(tint) == n else tint
        w = np.zeros(4*n) if np.isscalar(sway) and not sway else np.broadcast_to(np.asarray(sway, float), 4*n)
        b.tris(p, m, t, tri, tex, tint, 1., np.repeat(ao, 4) if np.ndim(ao) and len(ao) == n else ao, sway=w)
        self.tally(what, 4*n)

    def tree(self, x, z, size=1., seed=0, kind='oak', boughs=56, solid=True, what='trees'):
        """An oak, a beech, an ash or a wind-bent thorn: a trunk with limbs and a crown of boughs."""
        r = Random(f'{x:.2f} {z:.2f} {seed}')
        g = float(self.land.h(x, z))
        tall = {'oak': 3300, 'beech': 4100, 'ash': 3700, 'thorn': 1700, 'poplar': 5200, 'apple': 1500}[kind]*size
        wide = {'oak': 1750, 'beech': 1600, 'ash': 1250, 'thorn': 900, 'poplar': 520, 'apple': 850}[kind]*size
        foot = {'oak': .30, 'beech': .28, 'ash': .36, 'thorn': .34, 'poplar': .10, 'apple': .42}[kind]*tall
        tint = {'oak': (.86, .82, .70), 'beech': (.80, .82, .64), 'ash': (.94, .90, .76), 'thorn': (.78, .76, .66), 'poplar': (.88, .85, .70), 'apple': (.90, .90, .74)}[kind]
        shade = np.array(tint)*r.uniform(.86, 1.1)*[r.uniform(.94, 1.08), 1, r.uniform(.9, 1.05)]
        lean = {'thorn': .55}.get(kind, r.uniform(0, .08))                                     # the wind comes in from the sea
        cx, cz = x-lean*tall/S*.75, z+lean*tall/S*.2
        mid = g+foot+(tall-foot)*.5
        half = (tall-foot)*.5
        reach = wide*2./S
        room = self.room((min(x, cx)-reach, min(z, cz)-reach), (max(x, cx)+reach, max(z, cz)+reach))
        rad = {'poplar': 105}.get(kind, 150)*size*(1.25 if kind == 'oak' else 1)
        bx, bz = r.uniform(-.06, .06), r.uniform(-.06, .06)
        trunk = [(x, g-90, z), (x+bx*.4, g+foot*.55, z+bz*.4), (x+(cx-x)*.4+bx, g+foot*1.15, z+(cz-z)*.4+bz), (cx, mid+half*.35, cz)]
        self.tube(what, trunk, [rad*1.45, rad, rad*.82, rad*.22], BARK, (.92, .9, .86), 7 if size > .9 else 5, .5, room=room)
        if kind not in ('poplar',):
            for k in range(4 if boughs > 20 else 2):
                a = tau*k/4+r.uniform(-.5, .5)
                q = trunk[2]
                e = (cx+cos(a)*wide/S*.62, mid+half*r.uniform(-.2, .35), cz+sin(a)*wide/S*.62)
                m = ((q[0]+e[0])/2, (q[1]+e[1])/2-half*.12, (q[2]+e[2])/2)
                self.tube(what, [q, m, e], [rad*.5, rad*.34, rad*.12], BARK, (.92, .9, .86), 4, .5, room=room)
        # The crown is a handful of billows of different size, each its own ball of boughs: an oak is not a hedge on a pole.
        rng = np.random.default_rng(r.randrange(1 << 30))
        m = {'poplar': 7, 'thorn': 5, 'apple': 4, 'ash': 8}.get(kind, 9)
        q = np.arange(m)+.5
        th, up = pi*(1+5**.5)*q+r.uniform(0, 6), 1-1.7*q/m
        far = np.sqrt(np.clip(1-up**2, 0, 1))
        big = rng.uniform(.40, .60, m)*(1.25 if kind == 'poplar' else 1)
        ball = np.stack([np.cos(th)*far*(1-big*.72), up*(1-big*.62), np.sin(th)*far*(1-big*.72)], 1)*rng.uniform(.86, 1.12, (m, 1))
        n = max(m*2, boughs)
        who = np.arange(n) % m
        e = rng.normal(0, 1, (n, 3)); e /= np.linalg.norm(e, axis=1)[:, None]
        away = (e*ball[who]).sum(1) < -.15                                                     # none on the side that looks into the next billow
        e[away] *= -1
        e[:, 1] = np.where(e[:, 1] < -.45, -e[:, 1], e[:, 1])
        at = ball[who]+e*(big[who]*.74)[:, None]
        c = np.stack([cx*S+at[:, 0]*wide, mid+at[:, 1]*half, cz*S+at[:, 2]*wide], 1)
        f = e+rng.normal(0, .42, (n, 3)); f /= np.linalg.norm(f, axis=1)[:, None]
        t = np.cross(f, rng.normal(0, 1, (n, 3))); t /= np.linalg.norm(t, axis=1)[:, None]
        u = np.cross(t, f)
        s = big[who]*(wide*1.15 if kind != 'poplar' else wide*1.5)*rng.uniform(.80, 1.12, n)*(48/n)**.25
        d = e*.6+at*.5
        rr = np.linalg.norm(at, axis=1)
        light = d*[1, 1, 1]+[0, .35, 0]
        ao = np.clip(.18+.46*(e[:, 1]*.5+.5)+.36*np.minimum(1, rr)**2, .22, 1.0)           # deep shade inside and below
        col = shade*rng.uniform(.88, 1.12, (n, 1))
        self.cards(what, c, t*s[:, None], u*s[:, None], APPLE if kind == 'apple' else CROWN, light, col, ao, sway=np.repeat(np.clip((c[:, 1]-g)/tall, 0, 1)*15000, 4), room=room)
        r0 = self.land.owner_at(x, z)
        if solid and r0 is not None:                                                           # the trunk one bumps into, and the tree of the classic picture
            self.land.level.rooms[r0].statics.append((int(x*S), Y-int(round(g)), int(z*S), r.randrange(65536), 4608, TREE_STATIC))
            # The native stem is only 128 units wide. Follow the lower trunk at knee height.
            point = (x+bx*.2, z+bz*.2)
            boundaries.span(self.land, point, point, rad*1.08/S, [g-90]*2, [g+foot*1.15]*2, native=True)
        self.land.shade.append((cx, cz, (mid-g)/S, wide*1.1/S, .60))

    def bush(self, x, z, size=1., tex=GORSE, seed=0, tint=(.95, 1, .85), what='bushes', cards=5):
        g = float(self.land.h(x, z))
        r = np.random.default_rng(int(x*131+z*7919+seed*13) & 0x7fffffff)
        n = cards
        a = np.linspace(0, pi, n, endpoint=False)+r.uniform(0, 1)
        s = 470*size*r.uniform(.8, 1.2, n)
        c = np.stack([x*S+r.normal(0, 110*size, n), g+s*.72, z*S+r.normal(0, 110*size, n)], 1)
        right = np.stack([np.cos(a), 0*a, np.sin(a)], 1)*s[:, None]*1.1
        up = np.stack([r.normal(0, .22, n), np.ones(n), r.normal(0, .22, n)], 1)*s[:, None]*.9
        nrm = np.stack([r.normal(0, .4, n), np.ones(n), r.normal(0, .4, n)], 1)
        self.cards(what, c, right, up, tex, nrm, np.array(tint)*r.uniform(.85, 1.12, (n, 1)), .9)

    def hedge(self, pts, tall=760, wide=.42, gaps=(), solid=True, seed=0, ragged=1., what='hedges'):
        """A hawthorn hedge along a line of points; gaps: [(x, z, half width)] where gates and stiles are."""
        from scipy.interpolate import splev, splprep
        p = np.array(pts, float)
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
        step = .8
        n = max(2, int(round(s[-1]/step))+1)
        u = np.linspace(0, s[-1], n)
        c = np.stack([np.interp(u, s, p[:, 0]), np.interp(u, s, p[:, 1])], 1)
        wob = plan.noise(c[:, 0]/3.7+seed, c[:, 1]/3.7, 31)
        t = np.gradient(c, axis=0); t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]
        side = np.stack([t[:, 1], -t[:, 0]], 1)
        c = c+side*(wob*.16)[:, None]
        open_ = np.zeros(n, bool)
        for gx, gz, half in gaps:
            open_ |= np.hypot(c[:, 0]-gx, c[:, 1]-gz) < half
        h = tall*(1+.16*ragged*plan.noise(c[:, 0]/2.3, c[:, 1]/2.3+seed, 32)+.10*ragged*plan.noise(c[:, 0]/.9, c[:, 1]/.9, 33))
        w = wide*(1+.2*plan.noise(c[:, 0]/1.7+5, c[:, 1]/1.7, 34))
        g = self.land.h(c[:, 0], c[:, 1])
        ring = [(-1., .02, .55), (-.93, .55, .8), (-.45, .93, 1.), (.45, .93, 1.), (.93, .55, .8), (1., .02, .55)]
        Q, UV, AO, C, R_, U_, N_, OUT = [], [], [], [], [], [], [], []
        for k in range(n-1):
            if open_[k] or open_[k+1]:
                e = k if not open_[k] else k+1 if not open_[k+1] else None
                if e is not None and (e == k and k > 0 and not open_[k-1] or e == k+1):          # a stop end
                    a = [(c[e, 0]+side[e, 0]*w[e]*o, g[e]+h[e]*y, c[e, 1]+side[e, 1]*w[e]*o) for o, y, _ in ring]
                    if e == k:
                        a = a[::-1]
                    Q += [[a[1], a[4], a[5], a[0]], [a[2], a[3], a[4], a[1]]]
                    UV += [((0, .4), (1, .4), (1, 1), (0, 1)), ((.2, 0), (.8, 0), (1, .4), (0, .4))]
                    AO += [(.8, .8, .55, .55), (1, 1, .8, .8)]
                    way = 1 if e == k else -1
                    OUT += [(t[e, 0]*way, .1, t[e, 1]*way)]*2
                continue
            v0, v1 = (k % 2)*.5, (k % 2)*.5+.5
            for (o0, y0, a0), (o1, y1, a1) in zip(ring, ring[1:]):
                def q(e, o, y):
                    return c[e, 0]+side[e, 0]*w[e]*o, self.land.h(c[e, 0]+side[e, 0]*w[e]*o, c[e, 1]+side[e, 1]*w[e]*o)-30+h[e]*y if y < .1 else g[e]+h[e]*y, c[e, 1]+side[e, 1]*w[e]*o
                if o0 < 0 and o1 < 0:
                    Q.append([q(k, o1, y1), q(k+1, o1, y1), q(k+1, o0, y0), q(k, o0, y0)])
                    UV.append(((v0, 1-y1), (v1, 1-y1), (v1, 1-y0), (v0, 1-y0)))
                    AO.append((a1, a1, a0, a0))
                elif o0 > 0:
                    Q.append([q(k+1, o0, y0), q(k, o0, y0), q(k, o1, y1), q(k+1, o1, y1)])
                    UV.append(((v0, 1-y0), (v1, 1-y0), (v1, 1-y1), (v0, 1-y1)))
                    AO.append((a0, a0, a1, a1))
                else:
                    Q.append([q(k, o1, y1), q(k+1, o1, y1), q(k+1, o0, y0), q(k, o0, y0)])
                    UV.append(((v0, 0), (v1, 0), (v1, .5), (v0, .5)))
                    AO.append((1, 1, 1, 1))
                mid = (o0+o1)/2
                OUT.append((side[k, 0]*mid, .5 if abs(mid) < .1 else .05, side[k, 1]*mid))
            m = (c[k]+c[k+1])/2
            for sgn in ((-1, 1) if k % 2 else (1,)):                                               # its living face
                # Stagger overlapping sprigs so their cutouts never share a plane.
                tilt = .29 if k % 2 else .40
                e = m+side[k]*sgn*(w[k]*.86)
                C.append((e[0]*S, g[k]+h[k]*.60, e[1]*S))
                along = t[k]+side[k]*(.07 if k % 2 else -.07)
                R_.append((along[0]*S*.66, 0, along[1]*S*.66))
                U_.append((-side[k, 0]*sgn*h[k]*tilt*.5, h[k]*.60, -side[k, 1]*sgn*h[k]*tilt*.5))
                N_.append((side[k, 0]*sgn, .75, side[k, 1]*sgn))
        Q = np.array([[tuple(map(float, a)) for a in q] for q in Q])
        # A long hedge is cut into pieces that fit the rooms it crosses.
        UV, AO = np.array(UV, float), np.array(AO, float)
        orient(Q, OUT, UV, AO)
        self.spread(what, Q, THICKET, UV, AO, (.80, .80, .64))
        if C:
            C = np.array(C)
            rnd = np.random.default_rng(seed+7)
            for sel, room in self.sorted(C[:, [0, 2]]/S, 1.):
                self.cards(what, C[sel], np.array(R_)[sel], np.array(U_)[sel], HAWTHORN, np.array(N_)[sel],
                           np.array((.80, .80, .64))*rnd.uniform(.85, 1.12, (len(sel), 1)), .84, room=room)
        if solid:
            for k in range(n-1):
                if not (open_[k] or open_[k+1]):
                    boundaries.span(self.land, c[k], c[k+1], .48*(w[k]+w[k+1]),
                                    g[k:k+2]-30, g[k:k+2]+.93*h[k:k+2], True)
        self.land.lines.append(('hedge', c[~open_]))
        return c, open_

    def sorted(self, xz, lean):
        """Sort points into the rooms that hold them."""
        by = {}
        for k, (x, z) in enumerate(xz):
            r = self.land.owner_at(x+lean, z+lean)
            if r is None or (self.land.level.rooms[r].x+32767)/S < x+lean:
                r = self.land.owner_at(x, z)
            if r is None:
                r = self.land.owner_at(x-lean, z-lean)
            if r is not None:
                by.setdefault(r, []).append(k)
        for r, k in by.items():
            yield np.array(k), self.land.mesh(r)

    def spread(self, what, q, tex, uv, ao, tint, both=False):
        mid = q.mean(1)
        for k, room in self.sorted(mid[:, [0, 2]], .5):
            self.quads(what, q[k], tex, tint, uv[k] if np.ndim(uv) == 3 else uv, both, 1., ao[k] if np.ndim(ao) == 2 else ao, room=room)

    # ------------------------------------------------------------------------ joinery and masonry
    def rails(self, pts, tint=(.78, .74, .68), tall=520, step=1.3, solid=False, what='fences'):
        """Post and rail."""
        p = np.array(pts, float)
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
        n = max(2, int(round(s[-1]/step))+1)
        u = np.linspace(0, s[-1], n)
        c = np.stack([np.interp(u, s, p[:, 0]), np.interp(u, s, p[:, 1])], 1)
        g = self.land.h(c[:, 0], c[:, 1])
        for k in range(n):
            yaw = np.degrees(np.arctan2(*(c[min(n-1, k+1)]-c[max(0, k-1)])))
            self.box(what, *c[k], .11, .13, g[k]-60, g[k]+tall, OAK, tint, yaw)
            if k+1 < n:
                a, b = c[k], c[k+1]
                l = np.hypot(*(b-a)); yaw = np.degrees(np.arctan2(*(b-a)))
                d = (b-a)/l; o = np.array([d[1], -d[0]])*.03
                for y in (.42, .86):
                    lo, hi = tall*y-42, tall*y+42
                    f = [(a[0]+o[0], g[k]+hi, a[1]+o[1]), (b[0]+o[0], g[k+1]+hi, b[1]+o[1]), (b[0]+o[0], g[k+1]+lo, b[1]+o[1]), (a[0]+o[0], g[k]+lo, a[1]+o[1])]
                    e = [(a[0]-o[0], q[1], a[1]-o[1]) if i in (0, 3) else (b[0]-o[0], q[1], b[1]-o[1]) for i, q in enumerate(f)]
                    self.quads(what, [f, e, [e[0], e[1], f[1], f[0]]], OAK, tint, ((0, .1), (1, .1), (1, .3), (0, .3)), both=True)
        if solid or what == 'fences':
            for k in range(n-1):
                boundaries.span(self.land, c[k], c[k+1], .04, g[k:k+2]-60, g[k:k+2]+tall)

    def wall(self, pts, tall=560, thick=.24, tex=STONE, tint=(.9, .88, .82), coping=True, solid=True, foot=80, step=1., what='walls', level=False, gaps=()):
        """A wall that follows the ground, coped with stones on edge."""
        p = np.array(pts, float)
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
        n = max(2, int(round(s[-1]/step))+1)
        u = np.linspace(0, s[-1], n)
        c = np.stack([np.interp(u, s, p[:, 0]), np.interp(u, s, p[:, 1])], 1)
        t = np.gradient(c, axis=0); t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]
        o = np.stack([t[:, 1], -t[:, 0]], 1)*thick/2
        g = self.land.h(c[:, 0], c[:, 1])
        if level:
            g = np.full(n, g.max())
        low = np.minimum(self.land.h(*(c+o*2).T), self.land.h(*(c-o*2).T))-foot
        Q, UV, K, KU, OUT = [], [], [], [], []
        for k in range(n-1):
            if any(np.hypot(*((c[k]+c[k+1])/2-(gx, gz))) < half for gx, gz, half in gaps):
                continue
            for sg in (1, -1):
                a, b = (k, k+1) if sg < 0 else (k+1, k)
                A, B = c[a]+o[a]*sg, c[b]+o[b]*sg
                top = (g[a]+tall, g[b]+tall)
                ha, hb = min(1, (top[0]-low[a])/S), min(1, (top[1]-low[b])/S)
                rows = max(1, int(np.ceil(max(top[0]-low[a], top[1]-low[b])/S)))
                for j in range(rows):
                    f0, f1 = j/rows, (j+1)/rows
                    ya = [top[0]+(low[a]-top[0])*f for f in (f0, f1)]
                    yb = [top[1]+(low[b]-top[1])*f for f in (f0, f1)]
                    Q.append([(A[0], ya[0], A[1]), (B[0], yb[0], B[1]), (B[0], yb[1], B[1]), (A[0], ya[1], A[1])])
                    v = min(1, (ya[0]-ya[1])/S)
                    UV.append(((0, 0), (1, 0), (1, v), (0, v)))
                    OUT.append((o[k, 0]*sg, 0, o[k, 1]*sg))
            A, B, C_, D = c[k]-o[k]*1.3, c[k+1]-o[k+1]*1.3, c[k+1]+o[k+1]*1.3, c[k]+o[k]*1.3
            h = 70 if coping else 0
            y0, y1 = g[k]+tall, g[k+1]+tall
            K += [[(A[0], y0+h, A[1]), (B[0], y1+h, B[1]), (C_[0], y1+h, C_[1]), (D[0], y0+h, D[1])]]
            KU += [((0, .1), (1, .1), (1, .4), (0, .4))]
            if coping:
                K += [[(A[0], y0+h, A[1]), (B[0], y1+h, B[1]), (B[0], y1-20, B[1]), (A[0], y0-20, A[1])],
                      [(C_[0], y1+h, C_[1]), (D[0], y0+h, D[1]), (D[0], y0-20, D[1]), (C_[0], y1-20, C_[1])]]
                K[-3] = K[-3][::1]
                KU += [((0, 0), (1, 0), (1, .12), (0, .12))]*2
            if solid:
                boundaries.span(self.land, c[k], c[k+1], thick/2, low[k:k+2], g[k:k+2]+tall+h)
        if Q:
            Q, UV, K, KU = (np.array(a, float) for a in (Q, UV, K, KU))
            orient(Q, OUT, UV)
            self.spread(what, Q, tex, UV, 1., tint)
            self.spread(what, K, COPING if coping else tex, KU, 1., np.array(tint)*1.02, both=True)

    def gate(self, x, z, yaw, width=2.6, tint=(.86, .82, .76), ajar=0., posts=OAK, what='gates'):
        """A five-barred gate across a gap, its hinge to the left."""
        a = np.radians(yaw)
        d = np.array([np.cos(a), -np.sin(a)])                                          # along the gate
        h = np.array([x, z])-d*width/2
        e = np.array([x, z])+d*width/2
        for q in (h, e):
            g = float(self.land.h(*q))
            self.box(what, *q, .17, .17, g-60, g+640, posts, tint, yaw)
        b = np.radians(yaw+ajar)
        d = np.array([np.cos(b), -np.sin(b)])
        g0, g1 = float(self.land.h(*(h+d*.15))), float(self.land.h(*(h+d*(width-.15))))
        top = max(g0, g1)
        for k, y in enumerate((130, 230, 330, 430, 540)):
            m = h+d*width/2
            self.box(what, *m, width-.22, .045, top+y-32, top+y+32, OAK, tint, yaw+ajar)
        for f in (.1, width-.12, width/2):
            m = h+d*f
            self.box(what, *m, .08, .06, top+80, top+585, OAK, tint, yaw+ajar)
        for q in (h, e):
            g = float(self.land.h(*q))
            boundaries.span(self.land, q-d*.01, q+d*.01, .085, [g-60]*2, [g+640]*2)
        boundaries.span(self.land, h+d*.08, h+d*(width-.08), .03, [top+80]*2, [top+585]*2)
