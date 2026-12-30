"""Surface, support and sight checks used by faces.py. Metres, y up."""
import csv
import math

import numpy as np
from numba import njit

BLOCK = 1024/434
CELL = BLOCK/4


@njit(cache=True)
def grid(p, x, z, side):
    # Index every intersected cell, not just a triangle's centre.
    box = np.empty((len(p), 4), np.int32)
    n = 0
    for i in range(len(p)):
        for d in range(2):
            k = d*2
            a, b, c = p[i, 0, k], p[i, 1, k], p[i, 2, k]
            at = z if d else x
            box[i, d] = max(0, math.floor((min(a, b, c)-at)/CELL))
            box[i, d+2] = min(side-1, math.floor((max(a, b, c)-at)/CELL))
        n += max(0, box[i, 2]-box[i, 0]+1)*max(0, box[i, 3]-box[i, 1]+1)
    head = np.full((side, side), -1, np.int32)
    face = np.empty(n, np.int32)
    link = np.empty(n, np.int32)
    n = 0
    for i in range(len(p)):
        for a in range(box[i, 0], box[i, 2]+1):
            for b in range(box[i, 1], box[i, 3]+1):
                link[n] = head[a, b]
                face[n] = i
                head[a, b] = n
                n += 1
    return head, face, link


@njit(cache=True)
def hit(p, d, x, z):
    # Signed intersection along axis d. The game's y reflection reverses winding.
    j, k = (d+1)%3, (d+2)%3
    a, b = p[1, j]-p[0, j], p[1, k]-p[0, k]
    c, e = p[2, j]-p[0, j], p[2, k]-p[0, k]
    det = a*e-b*c
    if abs(det) < 1.e-11:
        return 0., 0.
    x -= p[0, j]
    z -= p[0, k]
    u, v = (x*e-z*c)/det, (a*z-b*x)/det
    if u < -1e-7 or v < -1e-7 or u+v > 1.0000001:
        return 0., 0.
    return p[0, d]+u*(p[1, d]-p[0, d])+v*(p[2, d]-p[0, d]), -det


@njit(cache=True)
def survey(p, meta, size, x, z, surf, height, feet, owners, ground, nt, stride):
    side = len(surf)
    head, face, link = grid(p, x, z, side)
    rows = [(0., 0., 0., 0., 0., 0., 0., 0.) for i in range(0)]
    rays = 0
    for i in range(side):
        for k in range(side):
            if surf[i, k] == 6:
                continue
            u, v = x+(i+.5)*CELL, z+(k+.5)*CELL
            top, base, best = -1e6, -1e6, 1e6
            cur = head[i, k]
            while cur >= 0:
                f = face[cur]
                cur = link[cur]
                if meta[f, 3] != 0:
                    continue
                y, ny = hit(p[f], 1, v, u)
                if ny > 0:
                    if meta[f, 0] >= ground and abs(y-height[i, k]) < best:
                        best, base = abs(y-height[i, k]), y
                    if ny > 1.2*size[f, 0]:
                        top = max(top, y)
            if base < -1e5:
                rows.append((0., u, v, height[i, k], -1., -1., CELL, CELL*CELL))
            if i%stride or k%stride:
                continue
            for roof in range(2):
                if (roof and top < base+1.) or (not roof and base < -1e5):
                    continue
                eye = (top if roof else base)+1.6
                if eye < -1e5:
                    continue
                for d in (0, 2):
                    for sign in (-1, 1):
                        rays += 1
                        nearest, chosen, normal = 12., -1, 0.
                        for step in range(22):
                            a, b = i+(step*sign if d == 0 else 0), k+(step*sign if d == 2 else 0)
                            if a < 0 or b < 0 or a >= side or b >= side or (step-.5)*CELL > nearest:
                                break
                            cur = head[a, b]
                            while cur >= 0:
                                f = face[cur]
                                cur = link[cur]
                                if meta[f, 3] != 0:
                                    continue
                                h, norm = hit(p[f], d, eye if d == 0 else u, v if d == 0 else eye)
                                length = sign*(h-(u if d == 0 else v))
                                if norm and .075 < length and (length < nearest or
                                                               (length < nearest+.00001 and norm*sign < 0)):
                                    nearest, chosen, normal = length, f, norm*sign
                        if chosen >= 0 and normal > 0:
                            rows.append((1.+roof, u, v, eye, float(meta[chosen, 0]), float(meta[chosen, 1]),
                                         nearest, float(size[chosen, 0])))
    for r in range(len(owners)):
        own = owners[r]
        u, y, v = feet[r, 0], feet[r, 1], feet[r, 2]
        a, b = math.floor((u-x)/CELL), math.floor((v-z)/CELL)
        if a < 0 or b < 0 or a >= side or b >= side:
            continue
        cur = head[a, b]
        best, other = 1e6, -1
        while cur >= 0:
            f = face[cur]
            cur = link[cur]
            if meta[f, 0] == own or meta[f, 3] != 0:
                continue
            level, ny = hit(p[f], 1, v, u)
            if ny > 0 and abs(y-level) < abs(best):
                best, other = y-level, meta[f, 0]
        if other < 0:
            rows.append((3., u, v, y, float(own), -1., 0., feet[r, 3]))
        elif abs(best) > .003:
            rows.append((4. if best > 0 else 5., u, v, y, float(own), float(other), best, feet[r, 3]))
        if surf[a, b] == 0 and abs(y-height[a, b]) < .35:
            rows.append((6., u, v, y, float(own), -1., y-height[a, b], feet[r, 3]))
        if other >= 0 and other < nt and best < -.003:
            rows.append((7., u, v, y, float(own), float(other), -best, feet[r, 3]))
    return rows, rays


