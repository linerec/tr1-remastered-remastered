"""One room owns each stretch of ground.

Rooms that look onto their neighbours' ground were given copies of it, so that a view was never open to the sky. The
copies did not match: another light, another picture, a few inches off. Which one won depended on the rooms the portals
let through that frame, so the whole picture flashed between the two while Lara ran past (2026-12-22, seen at the
headland as green lawn / yellow lawn, twice a second).

This pass keeps the owner's surface and takes the copies out. The rooms on either side are drawn together instead
(kHomeLinks in src/room_links.inl). Run it last, on the finished level. A second run changes nothing.
"""
import collections
import struct

import numpy as np

import exterior
import trg

S = 1024

# owner, the room whose copy goes, how far apart the two may lie (units), and the stretch in blocks (x0, x1, z0, z1).
COPIES = [
    (89, 184, 200, (147, 181, 64, 98)),
    (89, 181, 200, (147, 181, 64, 98)),
    (88, 181, 340, (131, 151, 74, 96)),         # the coast up to the line the two maps meet on
    (88, 184, 200, (131, 151, 74, 98)),
    (181, 88, 700, (131, 151, 95, 112)),        # the coast's apron under the church green
    # The lawn beyond the ha-ha. The avenue's room owns it up to the high street's second block.
    (119, 120, 60, (2, 51, 66, 81)),
    (119, 121, 60, (2, 51, 66, 81)),
    (119, 37, 60, (2, 51, 66, 81)),
    (119, 36, 60, (2, 51, 66, 81)),
    (119, 35, 60, (2, 51, 66, 81)),
    (121, 35, 60, (50, 57, 66, 81)),
    (122, 35, 60, (55, 71, 66, 81)),
    (122, 34, 60, (55, 71, 66, 81)),
    # Grass laid a hand's width under the west end's street.
    (103, 120, 200, (0, 21, 48, 58)),
    (104, 120, 200, (0, 21, 48, 67)),
    (199, 123, 60, (86, 93, 75, 81)),
    (87, 91, 60, (131, 151, 33, 53)),
    (87, 86, 120, (131, 151, 33, 53)),
    (82, 180, 60, (98, 106, 76, 84)),
    (79, 34, 220, (70, 71.2, 56.9, 60.1)),      # the ledge by the east wall
    (120, 119, 30, (26.9, 28.1, 78.9, 80.1)),   # the end of the avenue's hedge
]
# Both rooms at a bridge built its parapet, an eighth of a block apart. The one further east keeps it.
# room, stretch in blocks, heights in units
TWINS = [
    (129, (55.7, 56.2, 130.9, 150.1), (2600, 3160)),
    (138, (165.7, 166.2, 130.9, 150.1), (2600, 3160)),
]
# The headland behind the cove was drawn on the sector grid, some of it on a steeper cliff than the ground it stood in
# for. On these stretches a grid cell the owner covers is the owner's, however far apart the two heights are ...
LATTICE = {(89, 184), (89, 181), (88, 181)}
# ... and inside room 89's own walls every cell is.
INSIDE = {(89, 184): (149, 179, 66, 96), (89, 181): (149, 179, 66, 96)}
# The coast's fine mesh runs on under the church green, too deep in places for the measure above.
BELOW = {(181, 88): (133, 149, 96, 110)}
# A thin floor under a street goes as soon as the street touches it.
UNDER = {(103, 120), (104, 120)}


def records(hd, i):
    return list(exterior.PACK.iter_unpack(hd['rooms'][i]['r44']))


class Mesh:
    """The opaque ground of a level's HD rooms, in world units."""

    def __init__(self, level, hd):
        self.level, self.hd = level, hd
        self.blob = bytearray(hd['blob'])
        ni, = struct.unpack_from('<I', self.blob)
        self.ix = np.frombuffer(self.blob, '<u4', ni, 8)
        self.pos = trg.read_vertices(self.blob)['p'][:, :3].astype(np.int32)

    def runs(self, i):
        for j, rec in enumerate(records(self.hd, i)):
            if rec[0] == 0:
                for k in (5, 7, 9):
                    if rec[k+1]:
                        yield j, k, rec[k], rec[k+1]

    def triangles(self, i):
        r = self.level.rooms[i]
        parts = [self.ix[a:a+n].reshape(-1, 3) for _, _, a, n in self.runs(i)]
        if not parts:
            return np.zeros((0, 3, 3), np.int32)
        return self.pos[np.concatenate(parts)] + [r.x, 0, r.z]


def facing(p):
    n = np.cross((p[:, 1]-p[:, 0]).astype(float), (p[:, 2]-p[:, 0]).astype(float))
    return n/np.maximum(np.linalg.norm(n, axis=1), 1)[:, None]


