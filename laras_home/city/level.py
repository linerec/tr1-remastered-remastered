"""The city's place in Lara's Home: one room under the open sky, 512 blocks square, north of the ridge.

    python -B -I run.py level edge DATA EDGE.npy             the ridge's heights, for kingsmere.py
    python -B -I run.py level add DATA CITY.trc OUT          GYM.PHD, .TRG, .SRF and .DRV with the room

The room holds what the engine asks of any room: floors (rounded to its steps; src/city_ground.cpp gives the exact
height), doors to the ridge's rooms, light. What one sees is drawn by src/city_gl.cpp from CITY.trc.
"""
import struct
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import trg  # noqa: E402
import trlev  # noqa: E402
from assetlib.readers import patch_drv_sizes  # noqa: E402
from surface_map import pack_srf, unpack_srf, validate_srf  # noqa: E402

S, SIZE, U0, V0, GROUND, ROOM = 1024, 512, -180, 488, 10, 253
SEA, BED = 20, 27                    # the water's floor numbers, steps of 256: ceiling and floor
RIVER = 179                          # an empty room of the sky that becomes the river: with the sky's own, the engine breaks at 256
WET = 0, SIZE                        # the rows of blocks with water under them: river, docks and the sea off the coast
SKY = -60


def ridge(level):
    """{level block x: (room, floor)} of the last row of ground before the city."""
    out = {}
    for i, r in enumerate(level.rooms[:ROOM]):
        if not r.flags & 256:
            continue
        b = V0-1-r.z//S
        if not 0 < b < r.nz-1:
            continue
        for a in range(1, r.nx-1):
            s = r.sectors[a*r.nz+b]
            if s[3] != -127 and s[2] == 255:
                out[r.x//S+a] = (i, s[3])
    return out


def edge(data, path):
    row = ridge(trlev.read_level(Path(data)/'GYM.PHD'))
    x = np.array(sorted(row))
    h = np.array([(GROUND-row[a][1])*256. for a in x])
    np.save(path, np.interp(np.arange(SIZE+1)+U0, x+.5, h))
    print(len(x), 'blocks of ridge from', x[0], 'to', x[-1], 'heights', h.min(), h.max())


def section(raw, tag):
    for i in range(struct.unpack_from('<I', raw, 8)[0]):
        t, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        if t == tag:
            return raw[at:at+size]
    raise ValueError(tag)


def clear_way(level, hd, x0=17, x1=28, z0=470):
    """Trees off the ridge where Kingsway comes up: their squares walk like their neighbours, their meshes fold up."""
    r = level.rooms[244]
    trunks = []
    for z in range(z0, V0):
        row = {x: r.sectors[(x-r.x//S)*r.nz+z-r.z//S] for x in range(r.x//S+1, r.x//S+r.nx-1)}
        ground = max(set(s[3] for s in row.values()), key=[s[3] for s in row.values()].count)
        for x in range(x0-2, x1+2):
            if row[x][3] < ground:
                trunks.append((x+.5, z+.5, ground*256))
                like = next(s for s in row.values() if s[3] == ground)
                row[x][:] = like
    if not trunks:
        raise SystemExit('no trees on the way: another ridge than expected')
    ni, nv = struct.unpack_from('<II', hd['blob'])
    blob = bytearray(hd['blob'])
    index = np.frombuffer(blob, '<u4', ni, 8)
    pos = np.frombuffer(blob, '<i2', nv*10, 8+4*ni).reshape(nv, 10)
    layer = trg.read_vertices(hd['blob'])['n'][:, 3]
    q, gone = hd['rooms'][244], 0
    for k in range(q['n44']):
        first, count = struct.unpack_from('<2i', q['r44'], 44*k+20)
        t = index[first:first+count].reshape(-1, 3)
        c = pos[t][..., :3].astype(float).mean(1)
        x, z, kind = (c[:, 0]+r.x)/S, (c[:, 2]+r.z)/S, layer[t[:, 0]]
        hit = (abs(x-22.6) < 4.35) & (z > z0-.5)         # nothing grows or stands under the road itself
        for tx, tz, y in trunks:
            near = np.hypot(x-tx, z-tz) < 4.2
            tree = np.setdiff1d(kind[near & (c[:, 1] < y-600)], kind[near & (abs(c[:, 1]-y) < 4)])
            hit |= near & np.isin(kind, tree)
        t[hit] = t[hit][:, :1]
        gone += int(hit.sum())
    hd['blob'] = bytes(blob)
    print(len(trunks), 'trees off the way,', gone, 'faces')


def add(data, city, out):
    data, out = Path(data), Path(out)
    level, hd = trlev.read_level(data/'GYM.PHD'), trg.read_trg(data/'GYM.TRG', False)
    if len(level.rooms) != ROOM or len(hd['rooms']) != ROOM+1:
        raise SystemExit('expected the level without the city')
    clear_way(level, hd)
    raw = Path(city).read_bytes()
    high = np.frombuffer(section(raw, b'HGHT'), '<i2').reshape(2*SIZE+1, 2*SIZE+1)
    face = np.frombuffer(section(raw, b'SURF'), 'u1').reshape(4*SIZE, 4*SIZE)

    def room(top, bottom, flags, v0=0, v1=SIZE):
        r = trlev.Room()
        r.x, r.z, r.nx, r.nz = (U0-1)*S, (V0+v0-1)*S, SIZE+2, v1-v0+2
        r.yt, r.yb, r.flags, r.ambient, r.alt = top*256, bottom*256, flags, 4400, -1
        for k in 'verts quads tris sprites portals statics lights sectors vattr vlight2'.split():
            setattr(r, k, [])
        r.sectors = [list(wall) for _ in range(r.nx*r.nz)]
        return r
    wall = [0, 65535, 255, -127, 255, -127]
    # Where the bed lies deeper (ocean.py), and the hold that is dry below the water: {block: (bed, dry floor, ceiling under the keel)}.
    deep = {}
    for x0, z0, x1, z1, y, low, dry, _ in struct.iter_unpack('<6f2I', section(raw, b'DEEP')):
        n = [GROUND-int(np.floor(q/256.)) for q in (y, low)]
        for u in range(int(x0//S), int(np.ceil(x1/S))):
            for v in range(int(z0//S), int(np.ceil(z1/S))):
                deep[u, v] = (deep[u, v][0], n[0], n[1]) if dry else (n[0], None, None)
    lowest = max([BED]+[q[0] for q in deep.values()])
    r, w = room(SKY, lowest, 0x100), room(SEA, lowest, 1, *WET)
    wet = (((face & 7) == 6) | (face & 32 > 0)).reshape(SIZE, 4, SIZE, 4).any((1, 3))
    floor = np.clip(GROUND-np.rint(high[1::2, 1::2]/256.), -100, 30).astype(int)
    for u in range(SIZE):
        for v in range(SIZE):
            k = (u+1)*r.nz+v+1
            if wet[u, v]:                   # whoever sinks below the surface is in the room under it
                if WET[0] <= v < WET[1]:
                    b, dry, keel = deep.get((u, v), (BED, None, None))
                    r.sectors[k] = [0, 65535, 255, dry, 255, SKY] if dry else [0, 65535, RIVER, SEA, 255, SKY]
                    w.sectors[(u+1)*w.nz+v-WET[0]+1] = [0, 65535, 255, b, 255, keel] if dry else [0, 65535, 255, b, ROOM, SEA]
            else:
                r.sectors[k] = [0, 65535, 255, int(floor[u, v]), 255, SKY]
    # Doors in both directions along the ridge.
    fds, n = {}, 0

    def door(room):
        if room not in fds:
            fds[room] = len(level.floordata)
            level.floordata.extend([0x8001, room])
        return fds[room]
    for x, (i, f) in ridge(level).items():
        u = x-U0
        if not 0 <= u < SIZE or wet[u, 0]:
            continue
        q = level.rooms[i]
        s = q.sectors[(x-q.x//S)*q.nz+V0-q.z//S]
        if s[0] or s[3] != -127:
            raise SystemExit(f'the ridge is not closed at {x}')
        s[0] = door(ROOM)
        r.sectors[(u+1)*r.nz][0] = door(i)
        n += 1
    old = level.rooms[RIVER]
    if any(q[3] != -127 for q in old.sectors) or old.quads or old.tris or any(i[1] == RIVER for i in map(list, level.items)):
        raise SystemExit(f'room {RIVER} is in use')
    for q in level.rooms:
        q.portals = [x for x in q.portals if x['room'] != RIVER]
    before = 24*sum(q.nx*q.nz for q in level.rooms[:RIVER])
    level.rooms[RIVER] = w
    level.rooms.append(r)
    # One small face far under the street keeps each room in every frame's list of drawn meshes.
    ni, nv = struct.unpack_from('<II', hd['blob'])
    v = np.zeros(3, trg.VDT)
    v['p'][:, :3] = [(0, 30000, 0), (64, 30000, 0), (0, 30000, 64)]
    v['n'] = (127, 0, 127, 1)
    v['l'][:, :3] = v['c'][:, :3] = 90
    at = 8+4*ni
    hd['blob'] = struct.pack('<II', ni+3, nv+3)+hd['blob'][8:at]+struct.pack('<3I', nv, nv+1, nv+2)+hd['blob'][at:]+trg.packed_vertices(v).tobytes()
    sky = hd['rooms'].pop()
    hd['rooms'].append(None)
    for i in (ROOM, RIVER):
        hd['rooms'][i] = (dict(n44=1, r44=struct.pack('<i4f6i', 0, 0, 0, 0, 0, ni, 3, ni+3, 0, ni+3, 0), flags=0, pad=0, m=0, r28=b''))
    hd['rooms'].append(sky)
    cells, gone = (r.nx*r.nz, w.nx*w.nz), old.nx*old.nz
    sample = hd['amb'][24*sum(q.nx*q.nz for q in level.rooms[:103]):][:24]          # a street of the old town
    hd['nsec'] += sum(cells)-gone
    hd['amb'] = hd['amb'][:before]+sample*cells[1]+hd['amb'][before+24*gone:]+sample*cells[0]
    out.mkdir(parents=True, exist_ok=True)
    phd = trlev.write_tr1(level)
    (out/'GYM.PHD').write_bytes(phd)
    (out/'GYM.TRG').write_bytes(trg.write_trg(hd))
    (out/'GYM.DRV').write_bytes(patch_drv_sizes((data/'GYM.DRV').read_bytes(), new_phd_size=len(phd)))
    records = unpack_srf((data/'GYM.SRF').read_bytes())[1]
    records.append(None)
    for i, q, a in ((ROOM, r, 0), (RIVER, w, WET[0])):
        s = np.full((q.nx, q.nz), 3, 'u1')
        s[1:-1, 1:-1] = face[2::4, 2::4][:, a:a+q.nz-2] & 7
        records[i] = (dict(room_x=q.x, room_z=q.z, nx=q.nx, nz=q.nz, surfaces=s.tobytes()))
    srf = pack_srf(records)
    validate_srf(srf, level)
    (out/'GYM.SRF').write_bytes(srf)
    print(f'room {ROOM}: {int((~wet).sum())} blocks of land, {n} doors; PHD {len(phd)}, floor data {len(level.floordata)}')


if __name__ == '__main__':
    dict(edge=edge, add=add)[sys.argv[1]](*sys.argv[2:])
