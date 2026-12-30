"""Walking planes of the retained lawns, paving and timber deck.
Only upward triangles, with exactly the rounded corners in the HD file.
"""
import struct
import numpy as np
from meshes import Heap, REC

FINISH = {82: (3041, 1103), 89: (3041, 326, 325, 277), 184: (25,)}
for room in (180, 181, 182, 183):
    FINISH[room] = (3041, 1103, 6101)
for room in (144, 153, 162, 171):
    FINISH[room] = (1188, 1189, 1103)
for room in (77, 78, 79, 80, 81, 83, 84, 85, 86, 87, 88):
    FINISH[room] = (1103,)
for room in (81, 144, 153, 162, 171):
    FINISH[room] += (3041,)
# The road to the slip covers the turf here. Keep its crown above that turf.
FINISH[144] += (6600, 6601, 6611, 6612)
FINISH[87] += (326, 288)
FINISH[89] += (6448,)
FINISH[91] = (64, 76, 85)
FINISH[98] = (25, 3034)
FINISH[60] = FINISH[25] = (3046,)


def part(land):
    heap = Heap(land.hd)
    ids = np.array([0]+land.hd['ids']+[0]*4)
    rows = []
    surfaces = {r: (1103,) for r in land.plots}
    for r in (210, 211):                       # chalk strokes of the Long Hare
        surfaces[r] = (1103, 6605)
    for r, materials in {**surfaces, **FINISH}.items():
        room = land.level.rooms[r]
        for record in REC.iter_unpack(land.hd['rooms'][r]['r44']):
            if record[0] or not record[6]:
                continue
            a, n = record[5:7]
            q = heap.ix[a:a+n].reshape(-1, 3)
            q = q[np.isin(ids[heap.layer[q[:, 0]]], materials)]
            p = heap.pos[q].astype('i4')+[room.x, 0, room.z]
            normal = np.cross(p[:, 2]-p[:, 0], p[:, 1]-p[:, 0])
            p = p[(-normal[:, 1] > np.hypot(normal[:, 0], normal[:, 2])) & (np.ptp(p, 1).max(1) <= 2048)]
            if len(p):
                rows.append(np.column_stack([np.full(len(p), r), p.reshape(-1, 9)]))
    data = np.vstack(rows).astype('<i4').tobytes()
    if len(data) > 200000*40:
        raise ValueError('too many walking planes')
    return struct.pack('<4sI', b'TURF', len(data))+data
