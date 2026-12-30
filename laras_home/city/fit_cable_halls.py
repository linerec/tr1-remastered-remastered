"""Fit the three festival stations and the loose bullwheel. run.py fit_cable_halls OLD NEW"""
from pathlib import Path
import sys

import numpy as np

import addcar
import bodies
import cable_halls as halls
import holds
from joy_docks import Port
from fit_climb import FACE
from mesh import VERTEX
from pack import MESH, THING, CHNK
from rope_line import DECK, M
import traffic as tr

PLAT = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)])
WALT = np.dtype([('way', '<u4'), ('step', '<u4'), ('y', '<f4'), ('half', '<f4')])


def clear(t):
    """Retire the old fittings with their lights, grips and tread faces.
    Keep row numbers. No work in adjoining gardens or on the relay above."""
    a = t.at[:, ::2]/M
    park = np.linalg.norm(a-halls.ORIGIN['park'], axis=1)
    isle = np.linalg.norm(a-halls.CENTRE, axis=1)
    gone = ((park < 9) & np.isin(t.kind, ['greens_park_lamp', 'bed', 'bench']) |
            (isle < 12) & np.isin(t.kind, ['greens_lime_tree', 'lamp_tall']) |
            (np.linalg.norm(a-(halls.CENTRE+halls.STEM), axis=1) < 1.2) & (t.kind == 'greens_shrubbery'))
    print('retired', t.kind[gone].tolist())
    t.things['p'][gone, 1] -= 70*M
    lamp = np.frombuffer(t.sec[b'LAMP'], '<f4').reshape(-1, 8).copy()
    for i in np.flatnonzero(gone):
        if 'lamp' in t.kind[i]:
            m = np.linalg.norm(lamp[:, [0, 2]]/M-a[i], axis=1) < 2.12
            lamp[m, 1] -= 70*M
    t.sec[b'LAMP'] = lamp.tobytes()
    h = t.original.copy()
    hit = np.isin(h['owner'], np.flatnonzero(gone)+holds.PROP)
    for p in a[gone & (t.kind == 'greens_park_lamp')]:
        hit |= (np.linalg.norm(h['a'][:, ::2]/M-p, axis=1) < .6) & (h['a'][:, 1] < 4*M)
    for field in ('a', 'b'):
        h[field][hit, 1] -= 70*M
    t.original = h
    steps = np.frombuffer(t.sec[b'STEP'], FACE).copy()
    p = steps['p'].mean(1)/M
    tree, = a[gone & (t.kind == 'greens_lime_tree')]
    old = (np.linalg.norm(p[:, ::2]-tree, axis=1) < 2.9) & (p[:, 1] > .48) & (p[:, 1] < 6)
    steps['p'][old, :, 1] -= 70*M
    print('retired holds', hit.sum(), 'tree faces', old.sum())
    t.sec[b'STEP'] = steps.tobytes()


def collision(t, k):
    o = halls.at(halls.ORIGIN[k.name], k.floor)
    def world(p):
        return (o+p)*M
    for a, b, w, lo, hi, mat in k.walls:
        t.wall(world(halls.at(a)), world(halls.at(b)), w, (lo+k.floor)*M, (hi+k.floor)*M, mat)
    for a, b, kind, normal, width in k.holds:
        t.grip(world(a), world(b), kind, width, normal, 17)
    t.floors.extend((world(a), world(b), half*M, deep*M, 1, (0, 0, 0)) for a, b, half, deep in k.plats)
    t.faces.extend((world(p), 2) for p in k.faces)
    t.lamps.extend((*world(p), 10*M, 1., .73, .39, 1.65) for p in k.lights)
    print(k.name, 'PLAT WALL STEP HOLD LAMP', len(k.plats), len(k.walls), len(k.faces), len(k.holds), len(k.lights))


