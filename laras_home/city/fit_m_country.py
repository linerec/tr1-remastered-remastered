"""run.py fit_m_country OLD NEW. The land outside Kingsmere again: hills with valleys that water has cut (country_relief), farmed since a thousand years
(country_plan). Writes `far` (the shape, houses, marks) and `country.look` (what grows where, single trees). The town's rim keeps its numbers and heights."""
import math
import sys
from pathlib import Path

import numpy as np
from scipy import ndimage as nd
from scipy.spatial import cKDTree

import country_pack
import country_places
import country_plan
import country_relief as R
import fit_far as F

M = F.M
SEA = F.SEA
# (as far as this many blocks from the town, this far from one line to the next)
RINGS = ((1, .5), (4, 1), (20, 2), (72, 4), (232, 6), (900, 10), (2000, 16), (4200, 28), (8000, 60), (14000, 120), (27200, 400))
WHITE, CREAM, STONE, BROWN, BRICK = (226, 220, 202), (206, 194, 164), (150, 141, 120), (128, 112, 90), (142, 88, 66)


class Ground:
    """Heights in metres at any place, as smooth as the net that asks can show."""
    def __init__(s, d):
        s.d = d
        s.soft = {(k, w): nd.gaussian_filter(d[k], w) if w else d[k] for k in ('near', 'wide') for w in (0, .8, 1.6, 3.)}

    def read(s, key, x, z, w):
        x0, z0, step = s.d[key+'_at']
        return nd.map_coordinates(s.soft[key, w], [(x-x0)/step, (z-z0)/step], order=1, mode='nearest')

    def __call__(s, x, z, pitch=0.):
        x, z = np.broadcast_arrays(np.asarray(x, float), np.asarray(z, float))
        x0, z0, step = s.d['near_at']
        n = s.d['near'].shape[0]*step
        edge = np.minimum(np.minimum(x-x0, x0+n-x), np.minimum(z-z0, z0+n-z))
        k = R.smooth((edge-60)/700)
        w = 0 if pitch < 16 else .8 if pitch < 40 else 1.6 if pitch < 90 else 3.
        near = s.read('near', x, z, w)
        wide = s.read('wide', x, z, 0 if pitch < 120 else .8)
        h = wide+(near-wide)*k
        # Mud banks, wider towards the sea; the channel itself lies under the tide.
        b = abs(z-R.river(np.minimum(x, 0)))-R.channel(np.minimum(x, 0))
        bed = SEA-3.8+4.9*F.ease(-24, 14, b)+1.5*F.ease(14, 58, b)
        return np.where((x < 2) & (b < 90), np.minimum(h, bed+(np.maximum(h, bed)-bed)*F.ease(8, 90, b)), h)


def islands(x, z):
    """A long low island with a stack and an outlier: cliffs all round, grass on top."""
    u, v = x/M, z/M
    h = np.full(np.shape(x), SEA-6.)
    rough = .10*np.sin(v/9.1+u/6.3)+.07*np.sin(v/4.3-u/3.1)+.05*np.sin(v/2.1+u/1.7)
    for cx, cz, w, l, top in ((1340, 49, 115, 242, 47), (1432, -178, 26, 47, 24), (1260, 231, 39, 74, 30)):
        t = np.hypot((u-cx+.27*(v-cz))/w, (v-cz)/l)+rough
        crown = top*(.62+.38*np.clip(1-t, 0, 1)**.6)+4*np.sin(v/31+u/17)
        h = np.maximum(h, SEA-6+(crown+6)*(1-F.ease(.88, 1.04, t)))
    return h


