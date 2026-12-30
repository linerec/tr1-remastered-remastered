"""run.py fit_s_fronts OLD NEW. Survey and repair the existing frontages.
Refit city.trc and street.tex. Leave cell, room, hold and object numbers alone.
"""
from collections import Counter, defaultdict
from math import ceil, hypot
from pathlib import Path
from random import Random
import sys

import numpy as np
import shapely as geo

import addcar
import facade
from buildings import rgb
from lotsof import mix, PRISM
from mesh import MAT, MATS, VERTEX
from pack import FACADE, MESH, CHNK, THING, tint565

M = 434.
WHITE = 0xffffffff
IRON = ('metal', rgb(78, 74, 70))
LEAD = ('metal', rgb(116,112,105))
STONE = ('sandstone', rgb(219, 211, 198))
BLACK = ('rubber', WHITE)
PLAIN = 65535
N = facade.NAMES


def modules(*names):
    return [N.index(n) for n in names]


def ground(sec):
    hill = np.frombuffer(sec[b'HGHT'], '<i2').reshape(1025, 1025)
    road = np.frombuffer(sec[b'SURF'], 'u1').reshape(2048, 2048)

    def height(p):
        x, z = np.clip(np.asarray(p)/512, 0, 1023.999).T
        i, j = x.astype(int), z.astype(int)
        a, b = x-i, z-j
        return ((1-a)*hill[i, j]+a*hill[i+1, j])*(1-b)+((1-a)*hill[i, j+1]+a*hill[i+1, j+1])*b-6*(road[(x*2).astype(int), (z*2).astype(int)] & 8)
    return height


def exposure(sec, pos, normal, width, bottom, top):
    """Sample at thirds across and up. Sight lines to pavement nodes within
    50 m, blocked by the house prisms between the sample and the walker.
    The result is a street estimate, not a screen pixel count."""
    path = np.unique(np.frombuffer(sec[b'WPNT'], '<u2').reshape(-1, 4)[:, :2], axis=0)*8.
    tree = geo.STRtree(geo.points(path))
    pr = np.frombuffer(sec[b'PRSM'], PRISM)
    ring = np.frombuffer(sec[b'RING'], '<f4').reshape(-1, 2)
    ids = np.flatnonzero((pr['high']-pr['low'] > 450) & (pr['count'] >= 3))
    solids = geo.STRtree([geo.Polygon(ring[int(i):int(i)+int(n)]) for i, n in zip(pr['first'][ids], pr['count'][ids])])
    eye = ground(sec)(path)+1.6*M
    seen = np.zeros((3, 3, len(pos)), bool)
    for k, u in enumerate((1/6, .5, 5/6)):
        p = pos+normal*12+normal[:, ::-1]*[-1, 1]*(u*width[:, None])
        row, j = tree.query(geo.points(p), predicate='dwithin', distance=50*M)
        v = path[j]-p[row]
        length = np.linalg.norm(v, axis=1)
        keep = np.sum(v*normal[row], axis=1) > .18*length+30
        row, j, length = row[keep], j[keep], length[keep]
        # Nearest pavement point in each of eight sectors.
        side = np.sum(v[keep]*normal[row, ::-1]*[-1, 1], axis=1)/length
        ix = np.argsort(length)
        take = ix[np.unique((8*row+np.floor(4+4*side))[ix], return_index=True)[1]]
        row, j, length = row[take], j[take], length[take]
        lines = geo.linestrings(np.stack([p[row], path[j]], 1))
        ray, block = solids.query(lines, predicate='intersects')
        nearest = geo.distance(geo.points(p[row[ray]]), solids.geometries[block])/length[ray]
        block = ids[block]
        for l, t in enumerate((1/6, .5, 5/6)):
            high = bottom+(top-bottom)*t
            y = high[row[ray]]*(1-nearest)+eye[j[ray]]*nearest
            clear = np.ones(len(j), bool)
            clear[ray[(pr['low'][block] < y) & (pr['high'][block] > y)]] = False
            seen[k, l, row[clear]] = True
    return seen.mean((0, 1))


class Wall:
    """Small relief in the existing static chunk. Local +z faces the street."""
    def __init__(self, bank, p, d):
        self.p = np.asarray(p, float)
        self.d = np.array([[d[0], 0, d[1]], [0, 1, 0], [d[1], 0, -d[0]]])
        x, z = np.clip((self.p[::2]/32768).astype(int), 0, 15)
        self.rows = bank[16*x+z]

    def face(self, points, look, ao=1., digit=None):
        self.rows.append((np.asarray(points)@self.d+self.p, MAT[look[0]], tint565(int(look[1])), round(255*ao), digit))

    def panel(self, a, y, b, t, z, look, ao=1., digit=None):
        self.face([(a,y,z),(b,y,z),(b,t,z),(a,t,z)], look, ao, digit)

    def block(self, a, y, b, t, z, look, back=-4, ao=1.):
        self.panel(a, y, b, t, z, look, ao)
        self.face([(a,y,back),(a,y,z),(a,t,z),(a,t,back)], look, .79*ao)
        self.face([(b,y,z),(b,y,back),(b,t,back),(b,t,z)], look, .79*ao)
        self.face([(a,t,z),(b,t,z),(b,t,back),(a,t,back)], look, ao)
        if y >= 0:
            self.face([(a,y,back),(b,y,back),(b,y,z),(a,y,z)], look, .57*ao)

    def pipe(self, points, r=19, z=56, look=IRON):
        # Folded sides catch light and disappear into the wall clips.
        for (a, y), (b, t) in zip(points, points[1:]):
            k = r/max(1, hypot(t-y, b-a))
            dx, dy = (t-y)*k, (a-b)*k
            for l, h, l1, h1 in [(-1,-.45,-.55,1),(-.55,1,.55,1),(.55,1,1,-.45)]:
                self.face([(a+l*dx,y+l*dy,z+h*r),(a+l1*dx,y+l1*dy,z+h1*r),
                           (b+l1*dx,t+l1*dy,z+h1*r),(b+l*dx,t+l*dy,z+h*r)], look)
        for x, y in points[1:-1]:
            self.panel(x-r-5, y-r-5, x+r+5, y+r+5, z+r+5, look)

    def tie(self, x, y, cross):
        for u in ((-1, 1) if cross else (0,)):
            dx = 56*u
            self.face([(x-dx-12,y-70,11),(x-dx+12,y-70,11),(x+dx+12,y+70,11),(x+dx-12,y+70,11)], IRON)
        self.panel(x-21, y-21, x+21, y+21, 19, IRON)
        self.panel(x-8, y-8, x+8, y+8, 24, LEAD)

    def opening(self, x, y, w, h, fill, vent, glazed=False):
        a, b, t = x-w/2, x+w/2, y+h
        self.panel(a-16, y-8, b+16, t+8, 8, BLACK)
        if glazed:
            wall_frame = ('wood', rgb(192, 178, 145))
            self.panel(a, y, b, t, 15, ('soot', rgb(90, 90, 90)))
            for u in (a, x, b):
                self.panel(u-10, y, u+10, t, 23, wall_frame)
            for v in (y+7, y+h*.62, t-7):
                self.panel(a, v-8, b, v+8, 26, wall_frame)
        elif vent:
            for j in range(6):
                s = y+h*j/6
                self.face([(a,s,23),(b,s,23),(b,s+h*.12,11),(a,s+h*.12,11)], LEAD)
        else:
            self.panel(a, y, b, t, 14, fill, .73)
        self.panel(a-40, t, b+40, t+64, 23, STONE)
        self.block(a-38, y-40, b+38, y, 59, STONE)
        self.panel(a-32, y-61, b+32, y-40, 7, fill, .52)


