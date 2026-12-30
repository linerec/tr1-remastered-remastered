"""run.py room_sweep DATA REPORT. Inspect the actual split geometry, including rotated copies."""
import csv
import sys
import time
from pathlib import Path

import numpy as np
from numba import njit, prange

import deep_split
import holds
import lotsof
import room_bake
import rooms
from fit_rooms import PLAT, span
from shapely import contains_xy
from shapely.geometry import Polygon


def tree(t):
    t = np.ascontiguousarray(t, 'f4')
    order, box, link = room_bake._build(t.min(1), t.max(1))
    p, a, b = t[order].transpose(1, 0, 2)
    return order, (p.copy(), (a-p).copy(), (b-p).copy(), box, link)


@njit(parallel=True, cache=True)
def cast(eyes, directions, order, p, a, b, box, link):
    rows = np.empty((len(eyes), len(directions)), np.int32)
    for i in prange(len(eyes)):
        for j in range(len(directions)):
            x, y, z = eyes[i]
            u, v, w = directions[j]
            t, hit, _, _ = room_bake._hit(x, y, z, u, v, w, 180., p, a, b, box, link, False)
            if hit < 0:
                rows[i, j] = 0
            else:
                m = a[hit]
                n = b[hit]
                dot = u*(m[1]*n[2]-m[2]*n[1])+v*(m[2]*n[0]-m[0]*n[2])+w*(m[0]*n[1]-m[1]*n[0])
                rows[i, j] = (order[hit]+1)*(-1 if dot > 0 else 1)
    return rows


def rotate(q):
    x, y, z, w = q
    r = np.array([[0., z, -y], [-z, 0., x], [y, -x, 0.]])
    return np.eye(3)+2*w*r+2*r@r


def surface(house, p, nav, town):
    # NAVG holds both storeys. Add the actual city platforms, including steps and sloping floors.
    nx, nz = int(p['nx']), int(p['nz'])
    start = int(p['nav'])
    pts = []
    w, d, high = float(p['w'])/2, float(p['d'])+.35, float(p['h'])
    for y in ([0, p['level'][0]] if p['level'][0] else [0]):
        z, x = np.nonzero(nav[start:start+nx*nz].reshape(nz, nx))
        pts.append(np.column_stack([.2*x+.1-w, np.full(len(x), y+1.55), .2*z+.1-d]))
        start += nx*nz
    c, s = house['along']
    o = house['o']
    def local(q):
        return (q-o)@np.array([[c, 0, s], [0, 1, 0], [s, 0, -c]])/434
    lo, hi = p['lo'], p['hi']
    left, right = min(-w, lo[0]), max(w, hi[0])
    back, front = min(-d, lo[2]), max(-.16, hi[2])
    def inside(q):
        return ((q[:, 0] >= left-.01) & (q[:, 0] <= right+.01) & (q[:, 2] >= back-.01) & (q[:, 2] < front)
                & (q[:, 1] > lo[1]-.2) & (q[:, 1] < high-.18))
    # Counters, furniture and other climbable solids have no NAVG cells.
    rings = town.get(b'RING', '<f4').reshape(-1, 2)
    solid = town.get(b'PRSM', lotsof.PRISM)
    solid = solid[(solid['count'] >= 3) & (solid['high'] > o[1]+8) & (solid['high'] < o[1]+434*(high-1.55))]
    near = np.max(abs(rings[solid['first']]-o[[0, 2]]), axis=1) < (max(w, d)+12)*434
    for r in solid[near]:
        poly = (rings[span(r['first'], r['count'])]-o[[0, 2]])@np.array([[c, s], [s, -c]])/434.
        a, b = np.maximum(poly.min(0), (left, back)), np.minimum(poly.max(0), (right, front))
        if (b-a < .04).any():
            continue
        nx, nz = np.ceil((b-a)/.2).astype(int)
        x, z = np.meshgrid(*[a[j]+(np.arange(n)+.5)*(b[j]-a[j])/n for j, n in enumerate((nx, nz))])
        ok = contains_xy(Polygon(poly), x, z)
        pts.append(np.column_stack([x[ok], np.full(ok.sum(), (r['high']-o[1])/434+1.55), z[ok]]))
    for key, dtype in ((b'PLAT', PLAT), (b'HOLD', holds.HOLD)):
        rows = town.get(key, dtype)
        near = np.max(abs(rows['a']-o), axis=1) < (max(w, d, high)+12)*434
        if key == b'HOLD':
            hung = []
        for row in rows[near]:
            a, b = local(row['a']), local(row['b'])
            if not inside(np.array([a, b, (a+b)/2])).any():
                continue
            n = int(np.ceil(np.linalg.norm(b-a)/.2))+1
            line = np.linspace(a, b, n)
            if key == b'HOLD':
                u, v = row['n']
                line += np.array([u*c+v*s, -1, u*s-v*c])*.25
                hung.extend(line[inside(line)])
            else:
                half = row['half']/434
                normal = np.cross(b-a, [0, 1, 0])
                normal /= max(1e-6, np.linalg.norm(normal))
                across = int(np.ceil(half*10))+1
                deck = (line[:, None]+normal*np.linspace(-half, half, across)[:, None]).reshape(-1, 3)
                pts.append(deck[inside(deck)]+[0, 1.55, 0])
    eyes = np.unique(np.round(np.concatenate(pts), 3), axis=0)
    return np.r_[eyes, np.array(hung).reshape(-1, 3)].astype('f4'), len(hung)


