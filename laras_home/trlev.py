"""Reader / writer for Tomb Raider 1-3 level files (TR1 .PHD v0x20, TR2 .TR2 v0x2D, TR3 .TR2 v0xFF080038/0xFF180038)
as shipped in Tomb Raider I-III Remastered.

Every section is kept: arrays we do not edit stay as raw bytes, so write_tr1() of an unmodified TR1 level gives the
same file back byte for byte (checked by selftest()).
"""
import os
import struct

TR1, TR2, TR3 = 1, 2, 3


class R:
    def __init__(self, b, o=0):
        self.b, self.o = b, o

    def u8(self):
        v = self.b[self.o]; self.o += 1; return v

    def i8(self):
        v = struct.unpack_from('<b', self.b, self.o)[0]; self.o += 1; return v

    def u16(self):
        v = struct.unpack_from('<H', self.b, self.o)[0]; self.o += 2; return v

    def i16(self):
        v = struct.unpack_from('<h', self.b, self.o)[0]; self.o += 2; return v

    def u32(self):
        v = struct.unpack_from('<I', self.b, self.o)[0]; self.o += 4; return v

    def i32(self):
        v = struct.unpack_from('<i', self.b, self.o)[0]; self.o += 4; return v

    def raw(self, n):
        v = self.b[self.o:self.o + n]; self.o += n; return bytes(v)

    def arr32(self, size):
        """u32 count + count*size bytes -> (count, bytes)"""
        n = self.u32()
        return n, self.raw(n * size)

    def unpack(self, fmt):
        v = struct.unpack_from('<' + fmt, self.b, self.o)
        self.o += struct.calcsize('<' + fmt)
        return v


class Room:
    pass


def read_room(r, ver):
    rm = Room()
    rm.x, rm.z, rm.yb, rm.yt = r.unpack('iiii')
    nw = r.u32()
    end = r.o + nw * 2
    nv = r.i16()
    if ver == TR1:
        rm.verts = [r.unpack('hhhh') for _ in range(nv)]             # x y z light
        rm.vattr = [0] * nv
        rm.vlight2 = [v[3] for v in rm.verts]
    else:
        vv = [r.unpack('hhhhHh') for _ in range(nv)]                # x y z light attr light2|colour
        rm.verts = [v[:4] for v in vv]
        rm.vattr = [v[4] for v in vv]
        rm.vlight2 = [v[5] for v in vv]
    rm.quads = [r.unpack('HHHHH') for _ in range(r.i16())]           # v0..v3, tex
    rm.tris = [r.unpack('HHHH') for _ in range(r.i16())]             # v0..v2, tex
    rm.sprites = [r.unpack('hh') for _ in range(r.i16())]
    assert r.o == end, (r.o, end)
    rm.portals = []
    for _ in range(r.u16()):
        p = r.unpack('Hhhh' + 'hhh' * 4)
        rm.portals.append(dict(room=p[0], normal=p[1:4], verts=[p[4 + 3 * k:7 + 3 * k] for k in range(4)]))
    rm.nz, rm.nx = r.u16(), r.u16()
    rm.sectors = [list(r.unpack('HHBbBb')) for _ in range(rm.nz * rm.nx)]   # fd, box, below, floor, above, ceil
    if ver == TR1:
        rm.ambient = r.i16()
        rm.ambient2 = rm.ambient
        rm.lightmode = 0
        rm.lights = [r.unpack('iiiHI') for _ in range(r.u16())]      # x y z intensity fade
        rm.statics = [r.unpack('iiiHHH') for _ in range(r.u16())]    # x y z rot intensity mesh
    elif ver == TR2:
        rm.ambient, rm.ambient2, rm.lightmode = r.unpack('hhh')
        rm.lights = [r.unpack('iiiHHII') for _ in range(r.u16())]    # x y z i1 i2 fade1 fade2
        rm.statics = [r.unpack('iiiHHHH') for _ in range(r.u16())]   # x y z rot i1 i2 mesh
    else:
        rm.ambient, rm.ambient2 = r.unpack('hh')
        rm.lightmode = 0
        rm.lights = [r.unpack('iiiBBBBII') for _ in range(r.u16())]  # x y z r g b pad intensity fade
        rm.statics = [r.unpack('iiiHHHH') for _ in range(r.u16())]   # x y z rot colour unused mesh
    rm.alt, rm.flags = r.unpack('hh')
    if ver == TR3:
        rm.water_scheme, rm.reverb, rm.filler = r.unpack('BBB')
    return rm