@njit(cache=True)
def gaps(p, meta, size, x, z, ground, nt):
    # Search the full length of each structural edge at its midpoint and
    # endpoints. Match on geometry, including the middle of a longer edge.
    head, face, link = grid(p, x-CELL, z-CELL, 130)
    rows = [(0., 0., 0., 0., 0., 0., 0., 0.) for i in range(0)]
    for i in range(len(p)):
        if meta[i, 3] or meta[i, 0] < nt or size[i, 0] <= 0:
            continue
        for edge in range(3):
            end = (edge+1)%3
            length = math.sqrt(sum3(p[i, edge], p[i, end]))
            if length < .003:
                continue
            for pos in (.5, 0.):
                u = p[i, edge, 0]*(1-pos)+p[i, end, 0]*pos
                y = p[i, edge, 1]*(1-pos)+p[i, end, 1]*pos
                v = p[i, edge, 2]*(1-pos)+p[i, end, 2]*pos
                a, b = math.floor((u-x)/CELL), math.floor((v-z)/CELL)
                if a < 0 or a >= 128 or b < 0 or b >= 128:
                    continue
                best = 1e9
                for da in range(3):
                    if best <= 9.e-6:
                        break
                    for db in range(3):
                        if best <= 9.e-6:
                            break
                        cur = head[a+da, b+db]
                        while cur >= 0 and best > 9.e-6:
                            j = face[cur]
                            cur = link[cur]
                            if j == i or meta[j, 3]:
                                continue
                            for l in range(3):
                                e = (l+1)%3
                                h = sum3(p[j, l], p[j, e])
                                if h <= 1e-11:
                                    continue
                                dx, dy, dz = p[j, e, 0]-p[j, l, 0], p[j, e, 1]-p[j, l, 1], p[j, e, 2]-p[j, l, 2]
                                rx, ry, rz = u-p[j, l, 0], y-p[j, l, 1], v-p[j, l, 2]
                                t = (rx*dx+ry*dy+rz*dz)/h
                                if t < 0 or t > 1 or (pos == 0 and (t < .001 or t > .999)):
                                    continue
                                best = min(best, (rx-t*dx)**2+(ry-t*dy)**2+(rz-t*dz)**2)
                if best > .003**2 and (pos or best < .05**2):
                    rows.append((8. if pos else 9., u, v, y, float(meta[i, 0]), float(meta[i, 1]),
                                 length if pos else math.sqrt(best), float(size[i, 0])))
    return rows


@njit(cache=True)
def sum3(a, b):
    return (a[0]-b[0])**2+(a[1]-b[1])**2+(a[2]-b[2])**2

def feet_of(w):
    feet = np.full((w.nt, 4), np.nan)
    for mid in np.unique(w.meshid[:w.nt]):
        if mid < 0:
            continue
        ids = np.flatnonzero(w.meshid[:w.nt] == mid)
        p = w.points(mid).reshape(-1, 3)
        if not len(p):
            continue
        low = p[p[:, 1].argmin()]
        feet[ids, :3] = w.pos[ids]+w.basis[ids]@low
        lean = ids[np.abs(w.basis[ids, 1, 1]) < np.linalg.norm(w.basis[ids, :, 0], axis=1)-1e-9]
        for i in lean:
            feet[i, :3] = w.pos[i]+w.basis[i]@p[np.argmin(p@w.basis[i, 1])]
        feet[ids, 3] = np.prod((w.hi[ids]-w.lo[ids])[:, ::2], axis=1)
    return feet


