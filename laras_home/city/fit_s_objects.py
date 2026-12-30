"""run.py fit_s_objects OLDDIR NEWDIR, after art, ground, fronts and things."""
from pathlib import Path
import json
import sys
import numpy as np

import addcar
import bodies
from kit import M
from pack import CHNK, MESH, THING
import objects_models as shop


def materials(sec):
    from art import number
    names = sec[b'MATS'].decode().split('\0')
    table = np.frombuffer(sec[b'MTAB'], '<f4').reshape(-1, 8)
    photos = {}
    for key in shop.ART:
        if key in names:
            i = number(sec, key)
            if key.startswith('hedge') or int(table[i, 7]) & 1:
                photos[key] = i
    return photos


def body(k, lo, hi):
    parts = []
    for x, y, z, w, h, d, circular in k.parts_body:
        if circular:
            parts.append(bodies.drum(w*M/2, y*M, (y+h)*M, x*M, z*M))
        else:
            parts.append(bodies.box(*((np.array([x-w/2, y, z-d/2, x+w/2, y+h, z+d/2]))*M)))
    if not parts:
        parts.append(bodies.box(*(lo*M), *(hi*M)))
    return bodies.fixed(k.matter, *parts)


def append(head, sec, extra=None):
    start = head[4]
    photos = materials(sec)
    specs = [(n, s) for n in shop.KINDS for s in range(2)]
    if extra:
        specs.extend(extra)
    rows = np.zeros(len(specs), MESH)
    bounds, names, table = {}, [], {}
    vert, idx = [sec[b'VERT']], [sec[b'INDX']]
    nv, ni = len(vert[0])//16, len(idx[0])//4
    sizes = []
    for j, ((n, s), row) in enumerate(zip(specs, rows)):
        models = extra[n, s] if extra and (n, s) in extra else shop.make(n, s, photos)
        lods = shop.encode(models)
        tri = [len(t)//3 for _, t, _ in lods]
        if n in shop.KINDS:
            lim = (6000, 400) if n in shop.BIG else (2500, 200)
            assert all(0 < q < cap for q, cap in zip(tri, lim)), (n, s, tri)
            sizes.append(tri)
        name = shop.PREFIX+n+'_'+str(s)
        names.append(name)
        row['base'] = base = nv
        for lod, (v, t, scale) in enumerate(lods):
            row['first'][lod], row['count'][lod] = ni, len(t)
            vert.append(v.tobytes())
            idx.append((t+np.uint32(nv-base)).tobytes())
            nv, ni = nv+len(v), ni+len(t)
        row['first'][2], row['count'][2] = row['first'][1], row['count'][1]
        p = np.concatenate([v['p'] for v, _, _ in lods]).astype(float)*scale
        lo, hi = p.min(0)/M, p.max(0)/M
        r = np.linalg.norm(hi-lo)/2
        row['c'], row['r'], row['scale'] = (lo+hi)*M/2, r*M, scale
        near, far = min(22, 10+6*r), min(67, 27+18*r)
        if n in shop.house.pots:
            near, far = 20, 69
        row['near'] = near*M, far*M, 0
        bounds[n, s] = start+j, lo, hi, far*M
        table[name] = body(models[0], lo, hi)
    # Use the same physical material and part normalisation as the original prop bank.
    bodies.TABLE.update(table)
    try:
        shapes, parts = bodies.tables(table)
    finally:
        for name in table:
            del bodies.TABLE[name]
    assert shapes['parts'].min() and np.all(parts['half'] > 0)
    shapes['first'] += len(sec[b'PART'])//bodies.PART.itemsize
    sec[b'BODY'] += shapes.tobytes()
    sec[b'PART'] += parts.tobytes()
    sec[b'VERT'], sec[b'INDX'] = b''.join(vert), b''.join(idx)
    mesh = np.frombuffer(sec[b'MESH'], MESH)
    sec[b'MESH'] = np.concatenate((mesh[:start], rows, mesh[start:])).tobytes()
    sec[b'PNAM'] += b''.join((n+'\0').encode() for n in names)
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    chunks['mesh'] += len(rows)
    sec[b'CHNK'] = chunks.tobytes()
    head[4] += len(rows)
    print(len(sizes), 'models, peak triangles', np.max(sizes, 0), 'art', sorted(photos))
    return bounds


def insert(sec, original, additions):
    # Keep the spare car pool last, old things in order. Check every live reference after reindexing.
    chunks = np.frombuffer(sec[b'CHNK'], CHNK).copy()
    extra = np.array(additions, THING)
    cells = np.clip((extra['p'][:, [0, 2]]/32768).astype(int), 0, 15)
    ids = np.repeat(np.arange(256), chunks['things'][:, 1])
    ids = np.r_[ids, np.full(len(original)-len(ids), 256), cells[:, 0]*16+cells[:, 1]]
    perm = np.argsort(ids, kind='stable')
    remap = np.argsort(perm)[:len(original)]
    edges = np.searchsorted(ids[perm], np.arange(257))
    chunks['things'] = np.stack((edges[:-1], np.diff(edges)), 1)
    table = np.concatenate((original, extra))[perm]
    assert np.array_equal(table[remap], original)
    meshes = np.frombuffer(sec[b'MESH'], MESH)
    for chunk in chunks:
        i, n = chunk['things']
        if n:
            t = table[i:i+n]
            m = meshes[t['mesh']]
            reach = np.linalg.norm(t['p']-chunk['c'], axis=1)+(np.linalg.norm(m['c'], axis=1)+m['r'])*t['scale']/4096
            chunk['pad'] = max(int(chunk['pad']), int(np.ceil(reach.max()-chunk['r'])))
    sec[b'THNG'], sec[b'CHNK'] = table.tobytes(), chunks.tobytes()
    for tag, stride, col, bit in ((b'ROOM', 21, -1, 0), (b'HOLD', 12, 10, 1 << 31), (b'CFIT', 1, 0, 0)):
        if tag not in sec:
            continue
        data = np.frombuffer(sec[tag], '<u4').copy().reshape(-1, stride)
        refs = data[:, col]
        active = (refs >= bit) & (refs != 0xffffffff)
        old = refs[active]-bit
        refs[active] = remap[old]+bit
        assert np.array_equal(table[refs[active]-bit], original[old])
        sec[tag] = data.tobytes()
    return remap


def refit(old, new):
    from objects_sites import place
    if old.resolve() == new.resolve():
        raise ValueError('two different folders required')
    head, order, sec = addcar.load(old/'city.trc')
    if any(n.startswith(shop.PREFIX) for n in sec[b'PNAM'].decode().split('\0')):
        print('Model shop already fitted')
        return
    first = head[4]
    bounds = append(head, sec)
    original = np.frombuffer(sec[b'THNG'], THING).copy()
    adds = place(head, sec, original, bounds)
    if b'CFIT' in sec:
        # Plain pots were pass-throughs in fit_climb. Their new bodies must be live.
        skip = np.frombuffer(sec[b'CFIT'], '<u4')
        sec[b'CFIT'] = skip[original['mesh'][skip] < first].tobytes()
    remap = insert(sec, original, adds)
    assert head[4]-head[3] == len(sec[b'BODY'])//bodies.BODY.itemsize
    assert head[4]-first == 2*len(shop.KINDS)
    new.mkdir(parents=True, exist_ok=True)
    finds = old/'finds.json'
    if finds.exists():
        records = json.loads(finds.read_text('utf8'))
        for f in records:
            f['thing'] = int(remap[f['thing']])
        (new/'finds.json').write_text(json.dumps(records, indent=2)+'\n', encoding='utf8', newline='\n')
    addcar.save(str(new/'city.trc'), head, order, sec)


if __name__ == '__main__':
    refit(*map(Path, sys.argv[1:]))