def scene(i, tables, heavy):
    p, drawings, models, copies = tables
    vert, index = heavy
    def ids(row):
        return (index[span(row['first'], row['count'])]+row['base']).reshape(-1, 3)
    groups = {int(r['what'])*10+int(r['leaf'])+1: ids(r) for r in drawings[drawings['room'] == i]}
    start, count = map(int, p['copies'])
    offset = {}
    for j in range(start, start+count):
        obj = copies[j]
        m = models[obj['model']]
        if m['name'].endswith(b'_shell'):
            groups[10] = ids(m)
            offset[10] = obj['p']
    direct = np.concatenate(list(groups.values())) if groups else np.empty((0, 3), 'i4')
    tri = [np.concatenate([vert['p'][q].astype('f4')*.001+offset.get(g, 0) for g, q in groups.items()]) if groups else np.empty((0, 3, 3), 'f4')]
    parts, bounds, labels = [], [], []
    for j in range(start, start+count):
        obj = copies[j]
        m = models[obj['model']]
        if m['name'].endswith(b'_shell'):
            continue
        idx = ids(m)
        if not len(idx):
            continue
        mesh = vert['p'][idx].astype('f4')*.001
        q = mesh@(rotate(obj['q'])*obj['scale']).astype('f4')+obj['p']
        tri.append(q)
        parts.append(j)
        labels.append(m['name'].decode())
        bounds.append((q.min((0, 1)), q.max((0, 1))))
    return groups, direct, np.concatenate(tri), parts, bounds, labels, np.cumsum([0]+list(map(len, tri)))


def uv_stretch(t, v):
    # A tiled finish should repeat at the same rate in both directions even across a diagonal cut.
    uv = v['uv'].astype('f4')
    u, w = uv[:, 1]-uv[:, 0], uv[:, 2]-uv[:, 0]
    a, b = t[:, 1]-t[:, 0], t[:, 2]-t[:, 0]
    det = abs(u[:, 0]*w[:, 1]-u[:, 1]*w[:, 0])
    area = np.linalg.norm(np.cross(a, b), axis=1)
    x = a*w[:, 1:]-b*u[:, 1:]
    y = a*w[:, :1]-b*u[:, :1]
    return (area > .006) & ((det < 1e-8) | ((x*x+y*y).sum(1) > 3.34*det*area))


