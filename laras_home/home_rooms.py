"""Developer-side PHD room compiler. See home_rooms.h for the player interpreter.

Only TRR additions may be embedded. Imported vertices, texture-indexed faces,
portal planes, lights, sector heights and floor commands address records in
the player's GYM, ASSAULT and WALL files. Offsets are tied to verified inputs.
"""
from pathlib import Path
import struct

import build_home
import country
import trlev
import wallport

GYM = '1/DATA/GYM.PHD'
ASSAULT = '2/DATA/ASSAULT.TR2'
WALL = '2/DATA/WALL.TR2'
# New wall seals, doors, hall floor, forecourt, gate and worksite.
EXTENSIONS = {7, 10, 11, 31, 39, 40, 41, 60, 77, 111}


def require(cond, reason):
    if not cond:
        raise ValueError('PHD rooms: '+reason)


class Level:
    """Index records directly in the input file, including TR2-only fields."""
    def __init__(self, path):
        raw = Path(path).read_bytes()
        r = trlev.R(raw)
        ver = {0x20: 1, 0x2D: 2}[r.u32()]
        if ver == 2:
            r.o += 768+1024
        pages = r.u32()
        r.o += pages*65536*(3 if ver == 2 else 1)
        self.start = r.o
        self.unused = r.u32()
        self.rooms = []
        for _ in range(r.u16()):
            off = r.o
            room = trlev.read_room(r, ver)
            room.off = off
            room.size = r.o-off
            self.rooms.append(room)
        n = r.u32()
        self.fd = r.o
        self.words = list(r.unpack(f'{n}H'))
        self.end = r.o


class Plan:
    def __init__(self):
        self.ops = bytearray()
        self.new = bytearray()

    def op(self, fmt, *values):
        if self.new:
            self.ops += struct.pack('<BI', 1, len(self.new))+self.new
            self.new.clear()
        self.ops += struct.pack('<'+fmt, *values)

    def add(self, fmt, *values):
        self.new += struct.pack('<'+fmt, *values)

    def select(self, source):
        self.op('BB', 2, source)

    def copy(self, off, size):
        if size:
            self.op('BII', 3, off, size)

    def axis(self, off, width, delta, flip=False):
        if delta or flip:
            self.op('BIBBi', 4, off, width, int(flip), delta)
        else:
            self.copy(off, width)

    def field(self, off, fmt, old, new):
        if old == new:
            self.copy(off, struct.calcsize('<'+fmt))
        else:
            self.add(fmt, new)  # new destination slot, dimensions or sector edit

    def finish(self, length, magic=b'RMS1'):
        self.op('B', 0)
        return struct.pack('<4sI', magic, length)+self.ops


def gate_vertex(plan, src, v):
    """The two gate leaves swing in opposite directions around their hinges."""
    gate_x = country.GATE_X-src.x-build_home.DX
    for hinge, left in ((country.GATE_Z0, True), (country.GATE_Z1, False)):
        gate_z = hinge-src.z-build_home.DZ
        for j, (x, y, z, light) in enumerate(src.verts):
            if x != gate_x or (gate_x+(z-gate_z if left else gate_z-z), y, gate_z, light) != v:
                continue
            at = src.off+22+j*12
            plan.axis(at+4, 2, gate_x+(-gate_z if left else gate_z), not left)
            plan.copy(at+2, 2)
            plan.axis(at, 2, gate_z+(gate_x if left else -gate_x), left)
            plan.copy(at+6, 2)
            return
    raise ValueError('unknown swung gate vertex')


def vertices(plan, src, dst, idx, level):
    off = src.off+22
    stride = 8 if level == 0 else 12
    width, depth = src.nx*1024, src.nz*1024
    # The forecourt was cropped and compacted. Its retained vertices need
    # individual source indices and the gate reuses the same TR2 vertices.
    if idx == 77:
        for v in dst.verts[:165]:
            plan.copy(off+src.verts.index(v)*stride, 8)
        for v in dst.verts[165:197]:
            gate_vertex(plan, src, v)
        count = 197
    else:
        original = src.verts
        if level == 2:
            original = [(width-x, y+wallport.DY, depth-z, light) for x, y, z, light in src.verts]
        count = len(original)
        require(dst.verts[:count] == original, f'unexpected vertex edits in room {idx}')
        if level == 0:
            plan.copy(off, count*8)
        elif count:
            # Strip TR2 attributes and secondary lighting. Turn the Wall in XZ.
            plan.op('BIHiii', 7, off, count, width if level == 2 else 0,
                    wallport.DY if level == 2 else 0, depth if level == 2 else 0)
    extra = dst.verts[count:]
    require(not extra or idx in EXTENSIONS, f'unknown geometry in room {idx}')
    for v in extra:
        plan.add('hhhh', *v)
    return off+stride*len(src.verts)


