"""run.py fit_rooms OLD NEW. Keep the split tables and the art of this run."""
import hashlib
import os
import shutil
import struct
import sys
import time
from dataclasses import replace
from pathlib import Path

os.environ.setdefault('NUMBA_NUM_THREADS', '7')

import numpy as np

import deep_split
import kit
import lotsof
import places_grand as grand
import room_paint
import room_things
import rooms

HOTEL = b'grand_hotel'
PLAT = np.dtype([('a', '<f4', 3), ('b', '<f4', 3), ('half', '<f4'), ('thick', '<f4'), ('surface', '<u4'), ('pad', '<u4', 3)])


def table(sec, name, kind):
    assert sec[name][0] == np.dtype(kind).itemsize
    return np.frombuffer(sec[name][1], kind).copy()


def put(sec, name, a):
    sec[name] = sec[name][0], a.tobytes()


def span(start, count):
    return slice(int(start), int(start)+int(count))


def atlas(v, ix, drawings, k):
    """The same pictures as before. Recognise prints by their trim size and tiles by a point in the hall."""
    q = v[np.concatenate([ix[span(r['first'], r['count'])]+r['base'] for r in drawings])]
    m = q['m'] & 0x300
    pics = q[m == 0x100].reshape(-1, 3)
    uv = pics['uv'].astype(float)
    size = np.rint(np.ptp(uv, axis=1)*1024+1)
    sheets, tiles = {}, {}
    for kind, name in sorted({t['pic'] for t in k.tag if t['pic']}):
        if kind == 'pic':
            _, w, h, _ = room_paint.PICTURES[name]
            i = np.flatnonzero((size == (w, h)).all(1))
            if not len(i):
                raise ValueError('Missing hotel print '+name)
            u = uv[i[0]]
            sheets[name] = (int(pics[i[0], 0]['m'] & 255), *u.min(0), *u.max(0))
    # Each hotel tile has at least one unchanged floor, wall or ceiling face.
    for tag, p, n, ao, coords, tri in k.pieces():
        if tag['pic'] and tag['pic'][0] == 'tile':
            name = tag['pic'][1]
            if name not in tiles:
                pt = np.rint(1000*p[0])
                found = (m == 0x200) & (q['p'] == pt).all(1) & (q['uv'] == coords[0].astype('f2')).all(1)
                if found.any():
                    tiles[name] = int(q['m'][found][0] & 255)
    return sheets, tiles


def steps(town, k):
    h, = [r for r in town.get(b'ROOM', rooms.ROW) if r['name'] == HOTEL]
    c, s = h['along'].astype(float)
    def world(p):
        x, y, z = p
        return h['o']+434*np.array([x*c+z*s, y, x*s-z*c])
    old = town.get(b'PLAT', PLAT)
    rows = []
    for a, b, half, thick, surf in k.floors:
        if max(a[2], b[2]) > grand.BACK:
            continue
        row = np.array((world(a), world(b), half*434, thick*434, surf, (0, 0, 0)), PLAT)
        if not ((old['a'] == row['a']).all(1) & (old['b'] == row['b']).all(1)).any():
            rows.append(row)
    keep = int(town.get(b'SHIP', '<u4')[0]) if b'SHIP' in town.sec and town.sec[b'SHIP'][1] else 0
    cut = len(old)-keep
    if rows:
        town.put(b'PLAT', np.concatenate([old[:cut], np.array(rows, PLAT), old[cut:]]))
    print('Grand stair platforms added', len(rows))


