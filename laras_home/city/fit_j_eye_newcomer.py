"""run.py fit_j_eye_newcomer OLD NEW. A road sign, two deliveries and a piano."""
from pathlib import Path
import sys

import numpy as np

import addcar
import bodies
from pack import CHNK, MESH, THING, VERTEX

M = 434.
B = 1024.


def main(old, new):
    if old.resolve() == new.resolve():
        raise ValueError('Use separate folders')
    head, order, sec = addcar.load(old/'city.trc')
    names = sec[b'PNAM'].decode().rstrip(chr(0)).split(chr(0))
    things = np.frombuffer(sec[b'THNG'], THING).copy()
    rows = np.frombuffer(sec[b'BODY'], bodies.BODY).copy()
    extra = []
    parts = np.frombuffer(sec[b'PART'], bodies.PART)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    meshes = np.frombuffer(sec[b'MESH'], MESH).copy()

    def find(kind, u, v, unique=False):
        model = names.index(kind)
        ids = np.flatnonzero(things['mesh'] == head[3]+model)
        if unique and len(ids) != 1:
            raise ValueError((kind, 'expected one instance', len(ids)))
        pos = things['p'][ids][:, ::2]/B
        here = ids[np.linalg.norm(pos-(u, v), axis=1) < .015]
        if len(here) != 1:
            raise ValueError((kind, u, v))
        item = things[here.item()]
        row = rows[model]
        if item['scale'] != 4096 or row['kind'] != bodies.FIXED or item['far'] <= 0:
            raise ValueError((kind, 'changed placement'))
        return here.item(), item, row

    def enclose(i, item):
        # Cover both ordinary placements and the additional goods spans.
        r = meshes[item['mesh']]['r']*float(item['scale'])/4096
        for spans in (chunks['things'], np.frombuffer(sec[b'GDS3'], '<u4').reshape(-1, 2)):
            for j in np.flatnonzero((spans[:, 0] <= i) & (i < spans.sum(axis=1))):
                c = chunks[j]
                c['r'] = max(c['r'], np.linalg.norm(c['c']-item['p'])+r+80)
                c['high'] = max(c['high'], item['p'][1]+r)
                c['low'] = min(c['low'], item['p'][1]-r)

    def fit(row, boxes):
        # Local axes as in bodies.box. Leave the original parts available.
        lo, hi = np.asarray(boxes, float).reshape(-1, 2, 3).transpose(1, 0, 2)*M
        assert (hi > lo).all() and len(lo) <= 16
        p = np.zeros(len(lo), bodies.PART)
        p['mid'], p['half'] = (lo+hi)/2, (hi-lo)/2
        volume = np.prod(hi-lo, axis=1)
        p['share'] = volume/volume.sum()
        row['first'], row['parts'] = len(parts)+len(extra), len(p)
        extra.extend(p)
        a, b = lo.min(0), hi.max(0)
        row['mid'], row['half'] = (a+b)/2, (b-a)/2

    # Raise the board on its own two legs. Leave lettering, spacing and
    # both feet in place relative to their respective board and pavement.
    i, sign, row = find('greens_dir_a37_in', 199.8391, 37.3038)
    # Four signs share the model. Add this copy at the end of the props.
    last = head[4]
    assert len(names) == len(rows) == last-head[3]
    rows = np.concatenate((rows, np.array([row], bodies.BODY)))
    row = rows[-1]
    meshes = np.concatenate((meshes[:last], meshes[[sign['mesh']]], meshes[last:]))
    sign['mesh'] = last
    chunks['mesh'] += 1
    head[4] += 1
    sec[b'PNAM'] += b'greens_dir_a37_high\0'
    m = meshes[last]
    verts = np.frombuffer(sec[b'VERT'], VERTEX)
    ix = np.frombuffer(sec[b'INDX'], '<u4')
    spans = list(dict.fromkeys(zip(map(int, m['first']), map(int, m['count']))))
    used, inverse = np.unique(np.concatenate([ix[a:a+n] for a, n in spans]), return_inverse=True)
    v = verts[int(m['base'])+used].copy()
    scale = float(m['scale'])
    y = v['p'][:, 1].astype(float)*scale/M
    assert abs(y.max()-3.39) < .04 and abs(y.min()) < .04, (y.min(), y.max())
    # Legs are single boxes. All corners above their feet move together.
    assert y[y > .04].min() > 1.25
    lifted = v['p'][:, 1].astype(int)+np.where(y > .04, round(.82*M/scale), 0)
    assert np.abs(lifted).max() < 32768
    v['p'][:, 1] = lifted
    m['base'] = len(verts)
    cursor, starts = len(ix), {}
    for a, n in spans:
        starts[a, n] = cursor
        cursor += n
    m['first'] = [starts[a, n] for a, n in zip(map(int, m['first']), map(int, m['count']))]
    pos = v['p'].astype(float)*scale
    m['c'] = (pos.max(0)+pos.min(0))/2
    m['r'] = np.linalg.norm(pos-m['c'], axis=1).max()+1
    sec[b'VERT'] += v.tobytes()
    sec[b'INDX'] += inverse.astype('<u4').tobytes()
    sec[b'MESH'] = meshes.tobytes()
    fit(row, [(-1.60, 2.17, -.04, 1.60, 4.21, .04)] +
        [(x-.055, 0, -.17, x+.055, 4.13, -.06) for x in (-1.1, 1.1)])
    enclose(i, sign)
    print('A37 board 1.35 to 2.17 m, 2 posts, corners', len(v))

    # Exchange the ends of each delivery. Keep each new base within the
    # existing footprint and retain the measured ground height of that pad.
    for low, high in [((312.7537, 114.3624), (312.7217, 114.9167)),
                      ((336.0908, 104.5396), (335.5367, 104.5053))]:
        a, pallet, p = find('yard97_pallet_1', *low)
        b, stack, q = find('yard97_crates_0', *high)
        assert pallet['yaw'] == stack['yaw']
        assert (p['half'][::2]*.77 <= q['half'][::2]).all()
        assert (q['half'][::2]*.87 <= p['half'][::2]).all()
        pallet['p'], stack['p'] = stack['p'].copy(), pallet['p'].copy()
        pallet['scale'], stack['scale'] = round(.77*4096), round(.87*4096)
        enclose(a, pallet)
        enclose(b, stack)
        print('delivery', high, 'approach and second height in m',
              *[round(float(r['half'][1]+r['mid'][1])/M*s, 3) for r, s in ((p, .77), (q, .87))])

    # oddments.piano and nods_sets.beach_piano. Only the case, keys and
    # packing frame are solid. Three splinters and the kelp lie on the sand.
    _, _, row = find('nod_beach_piano', 340.5, 78.4, True)
    print('piano front before', round(float(row['half'][2]+row['mid'][2])/M, 3))
    boxes = [(-1., -.12, -.5, 1., .055, .6),
             (-.75, .055, -.31, .75, 1.235, .05),
             (-.74, .56, .02, .74, .66, .33)]
    for x in (-.71, .71):
        boxes.append((x-.03, .055, .27, x+.03, .74, .33))
    for x in (-.92, .92):
        for z in (-.42, .1):
            boxes.append((x-.035, -.3, z-.035, x+.035, 1.5, z+.035))
        for y in ((.12, .75, 1.38) if x < 0 else (.12, 1.38)):
            boxes.append((x-.055, y, -.44, x+.055, y+.11, .13))
    # Three closely spaced boards close off the back of the crate.
    boxes.append((-1., .15, -.49, 1., 1.47, -.465))
    fit(row, boxes)
    print('piano', len(boxes), 'parts, keyboard front .33 m, footboard .60 m')
    sec[b'BODY'] = rows.tobytes()
    sec[b'PART'] += np.asarray(extra, bodies.PART).tobytes()
    sec[b'THNG'] = things.tobytes()
    sec[b'CHNK'] = chunks.tobytes()
    new.mkdir(parents=True, exist_ok=True)
    addcar.save(str(new/'city.trc'), head, order, sec)
    print('4 places, appended', len(extra), 'parts')


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))

