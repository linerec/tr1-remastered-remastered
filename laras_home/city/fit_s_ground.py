"""run.py fit_s_ground OLD NEW. Dress the packed ground against the traffic and foot networks.

Plan distances in blocks. Use the actual triangles, not HGHT, for surface paint:
the renderer spans four blocks where physics samples every half block.
"""
import math
import sys
from collections import Counter
from pathlib import Path

import numpy as np
import shapely as sh
from scipy.spatial import cKDTree
from shapely.geometry import LineString, Point, Polygon

import addcar
import kerb_drop
import traffic
import walks
from mesh import MAT, VERTEX
from pack import FACADE, CHNK, MESH, THING, Solid, tint565

S = 1024.
M = 434.
WHITE = 0xffffffff
YELLOW = 0xff28b2e8


def left(d):
    return np.stack([-d[..., 1], d[..., 0]], -1)


def unit(d):
    return d/np.maximum(np.linalg.norm(d, axis=-1, keepdims=True), 1e-9)


def xz(row):
    return np.stack([row['x'], row['z']], -1).astype(float)/S


def rect(a, b, width):
    n = left(unit(b-a))*width/2
    return np.array([a-n, b-n, b+n, a+n])


def plane(p):
    # y(x,z) in city units, x and z in blocks
    normal = np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0])
    return -normal[:, ::2]*S/np.where(abs(normal[:, 1:2]) < .001, 1., normal[:, 1:2])


class Deck:
    def __init__(self, p):
        self.xy = p[:, :, ::2]/S
        self.shape = sh.polygons(self.xy)
        self.index = sh.STRtree(self.shape)
        self.slope = plane(p)
        self.y = p[:, 0, 1]

    def height(self, xy, i=None):
        if i is None:
            i = self.index.nearest(sh.points(xy))
        return self.y[i]+np.sum((xy-self.xy[i, 0])*self.slope[i], -1)