def faces(plan, off, src, dst, idx, n):
    size = (n+1)*2
    plan.field(off, 'H', len(src), len(dst))
    off += 2
    index = {f[:-1]: k for k, f in enumerate(src)}
    for face in dst:
        k = index.get(face[:-1])
        if k is None:
            # Fresh or renumbered indices into this room's vertex array.
            require(idx in EXTENSIONS, f'unknown faces in room {idx}')
            plan.add(f'{n+1}H', *face)
        else:
            at = off+k*size
            if src[k][-1] == face[-1]:
                plan.copy(at, size)
            else:
                plan.copy(at, size-2)
                plan.add('H', face[-1])  # generated object texture slot
    return off+len(src)*size


def portals(plan, off, src, dst, idx, turned):
    plan.field(off, 'H', len(src.portals), len(dst.portals))
    off += 2

    def converted(v):
        x, y, z = v
        if turned:
            return src.nx*1024-x, y+wallport.DY, src.nz*1024-z
        if idx in (76, 77):
            return min(x, country.CUT_X-src.x-build_home.DX), y, z
        return v

    planes = [[converted(v) for v in p['verts']] for p in src.portals]
    for p in dst.portals:
        if p['verts'] not in planes:
            require(p['room'] >= 78 or idx in (10, 11, 60), f'unexpected portal in {idx}')
            plan.add('Hhhh', p['room'], *p['normal'])
            for v in p['verts']:
                plan.add('hhh', *v)
            continue
        k = planes.index(p['verts'])
        old = src.portals[k]
        at = off+32*k
        plan.field(at, 'H', old['room'], p['room'])
        for j, (a, b) in enumerate(zip(old['normal'], p['normal'])):
            if turned and j != 1 and b == -a:
                plan.axis(at+2+2*j, 2, 0, True)
            else:
                plan.field(at+2+2*j, 'h', a, b)
        for j, v in enumerate(old['verts']):
            pos = at+8+6*j
            if turned:
                plan.axis(pos, 2, src.nx*1024, True)
                plan.axis(pos+2, 2, wallport.DY)
                plan.axis(pos+4, 2, src.nz*1024, True)
            elif v != converted(v):
                plan.add('h', converted(v)[0])
                plan.copy(pos+2, 4)
            else:
                plan.copy(pos, 6)
    return off+32*len(src.portals)


