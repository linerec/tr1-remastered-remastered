"""Light natural ground as one surface.

The builders light every quad by itself. On a rock face or a hillside that showed as a mosaic: each square a shade of
its own. Here the corners that meet at a point share their normal and their light, as long as the faces turn by less
than the crease angle. Walls, streets and houses keep their edges. Run after one_ground: a copy would share its light.
"""
import struct

import numpy as np

import exterior

# grass, trodden earth, sand, the two crags, hedge, mossy stone
NATURE = (3041, 1103, 1188, 1189, 1190, 3032, 3037)
PAVING = 6101
CREASE = .72                                    # cos 44 degrees
DISK = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])


def corners(level, hd, disk, ix, layers):
    """One row per vertex record in use: record, place, picture, area of its faces."""
    ids = np.array([0, *hd['ids'], 0, 0, 0, 0])
    natural = np.isin(ids, NATURE)
    rec_of, place, tex, area = [], [], [], []
    for i, r in enumerate(level.rooms):
        if not r.flags & 256:
            continue
        for rec in exterior.PACK.iter_unpack(hd['rooms'][i]['r44']):
            if rec[0]:
                continue
            for first, count in zip(rec[5::2], rec[6::2]):
                t = ix[first:first+count].reshape(-1, 3)
                t = t[natural[layers[t[:, 0]]]]
                if not len(t):
                    continue
                p = disk['p'][t, :3].astype(np.int64)+[r.x, 0, r.z]
                a = np.linalg.norm(np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0]).astype(float), axis=1)
                solid = a > 0
                rec_of.append(t[solid].ravel())
                place.append(p[solid].reshape(-1, 3))
                tex.append(ids[layers[t[solid].ravel()]])
                area.append(np.repeat(a[solid], 3))
    if not rec_of:
        return None
    rec_of, place, tex, area = map(np.concatenate, (rec_of, place, tex, area))
    used, back = np.unique(rec_of, return_inverse=True)
    first = np.unique(back, return_index=True)[1]
    return used, place[first], tex[first], np.bincount(back, area)


def bake(level, hd):
    """Share normals and light in place. Returns the number of vertex records changed."""
    blob = bytearray(hd['blob'])
    ni, nv = struct.unpack_from('<II', blob)
    ix = np.frombuffer(blob, '<u4', ni, 8)
    disk = np.frombuffer(blob, DISK, nv, 8+4*ni)
    # The high bits of a layer over 255 hide in a negative weight (trg.read_vertices).
    w = disk['p'][:, 3].astype(np.int32)
    layers = disk['n'][:, 3].astype(np.int32)+np.where(w < 0, ((-1-w) >> 12) << 8, 0)
    # Paving cut out of a lawn kept the lawn's green.
    tint = disk['c'][:, :3].astype(int)
    green = (np.array([0, *hd['ids'], 0, 0, 0, 0])[layers] == PAVING) & (tint[:, 1]-tint[:, 0] >= 20) & (tint[:, 1]-tint[:, 2] >= 20)
    for part in 'l', 'c':
        grey = disk[part][green, :3].mean(1)[:, None]
        disk[part][green, :3] = np.rint(grey*[1.08, 1.02, .94]).clip(0, 255).astype(np.uint8)
    found = corners(level, hd, disk, ix, layers)
    if found is None:
        return 0
    used, place, tex, area = found
    normal = disk['n'][used, :3].astype(float)/127-1
    normal /= np.maximum(np.linalg.norm(normal, axis=1), 1e-6)[:, None]
    light = np.concatenate([disk['l'][used, :3], disk['c'][used, :3]], 1).astype(float)
    q = place+(1 << 20)
    key = q[:, 0] | (q[:, 1] << 21) | (q[:, 2] << 42)
    order = np.argsort(key, kind='stable')
    start = np.nonzero(np.r_[True, key[order][1:] != key[order][:-1]])[0]
    size = np.diff(np.r_[start, len(order)])
    sum_n, sum_l, weight = np.zeros_like(normal), np.zeros_like(light), np.zeros(len(used))
    for n in np.unique(size):
        if n == 1 or n > 64:
            continue
        g = order[start[size == n][:, None]+np.arange(n)]                       # (points, n)
        for a in range(n):
            for b in range(n):
                i, j = g[:, a], g[:, b]
                near = (normal[i]*normal[j]).sum(1) >= CREASE
                i, j = i[near], j[near]
                np.add.at(sum_n, i, normal[j]*area[j][:, None])
                same = tex[i] == tex[j]                                          # paving keeps its own tint
                np.add.at(sum_l, i[same], light[j[same]]*area[j[same]][:, None])
                np.add.at(weight, i[same], area[j[same]])
    k = weight > 0
    length = np.linalg.norm(sum_n[k], axis=1)[:, None]
    new_n = np.rint(sum_n[k]/np.maximum(length, 1e-6)*127+127).clip(0, 255).astype(np.uint8)
    new_l = np.rint(sum_l[k]/weight[k][:, None]).clip(0, 255).astype(np.uint8)
    changed = ((disk['n'][used[k], :3] != new_n).any(1) | (disk['l'][used[k], :3] != new_l[:, :3]).any(1) |
               (disk['c'][used[k], :3] != new_l[:, 3:]).any(1))
    disk['n'][used[k], :3] = new_n
    disk['l'][used[k], :3] = new_l[:, :3]
    disk['c'][used[k], :3] = new_l[:, 3:]
    hd['blob'] = bytes(blob)
    return int(changed.sum())
