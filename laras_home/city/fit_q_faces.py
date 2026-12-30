"""run.py fit_q_faces OLD NEW. Keep mesh and placement numbers unchanged.

A repeated draw is redundant only when every attribute and the winding agree.
Give unwrapped safety mesh a continuous, repeating weave. A whole number of
tiles may be subtracted per triangle because the colour array wraps.
"""
from collections import Counter
from pathlib import Path
import sys

import numpy as np

import addcar
import trees
from q_paths import Paths, recover
from pack import MESH, VERTEX


def unique_faces(v):
    """Indices to retain. Rotate to the least corner without reversing."""
    corner = np.ascontiguousarray(v).view('<u8').reshape(-1, 3, 2)
    # Positions occupy the first six bytes. Ties only on collapsed edges.
    rows = np.arange(len(v))[:, None]
    rot = (corner[:, :, 0].argmin(1)[:, None]+np.arange(3)) % 3
    key = np.ascontiguousarray(corner[rows, rot]).reshape(-1, 6).view('V48').ravel()
    return np.sort(np.unique(key, return_index=True)[1])


def weave(v, step):
    p = v['p'].astype(float)*(step/434.)
    a, b = p[:, 1]-p[:, 0], p[:, 2]-p[:, 0]
    normal = np.cross(a, b)
    # Project each run along the fence. Opposite windings see the same wires.
    normal /= np.maximum(1e-12, np.linalg.norm(normal, axis=1)[:, None])
    normal *= np.where(normal[np.arange(len(p)), np.argmax(abs(normal), axis=1)] < 0, -1., 1.)[:, None]
    along = np.cross([0., 1., 0.], normal)
    along[np.abs(normal[:, 1]) > .99999] = [1., 0., 0.]
    along /= np.linalg.norm(along, axis=1)[:, None]
    across = np.cross(normal, along)
    uv = np.stack([np.einsum('ijk,ik->ij', p, d) for d in (along, across)], axis=2)
    # Long coal conveyors are 37 m between end posts. A 2.75 m repeat
    # fits in the signed sixteen-tile field including the climb.
    uv *= 1/2.75
    uv -= np.rint((uv.max(1)+uv.min(1))*.5)[:, None, :]
    if np.any(abs(uv) > 7.999):
        raise ValueError('net needs intermediate posts for its UV range')
    v['uv'] = np.rint((.5+uv/16)*65535)
    return v


def fix(corners, scale, net, stats):
    keep = unique_faces(corners)
    stats['identical faces removed'] += len(corners)-len(keep)
    v = corners[keep]
    if len(v):
        uv = v['uv'].astype(np.int64)
        a, b = uv[:, 1]-uv[:, 0], uv[:, 2]-uv[:, 0]
        bad = (v['m'] == net).all(1) & (a[:, 0]*b[:, 1] == a[:, 1]*b[:, 0])
        if bad.any():
            v[bad] = weave(v[bad], scale)
            stats['net faces mapped'] += int(bad.sum())
    return v


def rim_lines(path, width):
    """The first ring in fit_far.save, in city units, including wet crossings."""
    import struct
    with path.open('rb') as file:
        magic, nv, ni, tiles, rim = struct.unpack('<8s4I', file.read(24))
        if magic != b'KMSFAR01' or rim > nv:
            raise ValueError('missing far-land rim')
        file.seek(24+28*tiles)
        p = np.fromfile(file, '3f4,V8', rim)['f0'].astype(float)*434
    lines = {}
    for axis, limit in ((0, 0), (0, width), (2, width)):
        q = p[np.abs(p[:, axis]-limit) < 1.][:, [2-axis, 1]]
        q[:, 0] = np.rint(q[:, 0])
        lines[axis, limit] = q[q[:, 0].argsort()].T
    return lines


