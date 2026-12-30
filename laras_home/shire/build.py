"""Take the two old towns, the quays and the old A37 out of the level of Lara's Home and lay the country in their place.

    python -B -I run.py build DATA KEEP.npz EDGE.npz OUT

DATA is the finished level with the city in it (GYM.PHD .TRG .DRV .SRF); OUT gets the four files again and GYM.LND, the
exact floor of the new rooms (src/country_floor.cpp). """
import os
import struct
import sys
from pathlib import Path

import numpy as np
import shapely
from scipy.spatial import cKDTree

import boundaries
import bark
import footing
import noon
import dress
import gate
import hill
import join
import layout
import life
import meshes
import paint
import plan
import survey
import yard
import trg
import trlev
from assetlib.readers import patch_drv_sizes
from meshes import REC, S, SUN_RGB, Y, Heap
from surface_map import SURF_ASPHALT, SURF_COBBLES, SURF_GRASS, SURF_GRAVEL, SURF_SAND, SURF_WATER, pack_srf, unpack_srf, validate_srf

SUB, X0, Z0 = plan.SUB, plan.X0, plan.Z0
TILE = {6606: 1, 6607: 2, 6622: 2, 6608: 4, 6609: 1, 1212: 2}                          # blocks to a picture, 1 for any other
TURF_AMB = np.array([140., 148, 146])                                         # the church green's shadows are blue; the country's are now
GRASS, GRAVEL, SAND, ROCK = 3041, 1103, 1188, 1189
GATE = bool(os.environ.get('TRR_GATE'))                                           # the caves' new entrance (jobs' contract GATE; films/sets/home_gate.py)
OT = dict(grass=1008, gravel=1004, asphalt=1004, stone=1011, sand=1011)
# What lies where, two samples a block: GYM.LND carries it for the map and the horizon.
KIND = dict(grass=0, asphalt=1, track=2, path=3, water=4, sand=5, rock=6, wood=7, hedge=8, plough=9, barley=10, hay=11, house=12, none=255)
WALL = layout.WALL


def door_target(level, sec):
    i = sec[0]
    if not i:
        return None
    while True:
        w = level.floordata[i]
        kind, end = w & 0x1f, w & 0x8000
        if kind == 1:
            return level.floordata[i+1]
        if kind in (2, 3):
            i += 2
        else:
            i += 1
            if kind == 4:
                i += 1
                while not level.floordata[i] & 0x8000:
                    i += 1
                i += 1
        if end:
            return None


def plan_tint(x, z):
    """The turf's colour without the lie of the land (Land.tone): what the garden's lawns run into."""
    k = .5+.30*plan.noise(x/17, z/17, 11)+.20*plan.noise(x/5.3, z/5.3, 12)
    return np.array([.62, .74, .48])+np.array([.18, .10, .06])*np.clip(k*.6, 0, 1)[:, None]