def surface(height, surf, ground, wood):
    lines, pitch, tri, n, d = [], [], [], 0, 0
    for stop, step in RINGS:
        while d <= stop:
            line = F.perimeter(d, step)
            if n:
                tri.append(F.stitch(lines[-1], line, n-len(lines[-1]), n))
            lines.append(line)
            pitch.append(np.full(len(line), step*M))
            n += len(line)
            d += step
    x, z = np.concatenate(lines).T.copy()
    pitch = np.concatenate(pitch)
    d = np.maximum(np.maximum(-x, x-512), np.maximum(F.SOUTH-z, z-512))
    # The shore is a line of its own in the net: whatever stands within half a step of it stands on it.
    inland = F.coast(z)-x
    foot = (d > 26) & (abs(inland)*M < pitch*.5)
    x[foot] += inland[foot]
    inland[foot] = 0
    h = np.empty(n)
    for p in np.unique(pitch):
        k = pitch == p
        h[k] = ground(x[k]*M, z[k]*M, p)
    h = np.maximum(h, SEA+1.2+.20*np.clip(inland*M, 0, 30))             # no land without a step up from the beach
    river = (x < 1) & (abs(z*M-R.river(np.minimum(x, 0)*M)) < R.channel(np.minimum(x, 0)*M)+58)
    h = np.where(river, ground(x*M, z*M), h)
    h = np.where(inland > 0, h, SEA-6*F.ease(0, 6, -inland))
    h = np.maximum(h, np.where(inland < -30, islands(x*M, z*M), -99))
    # The rim: what the town's own field and Home's hills have there.
    ix, iz = (np.clip(np.rint(2*q).astype(int), 0, 1024) for q in (x, z))
    rim = height[ix, iz]
    wet = surf[np.minimum(2047, ix*2), np.minimum(2047, iz*2)] == 6
    rim = np.where(wet, SEA-3, rim)
    home = F.estate(x, z)
    home += (rim-home)*(1-F.ease(0, 48, -z))
    rim = np.where(z < 0, home, rim)
    for axis, edge in ((x, z == F.SOUTH), (z, (x == 0) & (z <= 0)), (z, (x == 512) & (z <= 0))):
        mask = (d == 0) & edge
        knots = mask & (axis % 4 == 0)
        a, b = axis[knots], rim[knots]
        order = a.argsort()
        rim[mask] = np.interp(axis[mask], a[order], b[order])
    h = rim+(h-rim)*F.ease(0, np.where(wet & (z >= 0), 9, 60), d)
    v = np.zeros(n, F.VERTEX)
    waterline = SEA-.32*F.ease(0, 14, d)*F.ease(285, 330, x)
    v['p'] = np.column_stack([x*M, np.maximum(h, waterline), z*M])
    country_places.shape(v['p'])  # JOY places
    i, j = (((q*M-c)/country_plan.CELL).astype(int) for q, c in ((x, country_plan.X0), (z, country_plan.Z0)))
    held = (i >= 0) & (j >= 0) & (i < country_plan.SIDE) & (j < country_plan.SIDE)
    v['wood'][held] = wood[i[held], j[held]]
    v['kind'] = F.SOIL
    v['rgb'] = 128, 140, 84
    t = np.vstack(tri)
    pts = v['p'][t]
    a = np.cross(pts[:, 1]-pts[:, 0], pts[:, 2]-pts[:, 0])
    a *= np.where(a[:, 1:2] < 0, -1, 1)
    m = np.stack([np.bincount(t.ravel(), np.repeat(c, 3), minlength=n) for c in a.T], axis=1)
    v['n'] = np.rint(127+127*m/np.maximum(1.e-9, np.linalg.norm(m, axis=1)[:, None]))
    return v, t, len(lines[0])


def house(m, x, z, y, angle, w, l, eaves, roof, col, rng):
    m.block(x, y-3, z, w, eaves+3, l, col, roof, angle)
    c, s = math.cos(angle), math.sin(angle)
    for side in ((-1, 1) if w > 10 else (1,)):
        a = side*(w/2-1.1)
        m.block(x+a*c, y+eaves+roof-1.2, z+a*s, .9, 2.4, 1.3, BRICK if rng.random() < .6 else STONE, angle=angle)
    if rng.random() < .7:
        a, b = rng.uniform(-.3, .3)*w, l/2+.3
        m.dot(x+a*c-b*s, y+2., z+a*s+b*c, F.GOLD)


