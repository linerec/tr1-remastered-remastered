"""Survey separate path sheets and validate terrain under their original footprint.
Run faces.py BANK REPORT --grounds [--plan ORIGINAL_REPORT/path-plan.npz].
The plan records all positive-area top triangles on the terrain packing grid.
"""
from collections import Counter
from pathlib import Path
import csv
import sys

import numpy as np
import shapely as sh

sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'laras_home/city'))
import addcar
from q_paths import Paths, THING, MESH, VERTEX, UNIT


def audit(args):
    h, _, sec = addcar.load(str(args.bank/'city.trc'))
    paths = Paths(h, sec)
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    vert = np.frombuffer(sec[b'VERT'], VERTEX)
    ix = np.frombuffer(sec[b'INDX'], '<u4')
    things = np.frombuffer(sec[b'THNG'], THING)

    def corners(mid, k=0):
        r = mesh[mid]
        a = r['first'][k]
        return vert[r['base']+ix[a:a+r['count'][k]].reshape(-1, 3)]

    birch = h[3]+paths.names.index('tree_c')
    rings = []
    for lod in range(2):
        v = corners(birch, lod).ravel()
        p = v['p'].astype(float)*mesh[birch]['scale']
        ring = p[(v['m'] == paths.mats.index('bark')) & (abs(p[:, 1]+26) < .3)]
        rings.append(len(np.unique(ring[:, ::2], axis=0)))
    trees = np.flatnonzero((things['mesh'] == birch) & (things['far'] > 0))
    with (args.report/'birch.csv').open('w', newline='') as file:
        out = csv.writer(file, lineterminator='\n')
        out.writerow(['id', 'u', 'v', 'height_m', 'near_sides', 'middle_sides', 'scale'])
        for i in trees:
            x, y, z = things[i]['p']
            out.writerow([i, x/1024, z/1024, y/434, *rings, things[i]['scale']/4096])
    print('tree_c', len(trees), 'collar sides', rings, flush=True)

    names = np.concatenate([np.repeat(n, len(m)) for n, _, m, p in paths.sources])
    tops = np.concatenate([p for _, _, _, p in paths.sources])
    mat = np.concatenate([m for _, _, m, _ in paths.sources])
    np.savez(args.report/'path-plan.npz', names=names, tops=tops, mat=mat)
    if args.plan:
        with np.load(args.plan) as original:
            plan = original['tops']
    else:
        plan = tops
    target = sh.polygons(np.rint(plan[:, :, ::2]))
    tree = sh.STRtree(target)
    track = Counter(paths.stats)
    rows = []
    def hits(g, b, i, j, labels, other, who):
        if not len(i):
            return
        poly = sh.intersection(g[i], b[j])
        area = sh.area(poly)/UNIT**2
        yes = area > 0
        center = sh.get_coordinates(sh.centroid(poly[yes]))/512.
        for (u, v), a, k, l in zip(center, area[yes], i[yes], j[yes]):
            kind = 'sheet/ground' if who == 'base' and paths.mats[other[l]] == 'grass' else who
            rows.append([kind, u, v, tops[k, :, 1].mean()/UNIT, names[k], paths.mats[labels[k]],
                         paths.mats[other[l]], a])
            track[kind] += 1
    actual = sh.polygons(np.rint(tops[:, :, ::2]))
    sheets = sh.STRtree(actual)
    i, j = sheets.query(actual, predicate='intersects')
    hits(actual, actual, i[i < j], j[i < j], mat, mat, 'crossing')
    areas = Counter()
    for tile in range(paths.side**2):
        x, z = divmod(tile, paths.side)
        orig = np.array([x, z])*16384
        if not len(tree.query(sh.box(*orig, *(orig+16384)))):
            continue
        v = corners(paths.first+tile)
        sel = (v['n'][:, :, 1].mean(1) > 90) & np.isin(v['m'][:, 0], paths.allowed+[paths.mats.index('granite')])
        v = v[sel]
        base = sh.polygons(v['p'][:, :, ::2].astype(float)+orig+8192)
        k, l = tree.query(base, predicate='intersects')
        k = np.unique(k)
        base, v = base[k], v[k]
        b = v['m'][:, 0]
        j, i = sheets.query(base, predicate='intersects')
        hits(actual, base, i, j, mat, b, 'base')
        # Check real terrain under the walks, including any overlap introduced
        # between adjoining inlaid pieces. Ignore exact shared lines.
        i, j = sh.STRtree(base).query(base, predicate='intersects')
        yes = i < j
        i, j = i[yes], j[yes]
        poly = sh.intersection(base[i], base[j])
        area = sh.area(poly)/UNIT**2
        good = area > 0
        for (u, t), a, k, l in zip(sh.get_coordinates(sh.centroid(poly[good]))/512., area[good], i[good], j[good]):
            y = (v['p'][k, :, 1].mean()+paths.middle)/UNIT
            rows.append(['terrain', u, t, y, f'ground{tile}', paths.mats[b[k]], paths.mats[b[l]], a])
            track['terrain'] += 1
        for m in np.unique(b):
            areas[paths.mats[m]] += sh.area(base[b == m]).sum()/UNIT**2
    with (args.report/'paths.csv').open('w', newline='') as f:
        out = csv.writer(f, lineterminator='\n')
        out.writerow(['kind', 'u', 'v', 'height_m', 'name', 'mat', 'against', 'projected_m2'])
        out.writerows(sorted(rows, key=lambda r: -r[-1]))
    print(dict(track))
    for kind in ('base', 'sheet/ground', 'crossing', 'terrain'):
        print(kind, 'projected intersections, m2', round(sum(r[-1] for r in rows if r[0] == kind), 5))
    print('terrain touching the plan, m2', {k: round(float(v), 2) for k, v in areas.items()})
