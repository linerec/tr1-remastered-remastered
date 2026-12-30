"""run.py deep_split ROOMS.trr OUT_FOLDER [LIGHT.npz]: what lies under the town gets a file of its own.

rooms.trr keeps every table; the corners, pictures and light of the rooms below go to deep.trr, which the game holds only while she is
down there (src/city_rooms_gl.cpp, sets). Plan.pad 1, Draw.pad[0] 1 and bit 1 of Model.near_: it is in the other file. LIGHT.npz: the
light of those rooms in another size: name -> (by lamps, by day) as BC6 bytes, and side."""
import re
import struct
import sys
from pathlib import Path

import numpy as np

import rooms
from places_under import unpack

TYPES = dict(DRAW=rooms.DRAW, MODL=rooms.MODEL, COPY=rooms.COPY, PLAN=rooms.PLAN)
PICTURE, TILE = 0x100, 0x200


def read(path):
    data = Path(path).read_bytes()
    magic, count, *head = struct.unpack_from('<8s6I', data)
    assert magic == b'TRROOMS2'
    sec = {}
    for j in range(count):
        name, stride, pos, size, how, blocks = struct.unpack_from('<4sIQQII', data, 32+j*32)
        sec[name.decode()] = (stride, unpack(data, pos, size, stride, how, blocks))
    return head, sec


