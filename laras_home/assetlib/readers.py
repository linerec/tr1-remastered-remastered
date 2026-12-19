"""Complete binary and text readers/writers for Tomb Raider I-III and I-III Remastered.

Supports byte-exact round trips for:
- TR1 classic levels (.PHD, version 0x20)
- TR2 classic levels (.TR2, version 0x2D)
- TR3 classic levels (.TR2, versions 0xFF080038 / 0xFF180038)
- Remastered animation packs (.PDP, all three games)
- Remastered slot-to-TRM bindings (.MAP, all three games)
- Remastered fallback texture tables (.TEX, all three games)
- Remastered HD room geometry (.TRG v3, all three games, with TRR wide_tex 2047-layer support)
- Remastered HD models (.TRM v2, including multi-shader, embedded bone blocks, and 30-byte float-UV _HD.TRM)
- Companion DDS texture loading via Pillow, plus GYM.MOT / GYM.DRV metadata helpers.
"""
from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path
import struct
from typing import Any

import numpy as np

TR1, TR2, TR3 = 1, 2, 3

ANIM_STRUCT = struct.Struct('<IBBHiiHHHHHHHH')   # 32 bytes
MOV_STRUCT = struct.Struct('<IHHIIH')            # 18 bytes
SC_STRUCT = struct.Struct('<HHH')                # 6 bytes
DISP_STRUCT = struct.Struct('<hhhh')             # 8 bytes
STATIC_STRUCT = struct.Struct('<IHhhhhhhhhhhhhH')  # 32 bytes
TRG_REC44 = struct.Struct('<i4f6i')              # 44 bytes

PDP_ARRAYS = (
    ('anims', 32),
    ('statechanges', 6),
    ('dispatches', 8),
    ('commands', 2),
    ('meshtrees', 4),
    ('frames', 2),
    ('moveables', 18),
)

CMD_NOPS = {
    1: 3,  # SetPosition(dx, dy, dz)
    2: 2,  # JumpVelocity(vy, vz)
    3: 0,  # EmptyHands
    4: 0,  # Kill
    5: 2,  # PlaySound(frame, sound_and_flags)
    6: 2,  # FlipEffect(frame, effect_and_flags)
}

