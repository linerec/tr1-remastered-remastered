"""Woods, cliffs, the hare in the chalk, the houses that stay and the edge of the manor. One half of dress.py's Country."""
from math import cos, pi, sin
from random import Random

import numpy as np
from scipy.interpolate import splev, splprep
from shapely.geometry import Point, Polygon

import layout
import plan
import trg
from meshes import REC, S, Y
from parts import BRICK, COPING, GORSE, IRON, OAK, SLATE, STONE, orient

CHALK, BARLEY, SHINGLE = 6605, 6606, 6609


class Sights:
    # ---------------------------------------------------------------------------------------- woods
    def woods(self):
        kit, land = self.kit, self.land
        r = Random(11)
        crops = [f.buffer(.6) for f in self.FIELD.values()]

        def grove(outline, n, kinds, size, boughs, gap):
            """n trees at least gap apart; the ones inside get half the boughs."""
            poly = Polygon(outline)
            x0, z0, x1, z1 = poly.bounds
            got, tries = [], 0
            while len(got) < n and tries < n*60:
                tries += 1
                x, z = r.uniform(x0, x1), r.uniform(z0, z1)
                p = Point(x, z)
                if (not poly.contains(p) or any((x-a)**2+(z-b)**2 < gap*gap for a, b in got) or plan.along('a37', x, z)[0][0] < 5.6 or self.busy((x, z), 1.2) or
                        land.owner_at(x, z) is None or z > 485.5 or any(f.contains(p) for f in crops)):
                    continue
                got.append((x, z))
                kit.tree(x, z, r.uniform(*size), 5, r.choice(kinds), boughs if poly.exterior.distance(p) < 4 else boughs//2, what='woods')
        # The west: a hanger along the whole rim, so that the land never ends in a line.
        grove([(-47.4, 12), (-40, 12), (-38, 40), (-42, 70), (-36, 96), (-40, 120), (-44, 146), (-47.4, 146)], 74, ('beech', 'oak', 'ash'), (.95, 1.3), 44, 2.4)
        grove([(-47.4, 166), (-36, 170), (-34, 200), (-44, 214), (-47.4, 214)], 34, ('oak', 'ash'), (.9, 1.25), 44, 2.4)
        grove([(-47.4, 212), (-44.6, 214), (-44.6, 288), (-40, 300), (-34, 330), (-40, 360), (-47.4, 372)], 92, ('beech', 'beech', 'ash'), (.95, 1.35), 44, 2.3)
        grove([(-47.4, 372), (-42, 376), (-36, 410), (-40, 440), (-47.4, 446)], 40, ('beech', 'thorn'), (.85, 1.2), 44, 2.4)
        grove([(-30, 334), (-14, 340), (-10, 366), (-24, 386), (-34, 372)], 46, ('oak', 'ash', 'beech'), (.9, 1.25), 44, 2.7)
        grove([(-34, 11), (26, 11), (26, 17), (8, 20), (-14, 16), (-34, 22)], 34, ('oak', 'beech', 'oak'), (.95, 1.25), 44, 2.6)      # south of the house's meadow
        grove([(-34, 56), (-20, 52), (-12, 66), (-18, 84), (-32, 80)], 26, ('oak', 'ash'), (.9, 1.2), 44, 2.7)
        # The Clump: beeches on the round hill, seen from half the road.
        for x, z in ((74, 246), (71.6, 244), (76.6, 243.4), (72.4, 248.8), (77.2, 248.4), (69.4, 246.8), (79.4, 246), (74.6, 251), (74.2, 241.2), (70.2, 250.4), (79, 250.8), (70, 242)):
            kit.tree(x, z, r.uniform(1.15, 1.45), 6, 'beech', 72, what='woods')
        grove([(96, 236), (112, 232), (118, 250), (108, 268), (94, 262)], 34, ('oak', 'beech', 'ash'), (.9, 1.2), 44, 2.8)
        grove([(112, 398), (128, 396), (136, 410), (128, 424), (110, 418)], 30, ('thorn', 'ash', 'thorn'), (.9, 1.2), 44, 2.6)
        grove([(-10, 404), (8, 412), (16, 430), (4, 438), (-14, 430)], 26, ('beech', 'ash'), (.9, 1.2), 44, 2.7)
        grove([(58, 436), (78, 432), (96, 438), (92, 444), (60, 441)], 18, ('thorn', 'ash'), (.85, 1.1), 44, 2.8)
        for x in (-16, -12.4, .4, 4, 7.6):                                       # the orchard, in its rows round the cider barn
            for z in (307, 311, 315, 319, 330, 334):
                if plan.along('orchard', x, z)[0][0] > 2.6 and not plan.BARN.buffer(1.2).contains(Point(x, z)):
                    kit.tree(x+r.uniform(-.3, .3), z+r.uniform(-.3, .3), r.uniform(.9, 1.15), 7, 'apple', 36, what='orchard')
        # The Beech Hollow: the road goes under it between the round hill and the barley.
        c, side = self.c, self.side
        for k in range(426, 484, 9):
            for sg in (-1, 1):
                x, z = c[k]+side[k]*sg*(plan.ROAD+2.9+r.uniform(-.3, .5))
                if not self.busy((x, z), .3):
                    kit.tree(x, z, r.uniform(1.12, 1.34), 8, 'beech', 84, what='trees')
        n = 0                                                                    # gorse on the tops and along the cliff
        while n < 330:
            x, z = r.uniform(-46, 158), r.uniform(256, 484)
            sea = float(plan.headland(z))-x
            high = float(land.h(x, z))+900*float(plan.noise(np.array(x/8), np.array(z/8), 44)) > 4300
            shore = sea < 13 and float(plan.noise(np.array(x/5), np.array(z/5), 45)) > .05
            if (sea < 1.6 or not (high or shore) or plan.along('a37', x, z)[0][0] < 4.4 or self.busy((x, z), .8) or any(f.contains(Point(x, z)) for f in crops) or
                    land.owner_at(x, z) is None):
                n += .02
                continue
            n += 1
            for _ in range(r.randrange(1, 4)):
                a, b = x+r.gauss(0, .7), z+r.gauss(0, .7)
                if land.owner_at(a, b) is not None and plan.headland(b)-a > 1.2:
                    size = r.uniform(.6, 1.25)     # keep the seed of the next clump
                    if plan.coast_x(b)-a > 1.2:
                        kit.bush(a, b, size, GORSE, 1, what='gorse', cards=4)

    # ---------------------------------------------------------------------------------------- the sea's edge
    def cliffs(self):
        """Chalk from the headland to Kingsmere: walls of it with ledges and bites, shingle and fallen blocks at the foot."""
        land, kit = self.land, self.kit
        z = np.arange(248, 488.01, .5)
        x = plan.coast_x(z)
        n = np.stack([np.ones_like(x), -np.gradient(x, z)], 1)
        n /= np.hypot(*n.T)[:, None]
        top = np.array([float(land.f.h[int(round((a-plan.X0)*2)), int((b-plan.Z0)*2)]) for a, b in zip(x, z)])
        foot, rows = plan.SEA-700., 13
        P = np.zeros((len(z), rows, 3))
        for j, q in enumerate(np.linspace(0, 1, rows)):
            y = top+(foot-top)*q
            if j == rows-1:
                y -= 1100*plan.ease((z-484)/4)
            lean = .10+q*(.55+.35*plan.noise(z/9, 0*z+3, 71))
            ledge = .34*plan.noise(z/2.6, y/900, 72)+.17*plan.noise(z/1.05, y/420, 73)+.30*np.maximum(0, plan.noise(z/6, y/1500, 74))
            out = (lean+ledge*min(1, q*5))*(q > 0)
            out *= 1-plan.ease((z-486)/2)
            P[:, j] = np.stack([x+n[:, 0]*out, y, z+n[:, 1]*out], 1)
        W = P*[S, -1, S]+[0, Y, 0]
        N = np.cross(np.gradient(W, axis=0), np.gradient(W, axis=1))
        N[(N[..., 0]*n[:, None, 0]+N[..., 2]*n[:, None, 1]) < 0] *= -1
        by = {}
        for k in range(len(z)-1):
            out = float(P[k:k+2, :, 0].max())+4.2
            r = kit.room((float(P[k:k+2, :, 0].min())-1, z[k]-.5), (out, z[k]+.6)).r
            by.setdefault(land.level.rooms.index(r), []).append(k)
        for r, ks in by.items():
            p, nn, uv, tri = [], [], [], []
            for k in ks:
                for j in range(rows-1):
                    b, u = len(p), (k % 6)/6
                    v = [((top[k]-P[k, i, 1])/3072) % 1 for i in (j, j+1)]
                    v[1] = 1. if v[1] < v[0] else v[1]
                    for a, i, e in ((k, j, 0), (k+1, j, 0), (k+1, j+1, 1), (k, j+1, 1)):
                        p.append(W[a, i]); nn.append(N[a, i]); uv.append((u+(a-k)/6, v[e]))
                    tri += [b, b+1, b+2, b, b+2, b+3]
            p, tri = np.array(p), np.array(tri).reshape(-1, 3)
            g = (np.cross(p[tri[:, 1]]-p[tri[:, 0]], p[tri[:, 2]]-p[tri[:, 0]])*np.array(nn)[tri[:, 0]]).sum(1) > 0
            tri[g] = tri[g][:, ::-1]
            land.mesh(r).tris(p, np.array(nn), np.array(uv), tri, CHALK, (.95, .95, .93))
            kit.tally('cliffs', len(tri))
        # Shingle at the foot, and blocks that came down in some winter.
        w = 2.2+1.6*plan.noise(z/7, 0*z, 75)
        a = P[:, 10]
        near = np.stack([a[:, 0]-.6*n[:, 0], np.full(len(z), plan.SEA+210.), a[:, 2]-.6*n[:, 1]], 1)
        far = np.stack([a[:, 0]+w*n[:, 0], np.full(len(z), plan.SEA-230.), a[:, 2]+w*n[:, 1]], 1)
        # Ease the shingle under the end of the town beach. No vertical cut across the sand.
        end = plan.ease((z-484)/4)
        for strip in (near, far):
            strip[:, 1] += end*(plan.seabed(land.edge, strip[:, 0])-strip[:, 1])
            strip[:, 2] = np.minimum(strip[:, 2], plan.NORTH)
        Q = np.stack([near[:-1], near[1:], far[1:], far[:-1]], 1)
        orient(Q, np.tile((0, 1, 0), (len(Q), 1)))
        for r, ks in by.items():
            kit.quads('cliffs', Q[ks], SHINGLE, (.86, .86, .84), room=land.mesh(r))
        r = Random(4)
        for k in range(2, len(z)-3):
            if r.random() < .5:
                j = r.uniform(.2, 3.4)
                q = a[k, 0]+n[k, 0]*j, a[k, 2]+n[k, 1]*j
                self.rock(q, plan.SEA+r.uniform(-60, 120), r.uniform(.25, .8)*(1 if j > 1 else 1.3), r, kit.room((q[0]-1.1, q[1]-1.1), (q[0]+1.1, q[1]+1.1)))

        # Broken chalk round the last pier. The chalk continues below the sand.
        room = land.mesh(248)
        for x0, z0, h, size in ((150.46, 487.43, 440, .61), (151.26, 487.21, 98, .54),
                                 (150.62, 486.68, 190, .47), (151.94, 487.61, -56, .32)):
            self.rock((x0, z0), plan.SEA+h, size, r, room)

    def rock(self, p, y, size, r, room):
        """A fallen block: a box whose corners the sea has moved."""
        a = np.array([[(sx*r.uniform(.6, 1), sy*r.uniform(.5, 1), sz*r.uniform(.6, 1)) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for sy in (-1, 1)])*size
        w = [(p[0]+q[0], y+q[1]*760, p[1]+q[2]) for ring in a for q in ring]
        Q = [[w[4+i], w[4+(i+1) % 4], w[(i+1) % 4], w[i]] for i in range(4)]+[[w[7], w[6], w[5], w[4]]]
        self.kit.quads('cliffs', Q, CHALK, (.9, .9, .88), ((0, 0), (.6, 0), (.6, .5), (0, .5)), room=room)

    def hare(self):
        """The Long Hare: cut into the turf by nobody knows whom. The guide book says 1000 BC, the vicar says 1926."""
        strokes = [([(1, 7.4), (6, 10.6), (13, 12.4), (21, 12.2), (28, 10.4), (32, 11.2), (35.4, 12.4)], (.5, 1.3, 1.5, 1.3, 1.1, 1.1, .9)),
                   ([(35.4, 12.4), (38.4, 11.4), (39.6, 10.3)], (1.25, 1., .4)),
                   ([(33.6, 12.8), (30, 15.2), (25.6, 16.6)], (.6, .95, .25)), ([(34.6, 13.2), (32, 16.4), (28.4, 18.4)], (.55, .9, .25)),
                   ([(9, 7.6), (16, 6.9), (24, 7.5), (28.6, 8.6)], (.35, .8, .8, .35)),
                   ([(27.6, 8.4), (33, 5.8), (38, 5.6), (42, 6.6)], (.8, .8, .6, .35)), ([(26, 7.6), (30, 3.8), (34.6, 2.2), (38.4, 2.8)], (.7, .75, .55, .3)),
                   ([(8, 9.4), (4.4, 6), (-1, 3.6), (-6, 4)], (1.1, .95, .6, .35)), ([(10.6, 8), (7.6, 3.4), (2.6, 1), (-2.6, .8)], (.9, .9, .55, .3)),
                   ([(1.2, 7.4), (-.8, 9)], (.7, .35))]
        Q = []
        for pts, ws in strokes:
            p = np.array(pts, float)
            tck, u = splprep(p.T, s=0, k=min(3, len(p)-1))
            v = np.linspace(0, 1, int(np.hypot(*np.diff(p, axis=0).T).sum()/.6)+2)
            q = np.stack(splev(v, tck), 1)
            w = np.interp(v, u, ws)*.62
            d = np.gradient(q, axis=0); d /= np.hypot(*d.T)[:, None]
            o = np.stack([d[:, 1], -d[:, 0]], 1)*w[:, None]
            for k in range(len(v)-1):
                for a, b in ((-1, 0), (0, 1)):
                    c = q[k]+o[k]*a, q[k+1]+o[k+1]*a, q[k+1]+o[k+1]*b, q[k]+o[k]*b
                    e = [(-24.6-y*.98, 228+x*1.02) for x, y in c]
                    Q.append([(x, float(self.land.h(x, z))+34, z) for x, z in e])
        Q = np.array(Q)
        orient(Q, np.tile((0, 1, 0), (len(Q), 1)))
        self.kit.spread('the hare', Q, CHALK, ((.1, .15), (.35, .15), (.35, .3), (.1, .3)), 1., (1.08, 1.08, 1.04))

    # ---------------------------------------------------------------------------------------- houses
    def lift(self, box, dy, move=(0, 0), turn=0., skip=(3041, 1106, 61, 867), low=None):
        """Take a house out of the old level and set it down on the new ground, light and all. box: x0 z0 x1 z1 of the old map."""
        hd, heap = self.land.hd, self.land.heap
        ids = np.array([0]+hd['ids']+[0]*8)
        x0, z0, x1, z1 = box
        got = []
        for r, q in enumerate(self.land.was):
            if r < 119 or r >= layout.CITY or q.x/S+q.nx < x0 or q.z/S+q.nz < z0 or q.x/S > x1 or q.z/S > z1:
                continue
            for rec in REC.iter_unpack(hd['rooms'][r]['r44']):
                if not rec[6] or rec[0] not in (0, 7) or rec[0] == 7 and rec[2] >= 0:          # of the leaves only the turning wheel and aerial
                    continue
                t = heap.ix[rec[5]:rec[5]+rec[6]].reshape(-1, 3)
                p = heap.pos[t].astype(float)+[q.x, 0, q.z]
                c = p.mean(1)/S
                ok = (c[:, 0] > x0) & (c[:, 0] < x1) & (c[:, 2] > z0) & (c[:, 2] < z1) & ~np.isin(ids[heap.layer[t[:, 0]]], skip)
                if low is not None:
                    ok &= p[..., 1].min(1) < low
                if ok.any():
                    got.append((rec[:5], q, t[ok]))
        ca, sa = cos(np.radians(turn)), sin(np.radians(turn))
        px, pz = (x0+x1)/2, (z0+z1)/2

        def put(p):
            u, v = p[:, 0]-px*S, p[:, 2]-pz*S
            return np.stack([u*ca+v*sa+(px+move[0])*S, p[:, 1]-dy, -u*sa+v*ca+(pz+move[1])*S], 1)
        ends = np.concatenate([put(heap.pos[np.unique(t)].astype(float)+[q.x, 0, q.z]) for _, q, t in got])[:, [0, 2]]/S
        room = self.kit.room(ends.min(0), ends.max(0))
        for key, q, t in got:
            u, inv = np.unique(t, return_inverse=True)
            v = heap.vertices(u)
            w = put(heap.pos[u].astype(float)+[q.x, 0, q.z])-[room.r.x, 0, room.r.z]
            assert abs(w).max() < 32767
            v['p'][:, :3] = np.rint(w)
            m = v['n'][:, :3].astype(float)-127
            v['n'][:, 0] = np.clip(np.rint(m[:, 0]*ca+m[:, 2]*sa+127), 0, 254)
            v['n'][:, 2] = np.clip(np.rint(-m[:, 0]*sa+m[:, 2]*ca+127), 0, 254)
            key = list(key)
            if key[0] == 7 and key[2] == -721:                                  # the mill wheel's axle: height and z in its room
                key[3], key[4] = key[3]-dy, key[4]+q.z-room.r.z+move[1]*S
            if key[0] == 7 and key[2] == -722:                                  # the aerial's mast: x and z
                key[3], key[4] = key[3]+q.x-room.r.x+move[0]*S, key[4]+q.z-room.r.z+move[1]*S
            room.add(tuple(key), v, inv.ravel())
            self.kit.tally('houses', len(t))

    def houses(self):
        land, pad = self.land, plan.PAD
        # The four landmarks of the old downs keep their places on the map.
        for name, box, base, solid in (('mill', (-29, 151.6, -18.1, 162.4), 0, (-27, 153, -20, 157)), ('barn', (-9.2, 312, -1.2, 323.2), 6, (-8, 312, -2, 320)),
                                       ('light', (145, 318, 153.4, 329.4), 0, (147, 321, 152, 329)), ('post', (102.6, 469.6, 122.4, 482), 4, (105, 475, 122, 481))):
            dy = pad[name]-base*256
            self.lift(box, dy, skip=(3041, 1106, 61, 867)+((1189, 1103) if name == 'mill' else (1189,) if name == 'post' else ()))
            for x in range(solid[0], solid[2]):
                for z in range(solid[1], solid[3]):
                    h = land.old_floor(x, z)
                    if h is not None and h*256+dy-float(land.h(x+.5, z+.5)) > 200:
                        land.floors[x, z] = h*256+dy
        for x0, z0, x1, z1 in ((-26, 157, -20, 159), (147, 320, 152, 321), (147, 324, 152, 326)):
            land.pave.append(Polygon([(x0, z0), (x1, z0), (x1, z1), (x0, z1)]))
        # Two houses of the old A37: one by the bridge, one for the farm.
        self.cottage((30.4, 405.4, 39.6, 410.2), (95.4, 159.8), 188, pad['corner'])
        self.cottage((30.4, 315.4, 39.6, 320.2), (13.4, 196.6), 60, pad['farm'])
        self.barn(6.4, 187.4, 338, pad['farm'])
        self.yard()

    def cottage(self, box, place, turn, level):
        land = self.land
        px, pz = (box[0]+box[2])/2, (box[1]+box[3])/2
        self.lift(box, level, (place[0]-px, place[1]-pz), turn, skip=(3041, 1106, 1201, 6101, 867, 61), low=2500)
        a = np.radians(turn)
        w, d = (box[2]-box[0])/2, (box[3]-box[1])/2
        for x in range(int(place[0]-7), int(place[0]+8)):
            for z in range(int(place[1]-7), int(place[1]+8)):
                u, v = x+.5-place[0], z+.5-place[1]
                if abs(u*cos(a)-v*sin(a)) < w and abs(u*sin(a)+v*cos(a)) < d:
                    land.floors[x, z] = level+2560
        # Flags round the walls, so that nobody steps out into mud.
        c = [(-w-1.1, -d-.7), (w+.7, -d-.7), (w+.7, d+.7), (-w-1.1, d+.7)]
        q = np.array([(place[0]+u*cos(a)+v*sin(a), place[1]-u*sin(a)+v*cos(a)) for u, v in c])
        g = np.linspace(0, 1, 13), np.linspace(0, 1, 8)
        Q = []
        for i in range(12):
            for j in range(7):
                p = [q[0]*(1-s)*(1-t)+q[1]*s*(1-t)+q[2]*s*t+q[3]*(1-s)*t for s, t in ((g[0][i], g[1][j]), (g[0][i+1], g[1][j]), (g[0][i+1], g[1][j+1]), (g[0][i], g[1][j+1]))]
                Q.append([(x, float(land.h(x, z))+12, z) for x, z in p])
        Q = np.array(Q)
        orient(Q, np.tile((0, 1, 0), (len(Q), 1)))
        self.kit.quads('houses', Q, 6101, (.80, .77, .70))
        land.pave.append(Polygon(q))

    def barn(self, x, z, yaw, level):
        """A tithe barn: rubble walls, a porch for the waggons on either side, a roof of stone tiles that has seen three centuries."""
        kit, land = self.kit, self.land
        ca, sa = cos(np.radians(yaw)), sin(np.radians(yaw))
        L, W, H, R = 5.6, 2.3, 1150, 2650
        Q, UV, OUT = [], [], []

        def p(u, v, y):
            return x+u*ca+v*sa, level+y, z-u*sa+v*ca

        def wall(u0, v0, u1, v1, lo, hi, out):
            n, m = max(1, int(round(np.hypot(u1-u0, v1-v0)))), max(1, int(round((hi-lo)/S+.3)))
            for i in range(n):
                for j in range(m):
                    s, t = (i/n, (i+1)/n), (hi-(hi-lo)*j/m, hi-(hi-lo)*(j+1)/m)
                    Q.append([p(u0+(u1-u0)*e, v0+(v1-v0)*e, y) for e, y in ((s[0], t[0]), (s[1], t[0]), (s[1], t[1]), (s[0], t[1]))])
                    k = min(1, (t[0]-t[1])/S)
                    UV.append(((0, 0), (1, 0), (1, k), (0, k)))
                    OUT.append((out[0]*ca+out[1]*sa, 0, -out[0]*sa+out[1]*ca))
        for s in (-1, 1):
            v = s*W
            wall(-L, v, -1.1, v, -60, H, (0, s)); wall(1.1, v, L, v, -60, H, (0, s))
            wall(-1.1, v+s, 1.1, v+s, 760, 1500, (0, s))
            wall(-1.1, v, -1.1, v+s, -60, 1500, (-1, 0)); wall(1.1, v, 1.1, v+s, -60, 1500, (1, 0))
            wall(s*L, -W, s*L, W, -60, H, (s, 0))
            Q.append([p(s*L, 0, R), p(s*L, 0, R), p(s*L, W, H), p(s*L, -W, H)]); UV.append(((.5, 0), (.5, 0), (1, 1), (0, 1))); OUT.append((s*ca, 0, -s*sa))
        Q, UV = np.array(Q, float), np.array(UV, float)
        kit.spread('houses', Q, STONE, UV, 1., (.98, .95, .88), both=True)
        T = []
        for s in (-1, 1):
            for i in range(7):
                u0, u1 = -L-.25+(2*L+.5)*i/7, -L-.25+(2*L+.5)*(i+1)/7
                for f0, f1 in ((1., .5), (.5, 0)):
                    T.append([p(u0, s*(W+.22)*f1, R-(R-H+140)*f1), p(u1, s*(W+.22)*f1, R-(R-H+140)*f1), p(u1, s*(W+.22)*f0, R-(R-H+140)*f0), p(u0, s*(W+.22)*f0, R-(R-H+140)*f0)])
            for e in (-1, 1):                                                    # the porch: its roof, its doors folded open
                T.append([p(0, s*.7, 2130), p(0, s*(W+1.25), 2130), p(e*1.35, s*(W+1.25), 1420), p(e*1.35, s*.7, 1420)])
                kit.quads('houses', [[p(e*1.02, s*(W+1.02), 760), p(e*1.05, s*(W+2.), 760), p(e*1.05, s*(W+2.), 20), p(e*1.02, s*(W+1.02), 20)]], OAK, (.46, .40, .33), both=True)
            kit.quads('houses', [[p(0, s*(W+1.), 2130), p(0, s*(W+1.), 2130), p(1.1, s*(W+1.), 1500), p(-1.1, s*(W+1.), 1500)]], STONE, (.98, .95, .88),
                      ((.5, 0), (.5, 0), (1, .7), (0, .7)), both=True)
        kit.spread('houses', np.array(T, float), SLATE, ((0, 0), (1, 0), (1, 1), (0, 1)), 1., (.92, .86, .74), both=True)
        for bx in range(int(x-8), int(x+9)):
            for bz in range(int(z-8), int(z+9)):
                u, v = bx+.5-x, bz+.5-z
                s, t = abs(u*ca-v*sa), abs(u*sa+v*ca)
                if (L-.6 < s < L+.4 and t < W+.4) or (W-.6 < t < W+.4 and 1.5 < s < L+.4):
                    land.floors[bx, bz] = level+2560

    def yard(self):
        """Home Farm: a wall round it, bales, a trailer that will be mended on Monday."""
        kit, land, g, r = self.kit, self.land, plan.PAD['farm'], Random(6)
        kit.wall([(23.4, 181), (24, 192), (23.4, 203.6), (12, 204), (2.6, 203.4), (1.6, 192), (2, 180.6), (9, 179.6)], 470, .3, gaps=[(23.8, 187.6, 1.9), (22.6, 182, 1.8), (18, 183, 2.)])
        for x, z, y in ((16.6, 188.6, 0), (17.8, 188.9, 0), (17.1, 189.9, 0), (17.2, 189.1, 520), (19.2, 189.8, 0)):
            a = np.radians(r.uniform(0, 180))
            d = np.array([sin(a), cos(a)])*.55
            for s in (1, -1):
                kit.tube('farm', [(x-s*d[0], g+y+270, z-s*d[1]), (x+s*d[0], g+y+270, z+s*d[1])], [280-s, 280-s], BARLEY, (.92, .86, .66), 12, .6, cap=True)
            land.bars[int(np.floor(x)), int(np.floor(z))] = 800
        ca, sa = cos(np.radians(24)), sin(np.radians(24))
        kit.box('farm', 19.4, 197.6, 1.5, 2.8, g+290, g+330, OAK, (.6, .56, .5), 24)
        for u in (-.72, .72):
            kit.box('farm', 19.4+u*ca, 197.6-u*sa, .06, 2.8, g+330, g+560, OAK, (.5, .30, .22), 24)
            for v in (-.4, .5):
                x, z = 19.4+u*.86*ca+v*sa, 197.6-u*.86*sa+v*ca
                kit.tube('farm', [(x-ca*.09, g+190, z+sa*.09), (x+ca*.09, g+190, z-sa*.09)], [185, 185], IRON, (.16, .16, .17), 12, cap=True, plain=True)
        for z in (196, 197, 198):
            land.bars[19, z] = 900

    # ---------------------------------------------------------------------------------------- the edge of the house
    def tall(self, a, b, out, gaps=()):
        """The garden's outer wall: brick, thirteen feet and a half, buttressed, level whatever the meadow does."""
        kit = self.kit
        a, b, out = np.array(a, float), np.array(b, float), np.array(out, float)
        n = int(round(np.hypot(*(b-a))))
        Q, UV, K = [], [], []
        for k in range(n):
            p, q = a+(b-a)*k/n, a+(b-a)*(k+1)/n
            m = (p+q)/2
            if any(np.hypot(*(m-(x, z))) < w for x, z, w in gaps):
                continue
            p, q = p+out*.012, q+out*.012
            for lo, hi in ((-300, 724), (724, 1748), (1748, 2772), (2772, 3440)):
                Q.append([(p[0], hi, p[1]), (q[0], hi, q[1]), (q[0], lo, q[1]), (p[0], lo, p[1])])
                UV.append(((0, 0), (1, 0), (1, (hi-lo)/S), (0, (hi-lo)/S)))
            f = out*.10
            K.append([(p[0]-f[0], 3520, p[1]-f[1]), (q[0]-f[0], 3520, q[1]-f[1]), (q[0]+f[0], 3520, q[1]+f[1]), (p[0]+f[0], 3520, p[1]+f[1])])
            K.append([(p[0]+f[0], 3520, p[1]+f[1]), (q[0]+f[0], 3520, q[1]+f[1]), (q[0]+f[0], 3420, q[1]+f[1]), (p[0]+f[0], 3420, p[1]+f[1])])
            if k % 6 == 3:
                w, d = (.55, .34) if out[1] else (.34, .55)
                kit.box('manor walls', *(m+out*.16), w, d, -200, 3100, BRICK, (.86, .80, .76), tile=1, top=COPING)
        Q, UV = np.array(Q, float), np.array(UV, float)
        orient(Q, np.tile((out[0], 0, out[1]), (len(Q), 1)), UV)
        kit.spread('manor walls', Q, BRICK, UV, 1., (.90, .84, .80))
        kit.spread('manor walls', np.array(K, float), COPING, ((0, .1), (1, .1), (1, .4), (0, .4)), 1., (.95, .92, .86), both=True)

    def manor(self):
        """The garden's outer walls, the gate to the A37, the walls and the lych gate below the church."""
        kit, land = self.kit, self.land
        self.tall((27, 67), (71, 67), (0, 1))
        self.tall((27, 23), (27, 67), (-1, 0), [(27, 45, 1.2)])
        for z in (43.9, 46.1):                                                   # the little door in the west wall
            kit.box('manor walls', 26.9, z, .3, .3, -200, 2900, COPING, (.98, .94, .86), tile=1)
        q = np.array([[(26.98, 3440, 44), (26.98, 3440, 46), (26.98, 2560, 46), (26.98, 2560, 44)]], float)
        orient(q, [(-1, 0, 0)])
        kit.quads('manor walls', q, BRICK, (.9, .84, .8))
        for x, sg in ((86.9, -1), (92.1, 1)):                                    # the gate: piers, balls, iron leaves folded back
            g = float(land.h(x, 78.6))
            for w, lo, hi, tex, tint in ((.86, -200, 200, COPING, (.95, .92, .86)), (.74, 200, 1980, BRICK, (.95, .88, .82)), (.92, 1980, 2110, COPING, (1, .97, .9)), (.66, 2110, 2200, COPING, (1, .97, .9))):
                kit.box('gate', x, 78.6, w, w, g+lo, g+hi, tex, tint, tile=1, top=COPING)
            a = np.linspace(-pi/2, pi/2, 8)
            kit.tube('gate', [(x, g+2400+210*sin(e), 78.6) for e in a], [max(4, 210*cos(e)) for e in a], COPING, (1.02, 1, .94), 10)
            for j in range(9):
                kit.box('gate', x-sg*.38, 78.9+j*.2, .035, .035, g+60, g+1430+70*sin(j/8*pi), IRON, (.10, .11, .11), plain=True)
            for y in (110, 780, 1390):
                kit.box('gate', x-sg*.38, 79.7, .05, 1.7, g+y, g+y+45, IRON, (.10, .11, .11), plain=True)
            land.bars[int(np.floor(x)), 78] = 2600
        # The garden's hedge stands on the old bank and its face ends at the old ground; the new verge lies up to a man's
        # height lower at the gate. A stone foot from under the hedge down into the grass, or one sees through beneath it.
        for x0, x1 in ((80.5, 87.55), (98.4, 99.5)):
            q, uv = [], []
            xs = np.arange(x0, x1+.01, .47)
            for p, r in zip(xs, np.append(xs[1:], x1)):
                if r-p < .02:
                    continue
                top = [2560-np.clip(1024+256*(v-85 if v < 90 else 99-v), 1024, 1664)+36 for v in (p, r)]
                foot = [min(float(land.h(v, 76.05)), t-20)-90 for v, t in zip((p, r), top)]
                q.append([(p, top[0], 76.03), (r, top[1], 76.03), (r, foot[1], 76.03), (p, foot[0], 76.03)])
                uv.append([(0, 0), ((r-p), 0), ((r-p), (top[1]-foot[1])/S), (0, (top[0]-foot[0])/S)])
            q, uv = np.array(q, float), np.array(uv, float)
            orient(q, np.tile((0, 0, 1), (len(q), 1)), uv)
            kit.quads('gate', q, STONE, (.92, .89, .82), uv)
        for x0, x1 in ((83, 86.5), (92.5, 96)):                                  # wing walls into the banks
            kit.wall([(x0, 78.6), (x1, 78.6)], 1050, .3, BRICK, (.9, .84, .8), foot=200)
        for a, b in (((100, 80.4), (100, 98.7)), ((100, 101.4), (100, 124.6)), ((100.6, 128.2), (131, 128.2)), ((135.4, 128.2), (147, 128.2))):
            kit.wall([a, b], 420, .3)
        g = float(land.h(98.6, 100.5))                                           # the lych gate: four oak posts and a roof
        for x in (97.7, 99.5):
            for z in (99.2, 101.8):
                kit.box('gate', x, z, .16, .16, g-100, g+1150, OAK, (.62, .55, .47))
        for sg in (-1, 1):
            kit.quads('gate', [[(97.2, g+1720, 100.5), (99.99, g+1720, 100.5), (99.99, g+1080, 100.5+sg*1.8), (97.2, g+1080, 100.5+sg*1.8)]], SLATE, (.9, .86, .78), both=True)
        for x in (97.3, 99.9):
            kit.quads('gate', [[(x, g+1690, 100.5), (x, g+1690, 100.5), (x, g+1120, 102.1), (x, g+1120, 98.9)]], OAK, (.6, .54, .46), ((.5, 0), (.5, 0), (1, 1), (0, 1)), both=True)
        for x, z in ((33, 72.6), (44, 75), (55, 72), (64, 76), (22, 88), (8, 90), (-6, 80), (12, 34), (18, 28), (6, 44), (-8, 38), (4, 24)):
            kit.tree(x, z, self.r.uniform(.95, 1.3), 9, self.r.choice(('oak', 'beech', 'oak')), 72)

    def lantern(self, x, high, z, yaw=0., room=None):
        """An iron lantern on an arm that looks along yaw; its glass is the picture the engine takes for a lamp (6322)."""
        kit, r = self.kit, np.radians(yaw)
        ax, az = sin(r), cos(r)
        kit.tube('lamps', [(x, high+230, z), (x+ax*.10, high+300, z+az*.10), (x+ax*.24, high+290, z+az*.24), (x+ax*.26, high+215, z+az*.26)], [11, 11, 11, 9], IRON, (.12, .12, .13), 5, plain=True, room=room)
        x, z = x+ax*.26, z+az*.26
        kit.box('lamps', x, z, .15, .15, high, high+165, 6322, (1.02, .98, .88), yaw, plain=True, room=room)
        for lo, hi, w in ((-22, 0, .17), (165, 185, .20), (185, 215, .10)):
            kit.box('lamps', x, z, w, w, high+lo, high+hi, IRON, (.12, .12, .13), yaw, plain=True, room=room)
        for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            kit.box('lamps', x+a*.079, z+b*.079, .016, .016, high, high+165, IRON, (.12, .12, .13), 0, plain=True, room=room)
        self.lanterns.append((x, high+80, z))

    def lamps(self):
        """What is lit after dark: the gate, the coach house, the doors of the houses, the farm's yard, the barn."""
        pad = plan.PAD
        for x, sg in ((86.9, -1), (92.1, 1)):
            g = float(self.land.h(x, 78.6))
            self.lantern(x-sg*.37, g+1450, 78.35, 180)
            self.lantern(x-sg*.10, g+1450, 78.97, 0)
        for x in (73.75, 75.5, 77.25):
            self.lantern(x, 1290, 45.34, 180, self.land.mesh(77))
        for x in (74.62, 77.9):                                                  # and over the bench: whoever works on cars does it after dark
            self.lantern(x, 1330, 48.46, 180, self.land.mesh(77))
        for (x0, z0), turn, p in (((95.4, 159.8), 188, 'corner'), ((13.4, 196.6), 60, 'farm')):          # beside their doors, on the long front
            s, k = sin(np.radians(turn)), cos(np.radians(turn))
            for u, v, way in ((-1.2, -2.42, 180), (4.62, 1.2, 90)):
                self.lantern(x0+u*k+v*s, pad[p]+900, z0-u*s+v*k, turn+way)
        self.lantern(-4.95, pad['barn']+1500, 320.42, 0)
        s, k = sin(np.radians(338)), cos(np.radians(338))
        for e in (-1, 1):
            self.lantern(6.4+e*3.34*s, pad['farm']+1560, 187.4+e*3.34*k, 338 if e > 0 else 158)
        self.lantern(148.1, pad['light']+1150, 326.0, 270)

    def coach_house(self):
        """The garage at the manor: four bays under one roof against the garden wall, where the pergola was. The bays keep
        their places (vehicle_garage.cpp, kManorBays), the coachworks are its forecourt."""
        kit, room = self.kit, self.land.mesh(77)
        what, cream, oak, lead = 'coach house', (1.02, .97, .88), (.60, .52, .43), (.62, .66, .70)

        def box(x, z, w, d, lo, hi, tex, tint, **k):
            kit.box(what, x, z, w, d, lo, hi, tex, tint, room=room, **k)

        def face(q, tex, tint, uv=((0, 0), (1, 0), (1, 1), (0, 1)), both=False, ao=1.):
            kit.quads(what, q, tex, tint, uv, both, 1., ao, room=room)
        x0, x1, front, back, eaves, ridge = 71.86, 79.3, 45.4, 48.5, 1760, 2820
        mid = (front+back)/2
        for x in np.arange(72.2, 79, 1.):                                        # flags on the floor
            for z in (45.75, 46.75, 47.75):
                face([[(x-.34 if x < 72.3 else x-.5, 13, z+.5), (min(x+.5, x1), 13, z+.5), (min(x+.5, x1), 13, z-.5), (x-.34 if x < 72.3 else x-.5, 13, z-.5)]], 6101, (.70, .68, .63), ao=.72)
        for x, w in ((x1+.02, .26), (x0-.02, .22)):                              # the ends: stone, with gables of boards
            part = np.linspace(front-.05, back+.05, 4)
            for c, d in zip(part, part[1:]):
                box(x, (c+d)/2, w, d-c, -40, eaves, COPING, cream, tile=1.2)
        for k, x in enumerate((72.02, 73.75, 75.5, 77.25, 78.98)):
            box(x, front+.06, .24, .24, -20, 240, COPING, cream, tile=1)
            box(x, front+.06, .17, .17, 240, 1560, OAK, oak)
            for sg in (-1, 1):                                                   # curved braces up to the beam
                if not (k == 0 and sg < 0 or k == 4 and sg > 0):
                    p = [(x+sg*.07, 1130), (x+sg*.16, 1330), (x+sg*.34, 1490), (x+sg*.52, 1560)]
                    kit.tube(what, [(a, y, front+.06) for a, y in p], [38, 38, 38, 38], OAK, oak, 4, room=room)
        box((x0+x1)/2, front+.06, x1-x0, .20, 1555, 1720, OAK, oak)
        box((x0+x1)/2, front+.02, x1-x0+.1, .10, 1720, eaves+10, OAK, (.74, .66, .56))
        n = 8                                                                    # the roof, its rafters' feet and its ridge
        for i in range(n):
            a, b = x0-.12+(x1-x0+.34)*i/n, x0-.12+(x1-x0+.34)*(i+1)/n
            for z, sg in ((front-.42, -1), (back+.22, 1)):
                for f0, f1 in ((0, .5), (.5, 1)):
                    lo, hi = z+(mid-z)*f0, z+(mid-z)*f1
                    y = lambda f: eaves-70+(ridge-eaves+70)*f
                    face([[(a, y(f1), hi), (b, y(f1), hi), (b, y(f0), lo), (a, y(f0), lo)]], SLATE, (.80, .84, .90), both=True)
        box((x0+x1)/2, mid, x1-x0+.4, .13, ridge-25, ridge+45, COPING, (.86, .84, .80))
        for x, sg in ((x1+.16, 1), (x0-.10, -1)):
            face([[(x, ridge-40, mid), (x, ridge-40, mid), (x, eaves-20, front-.1), (x, eaves-20, back+.1)]], OAK, (.70, .62, .52), ((.5, 0), (.5, 0), (1, 1), (0, 1)), both=True)
        # A lean-to at either end, tack room and log store: solid ground for her and for a car (build.py, forecourt).
        for a, b, sg in ((71.01, x0-.12, -1), (x1+.14, 79.99, 1)):
            f0, f1, low, high = 45.05, 48.6, 1290, 1700
            part = np.linspace(f0, f1, 4)
            for c, d in zip(part, part[1:]):
                box((a+b)/2, (c+d)/2, b-a, d-c, -40, low, COPING, cream, tile=1.2)
            near, far = (b, a-.10) if sg < 0 else (a, b+.10)
            edge = low-60
            part = np.linspace(f0-.12, f1+.1, 5)
            face([[(near, high, c), (near, high, d), (far, edge, d), (far, edge, c)] for c, d in zip(part, part[1:])], SLATE, (.78, .82, .88), both=True)
            wide = b if sg > 0 else a
            face([[(near, high-14, f0+.01), (near, high-14, f0+.01), (wide, low-10, f0+.01), (near, low-10, f0+.01)]], OAK, (.70, .62, .52), ((.5, 0), (.5, 0), (1, 1), (0, 1)), both=True)
        uv = np.array([((.51, .51), (.99, .51), (.99, .99), (.51, .99))])
        f = np.array([[(71.16, 1210, 45.03), (71.74, 1210, 45.03), (71.74, 30, 45.03), (71.16, 30, 45.03)]])
        orient(f, [(0, 0, -1)], uv)
        face(f, 6618, (1.05, 1.05, 1.02), uv)
        for k in range(5):                                                       # logs before the store, sawn ends out
            for m in range(5-k):
                kit.tube(what, [(79.52+.093*(m+k*.5), 46+k*88, 44.72), (79.52+.093*(m+k*.5), 46+k*88, 45.06)], [46, 46], OAK, (.72, .62, .50), 7, cap=True, plain=True, room=room)
        # A little tower with a clock that is right as often as any other.
        t = 75.58
        box(t, mid, .92, .92, ridge-420, ridge+130, OAK, (.95, .93, .88))
        w = .47
        for sx, sz in ((0, -1), (1, 0), (0, 1), (-1, 0)):
            a = np.array([sz, -sx])*-1.                                          # along the face, to the right as one looks at it
            c = np.array([t, mid])+np.array([sx, sz])*w
            l, r = c-a*w, c+a*w
            q = np.array([[(l[0], ridge+1080, l[1]), (r[0], ridge+1080, r[1]), (r[0], ridge+118, r[1]), (l[0], ridge+118, l[1])]])
            uv = np.array([((.02, .27), (.48, .27), (.48, .73), (.02, .73))])
            orient(q, [(sx, 0, sz)], uv)
            face(q, 6618, (1.04, 1.02, .97), uv)
        box(t, mid, 1.12, 1.12, ridge+1080, ridge+1135, COPING, cream)
        for sx, sz in ((0, -1), (1, 0), (0, 1), (-1, 0)):
            e = np.array([[(t, ridge+1740, mid), (t, ridge+1740, mid), (t+.6*(sx+sz), ridge+1135, mid+.6*(sz-sx)), (t+.6*(sx-sz), ridge+1135, mid+.6*(sz+sx))]])
            face(e, IRON, lead, ((.5, .2), (.5, .2), (.8, .8), (.2, .8)), both=True)
        kit.tube(what, [(t, ridge+1720, mid), (t, ridge+2020, mid)], [16, 9], IRON, (.9, .74, .32), 5, plain=True, room=room)
        kit.tube(what, [(t, ridge+1920+46*sin(e), mid) for e in np.linspace(-pi/2, pi/2, 6)], [max(3, 46*cos(e)) for e in np.linspace(-pi/2, pi/2, 6)], IRON, (1.3, 1.05, .42), 8, plain=True, room=room)
        # The doors stand folded back against the posts, two to a bay. The second bay has none: her open car lives there, and
        # whoever drives it out has never driven it before.
        for x, turns in ((72.02, (1,)), (73.75, (-1,)), (75.5, (1,)), (77.25, (-1, 1)), (78.98, (-1,))):
            for sg in turns:
                a = np.radians(sg*7)
                h, e = np.array([x+sg*.10, front-.05]), np.array([x+sg*.10+sin(a)*.84, front-.05-cos(a)*.84])
                for off in (-.018, .018):
                    p, q = h+[off, 0], e+[off, 0]
                    f = np.array([[(p[0], 1470, p[1]), (q[0], 1470, q[1]), (q[0], 40, q[1]), (p[0], 40, p[1])]])
                    uv = np.array([((.51, .51), (.99, .51), (.99, .99), (.51, .99))])
                    orient(f, [(np.sign(off), 0, 0)], uv)
                    face(f, 6618, (1.05, 1.05, 1.02), uv)
                face([[(h[0]-.018, 1470, h[1]), (h[0]+.018, 1470, h[1]), (e[0]+.018, 1470, e[1]), (e[0]-.018, 1470, e[1])], [(e[0]-.018, 1470, e[1]), (e[0]+.018, 1470, e[1]), (e[0]+.018, 40, e[1]), (e[0]-.018, 40, e[1])]],
                     OAK, (.30, .42, .36), both=True)
        # The board, a bench along the wall with a vice and tins, a rack of tyres, the notice.
        z = front-.47
        face([[(73.9, 2090, z), (77.26, 2090, z), (77.26, 1690, z), (73.9, 1690, z)]], 6618, (1.08, 1.08, 1.04), ((.01, .01), (.99, .01), (.99, .24), (.01, .24)))
        box(75.58, z+.03, 3.44, .05, 1670, 2110, OAK, oak)
        box(75.5, back-.16, 6.6, .30, 330, 372, OAK, (.66, .58, .48))
        for x in (72.4, 74.0, 75.6, 77.2, 78.6):
            box(x, back-.16, .10, .26, 10, 330, OAK, (.56, .49, .41))
        r = Random(1968)
        for x, w, h, c in ((72.7, .16, 150, (.72, .14, .10)), (72.95, .13, 120, (.16, .24, .52)), (73.2, .13, 175, (.80, .66, .16)), (74.6, .34, 90, (.30, .32, .33)), (75.9, .14, 140, (.14, .38, .22)),
                           (76.15, .14, 105, (.86, .84, .78)), (77.7, .3, 130, (.52, .10, .09)), (78.2, .16, 160, (.24, .26, .28))):
            box(x, back-.17+r.uniform(-.03, .03), w, .14, 372, 372+h, 1200, c, plain=True)
        # Behind the bench a wall of planks, limewashed once; tools on their nails, a shelf of tins, two tyres that may still do.
        wall = back-.012
        for a in np.arange(72.0, 79.2, 1.2):
            face([[(a, 1640, wall), (min(a+1.2, x1-.12), 1640, wall), (min(a+1.2, x1-.12), 372, wall), (a, 372, wall)]], OAK, (1.16, 1.14, 1.06), ((0, 0), ((min(a+1.2, x1-.12)-a)/1.2, 0), ((min(a+1.2, x1-.12)-a)/1.2, 1), (0, 1)), ao=.82)
        steel, ash = (.52, .54, .56), (.66, .50, .34)
        for a, b in ((73.35, 74.25), (76.0, 77.0)):                              # boards painted green, so that one sees what is missing
            box((a+b)/2, wall-.02, b-a, .02, 660, 1130, 1200, (.20, .30, .25), plain=True)
        z = wall-.045
        for m, h in enumerate((250, 215, 185, 160, 135)):                        # spanners, by size as they never hang
            x = 73.47+m*.075
            box(x, z, .018, .012, 1080-h, 1070, 1200, steel, plain=True)
            for y in (1070, 1080-h):
                box(x, z, .044, .014, y-16, y+16, 1200, steel, plain=True)
        for x, w in ((73.95, .12), (74.12, .10)):                                # two hammers
            box(x, z, .022, .016, 790, 1070, 1200, ash, plain=True)
            box(x, z, w, .035, 1040, 1085, 1200, steel, plain=True)
        for m in range(6):                                                       # screwdrivers; a saw; a pair of jump leads
            x = 76.1+m*.055
            box(x, z, .024, .02, 985, 1070, 1200, ((.80, .62, .10), (.70, .12, .10), (.12, .22, .50))[m % 3], plain=True)
            box(x, z, .009, .009, 985-60-12*m, 985, 1200, steel, plain=True)
        face([[(76.50, 1060, z), (76.92, 1000, z), (76.92, 960, z), (76.50, 900, z)]], 1200, steel, ((0, 0), (1, 0), (1, 1), (0, 1)), both=True)
        box(76.50, z, .07, .022, 890, 1075, 1200, ash, plain=True)
        for k_, c_ in enumerate(((.62, .10, .09), (.12, .12, .13))):
            kit.tube(what, [(76.12+.30*t_, 770-70*sin(pi*t_)-24*k_, z) for t_ in np.linspace(0, 1, 7)], [7]*7, 1200, c_, 5, plain=True, room=room)
        box(75.12, back-.10, 1.25, .18, 1010, 1032, OAK, (.70, .62, .52))         # the shelf
        for x, w, h, c in ((74.60, .11, 120, (.18, .30, .48)), (74.74, .11, 120, (.18, .30, .48)), (74.90, .09, 85, (.74, .60, .14)), (75.06, .15, 150, (.60, .13, .10)), (75.27, .10, 95, (.82, .80, .74)), (75.42, .12, 135, (.20, .20, .21)), (75.60, .10, 70, (.12, .34, .20))):
            box(x, back-.10, w, .10, 1032, 1032+h, 1200, c, plain=True)
        for x in (72.55, 78.25):                                                 # tyres on their hooks: a ring each, seen from the front
            ring = [(x+.27*cos(e), 1010+.27*S*sin(e), back-.10) for e in np.linspace(0, 2*pi, 15)]
            kit.tube(what, ring, [66]*15, IRON, (.13, .13, .14), 7, plain=True, room=room)
        box(76.62, back-.17, .22, .15, 372, 402, 1200, (.20, .34, .44), plain=True)     # the vice, and a paraffin lamp without paraffin
        box(76.62, back-.17, .08, .10, 402, 470, 1200, (.22, .36, .46), plain=True)
        box(76.62, back-.27, .10, .05, 425, 470, 1200, (.22, .36, .46), plain=True)
        kit.tube(what, [(76.55, 446, back-.33), (76.69, 446, back-.33)], [7, 7], 1200, steel, 5, plain=True, room=room)
        for k in range(3):
            y = 60+k*118
            kit.tube(what, [(78.72, y-52, back-.62), (78.72, y+52, back-.62)], [142, 142], IRON, (.14, .14, .15), 12, cap=True, plain=True, room=room)
        face([[(x1-.12, 1180, 46.9), (x1-.12, 1180, 46.1), (x1-.12, 820, 46.1), (x1-.12, 820, 46.9)]], 6618, (1, 1, .97), ((.515, .255), (.995, .255), (.995, .485), (.515, .485)), both=True, ao=.8)

    def seams(self):
        """Where the country meets what stays, one of the two lies a little higher: the step between them gets a face of
        turf or rock, or one looks through it under the ground. (A survey from above cannot see such a gap: check.py, seams.)"""
        kit, land, k = self.kit, self.land, self.land.keep
        y, l, x0, z0, sc = k['y'], k['l'], int(k['x0']), int(k['z0']), int(k['sc'])
        turf, rock = (3041, 1103, 1106, 6101, 1188), (1189, 1190, 1207, 1208, 1209, 1210)
        cover, n = land.covered(), sc//plan.SUB
        faces = {}
        for i, j in np.argwhere(cover):
            for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                u, v = i+a, j+b
                if not (0 <= u < cover.shape[0] and 0 <= v < cover.shape[1]) or cover[u, v] or land.cut[u, v]:
                    continue
                x, z = plan.X0+u/plan.SUB+.25, plan.Z0+v/plan.SUB+.25                # the middle of the country's cell
                if land.owner_at(x, z) is None or z > 247.9 and x > plan.coast_x(z)-.2:
                    continue
                if a:
                    line = [(plan.X0+(i+(a > 0))/plan.SUB, plan.Z0+j/plan.SUB+q/sc) for q in range(n+1)]
                else:
                    line = [(plan.X0+i/plan.SUB+q/sc, plan.Z0+(j+(b > 0))/plan.SUB) for q in range(n+1)]
                got = []
                for p in line:
                    c, d = int(round((p[0]-x0)*sc)), int(round((p[1]-z0)*sc))
                    if not (0 <= c < y.shape[0] and 0 <= d < y.shape[1]) or y[c, d] > 1e8 or l[c, d] not in turf+rock:
                        break
                    got.append((p, 2560-float(y[c, d]), float(land.h(*p)), int(l[c, d])))
                if len(got) < n+1:
                    continue
                for (p, ka, ma, t), (q, kb, mb, _) in zip(got, got[1:]):
                    if max(abs(ka-ma), abs(kb-mb)) < 4 or min(ka, kb, ma, mb) < plan.SEA-300:
                        continue
                    lift = 3
                    e = [(p[0], max(ka, ma)+lift, p[1]), (q[0], max(kb, mb)+lift, q[1]), (q[0], min(kb, mb)-14, q[1]), (p[0], min(ka, ma)-14, p[1])]
                    s = max(abs(ka-ma), abs(kb-mb))/S
                    faces.setdefault('rock' if t in rock else 'turf', []).append((e, ((0, 0), (1/sc, 0), (1/sc, min(1, s+.02)), (0, min(1, s+.02)))))
        for name, tex, tint in (('turf', 3041, (.52, .62, .40)), ('rock', 1190, (1.15, 1.10, 1.06))):
            if name in faces:
                q, uv = np.array([f[0] for f in faces[name]], float), np.array([f[1] for f in faces[name]], float)
                kit.spread('seams', q, tex, uv, 1., tint, True)
                print('seams:', len(q), 'faces of', name)

    def rim(self):
        """Fences and hedges where the walking ends."""
        z = np.arange(262, 486, 1.6)
        for run in (z[z < 315], z[z > 332]):
            # Keep the old post spacing up to the bend. Then follow the lip to the masonry.
            x = plan.headland(run)-1.5
            line = np.stack([x, run], 1)
            if run[-1] > plan.BEND:
                s = np.r_[0, np.cumsum(np.hypot(*np.diff(line, axis=0).T))]
                u = np.linspace(0, s[-1], int(round(s[-1]/1.7))+1)
                end = u[u < np.interp(plan.BEND, run, s)][-1]
                line = np.vstack([line[s < end], [np.interp(end, s, x), np.interp(end, s, run)]])
                z1 = np.arange(plan.BEND+.5, 488, .5)
                self.kit.rails(np.vstack([line[-1], np.stack([plan.coast_x(z1)-1.45, z1], 1), [149.88, 487.88]]), (.62, .6, .55), 460, 1.7)
            self.kit.rails(line, (.62, .6, .55), 460, 1.7)
        self.kit.hedge([(26.6, 10.8), (10, 10.7), (-20, 10.6), (-47, 10.6)], 900, .5, seed=81)
