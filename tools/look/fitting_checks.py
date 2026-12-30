import csv
import numpy as np

BLOCK = 1024/434


def fittings(w, report):
    """Distance of fittings to facade planes, and intersections of fitted envelopes.
    The core of a vertical pipe is estimated from its longest vertical faces.
    A positive back gap also catches a missing bracket. This is a shortlist:
    a facade may itself have a reveal, or a bracket may be a separate mesh.
    """
    from scipy.spatial import cKDTree
    fr = w.c['FACD']
    base = fr['o']/434.
    along = fr['along'].astype(float)
    span = fr['cell']*np.column_stack([fr['cols'], fr['rows']])/434.
    reach = span[:, 0].max()*.5+4.
    index = cKDTree(base[:, ::2]+along*span[:, :1]*.5)
    tokens = ('grip_', 'downpipe', 'canopy', 'ladder', 'porch', 'awning', 'balcony',
              'trellis', 'gutter', 'hook', 'vent_pipe', 'bracket', '_arch_')
    ids = [i for i in np.flatnonzero(w.count[:w.nt]) if any(t in w.names[w.meshid[i]] for t in tokens)]
    cache = {}
    entries = []
    for i in ids:
        k = w.meshid[i]
        name = w.names[k]
        if k not in cache:
            cache[k] = w.points(k, 0)
        p = cache[k]@w.basis[i].T+w.pos[i]
        x, y, z = w.pos[i]
        mid = np.array([x, z])
        lo, hi = p.min((0, 1)), p.max((0, 1))
        def row(kind, other, gap):
            entries.append([kind, name, i, other, x/BLOCK, z/BLOCK, y, gap,
                            max(hi[0]-lo[0], hi[2]-lo[2])*(hi[1]-lo[1])])
        cand = np.asarray(index.query_ball_point(mid, reach), int)
        q = mid-base[cand, ::2]
        t = np.minimum(np.maximum((q*along[cand]).sum(1), 0.), span[cand, 0])
        d = np.linalg.norm(q-along[cand]*t[:, None], axis=1)
        d[(base[cand, 1] > hi[1]) | (base[cand, 1]+span[cand, 1] < lo[1])] = np.inf
        if not len(d) or d.min() > 4:
            row('no_front', -1, 4.)
            continue
        j = cand[d.argmin()]
        nx, nz = along[j]
        normal = np.array([nz, 0., -nx])
        dist = (p-base[j])@normal
        if np.median(dist) < 0:
            dist *= -1
        if dist.min() > .003:
            row('off_front', j, dist.min())
        if 'downpipe' in name or 'grip_drain' in name:
            stem = np.ptp(p[:, :, 1], axis=1) > .4
            if stem.any():
                depth = dist[stem].min()
                if depth < .03 or depth > .06:
                    row('pipe_clearance', j, depth)
    ids = np.asarray(ids, int)
    center = (w.lo[ids]+w.hi[ids])*.5
    r = np.linalg.norm(w.hi[ids]-center, axis=1)
    if len(r):
        a, b = cKDTree(center).query_pairs(2*r.max(), output_type='ndarray').T
        i, j = ids[a], ids[b]
        overlap = np.minimum(w.hi[i], w.hi[j])-np.maximum(w.lo[i], w.lo[j])
        for h in np.flatnonzero((overlap > .003).all(1)):
            x, y, z = center[a[h]]
            entries.append(['envelopes', w.names[w.meshid[i[h]]], i[h], j[h], x/BLOCK, z/BLOCK, y,
                            overlap[h].min(), np.sort(overlap[h])[1:].prod()])
    with (report/'fittings.csv').open('w', newline='') as f:
        writer = csv.writer(f, lineterminator='\n')
        writer.writerow(['type', 'name', 'owner', 'other', 'u', 'v', 'height_m', 'distance_m', 'area_m2'])
        writer.writerows(entries)
    from collections import Counter
    print(len(ids), 'fittings', dict(Counter(r[0] for r in entries)))