def villages(m, plan, rng):
    """Houses stand along the lanes with their long side to them, thick round the church, thin at the ends."""
    ends = [q for _, p in plan['ways'] for q in np.column_stack((p, np.gradient(p, axis=0)))]
    ends = np.array(ends)
    net = cKDTree(ends[:, :2])
    stand = []

    def free(x, z, r):
        if any((x-a)**2+(z-b)**2 < (r+c)**2 for a, b, c in stand):
            return False
        return bool(country_plan.dry(np.array(x), np.array(z), 14)) and not country_plan.town(np.array(x), np.array(z), 30)
    houses = 0
    for i, (cx, cz) in enumerate(plan['villages']):
        size = rng.uniform(150, 330)
        # The church on its own ground beside the first lane.
        k = net.query([cx, cz])[1]
        x, z, dx, dz = ends[k]
        l = math.hypot(dx, dz) or 1
        side = 1 if rng.random() < .5 else -1
        x, z = x-dz/l*side*27, z+dx/l*side*27
        y = m.floor(x, z)
        if free(x, z, 16) and y > SEA+4:
            stand.append((x, z, 18))
            m.block(x+9, y-4, z, 21, 11, 9, STONE, 5)
            m.block(x-7.5, y-4, z, 6.2, 21+i % 3*2, 6.2, STONE)
            if i % 3 == 1:
                m.tower(x-7.5, z, [(y+17+i % 3*2, 3.2), (y+33, .15)], F.SLATE, 8)
            else:
                for a in (-2.6, 2.6):
                    for b in (-2.6, 2.6):
                        m.block(x-7.5+a, y+17+i % 3*2, z+b, .9, 1.7, .9, STONE)
        near = net.query_ball_point([cx, cz], size)
        for k in rng.permutation(near):
            x, z, dx, dz = ends[k]
            r = math.hypot(x-cx, z-cz)/size
            for row in (0, 1):
                for side in (-1, 1):
                    if rng.random() < .25+.6*r+.3*row:
                        continue
                    l = math.hypot(dx, dz) or 1
                    w, deep = rng.uniform(8, 15), rng.uniform(6.2, 8.2)
                    off = 5.2+deep/2+rng.uniform(.5, 4)+row*rng.uniform(17, 26)
                    a, b = x-dz/l*side*off+rng.uniform(-3, 3)*dx/l, z+dx/l*side*off+rng.uniform(-3, 3)*dz/l
                    if not free(a, b, w*.56) or net.query([a, b])[0] < deep/2+3.4:
                        continue
                    y = m.floor(a, b)
                    if y < SEA+3 or abs(m.floor(a+6, b)-m.floor(a-6, b))+abs(m.floor(a, b+6)-m.floor(a, b-6)) > 4.4:
                        continue
                    stand.append((a, b, w*.56))
                    col = (WHITE, CREAM, STONE, STONE, BROWN, BRICK)[rng.integers(6)]
                    house(m, a, b, y, math.atan2(dz, dx)+rng.normal(0, .05), w, deep, rng.uniform(4.2, 5.8), rng.uniform(2.4, 3.3), col, rng)
                    houses += 1
    # Farms: a house, two or three long barns round a yard.
    for cx, cz in plan['farms']:
        turn = rng.uniform(0, math.pi)
        c, s = math.cos(turn), math.sin(turn)
        for j, (a, b, w, l, e, r) in enumerate(((0, 0, 12, 7, 5.2, 2.8), (19, 6, 9, 24, 4.4, 2.6), (2, 21, 20, 8, 3.8, 2.4), (-18, 13, 8, 17, 4.6, 2.6))):
            if j == 3 and rng.random() < .4:
                continue
            x, z = cx+a*c-b*s, cz+a*s+b*c
            if not free(x, z, 5):
                continue
            stand.append((x, z, 7))
            y = m.floor(x, z)
            if j:
                m.block(x, y-3, z, w, e+3, l, (STONE, BROWN, (104, 110, 104))[rng.integers(3)], r, turn)
            else:
                house(m, x, z, y, turn, w, l, e, r, (WHITE, STONE, CREAM)[rng.integers(3)], rng)
    print('villages', len(plan['villages']), 'houses', houses, 'farms', len(plan['farms']))
    return np.array(stand)


