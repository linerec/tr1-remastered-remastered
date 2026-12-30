"""run.py fit_j_solid OLD_FOLDER NEW_FOLDER. Static contacts from the final near meshes."""
from collections import Counter
from pathlib import Path
import math
import sys

import numpy as np
import shapely as g

import addcar
import bodies
import facade
from fit_climb import FACE, SOLID, CUT, STREET, TREAD, ROOF, FITTING, PRISM, transform, area
from pack import CHNK, FACADE, MESH, THING, VERTEX, Solid

M = 434.
PLAT = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'),
                 ('flags', '<u4'), ('pad', '<u4', 3)])
CARS = ('hatch80', 'hatch90', 'saloon', 'city', 'estate', 'coupe', 'executive', 'people', 'taxi',
        'van_small', 'van_large', 'minibus', 'ice_van')
EXCLUDE = ('water', 'grass', 'paintline', 'leaves', 'cloth', 'fabric', 'poster', 'weed', 'ivy',
           'net', 'flowers', 'fence_mesh', 'ground_edge', 'tree_ground', 'roof_marks', 'gables_marks')


class Fit:
    def __init__(self, head, sec):
        self.head, self.sec = head, sec
        self.names = sec[b'PNAM'].decode().rstrip('\0').split('\0')
        self.mats = sec[b'MATS'].decode().rstrip('\0').split('\0')
        self.exclude = [i for i, m in enumerate(self.mats) if m in EXCLUDE or 'marks_' in m]
        self.mesh = self.read(b'MESH', MESH)
        self.v = self.read(b'VERT', VERTEX)
        self.ix = self.read(b'INDX', '<u4')
        self.th = self.read(b'THNG', THING)
        self.rings = self.read(b'RING', '<f4').reshape(-1, 2)
        self.pr = self.read(b'PRSM', PRISM).copy()
        self.parts = self.read(b'PART', bodies.PART)
        self.body = self.read(b'BODY', bodies.BODY).copy()
        self.h = self.read(b'HGHT', '<i2').reshape((head[1]*2+1,)*2)
        self.new_parts, self.walls, self.faces, self.solids = [], [], [], []
        self.count = Counter()
        self.moving = set()
        if b'TOYS' in sec:
            for a, n in np.frombuffer(sec[b'TOYS'], '<i4').reshape(-1, 24)[:, 8:10]:
                if a >= 0 and n > 0:
                    self.moving.update(range(int(a), min(int(a+n), len(self.th))))

    def read(self, tag, dtype):
        return np.frombuffer(self.sec[tag], dtype)

    def triangles(self, m):
        mesh = self.mesh[m]
        a, n = int(mesh['first'][0]), int(mesh['count'][0])
        ids, ix = np.unique(self.ix[a:a+n], return_inverse=True)
        v = self.v[ids+mesh['base']]
        ix = ix.reshape(-1, 3)
        p = v['p'].astype(float)*float(mesh['scale'])
        return p[ix], v['n'][ix[:, 0], 1], v['m'][ix[:, 0]]

    def ground(self, xz):
        q = np.clip(xz/512, 0, len(self.h)-1.001)
        i, j = q.astype(int).T
        u, v = q.T-[i, j]
        h = self.h
        return ((1-u)*h[i, j]+u*h[i+1, j])*(1-v)+((1-u)*h[i, j+1]+u*h[i+1, j+1])*v

    def support(self, tri, layer):
        if not len(tri):
            return
        f = np.empty(len(tri), FACE)
        f['p'], f['layer'] = tri, layer
        self.faces.append(f)

    def block(self, ring, low, high, layer):
        if high-low < 4 or not 3 <= len(ring) <= 8:
            return
        a = np.asarray(ring)
        b = np.roll(a, 1, axis=0)
        signed = (b[:, 0]*a[:, 1]-b[:, 1]*a[:, 0]).sum()
        if abs(signed) < 1200:
            return
        s = np.zeros((), SOLID)
        s['p'][:len(a)] = a if signed > 0 else a[::-1]
        s['low'], s['high'], s['n'], s['layer'] = low, high, len(a), layer
        self.solids.append(s)

    def wall(self, a, b, half, low, high, matter):
        if high-low > 4 and math.dist(a, b) > 8:
            self.walls.append((a, b, half, low, high, bodies.MATTER[matter]))

    def boxes(self, i, bounds):
        """Keep the aggregate mass, break impulse and feel. Leave old PART ranges intact."""
        row = self.body[i]
        lo, hi = np.array(bounds, float).transpose(1, 0, 2)
        if np.any(hi-lo < 6) or len(lo) > 16:
            return
        p = np.zeros(len(lo), bodies.PART)
        p['half'], p['mid'] = (hi-lo)*.5, (hi+lo)*.5
        volume = np.prod(hi-lo, axis=1)
        p['share'] = volume/volume.sum()
        low, high = lo.min(0), hi.max(0)
        row['mid'], row['half'] = (low+high)*.5, (high-low)*.5
        row['first'], row['parts'] = len(self.parts)+len(self.new_parts), len(p)
        self.new_parts.extend(p)

    def replacements(self):
        # CFIT contains THNG numbers, not mesh numbers. Reused slots still
        # occur in it. A fixed street prop with no replacement must keep
        # its own BODY. Retain the length and order of the exclusion list.
        skip = self.read(b'CFIT', '<u4').copy()
        ground = self.ground(self.th['p'][:, [0, 2]])
        fixed = self.body['kind']==bodies.FIXED
        eligible = fixed & (self.body['parts']!=0) & ((self.body['flags'] & bodies.BREAKS)==0)
        for i, name in enumerate(self.names):
            if name.startswith(('ship_', 'grip_', 'nod_', 'ride_', 'roof', 'wheel_', 'galloper')) or any(
                    tag in name for tag in ('dormer', 'skylight', 'tank', 'duct', 'vent', 'ac_unit', 'parapet',
                                            'shed', 'lift_house', 'dome', 'flue', 'chimney', 'aerial', 'wire_', 'cable.', 'cable_')):
                eligible[i] = False
        active = eligible[self.th['mesh']-self.head[3]] & (self.th['far']>0) & ((self.th['flags'] & 0x6000)==0)
        active &= np.abs(self.th['p'][:, 1]-ground)<950
        if self.moving:
            active[sorted(self.moving)] = False
        chosen = (skip<len(active)) & active[np.minimum(skip, len(active)-1)]
        self.count['fixed street bodies restored'] = len(np.unique(skip[chosen]))
        # Prefer a retired instance for compatibility with packers that
        # remap all THNG references, including ignored ones.
        unused = np.flatnonzero((self.th['far']<=0) & (self.body['kind'][self.th['mesh']-self.head[3]]==0))
        if not len(unused):
            unused = np.flatnonzero(self.body['kind'][self.th['mesh']-self.head[3]]==0)
        if len(unused):
            skip[chosen] = unused[0]
            self.sec[b'CFIT'] = skip.tobytes()

    def furniture(self):
        for i, name in enumerate(self.names):
            r = self.body[i]
            if not r['kind']:
                continue
            base = name.removesuffix('_worn').removesuffix('_dented')
            if base in CARS and r['parts'] == 1 and r['kind'] == bodies.LOOSE:
                p, _, m = self.triangles(i+self.head[3])
                # Measure the sheet metal. Ignore mirrors, aerials, lamps and the paint on glass.
                skin = p[np.isin(m, [self.mats.index(s) for s in ('carpaint', 'carglass', 'rubber')])].reshape(-1, 3)
                if len(skin) < 100:
                    continue
                wide = np.percentile(abs(skin[:, 0]), 98)
                back, front = np.percentile(skin[:, 2], [.25, 99.75])
                if not 290 < wide < 580 or front-back < 1200:
                    continue
                # Use low, connected slabs for the bumpers, then the narrower cabin.
                # The moving deck supplies the exact windscreen incline to her feet.
                roof = np.percentile(skin[:, 1], 99.6)
                lower = min(roof*.68, 405.)
                cabin = skin[skin[:, 1] > lower+40]
                if len(cabin)<20 or roof < lower+80:
                    continue
                box = []
                for j, (a, b) in enumerate(((0., .09), (.09, .91), (.91, 1.))):
                    start, end = back+a*(front-back), back+b*(front-back)
                    strip = skin[(skin[:, 2] >= start) & (skin[:, 2] <= end) & (skin[:, 1] < lower)]
                    w = min(wide, np.percentile(abs(strip[:, 0]), 90)) if len(strip) and j != 1 else wide
                    w = max(w, .8*wide)
                    box.append(((-w, 0, start), (w, lower, end)))
                for a, b in ((lower, (lower+roof)*.5), ((lower+roof)*.5, roof)):
                    band = cabin[cabin[:, 1] >= a]
                    if len(band) < 10:
                        break
                    w = min(wide, np.percentile(abs(band[:, 0]), 95))
                    z0, z1 = np.percentile(band[:, 2], [1, 99])
                    box.append(((-w, a, z0), (w, b, z1)))
                if len(box) == 5:
                    self.boxes(i, box)
                    self.count['vehicle shapes'] += 1
            if name == 'skip' and r['parts'] == 1:
                p, _, mat = self.triangles(i+self.head[3])
                x, y, z = np.unique(p.reshape(-1, 3), axis=0).T
                w, h, d = np.max(abs(x)), max(y), np.max(abs(z))
                # Only open the bin when it has no visible load or cover.
                flat = p[(np.ptp(p[:, :, 1], axis=1)<5) & (p[:, :, 1].min(1)>h*.5)]
                load = p[mat==self.mats.index('gravel')]
                if len(load):
                    # Tapered walls, a rolled lip and the gravel just below.
                    base = p[p[:, :, 1].max(1)<h*.15]
                    if len(base):
                        x0, _, z0 = abs(base.reshape(-1, 3)).max(0)
                        lip = np.median(load[:, :, 1])
                        self.boxes(i, [((-x0, 0, -z0), (x0, h*.32, z0)),
                                       ((-(x0+w)/2, h*.32, -(z0+d)/2), ((x0+w)/2, h*.74, (z0+d)/2)),
                                       ((-w, h*.74, -d), (w, lip, d)),
                                       ((-w, lip, -d), (-w+48, h, d)), ((w-48, lip, -d), (w, h, d)),
                                       ((-w+48, lip, -d), (w-48, h, -d+48)), ((-w+48, lip, d-48), (w-48, h, d))])
                        self.count['loaded skip shapes'] += 1
                elif area(flat).sum() < 2*w*d:
                    self.boxes(i, [((-w+65, 0, -d+45), (w-65, 45, d-45)),
                                   ((-w, 45, -d), (w, h, -d+42)), ((-w, 45, d-42), (w, h, d)),
                                   ((-w, 45, -d+42), (-w+55, h, d-42)), ((w-55, 45, -d+42), (w, h, d-42))])
                    self.count['open skip shapes'] += 1
            if name == 'stall' and r['parts'] == 2:
                p, _, m = self.triangles(i+self.head[3])
                q = p[~np.isin(m, self.exclude)].reshape(-1, 3)
                counter = q[(q[:, 1] >= 0) & (q[:, 1] < 550)]
                cap = q[q[:, 1] > 780]
                if len(cap) and len(counter):
                    bottom, top = counter.min(0), counter.max(0)
                    bottom[1] = 0
                    # Four timbers leave both ends open above the counter.
                    x, z = np.percentile(abs(cap[:, [0, 2]]), 95, axis=0)-24
                    frame = [((a-17, top[1], b-17), (a+17, cap[:, 1].min(), b+17))
                             for a in (-x, x) for b in (-z, z)]
                    # The cap falls towards the counter with the cloth on it: strips
                    # a palm's breadth under it, or the timber takes her feet first.
                    lo, hi = cap.min(0), cap.max(0)
                    z = np.linspace(lo[2], hi[2], 5)      # broad enough to be a foothold
                    ends = [cap[abs(cap[:, 2]-e) < 60, 1].max() for e in (lo[2], hi[2])]
                    y = np.interp(z, [lo[2], hi[2]], ends)
                    roof = [((lo[0], min(lo[1], t-24), a), (hi[0], t, b))
                            for a, b, t in zip(z, z[1:], np.minimum(y[1:], y[:-1])-17)]
                    self.boxes(i, [(bottom, top), *frame, *roof])
                    self.count['stall shapes'] += 1

    def fronts(self):
        fronts = self.read(b'FACD', FACADE)
        grid = self.read(b'GRID', '<u2').copy()
        owner = self.read(b'CELL', '<u4')
        sizes = self.read(b'MODS', '<f4').reshape(-1, 2)
        # A small projecting sill must not pinch an existing narrow
        # alley closed against an opposing facade.
        tree = g.STRtree([g.Polygon(self.rings[a:a+n]) for a, n, _, _ in self.pr])
        for name in ('bay', 'gutter', 'house_ground', 'house_ground_arch'):
            module = facade.NAMES.index(name)
            p, ny, mat = self.triangles(module)
            # A canted bay is one solid prism, following its own four-sided cap.
            if name == 'bay':
                top = p[(ny > 115) & (area(p) > 40000) & (p[:, :, 1].min(1) >= sizes[module, 1]-2)]
                if not len(top):
                    continue
                ring = g.convex_hull(g.multipoints(top[:, :, [0, 2]].reshape(-1, 2)))
                outline = np.asarray(ring.exterior.coords[:-1])
            elif name == 'gutter':
                end = p.reshape(-1, 3)
                lip = end[end[:, 2] > end[:, 2].max()*.55]
                bottom, crown = lip[:, 1].min(), lip[:, 1].max()
                reach = lip[:, 2].max()
                lip_top = p[(ny>45) & (area(p)>1500) & (p[:, :, 2].max(1)>40)]
            else:
                # A sill, not a solid stripe across the entire window bay.
                q = p[(ny > 110) & (p[:, :, 2].max(1)>24) & (p[:, :, 1].max(1)<650)]
                if not len(q):
                    continue
                lo, hi = q.reshape(-1, 3).min(0), q.reshape(-1, 3).max(0)
                if hi[0]-lo[0] > sizes[module, 0]*.8:
                    continue
            for cell in np.flatnonzero(grid==module):
                f = fronts[owner[cell]]
                row, col = divmod(int(cell)-int(f['grid']), int(f['cols']))
                w, h = f['cell'].astype(float)
                u, v = f['along'].astype(float)
                centre = f['o'].astype(float)+[u*(col+.5)*w, row*h, v*(col+.5)*w]
                xz = centre[[0, 2]]
                along, out = np.array([u, v]), np.array([v, -u])
                sx, sy = f['cell']/sizes[module]
                if name == 'bay':
                    r = xz+outline[:, :1]*sx*along+outline[:, 1:]*out
                    # Two opposed oriels need room for both cheeks
                    # and a walking lane. Use the existing flush sash
                    # in a narrow side yard, on the picture as well.
                    line = g.LineString([xz+along*s*w*.19+out*490 for s in (-1, 1)])
                    near = tree.query(line, predicate='dwithin', distance=435)
                    if np.any((self.pr['low'][near]<centre[1]+h) & (self.pr['high'][near]>centre[1]+80)):
                        grid[cell] = facade.NAMES.index('sash_2')
                        self.count['side yard sashes'] += 1
                        continue
                    self.block(r, centre[1], centre[1]+h, FITTING)
                    self.support(transform(top*[sx, sy, 1], centre, (u, v)), FITTING)
                elif name == 'gutter':
                    # A WALL makes a level stand over the hollow behind
                    # the lip. Keep side contact and use the curved top.
                    a, b = xz-along*w*.5, xz+along*w*.5
                    self.block([a, b, b+out*reach, a+out*reach],
                               centre[1]+bottom*sy, centre[1]+crown*sy, FITTING)
                    self.support(transform(lip_top*[sx, sy, 1], centre, (u, v)), FITTING)
                elif row == 0:
                    line = g.LineString([xz+along*s*sx+out*190 for s in (lo[0], hi[0])])
                    other = tree.query(line, predicate='dwithin', distance=160)
                    if np.any((self.pr['low'][other]<centre[1]+740) & (self.pr['high'][other]>centre[1]+110)):
                        continue
                    mid = xz+out*hi[2]*.5
                    self.wall(mid+along*lo[0]*sx, mid+along*hi[0]*sx, hi[2]*.5,
                              centre[1]+(hi[1]-44)*sy, centre[1]+hi[1]*sy, 'stone')
                else:
                    continue
                self.count[name] += 1
        self.sec[b'GRID'] = grid.tobytes()

    def doorways(self):
        # Preserve the facade-to-lot match. The original outline starts
        # at the lintel. Below it the returns stop at the inset door.
        grid = self.read(b'GRID', '<u2')
        fronts = self.read(b'FACD', FACADE)
        rooms = set(self.read(b'ROOM', '<u4').reshape(-1, 21)[:, 12]) if b'ROOM' in self.sec else set()
        types = {facade.NAMES.index('shop_door'): 86, facade.NAMES.index('shop_plate_door'): 52}
        edges = {}
        for i, (a, n, low, high) in enumerate(self.pr):
            if n>16 or high-low<1450:
                continue
            poly = self.rings[a:a+n].astype(float)
            for p, q in zip(poly, np.roll(poly, -1, 0)):
                edges.setdefault(tuple(np.rint(p/16)), []).append((i, p, q))
        cuts = {}
        for idx, f in enumerate(fronts):
            if idx in rooms or f['rows']!=1:
                continue
            row = grid[f['grid']:int(f['grid'])+int(f['cols'])]
            if not any(m in types for m in row):
                continue
            xz = f['o'][[0, 2]].astype(float)
            along = f['along'].astype(float)
            out = np.array([along[1], -along[0]])
            w, h = f['cell'].astype(float)
            top = f['o'][1]+h*(1428/1792)
            end = xz+along*(w*len(row))
            for i, p, q in edges.get(tuple(np.rint(xz/16)), ()):
                if math.dist(p, xz)>6 or math.dist(end, q)>6 or self.pr['high'][i]<top+100 or self.pr['low'][i]>f['o'][1]+30:
                    continue
                for col, m in enumerate(row):
                    if m not in types:
                        continue
                    right = (col+1-types[m]/2048)*w
                    left = right-390*w/2048
                    if right-left<248:
                        continue
                    door = g.Polygon([xz+along*s+out*z for s, z in
                                      ((left, 40), (right, 40), (right, -324), (left, -324))])
                    cuts.setdefault(i, []).append((door, top, left, right, xz, along, f['o'][1]))
                break
        for i, doors in cuts.items():
            a, n, low, _ = self.pr[i]
            wall = g.Polygon(self.rings[a:a+n])
            if not wall.is_valid:
                continue
            remaining = wall.difference(g.union_all([d[0] for d in doors]))
            if (not isinstance(remaining, g.Polygon) or remaining.is_empty or len(remaining.interiors)
                    or wall.area-remaining.area<.78*sum((d[3]-d[2])*324 for d in doors)
                    or remaining.area<wall.area*.88):
                continue
            pieces = g.get_parts(g.constrained_delaunay_triangles(remaining))
            if not len(pieces) or g.area(pieces).min()<610:
                continue
            head = min(d[1] for d in doors)
            self.pr['low'][i] = head
            for part in pieces:
                self.block(part.exterior.coords[:-1], low, head, TREAD)
            for _, _, left, right, origin, along, y in doors:
                across = np.array([-along[1], along[0]])
                floor = np.array([[*(origin+along*s+across*d), y+5] for s, d in
                                  ((left, 0), (right, 0), (right, 324), (left, 324))])[:, [0, 2, 1]]
                self.support(floor[[[0, 1, 2], [0, 2, 3]]], TREAD)
                self.count['inset shop doors'] += 1

    def covered(self):
        # The original inclined roof strips have a thin underside. Between
        # that skin and the flat PRSM one can stand inside the roof.
        pl = self.read(b'PLAT', PLAT).copy()
        cap = self.pr['high'].copy()
        for i, y in self.read(b'CEAV', CUT):
            cap[i] = min(cap[i], y)
        rings = [g.Polygon(self.rings[first:first+n]) for first, n, _, _ in self.pr]
        tree = g.STRtree(rings)
        ids = np.flatnonzero((pl['flags']==1) & (pl['thick']==165) & (abs(pl['a'][:, 1]-pl['b'][:, 1])>100))
        mid = (pl['a'][ids]+pl['b'][ids])*.5
        ii, jj = tree.query(g.points(mid[:, [0, 2]]), predicate='within')
        for k, j in zip(ii, jj):
            row = pl[ids[k]]
            low, high = sorted((row['a'][1], row['b'][1]))
            if low < cap[j]-12 or low > cap[j]+1900 or cap[j]-self.pr['low'][j]<1250:
                continue
            # Both outside corners at the low end must be above this house.
            a, b = row['a'][[0, 2]], row['b'][[0, 2]]
            u = b-a
            d = np.array([-u[1], u[0]])*row['half']/max(1., np.linalg.norm(u))
            if not all(g.distance(g.Point(p), rings[j])<85 for p in (a+d, a-d, b+d, b-d)):
                continue
            row['thick'] = max(row['thick'], high-cap[j]+12)
            self.count['closed roof undersides'] += 1
        self.sec[b'PLAT'] = pl.tobytes()

        # A house end can be open between the horizontal eave and a
        # sloping STEP face. Give the pitch a solid underside. The feet
        # still follow the sloping triangles, never the internal bands.
        faces = self.read(b'STEP', FACE)
        p = faces['p'][faces['layer']==ROOF].astype(float)
        # Close the flat middle of a mansard too. Without it there
        # is a man-sized void under the felt, between the four skirts.
        flat = p[(area(p)>80000) & (np.ptp(p[:, :, 1], axis=1)<6)]
        upper = g.polygons(flat[:, :, [0, 2]])
        ii, jj = tree.query(upper, predicate='intersects')
        top = flat[:, :, 1].min(1)
        # On a hip the original flat PRSM can end partway up the
        # skirt. Match the actual horizontal meeting edge instead.
        sloped = p[np.ptp(p[:, :, 1], axis=1)>220]
        high_corners = sloped[sloped[:, :, 1]>=sloped[:, :, 1].max(1)[:, None]-5]
        corners = g.STRtree(g.points(high_corners[:, [0, 2]]))
        vertices = flat.reshape(-1, 3)
        u, v = corners.query(g.points(vertices[:, [0, 2]]), predicate='dwithin', distance=90)
        adjacent = np.zeros(len(vertices), bool)
        adjacent[u[abs(vertices[u, 1]-high_corners[v, 1])<70]] = True
        matches = adjacent.reshape(-1, 3).sum(1)>=2
        same = ((abs(self.pr['high'][jj]-top[ii])<70) |
                (matches[ii] & (cap[jj]<self.pr['high'][jj]-40)))
        same &= (top[ii]>cap[jj]+215) & (top[ii]<cap[jj]+3100)
        ii, jj = ii[same], jj[same]
        for i, j in zip(ii, jj):
            section = upper[i].intersection(g.make_valid(rings[j]))
            for piece in g.get_parts(section):
                if piece.area<8000:
                    continue
                for tri in g.get_parts(g.constrained_delaunay_triangles(piece)):
                    self.block(tri.exterior.coords[:-1], cap[j]-8, top[i]-6, ROOF)
                    self.count['mansard caps'] += 1
        p = p[(area(p)>80000) & (np.ptp(p[:, :, 1], axis=1)>225)]
        footprint = g.polygons(p[:, :, [0, 2]])
        ii, jj = tree.query(footprint, predicate='intersects')
        lo = p[:, :, 1].min(1)
        match = (abs(lo[ii]-cap[jj])<90) & (cap[jj]-self.pr['low'][jj]>1250)
        ii, jj = ii[match], jj[match]
        common = g.intersection(footprint[ii], g.make_valid(np.array(rings)[jj]))
        for i, j, section in zip(ii, jj, common):
            if section.area<40000:
                continue
            tri = p[i]
            y = float(cap[j])
            normal = np.cross(tri[1]-tri[0], tri[2]-tri[0])
            # Keep a body's radius on the low side of the pitch. This
            # also leaves the eave free for a hand coming over the lip.
            inset = 112*math.hypot(normal[0], normal[2])/abs(normal[1])+10
            for h in np.arange(y+210, tri[:, 1].max()-inset, 575):
                level = h+inset
                ring = []
                a = tri[-1]
                for b in tri:
                    if (a[1]<level)!=(b[1]<level):
                        q = a+(b-a)*((level-a[1])/(b[1]-a[1]))
                        ring.append(q[[0, 2]])
                    if b[1]>=level:
                        ring.append(b[[0, 2]])
                    a = b
                if len(ring)<3:
                    continue
                part = g.Polygon(ring).intersection(section)
                for slab in g.get_parts(part):
                    if slab.area<12000 or not isinstance(slab, g.Polygon):
                        continue
                    hull = slab.convex_hull
                    if hull.area>slab.area+10 or len(hull.exterior.coords)>9:
                        continue
                    self.block(hull.exterior.coords[:-1], max(y-8, h-575), h, ROOF)
                    self.count['pitch bands'] += 1

    def quad(self, centre, axis, width, depth):
        # Match the actual four corners. Nearby railings and handholds can
        # have the same centre as the building they trim.
        corners = np.array([[-1, -1], [1, -1], [1, 1], [-1, 1]])*[width*M/2, depth*M/2]
        u, v = axis
        points = centre+corners@[[u, v], [v, -u]]
        candidates = np.flatnonzero(np.linalg.norm(self.centres-centre, axis=1)<30)
        for i in candidates:
            r = self.pr[i]
            ids = r['first']+np.arange(4)
            if np.max(np.min(np.linalg.norm(points[:, None]-self.rings[ids], axis=2), axis=1))<30:
                return i
        return None

    def estate(self, t, axis, p):
        # The five point blocks stand on ten splayed feet with a brick
        # entrance between them. The widths and levels follow modern.larch.
        xz, y = t['p'][[0, 2]], float(t['p'][1])
        i = self.quad(xz, axis, 24., 15.)
        if i is None:
            return
        u, v = axis
        def rect(x, z, w, d):
            return xz+M*(np.array([[x-w, z-d], [x+w, z-d], [x+w, z+d], [x-w, z+d]])@[[u, v], [v, -u]])
        # The broad roof slab identifies the actual number of floors.
        flat = p[(np.ptp(p[:, :, 1], axis=1)<4) & (area(p)>180*M*M)]
        if not len(flat):
            return
        roof = flat[:, :, 1].max()
        if not 42*M < roof < 70*M:
            return
        r = self.pr[i]
        low = r['low']
        r['low'], r['high'] = y+5.2*M, y+roof
        self.block(rect(0, 0, 8., 5.1), low, r['low'], TREAD)
        for x in np.linspace(-10.6, 10.6, 5):
            for z in (-6.3, 6.3):
                for level in range(4):
                    self.block(rect(x, z, .575+.15*level, .35), low if not level else y+1.3*M*level,
                               y+1.3*M*(level+1), TREAD)
        j = self.quad(xz+np.array(axis)*19*M, axis, 5.2, 5.8)
        if j is not None:
            self.pr['high'][j] = y+roof+3.9*M
        self.count['open undercrofts'] += 1

    def market(self, t, axis):
        # civic.market has twelve shop arches between the corner towers.
        # Only touch the two continuous 60 cm walls. Keep the end doors.
        xz, y = t['p'][[0, 2]], float(t['p'][1])
        along = np.array([axis[1], -axis[0]])
        for side in (-1, 1):
            out = np.array(axis)*side
            i = self.quad(xz+out*15.7*M, axis, .6, 47.6)
            if i is None:
                continue
            r = self.pr[i]
            if r['low']>y+100 or r['high']<y+5*M:
                continue
            low = float(r['low'])
            r['low'] = y+3.7*M
            def panel(a, b, depth):
                mid = xz+out*(15.4+depth/2)*M
                self.wall(mid+along*a*M, mid+along*b*M, depth*M/2, low, r['low'], 'brick')
            for j in range(12):
                a, b = -23.8+j*47.6/12, -23.8+(j+1)*47.6/12
                panel(a, a+.5, .6)
                panel(a+.5, b-.5, .30)
                panel(b-.5, b, .6)
            self.count['market sides'] += 1

    def containers(self, t, axis, top):
        xz, y = t['p'][[0, 2]], float(t['p'][1])
        i = self.quad(xz, axis, 24.6, 15.2)
        if i is None:
            return
        # A box can be one or two bays long. Use the four corners of
        # each upper panel, including the small twist of a loaded box.
        lids = top[(area(top)>8*M*M) & (np.ptp(top[:, :, 1], axis=1)<6)]
        if not len(lids):
            return
        bounds = []
        for tri in lids:
            edges = np.roll(tri, -1, axis=0)-tri
            j = int(np.argmax((edges*edges).sum(1)))
            a, b, c = tri[j], tri[(j+1)%3], tri[(j+2)%3]
            if abs(np.dot(a-c, b-c))>.1*M*M:
                continue
            ring = np.array([a, c, b, a+b-c])[:, [0, 2]]
            mid = ring.mean(0)
            level = float(c[1])
            if level<y+M or any(abs(level-h)<10 and np.linalg.norm(mid-q)<20 for q, h in bounds):
                continue
            bounds.append((mid, level))
            self.block(ring, self.pr['low'][i], level, FITTING)
        if len(bounds)>=8:
            # Retain the row and its footprint as a foundation below the
            # lowest deck, leaving the ladder and hold owners unchanged.
            self.pr['high'][i] = min(y+4, self.pr['high'][i])
            self.count['stepped container stacks'] += 1

    def landmarks(self):
        self.centres = np.full((len(self.pr), 2), -1e8)
        quad = self.pr['count']==4
        self.centres[quad] = self.rings[self.pr['first'][quad, None]+np.arange(4)].mean(1)
        major = ('station.', 'market.', 'powerstation.', 'football.', 'larch_', 'ocean_hall.', 'minster.',
                 'tunnel.', 'theatre.', 'ferry_terminal.', 'goods_shed_', 'fish_market.', 'cityhall.',
                 'waterworks.', 'brewery.', 'castle.', 'grand.', 'viaduct.', 'bridge_towers_')
        fixed = ('stack_a', 'stack_b', 'stack_c', 'straddle', 'gantry', 'gantry_idle', 'greens_timber_stack',
                 'shelter', 'newsstand', 'beach_hut', 'bench_stone', 'greens_court_fence')
        viaduct = []
        for i, name in enumerate(self.names):
            if not name.startswith(major) and name not in fixed:
                continue
            if self.body[i]['kind']==bodies.LOOSE or self.body[i]['flags'] & bodies.BREAKS:
                continue
            mesh = i+self.head[3]
            p, ny, mat = self.triangles(mesh)
            good = ~np.isin(mat, self.exclude)
            # Glazed station lights have iron frames. Their pitched tops
            # take a landing. Window glass and hanging cloth do not.
            keep = good & (ny>=61) & (area(p)>4400)
            if not name.startswith(('station.', 'market.')):
                keep &= mat!=self.mats.index('glass')
            for j in np.flatnonzero(self.th['mesh']==mesh):
                t = self.th[j]
                if j in self.moving or t['far']<=0 or t['flags'] & 0x6000:
                    continue
                a = int(t['yaw'])*math.pi/32768
                axis = (math.cos(a), math.sin(a))
                scale = int(t['scale'])/4096.
                top = transform(p[keep]*scale, t['p'], axis)
                if name.startswith('viaduct.'):
                    viaduct.append(transform(p[good]*scale, t['p'], axis))
                    continue
                if name.startswith('larch_') and name.endswith('.0.0'):
                    self.estate(t, axis, p[keep]*scale)
                if name=='market.0.0':
                    self.market(t, axis)
                if name.startswith('stack_'):
                    self.containers(t, axis, top)
                self.support(top, FITTING)
                # Uprights at the street. A large vertical triangle alone
                # would put a rectangle across an arch. Only use a full
                # quad with the same four geometric corners.
                if name.startswith(major) or name in ('straddle', 'gantry', 'gantry_idle'):
                    sides = p[good & (abs(ny)<6) & (np.ptp(p[:, :, 1], axis=1)>170)]
                    self.returns(transform(sides*scale, t['p'], axis))
        if viaduct:
            self.archways(np.concatenate(viaduct))

    def returns(self, triangles):
        # Pair the diagonal, then check both ends. Keep vertical faces
        # whose foot is near the ground. Preserve windows and entrances.
        if not len(triangles):
            return
        low = triangles[:, :, 1].min(1)
        land = self.ground(triangles.mean(1)[:, [0, 2]])
        mask = (low<land+730) & (low>land-1600)
        sides = {}
        for tri in triangles[mask]:
            a, b, c = tri[tri[:, 1].argsort()]
            if abs(a[1]-b[1])<3:
                if np.linalg.norm(a[[0, 2]]-c[[0, 2]])<3:
                    a, b = b, a
                same = b
                lower = True
            elif abs(b[1]-c[1])<3:
                if np.linalg.norm(a[[0, 2]]-c[[0, 2]])<3:
                    c, b = b, c
                same = a
                lower = False
            else:
                continue
            if np.linalg.norm(same[[0, 2]]-b[[0, 2]] if not lower else same[[0, 2]]-c[[0, 2]])>3:
                continue
            key = (*a, *c)
            if key not in sides:
                sides[key] = lower
            elif sides[key]!=lower:
                start, end = a[[0, 2]], c[[0, 2]]
                if math.dist(start, end)>130:
                    self.wall(start, end, 10, a[1], c[1], 'stone')
                    self.count['street faces'] += 1
                del sides[key]

    def archways(self, triangles):
        # Only a railway span with both a ballast deck and a matching
        # four-corner mass. Never cut the ARCH room, a plug or its doors.
        pl = self.read(b'PLAT', PLAT)
        mid = triangles.mean(1)
        tree = g.STRtree(g.points(mid[:, [0, 2]]))
        rooms = self.read(b'ARCH', '<f4').reshape(-1, 10)
        reserved = (rooms[:, :2]+rooms[:, 2:4])*[M/2, -M/2]
        for row in pl[(pl['flags']==2) & (abs(pl['thick']-1.1*M)<1)]:
            a, b = row['a'][[0, 2]], row['b'][[0, 2]]
            centre = (a+b)*.5
            length = math.dist(a, b)
            half = float(row['half'])
            if length<2.4*M or np.any(np.linalg.norm(centre-reserved, axis=1)<length):
                continue
            along = (b-a)/length
            across = np.array([-along[1], along[0]])
            # The stone band at the top of the pier and the bearing
            # course directly over it must meet. Look for the band
            # across the track, so a girder without a pier stays open.
            near = tree.query(g.Point(a), predicate='dwithin', distance=half+M)
            q = triangles[near]
            u = (q[:, :, [0, 2]]-a)@along
            v = (q[:, :, [0, 2]]-a)@across
            foot = self.ground(a[None])[0]
            top = q[:, :, 1].min(1)
            band = ((np.ptp(q[:, :, 1], axis=1)<5) & (np.ptp(v, axis=1)>half*1.9)
                    & (abs(u).max(1)<1.5*M) & (np.ptp(u, axis=1)>1.8*M)
                    & (top>foot+640) & (top<row['a'][1]-640))
            if np.any(band):
                self.wall(a-across*(half-24), a+across*(half-24), .79*M,
                          top[band].max()-70, row['a'][1]-150, 'brick')
                self.count['pier bearings'] += 1
            i = self.quad(centre, along, length/M, half*2/M)
            if i is None:
                continue
            r = self.pr[i]
            floor = self.ground(centre[None])[0]
            if r['low']>floor+55 or r['high']<floor+1100:
                continue
            near = tree.query(g.Point(centre), predicate='dwithin', distance=length+half*2)
            tri = triangles[near]
            x = (tri[:, :, [0, 2]]-a)@along
            z = (tri[:, :, [0, 2]]-a)@across
            y = tri[:, :, 1]
            # Require geometry for both jambs and the crown in this span.
            mask = ((z.min(1)<half+30) & (z.max(1)>-half-30) & (x.min(1)<length-12) &
                    (x.max(1)>12) & (y.max(1)>floor+55) & (y.min(1)<r['high']))
            # A filled bay has two broad near-vertical end panels below
            # the spring line. Measure their setbacks separately. Preserve
            # the fill, both piers, and any projecting hardware at hip level.
            ends = mask & (y.min(1)<floor+390) & (y.max(1)>floor+440)
            ends &= (x.max(1)>length*.35) & (x.min(1)<length*.65)
            ends &= (np.ptp(z, axis=1)<15) & (np.ptp(x, axis=1)>length*.42)
            front = z[ends].mean(1)
            left = front[(front>-half+75) & (front<-half+380)]
            right = front[(front>half-380) & (front<half-75)]
            if len(left) and len(right):
                bottom = float(r['low'])
                lintel = min(float(r['high'])-100, floor+1350)
                flank = mask & (y.min(1)<lintel) & (y.max(1)>floor+110)
                flank &= (x.min(1)>M*.72) & (x.max(1)<length-M*.72)
                flank &= np.ptp(z, axis=1)<200
                hardware = z[flank].ravel()
                hardware = hardware[abs(hardware)<half]
                lo = min(left.min(), hardware.min(initial=0.))
                hi = max(right.max(), hardware.max(initial=0.))
                if hi-lo < 2*half-85:
                    r['low'] = lintel
                    # The blue brick foot and stone band extend beyond
                    # the start of the bay into the previous open span.
                    self.wall(a-across*half, a+across*half, .85*M, bottom, r['high'], 'brick')
                    self.wall(b-across*half, b+across*half, .8*M, bottom, lintel, 'brick')
                    self.block([a+across*lo, b+across*lo, b+across*hi, a+across*hi],
                               bottom, lintel, TREAD)
                    self.count['inset rail fronts'] += 1
                    continue
            x, y = x[mask], y[mask]
            if not len(x):
                continue
            # Lower envelope in strips no wider than 9 cm. Project the
            # complete width. A shutter at either end closes the passage.
            n = math.ceil(length/39)
            high = np.full(n, float(r['high']))
            for u, v, h in zip(x.min(1), x.max(1), y.min(1)):
                start = max(0, int(u*n/length))
                stop = min(n, int(v*n/length)+1)
                high[start:stop] = np.minimum(high[start:stop], h)
            if (high[:6].min()>floor+100 or high[-6:].min()>floor+100 or
                    high[n//2]>=r['high']-40 or high[n//2]<floor+820):
                continue
            clear = high>floor+800
            if not np.any(np.convolve(clear.astype(int), np.ones(8), 'valid')==8):
                continue
            # Keep the top and owner of the original span. Replace its
            # lower part by the two feet and the curve of the soffit.
            low = float(r['low'])
            r['low'] = min(float(r['high'])-12, high.max())
            high = np.minimum(high, r['low'])
            high[high<floor+100] = low
            j = 0
            while j<n:
                k = j+1
                while k<n and abs(high[k]-high[j])<25:
                    k += 1
                self.wall(a+along*(j*length/n), a+along*(k*length/n), half,
                          high[j:k].min(), r['low'], 'brick')
                j = k
            self.count['through arches'] += 1

    def paving(self):
        # The coarser HGHT interpolation loses the camber beside kerbs.
        # Keep only the triangles whose drawn plane actually differs.
        side = self.head[1]//self.head[2]
        street = [self.mats.index(s) for s in ('asphalt', 'asphalt_old', 'gravel', 'grass', 'soil')]
        for i, chunk in enumerate(self.read(b'CHNK', CHNK)):
            p, ny, mat = self.triangles(chunk['mesh'])
            p = p[np.isin(mat, street) & (ny>=92) & (area(p)>3800)]
            if not len(p):
                continue
            p += [(i//side+.5)*self.head[2]*1024, self.head[5], (i%side+.5)*self.head[2]*1024]
            mid = p.mean(1)
            xz = mid[:, [0, 2]]
            dy = mid[:, 1]-self.ground(xz)
            surf = self.read(b'SURF', 'u1').reshape((self.head[1]*4,)*2)
            u, v = np.clip((xz/256).astype(int), 0, len(surf)-1).T
            s = surf[u, v]
            error = abs(dy+48.*((s & 8)!=0))
            use = (error>10) & (error<95) & ((s & 7)!=6) & ((s & 32)==0)
            self.support(p[use], STREET)

    def edge(self):
        # Retaining walls at the inland cuttings. Leave the southern ridge
        # portals alone. Never close a road, railway, wet or tidal approach.
        span, size = self.head[2], self.head[1]
        if size!=512 or span!=32 or self.head[5]!=26000:
            return
        surf = self.read(b'SURF', 'u1').reshape((size*4,)*2)
        chunks = self.read(b'CHNK', CHNK).copy()
        meshes = self.mesh.copy()
        margin = {}
        for side in range(3):
            for j in range(2, size):
                if side==1 and j<156:
                    continue
                i, k = ((0, j), (size-1, j), (j, size-1))[side]
                border = surf[max(0, i*4-2):i*4+6, max(0, k*4-2):k*4+6]
                if np.any(border & (8|16|32)) or np.any((border & 7)==6):
                    continue
                # Do not obstruct through lines. The dry verge already
                # tells the eye where a carriageway ends.
                if np.any((border & 7)==0):
                    continue
                s = margin.setdefault((i//span, k//span), Solid(i//span, k//span))
                inward = np.array([(1., 0.), (-1., 0.), (0., -1.)][side])
                along = np.array([0., 1.]) if side<2 else np.array([1., 0.])
                start = np.array([(0., j), (size, j), (j, size)][side])*1024
                end = start+along*1024
                y0, y1 = self.ground(np.array([start, end]))
                if min(y0, y1)<-2000 or abs(y1-y0)>350:
                    continue
                countryside = np.count_nonzero((border & 7)==3)>border.size*.5
                top = round((max(y0, y1)+(1070 if countryside else 1250))/64)*64
                base = min(y0, y1)-90
                def piece(a, b, near, far, bottom, crown, stone):
                    p, q = start+along*a+inward*near, start+along*b-inward*far
                    x0, z0 = np.minimum(p, q)
                    x1, z1 = np.maximum(p, q)
                    s.block(x0, bottom, z0, x1, crown, z1, stone)
                piece(0, 1024, 4, 184, base, top-54, 'rustic' if countryside else 'brick_dark')
                piece(0, 1024, 15, 195, top-54, top, 'limestone' if countryside else 'granite')
                if j%4==0:
                    piece(0, 158, 36, 208, base, top+25, 'sandstone' if countryside else 'brick_blue')
                self.wall(start-inward*78, end-inward*78, 90, base, top, 'stone')
                self.count['cutting bays'] += 1

        # Leave every old corner and mesh number in place. A fresh compact
        # index range joins each affected chunk to the added faces.
        new_v, new_i = [], []
        nv, ni = len(self.v), len(self.ix)
        for (i, k), s in margin.items():
            v, ix = s.arrays()
            if not len(ix):
                continue
            chunk = chunks[i*(size//span)+k]
            m = meshes[chunk['mesh']]
            a, n = int(m['first'][0]), int(m['count'][0])
            used, inverse = np.unique(ix, return_inverse=True)
            new_v.append(v[used])
            old = self.ix[a:a+n]
            new_i.extend([old, (inverse.ravel()+nv-int(m['base'])).astype('<u4')])
            m['first'][:] = ni
            m['count'][:] = n+len(ix)
            pts = s.centre+v['p'][used].astype(float)*2
            chunk['r'] = max(chunk['r'], np.linalg.norm(pts-chunk['c'], axis=1).max()+2)
            chunk['high'] = max(chunk['high'], pts[:, 1].max())
            chunk['low'] = min(chunk['low'], pts[:, 1].min())
            m['r'] = max(m['r'], np.linalg.norm(pts-s.centre-m['c'], axis=1).max()+2)
            ni += len(ix)+n
            nv += len(used)
        if new_v:
            self.sec[b'VERT'] += np.concatenate(new_v).tobytes()
            self.sec[b'INDX'] += np.concatenate(new_i).tobytes()
            self.sec[b'CHNK'] = chunks.tobytes()
            self.sec[b'MESH'] = meshes.tobytes()

    def run(self):
        self.replacements()
        self.furniture()
        self.covered()
        self.fronts()
        self.doorways()
        self.landmarks()
        self.paving()
        self.edge()
        self.sec[b'PRSM'] = self.pr.tobytes()
        self.sec[b'BODY'] = self.body.tobytes()
        for tag, rows, dtype in ((b'PART', self.new_parts, bodies.PART), (b'WALL', self.walls, bodies.WALL),
                                 (b'CLMB', self.solids, SOLID), (b'STEP', np.concatenate(self.faces), FACE)):
            data = np.asarray(rows, dtype=dtype)
            self.sec[tag] += data.tobytes()
            self.count[tag.decode()] = len(data)
        print(dict(self.count), flush=True)


def main(src, dst):
    if src.resolve()==dst.resolve():
        raise ValueError('Use a different output folder')
    head, order, sec = addcar.load(src/'city.trc')
    Fit(head, sec).run()
    dst.mkdir(parents=True, exist_ok=True)
    addcar.save(str(dst/'city.trc'), head, order, sec)


if __name__=='__main__':
    main(*map(Path, sys.argv[1:]))