def write(path, head, sec):
    with open(path, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRROOMS2', len(sec), *head)+bytes(len(sec)*32))
        table = []
        for n, (stride, raw) in sec.items():
            f.write(bytes(-f.tell() % 16))
            how, packed, blocks = rooms.squeeze(n.encode(), stride, raw)
            table.append(struct.pack('<4sIQQII', n.encode(), stride, f.tell(), len(raw), how, blocks))
            f.write(packed)
        f.seek(32)
        f.write(b''.join(table))


def layers(raw, stride, side, levels, keep):
    """The layers named in keep out of an array of pictures stored level by level."""
    out, at = [], 0
    n = sum(max(1, (side >> m)//4)**2*stride for m in range(levels))
    total = len(raw)//n
    for m in range(levels):
        b = max(1, (side >> m)//4)**2*stride
        a = np.frombuffer(raw, 'u1', b*total, at).reshape(total, b)
        out.append(a[keep].tobytes())
        at += b*total
    return b''.join(out)


WEIGHT = np.array([0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64])


def seen(raw):
    """A picture out of the blocks room_bake.bc6 writes: one line of colours each, ends of ten bits."""
    b = np.frombuffer(raw, '<u8').reshape(-1, 2)
    lo, hi = b[:, 0], b[:, 1]
    assert ((lo & 31) == 3).all()
    def bits(at, n):
        if at >= 64:
            v = hi >> np.uint64(at-64)
        elif at+n <= 64:
            v = lo >> np.uint64(at)
        else:
            v = lo >> np.uint64(at) | hi << np.uint64(64-at)
        return (v & np.uint64((1 << n)-1)).astype(np.int64)
    e = np.stack([bits(5+10*i, 10) for i in range(6)], 1).reshape(-1, 2, 3)
    u = np.where(e == 0, 0, np.where(e == 1023, 65535, ((e << 16)+0x8000) >> 10))
    w = np.stack([WEIGHT[bits(65, 3)]]+[WEIGHT[bits(68+4*i, 4)] for i in range(15)], 1)[..., None]
    h = ((u[:, :1]*(64-w)+u[:, 1:]*w+32 >> 6)*31 >> 6).astype('<u2').view('<f2').astype('f4')
    n = int(len(b)**.5)
    return h.reshape(n, n, 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(n*4, n*4, 3)


def twice(raw):
    """The same picture at twice the size, as the card would blur it."""
    from room_bake import bc6
    a = seen(raw)
    for axis in (0, 1):
        n = a.shape[axis]
        at = np.clip((np.arange(2*n)+.5)/2-.5, 0, n-1)
        i = np.minimum(at.astype(int), n-2)
        f = (at-i).reshape((-1, 1, 1) if axis == 0 else (1, -1, 1)).astype('f4')
        a = np.take(a, i, axis)*(1-f)+np.take(a, i+1, axis)*f
    return bc6(a).tobytes()


def main(src, dst, light=None):
    dst = Path(dst)
    dst.mkdir(parents=True, exist_ok=True)
    (side, sheets, tiles, count, cube), sec = read(src)
    t = {n: np.frombuffer(sec[n][1], k).copy() for n, k in TYPES.items()}
    plan, draw, model, copy = t['PLAN'], t['DRAW'], t['MODL'], t['COPY']
    below = np.array([n.startswith((b'kd_', b'ku_', b'kc_', b'kt_')) and not n.startswith(b'ku_h') for n in plan['name']])
    vert = np.frombuffer(sec['VERT'][1], rooms.VERTEX)
    index = np.frombuffer(sec['INDX'][1], '<u4')

    # Models of things that stand below: a twin for those the houses above have as well, and only there for those they have not.
    deep_copy = below[copy['room']]
    down = set(copy['model'][deep_copy].tolist())
    up = set(copy['model'][~deep_copy].tolist())
    works = set(np.frombuffer(sec['WORK'][1], rooms.WORK)['name']) if 'WORK' in sec else set()
    for i, n in enumerate(model['name']):                         # what the game puts there itself
        if n.startswith((b'ku_', b'kd_', b'kc_', b'df_', b'tr_')) or re.match(rb'k[a-z0-9]_', n) or n in works:
            down.add(i)
            if n.startswith((b'ku_', b'tr_find')):
                up.add(i)
        elif i not in down:
            up.add(i)
    twin, rows = {}, [q.copy() for q in model]
    for i in sorted(down):
        if i in up:
            twin[i] = len(rows)
            rows.append(model[i].copy())
        else:
            twin[i] = i
    deep_model = np.zeros(len(rows), bool)
    deep_model[list(twin.values())] = True
    model = np.array(rows, rooms.MODEL)
    copy['model'][deep_copy] = [twin[m] for m in copy['model'][deep_copy]]

    parts = [dict(v=[], i=[], nv=0, ni=0, seen={}) for _ in range(2)]

    def move(which, first, n, base):
        """Triangles and the corners they use, to the end of the other buffer."""
        p, key = parts[which], (int(first), int(n), int(base))
        if n == 0:
            return 0, 0
        if key not in p['seen']:
            ix = index[first:first+n]
            lo, hi = int(ix.min()), int(ix.max())+1
            p['seen'][key] = p['ni'], p['nv']
            p['v'].append(vert[base+lo:base+hi])
            p['i'].append(ix-lo)
            p['nv'] += hi-lo
            p['ni'] += n
        return p['seen'][key]
    for r in draw:
        w = int(below[r['room']])
        r['first'], r['base'] = move(w, r['first'], r['count'], r['base'])
        r['pad'][0] = w
    for i, r in enumerate(model):
        w = int(deep_model[i])
        clear = r['pad'] if r['nclear'] else 0
        first, base = r['clear'], clear
        r['first'], r['base'] = move(w, r['first'], r['count'], r['base'])
        r['clear'], r['pad'] = move(w, first, r['nclear'], base)
        r['near'] = r['near'] & 1 | w << 1
    plan['pad'] = below
    order = [np.flatnonzero(~below), np.flatnonzero(below)]
    for o in order:
        plan['light'][o] = np.arange(len(o))
    pics = [{}, {}]
    for w, p in enumerate(parts):
        v = np.concatenate(p['v']).copy()
        for name, bit, total, stride, dim, levels in (('SHEE', PICTURE, sheets, sec['SHEE'][0], 1024, 8), ('TILE', TILE, tiles, sec['TILE'][0], 512, 10)):
            own = ((v['m'] & (PICTURE | TILE)) == bit) & ~((v['m'] & 0xFF) == 0xFF)
            keep = np.unique(v['m'][own] & 0xFF) if w else np.arange(total)       # above everything stays where it is: films and plays ask for numbers
            if w:
                to = np.zeros(256, 'u2')
                to[keep] = np.arange(len(keep))
                v['m'][own] = v['m'][own] & 0xFF00 | to[v['m'][own] & 0xFF]
            else:
                used = np.unique(v['m'][own] & 0xFF)
                last = used.max()+1 if len(used) else 1
                keep = np.arange(max(1, last))
            pics[w][name] = (stride, layers(sec[name][1], stride, dim, levels, keep) if len(keep) else b''), len(keep)
        p['v'] = v

    bytes_l, bytes_c = len(sec['LGHT'][1])//(2*count), len(sec['CUBE'][1])//(2*count)
    was = np.frombuffer(sec['PLAN'][1], rooms.PLAN)['light']
    heavy = []
    for w, o in enumerate(order):
        s = side
        lg = b''.join(sec['LGHT'][1][was[i]*2*bytes_l:(was[i]*2+2)*bytes_l] for i in o)
        if w and light:
            with np.load(light, allow_pickle=False) as z:
                side_of = {n: z[n].tobytes() for n in z.files}
                s = 2*side
                lg = b''
                for i in o:
                    name = plan['name'][i].decode()
                    lg += side_of[name] if name in side_of else b''.join(twice(sec['LGHT'][1][(was[i]*2+j)*bytes_l:(was[i]*2+j+1)*bytes_l]) for j in range(2))
                assert len(lg) == s*s*2*len(o)
        cu = b''.join(sec['CUBE'][1][was[i]*2*bytes_c:(was[i]*2+2)*bytes_c] for i in o)
        heavy.append((s, dict(VERT=(24, parts[w]['v'].tobytes()), INDX=(4, np.concatenate(parts[w]['i']).astype('<u4').tobytes()), LGHT=(16, lg), CUBE=(16, cu),
                              SHEE=pics[w]['SHEE'][0], TILE=pics[w]['TILE'][0])))
    main_ = {n: (heavy[0][1][n] if n in heavy[0][1] else (TYPES[n].itemsize, dict(DRAW=draw, MODL=model, COPY=copy, PLAN=plan)[n].tobytes()) if n in TYPES else q)
             for n, q in sec.items()}
    main_['DEEP'] = (4, struct.pack('<4I', len(order[1]), len(parts[1]['v']), parts[1]['ni'], 1))
    write(dst/'rooms.trr', (heavy[0][0], pics[0]['SHEE'][1], pics[0]['TILE'][1], count, cube), main_)
    write(dst/'deep.trr', (heavy[1][0], pics[1]['SHEE'][1], pics[1]['TILE'][1], len(order[1]), cube), heavy[1][1])
    for n in ('rooms.trr', 'deep.trr'):
        print(n, f'{(dst/n).stat().st_size/1e6:.1f} MB')
    print('below:', ', '.join(plan['name'][i].decode() for i in order[1]), f"| corners {len(parts[0]['v'])} above, {len(parts[1]['v'])} below, {len(model)-len(t['MODL'])} twins")


if __name__ == '__main__':
    main(*sys.argv[1:])
