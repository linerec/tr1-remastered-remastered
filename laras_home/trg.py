"""TRR .TRG reader / writer, per tomb1_orig.dll FUN_180093dd0 (RVA 0x93DD0).

Layout:
  'TRG\\x03', u32 nsec, nsec * 24 bytes (per sector 6 RGBA: an ambient cube, rooms in order, sectors x-major)
  6 x i32 (global: sun dir xyz floats, colour xyz floats), i16 cnt1c (total per-room 28-byte records),
  i8 c1, i8 c2, c1 * 0x28 bytes (global), c2 * 28 bytes (7 ints: type 1 = box)
  i32 nrooms (PHD rooms + 1 sky room), per room:
      i32 n44, n44 * 44 bytes (submesh: type, 4 floats, start, c1, start+c1, c2, start+c1+c2, c3)
      u16 flags (OR'd into room flags), u16 pad, i32 m, m * 28 bytes (x y z floats, 3 floats, int)
  u16 nids, u16 pad, nids * u16 HD texture ids (layers; N\\TEX\\<id>.DDS), padded to an even count
  blob: u32 nidx, u32 nvert, nidx * u32 indices, nvert * 20-byte vertices
        (i16 x y z (x, z relative to the room), i16 weight or wide marker, u8 normal xyz (+127), u8 layer low byte, u8 light rgb, u8 u,
         u8 colour rgb, u8 v)
"""
import os
from pathlib import Path
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import GAME  # noqa: E402

# See src/wide_tex.h. Layer zero is empty, layer i samples ids[i - 1].
MAX_IDS = 2047
ENGINE_IDS = 4  # sky, 0x2323, 0x238A, 8999
LAYER_PARAMS = {3: (1,), 10: (1,), 11: (1,), 12: (1,), 14: (1,), 17: (1,), 19: (1,), 13: (1, 2, 3), 20: (1, 2)}
# Keep n[3] wide throughout mesh construction, clipping and remapping.
VDT = np.dtype([('p', '<i2', 4), ('n', '<u2', 4), ('l', 'u1', 4), ('c', 'u1', 4)])
_DISK = np.dtype([('p', '<i2', 4), ('n', 'u1', 4), ('l', 'u1', 4), ('c', 'u1', 4)])


def read_vertices(blob):
    """Decode the vertex block into a writable array. Keep the source blob intact."""
    ni, nv = struct.unpack_from('<II', blob)
    v = np.frombuffer(blob, _DISK, nv, 8 + 4 * ni).astype(VDT)
    w = v['p'][:, 3]
    wide = w < 0
    q = -1 - w[wide].astype(np.int32)
    v['n'][wide, 3] += ((q >> 12) << 8).astype(np.uint16)
    w[wide] = (q & 4095) * 8
    return v