def support(t, end, parts, bounds, labels):
    # At the feet, compare a copy against every other upward triangle in the same room.
    # Wall and ceiling fixtures are retained as candidates, never moved on height alone.
    n = np.cross(t[:, 1]-t[:, 0], t[:, 2]-t[:, 0])
    ok = (n[:, 1] > .0003) & (n[:, 1] > .90*np.linalg.norm(n, axis=1))
    surf = np.flatnonzero(ok)
    a, b, c = t[ok].transpose(1, 0, 2)
    mn, mx = t[ok].min(1), t[ok].max(1)
    out = []
    for j, (lo, hi) in enumerate(bounds):
        x, y, z = (lo+hi)/2
        y = lo[1]
        if hi[1]-y > 3 or max(hi-lo) > 4:
            continue
        hit = (mn[:, 0] <= x) & (mn[:, 2] <= z) & (mx[:, 0] >= x) & (mx[:, 2] >= z)
        hit &= ((surf < end[j+1]) | (surf >= end[j+2])) & (mx[:, 1] >= y-.40) & (mn[:, 1] <= y+.24)
        if not hit.any():
            continue
        o = a[hit]
        u, v = b[hit]-o, c[hit]-o
        dx, dz = x-o[:, 0], z-o[:, 2]
        det = u[:, 0]*v[:, 2]-v[:, 0]*u[:, 2]
        r, s = (dx*v[:, 2]-dz*v[:, 0])/det, (dz*u[:, 0]-dx*u[:, 2])/det
        delta = (o[:, 1]+r*u[:, 1]+s*v[:, 1]-y)[(r >= -.001) & (s >= -.001) & (r+s <= 1.001)]
        if len(delta):
            dy = delta[np.argmin(abs(delta))]
            if abs(dy) > .0305:
                out.append((labels[j], parts[j], *np.round([x, y, z, dy], 3), *np.round(hi-lo, 3)))
    return out