def end_wall(wall, width, h, look, seed, low, counts, painted):
    r = Random(seed)
    half = width/2
    fill = look if look[0] != 'stucco' else (r.choice(['brick_stock','brick_red','brick_dark']), WHITE)
    if low and width > 850:
        # A weathered plinth, with one or two open air bricks.
        top = r.choice((166, 222, 282))
        wall.block(-half+16, -100, half-16, top, 24, fill, ao=.82)
        wall.block(-half+12, top, half-12, top+28, 40, STONE)
        for sign in (-1, 1):
            x = sign*half*.62
            wall.panel(x-65, top-94, x+65, top-35, 30, BLACK)
            for y in (top-80, top-58):
                wall.panel(x-63, y, x+63, y+7, 36, LEAD)
        counts['plinths'] += 1
    if width < 900 or h < 960:
        for x in np.linspace(-half*.65, half*.65, max(1, int(width/1150))) if width >= 2300 else [0]:
            wall.tie(x, h*.68, width >= 160)
        return
    bays = max(1, round(width/r.uniform(1400, 1990)))
    floors = max(1, round(h/r.uniform(1270, 1510)))
    pitch, rise = width/bays, h/floors
    breast = r.randrange(bays) if width > 2360 and h > 1900 and r.random() < .64 else -1
    ties = r.randrange(2)
    landing = r.randrange(bays) if floors > 1 and r.random() < .73 else -1
    if painted:
        breast = -1
    for i in range(bays):
        x = (i+.5)*pitch-half
        if i == breast:
            b = min(292, pitch*.29)
            wall.block(x-b, -75 if low else 0, x+b, h*.68, 97, look)
            wall.block(x-b-24, h*.68, x+b+24, h*.68+65, 122, STONE)
            wall.block(x-b*.67, h*.68+65, x+b*.67, h-52, 76, look)
            wall.block(x-b*.7, h-52, x+b*.7, h-9, 92, LEAD)
            counts['breasts'] += 1
            continue
        for j in range(floors):
            y = j*rise
            if j and pitch > 940:
                wall.tie(x-pitch*.35, y+23, ties)
            if painted and j == floors-1:
                continue
            if i == landing and (j or r.random() < .36):
                wall.opening(x, y+.28*rise, min(340, pitch*.38), min(510, rise*.44), fill, False, True)
                counts['stair lights'] += 1
                continue
            small = r.random() < .28
            if not j or (i+j+seed)%3 or bays == 1:
                a = min(448, pitch*.45)
                b = min(676, rise*.47)
                wall.opening(x, y+rise*(.55 if small else .32), a*(.7 if small else 1),
                             b*(.4 if small else 1), fill, small)
                counts['louvres' if small else 'blocked lights'] += 1
    if width > 1640 and low and r.random() < .56:
        x = (half-145)*r.choice((-1, 1))
        wall.pipe([(x, h-88), (x, -82)])
        wall.block(x-64,h-144,x+64,h-12,103,IRON)
        for y in np.arange(202, h-160, 928):
            wall.block(x-37,y-12,x+37,y+12,82,IRON)
        counts['cast drains'] += 1
    return floors


def pack_detail(rows, centre):
    points = np.array([r[0] for r in rows])
    p = np.rint((points-centre)/2)
    normal = -np.cross(p[:, 1]-p[:, 0], p[:, 3]-p[:, 0])
    length = np.linalg.norm(normal, axis=1)
    good = length > 0
    assert np.abs(p).max() < 32768
    v = np.zeros((len(rows), 4), VERTEX)
    v['p'] = p
    v['n'] = np.rint(127*normal/np.maximum(1, length[:, None]))[:, None, :]
    for field, k in [('m', 1), ('ao', 3)]:
        v[field] = np.array([r[k] for r in rows])[:, None]
    v['uv'][:, :, 0] = np.array([r[2] for r in rows])[:, None]
    for i, row in enumerate(rows):
        if row[4] is not None:
            x, y = row[4]%12-5, -7
            if row[4] >= 100:
                # Upper two rows of plate UV space hold the scattered fittings.
                x, y = (row[4]-100)%16-8, 6+(row[4]-100)//16
            elif row[4] >= 10:
                y = -4+row[4]//12
            uv = np.array([(x+.01,y+.01),(x+.99,y+.01),(x+.99,y+.99),(x+.01,y+.99)])
            v['uv'][i] = np.rint((.5+uv/16)*65535)
    v = v[good].ravel()
    t = np.arange(0, len(v), 4, dtype='<u4')[:, None]+np.array([0,1,2,0,2,3], '<u4')
    return v, t.ravel()