class Land:
    def __init__(self, data, keep, edge):
        self.data = Path(data)
        self.level, self.hd = trlev.read_level(self.data/'GYM.PHD'), trg.read_trg(self.data/'GYM.TRG', False)
        if len(self.level.rooms) != 254 or len(self.hd['rooms']) != 255:
            raise SystemExit('expected the level with the city')
        self.old = [(r.nx, r.nz) for r in self.level.rooms]
        self.was = list(self.level.rooms)
        trg.append_pictures(self.hd, [i for i in sorted(paint.NAMES) if i not in self.hd['ids']])
        self.heap = Heap(self.hd)
        self.keep, self.edge = np.load(keep), np.load(edge)
        self.f = plan.solve(self.keep, self.edge)
        self.f.h = np.rint(self.f.h)
        self.plots, self.owner = layout.plots(), layout.owners()
        self.new = {}
        self.pictures()
        self.kind = np.zeros(self.f.h.shape, 'u1')
        self.spans = []
        self.bars = {}                                                       # {block: height over the ground of something in the way}
        self.floors = {}                                                     # {block: floor height given by hand}
        self.tar = []                                                        # of these: laid with tar
        self.shade, self.lines, self.pave = [], [], []                       # crowns, hedges and paving, for the light and the turf

    def pictures(self, more=()):
        ids = self.hd['ids']
        self.layers = {t: i+1 for i, t in enumerate(ids)}

    # ------------------------------------------------------------------------------------------ geometry of the field
    def h(self, x, z):
        """The field between its samples, as the engine reads it."""
        x, z = (np.asarray(x, float)-X0)*SUB, (np.asarray(z, float)-Z0)*SUB
        i, j = np.clip(np.floor(x).astype(int), 0, self.f.h.shape[0]-2), np.clip(np.floor(z).astype(int), 0, self.f.h.shape[1]-2)
        a, b, H = x-i, z-j, self.f.h
        return (H[i, j]*(1-a)+H[i+1, j]*a)*(1-b)+(H[i, j+1]*(1-a)+H[i+1, j+1]*a)*b

    def normal(self, x, z):
        d = .5
        gx = (self.h(np.asarray(x)+d, z)-self.h(np.asarray(x)-d, z))/(2*d*S)
        gz = (self.h(x, np.asarray(z)+d)-self.h(x, np.asarray(z)-d))/(2*d*S)
        return np.stack([-gx, -np.ones_like(gx), -gz], -1)

    def points(self, x, z, up=0.):
        return np.stack([np.asarray(x, float)*S, Y-self.h(x, z)-up, np.asarray(z, float)*S], -1)

    def mesh(self, r):
        if r not in self.new:
            self.new[r] = meshes.Room(self.level.rooms[r], self.layers)
        return self.new[r]

    def old_floor(self, x, z):
        """The old level's floor there, in steps over the street."""
        for q in self.was[119:layout.CITY]:
            a, b = x-q.x//S, z-q.z//S
            if 0 < a < q.nx-1 and 0 < b < q.nz-1 and q.sectors[a*q.nz+b][3] != -127:
                return 10-q.sectors[a*q.nz+b][3]

    # ------------------------------------------------------------------------------------------ rooms
    def rooms(self):
        L = self.level
        for r in self.plots:
            if r >= len(L.rooms):
                raise ValueError(r)
        for r in range(layout.CITY):
            if r in layout.KEEP:
                continue
            q = trlev.Room()
            if r in self.plots:
                x0, z0, x1, z1 = self.plots[r]
                q.yt, q.yb, q.flags, q.ambient = layout.SKY, layout.BED_Y, 0x100, 4400
            elif r == layout.WINGS:
                x0, z0, x1, z1 = 4, 56, 10, 62
                q.yt, q.yb, q.flags, q.ambient = 12288-2048, 12288, 0, 4400
            else:
                x0, z0, x1, z1 = 4, 50, 5, 51
                q.yt, q.yb, q.flags, q.ambient = 12288-1024, 12288, 0, 4400
            q.x, q.z, q.nx, q.nz, q.alt = (x0-1)*S, (z0-1)*S, x1-x0+2, z1-z0+2, -1
            for k in 'verts quads tris sprites portals statics lights sectors vattr vlight2'.split():
                setattr(q, k, [])
            q.sectors = [list(WALL) for _ in range(q.nx*q.nz)]
            if r == layout.WINGS:
                for a in range(1, 7):
                    for b in range(1, 7):
                        q.sectors[a*q.nz+b] = [0, 65535, 255, 48, 255, 40]
            L.rooms[r] = q

    def sector(self, r, x, z):
        q = self.level.rooms[r]
        return q.sectors[(x-q.x//S)*q.nz+z-q.z//S]

    def walkable(self):
        """Blocks of the country one can stand on."""
        ok = {}
        for (x, z), r in self.owner.items():
            c = self.f.h[(x-X0)*SUB:(x-X0)*SUB+3, (z-Z0)*SUB:(z-Z0)*SUB+3]
            low = c.min()
            cover = self.cover[(x-X0)*SUB:(x-X0)*SUB+2, (z-Z0)*SUB:(z-Z0)*SUB+2]
            edge = plan.coast_x(z+.5)-.6 if z > 247 else 1e6
            if z >= plan.BEND:
                edge = max(plan.WALL_X, edge)
            if cover.all() and x < 71 or low < plan.SEA-230 or x+1 > edge:
                continue
            ok[x, z] = r
        return ok

    def ground_sectors(self):
        self.walk = self.walkable()
        # Nothing that stands beside a road may close a block the road runs through.
        for n, w in [('a37', None)]+[(k, v[0]) for k, v in plan.LANES.items()]:
            for b in [b for b in self.bars if b not in self.floors]:
                d, i = plan.along(n, b[0]+.5, b[1]+.5)
                if d[0] < (float(plan.road_half(i[0])) if w is None else w)+.6:
                    del self.bars[b]
        for (x, z), r in self.walk.items():
            top = self.floors.get((x, z))
            if top is None:
                top = float(self.h(x+.5, z+.5))+self.bars.get((x, z), 0)
            self.sector(r, x, z)[:] = [0, 65535, 255, 10-int(round(top/256)), 255, layout.SKY//256]

    def doors(self):
        L, fds = self.level, {}

        def door(sec, r):
            if r not in fds:
                fds[r] = len(L.floordata)
                L.floordata.extend([0x8001, r])
            sec[:] = [fds[r], 65535, 255, -127, 255, -127]
        # What stays: its doors into the towns become doors into the country where there is ground behind them.
        opened = 0
        gate = {}
        for i in layout.KEEP:
            q = L.rooms[i]
            if i == layout.CITY:
                continue
            for a in range(q.nx):
                for b in range(q.nz):
                    s = q.sectors[a*q.nz+b]
                    t = door_target(L, s)
                    if t is None or t in layout.KEEP:
                        continue
                    x, z = q.x//S+a, q.z//S+b
                    s[:] = list(WALL)
                    if (x, z) in self.walk:
                        door(s, self.walk[x, z])
                        opened += 1
                        gate[x, z] = i
        # The beach's own blocks behind the old promenade belong to the country's height field as well.
        n = m = 0
        solid = {}
        for i in layout.KEEP:
            q = L.rooms[i]
            if not q.flags & 256 or i == layout.CITY:
                continue
            for a in range(1, q.nx-1):
                for b in range(1, q.nz-1):
                    if q.sectors[a*q.nz+b][3] != -127:
                        solid.setdefault((q.x//S+a, q.z//S+b), i)
        self.solid = solid
        for r, (x0, z0, x1, z1) in self.plots.items():
            for x, z, u, v in ([(x, z0-1, x, z0) for x in range(x0, x1)]+[(x, z1, x, z1-1) for x in range(x0, x1)] +
                               [(x0-1, z, x0, z) for z in range(z0, z1)]+[(x1, z, x1-1, z) for z in range(z0, z1)]):
                if (u, v) not in self.walk:
                    continue
                t = self.walk.get((x, z))
                if t is not None:
                    door(self.sector(r, x, z), t)
                    n += 1
                    continue
                i = solid.get((x, z))
                if i is None:
                    continue
                q = L.rooms[i]
                back = q.sectors[(u-q.x//S)*q.nz+v-q.z//S] if 0 <= u-q.x//S < q.nx and 0 <= v-q.z//S < q.nz else None
                if back is not None and (door_target(L, back) == r or i in self.beach and back[3] == -127):
                    door(self.sector(r, x, z), i)
                    door(back, r)
                    m += 1
        # Kingsmere: its first row and our last.
        c, k = L.rooms[layout.CITY], 0
        for x in range(-179, 332):
            s = c.sectors[(x-c.x//S)*c.nz]
            s[:] = list(WALL)
        for x in range(-48, 162):
            inner = c.sectors[(x-c.x//S)*c.nz+1]
            if (x, 487) in self.walk and inner[3] != -127 and inner[2] == 255:
                r = self.walk[x, 487]
                door(c.sectors[(x-c.x//S)*c.nz], r)
                door(self.sector(r, x, 488), layout.CITY)
                k += 1
        print(f'doors: {opened} of what stays led into the towns and lead into the country, {n} inside it, {m} to its old neighbours, {k} to Kingsmere')

    beach = (144, 153, 162, 171)

    def beach_sectors(self):
        """The strip where the promenade was, and the sands, take their steps from the field; the exact height is GYM.LND's."""
        # The end of the old pier is trimmed from the sea picture below.
        # Drop its isolated dry sectors too, keeping the sea doors intact.
        sea = self.level.rooms[145]
        for i, sector in enumerate(sea.sectors):
            a, b = divmod(i, sea.nz)
            if (sea.x//S+a < 200 and sea.z//S+b < 157 and sector[3] == Y//256
                    and not sector[0] and sector[2] == sector[4] == 255):
                sector[:] = layout.WALL
        for i in self.beach:
            q = self.level.rooms[i]
            x0, z0 = q.x//S, q.z//S
            for a in range(1, q.nx-1):
                for b in range(1, q.nz-1):
                    x, z = x0+a, z0+b
                    s = q.sectors[a*q.nz+b]
                    c = self.f.h[(x-X0)*SUB:(x-X0)*SUB+3, (z-Z0)*SUB:(z-Z0)*SUB+3]
                    s[:] = [0, 65535, 255, 10-int(round(float(self.h(x+.5, z+.5))/256)), 255, layout.SKY//256] if c.min() > plan.SEA-230 else list(WALL)

    green = (180, 181, 182, 183)                                              # the green under the church: its drawn slopes become its floor

    def portals(self):
        from country import Country
        L = self.level
        for i in layout.KEEP:
            L.rooms[i].portals = [p for p in L.rooms[i].portals if p['room'] in layout.KEEP]
        box = {r: b for r, b in self.plots.items()}
        for i in layout.KEEP:
            q = L.rooms[i]
            if q.flags & 256 and i not in (layout.CITY, layout.WATER) and i >= 32:
                box[i] = q.x//S+1, q.z//S+1, q.x//S+q.nx-1, q.z//S+q.nz-1
        n = 0
        names = sorted(box)
        for a in names:
            for b in names:
                if a >= b or a not in self.plots and b not in self.plots:
                    continue
                for i, j in ((a, b), (b, a)):
                    x0, z0, x1, z1 = box[i]
                    u0, v0, u1, v1 = box[j]
                    if x1 == u0 and max(z0, v0) < min(z1, v1):
                        at, lo, hi, sides = x1, max(z0, v0), min(z1, v1), 'EW'
                    elif z1 == v0 and max(x0, u0) < min(x1, u1):
                        at, lo, hi, sides = z1, max(x0, u0), min(x1, u1), 'NS'
                    else:
                        continue
                    for one, two, side in ((i, j, sides[0]), (j, i, sides[1])):
                        Country.portal(L.rooms[one], two, side, at*S, lo*S, hi*S, -24576, layout.BED_Y)
                        n += 1
        for q in L.rooms:
            for p in q.portals:
                p['verts'] = [tuple(min(32767, a) for a in v) for v in p['verts']]
        print(n, 'portals')

    # ------------------------------------------------------------------------------------------ ground
    def tone(self, x, z):
        """The colour of the turf: the church green's, in slow waves, drier on the tops, darker in the hollows; and each
        field its own, as the farmer left it."""
        n = plan.noise
        k = .5+.30*n(x/17, z/17, 11)+.20*n(x/5.3, z/5.3, 12)
        h = self.f.h
        from scipy import ndimage
        dip = np.clip((ndimage.gaussian_filter(h, 14)-h)/900, -.6, 1)                 # over nothing: the hollows
        top = np.clip((h-2200)/5200, 0, 1)
        a, b = np.array([.62, .74, .48]), np.array([.80, .84, .54])
        t = a+(b-a)*np.clip(k*.6+top*.5-dip*.5, 0, 1)[..., None]
        t = t*(1-.16*np.clip(dip, 0, 1))[..., None]
        crop = np.zeros(h.shape, 'u1')
        crop[:-1, :-1] = self.crop
        for c, tint in ((13, (1.03, 1.02, .95)), (11, (1.25, 1.12, 1.45)), (9, (1.15, 1.05, 1.5)), (10, (1.05, 1.0, 1.4))):
            t = np.where((crop == c)[..., None], t*tint, t)
        return t

    def light(self):
        """How much sun and sky the turf gets under crowns and beside hedges (the garden's trees have such shadows too)."""
        X, Z = plan.grid()
        sun, sky = np.ones(X.shape), np.ones(X.shape)
        for x, z, h, rad, dark in self.shade:
            for (cx, cz, r, k, a) in ((x-.75*h, z+.66*h, rad, dark, sun), (x, z, rad*1.15, .24, sky)):
                i0, i1 = (int((q-X0)*SUB) for q in (cx-r*1.5, cx+r*1.5+1))
                j0, j1 = (int((q-Z0)*SUB) for q in (cz-r*1.5, cz+r*1.5+1))
                i0, j0 = max(0, i0), max(0, j0)
                u, v = X[i0:i1, j0:j1], Z[i0:i1, j0:j1]
                d = np.hypot(u-cx, v-cz)/r*(1+.22*plan.noise(u*1.3, v*1.3, 51))
                a[i0:i1, j0:j1] *= 1-k*(1-plan.ease((d-.55)/.75))
        pts = np.concatenate([p for _, p in self.lines]) if self.lines else np.zeros((1, 2))
        d = cKDTree(pts).query(np.stack([X.ravel(), Z.ravel()], 1), distance_upper_bound=3)[0].reshape(X.shape)
        sky *= 1-.30*(1-plan.ease((d-.3)/1.1))
        d = cKDTree(pts+[-.55, .48]).query(np.stack([X.ravel(), Z.ravel()], 1), distance_upper_bound=3)[0].reshape(X.shape)
        sun *= 1-.45*(1-plan.ease((d-.35)/.7))
        return sun, sky

    def covered(self):
        """Quarter blocks (centres of the field's cells) where the ground of what stays lies."""
        k = self.keep
        y, x0, z0, sc = k['y'], int(k['x0']), int(k['z0']), int(k['sc'])
        out = np.zeros((self.f.h.shape[0]-1, self.f.h.shape[1]-1), bool)
        c = y[1::2, 1::2] < 1e8                                                      # odd samples are cell centres
        a, b = (x0-X0)*SUB, (z0-Z0)*SUB
        n, m = min(c.shape[0], out.shape[0]-a), min(c.shape[1], out.shape[1]-b)
        out[a:a+n, b:b+m] = c[:n, :m]
        cx, cz = np.arange(out.shape[0])/SUB+X0+.25, np.arange(out.shape[1])/SUB+Z0+.25
        gone = (cx[:, None] < 174) & (cz[None] > 129) | (cx[:, None] < 70) & (cz[None] > 66.9) | (cx[:, None] < 100) & (cx[:, None] > 71) & (cz[None] > 76)
        return out & ~gone

    def ground(self):
        """The turf of every room, half a block to a quad, sewn onto the coast's edge; the road's bed lies lower under its tar."""
        cover = self.cover = self.covered()
        X, Z = plan.grid()
        d, i = plan.along('a37', X, Z)
        d = (d-plan.road_half(i)+plan.ROAD).reshape(X.shape)                      # as if it were as wide all the way
        self.d37 = d
        sun, sky = self.light()
        sink = 64*np.clip((plan.ROAD-.12-d)/.45, 0, 1)
        for n in ('coast', 'farm', 'mill', 'orchard', 'light', 'ridge'):
            e, _ = plan.along(n, X, Z)
            sink = np.maximum(sink, 40*np.clip((plan.LANES[n][0]-.12-e.reshape(X.shape))/.45, 0, 1))
        for p in self.pave:
            sink = np.maximum(sink, 40*shapely.contains(p.buffer(-.2), shapely.points(X.ravel(), Z.ravel())).reshape(X.shape))
        H = self.f.h-sink
        diagonal = np.zeros(H.shape, bool)
        nor = self.normal(X, Z)
        tone = self.tone(X, Z)
        edge = plan.coast_x((np.arange(X.shape[1]))/SUB+Z0)
        chunks = dict(self.plots)
        for i in self.beach:                                                     # where the promenade was
            q = self.level.rooms[i]
            chunks[i] = q.x//S+1, q.z//S+1, 174, q.z//S+q.nz-1
        # A far edge at +32768 is stored at +32767. Both neighbours must
        # use that same world point, including the corners of shorter rooms.
        ends = set()
        for r, (x0, z0, x1, z1) in chunks.items():
            if z1*S-self.level.rooms[r].z == 32768:
                ends.update((i, z1*SUB) for i in range(x0*SUB, x1*SUB+1))

        def seam(x, z):
            return z*S-int((round(x*SUB), round(z*SUB)) in ends)

        for r, (x0, z0, x1, z1) in chunks.items():
            b = self.new[r] if r in self.new else self.new.setdefault(r, meshes.Room(self.level.rooms[r], self.layers))
            i0, i1, j0, j1 = (x0-X0)*SUB, (x1-X0)*SUB, (z0-Z0)*SUB, (z1-Z0)*SUB
            parts = {}
            for j in range(j0, j1):
                cliff = Z[0, j] >= 247.9 and r not in self.beach
                e = [int(round((edge[j+k]-X0)*SUB)) if cliff else 10**6 for k in (0, 1)]
                for i in range(i0, i1):
                    if cover[i, j] or i >= max(e) or self.cut[i, j]:
                        continue
                    ring = [(i, j), (i+1, j), (i+1, j+1), (i, j+1)]
                    ring = [(min(a, e[b-j]), b) for a, b in ring]                    # the last posts of a row stand on the edge itself
                    ring = [q for k, q in enumerate(ring) if q != ring[k-1]]
                    if len(ring) < 3:
                        continue
                    tex = int(self.tex[i, j])
                    P, N, U, T, L, A, tri = parts.setdefault(tex, ([], [], [], [], [], [], []))
                    base, tile, turn = len(P), TILE.get(tex, 1), self.turn[i, j]
                    ox, oz = i//(2*tile)*2*tile, j//(2*tile)*2*tile
                    for a, c in ring:
                        x, z = X[a, 0], Z[0, c]
                        if a == e[c-j]:
                            x = edge[c]
                        P.append((x*S, Y-H[a, c], z*S-int((a+X0*SUB, c+Z0*SUB) in ends)))
                        N.append(nor[a, c])
                        u, v = min(1., (x-X[ox, 0])/tile), min(1., (z-Z[0, oz])/tile)
                        U.append((v, u) if turn else (u, v))
                        T.append(tone[a, c]); L.append(sun[a, c]); A.append(sky[a, c])
                    if len(ring) == 4 and i+1 < min(e) and not sink[i:i+2, j:j+2].any():
                        diagonal[i, j] = True
                    if len(ring) == 4 and (i+j) & 1:
                        tri += [base, base+3, base+1, base+1, base+3, base+2]
                    else:
                        for k in range(1, len(ring)-1):
                            tri += [base, base+k+1, base+k]
            for tex, (P, N, U, T, L, A, tri) in parts.items():
                t = np.array(T)
                if tex == SAND:                                                     # the old sands lie in their own shade: ours run into it
                    e = np.clip((np.array(P)[:, 0]/S-170)/4, 0, 1)
                    t = np.array([.98, .95, .86])*(1-e)[:, None]+np.array([1.03, 1.0, .92])*e[:, None]
                    L, A = np.array(L)*(1-e)**2, np.array(A)*(.80+.0*e)
                if tex == ROCK:
                    t = np.array([1.25, 1.18, 1.14])
                if tex == 6609:
                    t = np.where((np.array(P)[:, 1] > Y+1700)[:, None], [.92, .9, .84], [.62, .62, .56])   # wet in the brook, dry on the shore
                b.tris(np.array(P), np.array(N), np.clip(U, 0, 1), tri, tex, t, np.array(L), np.array(A), amb=TURF_AMB)
        self.diag = np.packbits(diagonal, bitorder='little').tobytes()
        # The classic picture: a quad a block.
        for r, (x0, z0, x1, z1) in chunks.items():
            for x in range(x0, x1):
                for z in range(z0, z1):
                    i, j = (x-X0)*SUB, (z-Z0)*SUB
                    if cover[i:i+2, j:j+2].all() or z > 247 and x+1 > min(edge[j], edge[j+2]) or self.f.h[i:i+3, j:j+3].max() < plan.SEA-900:
                        continue
                    if max(self.d37[i, j], self.d37[i+2, j], self.d37[i, j+2], self.d37[i+2, j+2]) < plan.ROAD-.08:
                        continue                                             # the road's own strips cover it
                    self.new[r].classic.append(([(x*S, Y-self.f.h[i, j+2], seam(x, z+1)), ((x+1)*S, Y-self.f.h[i+2, j+2], seam(x+1, z+1)),
                                                 ((x+1)*S, Y-self.f.h[i+2, j], seam(x+1, z)), (x*S, Y-self.f.h[i, j], seam(x, z))],
                                                OT['grass'], {9: 5200, 10: 2900, 11: 3000}.get(int(self.crop[i, j]), 3700)))
        # The roads lie on it in strips of their own, so that their edges run along the bends and not along the blocks.
        for name, half, light in [('a37', plan.ROAD, 5400)]+[(n, w, 5200 if what == 'lane' else 2500) for n, (w, what, _) in plan.LANES.items()]:
            c = plan.curve(name, .5)[::2]
            t = np.gradient(c, axis=0); t /= np.hypot(*t.T)[:, None]
            side = np.stack([t[:, 1], -t[:, 0]], 1)
            for k in range(len(c)-1):
                m = (c[k]+c[k+1])/2
                r = self.owner_at(*m)
                if r is None or r not in self.new:
                    continue
                n = 2 if half > 1.2 else 1
                for a, b in zip(np.linspace(-half, half, n+1), np.linspace(-half, half, n+1)[1:]):
                    wide = [float(plan.road_half(e, .5))/plan.ROAD if name == 'a37' else 1. for e in (2*k+2, 2*k)]
                    q = [c[k+1]+side[k+1]*a*wide[0], c[k+1]+side[k+1]*b*wide[0], c[k]+side[k]*b*wide[1], c[k]+side[k]*a*wide[1]]
                    e = np.array(q)
                    o = self.level.rooms[r]
                    if (e[:, 0].max()*S-o.x > 32760) or (e[:, 1].max()*S-o.z > 32760):
                        continue
                    self.new[r].classic.append(([(x*S, Y-float(self.h(x, z))-22, z*S) for x, z in q], OT['asphalt'], light))

    def owner_at(self, x, z):
        r = self.owner.get((int(np.floor(x)), int(np.floor(z))))
        if r is None:
            for i in self.beach:
                q = self.level.rooms[i]
                if q.x//S+1 <= x < q.x//S+q.nx-1 and q.z//S+1 <= z < q.z//S+q.nz-1:
                    return i
        return r

    def ribbon(self, name, o0, o1, tex, tile, up=0., tint=(1., 1, 1), u=(0., 1.), step=.5, across=4, s0=0., s1=None, pick=None, leaf=False, wide=None):
        """A strip along a line between two offsets (blocks, right of the way is positive), lying on the field. Each piece goes
        to the room its middle lies in. pick(k): the picture for tile k. wide, where the A37 grows wider: None keeps the
        offsets, 'edge' moves them out with its edge, 'fill' spreads what lies beyond the old edge up to the new one."""
        c = plan.curve(name, step)
        s = np.arange(len(c))*step
        t = np.gradient(c, axis=0)
        t /= np.hypot(*t.T)[:, None]
        side = np.stack([t[:, 1], -t[:, 0]], 1)
        off = np.linspace(o0, o1, across+1)
        more = plan.road_half(np.arange(len(c)), step)-plan.ROAD if name == 'a37' and wide else np.zeros(len(c))

        def out(k, o):
            return c[k]+side[k]*(o+np.sign(o)*more[k] if wide == 'edge' else np.sign(o)*(plan.ROAD+more[k]*(abs(o)-plan.ROAD)) if wide else o)
        lat = np.linspace(u[0], u[1], across+1)
        per = int(round(tile/step))
        by = {}
        for k in range(len(c)-1):
            if s[k] < s0-1e-6 or s1 is not None and s[k+1] > s1+1e-6:
                continue
            # A room's points may lie far out on its low side, on its high side only one block.
            ends = np.stack([out(e, o) for e in (k, k+1) for o in (o0, o1)])
            r = self.owner_at(*(ends.max(0)+.001))
            r = self.owner_at(*((c[k]+c[k+1])/2)) if r is None else r
            if r is not None:
                by.setdefault((r, pick(k//per) if pick else tex), []).append(k)
        for (r, picture), ks in by.items():
            if r not in self.new:
                self.new[r] = meshes.Room(self.level.rooms[r], self.layers)
            P, U, tri = [], [], []
            for k in ks:
                base = len(P)
                for e in (0, 1):
                    for a in range(across+1):
                        P.append(out(k+e, off[a]))
                        U.append((lat[a], ((k % per)+e)/per))
                for a in range(across):
                    q = base+a
                    tri += [q, q+1, q+across+2, q, q+across+2, q+across+1]
            P = np.array(P)
            low = 9*plan.ease((P[:, 1]-481)/6.5) if name == 'a37' else 0            # Kingsway's tar begins without a step
            p = self.points(P[:, 0], P[:, 1], up-low)
            n = self.normal(P[:, 0], P[:, 1])
            tri = np.array(tri).reshape(-1, 3)
            up_ = np.cross(p[tri[:, 1]]-p[tri[:, 0]], p[tri[:, 2]]-p[tri[:, 0]])[:, 1]
            tri[up_ < 0] = tri[up_ < 0][:, ::-1]
            self.new[r].tris(p, n, np.array(U), tri, picture, np.array(tint), sway=np.zeros(len(P)) if leaf else None)

    def sea(self):
        """The water off the new shore: the old rooms' sheets of sea stay where they were."""
        for r in (138, 139, 140):
            q = self.was[r]
            for rec in REC.iter_unpack(self.hd['rooms'][r]['r44']):
                if rec[0] != 1 or not rec[10]:
                    continue
                t = self.heap.ix[rec[9]:rec[9]+rec[10]].reshape(-1, 3)
                p = self.heap.pos[t].astype(float)+[q.x, 0, q.z]
                c = p.mean(1)/S
                t = t[(c[:, 0] > 150) & (c[:, 2] > 128)]
                if len(t):
                    u, inv = np.unique(t, return_inverse=True)
                    v = self.heap.vertices(u)
                    room = self.mesh(139 if r == 138 else r)
                    w = self.heap.pos[u].astype(float)+[q.x, 0, q.z]-[room.r.x, 0, room.r.z]
                    v['p'][:, :3] = w
                    room.add(rec[:5], v, inv.ravel())

    # ------------------------------------------------------------------------------------------ what stays, trimmed
    def trimmed(self, i, p, tex):
        """Triangles (n, 3, 3 level units) of a kept room that belonged to the towns."""
        x, z = p[..., 0]/S, p[..., 2]/S
        cx, cz = x.mean(1), z.mean(1)
        gone = np.zeros(len(p), bool)
        if i in hill.STONE:
            tex = np.where(tex == hill.ROCK, 72, tex)                                   # old rock, by its old name (hill.one_stone)
        if 24 <= i < 76:
            gone |= (cz > 67.02) & (cx < 71)
            gone |= (cx < 26.98) & (i >= 32)
        if i in (77, 78, 79, 81, 82, 83, 84, 85):
            gone |= cz > 80.02
            gone |= (cz > 76.02) & (cx < 100) & (z.min(1) > 75.98) & (tex == GRASS)        # the garden's outer bank is the country's now
        if i in (76, 77, 81):                                                       # the striped pergola makes room for the coach house (sights.py)
            up = Y-p[..., 1].max(1)
            shed = (cx > 71.8) & (cx < 79.3) & (cz > 45.3) & (z.max(1) < 48.75)
            gone |= shed & np.isin(tex, (1128, 1153)) | shed & (z.max(1) < 48.4) & np.isin(tex, (3034, 3037))
            gone |= shed & (tex == 3037) & ((x.max(1) < 72.02) | (x.min(1) > 78.98))           # its side walls would stand through the roof
        if i == 91:                                                                 # three old settings on the hill's forecourt: a wooden hall before the gateway
            low = p[..., 1].min(1) > -21.95*S                                       # to the caves, a roofless ruin before the tower's door, a deck with plants where the ramp ends
            gone |= (x.min(1) > 160.8) & (x.max(1) < 167) & (z.min(1) > 34.2) & (z.max(1) < 37.7) & (p[..., 1].max(1) < -18.9*S) & np.isin(tex, (275, 288, 305, 326, 337, 349, 350, 351, 352, 7000, 7510))
            gone |= (cx > 157) & (cx < 162.6) & (cz > 34.2) & (cz < 37.8) & low & ((tex == 6458) | (tex >= 6467) & (tex <= 6473))
            gone |= (x.min(1) > 151) & (x.max(1) < 156.05) & (z.min(1) > 34.7) & (z.max(1) < 37.3) & low & np.isin(tex, (1196, 1197, 1208, 6487, 6488, 6489, 6490, 6491, 6492))
        if GATE:
            gone |= hill.gone(i, p, tex)
        if i == 89 and GATE:                                                        # a shaft of clay, twelve metres, with nothing on it, over the headland's garden
            gone |= (tex == 275) & (cx > 164.8) & (cx < 167.6) & (cz > 67.3) & (cz < 69.8) & (p[..., 1].mean(1) < -6720)
        if i == 91 and GATE:                                                        # the caves' gateway as laras_home/films/sets/home_gate.py builds it: here only its snow
            up, cy = -19-p[..., 1].max(1)/S, -19-p[..., 1].mean(1)/S
            floor = (up < .03) & (p[..., 1].max(1)-p[..., 1].min(1) < 8)
            stone = np.isin(tex, (64, 66, 72, 73, 74, 82, 100, 101, 102, 104, 107, 111, 112, 113))
            gone |= stone & ~floor & (cx > 151.2) & (cx < 168.05) & (cz > 32.98) & (cz < 34.7) & (cy < 6.1)      # the front of the cliff, rows 33 and 34
            gone |= ~floor & (cx > 148.95) & (cx < 163.1) & (cz > 37.95) & (cz < 39.02) & (up > -.02)             # the parapet
            gone |= np.isin(tex, (82, 72, 73, 64)) & ~floor & (cx > 165.95) & (cx < 168.05) & (cz > 33.9) & (cz < 39.02) & (up > -.02)      # the walls of snow in the east
            gone |= (tex == 223) & (cz > 36.7) & (cz < 37.6)                                                      # the four columns
        if i in (180, 181, 182, 183):
            gone |= (cx < 99.98) | (cz > 128.02)
        if i in (184, 185):
            gone |= (cz > 128.02) | (z.min(1) > 127.9) & (cx > 150)
        if i in self.beach:
            ground = np.isin(tex, (1188, GRASS, ROCK, 1190))
            gone |= (cx < 171.02) | (z.max(1) > 248.02) | ground & (cx < 174) & (p[..., 1].max(1) < 5000)
            gone |= ~ground & (cx < 175) & (p[..., 1].min(1) < 5100)                # palms, posts and the last of the promenade
        if i in (145, 154, 163, 172):
            gone |= (cz < 157) & (cx < 200) & (p[..., 1].max(1) < 6200) & (tex != 1183) & (tex != 1184) & (tex != 1185) & (tex != 1186) & (tex != 1187)   # the end of the pier
        return gone

    def lychgate(self):
        """The paving of the church's lower path rises to the lane it meets now (plan.lych)."""
        q, ids = self.level.rooms[180], np.array([0]+self.hd['ids']+[0]*8)
        for rec in REC.iter_unpack(self.hd['rooms'][180]['r44']):
            i = np.unique(self.heap.ix[rec[5]:rec[5]+rec[6]])
            p = self.heap.pos[i].astype(float)+[q.x, 0, q.z]
            x, z = p[:, 0]/S, p[:, 2]/S
            on = (ids[self.heap.layer[i]] == 6101) & (x < plan.LYCH[1]) & (z > 98.99) & (z < 101.01)
            self.heap.pos[i[on], 1] = np.rint(Y-plan.lych(x[on]))
        up = len(self.level.floordata)
        self.level.floordata.extend([0x8002, 1])                                        # a step of 256 a block, up to the east
        for x in range(100, 105):
            for z in (99, 100):
                q.sectors[(x-q.x//S)*q.nz+z-q.z//S] = [up, 65535, 255, 10-int(plan.lych(x+1))//256, 255, q.sectors[(x-q.x//S)*q.nz+z-q.z//S][5]]
        for k, v in enumerate(q.verts):
            x, z = (v[0]+q.x)/S, (v[2]+q.z)/S
            if x < plan.LYCH[1] and 98.99 < z < 101.01 and abs((Y-v[1])-(x-100)*512) < 40:
                q.verts[k] = (v[0], int(Y-plan.lych(x)), *v[2:])

    def forecourt(self):
        """A strip of hedge lay flat across the gravel before the coach house, in the dark of a hedge that is not there."""
        q, ids = self.level.rooms[77], np.array([0]+self.hd['ids']+[0]*8)
        i = np.unique(np.concatenate([self.heap.ix[rec[5]:rec[5]+rec[6]] for rec in REC.iter_unpack(self.hd['rooms'][77]['r44']) if rec[6]]))
        p, tex, d = self.heap.pos[i].astype(float)+[q.x, 0, q.z], ids[self.heap.layer[i]], self.heap.raw.view(trg._DISK)
        flat = (abs(p[:, 1]-Y) < 4) & (p[:, 0] > 74.9*S) & (p[:, 2] > 37.9*S) & (p[:, 2] < 44.1*S)
        strip, gravel = i[flat & (tex == 1113)], i[flat & (tex == 1103)]
        self.heap.layer[strip] = self.heap.layer[gravel[0]]
        d['n'][strip, 3], d['p'][strip, 3] = d['n'][gravel[0], 3], d['p'][gravel[0], 3]         # the picture's number, low and high byte
        for r, x in ((77, 71), (81, 79)):                                            # the lean-tos of the coach house are solid
            q = self.level.rooms[r]
            for z in range(45, 49):
                q.sectors[(x-q.x//S)*q.nz+z-q.z//S][3] = 5
        side = i[flat & (tex == 1103) & (abs(p[:, 0]-75*S) < 4)]                             # the tree's shadow runs out across it
        at = self.heap.pos[strip].astype(float)+[q.x, 0, q.z]
        near = d['l'][side, :3].astype(float)[abs(at[:, 2][:, None]-(self.heap.pos[side, 2].astype(float)+q.z)).argmin(1)]
        k = np.clip(at[:, :1]/S-75, 0, 1)
        d['l'][strip, :3], d['c'][strip, :3] = np.rint(near*(1-k)+SUN_RGB*k), (106, 109, 115)

    def garden(self):
        """The lawns inside the gate were lit a yellower green than any field: along the drive, well before the hedge, they
        turn into the country's."""
        ids = np.array([0]+self.hd['ids']+[0]*8)
        d = self.heap.raw.view(trg._DISK)
        for r in (79, 81, 82):
            q = self.level.rooms[r]
            for rec in REC.iter_unpack(self.hd['rooms'][r]['r44']):
                if rec[0] or not rec[6]:
                    continue
                i = np.unique(self.heap.ix[rec[5]:rec[5]+rec[6]])
                i = i[ids[self.heap.layer[i]] == GRASS]
                at = self.heap.pos[i].astype(float)
                x, z = (at[:, 0]+q.x)/S, (at[:, 2]+q.z)/S
                k = (plan.ease((z-44)/22)*(1-plan.ease((x-91)/12)))[:, None]
                t = plan_tint(x, z)
                for part, full in (('l', t*.93), ('c', t*TURF_AMB/[137., 132.7, 133.4])):       # to 110 118 62 and 88 107 68, as outside
                    v = d[part][i, :3].astype(float)
                    d[part][i, :3] = np.clip(np.rint(v*(1-k)+v*full*k), 0, 255)

    def write(self, out):
        out = Path(out)
        out.mkdir(parents=True, exist_ok=True)
        L, hd, heap = self.level, self.hd, self.heap
        ids = np.array([0]+hd['ids']+[0]*8)
        order = [24*sum(a*b for a, b in self.old[:r]) for r in range(len(self.old)+1)]
        amb = [hd['amb'][a:b] for a, b in zip(order, order[1:])]
        sample = amb[200][24*(self.old[200][1]+1):][:24]
        rooms, tris = [], []
        for r, rm in enumerate(L.rooms):
            recs, src, count = [], hd['rooms'][r], 0
            stay = r in layout.KEEP
            extra = dict((k, (v, i)) for k, v, i in self.new[r].records()) if r in self.new else {}
            if stay:
                for rec in REC.iter_unpack(src['r44']):
                    t = list(rec)
                    for k in (5, 7, 9):
                        first, n = t[k], t[k+1]
                        q = heap.ix[first:first+n].reshape(-1, 3)
                        if n and r >= 24 and r < layout.CITY:
                            p = heap.pos[q].astype(float)+[rm.x, 0, rm.z]
                            q = q[~self.trimmed(r, p, ids[heap.layer[q[:, 0]]])]
                        if len(q) and k == 5 and rec[0] in (0, 7):
                            # Only identical corners in the same draw, including colour and sway.
                            _, firsts = np.unique(heap.raw[q].view('V60'), return_index=True)
                            q = q[np.sort(firsts)]
                        a, n = heap.keep(q) if len(q) else (heap.at, 0)
                        if k == 5 and rec[:5] in extra and not rec[8] and not rec[10]:
                            _, m = heap.put(*extra.pop(rec[:5]))
                            n += m
                        t[k], t[k+1] = a, n
                        count += n//3
                    recs.append(REC.pack(*t))
            for key, (v, i) in extra.items():
                a, n = heap.put(v, i)
                recs.append(REC.pack(*key, a, 0, a, 0, a, n) if key[0] == 1 else REC.pack(*key, a, n, a+n, 0, a+n, 0))
                count += n//3
            rooms.append(dict(n44=len(recs), r44=b''.join(recs), flags=src['flags'] if stay else 0, pad=0, m=src['m'] if stay else 0, r28=src['r28'] if stay else b''))
            if not stay:
                amb[r] = sample*(rm.nx*rm.nz)
            tris.append(count)
        sky = hd['rooms'][-1]
        t = []
        for rec in REC.iter_unpack(sky['r44']):
            rec = list(rec)
            for k in (5, 7, 9):
                rec[k], rec[k+1] = heap.keep(heap.ix[rec[k]:rec[k]+rec[k+1]]) if rec[k+1] else (heap.at, 0)
            t.append(REC.pack(*rec))
        rooms.append(dict(sky, r44=b''.join(t)))
        # The classic hill samples the original heap. Its indices still belong to the old room table.
        self.classic_meshes()
        hd['rooms'], hd['amb'] = rooms, b''.join(amb)+hd['amb'][order[-1]:]
        hd['nsec'] = len(hd['amb'])//24
        hd['cnt1c'] = sum(r['m'] for r in rooms)
        hd['blob'] = heap.blob()
        bark.fit(hd)
        bark.finish(hd, L.rooms)
        assert len(L.floordata) < 65536
        phd = trlev.write_tr1(L)
        (out/'GYM.PHD').write_bytes(phd)
        (out/'GYM.TRG').write_bytes(trg.write_trg(hd))
        (out/'GYM.DRV').write_bytes(patch_drv_sizes((self.data/'GYM.DRV').read_bytes(), new_phd_size=len(phd)))
        self.surfaces(out)
        self.floor_file(out, len(phd))
        self.counts = tris
        print(f'{sum(tris)} triangles; PHD {len(phd)}, TRG {(out/"GYM.TRG").stat().st_size}, floor data {len(L.floordata)}')

    def classic_houses(self):
        """Houses with roofs, a tower that is round: what the classic picture had of them before was crates."""
        done, P = [], plan.PAD

        def put(q, ot, light):
            q = np.array(q, float)
            r = self.owner_at(*(q[:, [0, 2]].max(0)+.001)) or self.owner_at(*q[:, [0, 2]].mean(0))
            if r is not None:
                self.mesh(r).classic.append(([(x*S, Y-h, z*S) for x, h, z in q], ot, light))

        def house(x, z, turn, w, d, base, eaves, ridge, light=3600):
            k, s = np.cos(np.radians(turn)), np.sin(np.radians(turn))
            p = lambda u, v, h: (x+u*k+v*s, base+h, z-u*s+v*k)
            done.append(shapely.Polygon([p(u, v, 0)[::2] for u, v in ((-w, -d), (w, -d), (w, d), (-w, d))]).buffer(.75))
            for (a, b), (e, f) in (((-w, -d), (w, -d)), ((w, -d), (w, d)), ((w, d), (-w, d)), ((-w, d), (-w, -d))):
                n = max(1, int(round(np.hypot(e-a, f-b)/2.4)))
                for i in range(n):
                    g, h = i/n, (i+1)/n
                    u0, v0, u1, v1 = a+(e-a)*g, b+(f-b)*g, a+(e-a)*h, b+(f-b)*h
                    put([p(u0, v0, eaves), p(u1, v1, eaves), p(u1, v1, -60), p(u0, v0, -60)], OT['stone'], light+(500 if a == e else 0))
            n = max(1, int(round(w/1.3)))
            for i in range(n):
                g, h = -w-.2+(2*w+.4)*i/n, -w-.2+(2*w+.4)*(i+1)/n
                put([p(h, 0, ridge), p(g, 0, ridge), p(g, -d-.2, eaves-90), p(h, -d-.2, eaves-90)][::-1], OT['asphalt'], 4700)
                put([p(g, 0, ridge), p(h, 0, ridge), p(h, d+.2, eaves-90), p(g, d+.2, eaves-90)][::-1], OT['asphalt'], 4100)
            for u in (-w, w):
                a, b = (d, -d) if u < 0 else (-d, d)
                put([p(u, 0, ridge), p(u, 0, ridge), p(u, b, eaves), p(u, a, eaves)], OT['stone'], light+500)
        house(95.4, 159.8, 188, 4.6, 2.4, P['corner'], 2370, 3050)
        house(13.4, 196.6, 60, 4.6, 2.4, P['farm'], 2370, 3050)
        house(6.4, 187.4, 338, 5.6, 2.3, P['farm'], 1150, 2650)
        house(-5, 316, 90, 4., 3., P['barn'], 1500, 2720)
        house(-23.5, 155, 0, 3.5, 2., P['mill'], 3300, 4400)
        house(149.6, 326.6, 0, 2.6, 1.7, P['light'], 2000, 2900)
        house(113.5, 478, 0, 8.5, 3., P['post'], 2300, 3100)
        ring = [(1.5, -60), (1.25, 4200), (1.05, 7200), (1.35, 7230), (1.35, 7400), (.85, 7420), (.85, 8330), (1.05, 8330), (.05, 9300)]
        a = np.linspace(0, 2*np.pi, 9)
        for i, ((r0, h0), (r1, h1)) in enumerate(zip(ring, ring[1:])):
            for s, e in zip(a, a[1:]):
                f = lambda r, h, t: (150.4+r*np.sin(t), P['light']+h, 322.5+r*np.cos(t))
                put([f(r1, h1, e), f(r1, h1, s), f(r0, h0, s), f(r0, h0, e)][::-1], OT['stone'] if i in (0, 2, 5) else OT['asphalt'], 1800 if i in (0, 2) else 900 if i == 5 else 4600)
        done.append(shapely.Point(150.4, 322.5).buffer(2.2))
        return shapely.union_all(done)

    def classic_blocks(self):
        """The classic picture's houses, hedges and walls: plain blocks where the HD picture has the thing itself."""
        tops, houses = {}, self.classic_houses()
        for b, h in self.floors.items():
            if houses.contains(shapely.Point(b[0]+.5, b[1]+.5)):
                continue
            if h-float(self.h(b[0]+.5, b[1]+.5)) > 1200:
                tops[b] = h, (1011, 1016, 4300)
        for b, up in self.bars.items():
            if b not in tops and up >= 500 and b in self.walk:
                tops[b] = float(self.h(b[0]+.5, b[1]+.5))+min(up, 1280)*.6, (1065, 1049, 4000) if up == 1280 else (1011, 1011, 4300)
        for (x, z), (h, (side, top, light)) in tops.items():
            r = self.owner.get((x, z))
            if r is None:
                continue
            y = Y-h
            c = self.mesh(r).classic
            c.append(([(x*S, y, (z+1)*S), ((x+1)*S, y, (z+1)*S), ((x+1)*S, y, z*S), (x*S, y, z*S)], top, light-500))
            for dx, dz, p, q in ((0, -1, (x, z), (x+1, z)), (1, 0, (x+1, z), (x+1, z+1)), (0, 1, (x+1, z+1), (x, z+1)), (-1, 0, (x, z+1), (x, z))):
                other = tops.get((x+dx, z+dz))
                if other and other[0] >= h-60:
                    continue
                g = [Y-float(self.h(*e))+40 for e in (p, q)]
                c.append(([(p[0]*S, y, p[1]*S), (q[0]*S, y, q[1]*S), (q[0]*S, max(g[1], y+8), q[1]*S), (p[0]*S, max(g[0], y+8), p[1]*S)], side, light))

    def classic_meshes(self):
        L = self.level
        self.classic_blocks()
        if GATE:
            hill.classic(self)
        for r, b in self.new.items():
            rm = L.rooms[r]
            if r in self.beach:                                                     # its western half is the country's now; elsewhere the old picture stays whole
                def stays(q):
                    c = np.mean([rm.verts[k][:3] for k in q[:-1]], 0)+[rm.x, 0, rm.z]
                    return c[0] >= 171*S
                rm.quads, rm.tris = [q for q in rm.quads if stays(q)], [q for q in rm.tris if stays(q)]
            at = {}
            verts = list(rm.verts)
            for q, ot, light in b.classic:
                ring = []
                for p in q:
                    k = (min(32767, int(round(p[0]-rm.x))), int(round(p[1])), min(32767, int(round(p[2]-rm.z))), light)
                    if k not in at:
                        at[k] = len(verts)
                        verts.append(k)
                    ring.append(at[k])
                rm.quads.append((*ring, ot))
            assert len(verts) < 4096, (r, len(verts))
            rm.verts, rm.vattr, rm.vlight2 = verts, [0]*len(verts), [v[3] for v in verts]

    def surfaces(self, out):
        records = unpack_srf((self.data/'GYM.SRF').read_bytes())[1]
        for r, rm in enumerate(self.level.rooms):
            if r in layout.KEEP and r not in self.beach:
                continue
            s = np.full((rm.nx, rm.nz), SURF_GRASS, 'u1')
            x0, z0 = rm.x//S, rm.z//S
            if r in self.beach:
                s[:] = np.frombuffer(records[r]['surfaces'], 'u1').reshape(rm.nx, rm.nz)
            if r in self.plots or r in self.beach:
                for a in range(1, rm.nx-1):
                    for b in range(1, rm.nz-1):
                        if r in self.beach and x0+a >= 171:
                            continue
                        k = self.kind[(x0+a-X0)*SUB+1, (z0+b-Z0)*SUB+1]
                        s[a, b] = {1: SURF_ASPHALT, 2: SURF_GRAVEL, 3: SURF_GRAVEL, 4: SURF_GRAVEL, 5: SURF_SAND, 6: SURF_GRAVEL, 12: SURF_COBBLES}.get(int(k), SURF_GRASS)
            records[r] = dict(room_x=rm.x, room_z=rm.z, nx=rm.nx, nz=rm.nz, surfaces=s.tobytes())
        srf = pack_srf(records)
        validate_srf(srf, self.level)
        (out/'GYM.SRF').write_bytes(srf)

    def floor_file(self, out, phd):
        """GYM.LND: 'LND1', x0, z0 (blocks), nx, nz (samples), samples a block, the .PHD's length, 32 bytes of room bits,
        i16 heights over y 2560 (x-major), u8 what lies there (KIND), then the parts of life.py: a tag, u32 bytes, the bytes."""
        bits = bytearray(32)
        for r in [*self.plots, *self.beach]:
            bits[r >> 3] |= 1 << (r & 7)
        h = np.clip(self.f.h, -32000, 32000)
        X, Z = plan.grid()
        old = np.pad(self.cover, ((0, 1), (0, 1)), mode='edge')
        sea = (Z > 247) & (X > plan.coast_x(Z)+.6) | (Z >= 128) & (Z <= 247) & (X > 178) & ~old | (Z < 128) & (X > 151) & ~old
        sea |= (Z >= plan.NORTH) & (X > plan.WALL_X)
        bed = np.where(Z >= plan.NORTH, self.f.h, -5100)
        h = np.where(sea, np.minimum(h, bed), h).astype('<i2')
        self.kind[sea] = KIND['water']
        for x, z in [*self.floors, *(k for k, v in self.bars.items() if v)]:                 # a house, a wall, a trunk: the block keeps its own floor
            if 0 <= (x-X0)*SUB+1 < h.shape[0] and 0 <= (z-Z0)*SUB+1 < h.shape[1]:
                h[(x-X0)*SUB+1, (z-Z0)*SUB+1] = -32768
        for r in self.green:
            bits[r >> 3] |= 1 << (r & 7)
            q = self.level.rooms[r]
            for a in range(1, q.nx-1):
                for b in range(1, q.nz-1):
                    i, j = (q.x//S+a-X0)*SUB, (q.z//S+b-Z0)*SUB
                    own = 2560-q.sectors[a*q.nz+b][3]*256
                    if abs(own-int(h[i+1, j+1])) > 560 or np.ptp(self.f.h[i:i+3, j:j+3]) > 620:                              # a bench, a lamp, a trunk: the block keeps its own floor
                        h[i+1, j+1] = -32768
        more = b''.join(tag+struct.pack('<I', len(data))+data for tag, data in life.parts(self))+join.part(self)+yard.part()+boundaries.parts(self)
        more += footing.part(self)
        (out/'GYM.LND').write_bytes(struct.pack('<4siiiiiI', b'LND1', X0, Z0, *h.shape, SUB, phd)+bytes(bits)+h.tobytes()+self.kind.tobytes()+more)

    def kinds(self):
        X, Z = plan.grid()
        k = np.zeros(X.shape, 'u1')
        from shapely import contains, points
        half = lambda a: a[np.minimum(np.arange(X.shape[0]), a.shape[0]-1)][:, np.minimum(np.arange(X.shape[1]), a.shape[1]-1)]
        crop = half(self.crop)
        for what, c in (('plough', 9), ('barley', 10), ('hay', 11)):
            k[crop == c] = KIND[what]
        tex = half(self.tex)
        k[tex == SAND], k[tex == 6609] = KIND['sand'], KIND['sand']
        for x, z, _, r, _ in self.shade:
            i0, i1, j0, j1 = (max(0, int((q-o)*SUB)) for q, o in ((x-r, X0), (x+r+1, X0), (z-r, Z0), (z+r+1, Z0)))
            k[i0:i1, j0:j1][np.hypot(X[i0:i1, j0:j1]-x, Z[i0:i1, j0:j1]-z) < r] = KIND['wood']
        for _, line in self.lines:
            for x, z in line:
                k[int(round((x-X0)*SUB)), int(round((z-Z0)*SUB))] = KIND['hedge']
        k[self.f.wet < .1] = KIND['water']
        for n, (w, what, _) in plan.LANES.items():
            d, _ = plan.along(n, X, Z)
            k[d.reshape(X.shape) < w] = KIND[{'path': 'path', 'lane': 'asphalt'}.get(what, 'track')]
        k[self.d37 < plan.ROAD+.05] = KIND['asphalt']
        for p in self.pave:
            k[contains(p, points(X.ravel(), Z.ravel())).reshape(X.shape)] = KIND['asphalt' if any(p is t for t in self.tar) else 'path']
        for (x, z), h in self.floors.items():
            if h-float(self.h(x+.5, z+.5)) > 1200:
                k[(x-X0)*SUB:(x-X0)*SUB+3, (z-Z0)*SUB:(z-Z0)*SUB+3] = KIND['house']
        k[self.f.h < plan.SEA] = KIND['water']
        self.kind = k

    def items(self):
        """Whoever stood in the towns waits in the wings."""
        n = 0
        for k, it in enumerate(self.level.items):
            if 77 <= k <= 82 or it[1] in self.plots or it[1] in layout.stubs() or it[1] == layout.WINGS or it[1] in self.beach and it[2] < 171*S:
                it[1:5] = [layout.WINGS, 7*S+512, 12288, 59*S+512]
                n += 1
        # The estate's own vehicles: the 90 beside the avenue, two lengths from the coach house, the bicycle by the little west door.
        for k, model, x, z, yaw in ((239, 140, 81.5, 42.35, 90), (240, 118, 25.4, 47.1, 20)):
            it = self.level.items[k]
            assert it[0] == model, (k, it)
            r = 81 if x > 76 else self.walk[int(x), int(z)]
            y = Y if x > 76 else Y-int(round(float(self.h(x, z))))
            a = int(yaw*65536/360) & 65535
            it[1:6] = [r, int(x*S), y, int(z*S), a-65536 if a > 32767 else a]
            n -= 1
        print(n, 'of', len(self.level.items), 'items wait in the wings')


def steps(land, out):
    """All of a build, in order. Whoever runs it otherwise than main() takes this list."""
    return [lambda: noon.turn(land), land.lychgate, lambda: yard.open_plots(land), land.garden, land.forecourt, *([lambda: gate.build(land)] if GATE else []), land.rooms,
            lambda: dress.before(land), lambda: dress.dress(land), land.sea, land.ground, land.kinds, land.ground_sectors, land.beach_sectors,
            land.doors, land.portals, land.items, lambda: land.write(out)]


def main(data, keep, edge, out):
    land = Land(data, keep, edge)
    for step in steps(land, out):
        step()


if __name__ == '__main__':
    main(*sys.argv[1:])