def sectors(plan, off, src, dst, turned):
    plan.field(off, 'H', src.nz, dst.nz)
    plan.field(off+2, 'H', src.nx, dst.nx)
    off += 4
    for j, cell in enumerate(dst.sectors):
        k = len(src.sectors)-1-j if turned else j
        old = src.sectors[k]
        pos = off+k*8
        if old == cell:
            plan.copy(pos, 8)
            continue
        for at, fmt, a, b in zip((0, 2, 4, 5, 6, 7), 'HHBbBb', old, cell):
            if turned and fmt == 'b' and a != -127 and b == a+wallport.DY//256:
                plan.axis(pos+at, 1, wallport.DY//256)
            else:
                plan.field(pos+at, fmt, a, b)
    return off+8*len(src.sectors)


def room(plan, src, dst, idx, level):
    turned = level == 2
    dx = (0, build_home.DX, wallport.WX*1024)[level]
    dz = (0, build_home.DZ, wallport.WZ*1024)[level]
    dy = wallport.DY if turned else 0
    off = src.off
    plan.axis(off, 4, dx-(src.nx*1024 if turned else 0), turned)
    plan.axis(off+4, 4, dz-(src.nz*1024 if turned else 0), turned)
    plan.axis(off+8, 4, dy)
    plan.axis(off+12, 4, dy)
    require(not src.sprites and not dst.sprites, 'unsupported room sprites')
    plan.add('IH', 4+4*len(dst.verts)+5*len(dst.quads)+4*len(dst.tris), len(dst.verts))
    off = vertices(plan, src, dst, idx, level)
    off = faces(plan, off, src.quads, dst.quads, idx, 4)
    off = faces(plan, off, src.tris, dst.tris, idx, 3)
    plan.copy(off, 2)
    off = portals(plan, off+2, src, dst, idx, turned)
    off = sectors(plan, off, src, dst, turned)
    plan.copy(off, 2)  # ambient
    off += 6 if level else 2

    def position(item):
        x, y, z = item[:3]
        return dx+(-x if turned else x), dy+y, dz+(-z if turned else z)

    def transform(pos):
        plan.axis(pos, 4, dx, turned)
        plan.axis(pos+4, 4, dy)
        plan.axis(pos+8, 4, dz, turned)

    stride = 24 if level else 18
    plan.field(off, 'H', len(src.lights), len(dst.lights))
    off += 2
    lights = [position(t)+(t[3], t[5 if level else 4]) for t in src.lights]
    for lamp in dst.lights:
        pos = off+lights.index(lamp)*stride
        transform(pos)
        plan.copy(pos+12, 2)
        plan.copy(pos+(16 if level else 14), 4)
    off += stride*len(src.lights)
    stride = 20 if level else 18
    plan.field(off, 'H', len(src.statics), len(dst.statics))
    off += 2
    statics = [position(t)+t[3:5] for t in src.statics]
    for mesh in dst.statics:
        k = statics.index(mesh[:5])
        pos = off+k*stride
        transform(pos)
        plan.copy(pos+12, 4)
        plan.field(pos+stride-2, 'H', src.statics[k][-1], mesh[-1])
    off += stride*len(src.statics)
    require(off+4 == src.off+src.size, 'record length')
    plan.field(off, 'h', src.alt, dst.alt)
    if level:
        plan.op('BI', 5, off+2)  # convert TR2 water and weather flags
    else:
        plan.copy(off+2, 2)


def imported_floor(src, ids, first, turned):
    """Replay build_home.fd_append and wallport.room, including sealed doors."""
    chunks = Plan()
    expected = []
    rooms = {k: first+j for j, k in enumerate(ids)}
    for k in ids:
        cells = src.rooms[k].sectors
        for cell in (reversed(cells) if turned else cells):
            i = cell[0]
            keep = []
            for word, data in build_home.fd_parse(src.words, i):
                f = word & 31
                addr = src.fd+i*2
                i += 1+len(data)
                if f == 1:
                    dest = rooms.get(data[0], None if turned else build_home.HOUSE.get(data[0]))
                    if dest is None:
                        keep.clear()
                        break
                    data = [dest]
                elif turned and f in (2, 3):
                    data = [wallport.flip_tilt(data[0])]
                elif f not in (2, 3, 5):
                    continue
                keep.append((addr, f if turned else word, data))
            build_home.fd_append(expected, [(w, d) for _, w, d in keep])
            for j, (addr, word, data) in enumerate(keep):
                chunks.op('BIBB', 6, addr, int(turned), int(j+1 == len(keep)))
                if word & 31 == 1:
                    chunks.add('H', data[0])
                elif data:
                    if turned:  # negate the X and Z slopes independently
                        chunks.axis(addr+2, 1, 0, True)
                        chunks.axis(addr+3, 1, 0, True)
                    else:
                        chunks.copy(addr+2, 2)
    return expected, chunks


def floor(plan, levels, dst):
    base = levels[0]
    plan.add('I', len(dst.words))
    require(dst.words[:len(base.words)] == base.words, 'stock floor altered')
    plan.select(0)
    plan.copy(base.fd, len(base.words)*2)
    cursor = len(base.words)
    for slot, ids, first in ((1, build_home.EX, 19), (2, wallport.SET, 106)):
        expected, chunks = imported_floor(levels[slot], ids, first, slot == 2)
        # The two runs are contiguous, with new TRR triggers between and after.
        start = min(s[0] for s in dst.rooms[first].sectors if s[0])
        require(start >= cursor and dst.words[start:start+len(expected)] == expected,
                'imported floor changed')
        plan.add(f'{start-cursor}H', *dst.words[cursor:start])
        plan.select(slot)
        plan.ops += chunks.ops
        plan.new += chunks.new
        cursor = start+len(expected)
    plan.add(f'{len(dst.words)-cursor}H', *dst.words[cursor:])


def recipe(game, stock, target, source, payload):
    inputs = tuple(source(s) for s in (GYM, ASSAULT, WALL))
    levels = [Level(stock/'GYM.PHD'), Level(game/ASSAULT), Level(game/WALL)]
    dst = Level(target/'DATA/GYM.PHD')
    require((len(levels[0].rooms), len(build_home.EX), len(wallport.SET), len(dst.rooms))
            == (19, 59, 13, 200), 'unexpected layout')
    plan = Plan()
    plan.select(0)
    plan.copy(levels[0].start, 4)
    plan.add('H', len(dst.rooms))
    for i, record in enumerate(dst.rooms):
        if i < 19:
            slot, k = 0, i
        elif i < 78:
            slot, k = 1, build_home.EX[i-19]
        elif 106 <= i < 119:
            slot, k = 2, wallport.SET[i-106]
        else:
            # TRR's own park, town, coast, tunnel, countryside and roads.
            plan.new += trlev.write_room_tr1(record)
            continue
        plan.select(slot)
        room(plan, levels[slot].rooms[k], record, i, slot)
    floor(plan, levels, dst)
    size = dst.end-dst.start
    item = payload(plan.finish(size))
    return dst.start, size, f'rooms {inputs[0]} {inputs[1]} {inputs[2]} {item}'
