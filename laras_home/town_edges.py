"""Join the manor backdrop to Gray City after the town replaces open country.

Only scenery changes. Leave walkable sectors, portals, gate geometry and room
origins alone. Both renderers use the same world-space footprint.
"""
import struct

import numpy as np

import trg
from westborough import M, S, Y

FIELD = (82, 86)       # E1N and the churchyard draw the old distant fields
STREET = (123, 127)    # eastern edge of Gray City, beside Church Green
HEDGE_TOP = Y - round(2.4 * 256)
RECORD = struct.Struct('<11i')


def covered(room, p):
    """World-space quads or triangles of the field/hedge material only."""
    lo, hi = p.min(1).T, p.max(1).T
    if room in FIELD:
        return ((lo[0] >= 71*S) & (hi[0] <= 100*S) &
                (lo[2] >= 80*S) & (hi[2] <= 99*S) & (hi[1] < Y))
    # Church Green already builds a retaining wall here. The two end
    # caps at z=92 coincide. Keep the +Z face closing the surviving hedge.
    cap = (hi[2] == 92*S) & (p[:, 0, 0] > p[:, 1, 0])
    return ((lo[0] >= 100*S) & (hi[0] <= 100*S + round(.8*S)) &
            (lo[2] >= 92*S) & (hi[2] <= 122*S) &
            (lo[1] >= HEDGE_TOP) & (hi[1] <= Y) & ~cap)


def west_bank(level):
    # The exterior lawn ends at x=70. Country starts one sector later.
    # Match the original grades on the country side, even across rooms.
    heights = {}
    for i in (79, 82):
        r = level.rooms[i]
        for *corners, mat in r.quads:
            if mat != M['field'][3]:
                continue
            for index in corners:
                x, y, z, _ = r.verts[index]
                if x+r.x == 71*S and 67*S <= z+r.z <= 80*S:
                    heights[z+r.z] = y
    x = 71*S
    # Continue exterior.wall across the same strip at the far end.
    z = 67*S
    for bottom, top, mat in ((Y+64, Y-3456, 'brick2'), (Y-3456, Y-3584, 'cap')):
        end = ((x, top, z), (x-S, top, z), (x-S, bottom, z), (x, bottom, z))
        yield end, (0, 0, 1), mat
    for z in range(67*S, 80*S, S):
        floor = ((x-S, Y, z+S), (x, Y, z+S), (x, Y, z), (x-S, Y, z))
        yield floor, (0, -1, 0), 'field'
        edge = ((x, heights[z+S], z+S), (x, heights[z], z), (x, Y, z), (x, Y, z+S))
        yield edge, (-1, 0, 0), 'brick2'


def retaining_faces(level, fields, surface, grid):
    """Close the two exposed banks above the existing street hedges."""
    if not len(fields):
        return
    faces = {122: list(west_bank(level))}
    for quad in fields.tolist():
        for a, b in zip(quad, quad[1:] + quad[:1]):
            if a[2] == b[2] == 80*S and a[0] != b[0]:
                # The approach can be cut later by route_manor.
                if min(a[0], b[0]) >= 88*S and max(a[0], b[0]) <= 91*S:
                    continue
                room = 122 if max(a[0], b[0]) <= 78*S else 123
                normal = (0, 0, 1)
                a, b = sorted((a, b), reverse=True)
            elif a[0] == b[0] == 100*S and a[2] != b[2] and max(a[2], b[2]) <= 92*S:
                room = 123
                normal = (-1, 0, 0)
                a, b = sorted((a, b), key=lambda v: v[2], reverse=True)
            else:
                continue
            q = (a, b, (b[0], HEDGE_TOP, b[2]), (a[0], HEDGE_TOP, a[2]))
            faces.setdefault(room, []).append((q, normal, 'brick2'))
    for room, walls in faces.items():
        borough = surface(room)
        borough.hd_faces.extend(walls)
        _, pos, light, mats = borough.shade(walls, grid)
        r = borough.r
        base = len(r.verts)
        for xyz, shade in zip(pos.tolist(), light.astype(int).tolist()):
            r.verts.append((*xyz, shade))
            r.vattr.append(0)
            r.vlight2.append(shade)
        for j, mat in enumerate(mats):
            i = base + 4*j
            r.quads.append((i, i+1, i+2, i+3, M[mat][3]))
        if len(r.verts) >= 3900:
            raise ValueError(f'room {room} exceeds the classic vertex budget')


def join(level, hd, surface, grid):
    blob = bytearray(hd['blob'])
    ni, = struct.unpack_from('<I', blob)
    indices = np.frombuffer(blob, '<u4', ni, 8)
    vertices = trg.read_vertices(blob)
    fields = []
    removed = [0, 0]
    for i in FIELD + STREET:
        r, mesh = level.rooms[i], hd['rooms'][i]
        origin = np.array([r.x, 0, r.z], np.int32)
        texture, _, _, classic = M['field' if i in FIELD else 'hedge']
        layer = hd['ids'].index(texture) + 1
        quads = np.asarray(r.quads)
        p = np.asarray(r.verts, np.int32)[quads[:, :4], :3] + origin
        cut = (quads[:, 4] == classic) & covered(i, p)
        if i in FIELD:
            fields.append(p[cut])
        removed[0] += int(cut.sum())
        r.quads = [q for q, discard in zip(r.quads, cut) if not discard]

        # Compact only the active opaque range. Other records can refer to
        # the same vertex pool, so never move vertices or shift their indices.
        records = list(RECORD.iter_unpack(mesh['r44']))
        for k, rec in enumerate(records):
            start, count = rec[5:7]
            if rec[0] or not count:
                continue
            tris = indices[start:start+count].reshape(-1, 3)
            p = vertices['p'][tris, :3].astype(np.int32) + origin
            cut = (vertices['n'][tris[:, 0], 3] == layer) & covered(i, p)
            if not cut.any():
                continue
            if rec[8] or rec[10]:
                raise ValueError(f'unexpected blended scenery in room {i}')
            removed[1] += int(cut.sum())
            keep = tris[~cut].ravel()
            end = start + len(keep)
            indices[start:end] = keep
            indices[end:start+count] = 0
            records[k] = (*rec[:6], len(keep), end, 0, end, 0)
        mesh['r44'] = b''.join(RECORD.pack(*rec) for rec in records)
    hd['blob'] = bytes(blob)
    retaining_faces(level, np.concatenate(fields), surface, grid)
    return tuple(removed)