def sites(ground):
    """Where the great works of the country can stand: on ground that is there, not on a block of concrete."""
    def look(centre, reach, size, score, step=40.):
        a = np.arange(-reach, reach+1, step)
        x, z = (q.ravel() for q in np.meshgrid(centre[0]*M+a, centre[1]*M+a, indexing='ij'))
        b = np.linspace(-.5, .5, 7)
        fx, fz = (q.ravel() for q in np.meshgrid(b*size[0], b*size[1], indexing='ij'))
        h = ground(x[:, None]+fx, z[:, None]+fz)
        ok = country_plan.dry(x[:, None]+fx*1.2, z[:, None]+fz*1.2, 30.).all(1)
        k = np.argmin(np.where(ok, score(x, z, h), 1e9))
        print('site', centre, '->', x[k].round(), z[k].round(), 'ground', h[k].min().round(1), h[k].max().round(1))
        return x[k]/M, z[k]/M
    span = lambda h: h.max(1)-h.min(1)
    mast = look((-641, 862), 1500, (60, 60), lambda x, z, h: -h.mean(1)+.02*abs(x+1512)+.5*span(h))
    station = look((-1742, 420), 2100, (560, 220), lambda x, z, h: 4*span(h)+h.mean(1)+.004*abs(z-R.river(x)))
    works = look((1010, 1840), 1300, (440, 160), lambda x, z, h: 4*span(h)+.03*(R.coast(z)-x))
    light = look((863, 1094), 700, (30, 30), lambda x, z, h: .25*(R.coast(z)-x)+span(h)-.10*x, 20.)

    # The railway crosses a side valley there: both ends on the shoulders, the ground far below the middle.
    x, z = (q.ravel() for q in np.meshgrid(np.arange(-3300, -420, 36.), np.arange(-2600, 3900, 36.), indexing='ij'))
    h = ground(x[:, None], z[:, None]+np.linspace(-180, 180, 25))
    ends = np.minimum(h[:, 0], h[:, -1])
    ok = country_plan.dry(x[:, None], z[:, None]+np.linspace(-200, 200, 9), 4.).all(1) & (abs(h[:, 0]-h[:, -1]) < 9)
    k = np.argmax(np.where(ok, np.minimum(ends-h[:, 8:17].min(1), 26)-.003*np.hypot(x+980, z-900), -1e9))
    print('viaduct', x[k], z[k], 'over', (min(h[k, 0], h[k, -1])-h[k].min()).round(1), 'm')
    return dict(mast=mast, station=station, works=works, light=light), (x[k]/M, z[k]/M)


def fit(old, new, plan=None):
    new.mkdir(parents=True, exist_ok=True)
    height, surf = wide_fields(old/'city.trc')
    d = R.load()
    ground = Ground(d)
    plan = plan or country_plan.lay_out(d)
    v, t, rim = surface(height, surf, ground, plan['wood'])
    print('ground', len(v), 'vertices', len(t), 'triangles')
    m = F.Model(v, t)
    where, viaduct = sites(ground)
    rng = np.random.default_rng(1997)
    stand = villages(m, plan, rng)
    places = country_places.make(m, plan, stand, where)  # JOY places
    F.crossings(m, viaduct)
    F.landmarks(m, plume=True, **where)
    F.shipping(m)
    F.inshore(m, surf)
    more, tris = m.arrays()
    # No tree through a roof, none on the works.
    keep = cKDTree(stand[:, :2]).query(plan['trees'][:, :2])[0] > 8.5
    for (x, z), r in zip(where.values(), (40, 330, 260, 24)):
        keep &= np.hypot(plan['trees'][:, 0]-x*M, plan['trees'][:, 1]-z*M) > r
    plan['trees'] = plan['trees'][keep]
    F.save(new/'far', np.concatenate([v, more]), np.vstack([t, tris+len(v)]), rim, places)
    country_pack.write(plan, new/'country.look')


def wide_fields(path):
    """The old quarter of the two maps, whether the file holds the hill's fields yet or not."""
    import addcar
    sec = addcar.load(str(path))[2]
    n = int(round((len(sec[b'HGHT'])/2)**.5))
    k = int(len(sec[b'SURF'])**.5)
    h = np.frombuffer(sec[b'HGHT'], '<i2').reshape(n, n)[:1025, :1025]/434.
    return h, np.frombuffer(sec[b'SURF'], 'u1').reshape(k, k)[:2048, :2048] & 7


if __name__ == '__main__':
    fit(Path(sys.argv[1]), Path(sys.argv[2]))