def hotel(town, head, sec):
    name = HOTEL.decode()
    place = grand.PLACES[name]
    _, site, _, _ = place['site'](town, [], set())
    k = rooms.RoomKit(site, 1)
    k.r = np.random.default_rng(5)
    place['build'](k)
    steps(town, k)
    plan = table(sec, 'PLAN', rooms.PLAN)
    draw = table(sec, 'DRAW', rooms.DRAW)
    model = table(sec, 'MODL', rooms.MODEL)
    v = table(sec, 'VERT', rooms.VERTEX)
    ix = table(sec, 'INDX', '<u4')
    i = plan['name'].tolist().index(HOTEL)
    row = plan[i]
    old = draw[draw['room'] == i]
    sheets, tiles = atlas(v, ix, old, k)
    models = {r['name'].decode(): j for j, r in enumerate(model) if not r['near'] & 2}
    things = {}
    for n in sorted({q[0] for q in k.copies}):
        thing = rooms.RoomKit(None, 1)
        room_things.THINGS[n][0](thing)
        things[n] = [(t, p, m, tr, uv, ao) for t, p, m, ao, uv, tr in thing.pieces()]
    rooms.SIDE = head[0]
    rooms.front_shade(k)
    air = replace(site, d=-grand.REAR+.24-rooms.WALL)
    light = rooms.bake(name, k, air, things, False, say=lambda s: print(s, flush=True))
    out = {n: [] for n in ('VERT', 'INDX', 'DRAW', 'COPY', 'PLAN', 'LAMP', 'WIND', 'SEAT', 'LEAF', 'USES', 'LGHT', 'CUBE', 'HOUR', 'CUPS')}
    out.update(nv=0, ni=0, sheets=sheets, tiles=tiles, models=models, AIR0=bytearray(), NAVG=bytearray())
    rooms.pack(name, place, k, site, light, things, out)
    new = out['PLAN'][0]
    # deep_split stores all of a room's drawings contiguously with local indices.
    start, base = int(old[0]['first']), int(old[0]['base'])
    end, last = start, base
    for r in old:
        assert r['first'] == end and r['base'] == last and not r['pad'][0]
        end += int(r['count'])
        last += int(ix[int(r['first']):end].max())+1
    dv, di = out['nv']-(last-base), out['ni']-(end-start)
    put(sec, 'VERT', np.concatenate([v[:base], *out['VERT'], v[last:]]))
    put(sec, 'INDX', np.concatenate([ix[:start], *out['INDX'], ix[end:]]))
    for records, mask, pairs in ((draw, draw['pad'][:, 0] == 0, [('first', 'base')]),
                                 (model, (model['near'] & 2) == 0, [('first', 'base'), ('clear', 'pad')])):
        for a, b in pairs:
            for key, at, diff in ((a, end, di), (b, last, dv)):
                use = mask & (records[key] >= at)
                records[key][use] = records[key][use].astype('i8')+diff
    fresh = np.array(out['DRAW'], rooms.DRAW)
    fresh['room'], fresh['first'], fresh['base'] = i, fresh['first']+start, fresh['base']+base
    assert np.array_equal(old['what'], fresh['what']) and np.array_equal(old['leaf'], fresh['leaf'])
    draw[draw['room'] == i] = fresh
    put(sec, 'DRAW', draw)
    put(sec, 'MODL', model)
    for key, field, dtype in (('COPY', 'copies', rooms.COPY), ('LAMP', 'lamps', rooms.LAMP), ('AIR0', 'air', 'V48')):
        before = table(sec, key, dtype)
        if key == 'AIR0':
            data = np.frombuffer(out[key], dtype)
            offset, count = int(row[field]), int(np.prod(row['dims']))
            pos = plan[field]
        else:
            data = np.array(out[key], dtype)
            if key == 'COPY':
                data['room'] = i
            pos = plan[field][:, 0]
            offset, count = map(int, row[field])
            row[field][1] = len(data)
        later = pos >= offset+count
        pos[later] = pos[later].astype('i8')+len(data)-count
        put(sec, key, np.concatenate([before[:offset], data, before[offset+count:]]))
    for key in ('lo', 'hi', 'eye', 'dims'):
        row[key] = new[key]
    put(sec, 'PLAN', plan)
    for key in ('LGHT', 'CUBE'):
        stride, raw = sec[key]
        block = b''.join(out[key])
        assert len(block)*int((plan['pad'] == 0).sum()) == len(raw)
        a = int(row['light'])*len(block)
        sec[key] = stride, raw[:a]+block+raw[a+len(block):]
    print('Grand', out['ni']//3, 'triangles, change', di//3, 'copies', len(out['COPY']), flush=True)


def main(src, dst):
    t = time.perf_counter()
    src, dst = Path(src), Path(dst)
    if src.resolve() == dst.resolve():
        raise ValueError('Give the refit its own folder')
    for file in ('rooms.trr', 'deep.trr', 'city.trc'):
        if (dst/file).exists() and (dst/file).stat().st_nlink > 1:
            raise ValueError(str(dst/file)+' is a hard link')
    dst.mkdir(parents=True, exist_ok=True)
    kit.CACHE = dst.parent/'cache_rooms'
    town = lotsof.Town(src/'city.trc')
    head, sec = deep_split.read(src/'rooms.trr')
    count, nv, ni, _ = struct.unpack('<4I', sec['DEEP'][1])
    other, deep = deep_split.read(src/'deep.trr')
    assert other[3] == count and len(deep['VERT'][1]) == 24*nv and len(deep['INDX'][1]) == 4*ni
    # Keep the two halves paired. A repeated step is an exact copy, including the order of the blocks.
    if 'RFIT' in sec:
        if sec['RFIT'][1] != hashlib.sha256((src/'deep.trr').read_bytes()).digest():
            raise ValueError('deep.trr belongs to a different run')
        for file in ('rooms.trr', 'deep.trr', 'city.trc'):
            shutil.copyfile(src/file, dst/file)
        return
    hotel(town, head, sec)
    from room_refit import public
    public(town, head, sec, other, deep)
    deep_split.write(dst/'deep.trr', other, deep)
    sec['RFIT'] = 1, hashlib.sha256((dst/'deep.trr').read_bytes()).digest()
    town.write(dst/'city.trc')
    deep_split.write(dst/'rooms.trr', head, sec)
    print(f'fit_rooms {time.perf_counter()-t:.1f} s', flush=True)


if __name__ == '__main__':
    main(*sys.argv[1:])
