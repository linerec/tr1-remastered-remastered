"""A vehicle into a city file that is finished, in seconds: nothing of the city is made anew.

    python -B -I run.py addcar CITY.trc OUT.trc KIND [spares]        OUT may be CITY itself
    python -B -I run.py addcar KIND.vehicle CITY.vehicle KIND        its section of kingsmere.vehicle, added or replaced there

Its meshes go behind the last prop, so no number that any other file knows changes; only the ground of the chunks, which nobody
counts, moves up. It stands nowhere: `spares` rows for the game to lend (city_cars.cpp, spare_car), at the end of THNG.
A second time it replaces what the first has added. And a kind that the city was built with is drawn anew where it is: every number
stays, only its corners go to the end of the file; when they are the same already, nothing is written.
"""
import os
import struct
import sys

import numpy as np

import bodies
import cars
import drive
from pack import CHNK, MESH, THING, VERTEX, S


def load(path):
    raw = open(path, 'rb').read()
    if raw[:8] != b'TRCITY01':
        raise SystemExit('not a city')
    head = list(struct.unpack_from('<6I', raw, 8))
    order, sec = [], {}
    for i in range(head[0]):
        tag, stride, at, size = struct.unpack_from('<4sIQQ', raw, 32+24*i)
        order.append((tag, stride))
        sec[tag] = raw[at:at+size]
    return head, order, sec


def save(path, head, order, sec):
    head[0] = len(order)
    pos, table, body = 32+24*len(order), b'', []
    for tag, stride in order:
        pos = (pos+15) & ~15
        table += struct.pack('<4sIQQ', tag, stride, pos, len(sec[tag]))
        body.append((pos, sec[tag]))
        pos += len(sec[tag])
    new = path+'.new'
    with open(new, 'wb') as f:
        f.write(struct.pack('<8s6I', b'TRCITY01', *head)+table)
        for p, data in body:
            f.write(b'\0'*(p-f.tell()))
            f.write(data)
    os.replace(new, path)


def things(kind):
    """{name: (maker, reach in blocks, body)}: the whole of it, then its parts."""
    return {kind: cars.CARS[kind], **{n: t for n, t in drive.PARTS.items() if n.split('.')[0] == kind}}


def lods(make):
    """Both meshes of a prop at one scale, and that scale."""
    pair = [make(True), make(False)]
    scale = max(np.abs(np.concatenate([m.arrays()[0] for m in pair])).max()/32000., 1/16.)
    return [m.finish(scale)[:2] for m in pair], scale


def anew(src, dst, kind, head, order, sec, names):
    """The same props with other corners."""
    mine = things(kind)
    lost = [n for n in mine if n not in names]
    if lost:
        raise SystemExit(f'{kind} is part of this city, but without {", ".join(lost)}: this needs a new city')
    mesh = np.frombuffer(sec[b'MESH'], MESH).copy()
    vert, index = np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4')
    vs, ts, nv, ni, changed = [vert], [index], len(vert), len(index), 0
    for n, (make, far, _) in mine.items():
        row = mesh[head[3]+names.index(n)]
        made, scale = lods(make)
        old = [(vert[row['base']:], index[row['first'][k]:row['first'][k]+row['count'][k]]) for k in (0, 1)]
        base, same = 0, abs(row['scale']-scale) < 1e-6
        for (v, t), (ov, ot) in zip(made, old):
            same = same and len(t) == len(ot) and np.array_equal(t+base, ot) and v.tobytes() == ov[base:base+len(v)].tobytes()
            base += len(v)
        if same:
            continue
        changed += 1
        row['base'], row['scale'], pts, base = nv, scale, [], nv
        for k, (v, t) in enumerate(made):
            row['first'][k], row['count'][k] = ni, len(t)
            ts.append((t+(nv-base)).astype('<u4'))
            vs.append(v)
            nv, ni = nv+len(v), ni+len(t)
            pts.append(v['p'].astype(float)*scale)
        row['first'][2], row['count'][2] = row['first'][1], row['count'][1]
        p = np.concatenate(pts)
        row['c'], row['r'] = (p.min(0)+p.max(0))/2, np.linalg.norm(np.ptp(p, 0))/2
        mesh[head[3]+names.index(n)] = row
    k = names.index(kind)
    carp = np.frombuffer(sec[b'CARP'], drive.ROW)
    rows = drive.rows({n: names.index(n) for n in mine}, (kind,))
    if not changed and carp[carp['kind'] == k].tobytes() == rows.tobytes():
        print(kind, 'is in this city as it is drawn today: nothing written')
        return
    sec.update({b'VERT': np.concatenate(vs).tobytes(), b'INDX': np.concatenate(ts).tobytes(), b'MESH': mesh.tobytes(), b'CARP': np.concatenate([carp[carp['kind'] != k], rows]).tobytes()})
    save(dst, head, order, sec)
    print(kind, 'was part of this city as thing', k, '-', changed, 'of', len(mine), 'meshes drawn anew,', nv-len(vert), 'corners more')