def packed_vertices(v):
    """Return one opaque 20-byte record per vertex, ready for deduplication and writing."""
    if v.dtype != VDT or v.ndim != 1:
        raise TypeError('expected a one-dimensional TRG vertex array')
    layer, weight = v['n'][:, 3], v['p'][:, 3]
    if np.any(layer > MAX_IDS) or np.any(weight < 0):
        raise ValueError('invalid TRG layer or weight')
    if np.any(v['n'][:, :3] > 255):
        raise ValueError('invalid TRG normal')
    disk = v.astype(_DISK)  # normal and low byte of layer
    wide = layer > 255
    hi = layer[wide].astype(np.int32) >> 8
    q = np.minimum(4095, (weight[wide].astype(np.int32) + 4) // 8)
    disk['p'][wide, 3] = -1 - ((hi << 12) | q)
    return disk.view('V20')


def trm_ids(*item_dirs):
    """Union of HD model pictures. Later ITEM directories override earlier models by name."""
    models = {}
    for folder in item_dirs:
        p = Path(folder)
        if p.is_file():
            models[p.name.upper()] = p
        else:
            models.update((f.name.upper(), f) for f in p.glob('*.TRM'))
    pictures = set()
    for path in models.values():
        with path.open('rb') as f:
            f.seek(0, os.SEEK_END)
            size = f.tell()
            f.seek(0)
            head = f.read(8)
            if size == 24 and head == b'TRM\x02\0\0\0\0':  # DUMMY.TRM
                continue
            if len(head) != 8 or not head.startswith(b'TRM'):
                raise ValueError(f'bad TRM header in {path.name}')
            nsh, = struct.unpack_from('<I', head, 4)
            if nsh == 0:
                raise ValueError(f'bad TRM shader count in {path.name}')
            off = 8 + 44 * nsh
            if off + 4 > size:
                raise ValueError(f'truncated TRM header in {path.name}')
            f.seek(off)
            n, = struct.unpack('<I', f.read(4))
            if n > MAX_IDS or off + 4 + 2 * n > size:
                raise ValueError(f'too many pictures in {path.name}')
            pictures.update(struct.unpack(f'<{n}H', f.read(2 * n)))
    return pictures


def check_budget(ids, models=()):
    """TRG slots count even if repeated. Models reuse pictures already in the list."""
    extra = len(set(models).difference(ids))
    total = len(ids) + ENGINE_IDS + extra
    if total > MAX_IDS:
        raise ValueError(f'HD picture budget: {len(ids)} TRG + {ENGINE_IDS} engine + {extra} TRM > {MAX_IDS}')
    return total


def check_home_budget(ids, *builds):
    # Include the player's other models as well, so a later outfit change still fits.
    return check_budget(ids, trm_ids(Path(GAME) / '1' / 'ITEM', *(Path(b) / 'ITEM' for b in builds)))


def remap_params(rec, mapping):
    """Remap the layer-valued floats only. Some types also have non-layer floats."""
    for k in LAYER_PARAMS.get(rec[0], ()):
        layer = int(rec[k] + 0.5)
        if layer:
            rec[k] = float(mapping[layer])


def engine_map(old, new):
    """Layers past the TRG's picture list move with its end."""
    mapping = np.arange(old + ENGINE_IDS + 1, dtype=np.int32)
    mapping[old + 1:] += new - old
    return mapping


def append_pictures(T, pictures, models=()):
    """Extend a built TRG, shifting engine layers in both vertices and room records."""
    ids = T['ids'] + list(pictures)
    check_budget(ids, models)
    if any(not 0 <= i <= 65535 for i in ids):
        raise ValueError('invalid HD picture ID')
    old = len(T['ids'])
    if old == len(ids):
        return
    mapping = engine_map(old, len(ids))
    blob = T['blob']
    ni, nv = struct.unpack_from('<II', blob)
    v = read_vertices(blob)
    v['n'][:, 3] = mapping[v['n'][:, 3]]
    offset = 8 + ni * 4
    packed = packed_vertices(v).tobytes()
    rec44 = struct.Struct('<i4f6i')
    rooms = []
    for r in T['rooms']:
        data = bytearray(r['r44'])
        for i, rec in enumerate(rec44.iter_unpack(r['r44'])):
            if rec[0] in LAYER_PARAMS:
                values = list(rec)
                remap_params(values, mapping)
                if values != list(rec):
                    rec44.pack_into(data, i * rec44.size, *values)
        rooms.append(dict(r, r44=bytes(data)))
    T.update(ids=ids, rooms=rooms, blob=blob[:offset] + packed + blob[offset + nv * _DISK.itemsize:])


def read_trg(path, verbose=True):
    with open(path, 'rb') as f:
        T = parse_trg(f.read())
    if verbose:
        print(os.path.basename(path), 'sectors', T['nsec'], 'cnt1c', T['cnt1c'], 'c1', T['c1'], 'c2', T['c2'],
              'rooms', len(T['rooms']), 'ids', len(T['ids']), 'blob', len(T['blob']))
    return T


def parse_trg(b):
    assert b[:4] == b'TRG\x03'
    o = 4
    nsec = struct.unpack_from('<I', b, o)[0]; o += 4
    amb = b[o:o + nsec * 24]; o += nsec * 24
    g = struct.unpack_from('<iiiiii', b, o)
    cnt = struct.unpack_from('<h', b, o + 24)[0]
    c1 = struct.unpack_from('<b', b, o + 26)[0]; c2 = struct.unpack_from('<b', b, o + 27)[0]
    o += 28
    T = dict(nsec=nsec, amb=amb, glob=g, cnt1c=cnt, c1=c1, c2=c2)
    T['rec28'] = b[o:o + c1 * 0x28]; o += c1 * 0x28
    T['rec7'] = b[o:o + c2 * 28]; o += c2 * 28
    nrooms = struct.unpack_from('<i', b, o)[0]; o += 4
    rooms = []
    for _ in range(nrooms):
        n = struct.unpack_from('<i', b, o)[0]; o += 4
        r44 = b[o:o + n * 0x2c] if n > 0 else b''; o += max(n, 0) * 0x2c
        flags, pad = struct.unpack_from('<HH', b, o)
        m = struct.unpack_from('<i', b, o + 4)[0]; o += 8
        r28 = b[o:o + m * 0x1c]; o += m * 0x1c
        rooms.append(dict(n44=n, r44=r44, flags=flags, pad=pad, m=m, r28=r28))
    T['rooms'] = rooms
    nids = struct.unpack_from('<H', b, o)[0]
    T['idpad'] = struct.unpack_from('<H', b, o + 2)[0]
    T['ids'] = list(struct.unpack_from('<%dH' % nids, b, o + 4))
    o2 = o + 4 + ((nids + 1) & ~1) * 2
    T['ids_at'] = o
    T['blob_at'] = o2
    T['blob'] = b[o2:]
    return T


def write_trg(T):
    o = bytearray(b'TRG\x03')
    assert len(T['amb']) == T['nsec'] * 24
    o += struct.pack('<I', T['nsec']) + T['amb']
    o += struct.pack('<iiiiiihbb', *T['glob'], T['cnt1c'], T['c1'], T['c2'])
    assert len(T['rec28']) == T['c1'] * 0x28 and len(T['rec7']) == T['c2'] * 28
    o += T['rec28'] + T['rec7']
    o += struct.pack('<i', len(T['rooms']))
    tot28 = 0
    for r in T['rooms']:
        assert len(r['r44']) == r['n44'] * 44 and len(r['r28']) == r['m'] * 28
        o += struct.pack('<i', r['n44']) + r['r44']
        o += struct.pack('<HHi', r['flags'], r['pad'], r['m']) + r['r28']
        tot28 += r['m']
    assert tot28 == T['cnt1c'], (tot28, T['cnt1c'])
    ids = T['ids']
    check_budget(ids)
    o += struct.pack('<HH', len(ids), T.get('idpad', 0)) + struct.pack('<%dH' % len(ids), *ids)
    if len(ids) & 1:
        o += b'\0\0'
    o += T['blob']
    return bytes(o)


def selftest():
    for g, lv in (('1', 'GYM'), ('2', 'ASSAULT')):
        p = os.path.join(GAME, g, 'DATA', lv + '.TRG')
        T = read_trg(p, False)
        assert write_trg(T) == open(p, 'rb').read(), lv
    print('TRG round trip ok')


if __name__ == '__main__':
    if len(sys.argv) > 1:
        for p in sys.argv[1:]:
            read_trg(p)
    else:
        selftest()
