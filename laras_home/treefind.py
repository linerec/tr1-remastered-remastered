"""Find tree instances in an HD room: cluster foliage (type 7) triangles by xz proximity, attach type-0 bark
triangles (layer given) under each canopy. Prints per tree: centre, base y, top y, canopy radius, tri counts.
Args: room [bark_layer]."""
import sys, os, struct
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trg import read_trg
from trlev import read_level

here = os.path.dirname(os.path.abspath(__file__))
VDT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])


def load(where='build'):
    T = read_trg(os.path.join(here, where, 'GYM.TRG'), False)
    L = read_level(os.path.join(here, where, 'GYM.PHD'))
    b = T['blob']; ni, nv = struct.unpack_from('<II', b, 0)
    idx = np.frombuffer(b, '<u4', ni, 8); V = np.frombuffer(b, VDT, nv, 8 + ni * 4)
    return T, L, idx, V


def room_tris(T, idx, ri):
    out = []
    tr = T['rooms'][ri]
    for k in range(tr['n44']):
        rec = struct.unpack_from('<iffffiiiiii', tr['r44'], k * 44)
        q = idx[rec[5]:rec[5] + rec[6] + rec[8] + rec[10]].reshape(-1, 3)
        out.append((rec, q))
    return out


def clusters(cent, thr):
    """single-linkage clusters of 2D points with a grid hash"""
    n = len(cent); parent = np.arange(n)

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]; a = parent[a]
        return a
    cell = {}
    for i, (x, z) in enumerate(cent):
        cell.setdefault((int(x // thr), int(z // thr)), []).append(i)
    for (cx, cz), lst in cell.items():
        cand = []
        for dx in (-1, 0, 1):
            for dz in (-1, 0, 1):
                cand += cell.get((cx + dx, cz + dz), [])
        cand = np.array(cand)
        for i in lst:
            d = np.hypot(cent[cand, 0] - cent[i, 0], cent[cand, 1] - cent[i, 1])
            for j in cand[d < thr]:
                a, b = find(i), find(j)
                if a != b:
                    parent[a] = b
    return np.array([find(i) for i in range(n)])


if __name__ == '__main__':
    ri = int(sys.argv[1]); bark = int(sys.argv[2]) if len(sys.argv) > 2 else 60
    T, L, idx, V = load()
    rm = L.rooms[ri]
    fol = []; brk = []
    for rec, q in room_tris(T, idx, ri):
        lay = V['n'][q[:, 0], 3]
        if rec[0] == 7:
            fol.append(q)
        if rec[0] == 0:
            brk.append(q[lay == bark])
    fol = np.concatenate(fol); brk = np.concatenate(brk) if brk else np.zeros((0, 3), np.uint32)
    P = V['p'][fol][:, :, :3].astype(float).mean(1)
    lab = clusters(P[:, [0, 2]], float(os.environ.get("THR", 260)))
    Pb = V['p'][brk][:, :, :3].astype(float).mean(1) if len(brk) else np.zeros((0, 3))
    print('room', ri, 'foliage tris', len(fol), 'bark tris', len(brk), 'clusters', len(np.unique(lab)))
    for c in np.unique(lab):
        m = lab == c
        if m.sum() < 30:
            continue
        pts = V['p'][fol[m]][:, :, :3].astype(float).reshape(-1, 3)
        cx, cz = pts[:, 0].mean(), pts[:, 2].mean()
        r = np.percentile(np.hypot(pts[:, 0] - cx, pts[:, 2] - cz), 95)
        nb = ((np.hypot(Pb[:, 0] - cx, Pb[:, 2] - cz) < r) if len(Pb) else np.zeros(0, bool))
        bp = V['p'][brk[nb]][:, :, :3].astype(float).reshape(-1, 3) if nb.sum() else None
        print('  tree at x %6d z %6d  canopy r %4d  y %5d..%5d  foliage %5d tris  bark %4d tris  base y %s' % (
            cx + rm.x, cz + rm.z, r, pts[:, 1].min(), pts[:, 1].max(), m.sum(), nb.sum(),
            int(bp[:, 1].max()) if bp is not None else '-'))
