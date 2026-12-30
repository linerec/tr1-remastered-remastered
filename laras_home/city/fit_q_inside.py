"""run.py fit_q_inside OLD NEW. Run after the last room and shore steps.

Only change the two TRROOMS2 packs. Keep the draw, model and copy numbers,
materials, light charts and every picture. No town or save file is opened.
"""
import hashlib
import os
from pathlib import Path
import struct
import tempfile

import numpy as np

import rooms
from fit_shore import read, sections


def write(data, file, changes):
    rows = list(sections(data))
    file.write(data[:32+32*len(rows)])
    directory = []
    for key, stride, at, size, how, count in rows:
        if key in changes:
            raw = changes[key].tobytes()
            size = len(raw)
            how, body, count = rooms.squeeze(key, stride, raw)
        else:
            n = count*4+sum(struct.unpack_from(f'<{count}I', data, at))
            body = data[at:at+n]
        file.write(bytes(-file.tell() % 16))
        directory.append(struct.pack('<4sIQQII', key, stride, file.tell(), size, how, count))
        file.write(body)
    file.seek(32)
    file.write(b''.join(directory))


def retile(name, vertices, corners, extra, offset, base, grain):
    """Use one projection per triangle, never a different axis at each corner.
    Keep a single UV origin on every plane so neighbouring faces meet exactly.
    A corner used in two projections needs a separate UV but keeps its normal.
    """
    ids = corners+base
    mat = vertices['m'][ids[:, 0]]
    if name.startswith(b'kt_'):
        # The fine speckle added to the enamel, not the painted signs or oxide.
        take = (mat & 0x3ff) == grain
        scale = .5
    elif name == b'kc_pier':
        take = (mat & 0x300) == 0x200
        scale = 2.125
    else:
        return offset
    if not take.any():
        return offset
    idx = ids[take]
    xyz = vertices['p'][idx].astype('i8')
    normal = np.cross(xyz[:, 1]-xyz[:, 0], xyz[:, 2]-xyz[:, 0])
    axis = np.abs(normal).argmax(1)
    for side, axes in enumerate(((2, 1), (0, 2), (0, 1))):
        hit = axis == side
        if not hit.any():
            continue
        keep, inverse = np.unique(idx[hit], return_inverse=True)
        v = vertices[keep].copy()
        v['uv'] = v['p'][:, axes]/(1000.*scale)
        corners[np.flatnonzero(take)[hit]] = inverse.reshape(-1, 3)+(offset-base)
        extra.append(v)
        offset += len(v)
    return offset


def ocean(v, ids):
    # The two 64 m cream tile strips lie 4 mm off the backing plaster.
    # Keep their returns inside the 140 mm piers and off the plaster.
    xyz = v['p'][ids].astype('i4')
    wall = ((np.abs(xyz[:, :, 0]) == 32000) & (np.abs(xyz[:, :, 2]) == 16996)
            & np.isin(xyz[:, :, 1], [0, 4050])).all(1)
    wall &= (v['m'][ids[:, 0]] & 0x300) == 0x200
    hit = np.unique(ids[wall])
    if not len(hit):
        return
    if np.intersect1d(ids[~wall], hit).size:
        raise ValueError('Ocean tile shares a corner with the wall')
    v['p'][hit, 2] = np.sign(v['p'][hit, 2])*np.int16(16980)
    print('Ocean tile facing', wall.sum(), 'triangles, 4 to 20 mm')


