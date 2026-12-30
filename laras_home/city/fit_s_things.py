"""run.py fit_s_things OLD NEW. Street furniture on the finished town."""
from pathlib import Path
import json
import sys
import numpy as np
import shapely as sh

import struct
import bodies
import facade
from mesh import MAT, VERTEX
# Read the packed fields directly. Importing pack brings in drive, which builds
# all the vehicle parts at import time. This pass only needs the street tables.
THING = np.dtype([('p','3f4'), ('yaw','u2'), ('scale','u2'), ('mesh','u2'), ('flags','u2'),
                  ('tint','u4'), ('seed','u4'), ('far','f4')])
CHNK = np.dtype([('c','3f4'), ('r','f4'), ('mesh','u4'), ('things','2u4'), ('rest','V20')])
MESH = np.dtype([('c','3f4'), ('r','f4'), ('scale','f4'), ('base','u4'), ('first','3u4'),
                 ('count','3u4'), ('near','3f4'), ('flags','u4')])
FACADE = np.dtype([('o','3f4'), ('along','2f4'), ('cell','2f4'), ('cols','u2'), ('rows','u2'),
                   ('grid','u4'), ('rest','V28')])
LANE = np.dtype([('first','u4'), ('data','V32'), ('count','u2'), ('rest','V26')])
POINT = np.dtype([('x','f4'), ('z','f4'), ('yaw','f4')])
WAY = np.dtype([('ends','2u2'), ('first','u4'), ('length','f4'), ('count','u2'), ('crossing','i2'), ('rest','V4')])
STEP = np.dtype([('x','u2'), ('z','u2'), ('sides','2u2')])
PLACE = np.dtype([('x','f4'), ('z','f4'), ('s','f4'), ('d','f4'), ('yaw','u2'), ('room','u2'),
                  ('way','u2'), ('link','i2'), ('kind','u1'), ('zone','u1'), ('pad','u2')])

M = 434.
STREET = set(('bench bench_stone phone_box post_box bin_street bollard planter wheelie crate barrel pallet '
              'skip container signpost newsstand bollard_quay lamp_tall lamp_double lamp_old lamp_quay railing '
              'fence_park parasol street_loose_table street_loose_bent street_loose_bin0 street_loose_bin1 '
              'street_loose_bundle grip_crate_0 fountain column bed cross stall').split())
LOW = set('high_drain high_grating high_coal_hole high_leaves high_mat high_butts high_hopscotch high_wrapper high_paper'.split())


def frame(yaw):
    a = yaw.astype(float)*(np.pi/32768)
    u = np.stack((np.cos(a), np.sin(a)), 1)
    return u, u[:, ::-1]*[1, -1]


def corners(p, u, v, bounds):
    x, z, r, t = bounds.T[:, :, None]
    return p[:, None]+np.stack((u*x+v*z, u*r+v*z, u*r+v*t, u*x+v*t), 1)


def segments(rows, points, scale=1.):
    use = rows['count'] > 1
    rows = rows[use]
    which = np.repeat(np.arange(len(rows)), rows['count']-1)
    starts = rows['first'].astype(int)-np.r_[0, np.cumsum(rows['count'].astype(int)-1)[:-1]]
    j = starts[which]+np.arange(len(which))
    xy = np.column_stack((points['x'], points['z'])).astype(float)*scale
    return sh.linestrings(np.stack((xy[j], xy[j+1]), 1)), rows[which]