class Bank:
    """Insert models immediately before the chunk meshes. Each visible
    thing gets a free span in a nearby chunk, with all three LODs in range."""
    def __init__(self, t):
        self.t = t
        s = t.sec
        self.v, self.i = [s[b'VERT']], [s[b'INDX']]
        self.nv, self.ni = len(self.v[0])//VERTEX.itemsize, len(self.i[0])//4
        self.mesh = np.frombuffer(s[b'MESH'], MESH).copy()
        self.spans = np.frombuffer(s[b'GDS3'], '<u4').reshape(-1, 2).copy()
        self.chunks = np.frombuffer(s[b'CHNK'], CHNK).copy()
        self.names, self.rows = [], []

    def append(self, row, level, v, t):
        used, back = np.unique(t, return_inverse=True)
        row['first'][level], row['count'][level] = self.ni, t.size
        self.v.append(v[used].tobytes())
        self.i.append((back.ravel()+self.nv-int(row['base'])).astype('<u4').tobytes())
        self.nv += len(used)
        self.ni += t.size

    def model(self, name, maker, where=None):
        if name in self.t.names or name in self.names:
            raise ValueError('duplicate station mesh '+name)
        row = np.zeros((), MESH)
        row['base'], row['near'] = self.nv, (55*M, 185*M, 0)
        row['flags'] = 8 if where is not None else 0
        for level in range(3):
            k = maker(level)
            v, t, scale = k.finish(.5)
            self.append(row, level, v, t)
            if not level:
                pts = v['p'].astype(float)*scale
                row['scale'], row['c'], row['r'] = scale, (pts.max(0)+pts.min(0))/2, np.linalg.norm(np.ptp(pts, axis=0))/2+2
                if where is not None:
                    collision(self.t, k)
        print(name, 'triangles', (row['count']//3).tolist(), flush=True)
        if where is not None:
            item = np.zeros((), THING)
            item['mesh'] = self.t.head[4]+len(self.names)
            item['p'], item['far'], item['scale'] = where, 950*M, 4096
            item['tint'], item['seed'] = 0xffffffff, 0x198800+len(self.names)
            free, = np.nonzero(self.spans[:, 1] == 0)
            pick = free[np.linalg.norm(self.chunks['c'][free][:, ::2]-where[::2], axis=1).argmin()]
            self.spans[pick] = len(self.t.things)+len(self.t.props), 1
            c = self.chunks[pick]
            c['r'] = max(c['r'], np.linalg.norm(where-c['c'])+row['r']+np.linalg.norm(row['c']))
            c['high'] = max(c['high'], where[1]+pts[:, 1].max()+2)
            c['low'] = min(c['low'], where[1]+pts[:, 1].min()-2)
            self.t.props.append(item)
        self.names.append(name)
        self.rows.append(row)

    def finish(self):
        t, s = self.t, self.t.sec
        cut = t.head[4]
        t.head[4] += len(self.rows)
        self.chunks['mesh'] += len(self.rows)
        s[b'CHNK'], s[b'GDS3'] = self.chunks.tobytes(), self.spans.tobytes()
        s[b'MESH'] = np.concatenate([self.mesh[:cut], np.array(self.rows, MESH), self.mesh[cut:]]).tobytes()
        s[b'PNAM'] += b''.join(n.encode()+b'\0' for n in self.names)
        s[b'BODY'] += bytes(len(self.rows)*bodies.BODY.itemsize)
        s[b'VERT'], s[b'INDX'] = b''.join(self.v), b''.join(self.i)
        s[b'THNG'] = t.things.tobytes()+np.array(t.props, THING).tobytes()
        s[b'WALL'] += np.array(t.collision, bodies.WALL).tobytes()
        s[b'STEP'] += np.array(t.faces, FACE).tobytes()
        s[b'LAMP'] += np.array(t.lamps, '<f4').tobytes()
        # The liner owns the tail of PLAT.
        p = np.frombuffer(s[b'PLAT'], PLAT)
        end = len(p)-int(np.frombuffer(s[b'SHIP'], '<u4')[0])
        assert len(p)+len(t.floors) < 60000
        s[b'PLAT'] = np.concatenate([p[:end], np.array(t.floors, PLAT), p[end:]]).tobytes()
        h = np.concatenate([t.original, np.array(t.grips, holds.HOLD)])
        x, z = ((h['a']+h['b'])[:, ::2]/8192).astype(int).T
        cells = z*128+x
        s[b'HOLD'] = h[np.argsort(cells, kind='stable')].tobytes()
        s[b'HCEL'] = np.searchsorted(np.sort(cells), np.arange(129*129)).astype('<u4').tobytes()


def park_way(q, west):
    """Local metres. Both junctions and the WPLC beside the fountain stay put."""
    if west:
        # A low walk around both portals. This way used to be just one chord.
        return np.vstack([q[0], [-8.93, -2.29], [
            (max(6.95, halls.radial('park', a))+.56)*halls.unit(a)
            for a in np.arange(196, 277, 5)*halls.DEG], [1.22, -7.59], q[-1]])
    # Cross the two fan stairs, rounding the *outside* of the turning wheel.
    head = q[:np.flatnonzero(np.linalg.norm(q, axis=1) < 10.5)[0]]
    return np.vstack([head, [-6.14, 8.13], [-4.77, 6.19], [-3.77, 5.71], [-2.39, 4.55],
                      [halls.unit(a*halls.DEG)*3.99 for a in range(110, -31, -10)],
                      [3.37, -3.05], [2.73, -4.96], [2.39, -6.86], q[-1]])


def paths(t):
    import shapely as sh
    s = t.sec
    ways = np.frombuffer(s[b'WWAY'], tr.WAY).copy()
    step = np.frombuffer(s[b'WPNT'], tr.STEP)
    centre = halls.ORIGIN['park']
    points = np.stack([step['x'], step['z']], 1)*8./M-centre
    count = 0
    for i, w in enumerate(ways):
        q = points[w['first']:w['first']+w['count']]
        if not len(q) or np.linalg.norm(q[-1]-(3.06, -7.26)) > .1:
            continue
        west = np.linalg.norm(q[0]-(-9.59, -1.62)) < .12
        if not west and np.linalg.norm(q, axis=1).min() > 2.:
            continue
        xy = np.rint((park_way(q, west)+centre)*M/8)
        v = np.zeros(len(xy), tr.STEP)
        v['x'], v['z'] = xy.T
        v['left'] = v['right'] = int(.18*M)
        p = xy*8/M-centre
        shift = sh.hausdorff_distance(sh.LineString(q), sh.LineString(p), densify=.05)
        assert shift < 2.5, shift
        w['length'] = np.linalg.norm(np.diff(xy, axis=0), axis=1).sum()*8
        w['count'], w['first'] = len(v), len(s[b'WPNT'])//tr.STEP.itemsize
        s[b'WPNT'] += v.tobytes()
        height = np.zeros(len(v), WALT)
        height['way'], height['step'], height['half'] = i, np.arange(len(v)), .43*M
        for j, u in enumerate(p):
            ground = t.ground(*(xy[j]*8))
            r = np.linalg.norm(u)
            radius = halls.radial('park', halls.angle(u))
            h = ground
            if not west:
                h = max(h, DECK['park']*M) if r < radius else ground
                for c, span, n, edge, low in halls.STEPS:
                    if abs(halls.angle(u)/halls.DEG % 360-c) < span and r > edge:
                        h = max(ground, (DECK['park']-(DECK['park']-low)*(r-edge)/(.30*n))*M)
            height['y'][j] = h
        s[b'WALT'] += height.tobytes()
        print('park way', i, 'shift', round(shift, 3), 'm', len(v), 'points')
        count += 1
    assert count == 2
    s[b'WWAY'] = ways.tobytes()


def open_pier(bank):
    """The north rail is part of the pier mesh, with some rails a full
    twenty metres long. Trim each triangle at the two new end posts."""
    t = bank.t
    place = halls.ORIGIN['pier']+halls.MOUTH
    e, n = halls.ALONG, halls.NORTH
    index, = np.flatnonzero(t.kind == 'pier.2.0')
    thing = t.things[index]
    row = bank.mesh[thing['mesh']]
    before = row.copy()
    row['base'] = bank.nv
    a = thing['yaw']*(np.pi/32768.)
    c, s = np.cos(a), np.sin(a)
    rot = np.array([[c, s], [s, -c]])
    for level in range(3):
        first, count = int(before['first'][level]), int(before['count'][level])
        ix = t.indices[first:first+count].reshape(-1, 3)
        base = int(before['base'])
        v = t.corners[base:base+int(ix.max())+1]
        scale = before['scale']*float(thing['scale'])/4096/M
        p = v['p'].astype(float)*scale
        local = p[:, ::2]@rot+thing['p'][::2]/M-place
        x, z = local@e, local@n
        y = p[:, 1]
        cut = ((x[ix].min(1) < 1.5) & (x[ix].max(1) > -1.5) &
               (abs(z[ix]).max(1) < .105) & (y[ix].max(1) > .057) & (y[ix].max(1) < 1.27))
        assert cut.any()
        extra, pieces = [], []
        for tri in ix[cut]:
            for sign in (-1, 1):
                poly = []
                for i, j in zip(tri, np.roll(tri, -1)):
                    u, w = x[i]*sign-1.5, x[j]*sign-1.5
                    if u >= 0:
                        poly.append(i)
                    if (u >= 0) != (w >= 0):
                        vertex = v[i].copy()
                        vertex['p'] = np.rint((p[i]+(p[j]-p[i])*u/(u-w))/scale)
                        poly.append(len(v)+len(extra))
                        extra.append(vertex)
                for j in range(2, len(poly)):
                    pieces.append([poly[0], poly[j-1], poly[j]])
        bank.append(row, level, np.concatenate([v, np.array(extra, VERTEX)]),
                    np.vstack([ix[~cut], np.array(pieces).reshape(-1, 3)]))
        print('pier rail', level, cut.sum(), 'triangles trimmed')
    # Keep the old prism number. Its two survivors are ordinary rail walls.
    seen = 0
    for prism in t.prism:
        start, count, low, high = prism
        if count != 4 or abs(high/M-2.23) > .01:
            continue
        vertices = t.ring[start:start+count]/M-place
        x = vertices@e
        if abs(vertices@n).max() > .08 or not x.min() < -1.5 < 1.5 < x.max():
            continue
        for u, v in [(x.min(), -1.5), (1.5, x.max())]:
            p, q = [halls.at(place+d*e, high/M)*M for d in (u, v)]
            t.wall(p, q, .046, low, high, 267)
            t.grip(p, q, flags=17)
        prism['low'], prism['high'] = low-70*M, high-70*M
        seen += 1
    assert seen == 1
    t.sec[b'PRSM'] = t.prism.tobytes()


def fit(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('use a separate output folder')
    t = Port(old)
    t.floors, t.faces, t.lamps = [], [], []
    bank = Bank(t)
    clear(t)
    paths(t)
    open_pier(bank)
    for name in ('island', 'park', 'pier'):
        where = halls.at(halls.ORIGIN[name], DECK[name])*M
        bank.model('cable_'+name, lambda level: halls.model(name, level), where)
    bank.model('cable_wheel', halls.bullwheel)
    bank.finish()
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), t.head, t.order, t.sec)


if __name__ == '__main__':
    fit(*map(Path, sys.argv[1:]))