def write_room_tr1(rm):
    out = bytearray()
    out += struct.pack('<iiii', rm.x, rm.z, rm.yb, rm.yt)
    d = bytearray()
    d += struct.pack('<h', len(rm.verts))
    for v in rm.verts:
        d += struct.pack('<hhhh', *v[:4])
    d += struct.pack('<h', len(rm.quads))
    for q in rm.quads:
        d += struct.pack('<HHHHH', *q)
    d += struct.pack('<h', len(rm.tris))
    for t in rm.tris:
        d += struct.pack('<HHHH', *t)
    d += struct.pack('<h', len(rm.sprites))
    for s in rm.sprites:
        d += struct.pack('<hh', *s)
    out += struct.pack('<I', len(d) // 2) + d
    out += struct.pack('<H', len(rm.portals))
    for p in rm.portals:
        out += struct.pack('<Hhhh', p['room'], *p['normal'])
        for v in p['verts']:
            out += struct.pack('<hhh', *v)
    out += struct.pack('<HH', rm.nz, rm.nx)
    for s in rm.sectors:
        out += struct.pack('<HHBbBb', *s)
    out += struct.pack('<h', rm.ambient)
    out += struct.pack('<H', len(rm.lights))
    for l in rm.lights:
        out += struct.pack('<iiiHI', *l)
    out += struct.pack('<H', len(rm.statics))
    for s in rm.statics:
        out += struct.pack('<iiiHHH', *s)
    out += struct.pack('<hh', rm.alt, rm.flags)
    return bytes(out)


class Level:
    pass


def read_level(path):
    with open(path, 'rb') as stream:
        b = stream.read()
    r = R(b)
    L = Level()
    L.path = path
    v = r.u32()
    L.version = v
    if v == 0x20:
        L.ver = TR1
    elif v == 0x2D:
        L.ver = TR2
    elif v in (0xFF080038, 0xFF180038):
        L.ver = TR3
    else:
        raise ValueError(hex(v))
    if L.ver != TR1:
        L.pal8 = r.raw(768)
        L.pal16 = r.raw(1024)
    L.ntiles = r.u32()
    L.tiles8 = [r.raw(65536) for _ in range(L.ntiles)]
    if L.ver != TR1:
        L.tiles16 = [r.raw(131072) for _ in range(L.ntiles)]
    L.unused = r.u32()
    L.rooms = [read_room(r, L.ver) for _ in range(r.u16())]
    n = r.u32(); L.floordata = list(struct.unpack_from('<%dH' % n, b, r.o)); r.o += 2 * n
    L.meshdata = r.arr32(2)
    L.meshptrs = r.arr32(4)
    L.anims = r.arr32(32)
    L.statechanges = r.arr32(6)
    L.dispatches = r.arr32(8)
    L.commands = r.arr32(2)
    L.meshtrees = r.arr32(4)
    L.frames = r.arr32(2)
    L.moveables = r.arr32(18)
    n = r.u32()
    L.staticmeshes = [r.unpack('IHhhhhhhhhhhhhH') for _ in range(n)]   # id mesh vis(6) col(6) flags
    if L.ver != TR3:
        L.objtex = read_objtex(r)
    L.spritetex = r.arr32(16)
    L.spriteseq = r.arr32(8)
    if L.ver == TR1:
        pass
    L.cameras = r.arr32(16)
    L.soundsrc = r.arr32(16)
    n = r.u32()
    if L.ver == TR1:
        L.boxes = [r.unpack('iiiihH') for _ in range(n)]   # zmin zmax xmin xmax floor overlap
    else:
        L.boxes = [r.unpack('BBBBhH') for _ in range(n)]
    n = r.u32(); L.overlaps = list(struct.unpack_from('<%dH' % n, b, r.o)); r.o += 2 * n
    nz = 6 if L.ver == TR1 else 10
    L.zones = [list(struct.unpack_from('<%dH' % len(L.boxes), b, r.o + k * 2 * len(L.boxes))) for k in range(nz)]
    r.o += nz * 2 * len(L.boxes)
    n = r.u32(); L.animtex = list(struct.unpack_from('<%dH' % n, b, r.o)); r.o += 2 * n
    if L.ver == TR3:
        L.objtex = read_objtex(r)
    n = r.u32()
    if L.ver == TR1:
        L.items = [list(r.unpack('hhiiihhH')) for _ in range(n)]   # type room x y z angle intensity flags
    else:
        L.items = [list(r.unpack('hhiiihhhH')) for _ in range(n)]  # type room x y z angle i1 i2 flags
    L.lighttable = r.raw(8192)
    if L.ver == TR1:
        L.palette = r.raw(768)
    n = r.u16(); L.cine = (n, r.raw(n * 16))
    n = r.u16(); L.demo = (n, r.raw(n))
    L.soundmap = r.raw(256 * 2 if L.ver == TR1 else 370 * 2)
    L.sounddetails = r.arr32(8)
    if L.ver == TR1:
        L.samples = r.arr32(1)
    L.sampleidx = r.arr32(4)
    L.tail = b[r.o:]
    return L


def read_objtex(r):
    n = r.u32()
    out = []
    for _ in range(n):
        attr, tile = r.u16(), r.u16()
        uv = [r.unpack('BBBB') for _ in range(4)]
        out.append([attr, tile, uv])
    return out


def write_objtex(ot):
    out = bytearray(struct.pack('<I', len(ot)))
    for attr, tile, uv in ot:
        out += struct.pack('<HH', attr, tile)
        for c in uv:
            out += struct.pack('<BBBB', *c)
    return bytes(out)


def a32(t):
    n, raw = t
    return struct.pack('<I', n) + raw


def write_tr1(L):
    assert L.ver == TR1
    o = bytearray()
    o += struct.pack('<I', L.version)
    o += struct.pack('<I', len(L.tiles8))
    for t in L.tiles8:
        assert len(t) == 65536
        o += t
    o += struct.pack('<I', L.unused)
    o += struct.pack('<H', len(L.rooms))
    for rm in L.rooms:
        o += write_room_tr1(rm)
    o += struct.pack('<I', len(L.floordata)) + struct.pack('<%dH' % len(L.floordata), *L.floordata)
    for t in (L.meshdata, L.meshptrs, L.anims, L.statechanges, L.dispatches, L.commands, L.meshtrees, L.frames,
              L.moveables):
        o += a32(t)
    o += struct.pack('<I', len(L.staticmeshes))
    for s in L.staticmeshes:
        o += struct.pack('<IHhhhhhhhhhhhhH', *s)
    o += write_objtex(L.objtex)
    o += a32(L.spritetex) + a32(L.spriteseq) + a32(L.cameras) + a32(L.soundsrc)
    o += struct.pack('<I', len(L.boxes))
    for bx in L.boxes:
        o += struct.pack('<iiiihH', *bx)
    o += struct.pack('<I', len(L.overlaps)) + struct.pack('<%dH' % len(L.overlaps), *L.overlaps)
    for z in L.zones:
        assert len(z) == len(L.boxes)
        o += struct.pack('<%dH' % len(z), *z)
    o += struct.pack('<I', len(L.animtex)) + struct.pack('<%dH' % len(L.animtex), *L.animtex)
    o += struct.pack('<I', len(L.items))
    for it in L.items:
        o += struct.pack('<hhiiihhH', *it)
    o += L.lighttable + L.palette
    o += struct.pack('<H', L.cine[0]) + L.cine[1]
    o += struct.pack('<H', L.demo[0]) + L.demo[1]
    o += L.soundmap + a32(L.sounddetails) + a32(L.samples) + a32(L.sampleidx) + L.tail
    return bytes(o)


def read_tex(path):
    raw = open(path, 'rb').read()
    w = list(struct.unpack('<%dH' % (len(raw) // 2), raw))
    n = w[0]
    return w[1:1 + n], w[1 + n:]


def write_tex(ids, layers):
    return struct.pack('<H', len(ids)) + struct.pack('<%dH' % len(ids), *ids) + \
        struct.pack('<%dH' % len(layers), *layers)


GAME = os.environ.get('TR123_GAME') or r'C:\Program Files (x86)\Steam\steamapps\common\Tomb Raider I-III Remastered'   # the game folder (build.ps1 reads TR123_GAME too)


def selftest():
    import os
    p = os.path.join(GAME, '1', 'DATA', 'GYM.PHD')
    L = read_level(p)
    out = write_tr1(L)
    assert out == open(p, 'rb').read(), 'round trip differs'
    print('GYM round trip ok;', len(L.rooms), 'rooms', len(L.tiles8), 'tiles', len(L.objtex), 'objtex')


if __name__ == '__main__':
    selftest()