def courier(top):
    # On both sides of the stair, the plaster ran up through the green
    # skirting for 292 mm. Meet its lower edge. At the last riser run the
    # inside edge of the skirting right to the return, including the bevel.
    a = read(top, {b'PLAN': rooms.PLAN, b'DRAW': rooms.DRAW, b'VERT': rooms.VERTEX, b'INDX': '<u4'})
    room, = np.flatnonzero(a[b'PLAN']['name'] == b'courier_news')
    v = a[b'VERT']
    for draw in a[b'DRAW']:
        if draw['room'] != room or draw['what'] != 1:
            continue
        first, count = int(draw['first']), int(draw['count'])
        ids = np.unique(a[b'INDX'][first:first+count]+draw['base'])
        x, y, z = v['p'][ids].T
        cream = (v['c'][ids, :3] == [222, 212, 182]).all(1)
        green = (v['c'][ids, :3] == [44, 58, 48]).all(1)
        side = (np.abs(x) == 860)
        high = ids[side & cream & (y == 4168) & np.isin(z, [-4900, -8650])]
        end = ids[side & green & (z == -8642) & np.isin(y, [3876, 4260])]
        if not len(high):
            continue
        if len(np.unique(v['p'][high], axis=0)) != 4 or len(np.unique(v['p'][end], axis=0)) != 4:
            raise ValueError('Courier stair profile changed')
        for i in high:
            px, _, pz = v['p'][i]
            # The back fillers have no chart. On this wall the V coordinate follows Z.
            if v['lm'][i, 1] != 65535:
                bottom, = ids[cream & (x == px) & (z == pz) & (y == 0)
                              & (v['lm'][ids, 1] == v['lm'][i, 1])]
                new = v['lm'][i].astype(float)*(3876/4168)+v['lm'][bottom]*(292/4168)
                v['lm'][i] = np.rint(new)
            v['p'][i, 1] = 3876
        v['p'][end, 2] = -8650
        print('Courier plaster meets skirting on both sides')
        return v
    raise ValueError('Courier stair not found')


def main(src, dst):
    src, dst = Path(src).resolve(), Path(dst).resolve()
    if src == dst:
        raise ValueError('Give the refit its own folder')
    dst.mkdir(parents=True, exist_ok=True)
    top = (src/'rooms.trr').read_bytes()
    deep = (src/'deep.trr').read_bytes()
    tables = read(top, {b'MODL': rooms.MODEL, b'DEEP': '<u4', b'RFIT': 'u1'})
    tables[b'VERT'] = courier(top)
    geo = read(deep, {b'VERT': rooms.VERTEX, b'INDX': '<u4'})
    v, ix = geo[b'VERT'], geo[b'INDX']
    if tuple(tables[b'DEEP'][1:3]) != (len(v), len(ix)):
        raise ValueError('mismatched split packs')
    models = tables[b'MODL']
    models_deep = np.flatnonzero(((models['near'] & 2) != 0) & (models['count'] > 0))
    def faces(m):
        return ix[m['first']:m['first']+m['count']].reshape(-1, 3)
    relay, = [m for m in models[models_deep] if m['name'] == b'kt_relay']
    cabinet = v[faces(relay)[:, 0]+relay['base']]
    marks = cabinet['m'][(cabinet['c'][:, :3] == [26, 24, 23]).all(1)]
    grain, = np.unique(marks & 0x3ff)
    if grain & 0x300 != 0x200:
        raise ValueError('relay wire finish changed')
    extra, offset = [], len(v)
    for i in models_deep:
        m = models[i]
        name, base = m['name'], int(m['base'])
        tri = faces(m)
        if name == b'kd_ocean_shell':
            ocean(v, tri+base)
        offset = retile(name, v, tri, extra, offset, base, grain)
    print('Reprojected enamel and stone', offset-len(v), 'corners')
    geo[b'VERT'] = np.concatenate([v, *extra])
    tables[b'DEEP'][1] = offset
    with tempfile.TemporaryDirectory(dir=dst) as folder:
        stage = Path(folder)
        with (stage/'deep.trr').open('wb') as f:
            write(deep, f, geo)
        if b'RFIT' in tables:
            tables[b'RFIT'] = np.frombuffer(hashlib.sha256((stage/'deep.trr').read_bytes()).digest(), 'u1')
        with (stage/'rooms.trr').open('wb') as f:
            write(top, f, tables)
        for name in ('deep.trr', 'rooms.trr'):
            os.replace(stage/name, dst/name)


if __name__ == '__main__':
    import sys
    main(*sys.argv[1:])