def samples(p, step=256):
    """Points about `step` apart inside each triangle, and the triangle each belongs to."""
    edge = np.linalg.norm(np.stack([p[:, 1]-p[:, 0], p[:, 2]-p[:, 1], p[:, 0]-p[:, 2]], 1), axis=2).max(1)
    count = np.clip(np.ceil(edge/step).astype(int), 1, 40)
    points, own = [], []
    for k in np.unique(count):
        s = np.nonzero(count == k)[0]
        q = p[s].astype(float)
        for a in range(k):
            for b in range(k-a):
                for u, v in ((1/3, 1/3),) if a+b == k-1 else ((1/3, 1/3), (2/3, 2/3)):
                    points.append(q[:, 0]+(q[:, 1]-q[:, 0])*(a+u)/k+(q[:, 2]-q[:, 0])*(b+v)/k)
                    own.append(s)
    return np.concatenate(points), np.concatenate(own)


def covered(owner, copy, reach):
    """The share of each copied triangle lying on a surface of the owner that faces the same way, within reach."""
    if not len(owner) or not len(copy):
        return np.zeros(len(copy))
    po, no, nc = owner.astype(float), facing(owner), facing(copy)
    grid = collections.defaultdict(list)
    lo, hi = ((po.min(1)-reach)//S).astype(int), ((po.max(1)+reach)//S).astype(int)
    for k, (a, b) in enumerate(zip(lo, hi)):
        for x in range(a[0], b[0]+1):
            for z in range(a[2], b[2]+1):
                grid[x, z].append(k)
    points, own = samples(copy)
    hit = np.zeros(len(points), bool)
    cells, which = np.unique((points[:, (0, 2)]//S).astype(int), axis=0, return_inverse=True)
    which = which.ravel()
    for c, cell in enumerate(map(tuple, cells)):
        near = np.array(grid.get(cell, ()), int)
        if not len(near):
            continue
        a, n = po[near, 0], no[near]
        for part in np.array_split(np.nonzero(which == c)[0], max(1, len(near)//400)):
            d = ((points[part][:, None]-a)*n).sum(2)
            i, j = np.nonzero((np.abs(d) <= reach) & (nc[own[part]] @ n.T >= .7))
            if not len(i):
                continue
            w = points[part][i]-n[j]*d[i, j][:, None]-a[j]
            e, f = po[near[j], 1]-a[j], po[near[j], 2]-a[j]
            ee, ef, ff, we, wf = ((u*v).sum(1) for u, v in ((e, e), (e, f), (f, f), (w, e), (w, f)))
            den = np.maximum(ee*ff-ef*ef, 1e-9)
            u, v = (ff*we-ef*wf)/den, (ee*wf-ef*we)/den
            inside = (u >= -.02) & (v >= -.02) & (u+v <= 1.02)
            hit[part[i[inside]]] = True
    return np.bincount(own, hit, len(copy))/np.maximum(np.bincount(own, minlength=len(copy)), 1)


def doubled(p):
    """Triangles laid again on the very same corners of the same room. The last one drawn is the one that shows."""
    if not len(p):
        return np.zeros(0, bool)
    q = p.astype(np.int64)+(1 << 20)
    code = q[..., 0] | (q[..., 1] << 21) | (q[..., 2] << 42)
    first, r = code.argmin(1), np.arange(len(p))
    key = np.stack([code[r, (first+k) % 3] for k in range(3)], 1)
    order = np.lexsort((r, key[:, 2], key[:, 1], key[:, 0]))
    again = np.zeros(len(p), bool)
    again[order[:-1]] = (key[order[1:]] == key[order[:-1]]).all(1)
    area = np.abs(np.cross((p[:, 1]-p[:, 0]).astype(np.int64), (p[:, 2]-p[:, 0]).astype(np.int64))).sum(1)
    return again & (area > 0)


def lattice(p, upright=False):
    """Triangles standing on the sector grid, and the cell each fills."""
    on = (p[:, :, 2] % S == 0).all(1) & (p[:, :, 0] % 256 == 0).all(1)
    span = np.ptp(p, axis=1)
    on &= (span[:, 0] <= S) & (span[:, 2] <= S)
    if not upright:
        on &= (span[:, 0] > 0) & (span[:, 2] > 0)
    return on, p.mean(1).astype(int)[:, (0, 2)]//S


def owned_cells(p):
    """Cells whose whole square the owner's upward ground fills."""
    n = np.cross(p[:, 1]-p[:, 0], p[:, 2]-p[:, 0])[:, 1]
    on, cell = lattice(p)
    area = collections.Counter()
    for c, a in zip(map(tuple, cell[on]), np.abs(n[on])):
        area[c] += int(a)
    return {c for c, a in area.items() if a >= 2*S*S}


def bake(level, hd):
    """Take the copies out of hd in place. Returns {(owner, room): triangles removed}."""
    mesh = Mesh(level, hd)
    drop = {}
    removed = {}
    for room in range(len(level.rooms)):
        twice = doubled(mesh.triangles(room))
        if twice.any():
            drop[room] = twice
            removed[room, room] = int(twice.sum())
    for room, box, (top, foot) in TWINS:
        if room < len(level.rooms):
            p = mesh.triangles(room)
            lo, hi = p.min(1), p.max(1)
            out = ((lo[:, 0] >= box[0]*S) & (hi[:, 0] <= box[1]*S) & (lo[:, 2] >= box[2]*S) & (hi[:, 2] <= box[3]*S) &
                   (lo[:, 1] >= top) & (hi[:, 1] <= foot))
            drop[room] = drop.get(room, np.zeros(len(p), bool)) | out
            removed[room+1, room] = int(out.sum())
    for owner, room, reach, (x0, x1, z0, z1) in COPIES:
        if max(owner, room) >= len(level.rooms):
            continue
        copy, ground = mesh.triangles(room), mesh.triangles(owner)
        gone = drop.setdefault(room, np.zeros(len(copy), bool))
        lo, hi = copy.min(1), copy.max(1)
        near = np.nonzero((lo[:, 0] >= x0*S) & (hi[:, 0] <= x1*S) & (lo[:, 2] >= z0*S) & (hi[:, 2] <= z1*S) & ~gone)[0]
        kept = ground[~drop[owner]] if owner in drop else ground
        out = covered(kept, copy[near], reach) >= (.05 if (owner, room) in UNDER else .6)
        if (owner, room) in LATTICE:
            cells = owned_cells(kept)
            on, cell = lattice(copy[near])
            out |= on & np.array([tuple(c) in cells for c in cell], bool)
        if (owner, room) in INSIDE:
            a, b, c, d = INSIDE[owner, room]
            on, cell = lattice(copy[near], upright=True)
            out |= on & (cell[:, 0] >= a) & (cell[:, 0] < b) & (cell[:, 1] >= c) & (cell[:, 1] < d)
        if (owner, room) in BELOW:
            a, b, c, d = BELOW[owner, room]
            cell = copy[near].mean(1).astype(int)[:, (0, 2)]//S
            cells = {k for k in owned_cells(kept) if a <= k[0] < b and c <= k[1] < d}
            out |= np.array([tuple(k) in cells for k in cell.tolist()], bool)
        gone[near[out]] = True
        removed[owner, room] = int(out.sum())
    for room, gone in drop.items():
        if not gone.any():
            continue
        recs = [list(r) for r in records(hd, room)]
        at = 0
        for j, k, first, count in mesh.runs(room):
            tris = mesh.ix[first:first+count].reshape(-1, 3)
            keep = tris[~gone[at:at+count//3]].ravel()
            at += count//3
            mesh.ix[first:first+len(keep)] = keep
            mesh.ix[first+len(keep):first+count] = 0
            recs[j][k+1] = len(keep)
        hd['rooms'][room]['r44'] = b''.join(exterior.PACK.pack(*r) for r in recs)
    hd['blob'] = bytes(mesh.blob)
    return removed


# The same for the classic picture, whose rooms have far fewer copies.
CLASSIC = [
    (88, 181, 60, (131, 151, 74, 98)),
    (199, 123, 60, (86, 93, 75, 81)),
    (119, 120, 60, (18, 29, 78, 81)),
]


def classic(level):
    """Take the copied quads out of the classic rooms. Returns {(owner, room): quads removed}. The level file gets
    shorter: GYM.DRV carries its length (driver_length)."""
    def quads(i):
        r = level.rooms[i]
        v = np.array([a[:3] for a in r.verts], np.int32)+[r.x, 0, r.z]
        return v[np.array([q[:4] for q in r.quads], int)]

    removed = {}
    for owner, room, reach, (x0, x1, z0, z1) in CLASSIC:
        if max(owner, room) >= len(level.rooms):
            continue
        copy, ground = quads(room), quads(owner)
        ground = np.concatenate([ground[:, [0, 1, 2]], ground[:, [0, 2, 3]]])
        lo, hi = copy.min(1), copy.max(1)
        near = np.nonzero((lo[:, 0] >= x0*S) & (hi[:, 0] <= x1*S) & (lo[:, 2] >= z0*S) & (hi[:, 2] <= z1*S))[0]
        share = np.minimum(covered(ground, copy[near][:, [0, 1, 2]], reach), covered(ground, copy[near][:, [0, 2, 3]], reach))
        gone = set(near[share >= .6].tolist())
        r = level.rooms[room]
        r.quads = [q for k, q in enumerate(r.quads) if k not in gone]
        removed[owner, room] = len(gone)
    return removed


def driver_length(drv, old, new):
    """GYM.DRV for a level file of another length: both of its trailers name the length they were made for."""
    out = bytearray(drv)
    for tag, offset in ((b'CAB2', 4), (b'VEH2', 8)):
        at = out.rfind(tag)
        if at < 0:
            continue
        if struct.unpack_from('<I', out, at+offset)[0] != old:
            raise ValueError(f'{tag.decode()} belongs to another level file')
        struct.pack_into('<I', out, at+offset, new)
    return bytes(out)