def wall_checks(w, feet):
    from scipy.spatial import cKDTree
    rows = []
    wall = w.c['WALL']
    a, b = wall['a']/434, wall['b']/434
    lo, hi = wall['low']/434, wall['high']/434
    r = wall['half']/434
    index = cKDTree((a+b)*.5)
    radius = np.max(np.linalg.norm(b-a, axis=1)*.5+r)
    ids = np.flatnonzero(np.isfinite(feet[:, 0]))
    for i, near in zip(ids, index.query_ball_point(feet[ids, :3:2], radius)):
        if not near:
            continue
        x, y, z, area = feet[i]
        n = np.array(near)
        v = b[n]-a[n]
        off = [x, z]-a[n]
        t = np.clip((v*off).sum(1)/np.maximum((v*v).sum(1), 1e-12), 0., 1.)
        inside = r[n]-np.linalg.norm(off-t[:, None]*v, axis=1)
        depth = np.minimum(w.hi[i, 1], hi[n])-np.maximum(y, lo[n])
        for j in np.flatnonzero((inside > .003) & (depth > .003)):
            rows.append((10., x/BLOCK, z/BLOCK, y, float(i), float(n[j]), inside[j], area))
    return rows


KINDS = ('hole', 'back_ground', 'back_roof', 'unsupported', 'float', 'sink', 'road', 'inside_prop',
         'open_edge', 't_gap', 'wall')


def surfaces(w, args):
    out = args.report/f'surface{args.lod}'
    out.mkdir(exist_ok=True)
    feet = feet_of(w)
    if args.part[0] == 0:
        rows = wall_checks(w, feet)
        np.save(out/'wall.npy', np.asarray(rows).reshape(-1, 8))
        print('wall', len(rows), flush=True)
    ids = np.flatnonzero(np.isfinite(feet[:, 0]))
    np.save(out/'feet.npy', feet)
    tile_ids = np.clip(np.floor(feet[ids, :3:2]/(32*BLOCK)), 0, w.side-1).astype(int)@[w.side, 1]
    surf = w.c['SURF'].reshape(2048, 2048) & 7
    high = w.c['HGHT'].reshape(1025, 1025)/434.
    u = (np.arange(2048)+.5)/2
    a, b = u.astype(int), (u%1)[:, None]
    h = high[a]*(1-b)+high[a+1]*b
    h = h[:, a]*(1-b.T)+h[:, a+1]*b.T
    for tile in getattr(args, 'tiles', range(*args.part)):
        path = out/f'{tile:03}.npz'
        if path.exists() and not args.redo:
            continue
        cx, cz = divmod(tile, w.side)
        x, z = cx*32*BLOCK, cz*32*BLOCK
        sub = np.s_[cx*128:cx*128+128, cz*128:cz*128+128]
        _, _, (p, m, s) = w.tile(tile, CELL)
        owners = ids[tile_ids == tile]
        rows, rays = survey(p, m, s, x, z, surf[sub], h[sub], feet[owners], owners, w.ground, w.nt, args.stride)
        # Structural walls and ground, not every intentional cutout.
        pick = (m[:, 0] >= w.nt) & (m[:, 3] == 0)
        if args.lod != 2:
            pick &= (m[:, 0] >= w.ground) | (s[:, 0] >= .15)
        edge = gaps(p[pick], m[pick], s[pick], x, z, w.ground, w.nt)
        table = np.asarray(rows+edge).reshape(-1, 8)
        table[:, 1:3] /= BLOCK
        with path.with_suffix('.part').open('wb') as f:
            np.savez(f, rows=table, rays=rays, cells=(surf[sub] != 6).sum(), stride=args.stride)
        path.with_suffix('.part').replace(path)
        if tile%16 == 0:
            print('tile', tile, 'rays', rays, 'candidates', len(table), flush=True)


def inspect_surface(path, limit):
    folder = path.parent
    names = folder.parent/('lod'+folder.name[-1])/'places.csv'
    with names.open() as f:
        table = {int(r['owner']): r['name'] for r in csv.DictReader(f)}
    if path.suffix == '.npy':
        if path.stem != 'wall':
            raise ValueError('expected wall.npy or a tile archive')
        rows = np.load(path)
    else:
        with np.load(path) as f:
            rows = f['rows']
    print('type u v height_m owner neighbour_or_face measure_m area_m2')
    for i, kind in enumerate(KINDS):
        hits = rows[rows[:, 0] == i]
        for _, u, v, y, a, b, size, area in hits[np.argsort(-abs(hits[:, 6]))[:limit]]:
            other = table.get(int(b), '-') if 3 <= i <= 7 else int(b)
            print(kind, u, v, y, table.get(int(a), '-'), other, size, area)


def surface_counts(folder):
    counts = np.zeros(len(KINDS), int)
    rays = cells = 0
    paths = sorted(folder.glob('*.npz'))
    for path in paths:
        with np.load(path) as f:
            counts += np.bincount(f['rows'][:, 0].astype(int), minlength=len(counts))
            rays += int(f['rays'])
            cells += int(f['cells'])
    counts[-1] = len(np.load(folder/'wall.npy'))
    print(len(paths), 'tiles', rays, 'rays', cells, 'land cells', dict(zip(KINDS, counts.tolist())))

