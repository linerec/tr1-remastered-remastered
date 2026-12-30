"""Relax the bark of retained trees inside each existing UV island.
Keep every shared corner together. Never join charts across a cut or a room.
"""
import numpy as np
from scipy.sparse import coo_matrix, eye
from scipy.sparse.csgraph import connected_components
from scipy.sparse.linalg import factorized
from meshes import REC, Heap
import trg


def relax(p, uv, q, rate=.32):
    # Local coordinates of each triangle in its own plane.
    a, b = (p[q[:, i]]-p[q[:, 0]] for i in (1, 2))
    length = np.linalg.norm(a, axis=1)
    area = np.linalg.norm(np.cross(a, b), axis=1)
    valid = area > 0
    q = q[valid]
    if not len(q):
        return uv
    x = length[valid]
    y = np.sum(a*b, axis=1)[valid]/x
    z = area[valid]/x
    def edges(x, y):
        return np.stack([x, y-x, -y], 1)
    dx = edges(x, y)
    du, dv = (edges(u[q[:, 1]]-u[q[:, 0]], u[q[:, 2]]-u[q[:, 0]]) for u in uv.T)
    dz = edges(x*0, z*np.sign(du[:, 0]*dv[:, 1]-dv[:, 0]*du[:, 1]))
    # Fit the closest rotation on each face, solve shared UVs on the edge graph.
    i, j = q.ravel(), np.roll(q, -1, axis=1).ravel()
    k = np.arange(len(i))
    matrix = coo_matrix((np.r_[np.ones(len(i)), -np.ones(len(i))], (np.r_[k, k], np.r_[j, i])),
                        shape=(len(i), len(p))).tocsr()
    lap = matrix.T@matrix
    n, group = connected_components(lap, directed=False)
    solve = factorized((lap+eye(len(p))*.002).tocsc())
    result = uv.copy()
    for _ in range(6):
        u, v = (result[j]-result[i]).reshape(-1, 3, 2).transpose(2, 0, 1)
        c, s = (u*dx+v*dz).sum(1), (v*dx-u*dz).sum(1)
        scale = rate/np.maximum(1e-10, np.hypot(c, s))
        c, s = (c*scale)[:, None], (s*scale)[:, None]
        target = np.stack([dx*c-dz*s, dx*s+dz*c], 2).reshape(-1, 2)
        result = solve(matrix.T@target+.002*uv)
    lo, hi = np.full((n, 2), np.inf), np.full((n, 2), -np.inf)
    np.minimum.at(lo, group, result)
    np.maximum.at(hi, group, result)
    scale = 253/np.maximum(253, (hi-lo).max(1))
    result *= scale[group, None]
    offset = np.maximum(1-lo*scale[:, None], np.minimum(0, 254-hi*scale[:, None]))
    return np.rint(result+offset[group])


def fit(hd):
    heap = Heap(hd)
    layer = hd['ids'].index(61)+1
    disk = heap.raw.view(trg._DISK)
    for room in hd['rooms'][:-1]:
        for rec in REC.iter_unpack(room['r44']):
            if rec[0] or not rec[6]:
                continue
            q = heap.ix[rec[5]:rec[5]+rec[6]].reshape(-1, 3)
            q = q[(heap.layer[q] == layer).all(1)]
            if not len(q):
                continue
            u, inv = np.unique(q.ravel(), return_inverse=True)
            uv = np.stack([disk[k][u, 3] for k in ('l', 'c')], 1).astype(float)
            new = relax(heap.pos[u].astype(float), uv, inv.reshape(-1, 3))
            disk['l'][u, 3], disk['c'][u, 3] = new.T
    hd['blob'] = hd['blob'][:8+4*heap.ni]+heap.raw.tobytes()


def finish(hd, rooms):
    """Fit single-material outdoor surfaces. Reject an island if any face
    folds, flattens, or goes from within tolerance to out of tolerance."""
    heap = Heap(hd)
    disk = heap.raw.view(trg._DISK)
    ids = np.array([0]+hd['ids']+[0]*4)
    rates = {25: .38, 592: .48, 1189: .85, 1202: .33, 1214: .38,
             1197: .25, 1210: .25, 3034: .24, 6101: .22, 1209: .24, 6102: .25}
    for r, room in enumerate(hd['rooms'][:-1]):
        if r < 77 or r in (97, 100, 104, 253):
            continue
        for rec in REC.iter_unpack(room['r44']):
            if rec[0] or not rec[6]:
                continue
            tri = heap.ix[rec[5]:rec[5]+rec[6]].reshape(-1, 3)
            tex = ids[heap.layer[tri[:, 0]]]
            if r == 106:
                # Two units of daylight where the stone ramp meets its portal.
                i = np.unique(tri[tex == 1209])
                x, y, z = heap.pos[i].astype(int).T
                edge = ((x+rooms[r].x >= 163*1024) & (x+rooms[r].x <= 164*1024)
                        & (z+rooms[r].z == 10*1024-2) & (y < -17000) & (y > -19000))
                heap.pos[i[edge], 2] += 2
                # One clipped endpoint also stopped three units short of the jamb.
                heap.pos[i[edge & (x+rooms[r].x == 163*1024+3)], 0] -= 3
            for material in sorted(set(np.unique(tex)).intersection(rates)):
                q = tri[tex == material]
                u, inv = np.unique(q.ravel(), return_inverse=True)
                q = inv.reshape(-1, 3)
                p = heap.pos[u].astype(float)
                uv = np.stack([disk[k][u, 3] for k in ('l', 'c')], 1).astype(float)
                a, b = (p[q[:, i]]-p[q[:, 0]] for i in (1, 2))
                area = np.linalg.norm(np.cross(a, b), axis=1)

                def metric(v):
                    (s, t), (m, n) = ((v[q[:, j]]-v[q[:, 0]]).T for j in (1, 2))
                    det = s*n-t*m
                    x, y = a.T*n-b.T*t, b.T*s-a.T*m
                    # Trace divided by determinant equals ratio + 1/ratio.
                    return det, (x*x+y*y).sum(0) > 2.9*area*abs(det)

                det, bad = metric(uv)
                if not bad.any():
                    continue
                graph = coo_matrix((np.ones(q.size), (q.ravel(), np.roll(q, 1, axis=1).ravel())),
                                   shape=(len(u), len(u)))
                n, labels = connected_components(graph, directed=False)
                group = labels[q[:, 0]]
                new = relax(p, uv, q, rates[material])
                if material == 592:
                    new = np.rint(42+new*(171/255))
                other, worse = metric(new)
                ok = np.zeros(n, bool)
                if material in (1189, 1214):
                    ok[:] = True
                else:
                    ok[group[bad & ~worse]] = True
                ok[group[((other*det <= 0) | (~bad & worse)) & (area > 0)]] = False
                take = ok[labels]
                disk['l'][u[take], 3], disk['c'][u[take], 3] = new[take].T
    hd['blob'] = hd['blob'][:8+4*heap.ni]+heap.raw.tobytes()
