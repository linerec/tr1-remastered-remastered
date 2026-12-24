"""What stays of the old level, seen from above: heights of its natural ground and the picture on it, four samples a block.

    python -B -I run.py survey DATA KEEP.npz
"""
import struct
import sys
from pathlib import Path

import numpy as np
from numba import njit

import layout
import trg
import trlev
from meshes import REC, Heap

BOX, SC = (-60, -20, 216, 300), 4
GROUND = (3041, 1103, 1188, 1189, 1190, 3032, 3037, 1106, 6101, 6100, 1207, 1208, 1209, 1210, 1211, 1212, 326, 1200, 1201, 1199, 6411, 6412, 6413)


@njit(cache=True)
def highest(p, tri, tex, x0, z0, sc, zb, lb):
    """The uppermost surface at each sample: its y and its picture."""
    w, h = zb.shape
    for q in range(len(tri)):
        a, b, c = p[tri[q, 0]], p[tri[q, 1]], p[tri[q, 2]]
        ax, az, bx, bz, cx, cz = (a[0]/1024-x0)*sc, (a[2]/1024-z0)*sc, (b[0]/1024-x0)*sc, (b[2]/1024-z0)*sc, (c[0]/1024-x0)*sc, (c[2]/1024-z0)*sc
        ar = (bx-ax)*(cz-az)-(cx-ax)*(bz-az)
        if abs(ar) < 1e-9:
            continue
        for i in range(max(0, int(np.ceil(min(ax, bx, cx)-1e-6))), min(w-1, int(np.floor(max(ax, bx, cx)+1e-6)))+1):
            for j in range(max(0, int(np.ceil(min(az, bz, cz)-1e-6))), min(h-1, int(np.floor(max(az, bz, cz)+1e-6)))+1):
                u, v = ((i-ax)*(cz-az)-(cx-ax)*(j-az))/ar, ((bx-ax)*(j-az)-(i-ax)*(bz-az))/ar
                if u < -1e-4 or v < -1e-4 or u+v > 1.0001:
                    continue
                y = a[1]+u*(b[1]-a[1])+v*(c[1]-a[1])
                if y < zb[i, j]:
                    zb[i, j], lb[i, j] = y, tex[q]


def survey(level, hd, rooms, box=BOX, sc=SC, only=GROUND):
    x0, z0, x1, z1 = box
    zb, lb = np.full(((x1-x0)*sc+1, (z1-z0)*sc+1), 1e9), np.zeros(((x1-x0)*sc+1, (z1-z0)*sc+1), np.int32)
    heap, ids = Heap(hd), np.array([0]+hd['ids']+[0]*8)
    for i in rooms:
        r = level.rooms[i]
        for rec in REC.iter_unpack(hd['rooms'][i]['r44']):
            if rec[0] or not rec[6]:
                continue
            t = heap.ix[rec[5]:rec[5]+rec[6]].reshape(-1, 3)
            tex = ids[heap.layer[t[:, 0]]]
            ok = np.isin(tex, only) if only else np.ones(len(t), bool)
            t, tex = t[ok], tex[ok]
            if len(t):
                u, inv = np.unique(t, return_inverse=True)
                highest(heap.pos[u].astype(float)+[r.x, 0, r.z], inv.reshape(-1, 3), tex.astype(np.int32), x0, z0, sc, zb, lb)
    return dict(y=zb, l=lb, x0=x0, z0=z0, sc=sc)


if __name__ == '__main__':
    data, out = Path(sys.argv[1]), sys.argv[2]
    level, hd = trlev.read_level(data/'GYM.PHD'), trg.read_trg(data/'GYM.TRG', False)
    np.savez_compressed(out, **survey(level, hd, [r for r in layout.KEEP if r < 253]))
