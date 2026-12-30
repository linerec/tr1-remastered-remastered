"""run.py fit_climb OLD_FOLDER NEW_FOLDER. Collision from the finished near meshes."""
from collections import Counter
from pathlib import Path
import csv
import sys

import numpy as np
import shapely as g

import addcar
import bodies
from holds import PRISM
from mesh import MAT, MATS, VERTEX
from pack import CHNK, FACADE, MESH, THING

STREET, TREAD, ROOF, FITTING = range(1, 5)
FACE = np.dtype([('p', '<f4', (3, 3)), ('layer', '<u4')])
SOLID = np.dtype([('p', '<f4', (8, 2)), ('low', '<f4'), ('high', '<f4'), ('n', '<u4'), ('layer', '<u4')])
CUT = np.dtype([('index', '<u4'), ('high', '<f4')])
PITCH = [MAT[k] for k in ('tiles', 'slate', 'felt', 'copper')]
PAVEMENT = [MAT[k] for k in ('kerb', 'setts', 'paving', 'yorkstone', 'cobbles')]
IGNORE = [MAT[k] for k in ('water', 'bark', 'leaves', 'grass', 'flowers', 'paintline', 'fabric',
                            'ivy', 'net', 'cloth', 'lamp', 'hedge', 'poster', 'hullplate', 'teak')]
assert FACE.itemsize == 40 and SOLID.itemsize == 80


def area(p):
    a, b = p[:, 1]-p[:, 0], p[:, 2]-p[:, 0]
    return abs(a[:, 0]*b[:, 2]-a[:, 2]*b[:, 0])


def groups(p):
    """Triangles sharing a whole edge. Do not join a chimney to the roof it pierces."""
    parent = list(range(len(p)))

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    edges = {}
    for i, (a, b, c) in enumerate(p.tolist()):
        a, b, c = tuple(a), tuple(b), tuple(c)
        for x, y in ((a, b), (b, c), (c, a)):
            key = (x, y) if x < y else (y, x)
            other = edges.setdefault(key, i)
            if other != i:
                parent[root(i)] = root(other)
    parts = {}
    for i in range(len(p)):
        parts.setdefault(root(i), []).append(i)
    return parts.values()


def transform(p, centre, axis):
    x, y, z = p.T
    a, b = axis
    return np.stack((x*a+z*b, y, x*b-z*a), axis=0).T+centre