def add(src, dst, kind, spares=2):
    head, order, sec = load(src)
    names = [n.decode() for n in sec[b'PNAM'].split(b'\0')[:-1]]
    first, last = head[3], head[4]
    mesh, chunks = np.frombuffer(sec[b'MESH'], MESH).copy(), np.frombuffer(sec[b'CHNK'], CHNK).copy()
    vert, index = np.frombuffer(sec[b'VERT'], VERTEX), np.frombuffer(sec[b'INDX'], '<u4')
    thng, body, part = (np.frombuffer(sec[t], d) for t, d in ((b'THNG', THING), (b'BODY', bodies.BODY), (b'PART', bodies.PART)))
    carp = np.frombuffer(sec[b'CARP'], drive.ROW)
    assert len(names) == last-first == len(body), 'names, props and bodies do not go together'
    if kind in names:                                            # it is there: off with it, if it was added like this
        k = names.index(kind)
        if any(n.split('.')[0] != kind for n in names[k:]):
            return anew(src, dst, kind, head, order, sec, names)
        cut = first+k
        nv, ni = int(mesh['base'][cut]), int(mesh['first'][cut].min())
        if nv+0 < len(vert) and ni < len(index):
            vert, index = vert[:nv], index[:ni]
        part = part[:body['first'][k]]
        body, carp = body[:k], carp[carp['kind'] != k]
        thng = thng[thng['mesh'] < cut]
        gone = last-cut
        mesh, names, last = np.concatenate([mesh[:cut], mesh[last:]]), names[:k], cut
        chunks['mesh'] -= gone
    mine = things(kind)
    number = {n: len(names)+i for i, n in enumerate(mine)}
    rows, vs, ts = [], [vert], [index]
    nv, ni = len(vert), len(index)
    for n, (make, far, _) in mine.items():
        made, scale = lods(make)
        row, pts, base = np.zeros((), MESH), [], nv
        for k, (v, t) in enumerate(made):
            row['first'][k], row['count'][k] = ni, len(t)
            ts.append((t+(nv-base)).astype('<u4'))
            vs.append(v)
            nv, ni = nv+len(v), ni+len(t)
            pts.append(v['p'].astype(float)*scale)
        row['first'][2], row['count'][2] = row['first'][1], row['count'][1]
        p = np.concatenate(pts)
        lo, hi = p.min(0), p.max(0)
        row['c'], row['r'], row['scale'], row['base'] = (lo+hi)/2, np.linalg.norm(hi-lo)/2, scale, base
        r = np.linalg.norm(np.ptp(pts[1], 0))/2
        row['near'], row['flags'] = (min(max(r*18, 14*S), 60*S), far*S, 0), cars.FLAGS
        rows.append(row)
    b, q = bodies.tables(mine)
    b['first'] += len(part)
    spare = np.zeros(spares, THING)                              # as pack.py's spares(): there, and nowhere to be seen
    spare['mesh'], spare['scale'], spare['tint'] = first+number[kind], 4096, 0xFFFFFFFF
    spare['p'] = 40., -30000., 40.
    table = drive.rows(number, (kind,))
    chunks['mesh'] += len(rows)
    sec.update({b'VERT': np.concatenate(vs).tobytes(), b'INDX': np.concatenate(ts).tobytes(), b'MESH': np.concatenate([mesh[:last], np.array(rows, MESH), mesh[last:]]).tobytes(),
                b'CHNK': chunks.tobytes(), b'THNG': np.concatenate([thng, spare]).tobytes(), b'BODY': np.concatenate([body, b]).tobytes(), b'PART': np.concatenate([part, q]).tobytes(),
                b'CARP': np.concatenate([carp, table]).tobytes(), b'PNAM': b''.join(n.encode()+b'\0' for n in (*names, *mine))})
    head[4] = last+len(rows)
    save(dst, head, order, sec)
    print(kind, 'is thing', number[kind], 'of', len(names)+len(mine), '-', len(mine)-1, 'parts,', nv-len(vert), 'corners,', (ni-len(index))//3, 'triangles,', spares, 'spares from row', len(thng))


def describe(own, whole, kind):
    """The section [vehicle km_KIND] by itself, and in the city's own list."""
    text = drive.check(kind, drive.definition(kind))
    with open(own, 'w', encoding='utf-8', newline='\n') as f:
        f.write(f'; 1\\trr_vehicles\\{os.path.basename(own)}\n; Written by laras_home/city/drive.py. Do not edit.\n\n{text}')
    if whole:
        old = open(whole, encoding='utf-8', newline='').read()
        a = old.find(f'[vehicle km_{kind}]')
        if a >= 0:
            b = old.find('[vehicle ', a+9)
            old = old[:a]+(old[b:] if b >= 0 else '')
        with open(whole, 'w', encoding='utf-8', newline='\n') as f:
            f.write(old.rstrip('\n')+'\n\n'+text)
    print('km_'+kind, len(text.splitlines()), 'lines')


if __name__ == '__main__':
    a, b, kind, *more = sys.argv[1:]
    if a.endswith('.vehicle'):
        describe(a, b if b != '-' else None, kind)
    else:
        add(a, b, kind, *map(int, more))