def heights(s, xy):
    g = np.frombuffer(s[b'HGHT'], '<i2').reshape(1025, 1025)
    i, j = np.clip(xy//512, 0, 1023).astype(int).T
    a, b = (xy/512).T-[i, j]
    return ((1-a)*g[i, j]+a*g[i+1, j])*(1-b)+((1-a)*g[i, j+1]+a*g[i+1, j+1])*b


def surface(s, xy):
    i, j = np.clip(xy//256, 0, 2047).astype(int).T
    return np.frombuffer(s[b'SURF'], 'u1').reshape(2048, 2048)[i, j]


def mesh_bounds(head, sec):
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    ix = np.frombuffer(sec[b'INDX'], '<u4')
    box = np.zeros((head[4], 10))
    for i, m in enumerate(np.frombuffer(sec[b'MESH'], MESH)[:head[4]]):
        ids = ix[m['first'][0]:][:m['count'][0]]
        if not len(ids):
            continue
        p = vert['p'][ids+m['base']].astype(float)*m['scale']
        lo, hi = p.min(0), p.max(0)
        foot = p[p[:, 1] <= lo[1]+min(880, max(25, (hi[1]-lo[1])*.95))][:, [0, 2]]
        box[i] = np.r_[lo, hi, foot.min(0), foot.max(0)]
    return box


class Map:
    def __init__(self, head, s):
        self.head, self.s = head, s
        self.names = s[b'PNAM'].decode().rstrip('\0').split('\0')
        self.kind = np.array([n.split('.')[0] for n in self.names])
        self.bounds = mesh_bounds(head, s)
        def rows(tag, dt):
            return np.frombuffer(s[tag], dt)
        self.lane, _ = segments(rows(b'TLAN', LANE), rows(b'TPNT', POINT))
        self.walk, way = segments(rows(b'WWAY', WAY), rows(b'WPNT', STEP), 8.)
        self.cross = self.walk[way['crossing'] >= 0]
        self.places = rows(b'WPLC', PLACE)
        pr = rows(b'PRSM', [('first','<u4'), ('count','<u4'), ('lo','<f4'), ('hi','<f4')])
        ring = rows(b'RING', '<f4').reshape(-1, 2)
        self.pr = pr
        ids = np.repeat(np.arange(len(pr)), pr['count'])
        start = pr['first'].astype(int)-np.r_[0, np.cumsum(pr['count'])[:-1]].astype(int)
        self.walls = sh.polygons(sh.linearrings(ring[start[ids]+np.arange(len(ids))], indices=ids))
        f = rows(b'FACD', FACADE)
        ids = np.repeat(np.arange(len(f)), f['cols'])
        j = np.arange(len(ids))-np.repeat(np.r_[0, np.cumsum(f['cols'])[:-1]], f['cols']).astype(int)
        mod = rows(b'GRID', '<u2')[f['grid'][ids]+j]
        door = np.isin(mod, [i for i, n in enumerate(facade.NAMES) if 'door' in n])
        shop = np.isin(mod[door], [i for i, n in enumerate(facade.NAMES) if 'shop' in n])
        # Keep ironwork away from display glass and projecting canvas as well as doors.
        shops = np.isin(mod,[i for i,n in enumerate(facade.NAMES) if 'shop' in n])
        ff = f[ids[shops]]
        along = ff['along'].astype(float)
        normal = along[:,::-1]*[1,-1]
        width = ff['cell'][:,0]
        edge = ff['o'][:,[0,2]]+along*(j[shops]*width)[:,None]
        canopy = mod[shops]==facade.NAMES.index('shop_awning')
        zone = np.column_stack((width*0+45,width*0-5,width-45,np.where(canopy,775,207)))
        self.shops = sh.STRtree(sh.polygons(corners(edge,along,normal,zone)))
        fr = f[ids[door]]
        u = fr['along'].astype(float)
        v = u[:, ::-1]*[1, -1]
        p = fr['o'][:, [0, 2]]+u*((j[door]+.5+shop*(.5-281/2048))*fr['cell'][:, 0])[:, None]
        self.door = sh.polygons(corners(p, u, v, np.tile([-282, -5, 282, 538], (len(p), 1))))
        self.wall_tree = sh.STRtree(self.walls)
        self.trees = {k: sh.STRtree(getattr(self, k)) for k in ('lane', 'walk', 'cross', 'door')}

    def hits(self, key, a, distance=0):
        hit = np.zeros(len(a), bool)
        i, _ = self.trees[key].query(a, predicate='dwithin', distance=distance)
        hit[i] = True
        return hit

    def inside(self, area, lo, hi):
        hits = np.zeros(len(area), bool)
        i, j = self.wall_tree.query(area, predicate='intersects')
        valid = (self.pr['hi'][j] > lo[i]+14) & (self.pr['lo'][j] < hi[i]-14)
        hits[i[valid]] = True
        return hits


class Survey:
    def __init__(self, town, t):
        s = town.s
        self.t = t
        k = t['mesh']-town.head[3]
        self.name = n = town.kind[k]
        self.xy = xy = t['p'][:, [0, 2]].astype(float)
        self.u, self.v = u, v = frame(t['yaw'])
        self.bounds = b = town.bounds[t['mesh']]*(t['scale'][:, None]/4096.)
        self.lo = lo = t['p'][:, 1]+b[:, 1]
        self.hi = hi = t['p'][:, 1]+b[:, 4]
        self.foot = q = corners(xy, u, v, b[:, 6:])
        self.area = area = sh.polygons(q)
        self.land = ground = heights(s, xy)
        self.live = live = t['far'] > 0
        self.delta = lo-ground+48*((surface(s, xy)&8) != 0)
        self.street = live & np.isin(n, list(STREET | LOW)) & (abs(lo-ground)<290)
        road = surface(s, q.reshape(-1, 2)).reshape(-1, 4)&8
        h = heights(s, q.reshape(-1, 2)).reshape(-1, 4)
        self.slope = np.ptp(h, 1)
        self.tests = tests = {}
        tests['road'] = (surface(s, xy)&8) != 0
        tests['edge'] = np.ptp(road, 1)>0
        tests['slope'] = self.slope > .06*M
        tests['wall'] = town.inside(area, lo, hi)
        for key, distance in [('door', 0.), ('lane', 1.05*M), ('walk', .5*M), ('cross', .8*M)]:
            tests[key] = town.hits(key, area, distance)
        front = sh.polygons(corners(xy, u, v, np.column_stack((np.maximum(b[:, 6], -290), b[:, 9],
                                                                np.minimum(b[:, 8], 290), b[:, 9]+360))))
        tests['blocked'] = town.inside(front, lo, lo+750)
        self.tree = sh.STRtree(area)
        i, j = self.tree.query(area, predicate='intersects')
        ok = (i<j)&live[i]&live[j]&(np.minimum(hi[i], hi[j])-np.maximum(lo[i], lo[j])>14)
        self.pairs = i, j = i[ok], j[ok]
        tests['overlap'] = np.zeros(len(n), bool)
        tests['overlap'][np.r_[i,j]] = True
        f, a = self.tree.query(front, predicate='intersects')
        stop = (f!=a)&live[a]&(hi[a]>lo[f]+80)&(lo[a]<lo[f]+750)
        tests['blocked'][f[stop]] = True
        body = np.frombuffer(s[b'BODY'], bodies.BODY)[k]
        loose = np.frombuffer(s[b'LOOS'], '<u4').reshape(-1, 6)[:, 0]
        tests['no_body'] = (body['kind']==0) & ~np.isin(k, loose)
        self.body_error = np.max(abs(np.c_[body['mid']-body['half'], body['mid']+body['half']]*
                                     (t['scale'][:, None]/4096.)-b[:, :6]), axis=1)
        tests['body_size'] = (body['kind']>0)&(self.body_error>30)
        self.facing = np.zeros(len(t))
        idx = np.flatnonzero(live)
        lines = town.lane[town.trees['lane'].nearest(sh.points(xy[idx]))]
        d = sh.get_coordinates(sh.shortest_line(sh.points(xy[idx]), lines))[1::2]-xy[idx]
        self.dist = np.zeros(len(t))
        self.dist[idx] = np.linalg.norm(d, axis=1)
        self.facing[idx] = (v[idx]*d).sum(1)/np.maximum(1, self.dist[idx])
        tests['away'] = self.facing < -.55
        tests['isolated'] = self.dist > 14*M
        ids = np.flatnonzero(self.street)
        a, c = sh.STRtree(sh.points(xy[ids])).query(sh.points(xy[ids]), predicate='dwithin', distance=18*M)
        i, j = ids[a], ids[c]
        same = (i!=j)&(n[i]==n[j])&(t['yaw'][i]==t['yaw'][j])
        tests['row'] = np.bincount(i[same], minlength=len(t))>=2
        dd = np.round((xy[i[same]]-xy[j[same]])/8).astype(int)
        seen = set(zip(i[same], *dd.T))
        tests['grid'] = np.zeros(len(t), bool)
        tests['grid'][[k for k,x,z in seen if (k,-x,-z) in seen]] = True


def deck(town, xy):
    """On the rendered triangles, not the coarser raster at the kerb. One chunk at a time."""
    s = town.s
    out = heights(s, xy)
    material = np.full(len(xy), -1)
    verts = np.frombuffer(s[b'VERT'], VERTEX)
    ix = np.frombuffer(s[b'INDX'], '<u4')
    mesh = np.frombuffer(s[b'MESH'], MESH)
    cells = np.clip(xy//32768, 0, 15)@[16, 1]
    floor = [MAT[m] for m in ('asphalt', 'asphalt_old', 'paving', 'cobbles', 'setts', 'kerb',
                               'yorkstone', 'concrete', 'granite', 'grass', 'gravel', 'soil')]
    for c, chunk in enumerate(np.frombuffer(s[b'CHNK'], CHNK)):
        ids = np.flatnonzero(cells==c)
        if not len(ids):
            continue
        r = mesh[chunk['mesh']]
        tri = ix[r['first'][0]:][:r['count'][0]].reshape(-1, 3)+r['base']
        first = verts[tri[:, 0]]
        tri = tri[np.isin(first['m'], floor)&(first['n'][:, 1]>82)]
        if not len(tri):
            continue
        p = verts['p'][tri]*float(r['scale'])+[chunk['c'][0], town.head[5], chunk['c'][2]]
        tree = sh.STRtree(sh.polygons(p[:, :, [0, 2]]))
        i, j = tree.query(sh.points(xy[ids]), predicate='intersects')
        a, b, d = p[j].transpose(1, 0, 2)
        normal = np.cross(b-a, d-a)
        valid = abs(normal[:, 1])>1.e-6
        i, j, a, normal = ids[i[valid]], j[valid], a[valid], normal[valid]
        y = a[:, 1]-((xy[i]-a[:, [0, 2]])*normal[:, [0, 2]]).sum(1)/normal[:, 1]
        good = np.flatnonzero(abs(y-out[i])<104)
        take = good[np.argsort(y[good])]
        out[i[take]], material[i[take]] = y[take], verts['m'][tri[j[take], 0]]
    return out, material


def overlaps(a):
    """Exclude mates of a set, contiguous fence sections and overhead objects."""
    i, j = a.pairs
    n = a.name
    small = a.live & (abs(a.lo-a.land)<360) & (a.hi>a.land+35) & (np.ptp(a.foot, axis=1).max(1)<5000)
    mask = small[i]&small[j]
    i, j = i[mask], j[mask]
    cafe = np.isin(n, ['parasol', 'street_loose_bent', 'street_loose_table'])
    sack = np.char.startswith(n, 'street_loose_sack')
    ok = ~((sack[i]&sack[j]) | (cafe[i]&cafe[j]) | ((n[i]==n[j]) & np.isin(n[i], ['railing', 'fence_park', 'hedge'])))
    i, j = i[ok], j[ok]
    cut = sh.area(sh.intersection(a.area[i], a.area[j]))>150
    return i[cut], j[cut]


def kerbs(town):
    s = town.s
    verts = np.frombuffer(s[b'VERT'], VERTEX)
    ix = np.frombuffer(s[b'INDX'], '<u4')
    mesh = np.frombuffer(s[b'MESH'], MESH)
    edges = []
    for chunk in np.frombuffer(s[b'CHNK'], CHNK):
        r = mesh[chunk['mesh']]
        tri = ix[r['first'][0]:][:r['count'][0]].reshape(-1, 3)+r['base']
        tri = tri[verts['m'][tri[:,0]]==MAT['kerb']]
        if len(tri):
            p = verts['p'][tri][:, :, [0,2]]*float(r['scale'])+chunk['c'][[0,2]]
            edges.append(sh.polygons(p))
    return sh.STRtree(np.concatenate(edges) if edges else [])


def offset_grid():
    grid = np.mgrid[-20:21, -20:21].reshape(2, -1).T
    grid = grid[(grid!=0).any(1)]
    outer = np.mgrid[-16:17,-16:17].reshape(2, -1).T*3
    grid = np.vstack((grid, outer[(abs(outer)>20).any(1)]))
    order = np.argsort((grid[:, 0]*.83)**2+(grid[:, 1]*1.3)**2, kind='stable')
    return grid[order]*109.


class Fit:
    def __init__(self, town, a):
        self.town, self.a = town, a
        self.t = a.t.copy()
        self.lights = np.frombuffer(town.s[b'LAMP'], '<f4').reshape(-1, 8).copy()
        self.places = town.places.copy()
        self.grid = offset_grid()
        self.kerbs = kerbs(town)
        self.changed = {}
        self.travel = {}
        self.failed = []
        self.bus = sh.STRtree(sh.points(np.frombuffer(town.s[b'TSTP'], '<f4').reshape(-1, 5)[:, :2]))
        self.bodies = a.live & (abs(a.lo-a.land)<420) & (np.ptp(a.foot, 1).max(1)<5200)
        self.placed = {}
        self.index = sh.STRtree(a.area)
        self.way = np.frombuffer(town.s[b'WWAY'], WAY)
        self.wp = np.frombuffer(town.s[b'WPNT'], STEP)
        portal = np.flatnonzero(np.isin(a.name, ['phone_box','post_box','bench']))
        b = a.bounds[portal, 9]
        self.approach = sh.STRtree(sh.polygons(corners(a.xy[portal], a.u[portal], a.v[portal],
            np.column_stack((-np.full(len(b), 220), b, np.full(len(b), 220), b+355)))))
        self.keep = set()
        if b'HOLD' in town.s:
            owner = np.frombuffer(town.s[b'HOLD'], '<u4').reshape(-1, 12)[:, 10]
            self.keep = set((owner[(owner>=2**31)&(owner!=0xffffffff)]-2**31).tolist())

    def busy(self, area, ignore, gap):
        hits = np.zeros(len(area), bool)
        i, j = self.index.query(area, predicate='dwithin', distance=gap)
        valid = self.bodies[j]&~np.isin(j, ignore)
        hits[i[valid]] = True
        return hits

    def destination(self, index, shift, turn=0):
        """Move the visit point and its distance along the same walk with the furniture."""
        kind = {'bench': 10, 'phone_box': 15, 'post_box': 16, 'newsstand': 17, 'street_loose_table': 4}
        n = self.a.name[index]
        if n not in kind:
            return
        p = self.a.xy[index]
        u, v = self.a.u[index], self.a.v[index]
        q = self.town.places
        xy = np.stack((q['x'], q['z']), 1)
        off = dict(bench=0., phone_box=.55, post_box=.4, newsstand=.9, street_loose_table=0.)[n]
        delta = xy-p-v*off*1024
        use = (q['kind']==kind[n]) & (abs(delta@v)<145) & (abs(delta@u)<(675 if off==0 else 140))
        for j in np.flatnonzero(use):
            row = self.places[j]
            way = self.way[row['way']]
            pts = self.wp[way['first']:][:way['count']]
            line = sh.LineString(np.column_stack((pts['x'], pts['z'])).astype(float)*8)
            dest = xy[j]+shift
            row['yaw'] = (int(row['yaw'])-turn)&65535
            point = sh.Point(dest)
            row['x'], row['z'] = dest
            row['s'] = min(float(way['length']), line.project(point))
            r = line.project(point)
            along = np.array(line.interpolate(min(line.length, r+8)).coords[0])-line.interpolate(max(0, r-8)).coords[0]
            normal = along[::-1]*[-1, 1]/max(1., np.linalg.norm(along))
            row['d'] = (dest-line.interpolate(r).coords[0])@normal

    def move(self, group, reach, gap=32, front=0, paving=False, span=None, toward=None, fine=False):
        a, town = self.a, self.town
        i = group[0]
        if any(k in self.travel or (k in self.keep and a.name[k] not in ('newsstand','crate','phone_box','skip','container')) for k in group):
            return False
        u, v = a.u[i], a.v[i]
        if fine and a.name[i].startswith('street_loose_sack'):
            lane = town.lane[town.trees['lane'].nearest(sh.Point(a.xy[i]))]
            u = np.diff(sh.get_coordinates(lane), axis=0)[0]
            u = u/max(np.linalg.norm(u), 1.)
            v = u[::-1]*[1,-1]
        # Reserve the whole group in its original frame, including the door swing.
        points = np.concatenate([a.foot[k] for k in group])-a.xy[i]
        x, z = points@u, points@v
        bounds = [x.min(), z.min(), x.max(), z.max()]
        if span is not None:
            bounds = span
        elif a.name[i]=='phone_box':
            bounds = [-222,-222,222,239]
        x0, z0, x1, z1 = bounds
        if a.name[i]=='newsstand':
            # Its own delivery travels separately, and can stand at either end.
            ignore = list(group)+list(np.flatnonzero((a.name=='street_loose_bundle')&(np.linalg.norm(a.xy-a.xy[i],axis=1)<900)))
        else:
            ignore = group
        if a.name[i] in ('newsstand','planter','street_loose_table'):
            reach = max(reach,5100)
        shifts = self.grid[np.linalg.norm(self.grid, axis=1)<=reach]@np.stack([u, v])
        if fine:
            if a.name[i].startswith('high_'):
                grid = np.mgrid[-78:79,-78:79].reshape(2,-1).T*122
            else:
                grid = np.mgrid[-95:96,-30:31].reshape(2,-1).T*53
            grid = grid[(grid!=0).any(1)&(np.linalg.norm(grid,axis=1)<=reach)]
            shifts = grid[np.argsort(grid[:,0]**2+2*grid[:,1]**2)]@np.stack([u,v])
        if toward is not None:
            shifts = shifts[np.argsort(np.linalg.norm(shifts-toward, axis=1))]
        # Dense, nearest-first batches. Stop as soon as a safe site exists.
        for start, end in ((0, 72), (72, 288), (288, 800), (800, len(shifts))):
            delta = shifts[start:end]
            if not len(delta):
                continue
            p = a.xy[i]+delta
            q = p[:, None]+np.array([x0*u+z0*v, x1*u+z0*v, x1*u+z1*v, x0*u+z1*v])
            check = np.concatenate([q, (q+np.roll(q, 1, axis=1))*.5], 1)
            at = np.column_stack((surface(town.s, p), surface(town.s, check.reshape(-1, 2)).reshape(-1, 8)))
            ok = (((at & 24)==0)&((at&7)!=6)).all(1)
            if paving:
                ok &= ((at&7)!=3).all(1)
            h = heights(town.s, p)
            ok &= abs(h-a.land[i])<(630 if a.name[i].startswith('high_') else 128)
            # Keep phone-number order stable; move a conflicting neighbour first.
            if a.name[i]=='phone_box':
                others = a.xy[(a.name=='phone_box')&(np.arange(len(a.name))!=i), 0]
                ok &= ((p[:, :1]>others)==(a.xy[i, 0]>others)).all(1)
            if a.name[i]=='street_loose_table' and len(group)>3 and not fine:
                canopy = sh.points(p)
                ok[town.wall_tree.query(canopy, predicate='dwithin', distance=625)[0]] = False
                shade = sh.points(p)
                near, which = self.index.query(shade, predicate='dwithin', distance=630)
                ok[near[(a.hi[which]>h[near]+845)&(a.lo[which]<h[near]+1120)&~np.isin(which, group)]] = False
            ids = np.flatnonzero(ok)
            if not len(ids):
                continue
            area = sh.polygons(q[ids])
            room = area
            if front:
                extended = q[ids].copy()
                extended[:, 2:] += front*v
                room = sh.polygons(extended)
            y = h[ids]
            bad = town.inside(room, y, y+max(840, a.hi[i]-a.lo[i]))
            pad = 258 if a.name[i]=='signpost' else 226
            if a.name[i]=='bench' and a.tests['away'][i] and toward is not None:
                bad |= town.hits('walk', room, 218)
                bad |= (surface(town.s,p[ids]+v*472)&8)!=0
            if sh.distance(self.entrance, a.area[i])<7*M:
                sep = 6.8 if a.name[i].startswith('high_') else 4.
                bad |= sh.distance(self.entrance, area)<sep*M
            bad |= town.hits('walk', area, pad) | town.hits('cross', area, M)
            if paving:
                pad = 98 if a.name[i]=='street_loose_bundle' else 17
                bad[self.kerbs.query(area, predicate='dwithin', distance=pad)[0]] = True
            bad |= town.hits('door', area, 35) | town.hits('lane', room, M*1.13)
            bad[self.bus.query(room, predicate='dwithin', distance=1.35*M)[0]] = True
            bad |= self.busy(room, ignore, gap)
            if a.name[i] not in ('phone_box','bench','post_box'):
                bad[self.approach.query(room, predicate='intersects')[0]] = True
            if bad.all():
                continue
            for m in np.flatnonzero(~bad):
                j = ids[m]
                shift = delta[j]
                if any(geom.distance(room[m])<gap for geom in self.placed.values()):
                    continue
                if np.ptp(heights(town.s, q[j]))>max(26, a.slope[i]+4) and len(group)==1:
                    continue
                for k in group:
                    self.t['p'][k, [0, 2]] = a.xy[k]+shift
                    self.travel[k] = shift
                    self.destination(k, shift)
                if fine and a.name[i]=='street_loose_table' and len(group)>3:
                    for k in group:
                        if a.name[k]=='parasol':
                            self.t['mesh'][k] = town.head[3]+town.names.index('folded_shade')
                self.placed[i] = room[m]
                return True
        if not fine:
            limit = max(reach, 4900 if a.name[i].startswith('street_loose_sack') else 2400)
            return self.move(group, limit, min(gap, 22), front, paving, span, toward, True)
        if a.name[i]=='phone_box' and i not in self.keep:
            # A parked van may leave the booth its square but no door swing.
            for turn in (16384,-16384):
                along, out = (v*-1, u) if turn>0 else (v, -u)
                door = sh.polygons(corners(a.xy[[i]], along[None], out[None], np.array([[-221,215,221,632]])))
                if (town.inside(door, a.lo[[i]], a.hi[[i]])[0] or self.busy(door, group, 24)[0]
                        or town.hits('door', door)[0] or any(p.intersects(door[0]) for p in self.placed.values())):
                    continue
                self.t['yaw'][i] = (int(self.t['yaw'][i])+turn)&65535
                self.destination(i, (out-v)*(.55*1024), turn)
                self.placed[i] = door[0]
                return True
        self.failed.append((str(a.name[i]), *(a.xy[i]/1024)))
        return False

    def approaches(self):
        """Reserve the threshold and the view from the opposite kerb of the Underground."""
        a, n = self.a, self.a.name
        self.entrance = sh.Point(204.37*1024, 275.96*1024)
        items = ['lamp_old','high_rail','high_fruit','high_scooter','high_pram','high_trolley']
        close = np.flatnonzero(np.isin(n, items) & (np.linalg.norm(a.xy-self.entrance.coords[0],axis=1)<7*M))
        for i in close:
            if n[i]=='lamp_old':
                dist = np.linalg.norm(self.lights[:, [0, 2]]-a.xy[i], axis=1)
                if dist.min()>4:
                    continue
            if self.move([i], 9800, gap=90, paving=True):
                if n[i]=='lamp_old':
                    self.changed[i] = dist.argmin()
        print('Station frontage',len(close),'moved',sum(k in self.travel for k in close))

    def seating(self):
        """At the kerb a bench facing the traffic would put feet on the tarmac.
        Use the inner pavement margin first. Leave park benches facing the green."""
        a, t = self.a, self.t
        turned = 0
        for i in np.flatnonzero((a.name=='bench') & a.street & a.tests['away'] & (a.dist<9*M)):
            if i in self.keep or i in self.travel or surface(self.town.s, a.xy[[i]])[0]&7==3:
                continue
            # The approach is now on the opposite side of a symmetrical seat.
            a.v[i] *= -1
            a.u[i] *= -1
            ok = self.move([i], 2650, front=380, paving=True, toward=-a.v[i]*1030)
            a.v[i] *= -1
            a.u[i] *= -1
            if ok:
                t['yaw'][i] = (int(t['yaw'][i])+32768)&65535
                self.destination(i, np.zeros(2), 32768)
                turned += 1
            elif self.failed and self.failed[-1][0]=='bench':
                self.failed.pop()  # Already clear looking in, no better seat.
        print('Pavement benches turned',turned)

    def services(self):
        """Keep the same roof and climb. Move all sections and handholds as one.
        Seek rear faces first, then a solid pier clear of the door on the same face."""
        a, t, town = self.a, self.t, self.town
        h = np.frombuffer(town.s[b'HOLD'], '<f4').copy().reshape(-1,12)
        packed = h.view('<u4')
        kinds = packed[:,8]&65535
        owners = packed[:,10]
        runs = {}
        for j in np.flatnonzero(np.isin(kinds, [1,2]) & (owners<len(town.pr))):
            runs.setdefault(tuple(h[j,[0,2]]),[]).append(j)
        rows = {}
        for i in np.flatnonzero(a.live & np.char.startswith(a.name, 'grip_')):
            if a.name[i].startswith(('grip_rungs_','grip_drain_')):
                rows.setdefault(tuple(a.xy[i]),[]).append(i)
        wall = np.frombuffer(town.s[b'WALL'], bodies.WALL)
        barriers = sh.STRtree(sh.linestrings(np.stack((wall['a'],wall['b']),1)))
        xy = t['p'][:,[0,2]].astype(float)
        occupied = sh.STRtree(sh.polygons(a.foot+(xy-a.xy)[:,None]))
        trim = np.char.startswith(a.name,'roof_eaves_') | np.char.startswith(a.name,'roof_roll_') | np.char.startswith(a.name,'roof_cope_')
        moved, remain = 0, []
        for key, group in rows.items():
            if key not in runs:
                continue
            ids = runs[key]
            i = min(group,key=lambda j:a.lo[j])
            ladder = a.name[i].startswith('grip_rungs_')
            if abs(a.lo[i]-a.land[i])>170 or np.any(kinds[ids]!=(2 if ladder else 1)):
                continue
            door = town.hits('door',a.area[[i]],100)[0]
            if not (door or (ladder and a.facing[i]>.36 and a.dist[i]<12*M)):
                continue
            owner = int(owners[ids[0]])
            roof = town.walls[owner]
            if not roof.is_valid:
                roof = roof.buffer(0)
            if roof.geom_type!='Polygon' or roof.is_empty or np.any(owners[ids]!=owner):
                continue
            src = a.xy[i]
            base = min(h[ids,1])
            top = max(h[ids,4])
            if abs(base-a.t['p'][i,1])>8 or abs(top-max(a.hi[j] for j in group))>100:
                continue
            edge = np.array(roof.exterior.coords)
            inset = 142 if ladder else 96
            half = 161 if ladder else 62
            sites = []
            for l,r in zip(edge,edge[1:]):
                length = np.linalg.norm(r-l)
                if length<2*half+160:
                    continue
                d = (r-l)/length
                n = d[::-1]*[1,-1]
                if not roof.exterior.is_ccw:
                    d,n,l = -d,-n,r
                same = n@a.v[i]>.97
                if not same and np.any(packed[ids,8]&(32<<16)):
                    continue
                dist = np.arange(half+36, length*.5, 75 if door else 146)
                for x in np.r_[dist, length-dist]:
                    q = l+d*x+n*inset
                    travel = np.linalg.norm(q-src)
                    if travel<155 or travel>21000:
                        continue
                    score = (4000 if same==ladder else 0)+min(x,length-x)+travel*.08
                    sites.append((score,q,d,n))
            if not sites:
                continue
            cost,p,u,v = [np.asarray(k) for k in zip(*sites)]
            land = heights(town.s,p)
            bad = (abs(land-base)>min(245,.065*(top-base)))|((surface(town.s,p)&15)>=6)
            bad |= ~sh.covers(roof,sh.points(p-v*(inset+355)))
            bounds = np.tile([-half,-49,half,364 if ladder else 258],(len(p),1))
            room = sh.polygons(corners(p,u,v,bounds))
            # Some terraces share an overlapping roof prism. An existing pipe can
            # slide along its own face, but may not enter a new neighbouring volume.
            j,k = town.wall_tree.query(room, predicate='intersects')
            block = (town.pr['hi'][k]>land[j]+74)&(town.pr['lo'][k]<top+166)
            if not ladder:
                old = town.wall_tree.query(sh.Point(src), predicate='within')
                same = (v[j]@a.v[i]>.995) & (np.abs((p[j]-src)@a.v[i])<28)
                block &= ~(same & np.isin(k,old))
            bad[j[block]] = True
            bad |= town.hits('door',room,26) | town.hits('lane',room,550)
            if ladder:
                # Prefer an exposed gable even when a fascia is on the rear elevation.
                glass = town.shops.query(room,predicate='intersects')[0]
                cost[np.unique(glass)] += 12000
            bad |= town.hits('walk',sh.points(p),half+219)
            bad[barriers.query(room,predicate='dwithin',distance=80)[0]] = True
            j,k = occupied.query(room,predicate='dwithin',distance=36)
            stop = a.live[k] & (a.hi[k]>land[j]+40) & (a.lo[k]<top) & ~np.isin(k,group)
            # The hopper feeds from this very gutter. Its eaves box spans the entire roof.
            stop &= ~(trim[k] & ((a.lo[k]>top-560) | (ladder & (a.lo[k]>base+1100))))
            bad[j[stop]] = True
            for j in np.argsort(cost+bad*1.e6):
                if bad[j]:
                    break
                if any(g.distance(room[j])<45 for g in self.placed.values()):
                    continue
                # Keep top exact. Grade the bottom section through to the original eaves.
                factor = (top-land[j])/(top-base)
                t['p'][np.ix_(group,[0,2])] = p[j]
                t['p'][group,1] = top+(a.t['p'][group,1]-top)*factor
                t['yaw'][group] = int(round(np.arctan2(u[j,1],u[j,0])*32768/np.pi))&65535
                t['scale'][group] = np.rint(a.t['scale'][group]*factor)
                for start in (0,3):
                    h[np.ix_(ids,[start,start+2])] = p[j]
                    h[ids,start+1] = top+(h[ids,start+1]-top)*factor
                h[ids,6:8] = v[j]
                self.placed[i] = room[j]
                moved += 1
                break
            if i not in self.placed and door:
                remain.append(tuple(np.round(src/1024,2).tolist()))
        town.s[b'HOLD'] = h.tobytes()
        print('Climb runs moved',moved,'tight piers within extra margin',len(remain))


    def place(self):
        a = self.a
        n, tests = a.name, a.tests
        self.approaches()
        first, second = overlaps(a)
        hit = np.zeros(len(n), bool)
        hit[np.r_[first, second]] = True
        obstruct = tests['door']|tests['cross']|tests['wall']|tests['walk']|tests['road']|tests['edge']
        eligible = np.flatnonzero(a.street&np.isin(n,['phone_box','post_box','street_loose_bundle','bin_street',
                                    'street_loose_table','street_loose_bent','bench','wheelie','bollard','newsstand']))
        touch = self.kerbs.query(a.area[eligible], predicate='dwithin', distance=14)[0]
        obstruct[eligible[touch]] = True
        obstruct |= (n=='signpost')&self.town.hits('walk', a.area, 261)
        # The rail chairs were split from one object. Preserve the seating arrangement.
        chairs = np.flatnonzero((n=='street_loose_bent')&a.live)
        for key in np.unique(a.t['seed'][chairs]):
            group = chairs[a.t['seed'][chairs]==key]
            if len(group)>2 and obstruct[group].any():
                self.move(group, 2840, paving=True)
        # A lamp has no seat or visit tied to its foot. Move its light with it.
        for i in np.flatnonzero(np.isin(n, ['lamp_double','lamp_old','lamp_tall'])&(hit|tests['cross']|tests['door']|tests['walk'])):
            if i in self.travel:
                continue
            want = a.xy[i]+(0 if n[i]=='lamp_old' else 1.3*1024)*a.v[i]
            dist = np.linalg.norm(self.lights[:, [0, 2]]-want, axis=1)
            j = dist.argmin()
            if dist[j]<4 and self.move([i], 1470, gap=150, paving=True):
                self.changed[i] = j
        for i in np.flatnonzero((n=='street_loose_bin0')&a.street):
            j = np.flatnonzero((n=='street_loose_bin1')&(np.linalg.norm(a.xy-a.xy[i], axis=1)<410))
            if len(j)==1 and (obstruct|hit)[[i, j[0]]].any():
                self.move([i, j[0]], 1760)
        sacks = np.flatnonzero(np.char.startswith(n, 'street_loose_sack'))
        tried = set()
        for i in sacks[(obstruct|hit)[sacks]]:
            if i in tried:
                continue
            group = sacks[np.linalg.norm(a.xy[sacks]-a.xy[i], axis=1)<335]
            if len(group)==4 and not any(k in self.travel for k in group):
                tried.update(group)
                self.move(group, 2000)
        for i in np.flatnonzero((n=='container') & a.street & hit):
            # Keep a stack plumb. A pair already separated by moving its mate is clear.
            group = [i]+list(np.flatnonzero((n=='container') & (a.lo>a.hi[i]-30) & (np.linalg.norm(a.xy-a.xy[i], axis=1)<20)))
            mates = [k for j,k in zip(first,second) if j==i]+[j for j,k in zip(first,second) if k==i]
            if any(n[j] not in ('pallet','barrel','crate') and j not in self.travel for j in mates):
                self.move(group, 3500)
        for i in np.flatnonzero((n=='skip')&hit):
            self.move([i], 2740)
        for i,j in zip(first, second):
            if n[i]==n[j]=='bollard_quay':
                self.move([j], 620, gap=80, paving=True)
        for i in np.flatnonzero((n=='newsstand')&(obstruct|hit)):
            self.move([i], 3550, front=170, paving=True, span=[-696,-270,696,356])
        for i in np.flatnonzero((n=='street_loose_table') & a.street):
            dist = np.linalg.norm(a.xy-a.xy[i], axis=1)
            seats = list(np.flatnonzero((n=='street_loose_bent')&(dist<320)))
            shade = list(np.flatnonzero((n=='parasol')&(dist<5)))
            if len(seats)==2 and (obstruct|hit)[[i]+seats+shade].any():
                group = [i]+seats+shade
                if self.move(group, 3130, paving=True, span=[-444,-210,444,210]):
                    # Leave both chairs facing the table, with their backs along the street.
                    for k, side in zip(seats, (-1, 1)):
                        offset = a.u[i]*side*302
                        self.t['p'][k, [0, 2]] = self.t['p'][i, [0, 2]]+offset
                        self.t['yaw'][k] = (int(self.t['yaw'][i])-side*16384)&65535
        for name in ('bench','phone_box','post_box','bin_street','bollard','wheelie','planter','signpost',
                     'grip_crate_0','crate','barrel','pallet','street_loose_bundle'):
            bad = obstruct.copy()
            if name in ('phone_box','post_box','bench'):
                bad |= tests['blocked']
            if name in ('pallet','crate','barrel','grip_crate_0','wheelie','street_loose_bundle'):
                bad |= hit
            if name=='street_loose_bundle':
                for k in np.flatnonzero(n==name):
                    if any(n[j]=='newsstand' and np.linalg.norm(a.xy[j]-a.xy[k])<900 for j in self.travel):
                        bad[k] = True
            for i in np.flatnonzero((n==name)&a.street&bad):
                if name in ('phone_box','post_box') and not obstruct[i] and hit[i]:
                    continue
                if name=='street_loose_bundle':
                    stalls = np.flatnonzero(n=='newsstand')
                    j = stalls[np.linalg.norm(a.xy[stalls]-a.xy[i], axis=1).argmin()]
                    aim = self.t['p'][j, [0,2]]+a.v[j]*670+a.u[j]*560-a.xy[i]
                    self.move([i], 5900, paving=True, toward=aim)
                else:
                    front = 360 if name in ('phone_box','bench','post_box') else 0
                    self.move([i], 3450, front=front, paving=name in ('post_box','phone_box','bin_street','bollard','signpost'))
        self.seating()
        self.services()
        self.t['yaw'][n=='signpost'] = 0
        # Recheck raised cloth after moving poles. Ignore cars entirely below the hem.
        tall = a.live & (a.hi-a.land>825) & (a.lo-a.land<1110) & (n!='parasol')
        feet = a.foot[tall]+(self.t['p'][tall][:, [0, 2]]-a.xy[tall])[:, None]
        tree = sh.STRtree(sh.polygons(feet))
        ids = np.flatnonzero((n=='parasol') & (self.t['mesh']==a.t['mesh']))
        touch = tree.query(sh.points(self.t['p'][ids][:, [0, 2]]), predicate='dwithin', distance=626)[0]
        self.t['mesh'][ids[touch]] = self.town.head[3]+self.town.names.index('folded_shade')

    def settle(self):
        a, t = self.a, self.t
        xy = t['p'][:, [0, 2]].astype(float)
        use = a.street & ~np.isin(a.name, ['railing','bollard_quay','fence_park','bed','column','cross','stall',
                                             'fountain','lamp_quay','bench_stone'])
        ids = np.flatnonzero(use)
        for i in self.travel:
            if not use[i]:
                t['p'][i, 1] += heights(self.town.s, xy[i:i+1])[0]-a.land[i]
        y, mat = deck(self.town, xy[ids])
        old = a.t['p'][ids, 1]
        y -= np.where(np.isin(a.name[ids], list(LOW)+['skip']), 0, a.bounds[ids, 1])
        ok = (abs(old-y)<155)&(mat>=0)
        for k, i in enumerate(ids):
            if i in self.travel or (ok[k] and abs(y[k]-old[k])>13):
                if a.name[i].startswith('lamp_') and i not in self.changed:
                    want = a.xy[i]+(0 if a.name[i]=='lamp_old' else 1.3*1024)*a.v[i]
                    dist = np.linalg.norm(self.lights[:, [0, 2]]-want, axis=1)
                    if dist.min()<4:
                        self.changed[i] = dist.argmin()
                t['p'][i, 1] = y[k] if ok[k] else heights(self.town.s, xy[i:i+1])[0]
        high = np.array([k for k in self.travel if a.name[k].startswith('high_')],int)
        if len(high):
            y, mat = deck(self.town, xy[high])
            t['p'][high,1] = y-a.bounds[high,1]
        for i,j in self.changed.items():
            self.lights[j, :3] += t['p'][i]-a.t['p'][i]
        self.town.s[b'LAMP'] = self.lights.tobytes()
        self.town.s[b'WPLC'] = self.places.tobytes()



EXTRAS = ['folded_shade', 'stop_tap', 'dropped_glove', 'brick_ends']


def register(town):
    """Append prop numbers, moving only the ground meshes. No vehicle indices change."""
    s = town.s
    mesh = np.frombuffer(s[b'MESH'], MESH)
    new = np.zeros(len(EXTRAS), MESH)
    new['near'] = [3*M, 13*M, 0]
    new['near'][0] = [11*M, 42*M, 0]
    first = town.head[4]
    s[b'MESH'] = np.concatenate([mesh[:first], new, mesh[first:]]).tobytes()
    chunks = np.frombuffer(s[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(new)
    s[b'CHNK'] = chunks.tobytes()
    # A tied umbrella has the same base and mass. Shorten the cloth cylinder alone.
    rows = np.zeros(len(new), bodies.BODY)
    shade = np.frombuffer(s[b'BODY'], bodies.BODY)[town.names.index('parasol')]
    part = np.frombuffer(s[b'PART'], bodies.PART)[shade['first']:][:shade['parts']].copy()
    part['half'][-1] = [113, 290, 113]
    part['mid'][-1, 1] = 800
    rows[0] = shade
    rows[0]['half'][[0,2]] = 130
    rows[0]['first'] = len(s[b'PART'])//bodies.PART.itemsize
    s[b'BODY'] = bytes(s[b'BODY'])+rows.tobytes()
    s[b'PART'] = bytes(s[b'PART'])+part.tobytes()
    s[b'PNAM'] += b''.join((n+'\0').encode() for n in EXTRAS)
    town.names.extend(EXTRAS)
    town.kind = np.r_[town.kind, np.asarray(EXTRAS)]
    town.head[4] += len(new)
    town.bounds = np.vstack([town.bounds, np.zeros((len(new), 10))])
    town.bounds[first:,6:] = [[-130,-130,130,130],[-53,-65,53,65],[-40,-45,45,60],[-72,-40,64,67]]


def details(town, fit):
    """Small ground ironwork in the service strip. Reject a tilted or cut slab."""
    t, a = fit.t, fit.a
    rng = np.random.default_rng(1997)
    catalog = {n: town.head[3]+town.names.index(n) for n in EXTRAS}
    for i, name in enumerate(town.kind):
        if name in ('high_drain','high_grating','high_coal_hole','high_leaves','high_hopscotch','high_butts'):
            b = town.bounds[i+town.head[3]]
            if b[1]>-1 and b[4]<16:
                catalog.setdefault(name, i+town.head[3])
    # Work out from fixed street furniture and from the service side of house fronts.
    ids = np.flatnonzero(np.isin(a.name, ['lamp_tall','lamp_double','lamp_old','bin_street','bollard',
                                          'post_box','bench','phone_box'])&a.street)
    ids = ids[rng.permutation(len(ids))]
    u, v = a.u[ids], a.v[ids]
    p = t['p'][ids][:, [0, 2]]+u*(rng.choice([-1.,1.],len(u))*rng.uniform(460, 1550, len(u)))[:, None]
    anchor = t['yaw'][ids]
    names = rng.choice(['high_drain','high_grating','high_coal_hole','high_leaves','high_butts'],
                       size=len(ids), p=[.41,.19,.16,.18,.06]).astype('U24')
    # Stop taps on serviced streets. Rare lost gloves, a few chips of brick.
    pick = rng.random(len(ids))
    names[pick<.24] = 'stop_tap'
    names[(pick<.066)&(a.dist[ids]>5*M)] = 'brick_ends'
    names[pick<.018] = 'dropped_glove'
    want = np.where(np.isin(a.name[ids], ['lamp_old','lamp_tall','lamp_double']), .68, .45)
    keep = (rng.random(len(ids))<want)&np.isin(names, list(catalog))
    p, anchor, names = p[keep], anchor[keep], names[keep]
    number = np.array([catalog[n] for n in names], int)
    u, v = frame(anchor)
    q = corners(p, u, v, town.bounds[number, 6:]+[-20,-20,20,20])
    area = sh.polygons(q)
    use = ~town.inside(area, heights(town.s, p), heights(town.s, p)+300)
    for key, pad in [('walk', 370), ('cross', 650), ('lane', 540), ('door', 100)]:
        use &= ~town.hits(key, area, pad)
    use[fit.bus.query(area, predicate='dwithin', distance=1160)[0]] = False
    use[fit.approach.query(area, predicate='dwithin', distance=190)[0]] = False
    xy = t['p'][:, [0, 2]].astype(float)
    shapes = sh.polygons(a.foot+(xy-a.xy)[:, None])
    occupied = a.live & (a.lo<a.land+900)&(a.hi>a.land-48)
    use[sh.STRtree(shapes[occupied]).query(area, predicate='dwithin', distance=160)[0]] = False
    # Avoid static quest dressing and variable shop boards on the bespoke High Street.
    use &= (abs(p[:,0]/1024-201)>10)|(abs(p[:,1]/1024-265)>15)
    i = np.flatnonzero(use)
    foot = np.concatenate((p[i,None], q[i]), axis=1)
    y, mat = deck(town, foot.reshape(-1, 2))
    y, mat = y.reshape(-1, 5), mat.reshape(-1, 5)
    ok = np.isin(mat, [MAT['paving'],MAT['cobbles'],MAT['setts'],MAT['yorkstone']]).all(1)
    ok &= np.ptp(y, axis=1)<4
    places = []
    for j in np.flatnonzero(ok):
        k = i[j]
        if any(np.linalg.norm(r['p'][[0, 2]]-p[k])<2700 for r in places):
            continue
        r = np.zeros((), THING)
        r['mesh'], r['yaw'], r['scale'] = number[k], anchor[k], 4096
        r['p'] = (p[k,0], max(y[j])+1, p[k,1])
        r['far'], r['tint'], r['seed'] = 13*M, 0xffffffff, rng.integers(1, 0xffffff)
        if names[k] in ('dropped_glove','stop_tap'):
            from kit import rgb
            r['tint'] = rgb(83, 36, 41) if names[k]=='dropped_glove' else rgb(60, 65, 62)
        if names[k] in ('dropped_glove','brick_ends','high_leaves','high_butts'):
            r['yaw'] = rng.integers(0,65536)
        places.append(r)
    print('Added',len(places), 'in the service strip')
    return np.array(places, THING)


def models(town):
    import props
    import street_things
    s = town.s
    mesh = np.frombuffer(s[b'MESH'], MESH).copy()
    nv, ni = len(s[b'VERT'])//16, len(s[b'INDX'])//4
    verts, idx = [], []
    kinds = {'newsstand','barrel','phone_box','post_box','bin_street','parasol','skip','signpost','lamp_double','railing','shelter'}
    bespoke = {'high_cable','high_finger','high_pillar'}
    for j,name in enumerate(town.kind):
        if name not in kinds and name not in EXTRAS and name not in bespoke:
            continue
        row = mesh[town.head[3]+j]
        row['base'] = base = nv
        row['scale'] = scale = 1/4 if name=='lamp_double' else 1/16
        points = []
        for level in range(3 if name in bespoke else 2):
            if name in bespoke:
                shape = street_things.model(name[5:], level, 0)
            elif name in EXTRAS:
                shape = getattr(props, name)(level==0)
            else:
                shape = props.PROPS[name][0](level==0)
            if name=='newsstand':
                # A shallow pavement bookstall. Keep the counter and header at adult height.
                from mesh import Mesh
                shape = Mesh().add(shape, scale=(.84, 1., .55))
            v, ix, _ = shape.finish(scale)
            row['first'][level], row['count'][level] = ni, len(ix)
            verts.append(v.tobytes())
            idx.append((ix+np.uint32(nv-base)).astype('<u4').tobytes())
            points.append(v['p'].astype(float)*scale)
            nv, ni = nv+len(v), ni+len(ix)
        if name not in bespoke:
            row['first'][2], row['count'][2] = row['first'][1], row['count'][1]
        points = np.concatenate(points)
        row['c'] = (points.min(0)+points.max(0))/2
        row['r'] = np.linalg.norm(np.ptp(points, axis=0))/2
    s[b'MESH'] = mesh.tobytes()
    # Extend only the small tables and stream the original vertex/index banks untouched.
    return {b'VERT': b''.join(verts), b'INDX': b''.join(idx)}


def collisions(town):
    s = town.s
    body = np.frombuffer(s[b'BODY'], bodies.BODY).copy()
    parts = np.frombuffer(s[b'PART'], bodies.PART).copy()
    # Match plinths, not the narrow shafts. Leave break-off impulses and mass unchanged.
    for name, radius in dict(lamp_double=110, lamp_tall=95, lamp_old=104, lamp_quay=90,
                             bollard=62, bollard_quay=130, bin_street=128, post_box=112).items():
        if name not in town.names:
            continue
        b = body[town.names.index(name)]
        if not b['kind'] or not b['parts']:
            continue
        p = parts[b['first']:][:b['parts']]
        if p['shape'][0]!=1:
            continue
        p['half'][0, [0, 2]] = radius
        b['half'][[0, 2]] = np.maximum(b['half'][[0, 2]], radius)
    if 'newsstand' in town.names:
        b = body[town.names.index('newsstand')]
        p = parts[b['first']:][:b['parts']]
        for field in ('mid','half'):
            b[field] *= [.84, 1., .55]
            p[field] *= [.84, 1., .55]
    s[b'BODY'], s[b'PART'] = body.tobytes(), parts.tobytes()


def reindex(town, t, extra, old, new):
    s = town.s
    chunks = np.frombuffer(s[b'CHNK'], CHNK).copy()
    end = int(chunks['things'][:, 1].sum())
    table = np.concatenate([t, extra])
    cell = np.clip(table['p'][:, [0,2]]//32768, 0, 15).astype(int)@[16,1]
    cell[end:len(t)] = len(chunks)
    order = np.argsort(cell, kind='stable')
    remap = np.argsort(order)[:len(t)]
    edges = np.searchsorted(cell[order], np.arange(len(chunks)+1))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    assert table[order][remap].tobytes()==t.tobytes()
    original = np.frombuffer(s[b'THNG'], THING)
    if b'HOLD' in s:
        hold = np.frombuffer(s[b'HOLD'], '<u4').copy().reshape(-1, 12)
        owners = hold[:, 10]
        mask = (owners>=2**31)&(owners!=0xffffffff)
        keys = owners[mask]-np.uint32(2**31)
        shift = t['p'][keys]-original['p'][keys]
        coord = hold.view('<f4')
        kiosks = town.kind[t['mesh'][keys]-town.head[3]]=='newsstand'
        k = keys[kiosks]
        u, v = frame(t['yaw'][k])
        for start in (0, 3):
            p = coord[mask, start:start+3]
            d = p[kiosks][:, [0,2]]-original['p'][k][:, [0,2]]
            d = .84*(d*u).sum(1)[:, None]*u+.55*(d*v).sum(1)[:, None]*v
            p[np.ix_(kiosks, [0,2])] = original['p'][k][:, [0,2]]+d
            coord[mask, start:start+3] = p+shift
        owners[mask] = remap[keys]+2**31
        if len(hold):
            grid = ((coord[:, [0,2]]+coord[:, [3,5]])/8192).astype(int)
            ids = grid@[1,128]
            perm = np.argsort(ids, kind='stable')
            hold = hold[perm]
            s[b'HCEL'] = np.searchsorted(ids[perm], np.arange(len(s[b'HCEL'])//4)).astype('<u4').tobytes()
        s[b'HOLD'] = hold.tobytes()
    for tag, cols in [(b'ROOM', 21), (b'CFIT', 1)]:
        if tag in s:
            rows = np.frombuffer(s[tag], '<u4').copy().reshape(-1, cols)
            refs = rows[:, -1]
            valid = refs!=0xffffffff
            refs[valid] = remap[refs[valid]]
            s[tag] = rows.tobytes()
    if (old/'finds.json').exists():
        records = json.loads((old/'finds.json').read_text('utf8'))
        for f in records:
            f['thing'] = int(remap[f['thing']])
        (new/'finds.json').write_text(json.dumps(records, indent=2)+'\n', encoding='utf8', newline='\n')
    s[b'THNG'], s[b'CHNK'] = table[order].tobytes(), chunks.tobytes()


def load(path):
    with path.open('rb') as f:
        magic, *head = struct.unpack('<8s6I', f.read(32))
        if magic!=b'TRCITY01':
            raise ValueError(path)
        order, sec = [], {}
        for tag, size, at, n in struct.iter_unpack('<4sIQQ', f.read(head[0]*24)):
            order.append((tag, size))
            sec[tag] = np.memmap(path, dtype='u1', mode='r', offset=at, shape=n) if n else b''
    sec[b'PNAM'] = bytes(sec[b'PNAM'])
    return head, order, sec


def save(path, head, order, sec, tail):
    pos = 32+24*len(order)
    entries = []
    for tag, size in order:
        pos = (pos+15)&~15
        n = len(sec[tag])+len(tail.get(tag, b''))
        entries.append((tag, size, pos, n))
        pos += n
    tmp = path.with_suffix('.trc.new')
    with tmp.open('wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head))
        for e in entries:
            f.write(struct.pack('<4sIQQ', *e))
        for tag, _, at, _ in entries:
            f.write(bytes(at-f.tell()))
            f.write(sec[tag])
            f.write(tail.get(tag, b''))
    tmp.replace(path)


def refit(old, new):
    if old.resolve()==new.resolve():
        raise ValueError('separate output folder required')
    head, order, s = load(old/'city.trc')
    if b'folded_shade\0' in s[b'PNAM']:
        import shutil
        new.mkdir(exist_ok=True, parents=True)
        for name in ('city.trc','finds.json'):
            if (old/name).exists():
                shutil.copyfile(old/name, new/name)
        return
    town = Map(head, s)
    register(town)
    a = Survey(town, np.frombuffer(s[b'THNG'], THING))
    fit = Fit(town, a)
    fit.place()
    fit.settle()
    print('Relocated', len(fit.travel), 'linked lights', len(fit.changed),
          'folded shades', (fit.t['mesh']!=a.t['mesh']).sum())
    print('No clear site', [(n, round(float(x),2), round(float(z),2)) for n,x,z in fit.failed])
    extra = details(town, fit)
    assert len(extra)<=4000
    new.mkdir(exist_ok=True, parents=True)
    reindex(town, fit.t, extra, old, new)
    collisions(town)
    tail = models(town)
    save(new/'city.trc', head, order, s, tail)


if __name__=='__main__':
    refit(*map(Path, sys.argv[1:]))