def compact(sec):
    # Ground can append vertices well beyond the end of their own chunk.
    # Taking base..max(index) then copies whole streets into every mesh
    # in fit_pier.save. Gather only vertices actually used, once per mesh.
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vertices = np.frombuffer(sec[b'VERT'], VERTEX)
    index = np.frombuffer(sec[b'INDX'], '<u4')
    vs, ts = [], []
    nv = ni = loose = 0
    for m in mesh:
        spans = list(zip(map(int, m['first']), map(int, m['count'])))
        starts = {}
        parts = []
        for a, n in dict.fromkeys(spans):
            starts[a,n] = ni
            parts.append(index[a:a+n])
            ni += n
        ids = np.concatenate(parts)
        used, local = np.unique(ids, return_inverse=True)
        if len(used):
            loose += int(used[-1])+1-len(used)
        vs.append(vertices[used+int(m['base'])])
        ts.append(local.astype('<u4'))
        m['base'] = nv
        m['first'] = [starts[pair] for pair in spans]
        nv += len(used)
    sec[b'VERT'] = np.concatenate(vs).tobytes()
    sec[b'INDX'] = np.concatenate(ts).tobytes()
    sec[b'MESH'] = mesh.tobytes()
    print('unused vertex spans avoided in next repack', loose, flush=True)


def insert(sec, key, items, offsets, dtype):
    old = np.frombuffer(sec[key], dtype)
    extra = np.zeros_like(offsets)
    parts, prev = [], 0
    for end, data in sorted(items, key=lambda r: r[0]):
        parts.extend([old[prev:end], data])
        extra[offsets >= end] += len(data)
        prev = end
    offsets += extra
    parts.append(old[prev:])
    sec[key] = np.concatenate(parts).tobytes()