def join_rim(v, origin, lines, materials, stats):
    """Close the vertical reveal where depressed carriageways meet far turf.
    Only vertical faces, only on the three borders shared with the far file.
    Home has its own southern join. Do not bridge water or cover the road.
    """
    if not len(v):
        return v
    extra = []
    p = v['p'].astype(int)*2+origin
    for (axis, limit), (knots, land) in lines.items():
        if abs(origin[axis]-limit) > 32*1024:
            continue
        on = p[:, :, axis] == limit
        at = (on.sum(1) == 2) & np.isin(v['m'][:, 0], materials) & (v['n'][:, :, 1].mean(1) > 90)
        edges = p[at][on[at]].reshape(-1, 2, 3)[:, :, [2-axis, 1]]
        if not len(edges):
            continue
        flip = edges[:, 0, 0] > edges[:, 1, 0]
        edges[flip] = edges[flip, ::-1]
        edges = edges[edges[:, 1, 0] > edges[:, 0, 0]]
        if not len(edges):
            continue
        start, stop = edges[:, 0, 0].min(), edges[:, 1, 0].max()
        breaks = np.unique(np.r_[edges[:, :, 0].ravel(), knots[(knots > start) & (knots < stop)]])
        for a, b in zip(breaks, breaks[1:]):
            cover = edges[(edges[:, 0, 0] <= a) & (edges[:, 1, 0] >= b)]
            if not len(cover):
                continue
            top = np.interp([a, b], knots, land)
            below = np.array([np.interp([a, b], e[:, 0], e[:, 1]) for e in cover])
            below = below[(abs(below-top) < 160).all(1)]
            if not len(below):
                continue
            road = below.max(0)
            if (top-road).max() < 1.3 or (top-road).min() < -1.3:
                continue
            # Extend by at most one packing step into the two existing surfaces.
            low, high = np.floor(road/2)*2, np.ceil(top/2)*2
            q = np.zeros((4, 3), int)
            q[:, axis] = limit
            q[:, 2-axis] = a, b, b, a
            q[:, 1] = low[0], low[1], high[1], high[0]
            norm = 1 if limit == 0 else -1
            face = np.zeros(4, VERTEX)
            face['p'] = (q-origin)//2
            face['m'] = materials[-1]
            face['n'][:, axis] = norm*127
            face['ao'] = [176, 176, 233, 233]
            face['uv'] = [65535, 0]
            for ids in ([0, 1, 2], [0, 2, 3]):
                r = q[ids]
                cross = np.cross(r[1]-r[0], r[2]-r[0])[axis]
                if cross:
                    extra.append(face[ids if cross*norm < 0 else ids[::-1]])
            stats['border length in units'] += int(b-a)
    if not extra:
        return v
    stats['border triangles'] += len(extra)
    return np.concatenate([v, np.array(extra)])


def close_returns(v, origin, lines, materials, stats):
    """Close the last stretch of a kerb between its bevel and the map limit.

    Both road and pavement must share an edge in plan, with a step at each
    end. Stop where the first existing vertical riser begins. Work in the
    packing grid so new endpoints agree with both surfaces after rounding.
    """
    p = v['p'].astype(int)*2+origin
    mat = v['m'][:, 0]
    ny = v['n'][:, :, 1].mean(1)
    road = (ny > 90) & np.isin(mat, materials[:2])
    walk = (ny > 90) & np.isin(mat, materials[2:-1])
    riser = (abs(ny) < 50) & (mat == materials[-1])
    kerbs = p[riser].reshape(-1, 3)
    normals = v['n'][riser].reshape(-1, 3)[:, ::2]
    if not len(kerbs):
        return v
    result = []
    for axis, end in lines:
        if abs(origin[axis]-end) > 32*1024:
            continue
        on = p[:, :, axis] == end
        common = {}
        for i in np.flatnonzero((road | walk) & on.any(1)):
            for j in np.flatnonzero(on[i]):
                for k in ((j+1)%3, (j+2)%3):
                    if not on[i, k]:
                        key = tuple(p[i, [j, k]][:, ::2].ravel())
                        common.setdefault(key, {})[bool(road[i])] = (i, j, k)
        for both in common.values():
            if len(both) < 2:
                continue
            i, j, k = both[True]
            a, b = p[i, [j, k]]
            r, s, t = both[False]
            high = p[r, [s, t], 1]
            step = high-[a[1], b[1]]
            if step.min() < 8 or step.max() > 112:
                continue
            d = (b-a)[::2]
            length = np.linalg.norm(d)
            if length < 4:
                continue
            along = d/length
            norm = np.array([along[1], -along[0]])
            if norm@(p[i, 3-j-k]-a)[::2] < 0:
                norm = -norm
            delta = kerbs-a
            at = delta[:, ::2]@along
            valid = (abs(delta[:, ::2]@norm) <= 3) & (at >= -2) & (at <= length+2)
            valid &= abs(normals@norm) > 100
            valid &= abs(delta[:, 1]-at/length*(b[1]-a[1])) < 112
            if not valid.any():
                continue
            stop = at[valid].min()
            if stop <= 3 or stop > 480:
                continue
            f = min(1., stop/length)
            tips = np.array([a, a+f*(b-a)])
            tips[1, ::2] = kerbs[valid][at[valid].argmin(), ::2]
            q = np.tile(tips, (2, 1))
            q[2:, 1] += [step[0], step[0]+f*(step[1]-step[0])]
            wall = np.zeros(4, VERTEX)
            wall['p'] = np.rint((q-origin)*.5)
            wall['m'], wall['ao'] = materials[-1], [173, 173, 228, 228]
            wall['n'][:, ::2] = np.rint(norm*127)
            wall['uv'] = [65535, 0]
            for take in [[0, 1, 3], [0, 3, 2]]:
                x, y, z = q[take]
                flip = np.cross(y-x, z-x)[::2]@norm > 0
                result.append(wall[take[::-1] if flip else take])
            stats['kerb returns'] += 1
            print('kerb return', a[0]/1024, a[2]/1024, 'm', round(stop/434, 3))
    return np.concatenate([v, np.asarray(result)]) if result else v