# TRG wide_tex layer encoding (see vintegrate/src/wide_tex.h & laras_home/trg.py)
TRG_MAX_IDS = 2047
TRG_ENGINE_IDS = 4
TRG_LAYER_PARAMS = {
    3: (1,), 10: (1,), 11: (1,), 12: (1,), 14: (1,), 17: (1,), 19: (1,),
    13: (1, 2, 3), 20: (1, 2),
}
TRG_VDT = np.dtype([('p', '<i2', 4), ('n', '<u2', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
TRG_DISK_DT = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])


# ---------------------------------------------------------------------------
# Binary reader helper
# ---------------------------------------------------------------------------

class BinReader:
    __slots__ = ('b', 'o')

    def __init__(self, b: bytes, o: int = 0):
        self.b = b
        self.o = o

    def u8(self) -> int:
        v = self.b[self.o]
        self.o += 1
        return v

    def u16(self) -> int:
        v = struct.unpack_from('<H', self.b, self.o)[0]
        self.o += 2
        return v

    def i16(self) -> int:
        v = struct.unpack_from('<h', self.b, self.o)[0]
        self.o += 2
        return v

    def u32(self) -> int:
        v = struct.unpack_from('<I', self.b, self.o)[0]
        self.o += 4
        return v

    def i32(self) -> int:
        v = struct.unpack_from('<i', self.b, self.o)[0]
        self.o += 4
        return v

    def raw(self, n: int) -> bytes:
        v = self.b[self.o:self.o + n]
        self.o += n
        return bytes(v)

    def arr32(self, elem_size: int) -> tuple[int, bytes]:
        n = self.u32()
        return n, self.raw(n * elem_size)

    def unpack(self, fmt: str) -> tuple[Any, ...]:
        v = struct.unpack_from('<' + fmt, self.b, self.o)
        self.o += struct.calcsize('<' + fmt)
        return v


def _pack_arr32(t: tuple[int, bytes]) -> bytes:
    return struct.pack('<I', t[0]) + t[1]


# ---------------------------------------------------------------------------
# Classic TR1 (.PHD) / TR2 (.TR2) / TR3 (.TR2) Level structures
# ---------------------------------------------------------------------------

@dataclass
class Room:
    x: int
    z: int
    yb: int
    yt: int
    verts: list[tuple[int, int, int, int]]       # (x, y, z, light1)
    vattr: list[int]                              # TR2/TR3 vertex attributes (0 for TR1)
    vlight2: list[int]                            # TR2/TR3 second light / RGB555 colour
    quads: list[tuple[int, int, int, int, int]]   # (v0, v1, v2, v3, tex)
    tris: list[tuple[int, int, int, int]]         # (v0, v1, v2, tex)
    sprites: list[tuple[int, int]]                # (vertex_idx, sprite_tex_idx)
    portals: list[dict[str, Any]]
    nz: int
    nx: int
    sectors: list[list[int]]                      # [fd, box, below, floor, above, ceil]
    ambient: int
    ambient2: int
    lightmode: int
    lights: list[tuple[int, ...]]
    statics: list[tuple[int, ...]]
    alt: int
    flags: int
    water_scheme: int = 0
    reverb: int = 0
    filler: int = 0


@dataclass
class Level:
    path: str
    version: int
    ver: int                                      # TR1=1, TR2=2, TR3=3
    tiles8: list[bytes]
    unused: int
    rooms: list[Room]
    floordata: list[int]
    meshdata: tuple[int, bytes]
    meshptrs: tuple[int, bytes]
    anims: tuple[int, bytes]
    statechanges: tuple[int, bytes]
    dispatches: tuple[int, bytes]
    commands: tuple[int, bytes]
    meshtrees: tuple[int, bytes]
    frames: tuple[int, bytes]
    moveables: tuple[int, bytes]
    staticmeshes: list[tuple[int, ...]]           # (id, mesh, vis[6], col[6], flags)
    objtex: list[list[Any]]                       # [attr, tile, [(xu,x,yv,y)*4]]
    spritetex: tuple[int, bytes]
    spriteseq: tuple[int, bytes]
    cameras: tuple[int, bytes]
    soundsrc: tuple[int, bytes]
    boxes: list[tuple[int, ...]]
    overlaps: list[int]
    zones: list[list[int]]
    animtex: list[int]
    items: list[list[int]]
    lighttable: bytes
    palette: bytes                                # 768 bytes (TR1 tail palette; TR2/3 pal8)
    cine: tuple[int, bytes]
    demo: tuple[int, bytes]
    soundmap: bytes
    sounddetails: tuple[int, bytes]
    samples: tuple[int, bytes]                    # TR1 only (empty for TR2/3)
    sampleidx: tuple[int, bytes]
    tail: bytes = b''
    pal16: bytes = b''                            # 1024 bytes (TR2/3 only)
    tiles16: list[bytes] = field(default_factory=list)  # TR2/3 only (131072 B each)

    @property
    def ntiles(self) -> int:
        return len(self.tiles8)

    @property
    def pal8(self) -> bytes:
        return self.palette

    def palette_rgb(self) -> np.ndarray:
        """Return (256, 3) uint8 RGB palette scaled from 6-bit VGA."""
        raw = np.frombuffer(self.palette, np.uint8).reshape(256, 3).astype(np.int32)
        return np.clip(raw * 4, 0, 255).astype(np.uint8)

    def palette16_rgb(self) -> np.ndarray:
        """Return (256, 3) uint8 RGB from TR2/TR3 16-bit palette (RGBA8 stored in pal16), fallback to pal8."""
        if len(self.pal16) == 1024:
            raw = np.frombuffer(self.pal16, np.uint8).reshape(256, 4)
            return raw[:, :3].copy()
        return self.palette_rgb()

    def tile_rgba(self, tile_idx: int) -> np.ndarray:
        """Decode a classic texture page to (256, 256, 4) uint8 RGBA."""
        if self.ver != TR1 and tile_idx < len(self.tiles16):
            px = np.frombuffer(self.tiles16[tile_idx], '<u2').reshape(256, 256)
            a = ((px >> 15) * 255).astype(np.uint8)
            r = (((px >> 10) & 31) * 255 // 31).astype(np.uint8)
            g = (((px >> 5) & 31) * 255 // 31).astype(np.uint8)
            b = ((px & 31) * 255 // 31).astype(np.uint8)
            return np.stack([r, g, b, a], axis=-1)
        idx = np.frombuffer(self.tiles8[tile_idx], np.uint8).reshape(256, 256)
        pal = self.palette_rgb()
        rgb = pal[idx]
        a = np.where(idx == 0, 0, 255).astype(np.uint8)
        return np.concatenate([rgb, a[..., None]], axis=-1)


def _read_room(r: BinReader, ver: int) -> Room:
    x, z, yb, yt = r.unpack('iiii')
    nw = r.u32()
    end = r.o + nw * 2
    nv = r.i16()
    if ver == TR1:
        verts = [r.unpack('hhhh') for _ in range(nv)]
        vattr = [0] * nv
        vlight2 = [v[3] for v in verts]
    else:
        vv = [r.unpack('hhhhHh') for _ in range(nv)]
        verts = [v[:4] for v in vv]
        vattr = [v[4] for v in vv]
        vlight2 = [v[5] for v in vv]
    quads = [r.unpack('HHHHH') for _ in range(r.i16())]
    tris = [r.unpack('HHHH') for _ in range(r.i16())]
    sprites = [r.unpack('hh') for _ in range(r.i16())]
    if r.o != end:
        raise ValueError(f'Room geometry end mismatch: {r.o} != {end}')
    portals = []
    for _ in range(r.u16()):
        p = r.unpack('Hhhh' + 'hhh' * 4)
        portals.append({
            'room': p[0],
            'normal': p[1:4],
            'verts': [p[4 + 3 * k:7 + 3 * k] for k in range(4)],
        })
    nz, nx = r.u16(), r.u16()
    sectors = [list(r.unpack('HHBbBb')) for _ in range(nz * nx)]
    water_scheme = reverb = filler = 0
    if ver == TR1:
        ambient = r.i16()
        ambient2 = ambient
        lightmode = 0
        lights = [r.unpack('iiiHI') for _ in range(r.u16())]
        statics = [r.unpack('iiiHHH') for _ in range(r.u16())]
    elif ver == TR2:
        ambient, ambient2, lightmode = r.unpack('hhh')
        lights = [r.unpack('iiiHHII') for _ in range(r.u16())]
        statics = [r.unpack('iiiHHHH') for _ in range(r.u16())]
    else:
        ambient, ambient2 = r.unpack('hh')
        lightmode = 0
        lights = [r.unpack('iiiBBBBII') for _ in range(r.u16())]
        statics = [r.unpack('iiiHHHH') for _ in range(r.u16())]
    alt, flags = r.unpack('hh')
    if ver == TR3:
        water_scheme, reverb, filler = r.unpack('BBB')
    return Room(
        x=x, z=z, yb=yb, yt=yt,
        verts=verts, vattr=vattr, vlight2=vlight2,
        quads=quads, tris=tris, sprites=sprites,
        portals=portals, nz=nz, nx=nx, sectors=sectors,
        ambient=ambient, ambient2=ambient2, lightmode=lightmode,
        lights=lights, statics=statics, alt=alt, flags=flags,
        water_scheme=water_scheme, reverb=reverb, filler=filler,
    )


def _write_room(rm: Room, ver: int) -> bytes:
    out = bytearray()
    out += struct.pack('<iiii', rm.x, rm.z, rm.yb, rm.yt)
    d = bytearray()
    d += struct.pack('<h', len(rm.verts))
    if ver == TR1:
        for v in rm.verts:
            d += struct.pack('<hhhh', *v[:4])
    else:
        for v, va, vl2 in zip(rm.verts, rm.vattr, rm.vlight2):
            d += struct.pack('<hhhhHh', v[0], v[1], v[2], v[3], va, vl2)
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
    if ver == TR1:
        out += struct.pack('<h', rm.ambient)
        out += struct.pack('<H', len(rm.lights))
        for lgt in rm.lights:
            out += struct.pack('<iiiHI', *lgt)
        out += struct.pack('<H', len(rm.statics))
        for st in rm.statics:
            out += struct.pack('<iiiHHH', *st)
    elif ver == TR2:
        out += struct.pack('<hhh', rm.ambient, rm.ambient2, rm.lightmode)
        out += struct.pack('<H', len(rm.lights))
        for lgt in rm.lights:
            out += struct.pack('<iiiHHII', *lgt)
        out += struct.pack('<H', len(rm.statics))
        for st in rm.statics:
            out += struct.pack('<iiiHHHH', *st)
    else:
        out += struct.pack('<hh', rm.ambient, rm.ambient2)
        out += struct.pack('<H', len(rm.lights))
        for lgt in rm.lights:
            out += struct.pack('<iiiBBBBII', *lgt)
        out += struct.pack('<H', len(rm.statics))
        for st in rm.statics:
            out += struct.pack('<iiiHHHH', *st)
    out += struct.pack('<hh', rm.alt, rm.flags)
    if ver == TR3:
        out += struct.pack('<BBB', rm.water_scheme, rm.reverb, rm.filler)
    return bytes(out)


def _read_objtex(r: BinReader) -> list[list[Any]]:
    n = r.u32()
    out = []
    for _ in range(n):
        attr, tile = r.u16(), r.u16()
        uv = [r.unpack('BBBB') for _ in range(4)]
        out.append([attr, tile, uv])
    return out


def _write_objtex(ot: list[list[Any]]) -> bytes:
    out = bytearray(struct.pack('<I', len(ot)))
    for attr, tile, uv in ot:
        out += struct.pack('<HH', attr, tile)
        for c in uv:
            out += struct.pack('<BBBB', *c)
    return bytes(out)


def read_level(path: str | Path) -> Level:
    """Read a TR1 (.PHD), TR2 (.TR2), or TR3 (.TR2) level file."""
    p = Path(path)
    b = p.read_bytes()
    r = BinReader(b)
    v = r.u32()
    if v == 0x20:
        ver = TR1
    elif v == 0x2D:
        ver = TR2
    elif v in (0xFF080038, 0xFF180038):
        ver = TR3
    else:
        raise ValueError(f'Unknown level version {hex(v)} in {p}')
    pal8 = b''
    pal16 = b''
    if ver != TR1:
        pal8 = r.raw(768)
        pal16 = r.raw(1024)
    ntiles = r.u32()
    tiles8 = [r.raw(65536) for _ in range(ntiles)]
    tiles16 = [r.raw(131072) for _ in range(ntiles)] if ver != TR1 else []
    unused = r.u32()
    rooms = [_read_room(r, ver) for _ in range(r.u16())]
    n_fd = r.u32()
    floordata = list(struct.unpack_from(f'<{n_fd}H', b, r.o)) if n_fd else []
    r.o += 2 * n_fd
    meshdata = r.arr32(2)
    meshptrs = r.arr32(4)
    anims = r.arr32(32)
    statechanges = r.arr32(6)
    dispatches = r.arr32(8)
    commands = r.arr32(2)
    meshtrees = r.arr32(4)
    frames = r.arr32(2)
    moveables = r.arr32(18)
    n_sm = r.u32()
    staticmeshes = [r.unpack('IHhhhhhhhhhhhhH') for _ in range(n_sm)]
    objtex = _read_objtex(r) if ver != TR3 else []
    spritetex = r.arr32(16)
    spriteseq = r.arr32(8)
    cameras = r.arr32(16)
    soundsrc = r.arr32(16)
    n_bx = r.u32()
    if ver == TR1:
        boxes = [r.unpack('iiiihH') for _ in range(n_bx)]
    else:
        boxes = [r.unpack('BBBBhH') for _ in range(n_bx)]
    n_ov = r.u32()
    overlaps = list(struct.unpack_from(f'<{n_ov}H', b, r.o)) if n_ov else []
    r.o += 2 * n_ov
    nz = 6 if ver == TR1 else 10
    zones = [
        list(struct.unpack_from(f'<{n_bx}H', b, r.o + k * 2 * n_bx)) if n_bx else []
        for k in range(nz)
    ]
    r.o += nz * 2 * n_bx
    n_at = r.u32()
    animtex = list(struct.unpack_from(f'<{n_at}H', b, r.o)) if n_at else []
    r.o += 2 * n_at
    if ver == TR3:
        objtex = _read_objtex(r)
    n_it = r.u32()
    if ver == TR1:
        items = [list(r.unpack('hhiiihhH')) for _ in range(n_it)]
    else:
        items = [list(r.unpack('hhiiihhhH')) for _ in range(n_it)]
    lighttable = r.raw(8192)
    palette = r.raw(768) if ver == TR1 else pal8
    n_c = r.u16()
    cine = (n_c, r.raw(n_c * 16))
    n_d = r.u16()
    demo = (n_d, r.raw(n_d))
    soundmap = r.raw(256 * 2 if ver == TR1 else 370 * 2)
    sounddetails = r.arr32(8)
    samples = r.arr32(1) if ver == TR1 else (0, b'')
    sampleidx = r.arr32(4)
    tail = b[r.o:]
    return Level(
        path=str(p), version=v, ver=ver, tiles8=tiles8, unused=unused,
        rooms=rooms, floordata=floordata, meshdata=meshdata, meshptrs=meshptrs,
        anims=anims, statechanges=statechanges, dispatches=dispatches,
        commands=commands, meshtrees=meshtrees, frames=frames, moveables=moveables,
        staticmeshes=staticmeshes, objtex=objtex, spritetex=spritetex,
        spriteseq=spriteseq, cameras=cameras, soundsrc=soundsrc, boxes=boxes,
        overlaps=overlaps, zones=zones, animtex=animtex, items=items,
        lighttable=lighttable, palette=palette, cine=cine, demo=demo,
        soundmap=soundmap, sounddetails=sounddetails, samples=samples,
        sampleidx=sampleidx, tail=tail, pal16=pal16, tiles16=tiles16,
    )


def write_level(L: Level) -> bytes:
    """Serialize any TR1 (.PHD), TR2 (.TR2), or TR3 (.TR2) Level byte-for-byte."""
    o = bytearray()
    o += struct.pack('<I', L.version)
    if L.ver != TR1:
        o += L.palette + L.pal16
    o += struct.pack('<I', len(L.tiles8))
    for t in L.tiles8:
        o += t
    if L.ver != TR1:
        for t in L.tiles16:
            o += t
    o += struct.pack('<IH', L.unused, len(L.rooms))
    for rm in L.rooms:
        o += _write_room(rm, L.ver)
    o += struct.pack('<I', len(L.floordata))
    if L.floordata:
        o += struct.pack(f'<{len(L.floordata)}H', *L.floordata)
    for arr in (L.meshdata, L.meshptrs, L.anims, L.statechanges, L.dispatches,
                L.commands, L.meshtrees, L.frames, L.moveables):
        o += _pack_arr32(arr)
    o += struct.pack('<I', len(L.staticmeshes))
    for s in L.staticmeshes:
        o += STATIC_STRUCT.pack(*s)
    if L.ver != TR3:
        o += _write_objtex(L.objtex)
    o += _pack_arr32(L.spritetex) + _pack_arr32(L.spriteseq)
    o += _pack_arr32(L.cameras) + _pack_arr32(L.soundsrc)
    o += struct.pack('<I', len(L.boxes))
    bx_fmt = '<iiiihH' if L.ver == TR1 else '<BBBBhH'
    for bx in L.boxes:
        o += struct.pack(bx_fmt, *bx)
    o += struct.pack('<I', len(L.overlaps))
    if L.overlaps:
        o += struct.pack(f'<{len(L.overlaps)}H', *L.overlaps)
    for z in L.zones:
        if z:
            o += struct.pack(f'<{len(z)}H', *z)
    o += struct.pack('<I', len(L.animtex))
    if L.animtex:
        o += struct.pack(f'<{len(L.animtex)}H', *L.animtex)
    if L.ver == TR3:
        o += _write_objtex(L.objtex)
    o += struct.pack('<I', len(L.items))
    it_fmt = '<hhiiihhH' if L.ver == TR1 else '<hhiiihhhH'
    for it in L.items:
        o += struct.pack(it_fmt, *it)
    o += L.lighttable
    if L.ver == TR1:
        o += L.palette
    o += struct.pack('<H', L.cine[0]) + L.cine[1]
    o += struct.pack('<H', L.demo[0]) + L.demo[1]
    o += L.soundmap + _pack_arr32(L.sounddetails)
    if L.ver == TR1:
        o += _pack_arr32(L.samples)
    o += _pack_arr32(L.sampleidx) + L.tail
    return bytes(o)


# ---------------------------------------------------------------------------
# Classic mesh, sprite, and floordata parsers
# ---------------------------------------------------------------------------

def parse_classic_mesh(md: bytes, off: int) -> dict[str, Any]:
    """Parse one classic TR1/TR2/TR3 mesh from meshdata bytes at byte offset `off`."""
    o = off
    cx, cy, cz, radius = struct.unpack_from('<hhhi', md, o)
    o += 10
    nv = struct.unpack_from('<h', md, o)[0]
    o += 2
    verts = np.frombuffer(md, '<i2', nv * 3, o).reshape(nv, 3).astype(np.float32).copy()
    o += nv * 6
    nn = struct.unpack_from('<h', md, o)[0]
    o += 2
    if nn > 0:
        normals = np.frombuffer(md, '<i2', nn * 3, o).reshape(nn, 3).astype(np.float32).copy()
        nlen = np.linalg.norm(normals, axis=1, keepdims=True)
        normals = np.where(nlen > 1e-6, normals / np.maximum(nlen, 1e-6), 0.0)
        o += nn * 6
        shades = None
    else:
        normals = None
        shades = np.frombuffer(md, '<i2', -nn, o).astype(np.float32).copy()
        o += (-nn) * 2
    parts = {}
    faces = []
    for key, n_idx, size in (('tr', 4, 10), ('tt', 3, 8), ('cr', 4, 10), ('ct', 3, 8)):
        n = struct.unpack_from('<h', md, o)[0]
        parts[key] = (o + 2, n, size)
        o += 2
        for k in range(n):
            w = struct.unpack_from(f'<{n_idx + 1}H', md, o + k * size)
            faces.append((key, w[:n_idx], w[n_idx]))
        o += n * size
    return {
        'center': (cx, cy, cz),
        'radius': radius,
        'verts': verts,
        'normals': normals,
        'shades': shades,
        'faces': faces,
        'parts': parts,
        'start': off,
        'end': o,
    }


def parse_sprites(L: Level) -> tuple[list[dict[str, Any]], list[dict[str, Any]]]:
    """Decode spritetex (16 B each) and spriteseq (8 B each) from a Level."""
    stex = []
    n_st, raw_st = L.spritetex
    for i in range(n_st):
        tile, x, y, w, h, left, top, right, bottom = struct.unpack_from('<HBBHHhhhh', raw_st, i * 16)
        stex.append({
            'index': i,
            'tile': tile,
            'x': x, 'y': y,
            'w': (w >> 8) + 1,
            'h': (h >> 8) + 1,
            'left': left, 'top': top, 'right': right, 'bottom': bottom,
        })
    sseq = []
    n_sq, raw_sq = L.spriteseq
    for i in range(n_sq):
        oid, neg_len, offset = struct.unpack_from('<ihh', raw_sq, i * 8)
        sseq.append({
            'object_id': oid,
            'count': max(1, -neg_len),
            'offset': offset,
        })
    return stex, sseq


def parse_floordata(fd: list[int], idx: int, ver: int = TR1) -> list[tuple[int, list[int]]]:
    """Parse floor data function chain starting at `idx` (supports TR1/TR2/TR3)."""
    out: list[tuple[int, list[int]]] = []
    if idx == 0 or idx >= len(fd):
        return out
    i = idx
    while i < len(fd):
        w = fd[i]
        i += 1
        f = w & 0x1F
        data: list[int] = []
        if f in (1, 2, 3):  # portal, floor tilt, ceiling tilt
            if i < len(fd):
                data = [fd[i]]
                i += 1
        elif f == 4:  # trigger
            if i < len(fd):
                data = [fd[i]]
                i += 1
            while i < len(fd):
                a = fd[i]
                i += 1
                data.append(a)
                act = (a >> 10) & 0xF
                if act in (1, 9) if ver == TR3 else (act == 1):  # camera / flyby has 2nd word
                    if i < len(fd):
                        b2 = fd[i]
                        i += 1
                        data.append(b2)
                        if b2 & 0x8000:
                            break
                elif a & 0x8000:
                    break
        elif f in (7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18) and ver == TR3:
            # TR3 triangulation floors/ceilings (7..18): 1 extra data word for corners
            if i < len(fd):
                data = [fd[i]]
                i += 1
        # f in (5=kill/lava, 6=climb, 19=monkey, 20=minecart_l, 21=minecart_r): 0 extra words
        out.append((w, data))
        if w & 0x8000:
            break
    return out


# ---------------------------------------------------------------------------
# .PDP reader / writer and AnimSet (TR1, TR2, TR3)
# ---------------------------------------------------------------------------

def read_pdp_raw(path: str | Path) -> dict[str, tuple[int, bytes]]:
    b = Path(path).read_bytes()
    o = 0
    P: dict[str, tuple[int, bytes]] = {}
    for name, size in PDP_ARRAYS:
        n = struct.unpack_from('<I', b, o)[0]
        o += 4
        P[name] = (n, b[o:o + n * size])
        o += n * size
    if o != len(b):
        raise ValueError(f'PDP trailing bytes in {path}: parsed {o}, len {len(b)}')
    return P


def write_pdp_raw(P: dict[str, tuple[int, bytes]]) -> bytes:
    return b''.join(struct.pack('<I', P[name][0]) + P[name][1] for name, _ in PDP_ARRAYS)


class AnimSet:
    """Editable 7-array animation bank (compatible with Level or PDP raw dict)."""

    def __init__(self, src: dict[str, tuple[int, bytes]] | Level):
        get = (lambda k: src[k]) if isinstance(src, dict) else (lambda k: getattr(src, k))
        n, raw = get('anims')
        self.anims: list[list[int]] = [list(ANIM_STRUCT.unpack_from(raw, k * 32)) for k in range(n)]
        n, raw = get('statechanges')
        self.sc: list[list[int]] = [list(SC_STRUCT.unpack_from(raw, k * 6)) for k in range(n)]
        n, raw = get('dispatches')
        self.disp: list[list[int]] = [list(DISP_STRUCT.unpack_from(raw, k * 8)) for k in range(n)]
        n, raw = get('commands')
        self.cmds: list[int] = list(struct.unpack_from(f'<{n}h', raw)) if n else []
        n, raw = get('meshtrees')
        self.trees: list[int] = list(struct.unpack_from(f'<{n}i', raw)) if n else []
        n, raw = get('frames')
        self.frames: bytearray = bytearray(raw)
        n, raw = get('moveables')
        self.movs: list[list[int]] = [list(MOV_STRUCT.unpack_from(raw, k * 18)) for k in range(n)]

    def to_raw_dict(self) -> dict[str, tuple[int, bytes]]:
        return {
            'anims': (len(self.anims), b''.join(ANIM_STRUCT.pack(*a) for a in self.anims)),
            'statechanges': (len(self.sc), b''.join(SC_STRUCT.pack(*s) for s in self.sc)),
            'dispatches': (len(self.disp), b''.join(DISP_STRUCT.pack(*d) for d in self.disp)),
            'commands': (len(self.cmds), struct.pack(f'<{len(self.cmds)}h', *self.cmds) if self.cmds else b''),
            'meshtrees': (len(self.trees), struct.pack(f'<{len(self.trees)}i', *self.trees) if self.trees else b''),
            'frames': (len(self.frames) // 2, bytes(self.frames)),
            'moveables': (len(self.movs), b''.join(MOV_STRUCT.pack(*m) for m in self.movs)),
        }

    def store(self, dst: dict[str, tuple[int, bytes]] | Level) -> None:
        arrays = self.to_raw_dict()
        for k, v in arrays.items():
            if isinstance(dst, dict):
                dst[k] = v
            else:
                setattr(dst, k, v)

    def to_pdp_bytes(self) -> bytes:
        return write_pdp_raw(self.to_raw_dict())

    def moveable_by_id(self, oid: int) -> list[int] | None:
        for m in self.movs:
            if m[0] == oid:
                return m
        return None

    def anim_count(self, mov: list[int]) -> int:
        a = mov[5]
        if a == 0xFFFF or a >= len(self.anims):
            return 0
        later = [m[5] for m in self.movs if a < m[5] < len(self.anims) and m[5] != 0xFFFF]
        return (min(later) if later else len(self.anims)) - a

    def mesh_tree_nodes(self, mov: list[int]) -> list[tuple[int, int, int, int]]:
        """Return (flags, dx, dy, dz) for bones 1..nmeshes-1."""
        n = mov[1]
        base = mov[3]
        out = []
        for k in range(max(0, n - 1)):
            p = base + k * 4
            if p + 4 <= len(self.trees):
                out.append((self.trees[p], self.trees[p + 1], self.trees[p + 2], self.trees[p + 3]))
            else:
                out.append((0, 0, 0, 0))
        return out


# ---------------------------------------------------------------------------
# .MAP and .TEX readers / writers
# ---------------------------------------------------------------------------

def read_map(path: str | Path) -> dict[str, str]:
    p = Path(path)
    if not p.exists():
        return {}
    out: dict[str, str] = {}
    for line in p.read_text(encoding='utf-8', errors='replace').splitlines():
        s = line.strip()
        if '=' in s and not s.startswith((';', '#')):
            k, v = s.split('=', 1)
            out[k.strip()] = v.strip()
    return out


def write_map(mapping: dict[str, str]) -> bytes:
    return '\r\n'.join(f'{k}={v}' for k, v in mapping.items()).encode('ascii')


def read_tex(path: str | Path) -> tuple[list[int], list[int]]:
    raw = Path(path).read_bytes()
    w = list(struct.unpack(f'<{len(raw) // 2}H', raw))
    n = w[0]
    return w[1:1 + n], w[1 + n:]


def write_tex(ids: list[int], layers: list[int]) -> bytes:
    return (
        struct.pack('<H', len(ids))
        + (struct.pack(f'<{len(ids)}H', *ids) if ids else b'')
        + (struct.pack(f'<{len(layers)}H', *layers) if layers else b'')
    )


# ---------------------------------------------------------------------------
# .TRG (HD room geometry) reader / writer (TR1, TR2, TR3)
# ---------------------------------------------------------------------------

def read_trg_vertices(blob: bytes) -> np.ndarray:
    """Decode TRG vertex buffer to TRG_VDT (wide u16 layer in n[:, 3])."""
    ni, nv = struct.unpack_from('<II', blob, 0)
    v = np.frombuffer(blob, TRG_DISK_DT, nv, 8 + 4 * ni).astype(TRG_VDT)
    w = v['p'][:, 3]
    wide = w < 0
    if np.any(wide):
        q = -1 - w[wide].astype(np.int32)
        v['n'][wide, 3] += ((q >> 12) << 8).astype(np.uint16)
        w[wide] = (q & 4095) * 8
    return v


def pack_trg_vertices(v: np.ndarray) -> np.ndarray:
    """Pack TRG_VDT vertices into opaque 20-byte disk records with wide_tex encoding."""
    layer, weight = v['n'][:, 3], v['p'][:, 3]
    if np.any(layer > TRG_MAX_IDS) or np.any(weight < 0):
        raise ValueError('Invalid TRG layer or weight')
    if np.any(v['n'][:, :3] > 255):
        raise ValueError('Invalid TRG normal')
    disk = v.astype(TRG_DISK_DT)
    wide = layer > 255
    if np.any(wide):
        hi = layer[wide].astype(np.int32) >> 8
        q = np.minimum(4095, (weight[wide].astype(np.int32) + 4) // 8)
        disk['p'][wide, 3] = -1 - ((hi << 12) | q)
    return disk.view('V20')


def read_trg(path: str | Path) -> dict[str, Any]:
    b = Path(path).read_bytes()
    if b[:4] != b'TRG\x03':
        raise ValueError(f'Unsupported TRG magic {b[:4]!r} in {path}')
    o = 4
    nsec = struct.unpack_from('<I', b, o)[0]
    o += 4
    amb = b[o:o + nsec * 24]
    o += nsec * 24
    glob = struct.unpack_from('<6i', b, o)
    cnt1c = struct.unpack_from('<h', b, o + 24)[0]
    c1 = struct.unpack_from('<b', b, o + 26)[0]
    c2 = struct.unpack_from('<b', b, o + 27)[0]
    o += 28
    rec28 = b[o:o + c1 * 0x28]
    o += c1 * 0x28
    rec7 = b[o:o + c2 * 28]
    o += c2 * 28
    nrooms = struct.unpack_from('<i', b, o)[0]
    o += 4
    rooms = []
    for _ in range(nrooms):
        n44 = struct.unpack_from('<i', b, o)[0]
        o += 4
        r44 = b[o:o + max(n44, 0) * 44]
        o += max(n44, 0) * 44
        flags, pad = struct.unpack_from('<HH', b, o)
        m = struct.unpack_from('<i', b, o + 4)[0]
        o += 8
        r28 = b[o:o + m * 28]
        o += m * 28
        rooms.append({'n44': n44, 'r44': r44, 'flags': flags, 'pad': pad, 'm': m, 'r28': r28})
    nids, idpad = struct.unpack_from('<HH', b, o)
    ids = list(struct.unpack_from(f'<{nids}H', b, o + 4))
    o2 = o + 4 + ((nids + 1) & ~1) * 2
    blob = b[o2:]
    ni, nv = struct.unpack_from('<II', blob, 0)
    if 8 + 4 * ni + 20 * nv != len(blob):
        raise ValueError(f'TRG blob length mismatch in {path}: expected {8 + 4*ni + 20*nv}, got {len(blob)}')
    return {
        'path': str(path),
        'nsec': nsec,
        'amb': amb,
        'glob': glob,
        'cnt1c': cnt1c,
        'c1': c1,
        'c2': c2,
        'rec28': rec28,
        'rec7': rec7,
        'rooms': rooms,
        'idpad': idpad,
        'ids': ids,
        'blob': blob,
        'nidx': ni,
        'nvert': nv,
    }


def write_trg(T: dict[str, Any]) -> bytes:
    o = bytearray(b'TRG\x03')
    if len(T['amb']) != T['nsec'] * 24:
        raise ValueError('TRG ambient cube length mismatch')
    o += struct.pack('<I', T['nsec']) + T['amb']
    o += struct.pack('<6ihbb', *T['glob'], T['cnt1c'], T['c1'], T['c2'])
    o += T['rec28'] + T['rec7']
    o += struct.pack('<i', len(T['rooms']))
    tot28 = 0
    for r in T['rooms']:
        o += struct.pack('<i', r['n44']) + r['r44']
        o += struct.pack('<HHi', r['flags'], r['pad'], r['m']) + r['r28']
        tot28 += r['m']
    if tot28 != T['cnt1c']:
        raise ValueError(f"TRG cnt1c mismatch: {tot28} != {T['cnt1c']}")
    ids = T['ids']
    o += struct.pack('<HH', len(ids), T.get('idpad', 0))
    if ids:
        o += struct.pack(f'<{len(ids)}H', *ids)
    if len(ids) & 1:
        o += b'\x00\x00'
    o += T['blob']
    return bytes(o)


def trg_room_records(T: dict[str, Any], room_idx: int) -> list[tuple[list[Any], np.ndarray, np.ndarray, np.ndarray]]:
    """Return list of (rec44_list, idx_opaque, idx_cutout, idx_blend) for a TRG room."""
    blob = T['blob']
    ni = struct.unpack_from('<I', blob, 0)[0]
    idx = np.frombuffer(blob, '<u4', ni, 8)
    rm = T['rooms'][room_idx]
    out = []
    for k in range(rm['n44']):
        rec = list(TRG_REC44.unpack_from(rm['r44'], k * 44))
        s, c1, c2, c3 = rec[5], rec[6], rec[8], rec[10]
        out.append((
            rec,
            idx[s:s + c1],
            idx[s + c1:s + c1 + c2],
            idx[s + c1 + c2:s + c1 + c2 + c3],
        ))
    return out


# ---------------------------------------------------------------------------
# .TRM (HD item / character model) reader & texture ID remapper
# ---------------------------------------------------------------------------

@dataclass
class TrmModel:
    path: str
    is_dummy: bool
    shaders: list[dict[str, Any]]
    tex_ids: list[int]
    tex_ids_offset: int
    bone_block: bytes
    nbones: int
    indices: np.ndarray            # (ni,) uint16
    positions: np.ndarray          # (nv, 3) float32
    normals: np.ndarray            # (nv, 3) float32
    layers: np.ndarray             # (nv,) uint8 (1-based index into tex_ids, or 0)
    joints: np.ndarray             # (nv, 3) uint8
    weights: np.ndarray            # (nv, 3) uint8
    uvs: np.ndarray                # (nv, 2) float32 in [0, 1]
    vertex_stride: int             # 24 (standard) or 30 (float-UV _HD.TRM)
    raw_bytes: bytes = field(repr=False, default=b'')


def read_trm(path: str | Path) -> TrmModel:
    """Parse any TR1-3 Remastered .TRM file (including DUMMY, multi-shader, bones, 30-byte _HD)."""
    p = Path(path)
    b = p.read_bytes()
    if len(b) < 8 or b[:4] != b'TRM\x02':
        raise ValueError(f'Not a TRM\\x02 file: {p}')
    if len(b) == 24 and b[:8] == b'TRM\x02\x00\x00\x00\x00':
        z0 = np.zeros((0,), np.uint16)
        zf3 = np.zeros((0, 3), np.float32)
        zf2 = np.zeros((0, 2), np.float32)
        zu1 = np.zeros((0,), np.uint8)
        zu3 = np.zeros((0, 3), np.uint8)
        return TrmModel(str(p), True, [], [], 8, b'', 0, z0, zf3, zf3, zu1, zu3, zu3, zf2, 24, b)
    nsh = struct.unpack_from('<I', b, 4)[0]
    o = 8
    shaders = []
    for _ in range(nsh):
        rec = struct.unpack_from('<I4f6I', b, o)
        shaders.append({
            'type': rec[0],
            'params': list(rec[1:5]),
            'idx_ranges': list(rec[5:11]),
        })
        o += 44
    ntex = struct.unpack_from('<I', b, o)[0]
    o += 4
    tex_ids_offset = o
    tex_ids = list(struct.unpack_from(f'<{ntex}H', b, o)) if ntex else []
    o = (o + 2 * ntex + 3) & ~3
    bone_start = o
    nbones = struct.unpack_from('<I', b, o)[0]
    o += 4
    if nbones:
        o += 48 * nbones
        n2 = struct.unpack_from('<I', b, o)[0]
        o += 4 + 8 * n2
        n3 = struct.unpack_from('<I', b, o)[0]
        o += 4 + 4 * n3
        n4 = struct.unpack_from('<H', b, o)[0]
        o += 4 + 48 * n3 * n4
    bone_block = b[bone_start:o]
    ni, nv = struct.unpack_from('<II', b, o)
    o += 8
    indices = np.frombuffer(b, '<u2', ni, o).copy()
    o = (o + ni * 2 + 3) & ~3
    rem = len(b) - o
    if nv == 0:
        stride = 24
        positions = np.zeros((0, 3), np.float32)
        normals = np.zeros((0, 3), np.float32)
        layers = np.zeros((0,), np.uint8)
        joints = np.zeros((0, 3), np.uint8)
        weights = np.zeros((0, 3), np.uint8)
        uvs = np.zeros((0, 2), np.float32)
    elif rem == nv * 24:
        stride = 24
        raw = np.frombuffer(b, np.uint8, nv * 24, o).reshape(nv, 24)
        positions = np.frombuffer(raw[:, :12].tobytes(), '<f4').reshape(nv, 3).copy()
        normals = (raw[:, 12:15].astype(np.float32) - 127.0) / 127.0
        nlen = np.linalg.norm(normals, axis=1, keepdims=True)
        normals = np.where(nlen > 1e-5, normals / np.maximum(nlen, 1e-5), np.array([0.0, -1.0, 0.0], np.float32))
        layers = raw[:, 15].copy()
        joints = raw[:, 16:19].copy()
        weights = raw[:, 20:23].copy()
        uvs = np.stack([raw[:, 19], raw[:, 23]], axis=1).astype(np.float32) / 255.0
    elif rem == nv * 30:
        stride = 30
        raw = np.frombuffer(b, np.uint8, nv * 30, o).reshape(nv, 30)
        positions = np.frombuffer(raw[:, :12].tobytes(), '<f4').reshape(nv, 3).copy()
        normals = (raw[:, 12:15].astype(np.float32) - 127.0) / 127.0
        nlen = np.linalg.norm(normals, axis=1, keepdims=True)
        normals = np.where(nlen > 1e-5, normals / np.maximum(nlen, 1e-5), np.array([0.0, -1.0, 0.0], np.float32))
        layers = raw[:, 15].copy()
        joints = raw[:, 16:19].copy()
        weights = raw[:, 19:22].copy()
        uvs = np.frombuffer(raw[:, 22:30].tobytes(), '<f4').reshape(nv, 2).copy()
    else:
        raise ValueError(f'TRM vertex buffer size mismatch in {p}: rem={rem}, nv={nv}')
    return TrmModel(
        path=str(p), is_dummy=False, shaders=shaders, tex_ids=tex_ids,
        tex_ids_offset=tex_ids_offset, bone_block=bone_block, nbones=nbones,
        indices=indices, positions=positions, normals=normals, layers=layers,
        joints=joints, weights=weights, uvs=uvs, vertex_stride=stride, raw_bytes=b,
    )


def remap_trm_textures(trm_bytes: bytes, tex_map: dict[int, int]) -> bytes:
    """Return a copy of TRM bytes with embedded u16 texture IDs remapped via tex_map (multi-shader safe)."""
    b = bytearray(trm_bytes)
    if len(b) == 24 and b[:8] == b'TRM\x02\x00\x00\x00\x00':
        return bytes(b)
    if len(b) < 8 or b[:4] != b'TRM\x02':
        raise ValueError('Not a TRM\\x02 blob')
    nsh = struct.unpack_from('<I', b, 4)[0]
    o = 8 + 44 * nsh
    ntex = struct.unpack_from('<I', b, o)[0]
    o += 4
    for k in range(ntex):
        old_id = struct.unpack_from('<H', b, o + 2 * k)[0]
        if old_id in tex_map:
            struct.pack_into('<H', b, o + 2 * k, tex_map[old_id])
    return bytes(b)


# ---------------------------------------------------------------------------
# Companion GYM.MOT / GYM.DRV size-sync helpers
# ---------------------------------------------------------------------------

def patch_mot_pdp_size(mot_bytes: bytes, new_pdp_size: int) -> bytes:
    if len(mot_bytes) < 12 or mot_bytes[:4] != b'MOT1':
        raise ValueError('Invalid MOT1 header')
    b = bytearray(mot_bytes)
    struct.pack_into('<I', b, 4, new_pdp_size)
    return bytes(b)


def patch_drv_sizes(drv_bytes: bytes, new_pdp_size: int | None = None, new_phd_size: int | None = None) -> bytes:
    b = bytearray(drv_bytes)
    if new_pdp_size is not None:
        i = b.find(b'PHY2')
        if i >= 0:
            struct.pack_into('<I', b, i + 4, new_pdp_size)
    if new_phd_size is not None:
        i = b.find(b'CAB2')
        if i >= 0:
            struct.pack_into('<I', b, i + 4, new_phd_size)
    # Also keep optional VEH2 trailer (vstage dual-profile builds) in sync
    v = b.find(b'VEH2')
    if v >= 0 and v + 16 <= len(b):
        if new_phd_size is not None:
            struct.pack_into('<I', b, v + 8, new_phd_size)
        if new_pdp_size is not None:
            struct.pack_into('<I', b, v + 12, new_pdp_size)
    return bytes(b)


def parse_drv_phy2(drv_bytes: bytes) -> dict[str, Any] | None:
    """Parse PHY2 rig table and 168 physical-NPC slot records from GYM.DRV."""
    p = drv_bytes.find(b'PHY2')
    if p < 0 or p + 12 > len(drv_bytes):
        return None
    pdp_size, rig_count, people_count = struct.unpack_from('<IHH', drv_bytes, p + 4)
    o = p + 12
    rigs: dict[int, int] = {}
    for _ in range(rig_count):
        if o + 18 > len(drv_bytes):
            return None
        oid, n_bones = struct.unpack_from('<HH', drv_bytes, o)
        o += 4 + 14 + max(0, n_bones - 1) * 8
        rigs[oid] = n_bones
    slots_offset = o
    slots: list[tuple[int, int, int]] = []
    for _ in range(people_count):
        if o + 6 > len(drv_bytes):
            return None
        item_idx, oid, anim_idx = struct.unpack_from('<HHH', drv_bytes, o)
        slots.append((item_idx, oid, anim_idx))
        o += 6
    return {
        'phy2_offset': p,
        'pdp_size': pdp_size,
        'rig_count': rig_count,
        'people_count': people_count,
        'rigs': rigs,
        'slots_offset': slots_offset,
        'slots': slots,
    }


def patch_drv_phy2_slots(drv_bytes: bytes, item_to_new_oid: dict[int, int]) -> bytes:
    """Update PHY2 physical-NPC slot OIDs in place (exact byte length preserved)."""
    if not item_to_new_oid:
        return drv_bytes
    info = parse_drv_phy2(drv_bytes)
    if info is None:
        raise ValueError('GYM.DRV has no valid PHY2 block')
    rigs = info['rigs']
    for item_idx, new_oid in item_to_new_oid.items():
        if new_oid not in rigs:
            raise ValueError(f'Cannot assign item {item_idx} to oid {new_oid}: not in PHY2 rigs')
    b = bytearray(drv_bytes)
    base = info['slots_offset']
    seen = set()
    for idx, (item_idx, old_oid, anim_idx) in enumerate(info['slots']):
        if item_idx in item_to_new_oid:
            struct.pack_into('<HHH', b, base + idx * 6, item_idx, item_to_new_oid[item_idx], anim_idx)
            seen.add(item_idx)
    missing = set(item_to_new_oid) - seen
    if missing:
        raise ValueError(f'PHY2 slots missing item indices: {sorted(missing)}')
    return bytes(b)
