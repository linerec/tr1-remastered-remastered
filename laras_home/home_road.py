"""Compile route_manor additions to source-triangle runs, displacements,
texture assignments and polygon cuts. TRR's own hand-built road surfaces
supply only coordinates, UVs and material IDs. Normals, lighting inherited
from the source, index remapping and vertex sorting are replayed in C++.
"""
import struct

import numpy as np

from trg import read_trg
from trlev import read_level


I, J = 17260875, 19077375
V, W = 5160608, 5691662
# New road polygons. The first 72 and 21 gateway pieces before the new
# surfaces in rooms 82 and 123 are clipped existing faces (not additions).
ADDITIONS = {17273790: 162, 17738802: 1458, 18091374: 2436, 18484785: 166, 19076223: 384}
CUTS = {18091158:(72, 82, 3030000, 3210000), 18484722:(21, 123, 16440000, 16560000)}


def check(ok, reason):
    if not ok:
        raise ValueError('road: '+str(reason))


def tri_keys(v, ids):
    """Find candidate faces by UV, lighting, weight and relative X/Z.
    Y, normals and painted layers may change. edits() verifies the actual
    records and restricts the allowed changes before emitting anything.
    """
    u = v.view('<u4').reshape(-1, 5)
    tags = (u[:,3].astype(np.uint64)<<32) | u[:,4]
    tags ^= (u[:,1].astype(np.uint64)>>16)*np.uint64(373991358173)
    xz = ((u[:,0].astype(np.uint64)&65535)<<16) | (u[:,1]&65535)
    out = np.empty(len(ids)//3, np.uint64)
    for i in range(0, len(ids), 300000):
        j = ids[i:i+300000].reshape(-1, 3)
        t, dx = tags[j], xz[j]
        key = t[:,0]*8329177291751 + t[:,1]*922837029 + t[:,2]
        key ^= (dx[:,1]-dx[:,0])*62738927327 + (dx[:,2]-dx[:,0])*3623227
        out[i//3:i//3+len(j)] = key
    return out


def find_maps(k):
    """Prefer neighbouring faces in a range when more than one copy exists."""
    a, b = k[:I//3], k[I//3:]
    order = np.argsort(a)
    sorted_a = a[order]
    lo = np.searchsorted(sorted_a, b)
    hi = np.searchsorted(sorted_a, b, 'right')
    m = np.full(len(b), -1, dtype=np.int64)
    one = hi-lo == 1
    m[one] = order[lo[one]]
    for step in (1, -1):
        for i in (range(1, len(m)) if step == 1 else range(len(m)-2, -1, -1)):
            if m[i] < 0 and m[i-step] >= 0:
                p = m[i-step]+step
                if 0 <= p < len(a) and b[i] == a[p]:
                    m[i] = p
    for i in np.flatnonzero((m < 0) & (hi > lo)):
        p = m[i-1]+1
        m[i] = p if p < len(a) and b[i] == a[p] else order[lo[i]:hi[i]].max()
    return m


def clip_source(v, idx, room, slot, wanted, lo, hi):
    """Recover donor ID, boundary, side and winding of each cut triangle."""
    import route_manor as rm
    from trg import _DISK
    mesh = v.view(_DISK)
    block = idx[lo:hi].reshape(-1, 3)
    src = mesh[block]
    x = src['p'][:,:,0].astype('i4') + room.x
    z = src['p'][:,:,2].astype('i4') + room.z
    if slot == 82:
        west, east, low, high = 87*1024+460, 91*1024+564, 76*1024+16, 82*1024+200
    else:
        west, east, low, high = 88*1024, 91*1024, 76*1024, 80*1024+80
    sel = ((x.min(axis=1) < east-2) & (x.max(axis=1) > west+2) &
           (z.min(axis=1) < high) & (z.max(axis=1) > low) & np.isin(src['n'][:,0,3], [41,42]))
    res = {}
    for j in np.flatnonzero(sel):
        tri = src[j]
        pts = tri['p'][:,:3].tolist()
        uv = list(zip(tri['l'][:,3].tolist(), tri['c'][:,3].tolist()))
        for edge, less in [(west-room.x, True), (east-room.x, False)]:
            p, u = rm._clip_poly_x(pts, uv, edge, less)
            for k in range(1, len(p)-1):
                for rev in (0, 1):
                    order = [0, k+rev, k+1-rev]
                    art = np.zeros(3, dtype=_DISK)
                    art['p'][:,:3] = [p[i] for i in order]
                    art['n'][:,:3] = rm._tri_normal_u8(*art['p'][:,:3])
                    art['n'][:,3] = tri['n'][0,3]
                    art['l'][:,:3] = tri['l'][0,:3]
                    art['c'][:,:3] = tri['c'][0,:3]
                    art['l'][:,3] = [u[i][0] for i in order]
                    art['c'][:,3] = [u[i][1] for i in order]
                    res[art.tobytes()] = (lo+3*j, edge, less, k, rev)
    got = [res.get(q.tobytes()) for q in wanted]
    check(None not in got, ('unresolved clipped face', slot))
    return got


def unused_ids(v, ii):
    # The gate pass deletes some triangles after np.unique, leaving unused
    # vertices in the bank. All 180 are unchanged copies of earlier ones.
    unused = v[V:][np.bincount(ii[I:]-V, minlength=W-V) == 0]
    check(len(unused) == 180, 'unexpected gate edits')
    ids = np.full(len(unused), -1)
    for i in range(0, V, 250000):
        rows = v[i:min(i+250000, V)]
        pos = np.searchsorted(unused, rows).clip(0, len(unused)-1)
        hit = np.flatnonzero(unused[pos] == rows)
        ids[pos[hit]] = i+hit
    check((ids >= 0).all(), 'missing hedge vertex')
    return ids.astype('<u4').tobytes()


def edits(v, ii, m):
    selected = m >= 0
    src = v[ii[:I].reshape(-1,3)[m[selected]]].view('u1').reshape(-1,3,20)
    dst = v[ii[I:].reshape(-1,3)[selected]].view('u1').reshape(-1,3,20)
    d = dst[:,:,:6].copy().view('<i2').astype('i4') - src[:,:,:6].copy().view('<i2').astype('i4')
    check((d[:,:,::2] == d[:,:1,::2]).all() and np.abs(d).max() < 32768, 'non-translation')
    check((src[:,:,6:8] == dst[:,:,6:8]).all() and (src[:,:,12:] == dst[:,:,12:]).all(), 'non-road edits')
    normal = (src[:,:,8:11] != dst[:,:,8:11]).any(axis=(1,2))
    check((dst[normal,:,8:11] == dst[normal,:1,8:11]).all(), 'smoothed face')
    paint = (src[:,:,11] != dst[:,:,11]).any(axis=1)
    check((dst[paint,:,11] == dst[paint,:1,11]).all(), 'material seam')
    params = np.zeros((len(m), 7), dtype='<i2')
    params[selected] = np.column_stack((d[:,0,0], d[:,0,2], d[:,:,1], np.where(paint,dst[:,0,11].astype('i2'),-1),normal))
    split = (np.diff(m) != 1) | (params[1:] != params[:-1]).any(axis=1)
    return params, np.r_[np.flatnonzero(split)+1, len(m)]


def recipe(compiler):
    blob = read_trg(compiler.target/'DATA/GYM.TRG', False)['blob']
    ni, nv = struct.unpack_from('<II', blob)
    check(ni >= J and nv >= W, 'geometry layout')
    ii = np.frombuffer(blob, '<u4', J, 8)
    v = np.frombuffer(blob, 'V20', W, 8+4*ni)
    check(ii[:I].max() == V-1 and ii[I:].min() == V and ii[I:].max() == W-1, 'unexpected source boundaries')
    keys = tri_keys(v, ii)
    m = find_maps(keys)
    check((m < 0).sum() == 4699, 'unexpected addition count')
    raw = bytearray(b'RTE1'+unused_ids(v, ii))
    rooms = read_level(compiler.target/'DATA/GYM.PHD').rooms
    params, cuts = edits(v, ii, m)
    i = 0
    while i < len(m):
        start = I+3*i
        if start in ADDITIONS:
            n = ADDITIONS[start]
            mesh = v[ii[start:start+3*n]].view('u1').reshape(n,3,20)
            check((m[i:i+n] < 0).all() and not mesh[:,:,6:8].any() and
                  (mesh[:,:,12:15] == [185,175,155]).all() and (mesh[:,:,16:19] == [135,128,115]).all() and
                  (mesh[:,:,11] == mesh[:,:1,11]).all(), 'unexpected road surface')
            raw.extend(struct.pack('<BI', 1, n))
            data = np.empty((n,25), 'u1')
            data[:,0] = mesh[:,0,11]
            data[:,1:] = mesh[:,:,[0,1,2,3,4,5,15,19]].reshape(n,24)
            raw.extend(data.tobytes())
        elif start in CUTS:
            n, room, lo, hi = CUTS[start]
            wanted = v[ii[start:start+3*n]].reshape(-1,3)
            for cut in clip_source(v, ii, rooms[room], room, wanted, lo, hi):
                raw.extend(struct.pack('<BIhBBB', 2, *cut))
        else:
            check(m[i] >= 0, ('unmatched input', start))
            n = int(cuts[np.searchsorted(cuts, i, side='right')])-i
            raw.extend(struct.pack('<BII7h', 0, 3*m[i], n, *params[i]))
        i += n
    return bytes(raw)