def audit(src, dst):
    start = time.perf_counter()
    dst.mkdir(exist_ok=True, parents=True)
    town = lotsof.Town(src/'city.trc')
    house = {r['name']: r for r in town.get(b'ROOM', rooms.ROW)}
    head, sec = deep_split.read(src/'rooms.trr')
    other, deep = deep_split.read(src/'deep.trr')
    plan, draw, model, copies = (
        np.frombuffer(sec['PLAN'][1], rooms.PLAN), np.frombuffer(sec['DRAW'][1], rooms.DRAW),
        np.frombuffer(sec['MODL'][1], rooms.MODEL), np.frombuffer(sec['COPY'][1], rooms.COPY))
    nav = np.frombuffer(sec['NAVG'][1], 'u1')
    directions = np.array([(np.sin(a), t, np.cos(a)) for t in (-.62, 0, .72) for a in np.arange(8)*np.pi/4]+[(0, 1, 0), (0, -1, 0)], 'f4')
    openings = []
    summary, parts, bad, air, doors = [], [], [], [], []
    for i, p in enumerate(plan):
        name = p['name'].decode()
        if name.startswith(('kc_', 'kt_')):
            continue
        h, data = (other, deep) if p['pad'] else (head, sec)
        v = np.frombuffer(data['VERT'][1], rooms.VERTEX)
        index = np.frombuffer(data['INDX'][1], '<u4')
        groups, direct, t, slots, bounds, names, ends = scene(i, (p, draw, model, copies), (v, index))
        eyes, nh = surface(house[p['name']], p, nav, town)
        if not len(t):
            print('no mesh', name)
            continue
        ids, bvh = tree(t)
        hits = cast(eyes, directions, ids, *bvh)
        del bvh
        # A rectangular collision deck can extend into the solid part of a house.
        # Keep the raw escape counts, but only classify faces from supported eyes.
        valid = (hits[:, -1] > 0) & (eyes[:, 2] < max(-.35, p['hi'][2]))
        if nh:
            valid[-nh:] = True
        seen = hits[valid]
        vis = np.bincount(abs(seen.ravel()), minlength=len(t)+1)[1:]
        back = np.bincount(-seen[seen < 0], minlength=len(t)+1)[1:]
        # Escape paths towards the street include legitimate doors and windows.
        ray = (seen == 0).sum(0)
        for j in (8, 10, 12, 14, 24):
            hole = eyes[valid & (hits[:, j] == 0)]
            if len(hole):
                for y in np.unique(hole[:, 1])[:10]:
                    q = hole[hole[:, 1] == y]
                    openings.append([name, j, len(q), *q.min(0), *q.max(0)])
        air.append([name, *ray])
        floor = support(t, ends, slots, bounds, names)
        parts.extend([(name, *q) for q in floor])
        n = len(direct)
        tri = t[:n]
        m = v['m'][direct[:, 0]]
        area = np.linalg.norm(np.cross(tri[:, 1]-tri[:, 0], tri[:, 2]-tri[:, 0]), axis=1)*.5
        raw = ((m & 0x3ff) == 0) & (area > .01)
        tile = (m & 0x300) == 0x200
        stretch = np.zeros(n, bool)
        stretch[tile] = uv_stretch(tri[tile], v[direct[tile]])
        lm = v['lm'][direct].astype(float)
        lit = (lm.max((1, 2)) < 65535) & (area > .008) & (vis[:n] > 0) & ((m & 0xc000) == 0)
        side = h[0]
        low = np.zeros(n, bool)
        # Decode the actual light at each exposed triangle's centroid for both lamp and day passes.
        if lit.any():
            x, y = np.clip((lm[lit].mean(1)*side/65534).astype(int), 0, side-1).T
            val = np.zeros(len(x))
            for j in range(2):
                at = (int(p['light'])*2+j)*side*side
                val += deep_split.seen(data['LGHT'][1][at:at+side*side])[y, x].mean(1)
            low[lit] = val < .002
        # A reverse can be another face within a millimetre. Count that pair only once, as a finished sheet.
        reverse = (back[:n] > 0) & (area > .003) & ((m & 1023) != 4)
        key = np.sort(v['p'][direct], axis=1).reshape(-1, 9).copy().view('V18').reshape(-1)
        _, inv, counts = np.unique(key, return_inverse=True, return_counts=True)
        reverse &= counts[inv.ravel()] == 1
        for kind, mask in [('raw', raw), ('back', reverse), ('uv', stretch), ('black', low)]:
            for j in np.flatnonzero(mask):
                bad.append((name, kind, int(vis[j]), int(back[j]), round(float(area[j]), 4), int(m[j]), *np.round(tri[j].mean(0), 3),
                            *np.round(np.ptp(tri[j], axis=0), 3), *direct[j]))
        # Frames are static jambs and lintels within a handspan of the closed moving leaf.
        for g, leaf in groups.items():
            if not 30 <= g < 40 or not len(leaf) or min(groups) >= 20:
                continue
            q = v['p'][leaf].astype(float)*.001
            lo, hi = q.min((0, 1)), q.max((0, 1))
            shell = t[:n][np.concatenate([np.full(len(a), b < 20) for b, a in groups.items()])].reshape(-1, 3)
            a = 0 if hi[0]-lo[0] > hi[2]-lo[2] else 2
            edge = (np.abs(shell[:, 2-a]-lo[2-a]) < .27) & (abs(shell[:, 1]-hi[1]) < .19)
            doors.append([name, g, *np.round(lo, 3), *np.round(hi, 3), *[int((edge & (abs(shell[:, a]-x) < .18)).sum()) for x in (lo[a], hi[a])]])
        summary.append((name, len(eyes)-nh, nh, len(t), len(slots), raw.sum(), reverse.sum(), stretch.sum(), low.sum(),
                        (hits[:, -2] == 0).sum(), (hits[:, -1] == 0).sum(), ray.sum(), sum(q[5] < 0 for q in floor), sum(q[5] > 0 for q in floor)))
        print(*summary[-1], flush=True)
    for file, header, rows in [('rooms', 'room eyes hang triangles copies raw back uv black zenith nadir misses high low', summary),
                               ('supports', 'room model copy x bottom z correction width height depth', parts),
                               ('faces', 'room kind rays back area m x y z width height depth a b c', bad),
                               ('gaps', 'room direction count x y z x1 y1 z1', openings),
                               ('open', 'room '+' '.join(str(i) for i in range(len(directions))), air),
                               ('doors', 'room leaf x y z x1 y1 z1 left right', doors)]:
        with (dst/(file+'.csv')).open('w', newline='', encoding='utf8') as f:
            writer = csv.writer(f)
            writer.writerow(header.split())
            writer.writerows(rows)
    print(len(summary), 'rooms, seconds', round(time.perf_counter()-start, 1))


if __name__ == '__main__':
    audit(*map(Path, sys.argv[1:]))
