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
        (i16 x y z (x, z relative to the room), i16 0, u8 normal xyz (+127), u8 layer, u8 light rgb, u8 u,
         u8 colour rgb, u8 v)
"""
import struct
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from trlev import GAME  # noqa: E402

VDT = None


def read_trg(path, verbose=True):
    b = open(path, 'rb').read()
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
    if verbose:
        print(os.path.basename(path), 'sectors', nsec, 'cnt1c', cnt, 'c1', c1, 'c2', c2, 'rooms', nrooms,
              'ids', nids, 'blob', len(b) - o2)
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