def fit(old, new):
    old, new = Path(old), Path(new)
    if old.resolve() == new.resolve():
        raise ValueError('use a separate output directory')
    new.mkdir(parents=True, exist_ok=True)
    head, order, sec = addcar.load(str(old/'city.trc'))
    meshes = np.frombuffer(sec[b'MESH'], MESH).copy()
    indices = np.frombuffer(sec[b'INDX'], '<u4')
    vertices = np.frombuffer(sec[b'VERT'], VERTEX)
    paths = Paths(head, sec)
    birch = head[3]+paths.names.index('tree_c')
    net = sec[b'MATS'].split(b'\0').index(b'net')
    vs, ix, nv, ni = [], [], 0, 0
    stats = Counter()
    lines = rim_lines(old/'far', head[1]*1024)
    mats = sec[b'MATS'].split(b'\0')
    ground = [mats.index(k) for k in (b'asphalt', b'asphalt_old', b'setts', b'paving',
                                      b'grass', b'cobbles', b'gravel', b'yorkstone', b'kerb')]
    side = head[1]//head[2]
    for mid, row in enumerate(meshes):
        spans, levels, base = {}, [], int(row['base'])
        row['base'] = nv
        for k in range(3):
            first, count = int(row['first'][k]), int(row['count'][k])
            if (first, count) not in spans:
                t = indices[first:first+count].reshape(-1, 3)
                corners = vertices[base+t]
                if mid == birch:
                    v, t, _ = trees.tree('tree_c')(k == 0).finish(float(row['scale']))
                    corners = v[t.reshape(-1, 3)]
                    radius = np.linalg.norm(v['p']*float(row['scale'])-row['c'], axis=1).max()
                    row['r'] = max(radius, row['r'])
                original = corners
                splits = paths.stats['terrain triangles split']
                corners = paths.cut(mid, corners)
                if mid >= head[4]:
                    cx, cz = divmod(mid-head[4], side)
                    if cx in (0, side-1) or cz == side-1:
                        origin = np.array([(cx+.5)*head[2]*1024, head[5], (cz+.5)*head[2]*1024], int)
                        corners = close_returns(corners, origin, lines, ground, stats)
                        corners = join_rim(corners, origin, lines, ground, stats)
                span = fix(corners, float(row['scale']), net, stats)
                if paths.stats['terrain triangles split'] != splits:
                    added = recover(original, span, paths.mats)
                    if added:
                        print('recovered', mid-head[4], len(added), flush=True)
                        stats['recovered wedges'] += len(added)
                        span = np.concatenate([span, np.asarray(added)])
                spans[first, count] = ni, span.size
                levels.append(span.ravel())
                ni += span.size
            row['first'][k], row['count'][k] = spans[first, count]
        # Weld byte-identical corners of live triangles only. Keep each
        # mesh's original triangle order, including its shared LOD spans.
        data = np.concatenate(levels).view('V16')
        used, inv = np.unique(data, return_inverse=True)
        vs.append(used.view(VERTEX))
        ix.append(inv.ravel().astype('<u4'))
        nv += len(used)
    print(dict(paths.stats), 'area in square metres by source')
    for name, counts in paths.by_name.items():
        print(name, *counts, round(paths.coverage[name], 2))
    print(dict(stats), 'vertices', len(vertices), '->', nv, 'indices', len(indices), '->', ni)
    sec.update({b'MESH': meshes.tobytes(), b'VERT': np.concatenate(vs).tobytes(),
                b'INDX': np.concatenate(ix).tobytes()})
    addcar.save(str(new/'city.tmp'), head, order, sec)
    (new/'city.tmp').replace(new/'city.trc')


if __name__ == '__main__':
    fit(*sys.argv[1:3])