def build(sec, bank, counts):
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    index = np.frombuffer(sec[b'INDX'], '<u4')
    vs, ts = [], []
    for j, rows in bank.items():
        if not rows:
            continue
        chunk = chunks[j]
        m = mesh[chunk['mesh']]
        centre = [(j//16+.5)*32768, 26000, (j%16+.5)*32768]
        v, t = pack_detail(rows, centre)
        start, n = int(m['first'][0]), int(m['count'][0])
        assert n and m['scale'] == 2 and np.all(m['first'] == start) and np.all(m['count'] == n)
        size = int(index[start:start+n].max())+1
        vs.append((int(m['base'])+size, v))
        ts.append((start+n, t+size))
        m['count'] += len(t)
        p = v['p'].astype(float)*2+centre
        chunk['r'] = max(chunk['r'], np.linalg.norm(p-chunk['c'], axis=1).max()+2)
        chunk['low'] = min(chunk['low'], p[:, 1].min())
        chunk['high'] = max(chunk['high'], p[:, 1].max())
        m['r'] = max(m['r'], np.linalg.norm(p-centre-m['c'], axis=1).max()+2)
        counts['added triangles'] += len(t)//3
    insert(sec, b'VERT', vs, mesh['base'], VERTEX)
    insert(sec, b'INDX', ts, mesh['first'], '<u4')
    sec[b'MESH'], sec[b'CHNK'] = mesh.tobytes(), chunks.tobytes()


class Street:
    def __init__(self, sec):
        self.sec = sec
        self.f = f = np.frombuffer(sec[b'FACD'], FACADE).copy()
        self.grid = np.frombuffer(sec[b'GRID'], '<u2').copy()
        self.owner = np.frombuffer(sec[b'CELL'], '<u4')
        self.k = np.arange(len(self.grid))-f['grid'][self.owner]
        self.a = f['o'][:, ::2].astype(float)
        self.d = f['along'].astype(float)
        self.n = self.d[:, ::-1]*[1,-1]
        self.w, self.h = f['cell'].astype(float).T*[f['cols'], f['rows']]
        self.y = f['o'][:, 1]
        self.mid = self.a+self.d*self.w[:, None]/2
        self.at = ground(sec)
        self.bank = defaultdict(list)
        self.count = Counter()
        self.lock = set()
        if b'ROOM' in sec:
            room = np.frombuffer(sec[b'ROOM'], '<u4').reshape(-1, 21)
            self.lock.update(room[:, 12])
            self.lock.update(self.owner[c] for c, n in room[:, 18:20] if n and c < len(self.grid))
        self.stack = defaultdict(list)
        for i, (x, z) in enumerate(self.mid):
            self.stack[round(x), round(z), round(self.d[i, 0], 2), round(self.d[i, 1], 2)].append(i)

    def buried(self):
        # Back-to-back terraces may have a complete yard elevation inside the
        # adjoining house. Do not run pipes through the opposing door.
        pr = np.frombuffer(self.sec[b'PRSM'], PRISM)
        ring = np.frombuffer(self.sec[b'RING'], '<f4').reshape(-1, 2)
        ids = np.flatnonzero((pr['high']-pr['low'] > 1200) & (pr['count'] >= 3))
        tree = geo.STRtree([geo.Polygon(ring[int(i):int(i)+int(n)]) for i,n in zip(pr['first'][ids],pr['count'][ids])])
        i = self.owner
        x = (self.k%self.f['cols'][i]+.5)*self.f['cell'][i,0]
        p = self.a[i]+x[:,None]*self.d[i]+self.n[i]*112
        r, k = tree.query(geo.points(p), predicate='within')
        y = self.at(p[r])+800
        mask = np.zeros(len(i), bool)
        mask[r[(pr['low'][ids[k]] < y) & (pr['high'][ids[k]] > y+400)]] = True
        return mask

    def wall(self, i, x, y):
        u, v = self.a[i]+self.d[i]*x
        return Wall(self.bank, (u, y, v), self.d[i])

    def cells(self, i):
        p = self.f[i]
        return self.grid[int(p['grid']):][:int(p['rows'])*int(p['cols'])]

    def ends(self):
        f = self.f
        plain = self.grid[f['grid']] == PLAIN
        take = np.flatnonzero(plain & (self.h > 500) & (self.y+self.h > self.at(self.mid)+320))
        w, h, y = self.w[take], self.h[take], self.y[take]
        floor = self.at(self.mid[take]+self.n[take]*50)
        view = exposure(self.sec, self.a[take], self.n[take], w, np.maximum(y, floor), y+h)
        area = view*w*np.maximum(0, y+h-np.maximum(y, floor))/M**2
        # Full-height, exposed end walls. Reserve the top storey before
        # placing relief. Keep each design outside a 300 m neighbourhood.
        eligible = np.flatnonzero((area > 0) & (w >= 4.2*M) & (h >= 4.8*M) &
                                  ~np.isin(take,list(self.lock)))
        rng = Random(1936)
        rng.shuffle(eligible)
        assigned = defaultdict(list)
        paintings, vines = {}, {}
        for j in eligible:
            if len(paintings) >= round(len(eligible)/5):
                break
            p = self.mid[take[j]]
            for code in rng.sample(range(48),48):
                if all(hypot(*(p-q)) >= 300*M for q in assigned[code]):
                    assigned[code].append(p)
                    paintings[j] = code+1
                    break
        for j in eligible[::-1]:
            if len(vines) >= round(len(eligible)/8):
                break
            if j not in paintings and abs(floor[j]-y[j]) < 240:
                vines[j] = rng.randint(1,3)
        self.count.update({'eligible gables':len(eligible), 'ghost signs':len(paintings), 'ivy':len(vines)})
        left = area.copy()
        for j, i in enumerate(take):
            if not view[j] and np.all(self.inside[int(f[i]['grid']):][:int(f[i]['cols'])]) and y[j]+h[j] < floor[j]+1800:
                self.count['covered party walls'] += 1
                continue
            if w[j] < 65:
                continue
            assert np.all(self.cells(i) == PLAIN)
            wall = self.wall(i, w[j]/2, y[j])
            look = MATS[f[i]['mats'][0]], int(f[i]['wall'])
            seed = int(f[i]['seed']) ^ mix(round(sum(self.mid[i])))
            before = len(wall.rows)
            floors = end_wall(wall, w[j], h[j], look, seed, abs(floor[j]-y[j]) < 240, self.count, j in paintings)
            if j in paintings or j in vines:
                # No frames on a plain end. Leave the building seed intact
                # for the adjoining masonry and downstream colour matching.
                f[i]['frame'] = 0xface0000 | (floors<<8) | (vines.get(j,0)<<6) | paintings.get(j,0)
            if len(wall.rows) > before:
                left[j] = 0
                self.count['treated ends'] += 1
        print('plain >500 units', len(take), 'street visible', (area>0).sum(), '->', (left>0).sum(),
              'square metres', round(area.sum(), 2), '->', round(left.sum(), 2), flush=True)

    def entrances(self):
        # Never move a playable room or the top joint of a storey.
        f, y = self.f, self.y
        front = self.grid[f['grid']]
        doors = modules('house_door', 'timber_door', 'shop_door', 'shop_plate_door')
        addresses = []
        gaps, risers = [], []
        for levels in self.stack.values():
            levels.sort(key=lambda i: y[i])
            i = levels[0]
            if front[i] == PLAIN and self.h[i] < 900 and len(levels) > 1:
                i = levels[1]
            if self.h[i] < 1000 or f[i]['rows'] != 1:
                continue
            q = self.cells(i)
            cw = float(f[i]['cell'][0])
            entries = []
            for k in np.flatnonzero(np.isin(q, doors)):
                if self.inside[int(f[i]['grid'])+k]:
                    self.count['enclosed entrances'] += 1
                    continue
                m = N[q[k]]
                house = m == 'house_door'
                shop = m.startswith('shop')
                x = (k+(.86 if shop else .5))*cw
                p = self.a[i]+x*self.d[i]
                depth = 300 if house else 90
                ground_y = self.at(p+self.n[i]*depth)
                if abs(ground_y-y[i]) > 850:
                    continue
                if cw < 680 and not shop and i not in self.lock:
                    q[k] = PLAIN
                    self.count['pinched door leaves removed'] += 1
                    continue
                entries.append((x, ground_y, m, depth))
                if not shop and i not in self.lock:
                    addresses.append((i, x, p))
            if entries and i not in self.lock:
                level = max(z-(32 if m == 'house_door' else -10) for x, z, m, depth in entries)
                rise = min(level-y[i], self.h[i]*.20)
                if rise > 0:
                    y[i] += rise
                    f['cell'][i, 1] -= rise
                    self.h[i] -= rise
            # The flat skirt behind a ground-floor oriel leaves its three
            # projecting sides unsupported. Follow facade.oriel's plan.
            for k in np.flatnonzero(q == N.index('bay')):
                if self.inside[int(f[i]['grid'])+k]:
                    continue
                x = (k+.5)*cw
                edge = 560*cw/facade.MODULES['bay'][0]
                plan = [(-edge,0),(-.46*edge,300),(.46*edge,300),(edge,0)]
                points = [self.a[i]+self.d[i]*(x+u)+self.n[i]*v for u, v in plan]
                gap = y[i]-self.at(np.array(points)).min()
                if gap <= 2 or gap > 850:
                    continue
                wall = self.wall(i, x, y[i])
                base = -gap-48
                for (a, z), (b, t) in zip(plan, plan[1:]):
                    wall.face([(a,base,z),(b,base,t),(b,0,t),(a,0,z)], ('granite', WHITE), .78)
                self.count['bay plinths'] += 1
            for x, z, m, depth in entries:
                house = m == 'house_door'
                scale = cw/facade.MODULES[m][0]
                gap = y[i]-z
                wall = self.wall(i, x, y[i])
                half = (275 if house else 260 if m == 'timber_door' else 223)*scale
                if gap < 4:
                    # The interpolated road height can sit above the sloping
                    # turf mesh. The original stoop has no underside.
                    if house and gap > -90:
                        wall.block(-half+4,-174,half-4,0,295,STONE)
                        self.count['stoop aprons'] += 1
                    continue
                # Support the existing first tread on both corners, even across a camber.
                side = self.at(self.a[i]+self.d[i]*(x+np.array([[-half],[half]]))+self.n[i]*depth)
                if not m.startswith('shop'):
                    a = (391 if house else 392)*scale
                    wall.block(a-90*scale, min(-gap,side.min()-y[i])-64, a+90*scale, 0, 150, ('granite', WHITE))
                    self.count['scraper supports'] += 1
                # The walk can keep falling beyond the edge of the first
                # tread. Measure both toes of the flight until it lands.
                run = gap
                n = max(1, ceil(run/79))
                bottom = min(side.min()-y[i], -gap)
                while True:
                    end = depth-5+(n-1)*124
                    a = half+7*(n-1)
                    toes = self.at(self.a[i]+self.d[i]*(x+np.array([[-a],[a]]))+self.n[i]*end)
                    bottom = min(bottom, toes.min()-y[i])
                    if n >= 10 or -bottom <= n*82:
                        break
                    n += 1
                run = min(-bottom, 82*n)
                for j in range(n):
                    t = -j*run/n
                    end = depth-5+j*124
                    wall.block(-half-j*7, bottom-96, half+j*7, t,
                               end, STONE, -5 if not j else end-125)
                risers.append((gap, run/n))
            # The original skirt knew only its endpoints. Follow the whole edge.
            foot = levels[0]
            x = np.linspace(0, self.w[i], 2+int(self.w[i]/220))
            lowest = self.at(self.a[i]+self.d[i]*x[:, None]+self.n[i]*30).min()
            if front[foot] != PLAIN or self.h[foot] > 900 or foot == i:
                if 2 < y[i]-lowest < 900:
                    self.wall(i, 0, y[i]).panel(0, lowest-y[i]-80, self.w[i], 0, 0,
                                                (MATS[f[i]['mats'][0]], int(f[i]['wall'])))
                    self.count['missing skirts'] += 1
                continue
            if foot in self.lock:
                continue
            if y[foot] > lowest:
                gaps.append(y[foot]-lowest)
                y[foot] = lowest-80
            f['cell'][foot, 1] = (y[i]-y[foot])/int(f[foot]['rows'])
        self.count['open skirt samples closed'] = len(gaps)
        self.count['threshold supports'] = len(risers)
        print('tread supports', len(risers), 'maximum added riser', max((r[1] for r in risers), default=0))
        if addresses:
            self.numbers(addresses)

    def numbers(self, addresses):
        # Consecutive even or odd numbers on each straight terrace.
        p = np.array([e[2] for e in addresses])
        tree = geo.STRtree(geo.points(p))
        group = list(range(len(p)))

        def root(i):
            while group[i] != i:
                i = group[i]
            return i
        for j, k in tree.query(geo.points(p), predicate='dwithin', distance=19*M).T:
            if j >= k:
                continue
            i, l = addresses[j][0], addresses[k][0]
            if self.d[i]@self.d[l] > .994 and abs((p[k]-p[j])@self.n[i]) < 400:
                group[root(j)] = root(k)
        streets = defaultdict(list)
        for k in range(len(p)):
            streets[root(k)].append(k)
        for key, row in streets.items():
            d = self.d[addresses[key][0]]
            side = 1 if d[np.argmax(abs(d))] > 0 else -1
            row.sort(key=lambda k: side*(p[k]@d))
            for j, k in enumerate(row):
                i, x, _ = addresses[k]
                number = str(2*j+(1 if side > 0 else 2))
                wall = self.wall(i, x, self.y[i])
                timber = self.h[i] < 1450 and self.cells(i)[int(x/self.f[i]['cell'][0])] == N.index('timber_door')
                level, z = (820*self.h[i]/1408, -58) if timber else (887*self.h[i]/1536, -88)
                if not timber:
                    width = 213*self.f[i]['cell'][0]/1280
                    scale = self.h[i]/1536
                    door = (mix(int(key))+3*j)%8
                    wall.panel(-width,150*scale,width,1109*scale,-79,('plate',WHITE),digit=100+door)
                    z = -67
                    self.count['front leaves'] += 1
                a = -18*len(number)
                wall.panel(a-7,level-31,-a+7,level+31,z,LEAD)
                for c in number:
                    wall.panel(a,level-26,a+36,level+26,z+5,('plate', WHITE), digit=int(c))
                    a += 36
                self.count['numbered'] += 1

    def services(self):
        from scipy.spatial import cKDTree
        path = cKDTree(np.frombuffer(self.sec[b'WPNT'],'<u2').reshape(-1,4)[:,:2].astype(float)*8)
        pr = np.frombuffer(self.sec[b'PRSM'], PRISM)
        ring = np.frombuffer(self.sec[b'RING'],'<f4').reshape(-1,2)
        obstacles = geo.STRtree([geo.Polygon(ring[int(k):int(k)+int(n)]) for k,n in
                                zip(pr['first'],pr['count']) if n >= 3])
        plate = ('plate',WHITE)
        shops = modules('shop_door','shop_plate_door','shop_wood','shop_awning','shop_plate','timber_shop')
        gates = modules('mill_door','garage')
        rear = N.index('house_ground')
        for i in np.unique(self.owner[np.isin(self.grid, shops+gates+[rear])]):
            f = self.f[i]
            row = self.cells(i)[:int(f['cols'])]
            cw,h = map(float, f['cell'])
            if i in self.lock or h < 1010:
                continue
            yard = np.all(row == rear)
            boilers = 0
            door_no = mix(int(f['seed']))
            for k,kind in enumerate(row):
                if self.inside[int(f['grid'])+k]:
                    continue
                x = (k+.5)*cw
                wall = self.wall(i,x,self.y[i])
                r = Random(mix(int(f['seed'])+k))
                if kind in shops:
                    if kind in shops[:2] and cw > 1280:
                        edge = cw*(.5-(86 if kind == shops[0] else 52)/2048)
                        wall.panel(edge-cw*374/2048,20,edge-cw*16/2048,h*.55,-274,plate,
                                   digit=100+(0,2,4,6,7)[door_no%5])
                        door_no += 1
                        self.count['shop leaves'] += 1
                    # Fit to the outside ends of the fascia, beyond its lettering.
                    if kind != shops[-1] and cw > 1240:
                        a = .449*cw
                        y = h*.875
                        wall.block(-a-60,y-57,-a+60,y+57,112,IRON,back=35)
                        wall.panel(-a-60,y-57,-a+60,y+57,116,plate,digit=116)
                        wall.block(a-47,y-32,a+47,y+32,146,IRON,back=35)
                        wall.panel(a-39,y-25,a+39,y+19,150,plate,digit=117)
                        self.count['alarm and light'] += 1
                elif kind in gates:
                    # Keep working roller shutters in the row between
                    # steel pairs and timber gates. Never stretch a single
                    # house leaf across a goods entrance.
                    styles = (10,15,12,None) if kind == gates[0] else (12,None,15,None)
                    leaf = styles[door_no%len(styles)]
                    door_no += 1
                    if leaf is None:
                        self.count['retained shutters and gates'] += 1
                        continue
                    w = cw*(.5-130/(1280 if kind == gates[0] else 2048))
                    wall.panel(-w,8,w,h-(330 if kind==gates[0] else 450),-84,plate,
                               digit=100+leaf)
                    self.count['workshop leaves'] += 1
                elif yard and cw >= 875:
                    if self.kitchen(wall,i,cw,h,r,path,obstacles) and k < 7:
                        boilers |= 1 << int(k)
            if boilers:
                f['trim'] = int(f['trim']) & 0xffffff | (boilers<<24)

    def kitchen(self, wall, i, cw, h, r, path, obstacles):
        p = wall.p[::2]
        n,d = self.n[i],self.d[i]
        low = self.at(p+n*100)-self.y[i]
        if abs(low) > 220:
            return
        plate = ('plate',WHITE)
        a = cw*.39
        # Soil stack, boss and waste branch. Leave the sash clear.
        wall.pipe([(-a, h-65),(-a,low-35)],r=23,z=52)
        wall.pipe([(-a,315),(-a+124,339)],r=13,z=52)
        for y in (185,h-134):
            wall.block(-a-34,y-12,-a+34,y+12,83,IRON)
        wall.block(-a-27,h-76,-a+27,h-56,81,IRON)
        wall.block(a-66,325,a+66,490,68,STONE)
        wall.panel(a-51,344,a+51,474,74,LEAD)
        wall.block(a-8,791,a+9,830,73,IRON)
        wall.block(a-9,814,a+11,853,82,IRON,back=61)
        wall.block(a-42,931,a+42,1015,115,STONE)
        wall.panel(a-33,944,a+33,1004,120,BLACK)
        self.count['yard services'] += 1
        if cw < 1100 or h < 1240 or r.random() > .36:
            return True
        w = min(cw*.31,520)
        depth = r.randint(530,785)
        front = p+n*(depth+164)
        plan = geo.Polygon([p+n*z+d*u for u,z in
                           ((-w-32,46),(w+32,46),(w+32,depth+160),(-w-32,depth+160))])
        if len(obstacles.query(plan,predicate='intersects')) or path.query(p+n*depth*.65)[0] < 3*M:
            return True
        y = self.at(front)-self.y[i]
        if abs(y) > 124:
            return True
        # The lean-to spans the original light, including its projecting sill.
        brick = (MATS[self.f[i]['mats'][0]],int(self.f[i]['wall']))
        top = h*.86
        wall.block(-w,-230,w,top,depth,brick)
        wall.block(-w-28,top,w+28,top+62,depth+35,BLACK)
        wall.block(-w-16,top+58,w+16,top+83,depth+22,LEAD)
        wall.block(-229,y+6,229,y+929,depth+26,STONE,back=depth-8)
        wall.panel(-204,y+12,204,y+902,depth+32,plate,digit=r.choice((108,109,111)))
        wall.block(-241,y-98,241,y+16,depth+106,STONE,back=depth-8)
        self.count['kitchens'] += 1
        return True

    def drains(self):
        pipes = modules('house_pipe', 'mill_blank', 'service')
        for levels in self.stack.values():
            for j, i in enumerate(levels):
                width = float(self.f[i]['cell'][0])
                cols = int(self.f[i]['cols'])
                pcs = np.flatnonzero(np.isin(self.cells(i)[:cols], pipes))
                if not len(pcs):
                    continue
                bottom, top = self.y[i], self.y[i]+self.h[i]
                below = levels[j-1] if j else None
                base = self.y[below] if j else bottom
                wall = self.wall(i, 0, bottom)
                for k in pcs:
                    if self.inside[int(self.f[i]['grid'])+k]:
                        self.count['enclosed drains'] += 1
                        continue
                    x = (k+.5)*width
                    if j+1 < len(levels) and self.h[levels[j+1]] < 700:
                        # The last hopper has to meet its eaves.
                        wall.panel(x-20, self.h[i]-12, x+20, self.h[i]+self.h[levels[j+1]]*.70, 63, LEAD)
                        self.count['hopper necks'] += 1
                    if below is None or self.h[below] < 860 or abs(base+self.h[below]-bottom) > 5:
                        z = self.at(self.a[i]+x*self.d[i]+self.n[i]*56)
                        if 6 < bottom-z < 850:
                            wall.pipe([(x,0),(x,z-bottom-35)], look=IRON)
                            self.count['service feet'] += 1
                        if j+1 < len(levels) and self.h[levels[j+1]] > 850:
                            # Ground-level scupper below the yard string course.
                            wall.block(x-97, self.h[i]-22, x+97, self.h[i]+26, 126, LEAD)
                        continue
                    spacing = float(self.f[below]['cell'][0])
                    cell = min(int(x/spacing), int(self.f[below]['cols'])-1)
                    lower = self.cells(below)[cell]
                    if lower in pipes:
                        to = (cell+.5)*spacing
                        if abs(x-to) > 10:
                            wall.pipe([(x,0), (to,-82)], look=IRON)
                            self.count['linked hoppers'] += 1
                        continue
                    # Go round the opening, not down its centre. Stay inside
                    # the bay even when the next house turns a corner here.
                    edge = spacing*.114 if lower != N.index('garage') else spacing*.047
                    to = cell*spacing+(edge if x < (cell+.5)*spacing else spacing-edge)
                    floor = self.at(self.a[i]+to*self.d[i]+self.n[i]*56)
                    if floor > bottom-272:
                        continue
                    z = floor-bottom
                    r = 19*width/facade.MODULES[N[self.cells(i)[k]]][0]
                    wall.pipe([(x,8),(to,-134),(to,z-52)], r=r, look=IRON)
                    for level in (-206, z+179):
                        wall.panel(to-38, level-13, to+38, level+13, 62+r, IRON)
                    self.count['outlets to ground'] += 1

    def bands(self):
        bands = modules('stone_blank','stone_hood','brick_wedge')
        for i in np.unique(self.owner[np.isin(self.grid, bands)]):
            row = self.f[i]
            width, h = row['cell']
            look = MATS[row['mats'][1]], int(row['trim'])
            for j, q in enumerate(self.cells(i).reshape(-1, int(row['cols']))):
                if not np.isin(q, bands).any():
                    continue
                for k in np.flatnonzero(np.isin(q, modules('stone_plain','stone_pediment','stone_arch'))):
                    self.wall(i, width*k, self.y[i]+j*h).block(0, 2, width, 44, 25, look)
                    self.count['string course links'] += 1

    def corners(self):
        from scipy.spatial import cKDTree
        # At a splayed joint the return sometimes begins a few centimetres
        # short of the first wall. Bridge only overlapping storeys in the
        # same masonry. A deliberate passage will be much wider.
        end = self.a+self.w[:,None]*self.d
        near = cKDTree(self.a).query_ball_point(end,84.)
        filled = set()
        for i, candidates in enumerate(near):
            if self.h[i] < 160 or i in self.lock:
                continue
            for j in candidates:
                if i == j or j in self.lock or self.f[i]['mats'][0] != self.f[j]['mats'][0]:
                    continue
                if self.d[i]@self.d[j] < -.85:
                    continue
                shift = self.a[j]-end[i]
                width = hypot(*shift)
                if width < 4:
                    continue
                y = max(self.y[i],self.y[j])
                top = min(self.y[i]+self.h[i],self.y[j]+self.h[j])
                if top-y < 120:
                    continue
                p = end[i]
                if shift@(self.d[i]+self.d[j]) < 0:
                    p,shift = self.a[j],-shift
                strip = Wall(self.bank,(p[0],y,p[1]),shift/width)
                # Overlapping skirts can describe one joint from both
                # sides. Deduplicate after the same two-unit snap as VERT.
                start = p-shift*(3/width)
                finish = p+shift*(1+3/width)
                ends = sorted((tuple(np.rint(start/2)),tuple(np.rint(finish/2))))
                key = (*ends,round(y/2),round(top/2))
                if key in filled:
                    continue
                filled.add(key)
                look = MATS[self.f[i]['mats'][0]],int(self.f[i]['wall'])
                strip.panel(-3,0,width+3,top-y,0,look)
                # The return can be visible from either pavement on a
                # concave corner. Give the backed edge a reverse winding.
                strip.panel(width+3,0,-3,top-y,0,look)
                self.count['splayed joints'] += 1

    def glazing(self):
        # Pick another permutation for adjacent homes sharing a photograph.
        homes = modules('sash_1','sash_2','sash_6','sash_arch','house_ground','house_ground_arch',
                        'timber_oriel','timber_window','stone_plain','bay','brick_pair','stone_hood',
                        'stone_arch','stone_pediment','brick_wedge','panel','panel_small')
        shops = modules('shop_wood','shop_door','shop_awning','shop_plate','shop_plate_door','timber_shop')
        groups = []
        for i in np.unique(self.owner[np.isin(self.grid, homes+shops)]):
            q = self.cells(i)
            board = np.flatnonzero(np.isin(q, shops))
            if len(board):
                groups.append((i in self.lock, int(i), list(map(int, board))))
                continue
            if i in self.lock:
                continue
            cols = int(self.f[i]['cols'])
            cells = [int(k) for k in np.flatnonzero(np.isin(q, homes))]
            pairs = [(k, l) for k in cells for l in (k+cols, k+1)
                     if l in cells and (l == k+cols or l%cols)]
            if not pairs:
                continue
            def repeats(seed):
                photos = {k:int(((mix((seed^(k*2654435))+71)&0xffffff)/16777216)*11.99) for k in cells}
                return sum(photos[k] == photos[l] for k, l in pairs)
            seed = int(self.f[i]['seed'])
            n = repeats(seed)
            if n:
                self.count['adjacent same room before'] += n
                best = seed
                for j in range(1, 32769):
                    s = mix(seed+j)
                    hits = repeats(s)
                    if hits < n:
                        n, best = hits, s
                    if not n:
                        break
                if n:
                    # Very long blocks have dozens of independent pairs. Test
                    # their candidates in batches with the same uint32 mix.
                    for start in range(32769,1048576,8192):
                        ok = np.arange(start,start+8192,dtype=np.uint32)^np.uint32(seed)
                        for k,l in pairs:
                            v = np.stack((ok^(k*2654435),ok^(l*2654435)))+np.uint32(71)
                            v = (v^(v>>16))*np.uint32(0x7feb352d)
                            v = (v^(v>>15))*np.uint32(0x846ca68b)
                            room = ((v^(v>>16))&0xffffff)*(11.99/16777216)
                            ok = ok[room[0].astype(int) != room[1].astype(int)]
                            if not len(ok):
                                break
                        if len(ok):
                            best = int(ok[0])
                            n = repeats(best)
                            assert not n
                            break
                self.count['adjacent same room after'] += n
                self.f[i]['seed'] = best

        # Resolve collisions locally. Reserve the real interiors first.
        # Same page order as shopPage in city_shaders.h. Names sharing
        # stock count as a collision too, including around corners.
        pages = (0,1,2,3,4,5,6,7,8,8,9,10,6,11,119,12,13,14,17,15,11,16,117,8,
                 18,19,20,21,22,23,24,1,19,2,26,8,27,28,25,10,17,116,30,8,27,8,
                 43,121,38,32,8,28,33,34,6,19,39,10,37,11,119,8,35,36)
        points, owner, slots = [], [], {}
        for locked,i,cols in groups:
            slots[i] = []
            for k in cols:
                slots[i].append(len(points))
                owner.append(i)
                points.append(self.a[i]+self.d[i]*(k+.5)*self.f[i]['cell'][0])
        if not points:
            return
        from scipy.spatial import cKDTree
        tree = cKDTree(points)
        neighbours = tree.query_ball_tree(tree,75*M)
        distances = [{j:hypot(*(points[j]-p))/M for j in neighbours[k] if owner[j] != owner[k]}
                     for k,p in enumerate(points)]
        def boards(seed,cols):
            return [mix(seed^(k*2654435))%64 for k in cols]
        def report(label):
            stock = []
            for _,i,cols in groups:
                stock.extend(pages[b] for b in boards(int(self.f[i]['seed']),cols))
            for radius in (48,75):
                self.count['same display %dm '%radius+label] = sum(
                    k<j and stock[j]==stock[k] and hypot(*(points[k]-points[j])) < radius*M
                    for k,row in enumerate(neighbours) for j in row)
        report('before')
        # A counter with a keeper can change its trade (citizens.py follows the board). Pubs, kitchens, banks and
        # the houses one can walk into keep the name they have.
        from folk.atlas import SIGNS
        from folk.rooms import OTHERS
        from folk.works import TRADES
        plain = {b for b,(name,trade) in enumerate(SIGNS) if trade in TRADES and name not in OTHERS
                 and all(t in ('shopkeeper','assistant') for t,_ in TRADES[trade]['staff'])}
        alone = {b for b,(name,_) in enumerate(SIGNS) if name in OTHERS}
        first = np.frombuffer(self.sec[b'FACD'], FACADE)['seed']
        placed = {}
        # Start with the most constrained runs. Later sweeps can change
        # the *other* party to a clash, even if this shop is a real room.
        order = sorted(groups,key=lambda row:(not row[0],-len(row[2]),-len(neighbours[slots[row[1]][0]])))
        for sweep in range(4):
            for locked,i,cols in order:
                near = [Counter() for k in cols]
                for row,slot in zip(near,slots[i]):
                    for j,distance in distances[slot].items():
                        if j in placed:
                            row[placed[j]] += 1+int(75-distance)+(1000 if distance < 48 else 0)
                was = boards(int(first[i]),cols)
                def penalty(signs):
                    pics = [pages[b] for b in signs]
                    # Bespoke businesses have their own permanent premises.
                    fixed = sum(b in (1,15,18,40,56) for b in signs)
                    # Whoever works, drinks or eats there does so in the citizens' book.
                    wrong = sum(a != b and not (a in plain and b in plain and b not in alone) for a,b in zip(was,signs))
                    return wrong*10000000 + (fixed+len(pics)-len(set(pics)))*100000 + sum(
                        row.get(b,0) for row,b in zip(near,pics))
                seed = int(self.f[i]['seed'])
                signs = boards(seed,cols)
                loss = penalty(signs)
                if not locked and loss:
                    for j in range(1,8193):
                        candidate = mix(seed+j+8192*sweep)
                        alt = boards(candidate,cols)
                        score = penalty(alt)
                        if score < loss:
                            signs,loss = alt,score
                            self.f[i]['seed'] = candidate
                            if not loss:
                                break
                for slot,b in zip(slots[i],signs):
                    placed[slot] = pages[b]
            order.reverse()
        for _,i,cols in groups:
            a, b = boards(int(first[i]),cols), boards(int(self.f[i]['seed']),cols)
            self.count['boards'] += len(cols)
            self.count['boards with another name'] += sum(x != y for x,y in zip(a,b))
            self.count['boards of another kind of house'] += sum(x != y and not (x in plain and y in plain) for x,y in zip(a,b))
        report('after')

    def roofs(self, first):
        mesh = np.frombuffer(self.sec[b'MESH'], MESH)
        chunks = np.frombuffer(self.sec[b'CHNK'], CHNK)
        index = np.frombuffer(self.sec[b'INDX'], '<u4')
        v = np.frombuffer(self.sec[b'VERT'], VERTEX)
        th = np.frombuffer(self.sec[b'THNG'], THING).copy()
        names = self.sec[b'PNAM'].split(b'\0')
        rolls = [first+i for i, name in enumerate(names) if name.startswith(b'roof_roll_')]
        centres = {tuple(th[i]['p']): i for i in np.flatnonzero(np.isin(th['mesh'], rolls))}
        slopes, pitched, bays = {}, set(), set()
        for j, m in enumerate(mesh[chunks['mesh']]):
            base = np.array([(j//16+.5)*32768, 26000, (j%16+.5)*32768])
            tri = index[int(m['first'][0]):][:int(m['count'][0])].reshape(-1, 3)+m['base']
            face = v[tri[:, 0]]
            tile = np.isin(face['m'], [MAT['tiles'], MAT['slate']]) & (face['n'][:, 1] > 0)
            end = (face['m'] >= 7) & (face['m'] <= 16) & (face['n'][:, 1] == 0)
            for t in tri[tile]:
                p = base+v['p'][t].astype(float)*2
                if np.ptp(p[:, 1]) < 170:
                    continue
                norm = tuple(v['n'][t[0]])
                for a, b in zip(p, p[[1,2,0]]):
                    if a[1] == b[1]:
                        continue
                    edge = tuple(sorted((tuple(a), tuple(b))))
                    if edge in slopes:
                        # Only two halves of the SAME warped quad carry the
                        # very same stored normal. True hips have different ones.
                        k = centres.get(tuple((a+b)*.5))
                        if k is not None and slopes[edge] == norm:
                            th[k]['far'] = 0
                            self.count['false hips retired'] += 1
                        pitched.add(edge)
                    slopes[edge] = norm
            for t in tri[end]:
                p = base+v['p'][t].astype(float)*2
                a, b, peak = p[np.argsort(p[:, 1])]
                if not 86 <= b[1]-a[1] <= 94 or peak[1]-b[1] < 545:
                    continue
                run = b[::2]-a[::2]
                length = hypot(*run)
                if length < 1260 or hypot(*(peak[::2]-(a[::2]+b[::2])/2)) > 4 or tuple(peak) in bays:
                    continue
                # Only the triangular face of a gable has this 90 unit apron.
                bays.add(tuple(peak))
                d = run/length
                if d[1]*v['n'][t[0],0]-d[0]*v['n'][t[0],2] < 0:
                    d = -d
                wall = Wall(self.bank, peak, d)
                h = peak[1]-b[1]
                if h > 870 and length > 1950:
                    wall.opening(0, -.67*h, 286, 216, STONE, True)
                else:
                    wall.tie(0, -.58*h, True)
                self.count['gable vents and ties'] += 1
        for edge in sorted(slopes.keys()-pitched):
            a, b = map(np.array, edge)
            d = b[::2]-a[::2]
            w = hypot(*d)
            if w < 350:
                continue
            dy = b[1]-a[1]
            # Two-sided slate verge. The old roof ended at a paper edge.
            wall = Wall(self.bank, a, d/w)
            q = [(0,-68,0),(w,dy-68,0),(w,dy,0),(0,0,0)]
            wall.face(q, IRON)
            wall.face(q[::-1], IRON)
            self.count['verges closed'] += 1
        self.sec[b'THNG'] = th.tobytes()

    def finish(self, first):
        self.inside = self.buried()
        self.entrances()
        self.services()
        self.ends()
        self.bands()
        self.corners()
        self.drains()
        self.glazing()
        self.roofs(first)
        build(self.sec, self.bank, self.count)
        self.sec[b'FACD'] = self.f.tobytes()
        self.sec[b'GRID'] = self.grid.tobytes()
        print(dict(self.count), flush=True)


def refit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('use a different output directory')
    head, order, sec = addcar.load(str(old/'city.trc'))
    if head[3] != len(N) or sec[b'MATS'].split(b'\0')[:-1] != [s.encode() for s in MATS]:
        raise ValueError('unexpected facade modules or materials')
    compact(sec)
    town = Street(sec)
    town.finish(head[3])
    new.mkdir(exist_ok=True, parents=True)
    addcar.save(str(new/'city.trc'), head, order, sec)
    if (old/'street.tex').exists():
        import streetart
        from fit_s_art import TEXCONV
        streetart.fronts(old/'street.tex',new/'street.tex',Path('build/street'),TEXCONV)


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))