class Fit:
    def __init__(self, head, sec):
        self.head, self.sec = head, sec
        self.mesh = np.frombuffer(sec[b'MESH'], MESH)
        self.vertex = np.frombuffer(sec[b'VERT'], VERTEX)
        self.index = np.frombuffer(sec[b'INDX'], '<u4')
        self.h = np.frombuffer(sec[b'HGHT'], '<i2').reshape((head[1]*2+1,)*2)
        self.faces, self.solids, self.skip, self.items, self.pitch = [], [], [], [], []
        self.count = Counter()
        self.audit = []

    def ground(self, xz):
        q = np.clip(xz/512, 0, len(self.h)-1.001)
        i, j = q.astype(int).T
        u, v = q.T-[i, j]
        h = self.h
        return ((1-u)*h[i, j]+u*h[i+1, j])*(1-v)+((1-u)*h[i, j+1]+u*h[i+1, j+1])*v

    def triangles(self, mesh):
        m = self.mesh[mesh]
        a, n = int(m['first'][0]), int(m['count'][0])
        v = self.vertex[self.index[a:a+n].reshape(-1, 3)+m['base']]
        return v['p'].astype(float)*m['scale'], v['n'][:, 0, 1], v['m'][:, 0]

    def add(self, p, layer):
        a = np.empty(len(p), FACE)
        a['p'], a['layer'] = p, layer
        self.faces.append(a)

    def solid(self, poly, low, high, layer):
        if not np.isfinite(low) or high-low < 8 or poly.area < 4500:
            return
        q = np.asarray(g.orient_polygons(poly).exterior.coords[:-1])
        if len(q) > 8:
            q = q[np.arange(8)*len(q)//8]
        if len(q) < 3:
            return
        s = np.zeros((), SOLID)
        s['p'][:len(q)] = q
        s['n'], s['low'], s['high'], s['layer'] = len(q), low, high, layer
        self.solids.append(s)

    def note(self, name, p, policy, roof=False):
        self.count[name] += 1
        if not len(p):
            return
        c = p.mean((0, 1))
        self.items.append((name, round(c[0]/1024, 4), round(c[2]/1024, 4), round(p[:, :, 1].max(), 2), policy))
        if roof:
            # Largest facets and the crown, with room to shift a foot.
            # Save each item's test points separately from the shipped STEP.
            score = area(p)
            ids = list(np.argsort(-score)[:8])
            ids += list(np.argsort(-p[:, :, 1].mean(1))[:4])
            targets = p[ids].mean(1)
            shared = (p[ids, 1]+p[ids, 2])*.5
            self.audit.append((len(self.items), name.encode(), np.concatenate([targets, shared])))

    def fronts(self):
        # Apply the shader's two independent scales. Projection out from the
        # wall stays in city units even where two houses have different bays.
        fronts = np.frombuffer(self.sec[b'FACD'], FACADE)
        owner = np.frombuffer(self.sec[b'CELL'], '<u4')
        grid = np.frombuffer(self.sec[b'GRID'], '<u2')
        sizes = np.frombuffer(self.sec[b'MODS'], '<f4').reshape(-1, 2)
        for module, size in enumerate(sizes):
            p, ny, mat = self.triangles(module)
            keep = ((ny >= 100) & (p[:, :, 1].max(1) <= 650) & (p[:, :, 2].max(1) >= 90)
                    & (area(p) > 6800) & ~np.isin(mat, IGNORE))
            p = p[keep]
            if not len(p):
                continue
            for cell in np.flatnonzero(grid == module):
                f = fronts[owner[cell]]
                k = cell-int(f['grid'])
                if k >= f['cols']:
                    continue
                q = p.copy()
                q[:, :, :2] *= f['cell']/size
                q[:, :, 0] += (k+.5)*f['cell'][0]
                q = transform(q, f['o'], f['along'])
                self.add(q, TREAD)
                self.note('front', q, 'treads')

    def chunks(self):
        n = self.head[1]//self.head[2]
        for i, chunk in enumerate(np.frombuffer(self.sec[b'CHNK'], CHNK)):
            p, ny, mat = self.triangles(chunk['mesh'])
            p += [(i//n+.5)*self.head[2]*1024, self.head[5], (i%n+.5)*self.head[2]*1024]
            # A vertical return gives the true foot of a parapet or stack.
            # Match its upper vertex, not the ground far below it.
            side = p[(abs(ny) < 12) & (np.ptp(p[:, :, 1], axis=1) > 10)]
            low = {}
            for a, b, c in side.astype(int).tolist():
                for u, v in ((a, b), (b, c), (c, a)):
                    if u[0] == v[0] and u[2] == v[2]:
                        if u[1] < v[1]:
                            u, v = v, u
                        low[tuple(u)] = max(v[1], low.get(tuple(u), -1e9))
            # A mansard rises by almost three times its horizontal run.
            # Its normal is below the ordinary walkable-face cut.
            top = ((ny >= 58) | ((ny >= 24) & np.isin(mat, PITCH)))
            top &= (area(p) >= 1500) & ~np.isin(mat, IGNORE)
            p, mat = p[top], mat[top]
            ground = self.ground(p[:, :, [0, 2]].mean(1))
            dy = p[:, :, 1].mean(1)-ground
            wide = area(p)
            street = np.isin(mat, PAVEMENT) & (abs(dy) <= 110)
            self.add(p[street], STREET)
            roof = (dy > 1100) | (np.isin(mat, PITCH) & (dy > 500))
            built = ~street & ~roof & (dy >= -80) & ((dy > 15) | np.isin(mat, PAVEMENT))
            built &= ~np.isin(mat, [MAT['asphalt'], MAT['asphalt_old'], MAT['gravel'], MAT['soil']])
            self.add(p[built], TREAD)
            self.add(p[roof], ROOF)
            pitch = roof & np.isin(mat, PITCH) & (wide > 80000) & (np.ptp(p[:, :, 1], axis=1) > 180)
            if pitch.any():
                self.pitch.append(p[pitch])
            pick = np.flatnonzero((built | roof) & (wide > 3000) & (np.ptp(p[:, :, 1], axis=1) < 10))
            for ids in groups(p[pick]):
                index = pick[ids]
                q = p[index]
                m = MATS[mat[index[0]]] if mat[index[0]] < len(MATS) else 'stone'
                high = q[:, :, 1].max()
                ring = g.convex_hull(g.multipoints(q[:, :, [0, 2]].reshape(-1, 2)))
                if ring.area < 6500:
                    continue
                width = g.minimum_clearance(g.oriented_envelope(ring))
                layer = ROOF if roof[index[0]] else TREAD
                name = ('roof_' if layer == ROOF else 'step_')+m
                if width < 108.5:
                    self.note(name, q, 'thin')
                    continue
                foot = [low[tuple(pt)] for pt in q.astype(int).reshape(-1, 3) if tuple(pt) in low]
                # A flat roof already has a house below it. Only add side
                # collision for actual risers. Never fill a courtyard.
                if foot and ring.area <= wide[index].sum()*.515 and ring.area < 25000000:
                    bottom = float(np.median(foot))
                    if bottom < high-10 and (layer == ROOF or high-bottom > 110):
                        self.solid(ring, bottom, high, layer)
                self.note(name, q, 'face+return' if foot else 'face', layer == ROOF and width >= 130)

    def eaves(self):
        # Lower a flat stand only for a house covered by measured pitches.
        # Keep all PRSM indices, including the rows belonging to the ship.
        if not self.pitch:
            return np.empty(0, CUT)
        pts = np.frombuffer(self.sec[b'RING'], '<f4').reshape(-1, 2)
        rows = np.frombuffer(self.sec[b'PRSM'], PRISM)
        ship = np.frombuffer(self.sec.get(b'SHIP', bytes(40)), '<u4')
        rows = rows[:len(rows)-int(ship[1])]
        houses = g.make_valid(np.array([g.Polygon(pts[a:a+n]) for a, n, _, _ in rows]))
        p = np.concatenate(self.pitch)
        triangles = g.polygons(p[:, :, [0, 2]])
        i, j = g.STRtree(triangles).query(houses, predicate='intersects')
        lo, hi = p[:, :, 1].min(1), p[:, :, 1].max(1)
        y = rows['high'][i]
        mask = (lo[j] < y) & (hi[j] > y-60) & (y-lo[j] < 2200) & (rows['high'][i]-rows['low'][i] > 1100)
        i, j = i[mask], j[mask]
        overlap = g.area(g.intersection(houses[i], triangles[j]))
        coverage = np.bincount(i, weights=overlap, minlength=len(rows))
        lip = rows['high'].copy()
        keep = overlap > 40000
        np.minimum.at(lip, i[keep], lo[j[keep]])
        # On a mansard the middle is flat. The steep skirts alone cover
        # much less than half the footprint, but meet the same high stand
        # all round it. Require several faces inside this particular house.
        skirt = keep & (abs(rows['high'][i]-hi[j]) < 12) & (hi[j]-lo[j] > 550)
        skirt &= overlap > .90*g.area(triangles[j])
        mansard = np.bincount(i[skirt], minlength=len(rows)) >= 3
        mask = ((coverage >= .60*g.area(houses)) | mansard) & (lip < rows['high']-8) & (lip > rows['low']+750)
        return np.array(list(zip(np.flatnonzero(mask), lip[mask])), CUT)

    def things(self):
        names = self.sec[b'PNAM'].decode().strip('\0').split('\0')
        rows = np.frombuffer(self.sec[b'THNG'], THING)
        body = np.frombuffer(self.sec[b'BODY'], bodies.BODY)
        ground = self.ground(rows['p'][:, [0, 2]])
        cache = {}
        for i, t in enumerate(rows):
            k = int(t['mesh'])-self.head[3]
            name = names[k]
            if t['far'] <= 0 or t['flags'] & 8192 or body[k]['kind'] == bodies.LOOSE or body[k]['flags'] & bodies.BREAKS:
                continue
            if name.startswith(('ship_', 'grip_', 'nod_')):
                continue
            # The moving decks have their own live positions in city_tops.
            # A parked copy of a train or gondola must never carry feet.
            if name.startswith(('bogie', 'wheel_', 'dmu_', 'wagon_', 'loco', 'coach', 'galloper', 'ride_')):
                self.note(name, np.array([[t['p']]]), 'moving deck')
                continue
            above = t['p'][1]-ground[i] > 950
            thin = any(x in name for x in ('aerial', 'wire_', 'wire.', 'chimney_pot', 'cable.'))
            known = any(x in name for x in ('dormer', 'skylight', 'rooflight', 'tank', 'duct', 'vent', 'ac_unit',
                                            'parapet', 'shed', 'lift_house', 'dome', 'flue', 'roof_', 'chimney'))
            if not (above or known or thin or any(x in name for x in ('step', 'plinth', 'stair', 'stall', 'kiosk', 'beach_hut'))):
                continue
            if k not in cache:
                cache[k] = self.triangles(t['mesh'])
            p, ny, mat = cache[k]
            angle = int(t['yaw'])*np.pi/32768
            q = transform(p*(int(t['scale'])/4096), t['p'], (np.cos(angle), np.sin(angle)))
            if thin:
                self.skip.append(i)
                self.note(name, q, 'pass')
                continue
            if not len(q):
                continue
            # Keep the bodies of machines, street furniture and other jobs.
            # Only their fixed walkable caps participate in the height query.
            top = q[(ny >= 60) & (area(q) > 300) & ~np.isin(mat, IGNORE)]
            if not len(top):
                self.note(name, q, 'existing')
                continue
            floor = q[:, :, 1].min()
            layer = FITTING if above or known else TREAD
            if not known:
                if not body[k]['kind'] and not above:
                    continue
                cap = top[area(top)>6500]
                if len(cap):
                    self.add(cap, layer)
                    self.note(name, cap, 'existing+face', above)
                else:
                    self.note(name, q, 'detail')
                continue
            self.skip.append(i)
            if 'flue' in name and min(np.ptp(p[:, :, [0, 2]].reshape(-1, 2), axis=0))*int(t['scale'])/4096 < 108.5:
                self.note(name, q, 'pass')
                continue
            self.add(top, layer)
            self.note(name, top, 'mesh', layer == FITTING)
            if 'rooflight' in name:
                continue
            high = top[:, :, 1].max()
            for part in groups(top):
                cap = top[part]
                level = cap[:, :, 1].min()
                if level < floor+12:
                    continue
                hull = g.convex_hull(g.multipoints(cap[:, :, [0, 2]].reshape(-1, 2)))
                if hull.area < 7000 or g.minimum_clearance(g.oriented_envelope(hull)) < 108.5:
                    continue
                if level < high-180 and not any(x in name for x in ('duct', 'skylight', 'tank', 'chimney')):
                    continue
                bottom = floor
                if 'tank' in name:
                    bottom = min(level-20, floor+(high-floor)*.38)
                self.solid(hull, bottom, level, layer)

    def run(self, report):
        self.fronts()
        self.chunks()
        self.things()
        table = {b'STEP': np.concatenate(self.faces), b'CLMB': np.array(self.solids, SOLID),
                 b'CFIT': np.asarray(self.skip, '<u4'), b'CEAV': self.eaves()}
        for key, rows in table.items():
            print(key.decode(), len(rows))
        if report is None:
            return table
        report.mkdir(parents=True, exist_ok=True)
        with (report/'climb_shapes.csv').open('w', newline='', encoding='utf-8') as out:
            writer = csv.writer(out, lineterminator='\n')
            writer.writerow(('name', 'u', 'v', 'height_units', 'collision'))
            writer.writerows(self.items)
        import struct
        with (report/'roofs.dat').open('wb') as out:
            for index, name, points in self.audit:
                out.write(struct.pack('<II48s', index, len(points), name))
                out.write(points.astype('<f4').tobytes())
        print('inventory', dict(self.count.most_common(24)))
        return table


def main(src, dst, report=None):
    if src.resolve() == dst.resolve():
        raise ValueError('Use a separate output folder')
    dst.mkdir(parents=True, exist_ok=True)
    head, order, sec = addcar.load(src/'city.trc')
    table = Fit(head, sec).run(report)
    for tag, data in table.items():
        if tag not in sec:
            order.append((tag, data.dtype.itemsize))
        sec[tag] = data.tobytes()
    addcar.save(str(dst/'city.trc'), head, order, sec)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
