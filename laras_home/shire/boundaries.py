"""The same narrow country boundaries for both pictures and the swept body."""
import struct
import numpy as np
from meshes import S, Y


def span(land, a, b, radius, base, crest, hedge=False, native=False):
    """A and B are in blocks, base and crest are pairs in units up."""
    a, b = np.array(a), np.array(b)
    side = (b-a)[[1, 0]]*[1, -1]
    radius = round(radius*S)
    assert 0 < radius <= 600
    # Both sides of a room door must answer the same question.
    lo = np.floor(np.minimum(a, b)-(radius+256)/S).astype(int)
    hi = np.floor(np.maximum(a, b)+(radius+256)/S).astype(int)
    rooms = {land.owner.get((x, z)) for x in range(lo[0], hi[0]+1) for z in range(lo[1], hi[1]+1)}
    for room in sorted(rooms-{None}):
        land.spans.append((*np.rint(a*S), *np.rint(b*S), Y-max(crest), Y-min(base), radius, room))
    if native:
        return
    side /= np.linalg.norm(side)
    # A thin classic silhouette, with two sides on the same line as the HD face.
    # The far corner of the room may be beyond the range of a signed short.
    d = side*radius/S
    p = np.array([a-d, b-d, b+d, a+d])*S
    r = land.owner_at(*(p.max(0)/S+.001))
    if r is None:
        r = land.owner_at(*((a+b)/2))
    if r is None:
        return
    q = land.level.rooms[r]
    if np.max(abs(p-[q.x, q.z])) > 32767:
        return
    top = [(x, Y-crest[i], z) for (x, z), i in zip(p, (0, 1, 1, 0))]
    low = [(x, Y-base[i], z) for (x, z), i in zip(p, (0, 1, 1, 0))]
    classic = land.mesh(r).classic
    classic.append((top, 1049 if hedge else 1011, 3500))
    for i in (0, 2):
        classic.append(([top[i+1], top[i], low[i], low[i+1]], 1065 if hedge else 1011, 4000))


def parts(land):
    data = np.rint(land.spans).astype('<i4').tobytes()
    print('country boundaries:', len(land.spans), 'contacts')
    return struct.pack('<4sI', b'RAIL', len(data))+data+struct.pack('<4sI', b'DIAG', len(land.diag))+land.diag