class Town:
    def __init__(self, old):
        self.head, self.order, s = addcar.load(old/'city.trc')
        self.sec = s
        for key, dtype in traffic.File.TYPES.items():
            if key.encode() in s:
                setattr(self, key, np.frombuffer(s[key.encode()], dtype))
        self.th = np.frombuffer(s[b'THNG'], THING).copy()
        names = np.array(s[b'PNAM'].decode().split('\0'))
        self.name = names[self.th['mesh'].astype(int)-self.head[3]]
        self.mesh = np.frombuffer(s[b'MESH'], MESH).copy()
        self.chunk = np.frombuffer(s[b'CHNK'], CHNK).copy()
        self.h = np.frombuffer(s[b'HGHT'], '<i2').reshape(1025, -1)
        self.face = np.frombuffer(s[b'SURF'], 'u1').reshape(2048, -1).copy()
        self.vert = np.frombuffer(s[b'VERT'], VERTEX).copy()
        self.ix = np.frombuffer(s[b'INDX'], '<u4')
        self.solids = [Solid(*divmod(i, 16)) for i in range(len(self.chunk))]
        self.stats = Counter()
        self.rng = np.random.default_rng(1997)
        rows, pos, ids = [], [], []
        for k, c in enumerate(self.chunk):
            m = self.mesh[c['mesh']]
            i = np.arange(m['count'][0]//3)*3+int(m['first'][0])
            v = self.ix[i[:, None]+np.arange(3)]+m['base']
            rows.append(i)
            ids.append(v)
            pos.append(self.vert['p'][v]*2.+self.solids[k].centre)
        self.rows = np.concatenate(rows)
        self.ids = np.concatenate(ids)
        self.p = np.concatenate(pos)
        self.keep = np.ones(len(self.p), bool)
        self.mat = self.vert['m'][self.ids[:, 0]]
        self.mid = self.p[:, :, ::2].mean(1)/S
        self.up = self.vert['n'][self.ids[:, 0], 1] > 108
        self.road = self.up & ((self.mat == 29) | ((self.mat == 32) &
                    (self.vert['ao'][self.ids[:, 0]] == 255) & ((self.code(self.mid) & 8) != 0)))
        self.tar = Deck(self.p[self.road])
        self.pave = Deck(self.p[self.up & np.isin(self.mat, [31, 33, 17, 35, 30, 36])])
        self.grass = Deck(self.p[self.up & (self.mat == 35)])
        self.lanes = [LineString(xz(self.TPNT[l['first']:][:l['count']])) for l in self.TLAN]
        self.rings = xz(self.TJCT[self.TJCT['kind'] == traffic.JOINTS['ring']])
        self.overlay = []
        self.plats = []
        self.landings = []

    def code(self, q):
        return self.face[tuple(np.clip((q*4).astype(int), 0, 2047).T)]

    def land(self, q):
        u = np.clip(q*2, 0, 1023.999)
        i, j = u.astype(int).T
        x, z = (u-u.astype(int)).T
        h = self.h
        return ((1-x)*h[i,j]+x*h[i+1,j])*(1-z)+((1-x)*h[i,j+1]+x*h[i+1,j+1])*z

    def solid(self, q):
        i, j = np.clip((q/32).astype(int), 0, 15)
        return self.solids[i*16+j]

    def save(self, new):
        # Leave every existing vertex and mesh number in place. A chunk's new
        # indices are still relative to its old base. No prop table changes.
        s = self.sec
        vout, iout = [s[b'VERT']], [s[b'INDX']]
        nv, ni = len(self.vert), len(self.ix)
        vout[0] = self.vert.tobytes()
        start = 0
        for c, solid in zip(self.chunk, self.solids):
            m = self.mesh[c['mesh']]
            f, n = int(m['first'][0]), int(m['count'][0])
            ok = self.keep[start:start+n//3]
            start += n//3
            if not solid.rows and ok.all():
                continue
            v, t = solid.arrays()
            t = np.concatenate((self.ix[f:f+n].reshape(-1, 3)[ok].ravel(), t+np.uint32(nv-int(m['base']))))
            vout.append(v.tobytes())
            iout.append(t.tobytes())
            m['first'], m['count'] = ni, len(t)
            nv, ni = nv+len(v), ni+len(t)
            if len(v):
                p = v['p']*2.+solid.centre
                c['r'] = max(c['r'], np.linalg.norm(p-c['c'], axis=1).max())
                c['low'], c['high'] = min(c['low'], p[:, 1].min()), max(c['high'], p[:, 1].max())
                m['r'] = max(m['r'], np.linalg.norm(p-solid.centre-m['c'], axis=1).max())
        s[b'VERT'], s[b'INDX'] = b''.join(vout), b''.join(iout)
        s[b'MESH'], s[b'CHNK'] = self.mesh.tobytes(), self.chunk.tobytes()
        s[b'THNG'], s[b'SURF'] = self.th.tobytes(), self.face.tobytes()
        if self.plats:
            row = np.dtype([('f', '<f4', 8), ('surface', '<u4'), ('pad', '<u4', 3)])
            a = np.zeros(len(self.plats), row)
            q = np.asarray(self.plats, float)
            a['f'], a['surface'], a['pad'] = q[:, :8], q[:, 8], q[:, 9:12]
            cut = len(s[b'PLAT'])-48*(int(np.frombuffer(s[b'SHIP'], '<u4')[0]) if b'SHIP' in s else 0)
            s[b'PLAT'] = s[b'PLAT'][:cut]+a.tobytes()+s[b'PLAT'][cut:]
        s[b'GND1'] = b'1997'
        self.order.append((b'GND1', 4))
        new.mkdir(parents=True, exist_ok=True)
        addcar.save(str(new/'city.trc'), self.head, self.order, s)
        print('added vertices', nv-len(self.vert), 'net triangles', (ni-len(self.ix))//3-len(self.rows))
        for key, value in sorted(self.stats.items()):
            print(key, value)

    def stamp(self, p, mat='paintline', colour=WHITE, lift=4, tile=None, deck=None):
        # Quads. For local detail encode the along/across coordinates in the
        # unused UV pair. One two-unit square per pattern in city_shore_ground.
        self.overlay.append((p, MAT[mat], tint565(colour), lift, tile, deck or self.tar))

    def lay(self):
        # Clip the quads to the original road faces. Even on a crown or a
        # chunk boundary their height now agrees with both ends of the road.
        for deck in (self.tar, self.pave, self.grass):
            items = [a for a in self.overlay if a[-1] is deck]
            if not items:
                continue
            quads, mat, tint, lift, tile, _ = zip(*items)
            quads = np.asarray(quads)
            shapes = sh.polygons(quads)
            a, b = deck.index.query(shapes, 'intersects')
            parts = sh.intersection(shapes[a], deck.shape[b])
            ok = (sh.area(parts) > .000009) & (sh.get_type_id(parts) == 3)
            parts, a, b = parts[ok], a[ok], b[ok]
            xy, owner = sh.get_coordinates(sh.get_exterior_ring(parts), return_index=True)
            # Drop closing points. All clips are convex. Reverse for the level's y-down winding.
            first = np.flatnonzero(np.r_[True, np.diff(owner)])
            last = np.r_[first[1:], len(owner)]-1
            idx = np.arange(len(owner))
            end = idx < last[owner]-2
            tri = np.stack([first[owner[end]], idx[end]+2, idx[end]+1], 1)
            edges = np.diff(np.rint(xy[tri]*S/2),axis=1)
            area = edges[:,0,0]*edges[:,1,1]-edges[:,1,0]*edges[:,0,1]
            tri[area<0] = tri[area<0,::-1]
            tri = tri[area!=0]
            k = a[owner]
            p = np.empty((len(xy), 3))
            p[:, ::2] = xy*S
            p[:, 1] = deck.height(xy, b[owner])+np.asarray(lift)[k]
            v = np.zeros(len(xy), VERTEX)
            v['m'], v['ao'], v['n'][:, 1] = np.asarray(mat)[k], 255, 127
            v['uv'][:, 0] = np.asarray(tint)[k]
            tag = np.array([x if x is not None else -1 for x in tile])[k]
            take = tag >= 0
            q = quads[k[take]]
            dirs = q[:, [1, 3]]-q[:, :1]
            uv = ((xy[take]-q[:, 0])[:, None]*dirs).sum(2)/np.maximum(1e-12,(dirs*dirs).sum(2))
            uv = uv*2-1
            uv[:, 1] += tag[take]*2-6
            v['uv'][take] = np.rint(np.clip(uv/16+.5, 0, 1)*65535)
            chunks = np.clip((xy[tri[:, 0]]/32).astype(int), 0, 15) @ [16, 1]
            order = np.argsort(chunks)
            for rows in np.split(order, np.flatnonzero(np.diff(chunks[order]))+1):
                if not len(rows):
                    continue
                solid = self.solids[chunks[rows[0]]]
                ids = tri[rows].ravel()
                w = v[ids]
                w['p'] = np.rint((p[ids]-solid.centre)/2)
                solid.rows.append(w)
                solid.tris.append(np.arange(len(w)).reshape(-1, 3)+solid.n)
                solid.n += len(w)
            self.stats['clipped '+str(len(items))+' stamps into triangles'] += len(tri)
        self.overlay.clear()

    def slivers(self):
        # Intersections of two squares can leave a spear of grass only
        # a few inches across. Judge whole connected lawns, not triangles.
        from scipy.sparse import coo_matrix
        from scipy.sparse.csgraph import connected_components
        ids = np.flatnonzero(self.up & (self.mat==35))
        pts = self.p[ids][:,:,::2]/S
        _,v = np.unique(pts.reshape(-1,2),axis=0,return_inverse=True)
        v = v.reshape(-1,3)
        graph = coo_matrix((np.ones(v.size),(v.ravel(),np.roll(v,1,axis=1).ravel())))
        group = connected_components(graph,directed=False)[1][v[:,0]]
        order = np.argsort(group)
        paving = sh.STRtree(sh.polygons(self.p[self.up & (self.mat==31)][:,:,::2]/S))
        plants = np.isin(self.name,['tree_a','tree_b','tree_c','hedge','bed','planter'])
        planted = sh.STRtree(sh.points(self.th['p'][plants,::2]/S))
        for part in np.split(order,np.flatnonzero(np.diff(group[order]))+1):
            if len(part)>100 or np.ptp(pts[part],axis=(0,1)).max()>9:
                continue
            shape = sh.union_all(sh.make_valid(sh.polygons(pts[part])))
            if shape.area>3 or not shape.buffer(-.29).is_empty:
                continue
            if len(planted.query(shape,'dwithin',distance=.20)) or not len(paving.query(shape,'dwithin',distance=.02)):
                continue
            rows = ids[part]
            self.vert['m'][self.ids[rows]] = MAT['paving']
            self.mat[rows] = MAT['paving']
            lo,z,hi,w = shape.bounds
            r = np.mgrid[int(lo*4):int(hi*4)+1,int(z*4):int(w*4)+1].reshape(2,-1)
            x,y = r[:,sh.intersects_xy(shape,*(r+.5)/4)]
            x,y = x.clip(0,2047),y.clip(0,2047)
            inside = self.face[x,y]==3
            self.face[x[inside],y[inside]] = 1
            self.stats['narrow lawns paved'] += 1
            self.stats['sliver faces'] += len(rows)
            print('paved remnant',np.round(shape.bounds,2))
        self.grass = Deck(self.p[self.up & (self.mat==35)])

    def planting(self):
        th = self.th
        at = th['p'][:, ::2].astype(float)/S
        size = th['scale']/4096.
        trees = np.flatnonzero(np.isin(self.name, ['tree_a','tree_b','tree_c']) & (th['far'] > 0))
        rings = np.frombuffer(self.sec[b'RING'], '<f4').reshape(-1, 2)/S
        prism = np.frombuffer(self.sec[b'PRSM'], 'u4,u4,f4,f4')
        prism = prism[(prism['f1']>=3)&(prism['f3']>prism['f2']+300)]
        walls = self.walls = sh.STRtree([Polygon(rings[i:i+n]) for i,n,lo,hi in prism])
        radii = {'bed':760, 'fountain':2300, 'bench':580, 'lamp_old':100, 'lamp_tall':100, 'lamp':100,
                 'phone_box':420, 'post_box':180, 'bin_street':220, 'planter':370}
        props = np.flatnonzero(np.isin(self.name, list(radii)) & (th['far'] > 0))
        r = np.array([radii[self.name[i]] for i in props])*size[props]/S
        nearby = cKDTree(at[props])
        trunks = cKDTree(at[trees])
        moved = []
        ways = cKDTree(xz(self.WPNT)*8)
        def check(i, q):
            radius = max(.16,(.115 if self.name[i]=='tree_b' else .10)*size[i]+.04)
            if self.code(q)&8:
                return 'road'
            hit = walls.query(Point(q), 'dwithin', distance=radius)
            y = self.land(q)
            if np.any((prism['f3'][hit]>y+20)&(prism['f2'][hit]<y+1750*size[i])):
                return 'walls'
            for k in nearby.query_ball_point(q, 4):
                if np.linalg.norm(at[props[k]]-q) < r[k]+radius:
                    return self.name[props[k]]
            return ''
        self.objects = cKDTree(at[(th['far']>0) & (abs(th['p'][:,1]-self.land(at))<180)])
        for i in trees:
            start = at[i].copy()
            # Trees on a modelled hill or roof have a different supporting
            # surface. The footprint of a building below is not a collision.
            if abs(th['p'][i,1]-self.land(start))>300:
                self.stats['raised planting retained'] += 1
                continue
            bad = check(i, start)
            if bad:
                self.stats['tree before '+bad] += 1
                for k in range(1, 2801):
                    angle = k*2.399963
                    q = start+.21*math.sqrt(k)*np.array([math.cos(angle),math.sin(angle)])
                    if (q//32 != start//32).any() or (self.code(q)&31) not in (1,2,3) or check(i, q):
                        continue
                    turf = (self.code(q)&31)==3
                    deck = self.grass if turf else self.pave
                    point = Point(q)
                    if deck.shape[deck.index.nearest(point)].distance(point)>.01:
                        continue
                    if not turf and (k < 180 or ways.query(q)[0]<.68 or self.tar.shape[self.tar.index.nearest(point)].distance(point)<.53):
                        continue
                    if len(walls.query(point,'dwithin',distance=.86)) or any(np.linalg.norm(q-other)<1.2 for other in moved):
                        continue
                    if any(trees[j]!=i and np.linalg.norm(at[trees[j]]-q)<.9 for j in trunks.query_ball_point(q, 1.2)):
                        continue
                    if self.objects.query(q)[0] < .42:
                        continue
                    at[i] = q
                    moved.append(q)
                    th['p'][i] = q[0]*S,deck.height(q)-22,q[1]*S
                    break
            q = at[i]
            bad = check(i, q)
            if bad:
                self.stats['tree after '+bad] += 1
            if not bad and (self.code(q)&31) in (0,1,2):
                if self.tar.index.geometries[self.tar.index.nearest(Point(q))].distance(Point(q)) < .33:
                    continue
                self.stamp(rect(q-[.31,0],q+[.31,0],.62),'steel',tile=2,deck=self.pave)
                self.stats['tree grilles'] += 1
        # Keep garden gates open. Grow the ends of the hedge mesh, not the
        # height of each bush or the collision footprint of the whole row.
        hedges = np.flatnonzero(self.name=='hedge')
        if len(hedges):
            row = self.mesh[th['mesh'][hedges[0]]]
            idx = np.unique(np.concatenate([self.ix[f:][:n] for f,n in zip(row['first'],row['count'])]))+row['base']
            p = self.vert['p'][idx].astype(float)
            p[:,0] *= 1.11
            p[:,1] -= 92/row['scale']*np.clip(1-p[:,1]*row['scale']/250,0,1)
            self.vert['p'][idx] = np.rint(p)
            row['r'] += 110
            self.stats['hedges wider and rooted'] = len(hedges)
        routes = []
        for w in self.WWAY[self.WWAY['kind']==walks.DOORWAY]:
            p = xz(self.WPNT[w['first']:][:w['count']])*8
            a,b = p[0],p[-1]
            if np.linalg.norm(b-a)<.5 or not np.any((self.code(p)&31)==3):
                continue
            self.stamp(rect(a,b+unit(b-a)*.32,.47),'paving',deck=self.grass)
            routes.append(LineString([a,b]))
            self.stats['garden paths'] += 1
        if routes:
            paths = sh.STRtree(routes)
            self.sills(paths)
            # Do not close a gate across an actual doorway route. Keep
            # references stable for furniture and the other refit steps.
            for i in hedges:
                if th['far'][i]<=0:
                    continue
                angle = th['yaw'][i]*(math.tau/65536)
                d = np.array([math.cos(angle),math.sin(angle)])*.46
                run = LineString([at[i]-d,at[i]+d])
                if len(paths.query(run,'dwithin',distance=.27)):
                    th['far'][i] = 0
                    self.stats['gate panels opened'] += 1

    def sills(self, paths):
        # The two sandstone steps of facade.door use local z=300, with
        # a width of 550 scaled by the ground-floor bay's actual width.
        import facade
        grid = np.frombuffer(self.sec[b'GRID'],'<u2')
        door = facade.NAMES.index('house_door')
        for f in np.frombuffer(self.sec[b'FACD'],FACADE):
            if f['rows']!=1:
                continue
            cells = grid[f['grid']:][:f['cols']]
            for i in np.flatnonzero(cells==door):
                along = f['along'].astype(float)
                outward = -left(along)
                width = f['cell'][0]
                mid = (f['o'][::2]+along*(i+.5)*width)/S
                nose = mid+outward*.286
                if self.code(nose)&8:
                    continue
                base = f['o'][1]
                if abs(base-self.land(nose))>220:
                    continue
                p = Point(nose)
                j = self.pave.index.nearest(p)
                if self.pave.shape[j].distance(p)>.025:
                    continue
                floor = self.pave.height(nose,j)
                if 8 < base-floor < 220:
                    # A recessed plinth under the lip. Only the two ends
                    # and front are visible. No change to the tread height.
                    half = 261*width/1280/S
                    s = self.solid(mid)
                    a,b = nose-along*half,nose+along*half
                    for u,v,n in ((a,b,outward),(a,mid-along*half,-along),(b,mid+along*half,along)):
                        s.wall(u[0]*S,u[1]*S,v[0]*S,v[1]*S,floor-55,base+4,n,'sandstone',.67)
                    self.stats['step foundations'] += 1
                if (self.code(nose+outward*.1)&31)!=3:
                    continue
                path = paths.geometries[paths.nearest(p)]
                join = np.array(path.interpolate(path.project(p)).coords[0])
                if .21 < np.linalg.norm(join-nose) < 1.65 and (join-nose)@outward>.05:
                    self.stamp(rect(nose-.05*outward,join,.44),'paving',lift=6,deck=self.grass)
                    self.stats['threshold spurs'] += 1

    def kerbs(self):
        # The island turf was drawn on top of an identical paved polygon.
        # Keep the surface bounded by the kerb, remove the second skin.
        dist = cKDTree(self.rings).query(self.mid)[0]
        island = (dist < 4.02) & self.up
        paved = island & np.isin(self.mat, [31,33])
        self.stats['island paving faces removed'] = int(paved.sum())
        self.keep[paved] = False
        # Vertical faces are the authoritative boundary. Each ribbon quad
        # has two triangles, each with a repeated plan position.
        wall = np.flatnonzero((self.mat==34)&(self.vert['n'][self.ids[:,0],1]==0))
        q = self.p[wall][:,:,::2]/S
        a = q[:,0]
        b = np.where(np.any(a!=q[:,1],axis=1)[:,None],q[:,1],q[:,2])
        seg = np.stack((a,b),1)
        seg[a[:,0]*1024+a[:,1]>b[:,0]*1024+b[:,1]] = seg[a[:,0]*1024+a[:,1]>b[:,0]*1024+b[:,1],::-1]
        seg = np.unique(seg,axis=0)
        seg = seg[np.linalg.norm(seg[:,0]-seg[:,1],axis=1)>.001]
        self.edges = sh.linestrings(seg)
        self.boundary = sh.STRtree(self.edges)
        self.runs = sh.get_parts(sh.line_merge(sh.multilinestrings(self.edges)))
        self.curves = sh.STRtree(self.runs)
        self.stats['kerb runs'] = len(seg)
        pts, n = np.unique(seg.reshape(-1,2), axis=0, return_counts=True)
        self.stats['kerb open ends inside frame'] = int(((n==1)&(pts.min(1)>.21)&(pts.max(1)<511.79)).sum())
        # Where a smooth height function and a planar road disagree the bottom
        # of the kerb can hang. Extend the face down into the road.
        v = self.vert
        w = self.ids[wall]
        p = self.p[wall]
        bottom = (p[:,:,1]-self.land(p[:,:,::2].reshape(-1,2)/S).reshape(-1,3)) < -30
        ids = w[bottom]
        x = p[bottom]
        y = self.tar.height(x[:,::2]/S)
        diff = x[:,1]-y
        self.stats['kerb toes clear of road by 3cm before'] = int((diff>13.02).sum())
        v['p'][ids,1] -= np.ceil(np.clip(diff+4,0,180)/2).astype('i2')
        self.stats['kerb toes clear of road by 3cm after'] = int(((v['p'][ids,1]*2.+26000-y)>13.02).sum())
        # Recover paired triangles in draw order. Use the same stone pitch on
        # the top, arris and riser, with whole stones at either end.
        # Adjacent ribbon quads share vertices, but not their local distance.
        # Split those vertices at a joint before giving the next run its origin.
        start = 0
        for c, solid in zip(self.chunk,self.solids):
            stop = start + int(self.mesh[c['mesh']]['count'][0])//3
            kerb = np.flatnonzero(self.mat[start:stop]==34)+start
            start = stop
            if not len(kerb):
                continue
            pair = kerb[:len(kerb)//2*2].reshape(-1,2)
            ids = self.ids[pair]
            pair = pair[(ids[:,0,0]==ids[:,1,0]) & (ids[:,0,2]==ids[:,1,1])]
            if not len(pair):
                continue
            w = v[self.ids[pair].reshape(-1,6)]
            span = np.linalg.norm(w['p'][:,1,::2].astype(float)-w['p'][:,0,::2],axis=1)*2
            stones = np.clip(np.rint(span/405.),1,12)
            w['uv'] = 32768
            w['uv'][:,[1,2,4],0] += (2048*stones[:,None]).astype('u2')
            solid.rows.append(w.ravel())
            solid.tris.append(np.arange(w.size).reshape(-1,3)+solid.n)
            solid.n += w.size
            self.keep[pair] = False
            self.stats['kerb quads jointed'] += len(pair)

    def joints(self):
        # Independently clipped yards and paths can meet in a T junction.
        # Back only open edges at grade, never a quay, step or road edge.
        mask = self.up & self.keep & np.isin(self.mat,[17,31,32,33,35,36,52])
        p = self.p[mask]
        p = p[np.abs(p[:,:,1].mean(1)-self.land(p[:,:,::2].mean(1)/S))<25]
        edge = np.stack([p,np.roll(p,1,axis=1)],axis=2).reshape(-1,2,3)
        key = (edge[:,:,0]/2*524288+edge[:,:,2]/2)*65536+edge[:,:,1]/2
        _, first, count = np.unique(np.sort(key,axis=1),axis=0,return_index=True,return_counts=True)
        # Even a shared edge can show background at grazing incidence
        # where two different paving materials meet. Include those joins.
        material = np.repeat(self.mat[mask][np.abs(self.p[mask][:,:,1].mean(1)-self.land(self.mid[mask]))<25],3)
        order = np.lexsort(np.sort(key,axis=1)[:,::-1].T)
        last = order[count.cumsum()-1]
        edge = edge[first[(count==1)|(material[first]!=material[last])]]
        a,b = edge[:,0,::2]/S,edge[:,1,::2]/S
        mid = (a+b)/2
        n = left(unit(b-a))*.055
        length = np.linalg.norm(b-a,axis=1)
        ok = (length>.025)&(length<5.8)
        for side in [mid+n,mid-n]:
            ok &= np.isin(self.code(side)&31,[0,1,2,3,6,17,18,19])
        # A strip that reaches out over the road lies on the kerb's foot like rubbish.
        i = np.flatnonzero(ok)
        spots = sh.points(mid[i])
        out = sh.distance(spots,self.tar.shape[self.tar.index.nearest(spots)])<.10
        ok[i[out]] = False
        self.stats['strips not laid over the road'] = int(out.sum())
        self.stats['unmatched dry edges backed'] = int(ok.sum())
        for i in np.flatnonzero(ok):
            m = self.solid(mid[i])
            pts = rect(a[i],b[i],.172)
            y = edge[i,[0,1,1,0],1]-9
            m.face([(x*S,h,z*S) for (x,z),h in zip(pts,y)],(0,1,0),'concrete',ao=.63)

    def drains(self):
        # March round a whole channel, not from the start of each chunk.
        for line in self.runs:
            if line.length<6:
                continue
            t = self.rng.uniform(2,10)
            while t < line.length-.3:
                p = sh.get_coordinates(line.interpolate([t-.17,t,t+.17]))
                d = unit(p[2]-p[0])
                if np.linalg.norm(p[2]-p[0])<.336:
                    t += .5
                    continue
                n = left(d)
                q = p[1]
                if not self.code(q+n*.32)&8:
                    n = -n
                c = q+n*.104
                if self.code(q+n*.32)&8 and self.clear(c,.24):
                    self.stamp(rect(c-.133*d,c+.133*d,.159),'steel',lift=10,tile=0)
                    self.stats['gullies'] += 1
                    t += self.rng.uniform(12.8,16.6)
                else:
                    t += .62

    def beacon(self, q):
        y = self.pave.height(q)
        solid = self.solid(q)
        # One striped post, a small cast shoe and a round amber lamp. The
        # shader pulses only this lamp, never a vehicle lens or shop light.
        p = q*S
        angle = np.arange(9)*math.pi/4
        ring = np.stack([np.cos(angle),np.sin(angle)],1)
        bands = [(0,-75),(45,-75),(45,45),(24,73),(21,965),(40,987),
                 (62,1012),(68,1040),(56,1080),(31,1102),(0,1111)]
        for j, ((r,h),(s,k)) in enumerate(zip(bands,bands[1:])):
            if not r:
                continue
            a, b = p+r*ring,p+s*ring
            for i in range(8):
                pts = [(a[i,0],y+h,a[i,1]),(a[i+1,0],y+h,a[i+1,1]),(b[i+1,0],y+k,b[i+1,1])]
                if s:
                    pts.append((b[i,0],y+k,b[i,1]))
                n = (ring[i]+ring[i+1])*.5
                solid.face(pts,(n[0],(r-s)/(k-h),n[1]),'steel',uv=[(6 if j>=5 else 4,h/200)]*2+[(6 if j>=5 else 4,k/200)]*(len(pts)-2))
        self.stats['beacons'] += 1

    def ramp(self,end,away,row,sg):
        """Where a way meets the kerb the kerb is let down (kerb_drop.py). People sometimes land to one side to avoid a bollard."""
        d = left(away)
        target = end
        if row['way']>=0 and not row['kind']:
            w = self.WWAY[row['way']]
            way = xz(self.WPNT[w['first']:][:w['count']])*8
            path = way if sg>0 else way[::-1]
            distance = np.r_[0,np.linalg.norm(np.diff(path,axis=0),axis=1).cumsum()]
            run = np.arange(0,distance[-1]*.5,.004)
            test = np.column_stack([np.interp(run,distance,v) for v in path.T])
            inside = np.flatnonzero(self.code(test)&8)
            if len(inside):
                target = end+d*np.clip((test[inside[0]]-end)@d,-.65,.65)
        line = self.runs[self.curves.nearest(Point(target))]
        t = line.project(Point(target))
        half = .53 if row['kind'] else .33
        if not line.is_closed:
            if line.length < 2*half+.1:
                self.stats['landings without room'] += 1
                return None
            t = np.clip(t,half+.05,line.length-half-.05)
        at = np.array(line.interpolate(t).coords[0])
        a,b = (np.array(line.interpolate(np.clip(t+e,0,line.length)).coords[0]) for e in (-.03,.03))
        n = left(unit(b-a))
        if n@away<0:
            n = -n
        near = lambda q: self.tar.shape[self.tar.index.nearest(Point(q))].distance(Point(q))
        if near(at+n*.22)<.01 and near(at-n*.22)>.01:
            n = -n
        # as deep as the pavement allows: never up to a wall, nor over to the next road
        for deep in (.47,.38,.30,.22):
            bed = Polygon(rect(at-half*left(n),at+half*left(n),.01)).union(
                Polygon(np.array([at-(half+.2)*left(n),at+(half+.2)*left(n),at+(half+.2)*left(n)+n*(.16+deep),at-(half+.2)*left(n)+n*(.16+deep)]))).convex_hull
            if not len(self.walls.query(bed,'intersects')) and not np.any(self.code(at+n*(.13+deep)+np.linspace(-half,half,5)[:,None]*left(n))&8):
                break
        else:
            self.stats['landings on a narrow pavement'] += 1
        L = kerb_drop.Landing(line,at,n,half,deep,int(row['kind']))
        if any(np.linalg.norm(L.c-o.c)<.3 for o in self.landings):
            return L
        self.landings.append(L)
        self.zones.append(L.region.union(Polygon(np.vstack([L.along([-half,half]),L.along([half,-half])-.4*n]))).buffer(.05))
        self.stats['kerbs let down'] += 1
        if row['kind'] and deep>.35:
            # Two slabs deep: red where lights hold the traffic, buff at a zebra.
            tile = 2 if row['kind']==1 else 3
            for k in (-1,0,1):
                mid = L.along([k*.3387])[0]
                m = L.normal(k*.3387)
                self.stamp(rect(mid+m*(kerb_drop.STONE+.006),mid+m*(kerb_drop.STONE+.3447),.3387),'paving',lift=3,tile=tile,deck=self.pave)
            self.stats['fields of blister paving'] += 1
        return L

    def crossing(self, row):
        q = xz(row)
        d = unit(np.array([row['dx'],row['dz']],float))
        n = left(d)
        zebra = row['kind']==1
        values = []
        for sg, side in ((-1,'right'),(1,'left')):
            away = sg*n
            ray = LineString((q,q+away*(row[side]/S+1.5)))
            hits = self.boundary.query(ray, 'intersects')
            cap = min((q_ for q_ in (Point(q).distance(self.edges[i].intersection(ray)) for i in hits) if q_>.3),default=None)
            dist = cap if cap is not None else row[side]/S
            values.append(sg*(dist-.34))
            if cap is None:
                self.stats['ends located from crossing width'] += 1
            end = q+away*dist
            self.ramp(end,away,row,sg)
            if not row['kind']:
                continue
            if zebra:
                for off in (.78,-.78,1.06,-1.06,1.38,-1.38):
                    foot = end+away*.28+d*off
                    if self.code(foot)&30 or self.objects.query(foot)[0]<.37:
                        continue
                    if self.tar.shape[self.tar.index.nearest(Point(foot))].distance(Point(foot))<.14:
                        continue
                    self.beacon(foot)
                    break
        if not row['kind']:
            return
        lo, hi = values
        if hi-lo < .55:
            self.stats['narrow crossings'] += 1
            return
        self.zones.append(Polygon(rect(q+n*lo,q+n*hi,2.6)).buffer(.49))
        if zebra:
            count = max(2,round((hi-lo)/.49))
            pitch = (hi-lo)/count
            for k in range(count):
                c = q+n*(lo+(k+.5)*pitch)
                self.stamp(rect(c-d*.53,c+d*.53,pitch*.49))
            self.stats['zebras'] += 1
        else:
            for sign in (-1,1):
                for x in np.arange(lo+.05,hi-.04,.23):
                    c = q+sign*.51*d+x*n
                    self.stamp(rect(c-.02*n,c+.02*n,.04))
            self.stats['signal crossings'] += 1
        # d points away from the junction. Mark the incoming (right)
        # half, leaving the exit to the turning traffic.
        if zebra:
            for x in np.arange(lo,-.1,.33):
                a = q+d*.94+n*x
                self.stamp(rect(a,a+n*.19,.083))
            for side in (lo+.12,hi-.12):
                line = [q+n*(side+.085*(-1)**k)+d*(1.21+k*.77) for k in range(6)]
                self.zones.append(LineString(line).buffer(.18))
                for a,b in zip(line,line[1:]):
                    if not self.code(b)&8 or not self.clear(b,.2):
                        break
                    self.stamp(rect(a,b,.045))
                    self.stats['zigzag strokes'] += 1
        else:
            self.stamp(rect(q+d*.94+n*lo,q+d*.94,.105))

    def clear(self, q, r):
        return not len(self.busy.query(Point(q),'dwithin',distance=r))

    def quay(self):
        # At a break for stairs or a ladder the rightmost half of a
        # railing has no following post. Cap the exposed end at the break.
        idx = np.flatnonzero((self.name=='railing') & (self.th['far']>0))
        rows = self.th[idx]
        a = rows['yaw']*(math.tau/65536)
        p = rows['p'][:,::2].astype(float)
        d = np.stack([np.cos(a),np.sin(a)],1)*(rows['scale']/8.)[:,None]
        posts = cKDTree(np.concatenate([p-d,p]))
        for i in np.flatnonzero(posts.query(p+d)[0]>55):
            q = p[i]+d[i]
            x,z = q
            y = rows['p'][i,1]
            self.solid(q/S).block(x-17,y-4,z-17,x+17,y+447,z+17,'metal')
            self.stats['end posts'] += 1
        # Oxidised iron. Keep both handholds above the coping for climbing.
        ladders = np.frombuffer(self.sec[b'LADR'],'<f4').reshape(-1,5)
        if len(ladders):
            close = cKDTree(ladders[:,:2]/S).query(self.mid)[0]<.22
            ids = np.unique(self.ids[close & (self.mat==MAT['rust'])])
            self.vert['ao'][ids] = np.minimum(self.vert['ao'][ids],161)
            self.stats['ladder vertices weathered'] = len(ids)

    def roads(self):
        self.zones = []
        self.running = sh.STRtree([line for line,l in zip(self.lanes,self.TLAN)
                                   if not l['kind'] and not l['flags']&192])
        cross = self.TXNG[self.TXNG['kind']>0]
        self.busy = sh.STRtree(sh.points(xz(cross)))
        for row in self.TXNG:
            if row['kind'] or row['way']>=0:
                self.crossing(row)
        # Only the lanes feeding a GIVE connector have to yield.
        for i,l in enumerate(self.TLAN):
            if l['kind'] or l['flags']&192:
                continue
            line = self.lanes[i]
            links = self.TLNK[l['next']:][:l['nnext']]
            if not len(links) or not np.all(self.TLAN['control'][links]==1):
                continue
            q = np.array(line.coords[-1])
            d = unit(q-line.interpolate(max(0,line.length-.7)).coords[0])
            n = left(d)
            if self.busy.geometries[self.busy.nearest(Point(q))].distance(Point(q))<2.55:
                continue
            for y in (0,.12):
                for x in (-.64,-.32,0,.32):
                    a = q-y*d+n*x
                    self.stamp(rect(a,a+.21*n,.076))
            u,w,f = q-d*.51+n*.38,q-d*.51-n*.38,q-d*1.74
            for a,b in ((u,w),(w,f),(f,u)):
                self.stamp(rect(a,b,.061))
            self.zones.append(Polygon(rect(q+d*.18,q-d*1.84,1.35)))
            self.stats['give way lanes'] += 1
            if self.TJCT[l['joint']]['kind']==1:
                self.stats['give way at ring'] += 1
        self.busy = sh.STRtree(self.zones)
        self.boxes()
        self.busy = sh.STRtree(self.zones)
        self.services()
        self.busy = sh.STRtree(self.zones)
        self.drains()
        self.old_paint()

    def boxes(self):
        # Reserve the common conflict area of four-arm light junctions.
        for i,j in enumerate(self.TJCT):
            if j['kind']!=4:
                continue
            arms = self.TXNG[self.TXNG['joint']==i]
            if len(arms)<4:
                continue
            q = xz(j)
            d = unit(np.array([arms[0]['dx'],arms[0]['dz']]))
            n = left(d)
            for r in (2.55,2.15,1.78):
                frame = rect(q-d*r,q+d*r,2*r)
                area = Polygon(frame)
                if not np.all(self.code(frame)&8) or len(self.boundary.query(area,'intersects')) or len(self.busy.query(area,'intersects')):
                    continue
                for a,b in zip(frame,np.roll(frame,-1,axis=0)):
                    self.stamp(rect(a,b,.065),colour=YELLOW,lift=6)
                for sign in (-1,1):
                    for k in range(-3,4):
                        off = k*r*.5
                        a = max(-r,-r-off)
                        b = min(r,r-off)
                        self.stamp(rect(q+d*a+sign*n*(a+off),q+d*b+sign*n*(b+off),.044),colour=YELLOW,lift=6)
                self.zones.append(area)
                self.stats['box junctions'] += 1
                break

    def words(self, origin, d, label, colour, scale):
        # Narrow block capitals, read in the direction of travel.
        paths = {'B':'00093948463505/3543413000','U':'090110304149','S':'490905454000',
                 'T':'0949/2920','O':'0009494000','P':'0009494505','L':'090040',
                 'W':'0910263049','C':'49090040','H':'0009/4049/0545','K':'0009/0549/0540',
                 'E':'49090040/0535','A':'002940/1343','R':'0009494505/1540'}
        for i,char in enumerate(label):
            if char==' ':
                continue
            for path in paths[char].split('/'):
                pts = [origin+scale*(d*(int(y)-4.5)*.19-left(d)*(6*i+int(x)-3*len(label)+1)*.084)
                       for x,y in zip(path[::2],path[1::2])]
                for a,b in zip(pts,pts[1:]):
                    if np.linalg.norm(a-b)>.01:
                        self.stamp(rect(a-unit(b-a)*.029*scale,b+unit(b-a)*.029*scale,.068*scale),colour=colour,lift=6)

    def services(self):
        # TSTP x,z is the pole. Use the lane and its offset instead for paint.
        for stop in self.TSTP:
            line = self.lanes[stop['lane']]
            s = stop['s']/S
            if s<3 or s>line.length-3:
                continue
            q = np.array(line.interpolate(s).coords[0])
            d = unit(np.array(line.interpolate(s+1).coords[0])-line.interpolate(s-1).coords[0])
            n = left(d)
            q += n*stop['off']/S
            cage = Polygon(rect(q-2.85*d,q+2.85*d,1.12))
            if len(self.busy.query(cage,'intersects')) or len(self.boundary.query(cage,'intersects')):
                continue
            for sign in (-1,1):
                a = q+2.84*d*sign
                self.stamp(rect(a-.55*n,a+.55*n,.048),colour=YELLOW)
            self.stamp(rect(q-2.84*d+.55*n,q+2.84*d+.55*n,.08),colour=YELLOW)
            for k in range(11):
                a = q+(.515*k-2.83)*d-.55*n
                self.stamp(rect(a,a+.32*d,.046),colour=YELLOW)
            for word,off in [('BUS',-.84),('STOP',.84)]:
                self.words(q+off*d,d,word,YELLOW,.49)
            self.zones.append(cage)
            self.stats['bus cages'] += 1
        self.busy = sh.STRtree(self.zones)
        for i,l in enumerate(self.TLAN):
            if l['kind'] or l['flags']&192:
                continue
            line = self.lanes[i]
            # Ironwork on the nearside wheel track, sometimes an older
            # rectangular reinstatement alongside it.
            s = self.rng.uniform(3,17)
            while s<line.length-1:
                c = np.array(line.interpolate(s).coords[0])
                d = unit(np.array(line.interpolate(s+.24).coords[0])-line.interpolate(s-.24).coords[0])
                n = left(d)
                c += n*self.rng.uniform(.11,.27)
                near = Point(c)
                if self.edges[self.boundary.nearest(near)].distance(near)<.59:
                    c -= n*.27
                if self.clear(c,.39) and self.code(c)&8:
                    if self.rng.random()<.61:
                        self.stamp(rect(c-d*.18,c+d*.18,.36),'steel',lift=6,tile=1)
                        self.stats['iron covers'] += 1
                    else:
                        length = self.rng.uniform(.44,1.32)
                        self.stamp(rect(c-d*length,c+d*length,self.rng.uniform(.23,.65)),'asphalt',tile=3)
                        self.stats['patches'] += 1
                s += self.rng.uniform(14,28)
            if line.length<3:
                continue
            p = np.asarray(line.coords)
            # Wheel bands follow the lane polyline including its curves. The
            # old setts keep their own colour, even in traffic.
            for a,b in zip(p,p[1:]):
                if np.linalg.norm(b-a)<.1 or (self.code((a+b)/2)&15)!=8:
                    continue
                # The short overlap avoids a naked hairline on a bend.
                tip = unit(b-a)*.027
                self.stamp(rect(a-tip,b+tip,1.16),'asphalt',lift=2,tile=4)
            if line.length>10 and l['rank']>=3:
                q = np.array(line.interpolate(line.length-5.8).coords[0])
                d = unit(np.array(line.interpolate(line.length-5).coords[0])-q)
                n = left(d)
                if self.clear(q,1.4) and self.TJCT[l['joint']]['kind']==1:
                    self.words(q,d,'SLOW',WHITE,.77)
                    self.stats['SLOW'] += 1
                elif l['flags']&16 and self.clear(q,1.4) and self.TJCT[l['joint']]['kind']==4:
                    self.stamp(rect(q-d*.84,q+d*.72,.082))
                    for sg in (-1,1):
                        self.stamp(rect(q+d*.74,q+d*.14+n*.25*sg,.087))
                    self.stats['arrows'] += 1
        self.schools()

    def schools(self):
        # A frontage has to have uninterrupted kerb and a free lane.
        lanes = [line for l,line in zip(self.TLAN,self.lanes) if not l['kind'] and l['left']<0 and line.length>12]
        tree = sh.STRtree(lanes)
        for school in xz(self.WPLC[self.WPLC['kind']==walks.KIND['school']]):
            pt = Point(school)
            for j in sorted(tree.query(pt,'dwithin',distance=14),key=lambda j:pt.distance(lanes[j])):
                line = lanes[j]
                s = np.clip(line.project(pt),5.3,line.length-5.3)
                a,b = sh.get_coordinates(line.interpolate([s-4.6,s+4.6]))
                d = unit(b-a)
                n = left(d)
                c = (a+b)/2
                if (school-c)@n < 0 or np.linalg.norm(b-a)<9.1:
                    continue
                ray = LineString([c,c+4*n])
                hits = self.boundary.query(ray,'intersects')
                if not len(hits):
                    continue
                gap = min(Point(c).distance(self.edges[k].intersection(ray)) for k in hits)
                q = c+(gap-.92)*n
                zone = Polygon(rect(q-4.8*d,q+4.8*d,1.18))
                if len(self.busy.query(zone,'intersects')) or len(self.boundary.query(zone,'intersects')):
                    continue
                p = [q+d*(k*.46-4.6)+n*(.3+.2*(k%2)) for k in range(21)]
                for u,v in zip(p,p[1:]):
                    self.stamp(rect(u,v,.049),colour=YELLOW)
                self.words(q-.18*n,n,'SCHOOL KEEP CLEAR',YELLOW,.43)
                self.zones.append(zone)
                self.stats['school clearways'] += 1
                break

    def old_paint(self):
        # Legacy surface.paint wrote two triangles per stroke. Only replace
        # these quads, not later roles' triangulated marks.
        paint = (self.mat==39)&self.up
        # Exclude yard, sports, set-piece and other non-road linework.
        paint &= np.isin(self.vert['uv'][self.ids[:,0],0],[65535,tint565(YELLOW)])
        near = np.flatnonzero(paint)
        spots = sh.points(self.mid[near])
        paint[near] &= sh.distance(spots,self.tar.shape[self.tar.index.nearest(spots)])<.38
        base = np.flatnonzero(paint)
        # A kerb can graze one of two triangles. Recover pairs from
        # topology rather than assuming an even count after filtering.
        base = np.column_stack((base[base<len(self.ids)-1],base[base<len(self.ids)-1]+1))
        t = self.ids[base]
        same = (self.mat[base[:,1]]==39) & (t[:,0,0]==t[:,1,0]) & (t[:,0,2]==t[:,1,1])
        base = base[same]
        q = self.p[base].reshape(-1,6,3)[:,[0,1,2,5]]
        p = q[:,:,::2]/S
        lengths = np.linalg.norm(np.roll(p,-1,axis=1)-p,axis=2)
        white = self.vert['uv'][self.ids[base[:,0],0],0]==65535
        width = lengths.min(1)
        old = white & (width>.111)
        self.stats['old zebra bars and stop strokes retired'] = int(old.sum())
        self.keep[base[old]] = False
        good = (~old) & (width>.002)
        inside = np.flatnonzero(good)
        g = sh.polygons(p[inside])
        hit = np.unique(self.busy.query(g,'intersects')[0])
        self.stats['old strokes in reserved zones'] = len(hit)
        good[inside[hit]] = False
        self.keep[base] = False
        for quad,w in zip(p[good],white[good]):
            poly = Polygon(quad)
            if poly.is_valid and poly.area>.00004:
                self.stamp(quad,colour=WHITE if w else YELLOW,lift=6)
        self.stats['legacy quads to reproject'] = int(good.sum())

    def run(self, new):
        if b'GND1' in self.sec:
            return
        self.slivers()
        self.planting()
        self.kerbs()
        self.joints()
        self.quay()
        self.roads()
        self.lay()
        soup = kerb_drop.Soup(self)
        kerb_drop.walls_under(self, soup)
        self.plats += kerb_drop.lower(self, soup, self.landings)
        soup.back()
        self.save(new)


if __name__ == '__main__':
    old,new = map(Path,sys.argv[1:])
    if old.resolve()==new.resolve():
        raise ValueError('distinct input and output required')
    Town(old).run(new)
