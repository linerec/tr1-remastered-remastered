"""Correct the existing room signs. Keep lighting, portals, props and other packed sections."""
import struct
import numpy as np

import rooms
from places_under import unpack


def signs(src, dst):
    data = src.read_bytes()
    magic, count = struct.unpack_from('<8sI', data)
    assert magic == b'TRROOMS2'
    table = [struct.unpack_from('<4sIQQII', data, 32+i*32) for i in range(count)]

    def section(tag, dtype):
        _, stride, pos, size, how, blocks = next(r for r in table if r[0] == tag)
        return np.frombuffer(unpack(data, pos, size, stride, how, blocks), dtype)

    plan = section(b'PLAN', rooms.PLAN)
    draw = section(b'DRAW', rooms.DRAW)
    v = section(b'VERT', rooms.VERTEX).copy()
    ix = section(b'INDX', '<u4')

    def vertices(name):
        rm = list(plan['name']).index(name)
        return np.unique(np.concatenate([ix[a:a+n]+b for _, _, _, a, n, b, _ in draw[draw['room'] == rm]]))

    # The board directly above each cage names this stop. Keep destination boards below.
    heads = []
    for name in (b'ku_h0', b'ku_h1'):
        ids = vertices(name)
        x, y, z = v['p'][ids].T
        ids = ids[(abs(x) == 1430) & (abs(y-3070) == 200) & (z == -7148)]
        assert len(ids) == 4, (name, ids)
        heads.append(ids[np.lexsort(v['p'][ids, :2].T)])
    for attr in ('m', 'uv'):
        a, b = heads
        v[attr][a], v[attr][b] = v[attr][b].copy(), v[attr][a].copy()
    print('Lift names interchanged 2 -> 0')
    for name, width in [(b'buffet', 2160), (b'booking_hall', 2120)]:
        ids = vertices(name)
        x, y, z = v['p'][ids].T
        ink = np.all(v['c'][ids, :3] == (96, 30, 26), axis=1)
        ids = ids[ink & (z == 207) & (y > 4900)]
        x = v['p'][ids, 0].astype(float)
        assert len(ids) > 40, name
        centre = (x.min()+x.max())/2
        # A frieze over the middle window of an odd number of bays.
        v['p'][ids, 0] = np.rint(centre+(x-centre)*min(1, width/np.ptp(x)))
        print(name, 'frieze mm', np.ptp(x), '->', np.ptp(v['p'][ids, 0]))
    # Copy untouched compressed blocks verbatim.
    with dst.open('wb') as f:
        f.write(data[:32+count*32])
        for i, (key, stride, pos, size, how, blocks) in enumerate(table):
            if key == b'VERT':
                how, packed, blocks = rooms.squeeze(key, stride, v.tobytes())
            else:
                end = pos+4*blocks+sum(struct.unpack_from(f'<{blocks}I', data, pos))
                packed = memoryview(data)[pos:end]
            f.write(bytes(-f.tell() % 16))
            table[i] = key, stride, f.tell(), size, how, blocks
            f.write(packed)
        f.seek(32)
        for row in table:
            f.write(struct.pack('<4sIQQII', *row))
